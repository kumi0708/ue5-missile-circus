#pragma once
#include "Camera/MCRig.h"
#include "Core/DemoClock.h"
#include "Core/MCSettings.h"
#include "Diagnostics/MCCapture.h"
#include "Diagnostics/MCFrameStats.h"
#include "GameFramework/PlayerController.h"
#include "MCController.generated.h"

class AMCStage; class SMCUi; class UMCMusic;

enum class EMCUi : uint8 { Film, Explore, Studio };

struct FMCBookmark { FString Name; double Time; int32 View; FMCTarget Target; FMCCamera Cam; };

/** Owns the session: clock, camera, stage, sound, interface and the command-line harness. */
UCLASS()
class AMCController : public APlayerController
{
	GENERATED_BODY()
public:
	AMCController();
	virtual void BeginPlay() override; virtual void EndPlay(const EEndPlayReason::Type R) override; virtual void PlayerTick(float Dt) override;

	FDemoClock Clock; FMCSettings Settings; FMCRig Rig; FMCFrameStats Frames; FMCCapture Capture; TArray<FMCBookmark> Bookmarks;
	UPROPERTY() TObjectPtr<AMCStage> Stage; UPROPERTY() TObjectPtr<UMCMusic> Music;
	EMCUi Ui = EMCUi::Film; bool bHud = true, bPhoto = false, bPhotoClean = false, bMenu = false, bAbout = false, bTitle = true, bAuto = false; float PhotoExposure = 0, PhotoRoll = 0, PhotoFocus = 0;
	double LastInput = 0; FString Toast; double ToastUntil = 0; bool bReady = false;

	void Say(const FString& Text, double Seconds = 2.2);
	bool En() const { return Settings.bEnglish; }
	void SetView(EMCView V); void SetTarget(FMCTarget T); void SetUi(EMCUi M); void TogglePlay(); void SeekTo(double T); void Jump(double T); void StepTime(double D); void SetRate(double R); void SetQuality(int32 Q); void SetPhoto(bool b); void SaveSettings(); void ToggleFullscreen(); void SetCel(bool b);
	void Screenshot(); void AddBookmark(); void GotoBookmark(int32 i); void ExportDiagnostics(bool bClipboard); void Quit(); void StartFilm(double From);
	void Shake() { LastInput = FPlatformTime::Seconds(); }

private:
	void ReadInput(double Real, FMCRig::FInput& I); void ReadCommandLine(); void Harness(double Real); void ApplyShot(const FMCShotRequest& R); void Finish(int32 Code, const FString& Why); void AutoQuality(); FString ShotMeta() const; void LoadBookmarks(); void SaveBookmarks() const;
	bool bLook = false; FVector2D LastMouse = FVector2D::ZeroVector; uint32 SeenJump = 0; double LastReal = 0, Boot = 0; int32 FrameNo = 0, SlowWindows = 0; double LastAuto = 0;
	TSharedPtr<SMCUi> Widget;

	// command-line harness
	TArray<FMCShotRequest> Plan; int32 PlanAt = 0, Wait = 0; bool bShotPending = false; int32 Failures = 0;
	FString BenchFile; double BenchFor = 0, BenchWarm = 0, BenchStart = -1; TArray<float> BenchMs, BenchGpu; TArray<FString> BenchCsv; bool bAutoExit = false; double ExitAt = -1; bool bSelfTest = false; int32 TestStep = 0;
	double LoopFor = 0, NextLog = 0; bool bQuitting = false;
	bool SelfTest();
};
