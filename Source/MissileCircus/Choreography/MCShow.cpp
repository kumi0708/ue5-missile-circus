#include "Choreography/MCShow.h"
#include "Algo/BinarySearch.h"
#include "Algo/Sort.h"
#include "Templates/Sorting.h"
#include "Async/ParallelFor.h"

using namespace MCMath;

const TArray<FMCChapter>& FMCShow::Chapters()
{
	static const TArray<FMCChapter> C = {
		{ TEXT("Prelude"), TEXT("雲海の静寂"), TEXT("Prelude"), 0, 20, 8 }, { TEXT("Swarm"), TEXT("交錯"), TEXT("Swarm"), 20, 50, 42 },
		{ TEXT("Breakthrough"), TEXT("煙の回廊"), TEXT("Breakthrough"), 50, 80, 66 }, { TEXT("Counterpoint"), TEXT("舞う軌跡"), TEXT("Counterpoint"), 80, 110, 101 },
		{ TEXT("Ascension"), TEXT("上昇"), TEXT("Ascension"), 110, 150, 143 }, { TEXT("Infinity"), TEXT("軌跡の芸術"), TEXT("Infinity"), 150, 175, 169 },
		{ TEXT("Epilogue"), TEXT("静けさ"), TEXT("Epilogue"), 175, 180, 178 } };
	return C;
}
int32 FMCShow::ChapterAt(double T) { const auto& C = Chapters(); for (int32 i = C.Num() - 1; i > 0; i--) if (T >= C[i].Start) return i; return 0; }

void FMCShow::Build(float Density)
{
	struct FKey { double T, X, Y, Z; };
	static const FKey Keys[] = {
		{ -10, -2300, 0, 3420 }, { 0, 0, 0, 3300 }, { 5, 1150, 30, 3190 }, { 10, 2300, 0, 3130 }, { 15, 3450, -90, 3170 }, { 20, 4600, 0, 3290 },
		{ 24, 5480, 260, 3480 }, { 28, 6280, 820, 3380 }, { 31, 6900, 1020, 3260 }, { 34, 7560, 700, 3560 }, { 37, 8160, 60, 3940 }, { 40, 8700, -560, 3780 },
		{ 43, 9260, -820, 3420 }, { 46, 9900, -480, 3180 }, { 50, 10800, 60, 3060 }, { 54, 11700, 380, 2840 }, { 58, 12600, 420, 2680 }, { 62, 13480, 60, 2720 },
		{ 66, 14360, -330, 2900 }, { 70, 15240, -380, 2830 }, { 74, 16120, -60, 3000 }, { 77, 16780, 120, 3340 }, { 80, 17440, 80, 3680 },
		{ 85, 18520, -320, 3960 }, { 90, 19600, -120, 3780 }, { 95, 20680, 340, 3900 }, { 100, 21760, 220, 4120 }, { 105, 22840, -160, 4020 }, { 110, 23900, 0, 4180 },
		{ 114, 24760, 30, 4760 }, { 118, 25520, 40, 5960 }, { 123, 26320, 40, 8300 }, { 128, 26980, 20, 11300 }, { 133, 27560, 0, 14800 }, { 138, 28120, 0, 18500 },
		{ 143, 28720, 0, 22000 }, { 148, 29480, 0, 24900 }, { 153, 30400, 60, 26700 }, { 158, 31380, 760, 27500 }, { 163, 32600, 1420, 27700 }, { 168, 33900, 1260, 27800 },
		{ 172, 34760, 700, 27780 }, { 175, 35380, 330, 27740 }, { 178, 35990, -20, 27700 }, { 181, 36600, -370, 27690 }, { 190, 38420, -1420, 27680 } };
	TArray<double> T; TArray<FVector> P;
	for (const FKey& K : Keys) { T.Add(K.T); P.Add(FVector(K.X, K.Y, K.Z)); }
	Path.Build(T, P);
	CalmTable.SetNumUninitialized(int32((192 - CalmFrom) * CalmRate) + 2); ParallelFor(CalmTable.Num(), [&](int32 i) { CalmTable[i] = CalmExact(CalmFrom + i / CalmRate); });

	ActorDefs = {
		{ EMCCraft::Hero, TEXT("主役機 AURELIA"), TEXT("Hero AURELIA"), -10, 190, 0 },
		{ EMCCraft::Escort, TEXT("僚機 1"), TEXT("Escort 1"), -10, 150, 0 }, { EMCCraft::Escort, TEXT("僚機 2"), TEXT("Escort 2"), -10, 150, 1 }, { EMCCraft::Escort, TEXT("僚機 3"), TEXT("Escort 3"), 78, 150, 2 },
		{ EMCCraft::Heavy, TEXT("大型機 1"), TEXT("Heavy 1"), 4, 60, 0 }, { EMCCraft::Heavy, TEXT("大型機 2"), TEXT("Heavy 2"), 4, 60, 1 }, { EMCCraft::Heavy, TEXT("大型機 3"), TEXT("Heavy 3"), 78, 128, 2 } };
	for (int32 i = 0; i < 10; i++) ActorDefs.Add({ EMCCraft::Drone, TEXT("無人機"), TEXT("Drone"), i < 6 ? 19.0 : 50.0, i < 6 ? 78.0 : 118.0, i });
	BuildTracks(Density);
	BuildBlasts();
}

double FMCShow::WingSpread(double T) const { return FMath::Clamp(1 - Window(11.6, 21, 1.1, T) - Window(33, 41, .8, T) - Window(74, 82, .8, T) - Smooth(110, 111.5, T) + Smooth(152, 155, T), 0.0, 1.0); }
double FMCShow::Thrust(double T) const { return .55 + .75 * Window(12, 19.5, .5, T) + .5 * Window(33.5, 38, .5, T) + .65 * Window(74.5, 82, .5, T) + .8 * Window(110.5, 151, 1.5, T) - .25 * Smooth(152, 156, T); }

FMCPose FMCShow::Hero(double T) const
{
	const FVector V = Path.Eval(T, 1), X = V.GetSafeNormal();
	// A craft rolls with inertia: average the acceleration over about a second so that a reversing turn becomes a steady roll.
	FVector A(0); double Sum = 0; for (int32 i = -6; i <= 6; i++) { const double G = 1 - FMath::Square(i / 7.0); A += Path.Eval(T + i * .11, 2) * G; Sum += G; } A /= Sum;
	// Bank into the turn: the lift direction balances sideways acceleration and gravity, exaggerated for the camera.
	// In a steep climb "up" carries no information, so sideways acceleration fades out and the belly keeps its heading.
	const double Level = 1 - X.Z * X.Z; const FVector Lift = FVector(0, 0, 9.8) + A * 1.9 * Level * Level; const FVector Up = (Lift - X * (Lift | X)).GetSafeNormal();
	double Roll = 0;
	auto Spin = [&](double S, double E, double Turns) { Roll += Smoother(S, E, T) * Turns * 2 * PI; };
	Spin(12.1, 14.2, 1); Spin(35.2, 37.3, -1); Spin(44.4, 46.5, 1); Spin(75.0, 77.1, 1); Spin(93.8, 95.9, -1); Spin(112.0, 114.6, 1); Spin(159, 163, -1);
	const FQuat Q = FRotationMatrix::MakeFromXZ(X, Up).ToQuat();
	const double B = .012; const FVector Bob(0, .35 * FMath::Sin(T * 1.3) * FMath::Sin(T * .41), .30 * FMath::Sin(T * .97 + 1));
	return { Path.Eval(T) + Bob, Q * FQuat(FVector::ForwardVector, Roll + B * FMath::Sin(T * 1.7)) };
}
FMCPose FMCShow::HeroCalm(double T) const
{
	const double X = FMath::Clamp((T - CalmFrom) * CalmRate, 0.0, CalmTable.Num() - 1.001); const int32 i = int32(X); const double F = X - i;
	const FMCPose& A = CalmTable[i]; const FMCPose& B = CalmTable[i + 1];
	return { FMath::Lerp(A.P, B.P, F), FQuat::FastLerp(A.Q, B.Q, F).GetNormalized() };
}
FMCPose FMCShow::CalmExact(double T) const
{
	FVector V(0); for (int32 i = -4; i <= 4; i++) V += Path.Eval(T + i * .35, 1);
	return { Path.Eval(T), FRotationMatrix::MakeFromXZ(V.GetSafeNormal(), FVector::UpVector).ToQuat() };
}

FMCPose FMCShow::Actor(const FMCActorDef& D, double T) const
{
	if (D.Kind == EMCCraft::Hero) return Hero(T);
	auto Posed = [&](auto&& Pos, double BankGain)
	{
		const double H = .05; const FVector P0 = Pos(T - H), P1 = Pos(T), P2 = Pos(T + H), V = (P2 - P0) / (2 * H), A = (P2 - P1 * 2 + P0) / (H * H);
		const FVector X = V.GetSafeNormal(), L = FVector(0, 0, 9.8) + A * BankGain;
		return FMCPose{ P1, FRotationMatrix::MakeFromXZ(X, (L - X * (L | X)).GetSafeNormal()).ToQuat() };
	};
	const int32 I = D.Index;
	if (D.Kind == EMCCraft::Escort)
		return Posed([&](double S)
		{
			const double Lag = .16 + .07 * I; const FMCPose C = HeroCalm(S - Lag);
			static const FVector Home[3] = { FVector(-24, -30, 3), FVector(-40, 34, -5), FVector(-58, -8, 14) };
			const double Loose = Window(20, 50, 4, S) * 2.6 + Window(50, 80, 4, S) * 3.2 + Window(80, 111, 3, S) * 1.6 + Smooth(110, 118, S) * .9;
			FVector O = Home[I] * (1 + Loose) + FVector(FMath::Sin(S * .31 + I * 2) * 5, FMath::Sin(S * .43 + I) * 4, FMath::Sin(S * .57 + I * 3) * 3) * (1 + Loose * 2);
			// Counterpoint: the three wind around the hero's path.
			const double W = Window(82, 109, 2.5, S), Ph = (S - 82) * .85 + I * 2 * PI / 3;
			O = FMath::Lerp(O, FVector(-10 - 22 * I, FMath::Cos(Ph) * 46, FMath::Sin(Ph) * 46), W);
			return C.At(O);
		}, 1.6);
	if (D.Kind == EMCCraft::Heavy)
		return Posed([&](double S)
		{
			static const FVector H[3] = { FVector(1500, 760, 330), FVector(2300, -900, 520), FVector(1900, 640, 460) };
			const FMCPose C = HeroCalm(I == 2 ? 78 + (S - 78) * .985 : 4 + (S - 4) * (S < 4 ? 1 : .99));
			const FVector Base = Path.Eval(I == 2 ? 92 : 22) + FVector((S - (I == 2 ? 92 : 22)) * 205, 0, 0);
			return Base + H[I] + FVector(0, 30 * FMath::Sin(S * .11 + I), 14 * FMath::Sin(S * .17 + I * 2)) + C.P * 0;
		}, 1.0);
	return Posed([&](double S)
	{
		const FMCPose C = HeroCalm(S - .35 - I * .11); const double Ph = S * (.35 + .05 * (I % 3)) * (I & 1 ? 1 : -1) + I * 2.4;
		const double R = 120 + 26 * (I % 4) + 40 * FMath::Sin(S * .23 + I);
		return C.At(FVector(60 - 45 * (I % 5) + 40 * FMath::Sin(S * .37 + I * 1.7), FMath::Cos(Ph) * R, FMath::Sin(Ph) * R * .7 + 20));
	}, 1.8);
}

// ---- Trails ---------------------------------------------------------------------------------------------------------

FVector FMCShow::TrackPos(const FMCTrack& K, double T) const
{
	const double U = T - K.T0, D = .55; const double Ease = (1 - FMath::Exp(-D * U)) / D;
	const FVector Free = K.Start + K.StartVel * U + K.Kick * Ease;
	if (K.bBurst)       // fountain: thrown outwards from a point, curling back over the top
	{
		const double W = Smoother(.1, 1, U / K.Dur); const FVector Ax = K.StartVel.GetSafeNormal(); const FVector Side = FVector::CrossProduct(Ax, K.Kick).GetSafeNormal();
		return Free + Ax * (K.Radius * W * U / K.Dur) + Side * (K.Amp * FMath::Sin(U * K.Freq * 2 * PI + K.Phase) * W);
	}
	FVector Goal;
	if (K.bBraid)
	{
		const FMCPose C = HeroCalm(T - K.Lag); const double A = K.Phase + K.Twist * (T - K.T0);
		const double R = K.Radius * (1 + .22 * FMath::Sin(A * .5 + K.Phase * 3));
		Goal = C.At(FVector(K.Offset.X, FMath::Cos(A) * R + K.Offset.Y, FMath::Sin(A) * R + K.Offset.Z));
	}
	else
	{
		// Overtakers close in from behind, stream past the hero and pull ahead, leaving their smoke across the view.
		const FMCPose C = HeroCalm(T - K.Lag + K.Overtake * Smooth(.30, 1.05, U / K.Dur)); const double Tight = 1 - (K.Overtake > 0 ? .25 : .55) * Smooth(.45, 1, U / K.Dur);
		Goal = C.At(K.Offset * Tight);
	}
	const double W = Smoother(0, 1, U / K.Join);
	FVector P = FMath::Lerp(Free, Goal, W);
	if (K.Amp > 0)
	{
		const FVector Ax = (Goal - Free).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector); FVector S1, S2; Ax.FindBestAxisVectors(S1, S2);
		// Fixed reference axes avoid flips when the blend direction rotates.
		S1 = FVector::RightVector; S2 = FVector::UpVector;
		const double A = K.Phase + U * K.Freq * 2 * PI, E = K.Amp * Smooth(.25, 1.1, U) * (1 - .6 * Smooth(.6, 1, U / K.Dur));
		P += S1 * (FMath::Cos(A) * E) + S2 * (FMath::Sin(A) * E);
	}
	return P;
}
FMCPose FMCShow::TrackPose(const FMCTrack& K, double T) const
{
	const FVector P = TrackPos(K, T), V = TrackPos(K, T + .02) - TrackPos(K, T - .02);
	return { P, FRotationMatrix::MakeFromX(V.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector)).ToQuat() * FQuat(FVector::ForwardVector, K.Phase + (T - K.T0) * 2.2) };
}

void FMCShow::BuildTracks(float Density)
{
	TrackList.Reset(); int32 Group = 0;
	const FVector3f Amber(1.f, .50f, .16f), Blue(.22f, .55f, 1.f), White(1.f, .86f, .70f), Rose(1.f, .32f, .30f), Mint(.35f, 1.f, .80f);
	auto Count = [&](int32 N, int32 Lead) { return FMath::Max(FMath::Min(N, Lead), FMath::RoundToInt(N * Density)); };
	auto Launcher = [&](int32 Which, double T) -> FMCPose
	{
		for (const FMCActorDef& A : ActorDefs) if ((Which < 10 && A.Kind == EMCCraft::Heavy && A.Index == Which) || (Which >= 10 && Which < 20 && A.Kind == EMCCraft::Drone && A.Index == Which - 10) || (Which >= 20 && A.Kind == EMCCraft::Escort && A.Index == Which - 20)) return Actor(A, T);
		return Hero(T);
	};
	auto VelOf = [&](int32 Which, double T) { return (Launcher(Which, T + .02).P - Launcher(Which, T - .02).P) / .04; };

	/** A wave released from a craft: fans out, then folds onto the hero's path and follows its line. */
	auto Wave = [&](double T0, int32 N, double Spread, int32 From, EMCCurve Curve, double Dur, double Fan, double LagMin, double LagMax, int32 Smoke, FVector3f Light, double Tube)
	{
		const int32 G = Group++; N = Count(N, 12);
		for (int32 i = 0; i < N; i++)
		{
			FRng R(Seed + G * 7919 + i * 31); FMCTrack K; K.Chapter = ChapterAt(T0); K.Group = G; K.Seed = R.Next(); K.Curve = Curve;
			K.T0 = T0 + Spread * i / N + R.R(0, .02); const FMCPose L = Launcher(From, K.T0); K.StartVel = VelOf(From, K.T0);
			const int32 Row = i % 8; K.Start = L.At(From < 10 ? FVector(20 - 6 * (i % 6), (Row - 3.5) * 5.5, 3) : FVector(-1, (Row & 1 ? 2 : -2), -.4));
			// The fan is an ordered rosette, not noise: angle advances by the golden angle.
			const double A = i * 2.39996, Rad = Fan * (.45 + .55 * FMath::Sqrt((i + .5) / N));
			K.Kick = L.Q.RotateVector(FVector(R.R(-.10, .22) * Fan, FMath::Cos(A) * Rad, FMath::Abs(FMath::Sin(A)) * Rad * .85 + Fan * .15 - (From >= 10 ? Fan * .4 : 0)));
			K.Dur = Dur * R.R(.9, 1.1); K.Join = K.Dur * R.R(.62, .82); K.Lag = FMath::Lerp(LagMin, LagMax, double(i) / N) + R.R(0, .10);
			const double B = A * 1.7, Q = Tube * (.7 + 1.5 * R.U()) + 16; if (R.U() < .62) K.Overtake = K.Lag + R.R(.3, 2.4); K.Offset = FVector(0, FMath::Cos(B) * Q, FMath::Sin(B) * Q);
			K.Phase = R.R(0, 2 * PI); K.Freq = R.R(.45, .85) * (R.U() < .5 ? 1 : -1);
			K.Amp = Curve == EMCCurve::Spiral ? R.R(12, 26) : Curve == EMCCurve::Arc ? R.R(2, 6) : R.R(.5, 2);
			K.Smoke = Smoke; K.Light = Light; K.Width = R.R(.85, 1.2); K.SmokeLife = R.R(6.2, 8.4); TrackList.Add(K);
		}
	};
	/** Strands wound around the hero's path at a constant twist. */
	auto Braid = [&](double T0, int32 Strands, int32 PerStrand, double Radius, double Twist, double Dur, double LagStep, FVector Center, int32 From, int32 Smoke, FVector3f A, FVector3f B, double LightLife, float Opacity)
	{
		const int32 G = Group++; PerStrand = Count(PerStrand, 3);
		for (int32 s = 0; s < Strands; s++) for (int32 j = 0; j < PerStrand; j++)
		{
			FRng R(Seed + G * 7919 + s * 131 + j * 31); FMCTrack K; K.Chapter = ChapterAt(T0); K.Group = G; K.Seed = R.Next(); K.Curve = EMCCurve::Ribbon; K.bBraid = true;
			K.T0 = T0 + j * .11 + s * .015; const FMCPose L = Launcher(From, K.T0); K.Start = L.At(FVector(-3, (s & 1 ? 1.5 : -1.5), -.5)); K.StartVel = VelOf(From, K.T0);
			const double Ph = s * 2 * PI / Strands; K.Phase = Ph + j * LagStep * Twist; K.Twist = Twist; K.Radius = Radius * (1 + .10 * (j % 3)); K.Lag = .15 + j * LagStep - (K.Chapter == 4 ? 1.25 : 0); K.Offset = Center;
			K.Kick = L.Q.RotateVector(FVector(-30, FMath::Cos(Ph) * 110, FMath::Sin(Ph) * 110)); K.Dur = Dur + R.R(-.3, .3); K.Join = 2.2;
			K.Smoke = Smoke; K.Light = s & 1 ? A : B; K.LightLife = LightLife; K.SmokeOpacity = Opacity; K.SmokeLife = R.R(6.5, 8); TrackList.Add(K);
		}
	};
	/** Spherical rosette opening ahead of the path. */
	auto Burst = [&](double T0, int32 N, FVector Local, double Speed, double Dur, int32 Smoke, FVector3f A, FVector3f B, double LightLife, float Opacity)
	{
		const int32 G = Group++; N = Count(N, 16); const FMCPose C = HeroCalm(T0); const FVector P = C.At(Local), V = Path.Eval(T0, 1) * .55;
		for (int32 i = 0; i < N; i++)
		{
			FRng R(Seed + G * 7919 + i * 31); FMCTrack K; K.Chapter = ChapterAt(T0); K.Group = G; K.Seed = R.Next(); K.Curve = EMCCurve::Arc; K.bBurst = true;
			const double Z = 1 - 2 * (i + .5) / N, Q = FMath::Sqrt(1 - Z * Z), An = i * 2.39996; const FVector D(Z, FMath::Cos(An) * Q, FMath::Sin(An) * Q);
			K.T0 = T0 + (i % 4) * .05; K.Start = P + D * 4; K.StartVel = V; K.Kick = C.Q.RotateVector(D) * Speed * (i % 3 == 0 ? 1.25 : 1); K.Radius = Speed * 1.3; K.Amp = Speed * .32; K.Freq = .16; K.Phase = 0;
			K.Dur = Dur * R.R(.94, 1.06); K.Join = Dur; K.Smoke = Smoke; K.Light = i % 2 ? A : B; K.LightLife = LightLife; K.SmokeOpacity = Opacity; K.SmokeLife = 7; TrackList.Add(K);
		}
	};

	const double b = Beat;      // releases sit on the beat grid
	// Swarm: quiet - growth - pause - maximum density
	Wave(b * 34, 24, 1.2, 0, EMCCurve::Direct, 6.0, 120, .8, 1.8, 0, White, 16);
	Wave(b * 38, 72, 1.8, 0, EMCCurve::Arc, 6.4, 260, .7, 2.2, 0, Amber, 24);
	Wave(b * 42, 110, 1.9, 1, EMCCurve::Spiral, 6.6, 300, .8, 2.6, 2, Blue, 30);
	Wave(b * 45, 60, 1.0, 0, EMCCurve::Direct, 5.2, 150, .5, 1.6, 0, White, 18);
	Wave(b * 54, 170, 2.0, 0, EMCCurve::Arc, 6.6, 380, .6, 2.5, 0, Amber, 30);
	Wave(b * 57, 200, 2.2, 1, EMCCurve::Spiral, 7.0, 420, .7, 3.0, 2, Blue, 36);
	Wave(b * 61, 240, 2.4, 0, EMCCurve::Arc, 7.0, 460, .5, 3.0, 1, Amber, 34);
	Wave(b * 65, 220, 2.2, 1, EMCCurve::Direct, 6.4, 300, .6, 2.6, 0, White, 30);
	for (int32 d = 0; d < 6; d++) Wave(b * (50 + d * 4), 16, .5, 10 + d, EMCCurve::Spiral, 4.6, 110, .5, 1.4, d & 1 ? 0 : 7, Rose, 18);
	// Breakthrough: shorter, closer volleys through the smoke
	for (int32 k = 0; k < 8; k++) Wave(b * (82 + k * 5), 56, 1.1, k < 3 ? k & 1 : 10 + k, k & 1 ? EMCCurve::Spiral : EMCCurve::Arc, 4.8, k < 3 ? 260 : 130, .4, 1.8, k % 3 == 0 ? 7 : 1, Amber, 24);
	// Counterpoint: braids and rosettes answering each other
	Braid(b * 131, 4, 14, 62, 1.15, 9.5, .16, FVector::ZeroVector, 20, 0, Blue, White, .8, .85f);
	Braid(b * 139, 6, 12, 118, -.80, 10, .18, FVector::ZeroVector, 21, 2, Blue, Mint, .8, .75f);
	Burst(b * 144, 90, FVector(420, 0, 60), 150, 5.5, 0, Amber, White, .5, .8f);
	Braid(b * 151, 3, 18, 40, 1.9, 9, .12, FVector::ZeroVector, 22, 7, Amber, Rose, .9, .85f);
	Burst(b * 156, 120, FVector(620, -80, 40), 190, 6, 2, Blue, White, .5, .8f);
	Braid(b * 160, 8, 13, 165, .62, 10.5, .20, FVector::ZeroVector, 20, 0, White, Amber, .8, .8f);
	Burst(b * 166, 150, FVector(700, 60, 80), 210, 6, 7, Amber, Rose, .5, .8f);
	Wave(b * 134, 90, 1.6, 2, EMCCurve::Arc, 6.4, 320, .7, 2.4, 2, Blue, 40); Wave(b * 148, 100, 1.6, 2, EMCCurve::Spiral, 6.4, 340, .7, 2.6, 0, White, 40);
	// Ascension: columns of light climbing with the hero; smoke thins as the air does
	Braid(b * 176, 6, 14, 70, 1.25, 12, .22, FVector::ZeroVector, 20, 0, Blue, White, 2.4, .40f);
	Braid(b * 188, 10, 12, 150, -.95, 14, .24, FVector::ZeroVector, 21, 5, Amber, Blue, 3.2, .12f);
	Braid(b * 202, 12, 12, 270, .75, 15, .26, FVector::ZeroVector, 22, 5, Blue, Mint, 4.0, .05f);
	Braid(b * 214, 16, 10, 430, -.60, 16, .28, FVector::ZeroVector, 20, 5, Amber, Rose, 4.6, .03f);
	Burst(b * 220, 200, FVector(900, 0, 0), 330, 8, 5, Amber, Blue, 3.4, .06f);
	Burst(b * 230, 240, FVector(1000, 0, 0), 420, 8, 5, Blue, Mint, 3.8, .04f);

	Algo::SortBy(TrackList, [](const FMCTrack& K) { return K.T0; });
	MaxDur = 0; for (int32 i = 0; i < TrackList.Num(); i++) { TrackList[i].Id = i; MaxDur = FMath::Max(MaxDur, TrackList[i].Dur); }
}

void FMCShow::BuildBlasts()
{
	BlastList.Reset();
	// Some trails end in a burst, others just fade. Which ones is part of the authored seed.
	for (const FMCTrack& K : TrackList)
	{
		if (K.Chapter > 3 || K.bBurst) continue;
		FRng R(K.Seed ^ 0x51ed); const double Chance = K.Chapter == 2 ? .30 : K.bBraid ? .06 : .15;
		if (R.U() < Chance) BlastList.Add({ K.End(), TrackPos(K, K.End()), R.R(.55, 1.05), 0, R.Next(), Path.Eval(K.End(), 1) * .10 });
	}
	// Large authored bursts on the bars, placed beside the hero's path.
	struct FBig { double Beat; FVector L; double S; int32 Kind; };
	static const FBig Big[] = { { 61, FVector(500, 150, 60), 2.0, 1 }, { 67, FVector(430, -170, -30), 2.2, 1 }, { 72, FVector(560, 60, 120), 2.4, 1 },
		{ 84, FVector(520, -90, 40), 2.6, 1 }, { 88, FVector(600, 120, -20), 3.0, 2 }, { 92, FVector(470, -70, 70), 2.6, 1 }, { 95, FVector(560, 100, 30), 2.4, 1 }, { 98, FVector(640, -130, -40), 3.2, 2 },
		{ 100, FVector(420, 60, 50), 2.2, 1 }, { 104, FVector(600, -60, 10), 3.4, 1 }, { 106, FVector(520, 130, 60), 2.8, 2 }, { 109, FVector(480, -100, -20), 2.8, 1 }, { 112, FVector(620, 70, 40), 3.4, 1 },
		{ 115, FVector(520, -50, 60), 3.0, 2 }, { 118, FVector(560, 40, -10), 3.8, 1 }, { 120, FVector(420, -90, 20), 3.0, 1 }, { 144, FVector(420, 0, 60), 1.6, 1 }, { 156, FVector(620, -80, 40), 1.8, 1 }, { 166, FVector(700, 60, 80), 2.0, 1 } };
	int32 i = 0;
	for (const FBig& B : Big) { const double T = B.Beat * Beat; BlastList.Add({ T, HeroCalm(T).At(B.L), B.S, B.Kind, Seed + 977u * ++i, FVector::ZeroVector }); }
	Algo::SortBy(BlastList, [](const FMCBlast& B) { return B.T; });
}

void FMCShow::AliveTracks(double T, TArray<int32>& Out) const
{
	Out.Reset();
	for (int32 i = Algo::LowerBoundBy(TrackList, T - MaxDur, [](const FMCTrack& K) { return K.T0; }); i < TrackList.Num() && TrackList[i].T0 <= T; i++) if (T < TrackList[i].End()) Out.Add(i);
}
int32 FMCShow::CountAlive(double T) const { TArray<int32> A; AliveTracks(T, A); return A.Num(); }

uint32 FMCShow::StateHash(double T) const
{
	uint32 H = 0; TArray<int32> A; AliveTracks(T, A);
	auto Mix = [&](const FVector& V) { const FIntVector I(FMath::RoundToInt(V.X * 1000), FMath::RoundToInt(V.Y * 1000), FMath::RoundToInt(V.Z * 1000)); H = FCrc::MemCrc32(&I, sizeof(I), H); };
	for (int32 i : A) { H = FCrc::MemCrc32(&i, 4, H); Mix(TrackPos(TrackList[i], T)); }
	for (const FMCActorDef& D : ActorDefs) if (ActorAlive(D, T)) { const FMCPose P = Actor(D, T); Mix(P.P); Mix(P.X()); }
	return H;
}

// ---- Bake -----------------------------------------------------------------------------------------------------------

TSharedPtr<FMCStaticData, ESPMode::ThreadSafe> FMCShow::BakeStatic() const
{
	auto Data = MakeShared<FMCStaticData, ESPMode::ThreadSafe>();
	struct FPart { TArray<FMCPuff> Puffs; TArray<FMCGlow> Trails, Sparks; };
	auto Puff = [](FPart& O, double T, const FVector& P, const FVector& V, double Life, double Size, double Grow, int32 Style, double Op, int32 Cat, const FVector& Ax = FVector::ForwardVector, int32 Sp = 0)
	{
		FMCPuff U; U.P = FVector3f(P); U.Birth = T; U.Vx = V.X; U.Vy = V.Y; U.Vz = V.Z; U.Life = Life; U.Size = Size; U.Grow = Grow; U.Misc = FMCPuff::PackMisc(Style, Op, Cat, Ax, Sp); O.Puffs.Add(U);
	};
	TArray<FPart> Parts; Parts.SetNum(TrackList.Num() + BlastList.Num() + ActorDefs.Num());

	ParallelFor(TrackList.Num(), [&](int32 i)
	{
		const FMCTrack& K = TrackList[i]; FPart& O = Parts[i]; FRng R(K.Seed);
		// Even spacing in distance, so fast arcs do not break into beads.
		const double Step = K.Chapter == 4 ? 14 : 5.6; double Next = 0, Dist = 0; FVector Prev = TrackPos(K, K.T0); const double Dt = 1 / 60.0;
		const double Thin = K.SmokeOpacity; const int32 Sp = K.Chapter == 4 ? 2 : 1;
		for (double T = K.T0 + Dt; T < K.End(); T += Dt)
		{
			const FVector P = TrackPos(K, T); const double L = FVector::Dist(P, Prev);
			while (Next < Dist + L)
			{
				const double S = (Next - Dist) / FMath::Max(L, 1e-6); const double Bt = T - Dt + Dt * S, Age = Bt - K.T0;
				const double Fade = 1 - .7 * Smooth(.8, 1, Age / K.Dur);
				Puff(O, Bt, FMath::Lerp(Prev, P, S), R.Dir() * R.R(.4, 1.8) + (P - Prev) / Dt * .02, K.SmokeLife * R.R(.85, 1.1), .95 * K.Width * R.R(.92, 1.08), (K.Chapter == 4 ? 8 : 4.4) * K.Width * R.R(.85, 1.15), K.Smoke, .50 * Thin * Fade * R.R(.9, 1.1), int32(K.Curve), P - Prev, Sp);
				Next += Step * R.R(.93, 1.07);
			}
			Dist += L; Prev = P;
		}
		const double Seg = K.LightLife > 1 ? .10 : .04; const float Gain = K.LightLife > 1 ? 4.f : K.LightLife > .4 ? 14.f : 20.f;
		for (double T = K.T0; T < K.End() - Seg; T += Seg) O.Trails.Add({ FVector3f(TrackPos(K, T)), K.LightLife > .4 ? .42f : .34f, FVector3f(TrackPos(K, T + Seg)), float(T), K.Light * Gain, float(K.LightLife) });
	});

	ParallelFor(BlastList.Num(), [&](int32 i)
	{
		const FMCBlast& B = BlastList[i]; FPart& O = Parts[TrackList.Num() + i]; FRng R(B.Seed); const double S = B.Scale; const bool bBig = B.Kind > 0;
		// Layers: hot core, rolling fire lobes, soot, ballistic streamers, sparks.
		const int32 Lobes = bBig ? 9 : 4; TArray<FVector> Lobe; for (int32 k = 0; k < Lobes; k++) Lobe.Add(R.Dir() * R.R(.5, 1));
		const int32 Fire = bBig ? 90 : 26, Soot = bBig ? 80 : 14;
		for (int32 k = 0; k < Fire; k++)
		{
			const FVector D = (Lobe[k % Lobes] + R.Dir() * .55) * S;
			Puff(O, B.T + R.R(0, .10), B.P + D * R.R(0, 4), D * R.R(18, 46) + B.Vel, R.R(1.5, 3.2) * FMath::Sqrt(S), R.R(1.6, 3.4) * S, R.R(4.5, 8.5) * S, 3, R.R(.75, 1), 4);
		}
		for (int32 k = 0; k < Soot; k++)
		{
			const FVector D = (Lobe[k % Lobes] * 1.15 + R.Dir() * .5) * S;
			Puff(O, B.T + R.R(.10, .55), B.P + D * R.R(3, 9), D * R.R(12, 34) + B.Vel, R.R(5, 9), R.R(2.5, 4.5) * S, R.R(6, 11) * S, B.Kind == 2 ? 4 : 6, R.R(.35, .70), 4);
		}
		for (int32 k = 0; k < (bBig ? 14 : 3); k++)
		{
			const FVector V = (R.Dir() + FVector(0, 0, .35)) * R.R(45, 95) * FMath::Sqrt(S); const int32 N = bBig ? 34 : 14;
			for (int32 j = 0; j < N; j++)
			{
				const double A = j * .045, E = (1 - FMath::Exp(-1.1 * A)) / 1.1; const FVector P = B.P + V * E - FVector(0, 0, 4.9) * A * A;
				Puff(O, B.T + A, P, V * .05, R.R(3, 5.5), (1.1 - j * .02) * FMath::Sqrt(S), R.R(1.6, 2.8), j < N / 4 ? 3 : 6, .6 * (1 - double(j) / N * .7), 4, V, 1);
			}
		}
		for (int32 k = 0; k < (bBig ? 170 : 26); k++)
		{
			const FVector V = (R.Dir() + FVector(0, 0, .15)) * R.R(30, 170) * FMath::Sqrt(S); const float Hot = R.R(.4, 1);
			O.Sparks.Add({ FVector3f(B.P), float(R.R(.10, .24)), FVector3f(V), float(B.T + R.R(0, .05)), FVector3f(1.f, .35f + .35f * Hot, .08f + .25f * Hot) * 38.f, float(R.R(.6, 2.4)) });
		}
	});

	ParallelFor(ActorDefs.Num(), [&](int32 i)
	{
		const FMCActorDef& D = ActorDefs[i]; FPart& O = Parts[TrackList.Num() + BlastList.Num() + i]; FRng R(Seed + 13 * i);
		if (D.Kind == EMCCraft::Drone) return;
		const double End = FMath::Min(D.To, 176.0), Dt = D.Kind == EMCCraft::Heavy ? .06 : .02;
		for (double T = FMath::Max(D.From, -8.0); T < End; T += Dt)
		{
			const FMCPose P = Actor(D, T); const FVector Vj = R.Dir() * .6, Go = Actor(D, T + .02).P - Actor(D, T - .02).P;
			if (D.Kind == EMCCraft::Heavy) { for (int32 s = -1; s <= 1; s += 2) for (int32 e = 0; e < 2; e++) Puff(O, T, P.At(FVector(-46, s * (16 + 14 * e), 2)), Vj, 9, 2.4, 6.5, 5, .22, 5, Go, 2); continue; }
			const double Alt = P.P.Z; const double G = (Path.Eval(T, 2)).Size() / 9.8;
			const double Gap = (Path.Eval(T, 1)).Size() * Dt; const int32 Sp = Gap < 6 ? 1 : Gap < 15 ? 2 : 3;
			const double Vortex = FMath::Clamp((G - 1.4) * .5, 0.0, .55) * (1 - Smooth(9000, 14000, Alt)), Contrail = Window(6200, 26500, 1500, Alt) * .42;
			const double Span = D.Kind == EMCCraft::Hero ? 7.6 : 5.0;
			if (Vortex > .03) for (int32 s = -1; s <= 1; s += 2) Puff(O, T, P.At(FVector(-4.2, s * Span, .1)), Vj * .2, 1.6 + Vortex * 2, .14, .55, 5, Vortex * .8, 5, Go, Sp);
			if (Contrail > .03) for (int32 s = -1; s <= 1; s += 2) Puff(O, T, P.At(FVector(-10, s * 1.3, 0)), Vj, 9, .7, 3.4, 5, Contrail, 5, Go, Sp);
		}
	});

	for (FPart& P : Parts) { Data->Puffs.Append(P.Puffs); Data->Trails.Append(P.Trails); Data->Sparks.Append(P.Sparks); P = FPart(); }
	// Algo::StableSort merges in place, which took over a minute for 1.5 million puffs. A radix sort of (birth, index) is stable too.
	auto SortByBirth = [](auto& A)
	{
		struct FKey { uint32 K, I; }; TArray<FKey> Src, Dst; Src.SetNumUninitialized(A.Num()); Dst.SetNumUninitialized(A.Num());
		for (int32 i = 0; i < A.Num(); i++) { uint32 B; FMemory::Memcpy(&B, &A[i].Birth, 4); Src[i] = { B & 0x80000000u ? ~B : B | 0x80000000u, uint32(i) }; }
		RadixSort32(Dst.GetData(), Src.GetData(), A.Num(), [](const FKey& X) { return X.K; });
		std::decay_t<decltype(A)> Out; Out.SetNumUninitialized(A.Num()); ParallelFor(A.Num(), [&](int32 i) { Out[i] = A[Dst[i].I]; }, EParallelForFlags::None); A = MoveTemp(Out);
	};
	SortByBirth(Data->Puffs); SortByBirth(Data->Trails); SortByBirth(Data->Sparks);
	for (const FMCPuff& P : Data->Puffs) Data->MaxPuffLife = FMath::Max(Data->MaxPuffLife, float(P.Life));
	for (const FMCGlow& P : Data->Trails) Data->MaxTrailLife = FMath::Max(Data->MaxTrailLife, P.Life);
	for (const FMCGlow& P : Data->Sparks) Data->MaxSparkLife = FMath::Max(Data->MaxSparkLife, P.Life);
	return Data;
}
