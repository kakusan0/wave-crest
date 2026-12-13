#include "JetView.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraComponent.h"
#include "Components/RectLightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "SeaStateDirector.h"

namespace
{
	TAutoConsoleVariable<float> CVarJetExposure(TEXT("Jet.Exposure"), 0.f,
		TEXT("Jet.Exposure <EV>: extra exposure bias of the F-35B cameras, on top of the level's day / night exposure (0 = as tuned)."));
	TAutoConsoleVariable<int32> CVarJetDof(TEXT("Jet.Dof"), 0,
		TEXT("Jet.Dof 0|1: cinematic depth of field for the F-35B cameras (cockpit: the panel sharp, the outside soft; outside: the aircraft sharp)."));
	TAutoConsoleVariable<float> CVarJetDofFStop(TEXT("Jet.DofFStop"), 0.f,
		TEXT("Jet.DofFStop <f>: aperture for Jet.Dof (0 = f/2.8 in the cockpit, f/4 outside)."));
	TAutoConsoleVariable<float> CVarJetPanelLight(TEXT("Jet.PanelLight"), 1.f,
		TEXT("Jet.PanelLight <scale>: the cockpit panel flood light (0 = off)."));

	// cockpit: what the camera adds to the level's exposure (EV). Day: the panel under the glare shield is ~4 EV below the
	// canopy sky; the histogram already sits between, a small lift keeps the panel readable. Night: the panel light is the
	// main light: the floor drops 1 EV so it can be read, the bias stays at the level's night bias (a night must read as night).
	constexpr float CockpitDayBias = 0.3f;
	constexpr float CockpitNightBias = 0.f;
	constexpr float CockpitNightMinEVDrop = 1.f;
	// local exposure (config default 0.8 / 0.8): lower = flatter (shadows lifted, highlights held)
	constexpr float CockpitShadowContrast = 0.55f;
	constexpr float CockpitHighlightContrast = 0.6f;
}

UJetViewComponent::UJetViewComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UJetViewComponent::Init(USceneComponent* InAirframe, const FVector& InEyeLocal)
{
	Airframe = InAirframe;
	EyeLocal = InEyeLocal;
	if (!Cam && GetOwner())
	{
		Cam = NewObject<UCameraComponent>(GetOwner(), TEXT("JetViewCam"));
		Cam->SetupAttachment(InAirframe ? InAirframe : GetOwner()->GetRootComponent());
		Cam->RegisterComponent();
		Cam->SetFieldOfView(70.f);
		Cam->PostProcessBlendWeight = 1.f;
	}
	if (!PanelLight && GetOwner())
	{
		// a flood light under the glare shield, aimed at the panoramic display and the side consoles. No shadows (it sits
		// inside the coaming mesh), a short reach so it never lights the deck, white (the display's own glow is the colour).
		PanelLight = NewObject<URectLightComponent>(GetOwner(), TEXT("JetPanelLight"));
		PanelLight->SetupAttachment(InAirframe ? InAirframe : GetOwner()->GetRootComponent());
		PanelLight->SetMobility(EComponentMobility::Movable);
		PanelLight->RegisterComponent();
		PanelLight->SetIntensityUnits(ELightUnits::Candelas);
		PanelLight->SetLightColor(FLinearColor(0.92f, 0.96f, 1.f));
		PanelLight->SetSourceWidth(60.f);
		PanelLight->SetSourceHeight(8.f);
		PanelLight->SetBarnDoorAngle(80.f);
		PanelLight->SetAttenuationRadius(180.f);
		PanelLight->SetCastShadows(false);
		PanelLight->SetAffectTranslucentLighting(false);
		PanelLight->bAffectsWorld = true;
	}
	if (PanelLight)
	{
		// 45 cm ahead of the eye, 5 cm up, looking at the display (about 1 m ahead, 37 cm below the eye)
		const FVector At = EyeLocal + FVector(45.f, 0.f, 5.f);
		const FVector Panel = EyeLocal + FVector(100.f, 0.f, -37.f);
		PanelLight->SetRelativeLocationAndRotation(At, (Panel - At).Rotation());
	}
	InitFinishes();
}

void UJetViewComponent::InitFinishes()
{
	if (Display || !GetOwner() || GetWorld()->GetNetMode() == NM_DedicatedServer) return;
	TInlineComponentArray<UStaticMeshComponent*> Meshes(GetOwner());
	TMap<FName, UMaterialInstanceDynamic*> Finishes;
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		for (int32 I = 0; I < Mesh->GetNumMaterials(); ++I)
		{
			UMaterialInterface* Mat = Mesh->GetMaterial(I);
			if (!Mat) continue;
			const FName Name = Mat->GetFName();
			if (Name != TEXT("MI_F35B_Glass") && Name != TEXT("MI_Cockpit_PcdGlass") && Name != TEXT("MI_F35B_Skin")) continue;
			auto*& Finish = Finishes.FindOrAdd(Name);
			if (!Finish) Finish = UMaterialInstanceDynamic::Create(Mat, this);
			Mesh->SetMaterial(I, Finish);
		}
	}
	if (auto* Skin = Finishes.FindRef(TEXT("MI_F35B_Skin")))
	{
		Skin->SetScalarParameterValue(TEXT("RoughAdd"), 0.12f);
		Skin->SetScalarParameterValue(TEXT("HaveGlass"), 0.55f);
		Skin->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.84f,0.89f,0.96f));
	}
	CanopyMat = Finishes.FindRef(TEXT("MI_F35B_Glass"));
	DisplayMat = Finishes.FindRef(TEXT("MI_Cockpit_PcdGlass"));
	if (!DisplayMat) return;
	Display = UKismetRenderingLibrary::CreateRenderTarget2D(this, 1000, 400, RTF_RGBA8);
	if (!Display) return;
	DisplayMat->SetTextureParameterValue(TEXT("ScreenTex"), Display);
	DisplayMat->SetVectorParameterValue(TEXT("ScreenColor"), FLinearColor::White);
	DisplayMat->SetScalarParameterValue(TEXT("ScreenBase"), 0.f);
	DisplayMat->SetScalarParameterValue(TEXT("GridDarken"), 0.12f);
	DisplayMat->SetScalarParameterValue(TEXT("PcdSpecular"), 0.13f);
	DisplayMat->SetScalarParameterValue(TEXT("PcdRoughness"), 0.22f);
	DrawPanel();
}

void UJetViewComponent::UpdateInstruments(float FuelRatio, float LeverRatio, bool bInStovl, bool bGearDown)
{
	Fuel = FuelRatio;
	Lever = LeverRatio;
	bStovl = bInStovl;
	bGear = bGearDown;
}

void UJetViewComponent::DrawPanel()
{
	if (!Display || !Airframe.IsValid() || !GEngine) return;
	UKismetRenderingLibrary::ClearRenderTarget2D(this, Display, FLinearColor::Black);
	FDrawToRenderTargetContext Context;
	UCanvas* Canvas = nullptr;
	FVector2D Size;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Display, Canvas, Size, Context);
	if (!Canvas) return;
	const FLinearColor Cyan(0.08f,0.68f,0.85f), White(0.8f,0.94f,1.f), Green(0.13f,1.f,0.46f);
	const FLinearColor Rule(0.035f,0.17f,0.22f);
	auto Label = [&](double X, double Y, const FString& Value, double Scale, FLinearColor Color)
	{
		Canvas->K2_DrawText(GEngine->GetMediumFont(),Value,{X,Y},{Scale,Scale},Color,1.f,
			FLinearColor::Transparent,FVector2D::ZeroVector,true,true);
	};
	auto Line = [&](double X, double Y, double U, double V, FLinearColor Color, float Width = 3.f)
	{
		Canvas->K2_DrawLine({X,Y},{U,V},Width,Color);
	};
	const auto R = Airframe->GetComponentRotation();
	const int32 Heading = FMath::RoundToInt(FRotator::ClampAxis(R.Yaw)) % 360;
	const int32 Alt = FMath::RoundToInt(Airframe->GetComponentLocation().Z / 100.);
	Line(12,58,988,58,Rule);
	Line(12,342,988,342,Rule);
	for (double X : {275.,725.}) Line(X,70,X,330,Rule);
	Label(136,30,TEXT("WAVE CREST"),2.3,Cyan);
	Label(500,30,FString::Printf(TEXT("HDG   %03d"),Heading),2.8,White);
	Label(860,30,TEXT("F-35B"),2.5,Cyan);
	Label(139,120,TEXT("ALT   M"),2.5,Cyan);
	Label(139,205,FString::FromInt(Alt),5.5,White);
	Label(139,285,TEXT("WORLD"),2.,Cyan);
	Label(862,120,TEXT("BANK"),2.5,Cyan);
	Label(862,205,FString::Printf(TEXT("%+d"), FMath::RoundToInt(R.Roll)),5.,White);
	Label(862,285,TEXT("DEG"),2.,Cyan);
	const FVector2D Centre(500,200);
	for (int32 I=-3; I<=3; ++I)
	{
		const double Offset = (R.Pitch - I*5.)*7.;
		const double Extent = I == 0 ? 168. : (I%2 ? 38. : 70.);
		if (FMath::Abs(Offset) > 116.) continue;
		for (double Side : {-1.,1.})
		{
			auto Point = [&](double X) { return Centre + FVector2D(Side*X,Offset).GetRotated(-R.Roll); };
			Canvas->K2_DrawLine(Point(26.),Point(Extent),I == 0 ? 5.f : 3.f,I == 0 ? Green : Cyan);
		}
	}
	Line(454,200,482,200,White,6);
	Line(482,200,500,215,White,6);
	Line(500,215,518,200,White,6);
	Line(518,200,546,200,White,6);
	if (Fuel >= 0.f)
	{
		Label(140,370,FString::Printf(TEXT("FUEL %.0f%%"),Fuel*100.f),2.,Cyan);
		Label(500,370,FString::Printf(TEXT("%s  %.0f%%"),bStovl ? TEXT("STOVL") : TEXT("CRUISE"),Lever*100.f),2.,Green);
		Label(860,370,bGear ? TEXT("GEAR DN") : TEXT("GEAR UP"),2.,Cyan);
	}
	else Label(500,370,TEXT("ATTITUDE"),2.2,Green);
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
}

void UJetViewComponent::SetMode(FName InMode)
{
	Mode = InMode;
	if (CanopyMat)
	{
		const bool Inside = Mode == TEXT("cockpit");
		CanopyMat->SetScalarParameterValue(TEXT("CanopySpecular"), Inside ? 0.02f : 0.45f);
		CanopyMat->SetScalarParameterValue(TEXT("MetalFront"), Inside ? 0.f : 0.03f);
		CanopyMat->SetScalarParameterValue(TEXT("MetalEdge"), Inside ? 0.f : 0.75f);
		CanopyMat->SetScalarParameterValue(TEXT("GoldStrength"), Inside ? 0.015f : 0.58f);
		CanopyMat->SetScalarParameterValue(TEXT("OpacityFront"), Inside ? 0.003f : 0.035f);
		CanopyMat->SetScalarParameterValue(TEXT("OpacityEdge"), Inside ? 0.06f : 0.38f);
		CanopyMat->SetVectorParameterValue(TEXT("TransmitFront"), FLinearColor(1.f,0.995f,0.98f));
		CanopyMat->SetVectorParameterValue(TEXT("TransmitEdge"), FLinearColor(0.95f,0.87f,0.72f));
	}
	Place();
	UpdateLook();
	if (Cam && GetOwner())
	{
		Cam->SetActive(true);
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->SetViewTargetWithBlend(GetOwner(), 0.f);
		}
	}
}

void UJetViewComponent::Place()
{
	if (!Cam)
	{
		return;
	}
	// aircraft frame (cm): x forward, y right, z up
	FVector At(-2150.f, 1080.f, 815.f), Look(-80.f, 0.f, 0.f);
	float Fov = 60.f;
	if (Mode == TEXT("hover"))
	{
		At = FVector(1100.f, -2600.f, -350.f);
		Look = FVector(-150.f, 0.f, -60.f);
	}
	else if (Mode == TEXT("deck"))
	{
		At = FVector(2200.f, 1300.f, -140.f);
		Look = FVector(0.f, 0.f, -40.f);
	}
	else if (Mode == TEXT("cockpit"))
	{
		At = EyeLocal;
		Look = EyeLocal + FVector(1000.f, 0.f, -170.f);
		Fov = 84.f;
	}
	Cam->SetRelativeLocation(At);
	Cam->SetRelativeRotation((Look - At).Rotation());
	Cam->SetFieldOfView(Fov);
}

void UJetViewComponent::FindLevelLook()
{
	UWorld* W = GetWorld();
	if (!W || (LevelPPV.IsValid() && Director.IsValid()))
	{
		return;
	}
	const double Now = W->GetTimeSeconds();
	if (Now - LookScanT < 3.0)
	{
		return;
	}
	LookScanT = Now;
	if (!LevelPPV.IsValid())
	{
		// the same volume ASeaStateDirector drives (unbound, with the exposure floor set)
		for (TActorIterator<APostProcessVolume> It(W); It; ++It)
		{
			if (It->bUnbound && It->Settings.bOverride_AutoExposureMinBrightness)
			{
				LevelPPV = *It;
				break;
			}
		}
	}
	if (!Director.IsValid())
	{
		for (TActorIterator<ASeaStateDirector> It(W); It; ++It)
		{
			Director = *It;
			break;
		}
	}
}

void UJetViewComponent::UpdateLook()
{
	if (!Cam)
	{
		return;
	}
	FindLevelLook();
	const float Night = Director.IsValid() ? FMath::Clamp(Director->Night, 0.f, 1.f) : 0.f;
	const bool bCockpit = Mode == TEXT("cockpit");
	if (DisplayMat && FMath::Abs(Night - LastNight) > 0.005f)
	{
		DisplayMat->SetScalarParameterValue(TEXT("ScreenBrightness"), FMath::Lerp(25.f,0.7f,Night));
		LastNight = Night;
	}
	FPostProcessSettings& PP = Cam->PostProcessSettings;

	// ---- exposure: the level's values (day / storm / night from ASeaStateDirector) plus this camera's difference
	float BaseMin = 0.f, BaseBias = 0.f;
	bool bHaveBase = false;
	if (const APostProcessVolume* V = LevelPPV.Get())
	{
		BaseMin = V->Settings.AutoExposureMinBrightness;
		BaseBias = V->Settings.bOverride_AutoExposureBias ? V->Settings.AutoExposureBias : 0.f;
		bHaveBase = true;
	}
	const float UserEV = CVarJetExposure.GetValueOnGameThread();
	const float DeltaBias = (bCockpit ? FMath::Lerp(CockpitDayBias, CockpitNightBias, Night) : 0.f) + UserEV;
	const float DeltaMin = bCockpit ? -CockpitNightMinEVDrop * Night : 0.f;
	// without the level volume, only a difference from zero can be given (the project default bias is 0)
	PP.bOverride_AutoExposureBias = bHaveBase || DeltaBias != 0.f;
	PP.AutoExposureBias = BaseBias + DeltaBias;
	PP.bOverride_AutoExposureMinBrightness = bHaveBase && DeltaMin != 0.f;
	PP.AutoExposureMinBrightness = BaseMin + DeltaMin;

	// ---- local exposure: the cockpit is a high-contrast room (sunlit canopy frame, shaded panel)
	PP.bOverride_LocalExposureShadowContrastScale = bCockpit;
	PP.LocalExposureShadowContrastScale = CockpitShadowContrast;
	PP.bOverride_LocalExposureHighlightContrastScale = bCockpit;
	PP.LocalExposureHighlightContrastScale = CockpitHighlightContrast;
	PP.bOverride_LocalExposureDetailStrength = bCockpit;
	PP.LocalExposureDetailStrength = 1.1f;

	// ---- Lumen: less noise in the GI and the reflections on the aircraft's coating and the wet deck
	PP.bOverride_LumenFinalGatherQuality = true;
	PP.LumenFinalGatherQuality = bCockpit ? 2.f : 1.5f;
	PP.bOverride_LumenReflectionQuality = true;
	PP.LumenReflectionQuality = 1.5f;
	PP.bOverride_LumenSceneDetail = true;
	PP.LumenSceneDetail = 1.5f;   // small parts (gear, doors, deck fittings) stay in the Lumen scene
	PP.bOverride_LumenSceneLightingQuality = true;
	PP.LumenSceneLightingQuality = 1.5f;

	// ---- motion blur: weak (the camera is tied to the aircraft; strong blur smears the deck when the ship rolls)
	PP.bOverride_MotionBlurAmount = true;
	PP.MotionBlurAmount = bCockpit ? 0.1f : 0.2f;
	PP.bOverride_MotionBlurMax = true;
	PP.MotionBlurMax = 2.f;

	// ---- depth of field (filming only)
	const bool bDof = CVarJetDof.GetValueOnGameThread() != 0;
	PP.bOverride_DepthOfFieldEnabled = true;
	PP.DepthOfFieldEnabled = bDof;
	PP.bOverride_DepthOfFieldFocalDistance = bDof;
	PP.bOverride_DepthOfFieldFstop = bDof;
	PP.bOverride_DepthOfFieldMinFstop = bDof;
	if (bDof)
	{
		float Focus = 107.f;   // cockpit: the panoramic display, ~1 m ahead and 37 cm below the eye
		if (!bCockpit)
		{
			const USceneComponent* A = Airframe.Get();
			Focus = A ? FMath::Max(float(FVector::Dist(Cam->GetComponentLocation(), A->GetComponentLocation())), 100.f) : 2000.f;
		}
		const float UserF = CVarJetDofFStop.GetValueOnGameThread();
		PP.DepthOfFieldFocalDistance = Focus;
		PP.DepthOfFieldFstop = UserF > 0.f ? UserF : (bCockpit ? 2.8f : 4.f);
		PP.DepthOfFieldMinFstop = FMath::Min(1.2f, PP.DepthOfFieldFstop);
	}

	if (PanelLight)
	{
		const float Cd = PanelLightCandela * FMath::Lerp(5.f,0.025f,Night) * FMath::Max(CVarJetPanelLight.GetValueOnGameThread(), 0.f);
		PanelLight->SetVisibility(Cd > 0.01f);
		if (!FMath::IsNearlyEqual(PanelLight->Intensity, Cd))
		{
			PanelLight->SetIntensity(Cd);
		}
	}
}

void UJetViewComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	RefreshIn -= DeltaTime;
	if (Mode == TEXT("cockpit") && RefreshIn <= 0.f)
	{
		DrawPanel();
		RefreshIn = 0.1f;
	}
	Place();
	UpdateLook();
}
