#include "Geometry/MCCraft.h"
#include "Core/MCMath.h"

namespace
{
using FR = FMCMesh::FRing; using FS = FMCMesh::FStation;
int32 Q(int32 Full, int32 Lod) { return FMath::Max(4, (Full >> Lod) & ~1); }

void Nozzle(FMCMesh& M, const FVector& C, double R, double L, int32 Lod)
{
	const int32 S = Lod == 0 ? 108 : Lod == 1 ? 36 : 12;
	M.Begin(EMCSlot::Mech, EMCPart::Nozzle);
	M.Lathe(C, { {.35 * L, R * 1.04 }, {.18 * L, R * 1.08 }, { 0, R * 1.07 }, { -.02 * L, R * 1.03 }, { -.35 * L, R * 1.0 }, { -.7 * L, R * .90 }, { -L, R * .78 } }, S, .035);
	M.Lathe(C, { { -L, R * .78 }, { -.99 * L, R * .74 }, { -.6 * L, R * .80 }, { -.2 * L, R * .84 }, {.5 * L, R * .80 } }, S, .02, true);
	if (Lod < 2) for (int32 k = 0; k < 3; k++) M.Lathe(C + FVector(.10 * L * k - .1 * L, 0, 0), { {.02, R * (.62 - .2 * k) }, {.0, R * (.65 - .2 * k) }, { -.02, R * (.62 - .2 * k) } }, S / 2, 0);
	M.Begin(EMCSlot::Glow, EMCPart::Nozzle);
	M.Lathe(C, { {.42 * L, 0.001 }, {.42 * L + .0001, R * .4 }, {.42 * L + .0002, R * .80 } }, S / 2, 0);
}
void NavLight(FMCMesh& M, const FVector& P, double R, float Kind) { M.Begin(EMCSlot::Glow, EMCPart::Detail); const int32 A = M.V.Num(); M.Ellipsoid(P, FVector(R * 1.8, R, R), 10, -1); for (int32 i = A; i < M.V.Num(); i++) M.V[i].UV1 = FVector2f(Kind, 2); }

FMCMesh HeroBody(int32 Lod)
{
	FMCMesh M; const int32 Seg = Q(96, Lod), St = Q(128, Lod);
	// Fuselage: long chined nose flowing into a broad lifting body between two engines.
	M.Begin(EMCSlot::Hull, EMCPart::Body);
	M.Loft({ { 10.4, 0, -.10, .015, .015, .015, 1.8 }, { 9.7, 0, -.08, .17, .14, .12, 1.75 }, { 8.4, 0, -.03, .43, .34, .27, 1.62 }, { 6.8, 0, .05, .70, .55, .42, 1.55 }, { 5.2, 0, .12, .92, .66, .53, 1.6 },
		{ 3.4, 0, .16, 1.16, .70, .60, 1.75 }, { 1.4, 0, .18, 1.55, .74, .62, 2.0 }, { -.8, 0, .16, 1.88, .76, .60, 2.3 }, { -3.0, 0, .12, 1.95, .70, .56, 2.5 }, { -5.2, 0, .08, 1.86, .56, .48, 2.6 }, { -7.0, 0, .06, 1.55, .36, .34, 2.6 }, { -8.6, 0, .05, .55, .13, .13, 2.2 } }, St, Seg, true, true);
	if (Lod < 2)
	{
		// Press an oval cockpit well into the skin and hand its surface to the dark interior material.
		auto Well = [](const FVector3f& P) { return FMath::Square((P.X - 4.92) / 1.52) + FMath::Square(P.Y / .405); };
		TArray<uint8> In; In.SetNumZeroed(M.V.Num()); for (int32 i = 0; i < M.V.Num(); i++) { FVector3f& P = M.V[i].P; const double E = Well(P); if (P.Z > .25f && E < 1) { P.Z -= .62 * MCMath::Smooth(1.0, .80, E); In[i] = 1; } }
		for (int32 t = 0; t < M.I.Num() / 3; t++) { const int32 A = M.I[t * 3], B = M.I[t * 3 + 1], C = M.I[t * 3 + 2]; if (In[A] + In[B] + In[C] >= 2) { M.Slot[t] = uint8(EMCSlot::Mech); for (int32 k : { A, B, C }) if (In[k]) M.V[k].Mask.X = float(EMCPart::Cockpit) / 8; } }
	}
	// Dorsal spine behind the canopy
	M.Loft({ { 3.3, 0, .74, .30, .34, .10, 2.2 }, { 2.2, 0, .82, .34, .36, .12, 2.2 }, { .4, 0, .84, .32, .28, .12, 2.2 }, { -2.2, 0, .76, .24, .20, .10, 2.1 }, { -5.0, 0, .56, .13, .12, .08, 2.0 }, { -6.6, 0, .40, .03, .03, .03, 2.0 } }, Q(48, Lod), Q(32, Lod), true, true);
	for (int32 s = -1; s <= 1; s += 2)
	{
		// Engine nacelle
		M.Begin(EMCSlot::Hull, EMCPart::Body);
		M.Loft({ { 2.2, s * 1.42, -.28, .52, .42, .44, 3.2 }, {.6, s * 1.40, -.24, .60, .50, .50, 3.0 }, { -2.2, s * 1.28, -.14, .66, .60, .60, 2.6 }, { -5.2, s * 1.14, -.04, .66, .64, .64, 2.2 }, { -7.4, s * 1.06, 0, .62, .62, .62, 2.0 }, { -8.5, s * 1.04, .01, .585, .585, .585, 2.0 } }, Q(56, Lod), Q(56, Lod), false, false);
		// Intake lip, duct and fan
		M.Begin(EMCSlot::Hull, EMCPart::Intake);
		M.Loft({ { 3.65, s * 1.44, -.27, .50, .43, .45, 4.2 }, { 3.0, s * 1.43, -.28, .52, .43, .455, 3.9 }, { 2.2, s * 1.42, -.28, .521, .421, .441, 3.2 } }, Q(16, Lod), Q(56, Lod), false, false);
		M.Loft({ { 3.65, s * 1.44, -.27, .50, .43, .45, 4.2 }, { 3.70, s * 1.44, -.27, .475, .405, .425, 4.2 }, { 3.62, s * 1.44, -.27, .455, .385, .405, 4.2 } }, Q(8, Lod), Q(56, Lod), false, false, true);
		M.Begin(EMCSlot::Mech, EMCPart::Intake);
		M.Loft({ { 3.62, s * 1.44, -.27, .455, .385, .405, 4.2 }, { 2.6, s * 1.42, -.26, .44, .39, .40, 3.4 }, { 1.4, s * 1.38, -.22, .42, .41, .41, 2.4 }, {.6, s * 1.36, -.20, .42, .42, .42, 2.0 } }, Q(24, Lod), Q(56, Lod), false, false, true);
		if (Lod < 2)
		{
			M.Ellipsoid(FVector(.62, s * 1.36, -.20), FVector(.34, .13, .13), 16);
			for (int32 b = 0; b < 22; b++) { const double A = b * 2 * PI / 22; const FQuat R(FVector::ForwardVector, A); M.Box(FVector(.72, s * 1.36, -.20) + R.RotateVector(FVector(0, .27, 0)), FVector(.05, .15, .006), .002, R * FQuat(FVector::RightVector, .7)); }
		}
		Nozzle(M, FVector(-8.5, s * 1.04, .01), .575, 1.35, Lod);
		// Canards
		M.Begin(EMCSlot::Hull, EMCPart::Tail);
		M.Wing({ { FVector(5.3, s * .72, .20), FVector(3.7, s * .95, .20), .06 }, { FVector(4.3, s * 1.75, .30), FVector(3.35, s * 1.80, .30), .05 }, { FVector(3.35, s * 2.72, .40), FVector(2.95, s * 2.72, .40), .045 } }, Q(24, Lod), Q(20, Lod), FVector::UpVector);
		// Canted tails with a swept, clipped tip
		const FVector Cant = FVector(0, s * .52, .854), Nr = FVector(0, .854 * s, -.52); const FVector B(0, s * 1.38, .42);
		M.Wing({ { B + FVector(-4.4, 0, 0), B + FVector(-7.7, 0, 0), .065 }, { B + FVector(-5.9, 0, 0) + Cant * 1.4, B + FVector(-8.1, 0, 0) + Cant * 1.4, .055 }, { B + FVector(-7.2, 0, 0) + Cant * 2.65, B + FVector(-8.6, 0, 0) + Cant * 2.65, .045 }, { B + FVector(-7.75, 0, 0) + Cant * 2.85, B + FVector(-8.55, 0, 0) + Cant * 2.85, .04 } }, Q(32, Lod), Q(24, Lod), Nr);
		// Ventral strakes
		M.Wing({ { FVector(-5.4, s * 1.25, -.55), FVector(-7.6, s * 1.25, -.52), .05 }, { FVector(-6.4, s * 1.62, -1.12), FVector(-7.8, s * 1.62, -1.10), .04 } }, Q(8, Lod), Q(12, Lod), FVector(0, .84 * s, .54));
		// Wing glove: the fixed root the moving wing slides into
		M.Begin(EMCSlot::Hull, EMCPart::Wing);
		M.Wing({ { FVector(2.7, s * 1.05, .12), FVector(-4.9, s * 1.05, .10), .055 }, { FVector(.5, s * 1.75, .12), FVector(-4.3, s * 1.90, .10), .066 }, { FVector(-.55, s * 2.15, .12), FVector(-3.45, s * 2.30, .10), .085 } }, Q(20, Lod), Q(28, Lod), FVector::UpVector);
		if (Lod < 2)
		{
			M.Begin(EMCSlot::Mech, EMCPart::Detail);
			for (int32 k = 0; k < 4; k++) M.Box(FVector(1.0 - k * .42, s * .62, .885 - k * .012), FVector(.15, .07, .012), .005);      // cooling louvres
			for (int32 k = 0; k < 6; k++) M.Tube({ FVector(-7.9, s * 1.04, .01) + FVector(0, .60 * FMath::Cos(k * PI / 3), .60 * FMath::Sin(k * PI / 3)), FVector(-8.9, s * 1.04, .01) + FVector(0, .56 * FMath::Cos(k * PI / 3), .56 * FMath::Sin(k * PI / 3)) }, .022, .018, 8);
		}
		NavLight(M, FVector(-8.35, s * 1.38, .42) + Cant * 2.86, .035, 2);
	}
	// Cockpit: tub, seat, pilot, coaming and head-up display, then the canopy glass and its frame
	if (Lod < 2)
	{
		M.Begin(EMCSlot::Mech, EMCPart::Cockpit);
		const int32 First = M.V.Num(); const double Drop = -.20;
		{ TArray<FVector> Rim; const double Zc[][2] = { { 3.3, .83 }, { 4.0, .80 }, { 5.0, .735 }, { 6.0, .645 }, { 6.6, .575 } }; for (int32 k = 0; k <= 72; k++) { const double A = k * 2 * PI / 72, X = 4.92 + 1.54 * FMath::Cos(A), Y = .425 * FMath::Sin(A); double Z = .8; for (int32 j = 0; j < 4; j++) if (X >= Zc[j][0] && X <= Zc[j + 1][0]) Z = FMath::Lerp(Zc[j][1], Zc[j + 1][1], (X - Zc[j][0]) / (Zc[j + 1][0] - Zc[j][0])); Rim.Add(FVector(X, Y, Z - .055 * FMath::Square(FMath::Sin(A)) - Drop)); } M.Tube(Rim, .034, .034, 10); }
		M.Box(FVector(4.32, 0, .92), FVector(.09, .22, .36), .03, FQuat(FVector::RightVector, .28)); M.Box(FVector(4.62, 0, .72), FVector(.26, .21, .06), .03); M.Box(FVector(4.22, 0, 1.24), FVector(.07, .13, .10), .03, FQuat(FVector::RightVector, .28));
		M.Box(FVector(5.72, 0, .77), FVector(.24, .32, .10), .05, FQuat(FVector::RightVector, -.12)); for (int32 s = -1; s <= 1; s += 2) M.Box(FVector(4.9, s * .34, .74), FVector(.52, .06, .045), .015);
		M.Ellipsoid(FVector(4.60, 0, .90), FVector(.135, .20, .30), 24); for (int32 s = -1; s <= 1; s += 2) { M.Ellipsoid(FVector(4.58, s * .205, 1.075), FVector(.085, .075, .075), 16); M.Tube({ FVector(4.50, s * .085, 1.13), FVector(4.68, s * .095, 1.08), FVector(4.735, s * .06, .92), FVector(4.74, s * .02, .78) }, .017, .017, 6); }
		M.Ellipsoid(FVector(4.725, 0, 1.165), FVector(.055, .062, .06), 16); M.Tube({ FVector(4.77, .0, 1.15), FVector(4.84, .05, 1.04), FVector(4.80, .15, .88), FVector(4.70, .26, .74) }, .018, .018, 8); M.Box(FVector(4.55, 0, 1.115), FVector(.05, .055, .06), .02);
		for (int32 s = -1; s <= 1; s += 2) M.Tube({ FVector(4.30, s * .17, .60), FVector(4.16, s * .17, 1.30) }, .016, .016, 6); M.Tube({ FVector(5.12, .20, .70), FVector(5.12, .20, .86) }, .022, .028, 8);
	 M.Tube({ FVector(4.62, .22, .98), FVector(4.86, .27, .82), FVector(5.12, .20, .84) }, .06, .045, 10); M.Tube({ FVector(4.62, -.22, .98), FVector(4.86, -.27, .82), FVector(5.12, -.20, .84) }, .06, .045, 10);
		M.Begin(EMCSlot::Hull, EMCPart::Cockpit); M.Ellipsoid(FVector(4.56, 0, 1.245), FVector(.150, .122, .142), 36);
		M.Begin(EMCSlot::Glow, EMCPart::Cockpit); { const int32 A = M.V.Num(); M.Box(FVector(5.50, 0, .885), FVector(.01, .20, .045), .004, FQuat(FVector::RightVector, -.35)); for (int32 i = A; i < M.V.Num(); i++) M.V[i].UV1 = FVector2f(4, 2); }
		M.Begin(EMCSlot::Glass, EMCPart::Cockpit); M.Ellipsoid(FVector(4.618, 0, 1.235), FVector(.108, .108, .070), 24);
		for (int32 i = First; i < M.V.Num(); i++) M.V[i].P.Z += Drop;
	}
	const TArray<FR> Can = { { 7.05, 0, .52, .02, .02, .02, 2 }, { 6.6, 0, .60, .24, .20, .10, 2 }, { 5.9, 0, .68, .40, .46, .12, 2 }, { 5.0, 0, .75, .475, .66, .12, 2.05 }, { 4.2, 0, .79, .47, .68, .12, 2.1 }, { 3.5, 0, .82, .40, .52, .12, 2.1 }, { 2.95, 0, .84, .31, .34, .12, 2.1 } };
	M.Begin(EMCSlot::Glass, EMCPart::Cockpit); M.Loft(Can, Q(56, Lod), Q(56, Lod), false, false);
	if (Lod < 2)
	{
		M.Begin(EMCSlot::Hull, EMCPart::Detail);
		for (const FR& K : { FR{ 5.98, 0, .67, .392, .445, 0, 2 }, FR{ 3.62, 0, .815, .425, .555, 0, 2.1 } })
		{ TArray<FVector> A; for (int32 k = 0; k <= 24; k++) { const double T = PI * k / 24, c = FMath::Cos(T), s = FMath::Sin(T); A.Add(FVector(K.X, FMath::Sign(c) * FMath::Pow(FMath::Abs(c), 2 / K.N) * K.W * 1.012, K.Z + FMath::Pow(FMath::Max(s, 0.0), 2 / K.N) * K.Up * 1.012)); } M.Tube(A, .024, .024, 8); }
		M.Begin(EMCSlot::Mech, EMCPart::Detail); M.Tube({ FVector(10.35, 0, -.10), FVector(10.9, 0, -.10), FVector(11.5, 0, -.10) }, .017, .006, 10);
		M.Wing({ { FVector(.9, 0, 1.08), FVector(.45, 0, 1.08), .10 }, { FVector(.62, 0, 1.36), FVector(.42, 0, 1.36), .08 } }, 4, 8, FVector::RightVector); M.Wing({ { FVector(2.2, 0, -.42), FVector(1.8, 0, -.42), .10 }, { FVector(1.98, 0, -.68), FVector(1.8, 0, -.68), .08 } }, 4, 8, FVector::RightVector);
		M.Ellipsoid(FVector(7.5, 0, -.36), FVector(.20, .11, .11), 20);     // sensor blister
	}
	M.Finish(34, Lod == 0); return M;
}

/** Right wing around its hinge at the origin. Spread position is swept forward; the component rotates it back. */
FMCMesh HeroWing(int32 Lod)
{
	FMCMesh M; M.Begin(EMCSlot::Hull, EMCPart::Wing);
	M.Wing({ { FVector(1.25, .10, 0), FVector(-1.85, .10, 0), .070 }, { FVector(1.55, 1.7, .02), FVector(-1.15, 1.7, .02), .060 }, { FVector(2.25, 4.1, .07), FVector(.30, 4.1, .07), .050 }, { FVector(2.72, 5.7, .12), FVector(1.32, 5.7, .12), .042 }, { FVector(2.62, 6.05, .13), FVector(1.62, 6.05, .13), .035 } }, Q(56, Lod), Q(36, Lod), FVector::UpVector);
	// Wing-tip rail
	M.Begin(EMCSlot::Hull, EMCPart::Pod); M.Loft({ { 3.35, 6.10, .13, .004, .004, .004, 2 }, { 3.0, 6.10, .13, .055, .055, .055, 2 }, { 2.2, 6.10, .13, .07, .07, .07, 2 }, { 1.2, 6.10, .13, .065, .065, .065, 2 }, {.8, 6.10, .13, .02, .02, .02, 2 } }, Q(24, Lod), Q(20, Lod), true, true);
	if (Lod < 2) { M.Begin(EMCSlot::Mech, EMCPart::Detail); for (double Y : { 1.5, 3.0, 4.4 }) { const double X = -1.25 + (Y - 1.5) * .56; M.Loft({ { X + .75, Y, -.07, .01, .01, .01, 2 }, { X + .35, Y, -.10, .05, .05, .07, 2 }, { X - .15, Y, -.07, .045, .05, .06, 2 }, { X - .42, Y, -.03, .006, .006, .006, 2 } }, 12, 12, true, true); } }
	NavLight(M, FVector(3.05, 6.17, .13), .04, 0);
	M.Finish(34, Lod == 0); return M;
}

FMCMesh Escort(int32 Lod)
{
	FMCMesh M; const int32 Seg = Q(64, Lod); M.Begin(EMCSlot::Hull, EMCPart::Body);
	M.Loft({ { 6.6, 0, 0, .012, .012, .012, 1.8 }, { 5.8, 0, .02, .20, .17, .13, 1.7 }, { 4.2, 0, .06, .46, .38, .30, 1.65 }, { 2.2, 0, .08, .72, .48, .42, 1.8 }, { 0, 0, .06, 1.02, .50, .46, 2.1 }, { -2.4, 0, .04, .98, .46, .44, 2.3 }, { -4.6, 0, .02, .60, .44, .44, 2.1 }, { -5.4, 0, .02, .50, .47, .47, 2.0 } }, Q(80, Lod), Seg, true, true);
	Nozzle(M, FVector(-5.4, 0, .02), .46, 1.0, Lod);
	for (int32 s = -1; s <= 1; s += 2)
	{
		M.Begin(EMCSlot::Hull, EMCPart::Wing); // cranked delta with drooped tips
		M.Wing({ { FVector(2.3, s * .55, .02), FVector(-4.2, s * .55, .02), .055 }, { FVector(-.6, s * 1.9, .02), FVector(-4.0, s * 1.9, .02), .055 }, { FVector(-2.3, s * 4.1, -.02), FVector(-4.0, s * 4.1, -.02), .045 }, { FVector(-3.6, s * 5.0, -.42), FVector(-4.5, s * 5.0, -.42), .04 } }, Q(40, Lod), Q(24, Lod), FVector::UpVector);
		M.Begin(EMCSlot::Hull, EMCPart::Tail); M.Wing({ { FVector(-2.4, s * .55, .34), FVector(-4.7, s * .60, .34), .06 }, { FVector(-4.2, s * 1.22, 1.85), FVector(-5.3, s * 1.22, 1.85), .045 } }, Q(20, Lod), Q(16, Lod), FVector(0, .91 * s, -.41));
		M.Begin(EMCSlot::Hull, EMCPart::Intake); M.Loft({ { 1.9, s * .78, .02, .24, .26, .28, 3.5 }, {.6, s * .82, .02, .32, .32, .34, 3 }, { -1.6, s * .70, .02, .34, .34, .34, 2.4 }, { -3.4, s * .40, .02, .20, .22, .22, 2 } }, Q(24, Lod), Q(32, Lod), false, true);
		M.Begin(EMCSlot::Mech, EMCPart::Intake); M.Loft({ { 1.9, s * .78, .02, .24, .26, .28, 3.5 }, { 1.0, s * .78, .02, .20, .22, .24, 3 }, {.2, s * .76, .02, .16, .18, .18, 2 } }, Q(10, Lod), Q(32, Lod), false, true, true);
		NavLight(M, FVector(-4.05, s * 5.02, -.42), .035, s > 0 ? 0 : 1);
	}
	M.Begin(EMCSlot::Glass, EMCPart::Cockpit); M.Loft({ { 4.7, 0, .33, .01, .01, .01, 2 }, { 4.2, 0, .37, .20, .18, .08, 2 }, { 3.3, 0, .43, .34, .40, .1, 2 }, { 2.4, 0, .47, .32, .36, .1, 2 }, { 1.4, 0, .50, .14, .12, .06, 2 } }, Q(28, Lod), Q(32, Lod), false, false);
	M.Begin(EMCSlot::Mech, EMCPart::Cockpit); if (Lod < 2) { M.Box(FVector(2.75, 0, .62), FVector(.08, .16, .20), .03); M.Ellipsoid(FVector(2.95, 0, .72), FVector(.11, .10, .11), 14); }
	M.Finish(34, Lod == 0); return M;
}

FMCMesh Heavy(int32 Lod)
{
	// A flying-wing carrier, about 110 m across, with terraced launch bays along its upper deck.
	FMCMesh M; M.Begin(EMCSlot::Hull, EMCPart::Body);
	M.Loft({ { 46, 0, 0, .3, .2, .2, 1.8 }, { 38, 0, .4, 6, 2.2, 1.8, 1.8 }, { 22, 0, .8, 12, 4.4, 3.4, 2.1 }, { 2, 0, 1.0, 15, 5.4, 4.0, 2.4 }, { -20, 0, 1.0, 14, 5.0, 3.6, 2.5 }, { -38, 0, .8, 9, 3.2, 2.4, 2.4 }, { -47, 0, .6, 4, 1.0, 1.0, 2.2 } }, Q(96, Lod), Q(96, Lod), true, true);
	for (int32 s = -1; s <= 1; s += 2)
	{
		M.Begin(EMCSlot::Hull, EMCPart::Wing);
		M.Wing({ { FVector(26, s * 9, .8), FVector(-38, s * 9, .8), .105 }, { FVector(6, s * 26, .6), FVector(-30, s * 26, .6), .095 }, { FVector(-14, s * 46, 1.4), FVector(-36, s * 46, 1.4), .080 }, { FVector(-26, s * 57, 3.6), FVector(-40, s * 57, 3.6), .06 }, { FVector(-36, s * 60, 9.5), FVector(-44, s * 60, 9.5), .05 } }, Q(72, Lod), Q(40, Lod), FVector::UpVector);
		M.Begin(EMCSlot::Hull, EMCPart::Tail); M.Wing({ { FVector(-24, s * 17, 3), FVector(-41, s * 17, 3), .07 }, { FVector(-37, s * 20, 13), FVector(-47, s * 20, 13), .05 } }, Q(24, Lod), Q(20, Lod), FVector(0, .96 * s, -.29));
		for (int32 e = 0; e < 3; e++) { const FVector C(-37 + e * 1.5, s * (13 + e * 7.5), 1.6 - e * .2); M.Begin(EMCSlot::Hull, EMCPart::Intake); M.Loft({ { C.X + 22, C.Y, C.Z + 1.6, 2.2, 1.1, 1.2, 3.6 }, { C.X + 14, C.Y, C.Z + 1.3, 2.4, 1.8, 1.8, 3.0 }, { C.X + 4, C.Y, C.Z + .3, 2.0, 1.8, 1.8, 2.2 }, { C.X, C.Y, C.Z, 1.7, 1.7, 1.7, 2 } }, Q(24, Lod), Q(40, Lod), false, false);
			M.Begin(EMCSlot::Mech, EMCPart::Intake); M.Loft({ { C.X + 22, C.Y, C.Z + 1.6, 2.2, 1.1, 1.2, 3.6 }, { C.X + 16, C.Y, C.Z + 1.3, 1.9, 1.0, 1.1, 3 } }, 4, Q(40, Lod), false, true, true); Nozzle(M, C, 1.65, 3.4, FMath::Max(Lod, 1)); }
		NavLight(M, FVector(-35, s * 60, 10), .35, s > 0 ? 0 : 1);
	}
	// Launch terraces and superstructure
	M.Begin(EMCSlot::Mech, EMCPart::Pod);
	for (int32 r = 0; r < 6; r++) for (int32 c = 0; c < 8; c++) { const FVector P(20 - 6 * r, (c - 3.5) * 2.5, 5.55 - .02 * r * r); M.Box(P, FVector(2.2, .95, .55), .12, FQuat(FVector::RightVector, -.22)); if (Lod < 2) for (int32 k = 0; k < 2; k++) M.Lathe(P + FVector(2.0, (k - .5) * .9, .45), { {.35, .30 }, {.36, .24 }, { -.4, .22 } }, 12, 0, true); }
	M.Begin(EMCSlot::Hull, EMCPart::Detail);
	M.Loft({ { 33, 0, 3.1, .1, .1, .1, 2.5 }, { 30, 0, 3.6, 2.4, 1.2, .8, 2.8 }, { 26, 0, 4.4, 3.0, 1.6, .8, 3 }, { 23.5, 0, 4.7, 2.6, .8, .8, 3 } }, Q(16, Lod), Q(40, Lod), true, true);
	M.Begin(EMCSlot::Glow, EMCPart::Cockpit); { const int32 A = M.V.Num(); for (int32 k = -4; k <= 4; k++) M.Box(FVector(30.9 - .06 * k * k, k * .48, 4.45 - .012 * k * k), FVector(.25, .17, .10), .02, FQuat(FVector::RightVector, .5)); for (int32 i = A; i < M.V.Num(); i++) M.V[i].UV1 = FVector2f(3, 2); }
	if (Lod == 0) { MCMath::FRng R(77); M.Begin(EMCSlot::Hull, EMCPart::Detail); for (int32 k = 0; k < 90; k++) { const double Y = R.R(-40, 40), X = R.R(-30, 0) - FMath::Abs(Y) * .55; M.Box(FVector(X, Y, 1.0 + 3.1 * FMath::Max(0.0, 1 - FMath::Abs(Y) / 46)), FVector(R.R(.4, 1.8), R.R(.3, 1.2), R.R(.15, .45)), .06); } }
	M.Finish(34, Lod == 0); return M;
}

FMCMesh Drone(int32 Lod)
{
	FMCMesh M; M.Begin(EMCSlot::Hull, EMCPart::Body);
	M.Loft({ { 2.6, 0, 0, .01, .01, .01, 1.7 }, { 1.9, 0, .02, .30, .18, .13, 1.6 }, {.5, 0, .04, .62, .34, .24, 1.7 }, { -1.2, 0, .03, .58, .32, .25, 2 }, { -2.3, 0, .02, .26, .24, .24, 2 } }, Q(48, Lod), Q(48, Lod), true, true); Nozzle(M, FVector(-2.3, 0, .02), .23, .5, FMath::Max(Lod, 1));
	for (int32 s = -1; s <= 1; s += 2)
	{
		M.Begin(EMCSlot::Hull, EMCPart::Wing); M.Wing({ { FVector(1.1, s * .35, .02), FVector(-1.7, s * .35, .02), .06 }, { FVector(-.6, s * 1.8, .12), FVector(-1.7, s * 1.8, .12), .05 }, { FVector(-1.5, s * 2.7, .55), FVector(-2.1, s * 2.7, .55), .045 } }, Q(24, Lod), Q(16, Lod), FVector::UpVector);
		M.Wing({ { FVector(-.8, s * .4, -.05), FVector(-1.9, s * .4, -.05), .06 }, { FVector(-1.6, s * 1.1, -.75), FVector(-2.2, s * 1.1, -.75), .05 } }, Q(12, Lod), Q(12, Lod), FVector(0, s * .7, .7));
	}
	M.Begin(EMCSlot::Glow, EMCPart::Cockpit); { const int32 A = M.V.Num(); M.Ellipsoid(FVector(1.62, 0, .13), FVector(.30, .13, .10), 24); for (int32 i = A; i < M.V.Num(); i++) M.V[i].UV1 = FVector2f(5, 2); }
	M.Finish(34, Lod == 0); return M;
}

FMCMesh Projectile(int32 Lod)
{
	FMCMesh M; const int32 S = Lod == 0 ? 32 : Lod == 1 ? 12 : 6; M.Begin(EMCSlot::Hull, EMCPart::Pod);
	M.Lathe(FVector::ZeroVector, { { 2.15, .004 }, { 2.08, .035 }, { 1.92, .078 }, { 1.66, .120 }, { 1.35, .145 }, { 1.34, .150 }, {.2, .150 }, {.19, .146 }, {.17, .150 }, { -1.5, .150 }, { -1.75, .148 }, { -1.95, .125 } }, S);
	M.Begin(EMCSlot::Mech, EMCPart::Nozzle); M.Lathe(FVector::ZeroVector, { { -1.95, .125 }, { -1.96, .10 }, { -1.7, .07 } }, S, 0, true); M.Begin(EMCSlot::Glow, EMCPart::Nozzle); M.Lathe(FVector::ZeroVector, { { -1.72, .001 }, { -1.721, .09 } }, S, 0, true);
	M.Begin(EMCSlot::Hull, EMCPart::Tail);
	for (int32 k = 0; k < 4; k++)
	{
		const FQuat R(FVector::ForwardVector, PI / 4 + k * PI / 2); const FVector O = R.RotateVector(FVector::RightVector), N = R.RotateVector(FVector::UpVector);
		M.Wing({ { O * .14 + FVector(-1.05, 0, 0), O * .14 + FVector(-1.9, 0, 0), .05 }, { O * .46 + FVector(-1.55, 0, 0), O * .46 + FVector(-1.95, 0, 0), .04 } }, 2, Lod == 0 ? 10 : 4, N);
		if (Lod < 2) M.Wing({ { O * .14 + FVector(1.0, 0, 0), O * .14 + FVector(.55, 0, 0), .05 }, { O * .34 + FVector(.72, 0, 0), O * .34 + FVector(.55, 0, 0), .04 } }, 2, Lod == 0 ? 10 : 4, N);
	}
	M.Finish(34, false); return M;
}
}

const TArray<MCCraft::FEntry>& MCCraft::All()
{
	static const TArray<FEntry> A = { { TEXT("HeroBody"), HeroBody, 0, 3 }, { TEXT("HeroWing"), HeroWing, 0, 3 }, { TEXT("Escort"), Escort, 1, 3 }, { TEXT("Heavy"), Heavy, 2, 3 }, { TEXT("Drone"), Drone, 3, 3 }, { TEXT("Projectile"), Projectile, 4, 3 } };
	return A;
}
