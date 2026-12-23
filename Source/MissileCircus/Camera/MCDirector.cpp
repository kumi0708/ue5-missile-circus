#include "Camera/MCDirector.h"
using namespace MCMath;

FMCCamera FMCDirector::Look(const FVector& P, const FVector& Target, double Fov, double Roll)
{
	FMCCamera C; C.P = P; C.Fov = Fov; C.Focus = FVector::Dist(P, Target);
	C.Q = FRotationMatrix::MakeFromXZ((Target - P).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector), FVector::UpVector).ToQuat() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Roll)); return C;
}
int32 FMCDirector::ShotAt(double T) const { for (int32 i = List.Num() - 1; i > 0; i--) if (T >= List[i].T0) return i; return 0; }
FMCCamera FMCDirector::Eval(double T, bool bShake) const
{
	const int32 i = ShotAt(T); const FShot& S = List[i]; const double W = FDemoClock::World(T);
	FMCCamera C = S.F(T, W, FMath::Clamp((T - S.T0) / (S.T1 - S.T0), 0.0, 1.0)); C.Shot = i;
	if (bShake)
	{
		// Hand-held drift plus a decaying jolt from nearby large bursts; both are functions of time, not of history.
		double A = S.Shake * .16; for (const FMCBlast& B : Show.Blasts()) if (B.Kind > 0 && W >= B.T && W < B.T + 1.6) { const double D = FVector::Dist(B.P, C.P); A += 1.1 * B.Scale * FMath::Exp(-(W - B.T) * 3.2) / (1 + D / 140); }
		auto N = [&](double F, double P) { return FMath::Sin(T * F + P) * .6 + FMath::Sin(T * F * 2.17 + P * 1.7) * .3 + FMath::Sin(T * F * 4.3 + P * 2.9) * .12; };
		C.Q = C.Q * FRotator(N(2.3, 0) * A, N(1.9, 2) * A, N(1.5, 4) * A * .7).Quaternion();
	}
	return C;
}

void FMCDirector::Build()
{
	const FMCShow* S = &Show; const FVector Inf = FMCShow::InfinityCenter(); auto V = [](double X, double Y, double Z) { return FVector(X, Y, Z); };
	auto Add = [&](double T0, double T1, double Shake, TFunction<FMCCamera(double, double, double)> F) { List.Add({ T0, T1, MoveTemp(F), Shake }); };
	/** Travels with the hero in its level frame, moving from A to B while looking from La to Lb. */
	auto Ride = [&](double T0, double T1, FVector A, FVector B, FVector La, FVector Lb, double F0, double F1, double Shake = 1, double Roll = 0)
	{
		Add(T0, T1, Shake, [=](double T, double W, double s) { const double e = s * s * (3 - 2 * s) * .6 + s * .4; const FMCPose C = S->HeroCalm(W); return Look(C.At(FMath::Lerp(A, B, e)), C.At(FMath::Lerp(La, Lb, e)), FMath::Lerp(F0, F1, e), Roll * (1 - 2 * e)); });
	};
	/** Fixed in the world; the subject passes by. */
	auto Post = [&](double T0, double T1, double Anchor, FVector L, FVector Drift, double F0, double F1, double Shake = 1)
	{
		Add(T0, T1, Shake, [=](double T, double W, double s) { const FMCPose C = S->HeroCalm(Anchor); const FVector P = C.At(L + Drift * s); const FVector H = S->Hero(W).P; return Look(P, H, FMath::Lerp(F0, F1, s)); });
	};
	auto Orbit = [&](double T0, double T1, double R0, double R1, double A0, double A1, double E0, double E1, double F0, double F1, FVector Off = FVector::ZeroVector)
	{
		Add(T0, T1, .4, [=](double T, double W, double s) { const double e = s * s * (3 - 2 * s) * .5 + s * .5, A = FMath::DegreesToRadians(FMath::Lerp(A0, A1, e)), E = FMath::DegreesToRadians(FMath::Lerp(E0, E1, e)), R = FMath::Lerp(R0, R1, e); const FMCPose C = S->HeroCalm(W); return Look(C.At(Off + V(FMath::Cos(A) * FMath::Cos(E), FMath::Sin(A) * FMath::Cos(E), FMath::Sin(E)) * R), C.At(Off), FMath::Lerp(F0, F1, e)); });
	};
	/** Sits just behind one trail's head. */
	auto TrailRide = [&](double T0, double T1, double Want, int32 Nth, double Fov)
	{
		int32 Id = 0, n = 0; for (const FMCTrack& K : S->Tracks()) if (K.T0 <= Want && K.End() > T1 + .1 && K.T0 < T0 - .1 && n++ == Nth) { Id = K.Id; break; }
		Add(T0, T1, 1.6, [=](double T, double W, double s) { const FMCTrack& K = S->Tracks()[Id]; const FMCPose P = S->TrackPose(K, W), Q = S->TrackPose(K, W + .25); const FVector X = (P.X() + Q.X()).GetSafeNormal(); const FVector Sd = FVector::CrossProduct(FVector::UpVector, X).GetSafeNormal(); return Look(P.P - X * 13 + Sd * 3.4 + V(0, 0, 3.6), P.P + X * 60 + (S->Hero(W).P - P.P).GetSafeNormal() * 25, Fov, 10 * FMath::Sin(T * 1.7)); });
	};
	auto Sculpt = [&](double T0, double T1, double R0, double R1, double A0, double A1, double E0, double E1, double F0, double F1, FVector Aim = FVector::ZeroVector)
	{
		Add(T0, T1, .15, [=](double T, double W, double s) { const double e = s * .7 + s * s * (3 - 2 * s) * .3, A = FMath::DegreesToRadians(FMath::Lerp(A0, A1, e)), E = FMath::DegreesToRadians(FMath::Lerp(E0, E1, e)), R = FMath::Lerp(R0, R1, e); return Look(Inf + V(FMath::Cos(A) * FMath::Cos(E), FMath::Sin(A) * FMath::Cos(E), FMath::Sin(E)) * R, Inf + Aim, FMath::Lerp(F0, F1, e)); });
	};

	// 1 Prelude
	Ride(0, 6.25, V(-230, 46, 26), V(-62, 20, 9), V(120, -40, 6), V(30, -6, 1), 58, 48, .4);
	Ride(6.25, 10, V(15, -11.5, 2.6), V(6.5, -8.2, 2.9), V(4, 0, .4), V(3.2, 0, .8), 44, 40, .4);
	Ride(10, 12.5, V(-11.5, 8.5, 3.6), V(-9.0, 10.5, 2.4), V(0, 1.5, .2), V(-1, 2.2, .1), 56, 52, .5);
	Ride(12.5, 15, V(46, -15, -5), V(30, -11, -3), V(0, 0, 0), V(0, 0, 0), 34, 40, .8);
	Ride(15, 17.5, V(-3, 27, -3.5), V(5, 23, -2.2), V(0, 0, .6), V(1, 0, .8), 42, 40, .4);
	Ride(17.5, 20, V(-34, 13, 6), V(-58, 22, 12), V(200, 40, 24), V(500, 120, 70), 50, 56, .6);
	// 2 Swarm
	Add(20, 22.5, .6, [=](double T, double W, double s) { const FMCPose C = S->Actor(S->Actors()[4], W); return Look(C.At(FMath::Lerp(V(-88, 60, 40), V(-60, 52, 24), s)), C.At(V(16, -8, 4)), 52); });
	Ride(22.5, 26.25, V(-40, -14, 8), V(-30, 12, 6), V(260, 40, 40), V(120, 10, 12), 62, 58);
	Ride(26.25, 29.375, V(-150, -400, 130), V(60, -430, 150), V(60, 0, 40), V(40, 0, 30), 56, 56, .4);
	Ride(29.375, 31.875, V(-17, 12, 4.5), V(-13, 15, 2.0), V(6, 0, 0), V(4, 0, 0), 46, 42, .6);
	TrailRide(31.875, 34.375, 30.5, 9, 74);
	Ride(34.375, 37.5, V(78, -30, -12), V(52, -22, -6), V(-30, 0, 8), V(-20, 0, 4), 52, 56, 1.2);
	Ride(37.5, 41.25, V(-220, 330, 330), V(20, 390, 250), V(60, 0, 20), V(30, 0, 0), 62, 56, .3);
	Ride(41.25, 45, V(-58, 16, -14), V(-38, -14, -9), V(80, 0, 26), V(50, 0, 10), 70, 64, 1.2);
	Ride(45, 47.5, V(-30, 7, 5), V(-21, -6, 3), V(70, 0, 4), V(60, 0, 2), 70, 64, 1.5);
	Post(47.5, 50, 48.95, V(0, -62, -10), V(0, 0, 4), 46, 38, 1.4);
	// 3 Breakthrough
	Ride(50, 53.125, V(-34, 9, 7), V(-26, -6, 5), V(80, 0, -2), V(60, 0, 2), 60, 64, 1.2);
	Ride(53.125, 56.25, V(-48, -13, 8), V(-34, -9, 4), V(160, 20, 6), V(120, 10, 8), 62, 66, 1.4);
	Ride(56.25, 60, V(14, 33, 3), V(-6, 27, -3), V(6, 0, 1), V(0, 0, 0), 50, 44, 1.2);
	Ride(60, 63.125, V(54, -14, 5), V(36, -9, 1), V(-10, 0, 1), V(-4, 0, 0), 46, 48, 1.4);
	Ride(63.125, 66.875, V(-27, 5, 5.5), V(-21, -7, 3.6), V(80, 0, 4), V(60, 0, 4), 72, 66, 1.4);
	Post(66.875, 70, 68.6, V(120, -190, 34), V(-10, 20, -8), 58, 44, .8);
	Ride(70, 73.75, V(17, 10, -7.5), V(8, 13, -6), V(-2, 0, 0), V(-1, 0, 0), 58, 52, 1.4);
	Ride(73.75, 77.5, V(120, -34, 24), V(44, -20, 7), V(-20, 0, 6), V(0, 0, 0), 44, 48, 1);
	Ride(77.5, 80, V(-46, 15, 6), V(-150, 52, 34), V(60, 0, 14), V(120, 0, 40), 54, 60, .6);
	// 4 Counterpoint
	Orbit(80, 83.75, 150, 210, 200, 235, 34, 50, 56, 58);
	Orbit(83.75, 88.75, 215, 260, -115, -62, 12, 22, 60, 60, V(-90, 0, 0));
	Orbit(88.75, 92.5, 430, 300, 62, 24, 26, 14, 58, 54, V(-60, 0, 0));
	Ride(92.5, 96.25, V(24, -17, 4), V(13, -20, -1.5), V(0, 0, 0), V(0, 0, 0), 42, 38, .3);
	Ride(96.25, 100, V(-150, -120, 30), V(-60, -160, 60), V(380, 0, 30), V(300, 0, 40), 64, 64, .4);
	Orbit(100, 104.375, 430, 520, 185, 215, 62, 74, 62, 60, V(-140, 0, 0));
	Orbit(104.375, 110, 330, 620, -140, -78, 8, 26, 62, 60, V(-160, 0, 0));
	// 5 Ascension
	Ride(110, 114.375, V(-24, -10, -7), V(-32, 12, -9), V(40, 0, 8), V(60, 0, 14), 60, 62, 1);
	Ride(114.375, 118.75, V(25, -25, 3), V(6, -31, -5), V(0, 0, 0), V(-2, 0, 0), 46, 50, .6);
	Ride(118.75, 125, V(-150, -70, -50), V(-250, 60, -70), V(120, 0, 10), V(160, 0, 20), 64, 66, .3);
	Orbit(125, 131.25, 210, 330, 30, -14, 38, 30, 60, 62, V(-60, 0, 0));
	Orbit(131.25, 138.125, 700, 980, -150, -100, -8, 10, 60, 62, V(-250, 0, 0));
	Orbit(138.125, 145, 1050, 1500, -118, -72, 14, 24, 62, 62, V(-500, 0, 0));
	Ride(145, 150, V(28, 17, 4), V(17, 23, 5.5), V(0, 0, 0), V(-2, 0, 0), 46, 44, .2);
	// 6 Infinity
	Add(150, 155, .2, [=](double T, double W, double s) { const FMCPose H = S->HeroCalm(W); return Look(H.At(FMath::Lerp(V(-60, -20, 12), V(-34, 12, 6), s)), FMath::Lerp(H.At(V(40, 0, 0)), Inf, .04 + .10 * s), 66); });
	Sculpt(155, 160, 2100, 1700, 214, 192, 6, 14, 52, 54);
	Add(160, 164.375, .2, [=](double T, double W, double s) { const FMCPose H = S->HeroCalm(W); return Look(H.At(FMath::Lerp(V(-40, 26, 9), V(-26, 20, 4), s)), FMath::Lerp(H.At(V(30, 0, 0)), Inf, .10 + .25 * s), 64); });
	Sculpt(164.375, 171.25, 1500, 1250, 250, 296, 52, 30, 60, 60);
	Sculpt(171.25, 175, 980, 560, 300, 336, 16, 4, 74, 84);
	// 7 Epilogue
	Sculpt(175, 177.5, 900, 1500, 338, 345, 5, 3, 62, 56);
	Ride(177.5, 180.01, V(-30, 7, 3.2), V(-52, 10, 5), V(200, 0, 2), V(200, 0, -2), 46, 40, .2);
}
