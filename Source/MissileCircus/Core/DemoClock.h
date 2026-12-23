#pragma once
#include "CoreMinimal.h"

/** The only source of demo time. Driven by real time; the UE world is never paused. */
struct FDemoClock
{
	static constexpr double Duration = 180.0, FrameStep = 1.0 / 60.0;
	double Time = 0, Rate = 1; bool bPlaying = false, bLoop = false, bReverse = false;
	/** Rises whenever time jumps, so temporal histories and sound can be reset. */
	uint32 JumpSerial = 0;

	void Advance(double RealDelta);
	void Seek(double T);
	void Step(double Delta) { bPlaying = false; Seek(Time + Delta); }
	void Toggle();
	static const TArray<double>& Rates();

	/** Film time to world time. Two short speed ramps slow the action without shifting the music: W(T) = T outside them. */
	static double World(double T);
	static double WorldRate(double T) { return (World(T + .005) - World(T - .005)) / .01; }
	static double FilmFromWorld(double W);
};
