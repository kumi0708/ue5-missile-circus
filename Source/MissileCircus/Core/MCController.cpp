#include "Core/MCController.h"
#include "Audio/MCMusic.h"
#include "Core/MCStage.h"
#include "Diagnostics/MCBuildInfo.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "HAL/PlatformSplash.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UI/SMCUi.h"

DEFINE_LOG_CATEGORY_STATIC(LogMC, Log, All);

static FString ToText(const TSharedRef<FJsonObject>& J) { FString S; FJsonSerializer::Serialize(J, TJsonWriterFactory<>::Create(&S)); return S; }
static FString Stamp() { return FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")); }

AMCController::AMCController() { PrimaryActorTick.bCanEverTick = true; bShowMouseCursor = true; bAutoManageActiveCameraTarget = false; Music = CreateDefaultSubobject<UMCMusic>(TEXT("Music")); }

void AMCController::BeginPlay()
{
	Super::BeginPlay(); Boot = LastReal = LastInput = FPlatformTime::Seconds(); Settings.Load(); ReadCommandLine(); LoadBookmarks();
	FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false); Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); SetInputMode(Mode);
	Stage = GetWorld()->SpawnActor<AMCStage>(); if (!Stage || !Stage->Setup(Settings)) { Finish(2, TEXT("stage setup failed")); return; }
	SetViewTarget(Stage); Clock.bLoop = Settings.bLoop; Rig.bHorizonLock = Settings.bHorizonLock; Music->Begin(&Stage->GetShow());
	if (GEngine && GEngine->GameViewport) { Widget = SNew(SMCUi).Owner(this); GEngine->GameViewport->AddViewportWidgetContent(Widget.ToSharedRef(), 10); }
	if (Settings.bFullscreen && !bAuto) { Settings.bFullscreen = false; ToggleFullscreen(); }
}
void AMCController::EndPlay(const EEndPlayReason::Type R)
{
	if (Widget && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Widget.ToSharedRef()); Widget.Reset(); if (!bAuto) Settings.Save(); Super::EndPlay(R);
}

void AMCController::ReadCommandLine()
{
	const TCHAR* C = FCommandLine::Get(); FString S; double D = 0; int32 N = 0; auto Has = [&](const TCHAR* K) { return FParse::Param(C, K); };
	if (FParse::Value(C, TEXT("DemoQuality="), S)) { static const TCHAR* Names[] = { TEXT("low"), TEXT("medium"), TEXT("high"), TEXT("ultra") }; for (int32 i = 0; i < 4; i++) if (S.Equals(Names[i], ESearchCase::IgnoreCase) || S == FString::FromInt(i)) Settings.Quality = i; }
	if (FParse::Value(C, TEXT("DemoStyle="), S)) Settings.bCel = S.Equals(TEXT("cel"), ESearchCase::IgnoreCase);
	if (FParse::Value(C, TEXT("DemoLang="), S)) Settings.bEnglish = S.StartsWith(TEXT("en"));
	if (FParse::Value(C, TEXT("DemoChapter="), N) && FMCShow::Chapters().IsValidIndex(N - 1)) { Clock.Time = FMCShow::Chapters()[N - 1].Start; Clock.bPlaying = true; bTitle = false; }
	if (FParse::Value(C, TEXT("DemoTime="), D)) { Clock.Time = FMath::Clamp(D, 0.0, FDemoClock::Duration); Clock.bPlaying = true; bTitle = false; }
	if (Has(TEXT("DemoPaused"))) Clock.bPlaying = false; else if (Has(TEXT("DemoPlay"))) { Clock.bPlaying = true; bTitle = false; }
	if (FParse::Value(C, TEXT("DemoUI="), S)) { bHud = !S.Equals(TEXT("hidden"), ESearchCase::IgnoreCase); Ui = S.Equals(TEXT("studio"), ESearchCase::IgnoreCase) ? EMCUi::Studio : S.Equals(TEXT("explore"), ESearchCase::IgnoreCase) ? EMCUi::Explore : EMCUi::Film; bTitle = false; }
	if (FParse::Value(C, TEXT("DemoCamera="), S)) { static const TCHAR* Names[] = { TEXT("director"), TEXT("free"), TEXT("follow"), TEXT("orbit"), TEXT("trail"), TEXT("overview") }; for (int32 i = 0; i < 6; i++) if (S.Equals(Names[i], ESearchCase::IgnoreCase)) Rig.View = EMCView(i); }
	bAutoExit = Has(TEXT("DemoAutoExit"));
	if (FParse::Value(C, TEXT("DemoCapturePlan="), S)) { FString Out; if (!FParse::Value(C, TEXT("DemoCaptureDir="), Out)) Out = FMCSettings::Dir() / TEXT("Captures"); if (!FMCShotRequest::LoadPlan(S, Out, Plan)) { UE_LOG(LogMC, Error, TEXT("Cannot read capture plan")); Failures++; bAutoExit = true; ExitAt = 1; } }
	else if (FParse::Value(C, TEXT("DemoCapture="), S)) { FMCShotRequest R; R.File = S; R.Name = FPaths::GetBaseFilename(S); R.Time = Clock.Time; R.bCel = Settings.bCel; R.bUI = bHud; Plan.Add(R); }
	if (FParse::Value(C, TEXT("DemoBenchmark="), BenchFile)) { BenchFor = 30; BenchWarm = 30; FParse::Value(C, TEXT("DemoDuration="), BenchFor); FParse::Value(C, TEXT("DemoWarmup="), BenchWarm); }
	else if (FParse::Value(C, TEXT("DemoDuration="), LoopFor)) { Clock.bLoop = Settings.bLoop = true; }
	bSelfTest = Has(TEXT("DemoSelfTest")); bAuto = Plan.Num() || !BenchFile.IsEmpty() || LoopFor > 0 || bSelfTest || bAutoExit; if (bAuto) { bTitle = false; Settings.bAutoQuality = false; Settings.bSeenIntro = true; if (!BenchFile.IsEmpty()) { Settings.bVSync = false; Settings.FpsLimit = 0; } if (Plan.Num()) { Settings.bShake = true; } }
}

void AMCController::Say(const FString& T, double S) { Toast = T; ToastUntil = FPlatformTime::Seconds() + S; }
void AMCController::SetView(EMCView V)
{
	if (bPhoto && V == EMCView::Director) SetPhoto(false); Rig.SetView(V, Stage->GetShow(), FDemoClock::World(Clock.Time));
	if (V != EMCView::Director && Ui == EMCUi::Film) Ui = EMCUi::Explore;
	if (Rig.bLostTarget) { Say(En() ? TEXT("No trail is flying right now") : TEXT("今は飛んでいる軌跡がありません")); Rig.bLostTarget = false; }
}
void AMCController::SetTarget(FMCTarget T) { Rig.SetTarget(T, Stage->GetShow(), FDemoClock::World(Clock.Time)); if (Ui == EMCUi::Film) Ui = EMCUi::Explore; }
void AMCController::SetUi(EMCUi M) { Ui = M; bHud = true; if (M == EMCUi::Film && Rig.View != EMCView::Director) SetView(EMCView::Director); }
void AMCController::TogglePlay() { Clock.Toggle(); }
void AMCController::SeekTo(double T) { Clock.Seek(T); }
void AMCController::Jump(double T) { Clock.Seek(T); Clock.JumpSerial++; if (Settings.bKeepPlayingOnJump) Clock.bPlaying = true; }
void AMCController::StepTime(double D) { Clock.Step(D); }
void AMCController::SetRate(double R) { Clock.Rate = R; Say(FString::Printf(TEXT("%gx"), R), 1.2); }
void AMCController::SetQuality(int32 Q) { Settings.Quality = FMath::Clamp(Q, 0, 3); Stage->ApplySettings(Settings); Clock.JumpSerial++; }
void AMCController::SetCel(bool b) { Settings.bCel = b; Clock.JumpSerial++; }
void AMCController::SaveSettings() { Clock.bLoop = Settings.bLoop; Rig.bHorizonLock = Settings.bHorizonLock; Stage->ApplySettings(Settings); if (!bAuto) Settings.Save(); }
void AMCController::SetPhoto(bool b) { if (b == bPhoto) return; if (b) { Clock.bPlaying = false; if (Rig.View == EMCView::Director) { Rig.SetView(EMCView::Free, Stage->GetShow(), FDemoClock::World(Clock.Time)); if (Ui == EMCUi::Film) Ui = EMCUi::Explore; } PhotoExposure = PhotoRoll = 0; } bPhoto = b; }
void AMCController::StartFilm(double From) { bTitle = false; Settings.bSeenIntro = true; SetView(EMCView::Director); Ui = EMCUi::Film; Clock.bReverse = false; Clock.Rate = 1; Clock.Seek(From); Clock.JumpSerial++; Clock.bPlaying = true; Shake(); }
void AMCController::ToggleFullscreen()
{
	Settings.bFullscreen = !Settings.bFullscreen; UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr; if (!U) return; const FIntPoint Desk = U->GetDesktopResolution();
	U->SetFullscreenMode(Settings.bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed); U->SetScreenResolution(Settings.bFullscreen ? Desk : FIntPoint(FMath::Min(1600, Desk.X * 9 / 10), FMath::Min(900, Desk.Y * 9 / 10))); U->ApplyResolutionSettings(false);
}
FString AMCController::ShotMeta() const
{
	auto J = MCBuildInfo::ToJson(FMCRenderer::GetStats().Internal); auto D = MakeShared<FJsonObject>(); D->SetNumberField(TEXT("time"), Clock.Time); D->SetNumberField(TEXT("view"), int32(Rig.View)); D->SetNumberField(TEXT("shot"), Rig.Now.Shot); D->SetNumberField(TEXT("fov"), Rig.Now.Fov); D->SetStringField(TEXT("position_m"), Rig.Now.P.ToString()); D->SetStringField(TEXT("rotation"), Rig.Now.Q.Rotator().ToString()); D->SetStringField(TEXT("style"), Settings.bCel ? TEXT("cel") : TEXT("cinematic")); D->SetNumberField(TEXT("quality"), Settings.Quality); D->SetNumberField(TEXT("seed"), FMCShow::Seed); J->SetObjectField(TEXT("shot"), D); return ToText(J);
}
void AMCController::Screenshot()
{
	const FString F = FMCSettings::Dir() / TEXT("Screenshots") / FString::Printf(TEXT("MissileCircus_%s_%06.2fs.png"), *Stamp(), Clock.Time); if (bPhoto) bPhotoClean = true;
	if (!Capture.Request(F, false, ShotMeta(), [this](bool bOk, const FString& P) { bPhotoClean = false; Say(bOk ? (En() ? TEXT("Saved: ") : TEXT("保存しました: ")) + FPaths::GetCleanFilename(P) : FString(En() ? TEXT("Could not save the picture") : TEXT("画像を保存できませんでした")), 3.5); })) bPhotoClean = false;
}
void AMCController::ExportDiagnostics(bool bClip)
{
	auto J = MCBuildInfo::ToJson(FMCRenderer::GetStats().Internal); const auto S = Frames.Recent(); auto P = MakeShared<FJsonObject>(); P->SetNumberField(TEXT("frames"), S.Frames); P->SetNumberField(TEXT("average_fps"), S.AvgFps); P->SetNumberField(TEXT("low_1_percent_fps"), S.Low1Fps); P->SetNumberField(TEXT("p95_ms"), S.P95); P->SetNumberField(TEXT("gpu_ms"), Frames.GpuMs); J->SetObjectField(TEXT("performance"), P); const FString T = ToText(J);
	if (bClip) { FPlatformApplicationMisc::ClipboardCopy(*T); Say(En() ? TEXT("Copied") : TEXT("コピーしました")); }
	else { const FString F = FMCSettings::Dir() / TEXT("Diagnostics") / (Stamp() + TEXT(".json")); const bool bOk = FFileHelper::SaveStringToFile(T, *F, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); Say(bOk ? (En() ? TEXT("Saved: ") : TEXT("保存しました: ")) + FPaths::GetCleanFilename(F) : FString(En() ? TEXT("Could not save") : TEXT("保存できませんでした")), 3); }
}
void AMCController::Quit() { UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); }

void AMCController::AddBookmark() { FMCBookmark B; B.Name = FString::Printf(TEXT("%d:%05.2f"), int32(Clock.Time) / 60, FMath::Fmod(Clock.Time, 60.0)); B.Time = Clock.Time; B.View = int32(Rig.View); B.Target = Rig.Target; B.Cam = Rig.Now; if (Bookmarks.Num() >= 24) Bookmarks.RemoveAt(0); Bookmarks.Add(B); SaveBookmarks(); Say((En() ? TEXT("Bookmarked ") : TEXT("ブックマーク ")) + B.Name); }
void AMCController::GotoBookmark(int32 i) { if (!Bookmarks.IsValidIndex(i)) return; const FMCBookmark B = Bookmarks[i]; Clock.bPlaying = false; Clock.Seek(B.Time); Clock.JumpSerial++; Rig.Target = B.Target; Rig.Now = B.Cam; const EMCView V = EMCView(B.View); SetView(V == EMCView::Director ? V : EMCView::Free); }
void AMCController::SaveBookmarks() const
{
	if (bAuto) return; TArray<TSharedPtr<FJsonValue>> A; for (const FMCBookmark& B : Bookmarks) { auto J = MakeShared<FJsonObject>(); J->SetStringField(TEXT("n"), B.Name); J->SetNumberField(TEXT("t"), B.Time); J->SetNumberField(TEXT("v"), B.View); J->SetStringField(TEXT("p"), B.Cam.P.ToString()); J->SetStringField(TEXT("q"), B.Cam.Q.ToString()); J->SetNumberField(TEXT("f"), B.Cam.Fov); A.Add(MakeShared<FJsonValueObject>(J)); }
	auto R = MakeShared<FJsonObject>(); R->SetArrayField(TEXT("bookmarks"), A); FFileHelper::SaveStringToFile(ToText(R), *(FMCSettings::Dir() / TEXT("bookmarks.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
void AMCController::LoadBookmarks()
{
	FString T; TSharedPtr<FJsonObject> J; if (!FFileHelper::LoadFileToString(T, *(FMCSettings::Dir() / TEXT("bookmarks.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) || !J) return; const TArray<TSharedPtr<FJsonValue>>* A; if (!J->TryGetArrayField(TEXT("bookmarks"), A)) return;
	for (const auto& V : *A) { const TSharedPtr<FJsonObject>* O; if (!V->TryGetObject(O)) continue; FMCBookmark B; FString P, Q; double Tm = 0, F = 60; int32 Vw = 1; (*O)->TryGetStringField(TEXT("n"), B.Name); (*O)->TryGetNumberField(TEXT("t"), Tm); (*O)->TryGetNumberField(TEXT("v"), Vw); (*O)->TryGetNumberField(TEXT("f"), F); (*O)->TryGetStringField(TEXT("p"), P); (*O)->TryGetStringField(TEXT("q"), Q); B.Time = FMath::Clamp(Tm, 0.0, 180.0); B.View = FMath::Clamp(Vw, 0, 5); B.Cam.Fov = FMath::Clamp(F, 5.0, 120.0); if (B.Cam.P.InitFromString(P) && B.Cam.Q.InitFromString(Q) && !B.Cam.P.ContainsNaN()) { B.Cam.Q.Normalize(); Bookmarks.Add(B); } }
}

void AMCController::ReadInput(double Real, FMCRig::FInput& I)
{
	auto Hit = [&](const FKey& K) { return WasInputKeyJustPressed(K); }; auto Down = [&](const FKey& K) { return IsInputKeyDown(K); }; const bool bShift = Down(EKeys::LeftShift) || Down(EKeys::RightShift), bCtrl = Down(EKeys::LeftControl) || Down(EKeys::RightControl);
	float MX = 0, MY = 0; GetMousePosition(MX, MY); const FVector2D M(MX, MY); if (M != LastMouse) { Shake(); } LastMouse = M;
	if (Hit(EKeys::F11)) ToggleFullscreen(); if (Hit(EKeys::P)) Screenshot(); if (Hit(EKeys::F1) || Hit(EKeys::Escape) || Hit(EKeys::Gamepad_Special_Right)) { if (bAbout) bAbout = false; else if (bPhoto && !Hit(EKeys::F1)) SetPhoto(false); else bMenu = !bMenu; Shake(); }
	if (bTitle) { if (Hit(EKeys::SpaceBar) || Hit(EKeys::Enter) || Hit(EKeys::Gamepad_FaceButton_Bottom)) StartFilm(0); return; }
	if (Hit(EKeys::H) || Hit(EKeys::Gamepad_FaceButton_Top)) { bHud = !bHud; if (!bHud) Say(En() ? TEXT("H: show interface") : TEXT("H: UIを表示"), 1.6); }
	if (Hit(EKeys::SpaceBar) || Hit(EKeys::Gamepad_FaceButton_Bottom)) { TogglePlay(); Shake(); }
	// Repeats while held, after a short delay
	static double Held = 0; const bool bL = Down(EKeys::Left) || Down(EKeys::Gamepad_DPad_Left), bR = Down(EKeys::Right) || Down(EKeys::Gamepad_DPad_Right), bNew = Hit(EKeys::Left) || Hit(EKeys::Right) || Hit(EKeys::Gamepad_DPad_Left) || Hit(EKeys::Gamepad_DPad_Right);
	if (bNew) Held = 0; else if (bL || bR) Held += Real; if (bNew || ((bL || bR) && Held > .35)) { if (Held > .35) Held -= .05; StepTime((bR ? 1 : -1) * (bCtrl ? 5.0 : bShift ? 1.0 : FDemoClock::FrameStep)); Shake(); }
	const FKey Num[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six }; for (int32 i = 0; i < 6; i++) if (Hit(Num[i])) { SetView(EMCView(i)); Shake(); } if (Hit(EKeys::R)) SetView(EMCView::Director); if (Hit(EKeys::Gamepad_FaceButton_Right)) SetView(EMCView((int32(Rig.View) + 1) % 6)); if (Hit(EKeys::Gamepad_FaceButton_Left)) Screenshot();
	const TArray<double>& Rt = FDemoClock::Rates(); if (Hit(EKeys::Comma) || Hit(EKeys::Period)) { int32 k = Rt.IndexOfByKey(Clock.Rate); if (k < 0) k = 4; SetRate(Rt[FMath::Clamp(k + (Hit(EKeys::Period) ? 1 : -1), 0, Rt.Num() - 1)]); } if (Hit(EKeys::BackSpace)) { Clock.bReverse = !Clock.bReverse; Say(Clock.bReverse ? (En() ? TEXT("Reverse") : TEXT("逆再生")) : (En() ? TEXT("Forward") : TEXT("順再生")), 1.2); }
	if (Hit(EKeys::PageDown) || Hit(EKeys::PageUp) || Hit(EKeys::Gamepad_RightShoulder) || Hit(EKeys::Gamepad_LeftShoulder)) { const bool bNext = Hit(EKeys::PageDown) || Hit(EKeys::Gamepad_RightShoulder); const auto& Ch = FMCShow::Chapters(); int32 k = FMCShow::ChapterAt(Clock.Time); k = bNext ? k + 1 : Clock.Time - Ch[k].Start > 2 ? k : k - 1; Jump(Ch[FMath::Clamp(k, 0, Ch.Num() - 1)].Start); Shake(); }
	if (Hit(EKeys::Home)) Jump(0); if (Hit(EKeys::C)) SetCel(!Settings.bCel); if (Hit(EKeys::B)) AddBookmark(); if (Hit(EKeys::F2)) SetUi(EMCUi((int32(Ui) + 1) % 3)); if (Hit(EKeys::F)) SetPhoto(!bPhoto); if (Hit(EKeys::L)) { Settings.bLoop = Clock.bLoop = !Clock.bLoop; Say(Clock.bLoop ? (En() ? TEXT("Loop on") : TEXT("ループ オン")) : (En() ? TEXT("Loop off") : TEXT("ループ オフ")), 1.2); }
	if (bMenu || bAbout) { bLook = false; return; }
	// Drag to look; starting a drag in Film mode hands the camera over from where it is
	const bool bBtn = Down(EKeys::LeftMouseButton) || Down(EKeys::RightMouseButton); if (!bBtn) bLook = false; else if (Hit(EKeys::LeftMouseButton) || Hit(EKeys::RightMouseButton)) bLook = true;
	float DX = 0, DY = 0; GetInputMouseDelta(DX, DY); FVector Mv = FVector::ZeroVector; Mv.X = Down(EKeys::W) - Down(EKeys::S); Mv.Y = Down(EKeys::D) - Down(EKeys::A); Mv.Z = Down(EKeys::E) - Down(EKeys::Q); const double PX = GetInputAnalogKeyState(EKeys::Gamepad_LeftX), PY = GetInputAnalogKeyState(EKeys::Gamepad_LeftY), RX = GetInputAnalogKeyState(EKeys::Gamepad_RightX), RY = GetInputAnalogKeyState(EKeys::Gamepad_RightY);
	auto Dz = [](double V) { return FMath::Abs(V) < .18 ? 0.0 : (V - FMath::Sign(V) * .18) / .82; }; Mv += FVector(Dz(PY), Dz(PX), GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) - GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
	if (Rig.View == EMCView::Director && (!Mv.IsNearlyZero(.05) || (bLook && FMath::Abs(DX) + FMath::Abs(DY) > 1.5))) { SetView(EMCView::Free); Say(En() ? TEXT("Free camera. R returns to the film") : TEXT("自由カメラ。R で演出カメラに戻る"), 3); }
	const double Inv = Settings.bInvertY ? -1 : 1; if (bLook) I.Turn += FVector2D(DX, DY * Inv) * 2.6 * Settings.MouseSpeed; I.Turn += FVector2D(Dz(RX), Dz(RY) * Inv) * Real * 110; I.Move = Mv * Settings.MoveSpeed; I.bFast = bShift || Down(EKeys::Gamepad_LeftThumbstick); I.bSlow = bCtrl; I.Roll = Down(EKeys::X) - Down(EKeys::Z); if (Hit(EKeys::MouseScrollUp)) I.Zoom += 1; if (Hit(EKeys::MouseScrollDown)) I.Zoom -= 1; if (!Mv.IsNearlyZero() || I.Zoom != 0) Shake();
	if (Rig.View == EMCView::Director) I.Zoom = 0; if (Down(EKeys::LeftAlt) && I.Zoom != 0) { Rig.FovOffset = FMath::Clamp(Rig.FovOffset - I.Zoom * 3, -48.0, 50.0); I.Zoom = 0; }
}

void AMCController::AutoQuality()
{
	if (!Settings.bAutoQuality || !Clock.bPlaying || !Frames.HasValue()) return; const double N = FPlatformTime::Seconds(); if (N - LastAuto < 1) return; LastAuto = N;
	SlowWindows = Frames.GetFps() < 27 ? SlowWindows + 1 : 0; if (SlowWindows >= 6 && Settings.Quality > 0) { SlowWindows = 0; SetQuality(Settings.Quality - 1); Say(En() ? TEXT("Quality lowered to stay smooth") : TEXT("滑らかさを保つため品質を下げました"), 4); }
}

void AMCController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt); if (!Stage || bQuitting) return; const double Now = FPlatformTime::Seconds(), Real = FMath::Clamp(Now - LastReal, 0.0, .25); LastReal = Now; FrameNo++;
	// The engine drops its start-up picture on the first tick, before the first frame is on screen. Keep it until a few frames have gone out.
	static int32 ReadyFrames = 0; if (ReadyFrames < 5) { if (FMCRenderer::IsReady()) ReadyFrames++; if (ReadyFrames < 5) FPlatformSplash::Show(); else FPlatformSplash::Hide(); }
	Frames.Frame(); if (!FSlateApplication::Get().IsActive() && !bAuto) { /* background: keep running, the overlay simply shows the real rate */ }
	if (!bReady) { if (FMCRenderer::IsReady() && Music->IsReady()) bReady = true; else if (Now - Boot > 180) { Finish(3, TEXT("renderer or sound not ready within 180 s")); return; } }
	FMCRig::FInput I; if (!bAuto) ReadInput(Real, I);
	if (bReady && !Plan.Num() && !bTitle) Clock.Advance(Real);
	if (bTitle) { Clock.Time = 0; }
	const bool bJumped = SeenJump != Clock.JumpSerial; SeenJump = Clock.JumpSerial;
	const bool bHaveShot = Plan.Num() && PlanAt < Plan.Num(); if (!bHaveShot || Plan[PlanAt].Camera == TEXT("director")) Rig.Update(Stage->GetShow(), Stage->GetDirector(), Clock.Time, Real, I, Settings.bShake && !bPhoto);
	if (Rig.bLostTarget) { Rig.bLostTarget = false; Say(En() ? TEXT("The trail ended here. Free camera") : TEXT("軌跡がここで終わりました。自由カメラに切り替えます"), 3); }
	FMCCamera Cam = Rig.Now; if (bPhoto) { if (PhotoRoll != 0) Cam.Q = Cam.Q * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(PhotoRoll)); if (PhotoFocus > 0) Cam.Focus = PhotoFocus; }
	if (bTitle) { const double A = Now * .02; const FMCPose H = Stage->GetShow().HeroCalm(0); Cam = FMCDirector::Look(H.At(FVector(26 + 2 * FMath::Sin(A * 3), -21, 2.5 + FMath::Sin(A * 2))), H.At(FVector(2, 5.5, 1.2)), 46); }
	const bool bCut = Rig.bCut || bJumped || FrameNo < 4; Rig.bCut = false; Stage->Evaluate(Clock.Time, Cam, Settings, Clock.bPlaying, bCut, bPhoto || Rig.View == EMCView::Director, bPhoto ? PhotoExposure : 0);
	if (PlayerCameraManager) PlayerCameraManager->bGameCameraCutThisFrame = bCut;
	Music->Follow(Clock, Settings, Cam, Now); AutoQuality(); if (bReady) Harness(Real);
	if (Widget) Widget->Refresh(Now);
}

void AMCController::ApplyShot(const FMCShotRequest& R)
{
	Settings.bCel = R.bCel; if (R.Quality >= 0 && R.Quality != Settings.Quality) SetQuality(R.Quality); Clock.bPlaying = false; Clock.Time = R.Time; Clock.JumpSerial++; bHud = R.bUI; Ui = R.Mode == TEXT("studio") ? EMCUi::Studio : R.Mode == TEXT("explore") ? EMCUi::Explore : EMCUi::Film; bMenu = R.Panel == TEXT("menu"); bAbout = R.Panel == TEXT("about"); bPhoto = R.Panel == TEXT("photo"); bTitle = R.Panel == TEXT("title"); Shake();
	Stage->DebugMode = R.Debug; Stage->bWire = R.bWire; Stage->bPaths = R.bPaths; Stage->bSmoke = !R.Layers.Contains(TEXT("smoke")); Stage->bClouds = !R.Layers.Contains(TEXT("clouds")); Stage->bSea = !R.Layers.Contains(TEXT("sea")); Stage->bGlow = !R.Layers.Contains(TEXT("glow")); Stage->bCraft = !R.Layers.Contains(TEXT("craft"));
	const FMCShow& S = Stage->GetShow(); const double W = FDemoClock::World(R.Time);
	if (R.Camera == TEXT("director")) { Rig.View = EMCView::Director; Rig.LastShot = -1; }
	else if (R.Camera == TEXT("world")) Rig.Now = FMCDirector::Look(R.Rel, R.Aim, R.Fov);
	else if (R.Camera == TEXT("infinity")) Rig.Now = FMCDirector::Look(FMCShow::InfinityCenter() + R.Rel, FMCShow::InfinityCenter() + R.Aim, R.Fov);
	else if (R.Camera == TEXT("craft")) { const FMCPose H = S.Hero(W); Rig.Now = FMCDirector::Look(H.At(R.Rel), H.At(R.Aim), R.Fov); const FQuat Q = FRotationMatrix::MakeFromXZ(H.At(R.Aim) - H.At(R.Rel), H.Z()).ToQuat(); Rig.Now.Q = Q; }
	else if (R.Camera.StartsWith(TEXT("actor"))) { const int32 k = FCString::Atoi(*R.Camera.Mid(5)); const FMCPose H = S.Actor(S.Actors()[FMath::Clamp(k, 0, S.Actors().Num() - 1)], W); Rig.Now = FMCDirector::Look(H.At(R.Rel), H.At(R.Aim), R.Fov); }
	else if (R.Camera == TEXT("hero")) { const FMCPose H = S.HeroCalm(W); Rig.Now = FMCDirector::Look(H.At(R.Rel), H.At(R.Aim), R.Fov); }
	else { static const TCHAR* Names[] = { TEXT("director"), TEXT("free"), TEXT("follow"), TEXT("orbit"), TEXT("trail"), TEXT("overview") }; Rig.Now = Stage->GetDirector().Eval(R.Time, false); for (int32 i = 1; i < 6; i++) if (R.Camera == Names[i]) { Rig.SetView(EMCView(i), S, W); for (int32 k = 0; k < 60; k++) Rig.Update(S, Stage->GetDirector(), R.Time, .05, {}, false); } }
}

void AMCController::Harness(double Real)
{
	const double Now = FPlatformTime::Seconds();
	if (PlanAt < Plan.Num())
	{
		if (bShotPending) return; if (Wait == 0) ApplyShot(Plan[PlanAt]); if (++Wait < Plan[PlanAt].Warm) return;
		bShotPending = true; const FMCShotRequest& R = Plan[PlanAt];
		if (!Capture.Request(R.File, R.bUI, ShotMeta(), [this](bool bOk, const FString& F) { const bool bGood = bOk && Capture.Spread > .004 && Capture.Magenta < .02; UE_LOG(LogMC, Display, TEXT("CAPTURE %s %s %dx%d mean=%.3f spread=%.3f magenta=%.3f"), bGood ? TEXT("OK") : TEXT("FAILED"), *FPaths::GetCleanFilename(F), Capture.Size.X, Capture.Size.Y, Capture.Mean, Capture.Spread, Capture.Magenta); if (!bGood) Failures++; bShotPending = false; Wait = 0; if (++PlanAt >= Plan.Num()) { PlanAt = Plan.Num(); ExitAt = FPlatformTime::Seconds() + .3; } })) { Failures++; ExitAt = Now; }
		return;
	}
	if (ExitAt >= 0 && Now > ExitAt) { if (bAutoExit) Finish(Failures ? 1 : 0, TEXT("capture finished")); else { ExitAt = -1; Plan.Reset(); PlanAt = 0; bAuto = false; } return; }
	if (bSelfTest) { if (SelfTest()) Finish(Failures ? 1 : 0, FString::Printf(TEXT("self test finished, %d failures"), Failures)); return; }
	if (!BenchFile.IsEmpty())
	{
		Clock.bPlaying = true; Clock.bLoop = true; const double T = Now - Boot;
		if (BenchStart < 0) { if (T < BenchWarm) return; BenchStart = Now; Frames.Record = &BenchMs; Frames.RecordGpu = &BenchGpu; int32 Ch = 0; if (!FParse::Value(FCommandLine::Get(), TEXT("DemoTime="), Ch)) { Clock.Seek(0); Clock.JumpSerial++; } BenchCsv.Add(TEXT("second,demo_time,fps,frame_ms,game_ms,render_ms,gpu_ms,trails,puffs_alive,puffs_drawn,shot")); NextLog = 0; return; }
		const double S = Now - BenchStart; if (S >= NextLog) { NextLog += .5; const FMCStats R = FMCRenderer::GetStats(); BenchCsv.Add(FString::Printf(TEXT("%.1f,%.2f,%.1f,%.2f,%.2f,%.2f,%.2f,%d,%u,%u,%d"), S, Clock.Time, Frames.GetFps(), Frames.GetMs(), Frames.GameMs, Frames.RenderMs, Frames.GpuMs, Stage->Stats().ShownTracks, R.Alive, R.Drawn, Rig.Now.Shot)); }
		if (S < BenchFor) return; Frames.Record = Frames.RecordGpu = nullptr; const auto A = FMCFrameStats::Summarise(BenchMs), G = FMCFrameStats::Summarise(BenchGpu); auto J = MCBuildInfo::ToJson(FMCRenderer::GetStats().Internal); auto P = MakeShared<FJsonObject>();
		P->SetNumberField(TEXT("quality"), Settings.Quality); P->SetNumberField(TEXT("warmup_s"), BenchWarm); P->SetNumberField(TEXT("duration_s"), BenchFor); P->SetNumberField(TEXT("frames"), A.Frames); P->SetNumberField(TEXT("average_fps"), A.AvgFps); P->SetNumberField(TEXT("low_1_percent_fps"), A.Low1Fps); P->SetNumberField(TEXT("p50_ms"), A.P50); P->SetNumberField(TEXT("p95_ms"), A.P95); P->SetNumberField(TEXT("p99_ms"), A.P99); P->SetNumberField(TEXT("max_ms"), A.Max); P->SetNumberField(TEXT("gpu_p50_ms"), G.P50); P->SetNumberField(TEXT("gpu_p95_ms"), G.P95); P->SetNumberField(TEXT("memory_mb"), FPlatformMemory::GetStats().UsedPhysical / 1048576.0); P->SetNumberField(TEXT("trails_total"), Stage->Stats().TotalTracks); P->SetNumberField(TEXT("puffs_total"), Stage->Stats().TotalPuffs); J->SetObjectField(TEXT("benchmark"), P);
		const bool bOk = FFileHelper::SaveStringToFile(ToText(J), *BenchFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) && FFileHelper::SaveStringArrayToFile(BenchCsv, *FPaths::ChangeExtension(BenchFile, TEXT("csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); UE_LOG(LogMC, Display, TEXT("BENCHMARK avg=%.1f fps low1=%.1f p95=%.2f ms gpu=%.2f ms"), A.AvgFps, A.Low1Fps, A.P95, G.P50); Finish(bOk ? 0 : 1, TEXT("benchmark finished")); return;
	}
	if (LoopFor > 0)
	{
		const double S = Now - Boot; if (S >= NextLog) { NextLog += 60; UE_LOG(LogMC, Display, TEXT("LOOP %.0f s demo=%.1f fps=%.1f memory=%.0f MB"), S, Clock.Time, Frames.GetFps(), FPlatformMemory::GetStats().UsedPhysical / 1048576.0); } if (S >= LoopFor) Finish(0, TEXT("loop finished"));
	}
}

bool AMCController::SelfTest()
{
	auto Check = [&](bool b, const TCHAR* N) { UE_LOG(LogMC, Display, TEXT("SELFTEST %s %s"), b ? TEXT("PASS") : TEXT("FAIL"), N); if (!b) Failures++; }; static double Mark = 0; static FMCCamera A; static uint32 H = 0; const double Now = FPlatformTime::Seconds();
	switch (TestStep)
	{
	case 0: Check(Widget.IsValid(), TEXT("interface exists")); SeekTo(66); H = Stage->GetShow().StateHash(FDemoClock::World(66)); SeekTo(150); SeekTo(66); Check(Stage->GetShow().StateHash(FDemoClock::World(Clock.Time)) == H, TEXT("seeking away and back gives the same state")); Clock.bPlaying = true; Mark = Now; TestStep++; break;
	case 1: if (Now - Mark < 1) break; Check(Clock.Time > 66.5 && Clock.Time < 67.6, TEXT("clock runs in real time")); Check(Frames.HasValue(), TEXT("FPS is measured")); TogglePlay(); Mark = Clock.Time; TestStep++; break;
	case 2: TestStep++; break;
	case 3: { Check(Clock.Time == Mark, TEXT("pause holds the time")); StepTime(FDemoClock::FrameStep); Check(FMath::IsNearlyEqual(Clock.Time, Mark + 1.0 / 60, 1e-6), TEXT("one frame step")); A = Rig.Now; SetView(EMCView::Free); FMCRig::FInput I; I.Move = FVector(1, 0, 0); for (int32 i = 0; i < 30; i++) Rig.Update(Stage->GetShow(), Stage->GetDirector(), Clock.Time, 1. / 60, I, false); Check(FVector::Dist(A.P, Rig.Now.P) > 5, TEXT("free camera moves while the film is paused")); TestStep++; break; }
	case 4: for (int32 V = 0; V < 6; V++) { SetView(EMCView(V)); for (int32 i = 0; i < 60; i++) Rig.Update(Stage->GetShow(), Stage->GetDirector(), Clock.Time, 1. / 60, {}, false); Check(!Rig.Now.P.ContainsNaN() && Rig.Now.P.Z > 0 && int32(Rig.View) == V, *FString::Printf(TEXT("camera mode %d"), V)); } TestStep++; break;
	case 5: { for (int32 Q = 0; Q < 4; Q++) { SetQuality(Q); Check(Stage->Stats().TotalPuffs > 1000, *FString::Printf(TEXT("quality %d bakes"), Q)); } SetQuality(1); for (const FMCChapter& C : FMCShow::Chapters()) { Jump(C.Start); Check(FMath::IsNearlyEqual(Clock.Time, C.Start, 1e-6), C.En); } Clock.bPlaying = false; Mark = Now; TestStep++; break; }
	case 6: if (Now - Mark < 1) break; Check(FMCRenderer::GetStats().Internal.X > 0, TEXT("renderer produces frames")); SetUi(EMCUi::Studio); Check(Ui == EMCUi::Studio, TEXT("studio mode")); SetUi(EMCUi::Film); Check(Rig.View == EMCView::Director, TEXT("film mode returns to the director camera")); { Clock.bPlaying = true; Clock.bReverse = true; const double T0 = 30; Clock.Time = T0; Clock.Advance(.1); Check(Clock.Time < T0, TEXT("reverse")); Clock.bReverse = false; Clock.bLoop = false; Clock.Time = 179.95; Clock.Advance(.2); Check(Clock.Time == 180 && !Clock.bPlaying, TEXT("the film stops at its end")); Clock.bLoop = true; Clock.bPlaying = true; Clock.Advance(.2); Check(Clock.Time < 1, TEXT("loop")); } Check(Music->SelfTest(), TEXT("sound is generated")); TestStep++; break;
	default: return true;
	}
	return false;
}
void AMCController::Finish(int32 Code, const FString& Why) { if (bQuitting) return; bQuitting = true; UE_LOG(LogMC, Display, TEXT("EXIT code=%d %s"), Code, *Why); GLog->Flush(); FPlatformMisc::RequestExitWithStatus(false, uint8(Code)); }
