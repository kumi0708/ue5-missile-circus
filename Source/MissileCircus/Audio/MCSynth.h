#pragma once
#include "CoreMinimal.h"

/** Offline synthesis of the score and the sound effects. No recordings: only oscillators, noise, filters and envelopes. */
namespace MCSynth
{
	constexpr int32 Rate = 48000;
	struct FScore { TArray<int16> Pcm; int32 Frames = 0; };            // interleaved stereo, 180 s
	enum EClip { BoomA, BoomB, BoomC, BigA, BigB, WhooshA, WhooshB, WhooshC, Engine, Wind, NumClips };
	struct FClips { TArray<int16> Pcm[NumClips]; };                      // mono; Engine and Wind loop seamlessly
	void RenderScore(FScore& Out);
	void RenderClips(FClips& Out);
}
