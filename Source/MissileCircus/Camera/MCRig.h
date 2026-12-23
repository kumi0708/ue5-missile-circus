#pragma once
#include "Camera/MCDirector.h"

enum class EMCView : uint8 { Director, Free, Follow, Orbit, Trail, Overview, Num };

struct FMCTarget { bool bTrack = false; int32 Index = 0; bool operator==(const FMCTarget& O) const { return bTrack == O.bTrack && Index == O.Index; } };

/** User-controlled cameras. Independent of the demo clock: it moves in real time while the film is stopped. */
class FMCRig
{
public:
	struct FInput { FVector Move = FVector::ZeroVector; FVector2D Turn = FVector2D::ZeroVector; double Zoom = 0, Roll = 0; bool bFast = false, bSlow = false; };
	EMCView View = EMCView::Director; FMCTarget Target; double Speed = 60, FovOffset = 0; bool bHorizonLock = true;
	FMCCamera Now;

	/** Switches mode and starts exactly from the current camera, so nothing jumps. */
	void SetView(EMCView V, const FMCShow& S, double W);
	void SetTarget(FMCTarget T, const FMCShow& S, double W);
	void Update(const FMCShow& S, const FMCDirector& D, double T, double Real, const FInput& I, bool bShake);
	/** False when the target does not exist at this time. */
	static bool Resolve(const FMCShow& S, FMCTarget T, double W, FMCPose& Out);
	/** Set when a target disappeared and the rig fell back to Free. */
	bool bLostTarget = false;
	bool bCut = false; int32 LastShot = -1;
	static constexpr double MinAlt = 12, MaxAlt = 60000, Reach = 9000;
	bool bClamped = false;
private:
	double Yaw = 0, Pitch = 0, Roll = 0, Dist = 40; FVector Pos = FVector::ZeroVector, Vel = FVector::ZeroVector; double Blend = 1; FMCCamera From; FVector2D Smooth = FVector2D::ZeroVector;
};
