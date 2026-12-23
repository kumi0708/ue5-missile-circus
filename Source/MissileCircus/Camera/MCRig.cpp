#include "Camera/MCRig.h"
#include "Core/DemoClock.h"

bool FMCRig::Resolve(const FMCShow& S, FMCTarget T, double W, FMCPose& Out)
{
	if (T.bTrack) { if (!S.Tracks().IsValidIndex(T.Index)) return false; const FMCTrack& K = S.Tracks()[T.Index]; if (W < K.T0 || W >= K.End()) return false; Out = S.TrackPose(K, W); return true; }
	if (!S.Actors().IsValidIndex(T.Index) || !S.ActorAlive(S.Actors()[T.Index], W)) return false; Out = S.Actor(S.Actors()[T.Index], W); return true;
}
void FMCRig::SetView(EMCView V, const FMCShow& S, double W)
{
	const FRotator R = Now.Q.Rotator(); Pos = Now.P; Yaw = R.Yaw; Pitch = R.Pitch; Roll = V == EMCView::Free ? (bHorizonLock ? 0 : R.Roll) : 0; Vel = FVector::ZeroVector; Smooth = FVector2D::ZeroVector; bLostTarget = false;
	From = Now; Blend = V == EMCView::Free ? 1 : 0;
	if (V == EMCView::Trail && !Target.bTrack)
	{
		// Pick the trail closest to the centre of the picture.
		TArray<int32> A; S.AliveTracks(W, A); double Best = -2; for (int32 i : A) { const FVector D = S.TrackPos(S.Tracks()[i], W) - Now.P; const double Sc = (D.GetSafeNormal() | Now.Q.GetForwardVector()) - D.Size() / 8000 + FMath::Min(S.Tracks()[i].End() - W, 2.0) * .1; if (Sc > Best) { Best = Sc; Target = { true, i }; } }
	}
	if ((V == EMCView::Follow || V == EMCView::Orbit) && Target.bTrack && View == EMCView::Trail) {} else if (V == EMCView::Follow && Target.bTrack) Target = {};
	FMCPose P; if (V == EMCView::Orbit || V == EMCView::Follow || V == EMCView::Trail)
	{
		if (!Resolve(S, Target, W, P)) { if (V == EMCView::Trail) { bLostTarget = true; V = EMCView::Free; Blend = 1; } else { Target = {}; Resolve(S, Target, W, P); } }
		const double Size = Target.bTrack ? 5 : S.Actors()[Target.Index].Kind == EMCCraft::Heavy ? 110 : S.Actors()[Target.Index].Kind == EMCCraft::Drone ? 7 : 18;
		if (V == EMCView::Orbit) { const FVector D = Now.P - P.P; Dist = FMath::Clamp(D.Size(), Size * .7, Size * 12); const FRotator A = (-D).Rotation(); Yaw = A.Yaw; Pitch = A.Pitch; }
		if (V == EMCView::Follow || V == EMCView::Trail) { Dist = Size * (Target.bTrack ? 2.4 : 1.7); Yaw = Pitch = 0; }
	}
	if (V == EMCView::Overview) { Dist = 520; Yaw = -60; Pitch = -32; }
	if (V == EMCView::Director) { bCut = true; FovOffset = 0; }
	View = V;
}
void FMCRig::SetTarget(FMCTarget T, const FMCShow& S, double W) { Target = T; SetView(T.bTrack ? (View == EMCView::Orbit ? EMCView::Orbit : EMCView::Trail) : View == EMCView::Orbit ? EMCView::Orbit : EMCView::Follow, S, W); }

void FMCRig::Update(const FMCShow& S, const FMCDirector& D, double T, double Real, const FInput& I, bool bShake)
{
	const double W = FDemoClock::World(T); bClamped = false;
	const double K = 1 - FMath::Exp(-Real * 22); Smooth += (I.Turn - Smooth) * K; const FVector2D Turn = Smooth * FMath::Min(Now.Fov / 60, 1.0);
	if (View == EMCView::Director) { Now = D.Eval(T, bShake); if (Now.Shot != LastShot) bCut = true; LastShot = Now.Shot; return; }
	LastShot = -1;
	if (I.Zoom != 0 && View == EMCView::Free) Speed = FMath::Clamp(Speed * FMath::Pow(1.22, I.Zoom), 2.0, 3000.0);
	FMCCamera C; C.Fov = FMath::Clamp((View == EMCView::Trail ? 74 : 60) + FovOffset, 12.0, 110.0); FMCPose P;
	if (View != EMCView::Free && View != EMCView::Overview && !Resolve(S, Target, W, P)) { SetView(EMCView::Free, S, W); bLostTarget = true; }
	auto Turned = [&](double Sign) { Yaw += Turn.X; Pitch = FMath::Clamp(Pitch + Turn.Y * Sign, -89.0, 89.0); };
	switch (View)
	{
	case EMCView::Free:
	{
		Turned(1); if (!bHorizonLock) Roll += I.Roll * Real * 60; else Roll *= FMath::Exp(-Real * 6);
		const FQuat Q = FRotator(Pitch, Yaw, Roll).Quaternion(); const double Sp = Speed * (I.bFast ? 6 : 1) * (I.bSlow ? .15 : 1); const FVector Want = (Q.RotateVector(FVector(I.Move.X, I.Move.Y, 0)) + FVector(0, 0, I.Move.Z)).GetClampedToMaxSize(1) * Sp; Vel += (Want - Vel) * (1 - FMath::Exp(-Real * 7)); Pos += Vel * Real;
		// The world is only drawn richly around the film's path, so exploration stays within reach of it and above the sea.
		const FVector Before = Pos, H = S.Hero(W).P; const FVector2D Off(Pos.X - H.X, Pos.Y - H.Y); if (Off.Size() > Reach) { const FVector2D X = Off.GetSafeNormal() * Reach; Pos.X = H.X + X.X; Pos.Y = H.Y + X.Y; } Pos.Z = FMath::Clamp(Pos.Z, MinAlt, MaxAlt); bClamped = !Before.Equals(Pos, .01);
		C.P = Pos; C.Q = Q; C.Focus = 200; break;
	}
	case EMCView::Follow: case EMCView::Trail:
	{
		Turned(1); Dist = FMath::Clamp(Dist * FMath::Pow(1.15, -I.Zoom), 4.0, 900.0); const FQuat Base = FRotationMatrix::MakeFromXZ(P.X(), FVector::UpVector).ToQuat(); const FQuat Q = Base * FRotator(Pitch, Yaw, 0).Quaternion();
		C.P = P.P - Q.GetForwardVector() * Dist + Q.GetUpVector() * Dist * .16; C.Q = FRotationMatrix::MakeFromXZ((P.P + Q.GetForwardVector() * Dist * 1.2 - C.P).GetSafeNormal(), FVector::UpVector).ToQuat(); C.Focus = Dist; break;
	}
	case EMCView::Orbit: { Turned(1); Dist = FMath::Clamp(Dist * FMath::Pow(1.15, -I.Zoom), 3.0, 4000.0); const FQuat Q = FRotator(Pitch, Yaw, 0).Quaternion(); C.P = P.P - Q.GetForwardVector() * Dist; C.Q = Q; C.Focus = Dist; break; }
	default: { Turned(1); Dist = FMath::Clamp(Dist * FMath::Pow(1.15, -I.Zoom), 60.0, 6000.0); const FQuat Q = FRotator(Pitch, Yaw, 0).Quaternion(); const FVector Ctr = T >= 150 ? FMCShow::InfinityCenter() : S.HeroCalm(W).At(FVector(-60, 0, 0)); const double R = T >= 150 ? Dist * 3 : Dist; C.P = Ctr - Q.GetForwardVector() * R; C.Q = Q; C.Focus = R; }
	}
	C.P.Z = FMath::Max(C.P.Z, MinAlt);
	if (Blend < 1) { Blend = FMath::Min(1.0, Blend + Real / .7); const double E = Blend * Blend * (3 - 2 * Blend); C.P = FMath::Lerp(From.P, C.P, E); C.Q = FQuat::Slerp(From.Q, C.Q, E); C.Fov = FMath::Lerp(From.Fov, C.Fov, E); }
	Now = C;
}
