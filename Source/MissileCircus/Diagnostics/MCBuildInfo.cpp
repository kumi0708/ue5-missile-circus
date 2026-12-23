#include "Diagnostics/MCBuildInfo.h"
#include "Dom/JsonObject.h"
#include "DynamicRHI.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "Misc/EngineVersion.h"
#include "RHI.h"
#include "UnrealClient.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#if __has_include("BuildInfo.gen.h")
#include "BuildInfo.gen.h"
#else
#define MC_VERSION "1.0.0"
#define MC_COMMIT "unknown"
#define MC_BUILD_UTC "unknown"
#define MC_MSVC "unknown"
#define MC_SDK "unknown"
#define MC_BUILD_OS "unknown"
#define MC_DIRTY 1
#endif

namespace MCBuildInfo
{
static FString Str(const char* S) { return FString(UTF8_TO_TCHAR(S)); }
FString Version() { return Str(MC_VERSION); }
FString Gpu() { FString G = GRHIAdapterName; G.TrimStartAndEndInline(); return G.IsEmpty() ? TEXT("unknown") : G; }
FString Cpu() { FString G = FPlatformMisc::GetCPUBrand(); G.TrimStartAndEndInline(); return G; }
FString Rhi() { return FString::Printf(TEXT("%s (%s)"), GDynamicRHI ? GDynamicRHI->GetName() : TEXT("none"), GMaxRHIFeatureLevel == ERHIFeatureLevel::SM6 ? TEXT("SM6") : TEXT("SM5")); }
FString WindowsVersion() { FString A, B; FPlatformMisc::GetOSVersions(A, B); return B.IsEmpty() ? A : A + TEXT(" ") + B; }
static FString Commit() { return Str(MC_COMMIT) + (MC_DIRTY ? TEXT("+") : TEXT("")); }
FString Short() { const FEngineVersion& V = FEngineVersion::Current(); return FString::Printf(TEXT("v%s  %s  UE %d.%d.%d  %s"), *Version(), *Commit(), V.GetMajor(), V.GetMinor(), V.GetPatch(), LexToString(FApp::GetBuildConfiguration())); }
FString Overlay2(bool bEn, int32 Q) { static const TCHAR* N[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Ultra") }; return FString::Printf(TEXT("%s  %s  %s"), *Rhi(), *Gpu(), N[FMath::Clamp(Q, 0, 3)]); }
TArray<FRow> Build(bool E)
{
	return { { E ? TEXT("Version") : TEXT("バージョン"), Version() }, { E ? TEXT("Git commit") : TEXT("Gitコミット"), Commit() + (MC_DIRTY ? (E ? TEXT("  (+ = local changes)") : TEXT("  (+ = 未コミットの変更あり)")) : TEXT("")) }, { E ? TEXT("Built (UTC)") : TEXT("ビルド日時 (UTC)"), Str(MC_BUILD_UTC) },
		{ E ? TEXT("Engine") : TEXT("エンジン"), FString(TEXT("Unreal Engine ")) + FEngineVersion::Current().ToString() }, { E ? TEXT("Configuration") : TEXT("ビルド構成"), FString::Printf(TEXT("%s / Win64"), LexToString(FApp::GetBuildConfiguration())) },
		{ E ? TEXT("Compiler") : TEXT("コンパイラ"), Str(MC_MSVC) }, { E ? TEXT("Windows SDK") : TEXT("Windows SDK"), Str(MC_SDK) }, { E ? TEXT("Build OS") : TEXT("ビルドOS"), Str(MC_BUILD_OS) } };
}
TArray<FRow> Runtime(bool E, FIntPoint In)
{
	const FPlatformMemoryStats M = FPlatformMemory::GetStats(); FTextureMemoryStats T; if (GDynamicRHI) RHIGetTextureMemoryStats(T); FIntPoint V(0, 0); if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport) V = GEngine->GameViewport->Viewport->GetSizeXY();
	return { { TEXT("OS"), WindowsVersion() }, { TEXT("CPU"), FString::Printf(TEXT("%s (%d/%d)"), *Cpu(), FPlatformMisc::NumberOfCores(), FPlatformMisc::NumberOfCoresIncludingHyperthreads()) }, { TEXT("GPU"), Gpu() }, { E ? TEXT("Driver") : TEXT("ドライバー"), GRHIAdapterUserDriverVersion.IsEmpty() ? TEXT("unknown") : GRHIAdapterUserDriverVersion }, { TEXT("RHI"), Rhi() },
		{ E ? TEXT("Video memory") : TEXT("ビデオメモリ"), T.DedicatedVideoMemory > 0 ? FString::Printf(TEXT("%.1f GB"), T.DedicatedVideoMemory / 1073741824.0) : FString(TEXT("unknown")) }, { E ? TEXT("Memory in use") : TEXT("使用メモリ"), FString::Printf(TEXT("%.2f / %.1f GB"), M.UsedPhysical / 1073741824.0, M.TotalPhysical / 1073741824.0) },
		{ E ? TEXT("Output") : TEXT("出力解像度"), FString::Printf(TEXT("%d x %d"), V.X, V.Y) }, { E ? TEXT("Internal") : TEXT("内部解像度"), In.X ? FString::Printf(TEXT("%d x %d"), In.X, In.Y) : FString(TEXT("unknown")) } };
}
TArray<FRow> Architecture(bool E)
{
	return { { E ? TEXT("Time") : TEXT("時間"), E ? TEXT("DemoClock: one double, seekable both ways") : TEXT("DemoClock: 両方向にシークできる唯一の時刻") }, { E ? TEXT("Choreography") : TEXT("振付"), E ? TEXT("FMCShow: seeded closed-form curves, no simulation state") : TEXT("FMCShow: シード固定の閉形式の曲線。蓄積状態なし") },
		{ E ? TEXT("Smoke") : TEXT("煙"), E ? TEXT("Compute-evaluated puffs, counting sort, 8-slice deep opacity shadows") : TEXT("Compute評価の煙粒 + カウンティングソート + 8層の深度別不透明度シャドウ") }, { E ? TEXT("Clouds") : TEXT("雲"), E ? TEXT("Ray-marched procedural volumes with temporal upsampling and a froxel volume") : TEXT("手続き生成ボリュームのレイマーチ + 時間方向アップサンプル + フロクセル") },
		{ E ? TEXT("Solids") : TEXT("機体"), E ? TEXT("C++ generated meshes, HLSL panel materials, virtual shadow maps") : TEXT("C++生成メッシュ + HLSLパネル材質 + 仮想シャドウマップ") }, { E ? TEXT("Frame") : TEXT("フレーム"), E ? TEXT("UE deferred renderer, custom RDG passes before DOF, TSR") : TEXT("UEディファード + DOF前の独自RDGパス + TSR") },
		{ E ? TEXT("Sound") : TEXT("音"), E ? TEXT("All sound synthesised at start-up, played by the demo clock") : TEXT("起動時に全音を合成し、DemoClockに追従して再生") }, { E ? TEXT("Interface") : TEXT("UI"), E ? TEXT("Slate, no image assets") : TEXT("Slate。画像アセットなし") }, { E ? TEXT("External assets") : TEXT("外部素材"), E ? TEXT("None") : TEXT("なし") } };
}
TSharedRef<FJsonObject> ToJson(FIntPoint In)
{
	auto J = MakeShared<FJsonObject>(); auto Put = [&](const TCHAR* N, const TArray<FRow>& R) { auto O = MakeShared<FJsonObject>(); for (const FRow& X : R) O->SetStringField(X.Key, X.Value); J->SetObjectField(N, O); }; Put(TEXT("build"), Build(true)); Put(TEXT("runtime"), Runtime(true, In)); Put(TEXT("architecture"), Architecture(true)); return J;
}
}
