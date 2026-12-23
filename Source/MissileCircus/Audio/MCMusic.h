#pragma once
#include "Audio/MCSynth.h"
#include "Camera/MCDirector.h"
#include "Components/SynthComponent.h"
#include "Core/MCSettings.h"
#include "MCMusic.generated.h"

/** Plays score and effects. Every sample is addressed by demo time, so seeking, slow motion and reverse need no special cases. */
UCLASS()
class UMCMusic : public USynthComponent
{
	GENERATED_BODY()
public:
	void Begin(const FMCShow* S);
	bool IsReady() const { return bReady || bSilent; }
	void Follow(const FDemoClock& C, const FMCSettings& S, const FMCCamera& Cam, double Now);
	/** Difference between the clock and what is being played, in milliseconds. */
	float DriftMs() const { return Drift; }
	bool Audible() const { return bReady && !bSilent; }
	bool SelfTest() const;
protected:
	virtual bool Init(int32& SampleRate) override; virtual int32 OnGenerateAudio(float* Out, int32 Num) override; virtual void BeginDestroy() override;
private:
	struct FEvent { double T; FVector P; int32 Clip; float Gain, Range; };
	struct FVoice { int32 Id = -1, Clip = 0; double T = 0; float L = 0, R = 0; };
	static constexpr int32 MaxVoices = 24;
	struct FState { double Time = 0, Rate = 0, Stamp = 0; bool bPlay = false; float Music = 0, Engine[2] = {}, Wind = 0; FVoice V[MaxVoices]; };
	const FMCShow* Show = nullptr; TArray<FEvent> Events; TSharedPtr<MCSynth::FScore, ESPMode::ThreadSafe> Score; TSharedPtr<MCSynth::FClips, ESPMode::ThreadSafe> Clips; TAtomic<bool> bReady{ false }; bool bSilent = false; double Last = 0; FVector LastCam = FVector::ZeroVector;
	mutable FCriticalSection Lock; FState Shared; FState Local; double Pos = 0; float Fade = 0, GM = 0, GE[2] = {}, GW = 0; FVoice Cur[MaxVoices]; TAtomic<float> Drift{ 0 }; TFuture<void> Work;
};
