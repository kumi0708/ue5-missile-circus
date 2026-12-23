#pragma once
#include "Choreography/MCShow.h"
#include "Core/DemoClock.h"

struct FMCCamera { FVector P = FVector::ZeroVector; FQuat Q = FQuat::Identity; double Fov = 50; double Focus = 60; int32 Shot = 0; };      // metres, horizontal degrees at 16:9

/** The edited film: which shot is on at a time and where its camera is. Pure function of film time. */
class FMCDirector
{
public:
	explicit FMCDirector(const FMCShow& S) : Show(S) { Build(); }
	/** T is film time; the camera moves in film time while its subjects are placed at world time W. */
	FMCCamera Eval(double T, bool bShake = true) const;
	int32 ShotAt(double T) const;
	struct FShot { double T0, T1; TFunction<FMCCamera(double T, double W, double S)> F; double Shake; };
	const TArray<FShot>& Shots() const { return List; }
	static FMCCamera Look(const FVector& P, const FVector& Target, double Fov, double RollDeg = 0);
private:
	void Build();
	const FMCShow& Show; TArray<FShot> List;
};
