#include "Core/MCSettings.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

FString FMCSettings::Dir() { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("MissileCircus")); }

template <typename FB, typename FI, typename FF> static void Visit(FMCSettings& S, FB&& B, FI&& I, FF&& F)
{
	I(TEXT("quality"), S.Quality); B(TEXT("autoQuality"), S.bAutoQuality); B(TEXT("cel"), S.bCel); B(TEXT("english"), S.bEnglish); B(TEXT("vsync"), S.bVSync); B(TEXT("fullscreen"), S.bFullscreen); I(TEXT("fpsLimit"), S.FpsLimit); B(TEXT("shake"), S.bShake); B(TEXT("reduceFlash"), S.bReduceFlash);
	B(TEXT("motionBlur"), S.bMotionBlur); B(TEXT("horizonLock"), S.bHorizonLock); B(TEXT("invertY"), S.bInvertY); B(TEXT("loop"), S.bLoop); B(TEXT("keepPlaying"), S.bKeepPlayingOnJump); B(TEXT("spatial"), S.bSpatial); B(TEXT("autoHide"), S.bAutoHide); B(TEXT("seenIntro"), S.bSeenIntro);
	F(TEXT("mouse"), S.MouseSpeed, .1f, 4); F(TEXT("move"), S.MoveSpeed, .1f, 8); F(TEXT("bloom"), S.Bloom, 0, 2); F(TEXT("grain"), S.Grain, 0, 1); F(TEXT("vignette"), S.Vignette, 0, 2); F(TEXT("chromatic"), S.Chromatic, 0, 2); F(TEXT("fisheye"), S.Fisheye, 0, .5f); F(TEXT("dof"), S.Dof, 0, 1);
	F(TEXT("master"), S.Master, 0, 1); F(TEXT("music"), S.Music, 0, 1); F(TEXT("sfx"), S.Sfx, 0, 1); F(TEXT("ambient"), S.Ambient, 0, 1);
}
void FMCSettings::Load()
{
	FString Text; TSharedPtr<FJsonObject> J; if (!FFileHelper::LoadFileToString(Text, *(Dir() / TEXT("settings.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) return;
	Visit(*this, [&](const TCHAR* N, bool& V) { J->TryGetBoolField(N, V); }, [&](const TCHAR* N, int32& V) { J->TryGetNumberField(N, V); }, [&](const TCHAR* N, float& V, float A, float B) { double D; if (J->TryGetNumberField(N, D)) V = FMath::Clamp(float(D), A, B); });
	Quality = FMath::Clamp(Quality, 0, 3); FpsLimit = FMath::Clamp(FpsLimit, 0, 240);
}
bool FMCSettings::Save() const
{
	auto J = MakeShared<FJsonObject>(); FMCSettings C = *this;
	Visit(C, [&](const TCHAR* N, bool& V) { J->SetBoolField(N, V); }, [&](const TCHAR* N, int32& V) { J->SetNumberField(N, V); }, [&](const TCHAR* N, float& V, float, float) { J->SetNumberField(N, V); });
	FString Text; FJsonSerializer::Serialize(J, TJsonWriterFactory<>::Create(&Text)); return FFileHelper::SaveStringToFile(Text, *(Dir() / TEXT("settings.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

FMCQuality FMCSettings::Preset(int32 Q)
{
	FMCQuality P;
	if (Q == 0) { P.MaxPuffs = 20000; P.MaxAlive = 120000; P.SmokeScale = .40f; P.CloudScale = .35f; P.KeepFar = .10f; P.CloudSteps = 40; P.CloudLightSteps = 3; P.InfinityCurves = 300; P.InfinitySegments = 144; P.bCloudShadows = false; }
	else if (Q == 1) { P.MaxPuffs = 60000; P.MaxAlive = 240000; P.SmokeScale = .50f; P.CloudScale = .45f; P.KeepFar = .20f; P.CloudSteps = 56; P.CloudLightSteps = 4; P.InfinityCurves = 560; P.InfinitySegments = 192; }
	else if (Q == 2) { P.MaxPuffs = 150000; P.MaxAlive = 500000; P.SmokeScale = .65f; P.CloudScale = .60f; P.KeepFar = .35f; P.CloudSteps = 72; P.CloudLightSteps = 5; P.InfinityCurves = 900; P.InfinitySegments = 256; }
	else { P.MaxPuffs = 300000; P.MaxAlive = 900000; P.SmokeScale = .85f; P.CloudScale = .80f; P.KeepFar = .60f; P.CloudSteps = 110; P.CloudLightSteps = 6; P.InfinityCurves = 1500; P.InfinitySegments = 320; }
	return P;
}
float FMCSettings::Density(int32 Q) { static const float D[] = { .24f, .49f, 1.f, 1.88f }; return D[FMath::Clamp(Q, 0, 3)]; }
int32 FMCSettings::MaxCraft(int32 Q) { static const int32 N[] = { 200, 400, 800, 1500 }; return N[FMath::Clamp(Q, 0, 3)]; }

void FMCSettings::ApplyEngine() const
{
	auto Set = [](const TCHAR* N, float V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) C->Set(V, ECVF_SetByGameOverride); };
	static const float Sp[] = { 50, 58, 67, 83 }; Set(TEXT("r.ScreenPercentage"), Sp[Quality]);
	Set(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), Quality >= 2 ? -.5f : 1.f); Set(TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional"), Quality >= 2 ? 6 : 3); Set(TEXT("r.Shadow.Virtual.MaxPhysicalPages"), Quality >= 2 ? 1536 : 1024);
	Set(TEXT("r.TSR.History.ScreenPercentage"), Quality == 3 ? 200 : 100); Set(TEXT("r.AmbientOcclusionLevels"), Quality == 0 ? 0 : 2); Set(TEXT("r.BloomQuality"), Quality == 0 ? 3 : 5); Set(TEXT("r.DepthOfFieldQuality"), Quality == 0 ? 0 : Quality < 3 ? 1 : 2); Set(TEXT("r.MotionBlurQuality"), bMotionBlur ? (Quality < 2 ? 2 : 3) : 0);
	Set(TEXT("r.SSR.Quality"), Quality < 3 ? 0 : 2); Set(TEXT("r.SkyLight.RealTimeReflectionCapture.TimeSlice"), 1); Set(TEXT("r.VSync"), bVSync); Set(TEXT("t.MaxFPS"), FpsLimit); Set(TEXT("r.StaticMeshLODDistanceScale"), Quality == 0 ? 1.6f : Quality == 1 ? 1.2f : 1.f);
	if (GEngine) if (UGameUserSettings* U = GEngine->GetGameUserSettings()) U->SetVSyncEnabled(bVSync);
}
