#include "Audio/MCMusic.h"
#include "Algo/BinarySearch.h"
#include "Async/Async.h"
#include "Misc/App.h"
#include "Misc/ScopeLock.h"

DEFINE_LOG_CATEGORY_STATIC(LogMCAudio, Log, All);
static constexpr double Latency = .045;     // typical time between generating a block and hearing it

void UMCMusic::Begin(const FMCShow* S)
{
	Show = S; if (!FApp::CanEverRenderAudio() || !GetWorld()->GetAudioDeviceRaw()) { bSilent = true; UE_LOG(LogMCAudio, Display, TEXT("No audio device; running silent")); return; }
	for (const FMCBlast& B : S->Blasts()) Events.Add({ FDemoClock::FilmFromWorld(B.T), B.P, B.Kind > 0 ? MCSynth::BigA + int32(B.Seed % 2) : MCSynth::BoomA + int32(B.Seed % 3), float(B.Kind > 0 ? 1.0 : .7) * float(FMath::Min(B.Scale, 2.0)), B.Kind > 0 ? 420.f : 170.f });
	for (const FMCTrack& K : S->Tracks()) if (K.Id % 2 == 0) Events.Add({ FDemoClock::FilmFromWorld(K.T0), S->TrackPos(K, K.T0 + .4), MCSynth::WhooshA + int32(K.Seed % 3), .34f, 90.f });
	Events.Sort([](const FEvent& A, const FEvent& B) { return A.T < B.T; }); Score = MakeShared<MCSynth::FScore, ESPMode::ThreadSafe>(); Clips = MakeShared<MCSynth::FClips, ESPMode::ThreadSafe>();
	Work = Async(EAsyncExecution::Thread, [this, Sc = Score, Cl = Clips] { const double T0 = FPlatformTime::Seconds(); MCSynth::RenderClips(*Cl); MCSynth::RenderScore(*Sc); UE_LOG(LogMCAudio, Display, TEXT("Synthesised 180 s of score and %d effects in %.1f s"), int32(MCSynth::NumClips), FPlatformTime::Seconds() - T0); bReady = true; });
	bAllowSpatialization = false; bIsUISound = true; Start();
}
void UMCMusic::BeginDestroy() { if (Work.IsValid()) Work.Wait(); Super::BeginDestroy(); }
bool UMCMusic::Init(int32& SR) { SR = MCSynth::Rate; NumChannels = 2; PreferredBufferLength = 512; return true; }

void UMCMusic::Follow(const FDemoClock& C, const FMCSettings& S, const FMCCamera& Cam, double Now)
{
	if (!Audible()) return; FState N; N.Time = C.Time; N.Rate = C.Rate * (C.bReverse ? -1 : 1); N.bPlay = C.bPlaying; N.Stamp = Now; const double Sp = Last > 0 && Now > Last ? FVector::Dist(Cam.P, LastCam) / (Now - Last) : 0; Last = Now; LastCam = Cam.P;
	// Below quarter speed the score would only be a rumble, so it steps back.
	const float Slow = FMath::Clamp(float(FMath::Abs(N.Rate)) * 4, .15f, 1.f); N.Music = S.Master * S.Music * Slow * .9f; const float Sfx = S.Master * S.Sfx * .75f; const FVector Right = Cam.Q.GetRightVector();
	auto Pan = [&](const FVector& P, float G, float Rng, float& L, float& R) { const FVector D = P - Cam.P; const float Ds = float(D.Size()), A = G * Rng / (Rng + Ds) * FMath::Exp(-Ds / 5200.f), Pn = S.bSpatial && Ds > .1f ? float(D | Right) / Ds * .8f : 0.f; L = A * FMath::Sqrt(.5f * (1 - Pn)); R = A * FMath::Sqrt(.5f * (1 + Pn)); };
	const double W = FDemoClock::World(C.Time); Pan(Show->Hero(W).P, .5f * Sfx * float(.4 + .6 * Show->Thrust(W)), 26, N.Engine[0], N.Engine[1]); N.Wind = S.Master * S.Ambient * .16f * FMath::Clamp(float(Sp) / 220.f, .15f, 1.f);
	struct FC { float G; int32 I; float L, R; }; TArray<FC, TInlineAllocator<128>> Cand; const int32 First = Algo::LowerBoundBy(Events, C.Time - 5.6, &FEvent::T); for (int32 i = First; i < Events.Num() && Events[i].T <= C.Time + .1; i++) { const FEvent& E = Events[i]; const double Ln = Clips->Pcm[E.Clip].Num() / double(MCSynth::Rate); if (C.Time - E.T > Ln) continue; FC X; X.I = i; Pan(E.P, E.Gain * Sfx, E.Range, X.L, X.R); X.G = (X.L + X.R) * float(1.05 - (C.Time - E.T) / Ln); if (X.G > .002f) Cand.Add(X); }
	Cand.Sort([](const FC& A, const FC& B) { return A.G > B.G; }); for (int32 i = 0; i < MaxVoices && i < Cand.Num(); i++) { const FEvent& E = Events[Cand[i].I]; N.V[i].Id = Cand[i].I; N.V[i].Clip = E.Clip; N.V[i].T = E.T; N.V[i].L = Cand[i].L; N.V[i].R = Cand[i].R; }
	FScopeLock K(&Lock); Shared = N;
}

int32 UMCMusic::OnGenerateAudio(float* Out, int32 Num)
{
	FMemory::Memzero(Out, Num * sizeof(float)); if (!bReady) return Num; { FScopeLock K(&Lock); Local = Shared; } const FState& S = Local; const int32 F = Num / 2; const double SR = MCSynth::Rate;
	// Where the clock is now, plus what is still queued in front of the listener
	const double Now = FPlatformTime::Seconds(), Want = S.Time + (S.bPlay ? S.Rate * (FMath::Min(Now - S.Stamp, .2) + Latency) : 0); double Err = Want - Pos; Drift = float(Err * 1000); double Rate = S.Rate; bool bJump = FMath::Abs(Err) > .09; const bool bOn = S.bPlay && Now - S.Stamp < .5;
	if (!bJump) Rate += FMath::Clamp(Err * 1.2, -.02, .02) * FMath::Min(1.0, FMath::Abs(S.Rate) * 2);
	// Voices keep their slot by event so gains can glide
	FVoice Nx[MaxVoices]; bool Used[MaxVoices] = {}; for (int32 i = 0; i < MaxVoices; i++) if (Cur[i].Id >= 0) for (int32 k = 0; k < MaxVoices; k++) if (!Used[k] && S.V[k].Id == Cur[i].Id) { Nx[i] = S.V[k]; Used[k] = true; break; }
	for (int32 k = 0; k < MaxVoices; k++) if (!Used[k] && S.V[k].Id >= 0) for (int32 i = 0; i < MaxVoices; i++) if (Cur[i].Id < 0) { Cur[i] = S.V[k]; Cur[i].L = Cur[i].R = 0; Nx[i] = S.V[k]; break; }
	const TArray<int16>& Mu = Score->Pcm; auto Read = [](const TArray<int16>& A, double X) { const int32 I = int32(X); if (X < 0 || I + 1 >= A.Num()) return 0.f; const float f = float(X - I); return (A[I] * (1 - f) + A[I + 1] * f) * (1 / 32768.f); };
	const float Kg = 1.f / F; for (int32 i = 0; i < F; i++)
	{
		if (bJump && Fade <= .001f) { Pos = Want + S.Rate * i / SR; bJump = false; } const float Target = bOn && !bJump ? 1.f : 0.f; Fade += FMath::Clamp(Target - Fade, -1 / 480.f, 1 / 480.f); if (bOn || Fade > 0) Pos += Rate / SR; if (Fade <= 0) continue;
		const float a = i * Kg; float L = 0, R = 0; const double X = Pos * SR; const int32 I = int32(X); if (X >= 0 && I + 1 < Score->Frames) { const float f = float(X - I), G = FMath::Lerp(GM, S.Music, a) / 32768.f; L += (Mu[I * 2] * (1 - f) + Mu[I * 2 + 2] * f) * G; R += (Mu[I * 2 + 1] * (1 - f) + Mu[I * 2 + 3] * f) * G; }
		for (int32 v = 0; v < MaxVoices; v++) if (Cur[v].Id >= 0) { const float Y = Read(Clips->Pcm[Cur[v].Clip], (Pos - Cur[v].T) * SR); L += Y * FMath::Lerp(Cur[v].L, Nx[v].Id >= 0 ? Nx[v].L : 0, a); R += Y * FMath::Lerp(Cur[v].R, Nx[v].Id >= 0 ? Nx[v].R : 0, a); }
		const double Lp = FMath::Fmod(X, 6 * SR - 1); const float En = Read(Clips->Pcm[MCSynth::Engine], Lp), Wi = Read(Clips->Pcm[MCSynth::Wind], Lp); L += En * FMath::Lerp(GE[0], S.Engine[0], a) + Wi * FMath::Lerp(GW, S.Wind, a); R += En * FMath::Lerp(GE[1], S.Engine[1], a) + Wi * FMath::Lerp(GW, S.Wind, a) * .9f;
		auto Soft = [](float V) { return FMath::Abs(V) < .7f ? V : FMath::Sign(V) * (.7f + .3f * FMath::Tanh((FMath::Abs(V) - .7f) / .3f)); }; Out[i * 2] = Soft(L) * Fade; Out[i * 2 + 1] = Soft(R) * Fade;
	}
	GM = S.Music; GE[0] = S.Engine[0]; GE[1] = S.Engine[1]; GW = S.Wind; for (int32 v = 0; v < MaxVoices; v++) if (Cur[v].Id >= 0) Cur[v] = Nx[v]; return Num;
}
bool UMCMusic::SelfTest() const
{
	if (bSilent) return true; if (!bReady) return false; double E = 0; int32 Pk = 0; for (int32 i = 0; i < Score->Pcm.Num(); i += 7) { E += FMath::Square(Score->Pcm[i] / 32768.0); Pk = FMath::Max(Pk, FMath::Abs(int32(Score->Pcm[i]))); } const double Rms = FMath::Sqrt(E / (Score->Pcm.Num() / 7)); UE_LOG(LogMCAudio, Display, TEXT("score rms %.3f peak %.3f drift %.1f ms"), Rms, Pk / 32768.0, float(Drift)); for (const auto& C : Clips->Pcm) if (C.Num() < 1000) return false; return Rms > .03 && Pk < 32700;
}
