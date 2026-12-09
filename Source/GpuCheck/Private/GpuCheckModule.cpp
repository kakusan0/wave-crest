// GPU の確認（インストーラ I-d）：GPU の無いパソコンでは、エンジンが何も言わずに終わってしまう（Windows Sandbox で確認）。
// 描画の準備より前（LoadingPhase EarliestPossible）に、DirectX 12 で使える本物の GPU があるかを調べ、無ければ案内を出して終わる。
// 調べない：-nogpucheck・-warp・-nullrhi、コマンドレット（-run=）。
#include "Modules/ModuleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <dxgi1_4.h>
#include <d3d12.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace GpuCheck
{
	// DirectX 12（機能レベル 11.0 以上）を作れるハードウェアの GPU が 1 つでもあれば true。説明用にその名前を返す。
	static bool HasD3D12Gpu(FString& OutNames)
	{
		HMODULE Dxgi = ::LoadLibraryW(L"dxgi.dll");
		HMODULE D3D12 = ::LoadLibraryW(L"d3d12.dll");
		if (!Dxgi || !D3D12) return false;
		using FCreateFactory = HRESULT(WINAPI*)(REFIID, void**);
		using FCreateDevice = HRESULT(WINAPI*)(IUnknown*, D3D_FEATURE_LEVEL, REFIID, void**);
		FCreateFactory CreateFactory = (FCreateFactory)(void*)::GetProcAddress(Dxgi, "CreateDXGIFactory1");
		FCreateDevice CreateDevice = (FCreateDevice)(void*)::GetProcAddress(D3D12, "D3D12CreateDevice");
		if (!CreateFactory || !CreateDevice) return false;
		IDXGIFactory1* Factory = nullptr;
		if (FAILED(CreateFactory(__uuidof(IDXGIFactory1), (void**)&Factory)) || !Factory) return false;
		bool bFound = false;
		IDXGIAdapter1* Adapter = nullptr;
		for (UINT i = 0; Factory->EnumAdapters1(i, &Adapter) != DXGI_ERROR_NOT_FOUND; ++i)
		{
			DXGI_ADAPTER_DESC1 Desc;
			if (SUCCEEDED(Adapter->GetDesc1(&Desc)))
			{
				const bool bSoftware = (Desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0 || Desc.VendorId == 0x1414; // Microsoft Basic Render Driver
				if (!bSoftware)
				{
					OutNames += FString::Printf(TEXT("%s%s"), OutNames.IsEmpty() ? TEXT("") : TEXT(", "), Desc.Description);
					if (SUCCEEDED(CreateDevice(Adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), nullptr))) bFound = true;
				}
			}
			Adapter->Release();
		}
		Factory->Release();
		return bFound;
	}
}
#endif

class FGpuCheckModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
#if PLATFORM_WINDOWS && !WITH_EDITOR
		const TCHAR* Cmd = FCommandLine::Get();
		if (FParse::Param(Cmd, TEXT("nogpucheck")) || FParse::Param(Cmd, TEXT("warp")) || FParse::Param(Cmd, TEXT("nullrhi"))) return;
		FString Run;
		if (FParse::Value(Cmd, TEXT("-run="), Run)) return;
		FString Names;
		if (GpuCheck::HasD3D12Gpu(Names)) return;
		const bool bJa = PRIMARYLANGID(::GetUserDefaultUILanguage()) == LANG_JAPANESE;
		FString Msg = bJa
			? TEXT("WAVE CREST を動かせる GPU（DirectX 12 に対応したグラフィックス）が見つかりませんでした。\n\n")
			  TEXT("・ドライバーを最新にしてから、もう一度起動してください。\n")
			  TEXT("・GPU の無いパソコンや仮想マシンでは遊べません。")
			: TEXT("WAVE CREST could not find a GPU that supports DirectX 12.\n\n")
			  TEXT("- Update your graphics driver and start the game again.\n")
			  TEXT("- The game does not run on a PC without a GPU, or over Remote Desktop / in a virtual machine.");
		if (!Names.IsEmpty()) Msg += (bJa ? FString(TEXT("\n\n見つかった GPU：")) : FString(TEXT("\n\nGPU found: "))) + Names;
		::MessageBoxW(nullptr, *Msg, TEXT("WAVE CREST"), MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
		FPlatformMisc::RequestExit(true, TEXT("GpuCheck"));
#endif
	}
};

IMPLEMENT_MODULE(FGpuCheckModule, GpuCheck)
