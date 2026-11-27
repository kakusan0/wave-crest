#include "OceanFFTRender.h"
#include "GlobalShader.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "GenerateMips.h"
#include "RenderTargetPool.h"
#include "ShaderParameterStruct.h"
#include "ShaderCore.h"

// ------------------------------------------------------------------ module: map /OceanFFT to <Project>/Shaders
class FOceanFFTShadersModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Shaders")));
		AddShaderSourceDirectoryMapping(TEXT("/OceanFFT"), Dir);
	}
};
IMPLEMENT_MODULE(FOceanFFTShadersModule, OceanFFTShaders)

// ------------------------------------------------------------------ shaders
class FOceanEvolveCS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FOceanEvolveCS);
	SHADER_USE_PARAMETER_STRUCT(FOceanEvolveCS, FGlobalShader);
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, H0)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutA)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutB)
		SHADER_PARAMETER(float, Time)
		SHADER_PARAMETER(float, PatchSize)
	END_SHADER_PARAMETER_STRUCT()
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM5); }
};
IMPLEMENT_GLOBAL_SHADER(FOceanEvolveCS, "/OceanFFT/OceanFFT.usf", "EvolveCS", SF_Compute);

class FOceanFFTCS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FOceanFFTCS);
	SHADER_USE_PARAMETER_STRUCT(FOceanFFTCS, FGlobalShader);
	class FColumns : SHADER_PERMUTATION_BOOL("FFT_COLUMNS");
	using FPermutationDomain = TShaderPermutationDomain<FColumns>;
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, InA)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, InB)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutA)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutB)
	END_SHADER_PARAMETER_STRUCT()
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM5); }
};
IMPLEMENT_GLOBAL_SHADER(FOceanFFTCS, "/OceanFFT/OceanFFT.usf", "FFTCS", SF_Compute);

class FOceanResolveCS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FOceanResolveCS);
	SHADER_USE_PARAMETER_STRUCT(FOceanResolveCS, FGlobalShader);
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, InA)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, InB)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float>, FoamPrev)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float>, FoamOut)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutDisp)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutNorm)
		SHADER_PARAMETER(float, Choppiness)
		SHADER_PARAMETER(float, FoamDecay)
		SHADER_PARAMETER(float, FoamBias)
		SHADER_PARAMETER(float, FoamScale)
	END_SHADER_PARAMETER_STRUCT()
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM5); }
};
IMPLEMENT_GLOBAL_SHADER(FOceanResolveCS, "/OceanFFT/OceanFFT.usf", "ResolveCS", SF_Compute);

// ------------------------------------------------------------------ one cascade, one frame
void OceanFFT_RenderCascade(FRHICommandListImmediate& RHICmdList, FOceanCascadeGPU& State, const FOceanCascadeFrame& Frame)
{
	if (!Frame.DisplacementRT || !Frame.NormalRT)
	{
		return;
	}
	const int32 N = OceanFFTSize;
	FRDGBuilder GB(RHICmdList, RDG_EVENT_NAME("OceanFFT"));
	FGlobalShaderMap* Map = GetGlobalShaderMap(GMaxRHIFeatureLevel);

	// initial spectrum: uploaded when the sea state changes, otherwise reused
	FRDGBufferRef H0;
	if (Frame.NewH0.Num() == N * N)
	{
		H0 = CreateStructuredBuffer(GB, TEXT("OceanH0"), sizeof(FVector4f), N * N, Frame.NewH0.GetData(), N * N * sizeof(FVector4f));
		GB.QueueBufferExtraction(H0, &State.H0);
	}
	else if (State.H0.IsValid())
	{
		H0 = GB.RegisterExternalBuffer(State.H0);
	}
	else
	{
		return;
	}

	const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(FIntPoint(N, N), PF_A32B32G32R32F, FClearValueBinding::Black, TexCreate_ShaderResource | TexCreate_UAV);
	FRDGTextureRef A0 = GB.CreateTexture(Desc, TEXT("OceanSpecA"));
	FRDGTextureRef B0 = GB.CreateTexture(Desc, TEXT("OceanSpecB"));
	FRDGTextureRef A1 = GB.CreateTexture(Desc, TEXT("OceanTmpA"));
	FRDGTextureRef B1 = GB.CreateTexture(Desc, TEXT("OceanTmpB"));

	{
		FOceanEvolveCS::FParameters* P = GB.AllocParameters<FOceanEvolveCS::FParameters>();
		P->H0 = GB.CreateSRV(H0);
		P->OutA = GB.CreateUAV(A0);
		P->OutB = GB.CreateUAV(B0);
		P->Time = Frame.Time;
		P->PatchSize = Frame.PatchSizeM;
		FComputeShaderUtils::AddPass(GB, RDG_EVENT_NAME("OceanEvolve"), TShaderMapRef<FOceanEvolveCS>(Map), P, FIntVector(N / 8, N / 8, 1));
	}
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		FOceanFFTCS::FPermutationDomain Perm;
		Perm.Set<FOceanFFTCS::FColumns>(Pass == 1);
		FOceanFFTCS::FParameters* P = GB.AllocParameters<FOceanFFTCS::FParameters>();
		P->InA = Pass == 0 ? A0 : A1;
		P->InB = Pass == 0 ? B0 : B1;
		P->OutA = GB.CreateUAV(Pass == 0 ? A1 : A0);
		P->OutB = GB.CreateUAV(Pass == 0 ? B1 : B0);
		FComputeShaderUtils::AddPass(GB, Pass == 0 ? RDG_EVENT_NAME("OceanFFTRows") : RDG_EVENT_NAME("OceanFFTColumns"),
			TShaderMapRef<FOceanFFTCS>(Map, Perm), P, FIntVector(1, N, 1));
	}
	{
		FRDGTextureRef FoamPrev;
		if (State.Foam.IsValid())
		{
			FoamPrev = GB.RegisterExternalTexture(State.Foam);
		}
		else
		{
			FoamPrev = GB.CreateTexture(FRDGTextureDesc::Create2D(FIntPoint(N, N), PF_R16F, FClearValueBinding::Black, TexCreate_ShaderResource | TexCreate_UAV), TEXT("OceanFoamInit"));
			AddClearUAVPass(GB, GB.CreateUAV(FoamPrev), 0.f);
		}
		FRDGTextureRef FoamOut = GB.CreateTexture(FRDGTextureDesc::Create2D(FIntPoint(N, N), PF_R16F, FClearValueBinding::Black, TexCreate_ShaderResource | TexCreate_UAV), TEXT("OceanFoam"));
		// the shader writes its own textures, which are then copied into the material's render targets
		// (render-target assets cannot be relied on to allow unordered access)
		const FRDGTextureDesc OutDesc = FRDGTextureDesc::Create2D(FIntPoint(N, N), PF_FloatRGBA, FClearValueBinding::Black, TexCreate_ShaderResource | TexCreate_UAV);
		FRDGTextureRef Disp = GB.CreateTexture(OutDesc, TEXT("OceanDispOut"));
		FRDGTextureRef Norm = GB.CreateTexture(OutDesc, TEXT("OceanNormOut"));
		FOceanResolveCS::FParameters* P = GB.AllocParameters<FOceanResolveCS::FParameters>();
		P->InA = A0;
		P->InB = B0;
		P->FoamPrev = FoamPrev;
		P->FoamOut = GB.CreateUAV(FoamOut);
		P->OutDisp = GB.CreateUAV(Disp);
		P->OutNorm = GB.CreateUAV(Norm);
		P->Choppiness = Frame.Choppiness;
		P->FoamDecay = Frame.FoamDecay;
		P->FoamBias = Frame.FoamBias;
		P->FoamScale = Frame.FoamScale;
		FComputeShaderUtils::AddPass(GB, RDG_EVENT_NAME("OceanResolve"), TShaderMapRef<FOceanResolveCS>(Map), P, FIntVector(N / 8, N / 8, 1));
		GB.QueueTextureExtraction(FoamOut, &State.Foam);
		FRDGTextureRef DispRT = RegisterExternalTexture(GB, Frame.DisplacementRT, TEXT("OceanDisplacement"));
		FRDGTextureRef NormRT = RegisterExternalTexture(GB, Frame.NormalRT, TEXT("OceanNormal"));
		FRHICopyTextureInfo Copy;
		Copy.Size = FIntVector(N, N, 1);
		AddCopyTexturePass(GB, Disp, DispRT, Copy);
		AddCopyTexturePass(GB, Norm, NormRT, Copy);
		// normals and foam are read far away too: give them mips so the distant sea does not shimmer
		if (NormRT->Desc.NumMips > 1)
		{
			FGenerateMips::Execute(GB, GMaxRHIFeatureLevel, NormRT, FGenerateMipsParams{}, EGenerateMipsPass::Raster);
		}
	}
	GB.Execute();
}
