#include "Geometry/MCMesh.h"
#include "Core/MCMath.h"
#include "Algo/Sort.h"
#include "Async/ParallelFor.h"

int32 FMCMesh::Add(const FVector& P, const FVector2f& UV0, const FVector2f& UV1)
{
	FVert X; X.P = FVector3f(P); X.N = X.T = FVector3f::ZeroVector; X.UV0 = UV0; X.UV1 = UV1; X.Mask = FVector3f(float(CurPart) / 8.f, 1, 0); return V.Add(X);
}
void FMCMesh::Tri(int32 A, int32 B, int32 C)
{
	const FVector3f N = FVector3f::CrossProduct(V[B].P - V[A].P, V[C].P - V[A].P);
	if (N.SizeSquared() < 1e-13f) return;       // degenerate, e.g. at poles
	I.Append({ uint32(A), uint32(B), uint32(C) }); Slot.Add(uint8(CurSlot));
}
void FMCMesh::Grid(int32 Rows, int32 Cols, TFunctionRef<void(int32, int32, FVector&, FVector2f&, FVector2f&)> F, bool bFlip)
{
	const int32 Base = V.Num();
	for (int32 r = 0; r < Rows; r++) for (int32 c = 0; c < Cols; c++) { FVector P; FVector2f A(0, 0), B(0, 0); F(r, c, P, A, B); Add(P, A, B); }
	for (int32 r = 0; r + 1 < Rows; r++) for (int32 c = 0; c + 1 < Cols; c++)
	{
		const int32 a = Base + r * Cols + c, b = a + 1, d = a + Cols, e = d + 1;
		if (bFlip) { Tri(a, d, b); Tri(b, d, e); } else { Tri(a, b, d); Tri(b, e, d); }
	}
}

void FMCMesh::Loft(const TArray<FRing>& K, int32 Steps, int32 Segs, bool bCapStart, bool bCapEnd, bool bInside)
{
	// Shape profile curves: position and size are splined, so a handful of authored rings gives a fair surface.
	TArray<double> T; TArray<FVector> A, B, C;
	for (int32 i = 0; i < K.Num(); i++) { T.Add(i); A.Add(FVector(K[i].X, K[i].Y, K[i].Z)); B.Add(FVector(K[i].W, K[i].Up, K[i].Down)); C.Add(FVector(K[i].N, 0, 0)); }
	MCMath::FSpline SA, SB, SC; SA.Build(T, A); SB.Build(T, B); SC.Build(T, C);
	const int32 Rows = Steps + 1, Cols = Segs + 1; TArray<FVector> Pts; Pts.SetNum(Rows * Cols);
	for (int32 r = 0; r < Rows; r++)
	{
		const double U = double(r) / Steps * (K.Num() - 1); const FVector P = SA.Eval(U), S = SB.Eval(U).ComponentMax(FVector(1e-4)); const double N = FMath::Max(SC.Eval(U).X, 1.05);
		for (int32 c = 0; c < Cols; c++)
		{
			const double An = 2 * PI * (c % Segs) / Segs, Cs = FMath::Cos(An), Sn = FMath::Sin(An);
			const double Y = FMath::Sign(Cs) * FMath::Pow(FMath::Abs(Cs), 2 / N), Z = FMath::Sign(Sn) * FMath::Pow(FMath::Abs(Sn), 2 / N);
			Pts[r * Cols + c] = P + FVector(0, Y * S.X, Z * (Z > 0 ? S.Y : S.Z));
		}
	}
	TArray<double> Arc; Arc.SetNumZeroed(Rows * Cols);
	for (int32 r = 0; r < Rows; r++) for (int32 c = 1; c < Cols; c++) Arc[r * Cols + c] = Arc[r * Cols + c - 1] + FVector::Dist(Pts[r * Cols + c], Pts[r * Cols + c - 1]);
	Grid(Rows, Cols, [&](int32 r, int32 c, FVector& P, FVector2f& U0, FVector2f& U1) { P = Pts[r * Cols + c]; U0 = FVector2f(P.X, Arc[r * Cols + c]); U1 = FVector2f(float(r) / Steps, float(c) / Segs); }, (K.Last().X > K[0].X) != bInside);
	auto Cap = [&](int32 Row, bool bFlip)
	{
		FVector M(0); for (int32 c = 0; c < Segs; c++) M += Pts[Row * Cols + c]; M /= Segs;
		const int32 Ctr = Add(M, FVector2f(M.Y, M.Z), FVector2f(0, 0)), Base = V.Num();
		for (int32 c = 0; c <= Segs; c++) { const FVector& P = Pts[Row * Cols + c]; Add(P, FVector2f(P.Y, P.Z), FVector2f(1, float(c) / Segs)); }
		for (int32 c = 0; c < Segs; c++) bFlip ? Tri(Ctr, Base + c + 1, Base + c) : Tri(Ctr, Base + c, Base + c + 1);
	};
	const bool bFwd = K.Last().X > K[0].X;
	if (bCapStart) Cap(0, !bFwd);
	if (bCapEnd) Cap(Rows - 1, bFwd);
}

void FMCMesh::Wing(const TArray<FStation>& S, int32 SpanSteps, int32 Chord, const FVector& Up, bool bCapRoot)
{
	TArray<double> T; TArray<FVector> L, R, H; for (int32 i = 0; i < S.Num(); i++) { T.Add(i); L.Add(S[i].Lead); R.Add(S[i].Trail); H.Add(FVector(S[i].Thick, 0, 0)); }
	auto Lin = [&](const TArray<FVector>& A, double U) { const int32 i = FMath::Clamp(int32(U), 0, A.Num() - 2); return FMath::Lerp(A[i], A[i + 1], U - i); };
	const int32 Rows = SpanSteps + 1, Cols = Chord * 2 + 1; TArray<FVector> P; P.SetNum(Rows * Cols);
	for (int32 r = 0; r < Rows; r++)
	{
		const double U = double(r) / SpanSteps * (S.Num() - 1); const FVector A = Lin(L, U), B = Lin(R, U); const double C = FVector::Dist(A, B), Th = Lin(H, U).X;
		for (int32 c = 0; c < Cols; c++)
		{
			// Trailing edge -> lower surface -> leading edge -> upper surface -> trailing edge
			const double An = PI * (c - Chord) / Chord, X = .5 - .5 * FMath::Cos(An);
			const double Y = 5 * Th * (.2969 * FMath::Sqrt(X) - .126 * X - .3516 * X * X + .2843 * X * X * X - .1036 * X * X * X * X) * (c < Chord ? -.72 : 1);
			P[r * Cols + c] = FMath::Lerp(A, B, X) + Up * (Y * C);
		}
	}
	const FVector Span = (R.Last() - R[0] + L.Last() - L[0]).GetSafeNormal(), Back = (S[0].Trail - S[0].Lead).GetSafeNormal();
	const bool bFlip = (FVector::CrossProduct(Back, Span) | Up) > 0;
	Grid(Rows, Cols, [&](int32 r, int32 c, FVector& Q, FVector2f& U0, FVector2f& U1)
	{
		Q = P[r * Cols + c]; const double X = .5 - .5 * FMath::Cos(PI * (c - Chord) / Chord);
		U0 = FVector2f(Q.X, float((Q - S[0].Lead) | Span) + (c < Chord ? 40.f : 0.f)); U1 = FVector2f(float(r) / SpanSteps, float(X));
	}, bFlip);
	auto Cap = [&](int32 Row, bool bF)
	{
		const int32 Base = V.Num(); for (int32 c = 0; c < Cols; c++) { const FVector& Q = P[Row * Cols + c]; Add(Q, FVector2f(Q.X, Q.Z), FVector2f(float(Row) / SpanSteps, .5f)); }
		for (int32 c = 0; c < Chord; c++) { const int32 a = Base + c, b = a + 1, d = Base + Cols - 1 - c, e = d - 1; if (bF) { Tri(a, d, b); Tri(b, d, e); } else { Tri(a, b, d); Tri(b, e, d); } }
	};
	if (bCapRoot) Cap(0, !bFlip);
	Cap(Rows - 1, bFlip);
}

void FMCMesh::Lathe(const FVector& C, const TArray<FVector2D>& Pr, int32 Segs, double Petal, bool bInside)
{
	Grid(Pr.Num(), Segs + 1, [&](int32 r, int32 c, FVector& P, FVector2f& U0, FVector2f& U1)
	{
		const double A = 2 * PI * (c % Segs) / Segs, F = FMath::Frac(A * 18 / (2 * PI)); const double R = Pr[r].Y * (1 + Petal * (FMath::Abs(F - .5) * 2 > .82 ? -1 : 0));
		P = C + FVector(Pr[r].X, FMath::Cos(A) * R, FMath::Sin(A) * R); U0 = FVector2f(Pr[r].X, A * Pr[r].Y); U1 = FVector2f(float(r) / (Pr.Num() - 1), float(c) / Segs);
	}, (Pr.Last().X > Pr[0].X) != bInside);
}
void FMCMesh::Tube(const TArray<FVector>& Pa, double R0, double R1, int32 Segs)
{
	Grid(Pa.Num(), Segs + 1, [&](int32 r, int32 c, FVector& P, FVector2f& U0, FVector2f& U1)
	{
		const FVector D = (Pa[FMath::Min(r + 1, Pa.Num() - 1)] - Pa[FMath::Max(r - 1, 0)]).GetSafeNormal(); FVector A = FVector::CrossProduct(D, FMath::Abs(D.Z) < .9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal(), B = FVector::CrossProduct(D, A);
		const double An = 2 * PI * (c % Segs) / Segs, R = FMath::Lerp(R0, R1, double(r) / (Pa.Num() - 1)); P = Pa[r] + (A * FMath::Cos(An) + B * FMath::Sin(An)) * R; U0 = FVector2f(r * .1f, An * R); U1 = FVector2f(float(r) / (Pa.Num() - 1), float(c) / Segs);
	}, true);
}
void FMCMesh::Ellipsoid(const FVector& C, const FVector& R, int32 Segs, double ZMin)
{
	const int32 Rows = Segs / 2 + 1; const double P0 = FMath::Asin(FMath::Clamp(ZMin, -1.0, 1.0));
	Grid(Rows, Segs + 1, [&](int32 r, int32 c, FVector& P, FVector2f& U0, FVector2f& U1)
	{
		const double Ph = FMath::Lerp(P0, PI / 2, double(r) / (Rows - 1)), A = 2 * PI * (c % Segs) / Segs; P = C + R * FVector(FMath::Cos(Ph) * FMath::Cos(A), FMath::Cos(Ph) * FMath::Sin(A), FMath::Sin(Ph));
		U0 = FVector2f(P.X, P.Y); U1 = FVector2f(float(r) / (Rows - 1), float(c) / Segs);
	}, true);
}
void FMCMesh::Box(const FVector& C, const FVector& H, double B, const FQuat& Q)
{
	// Six inset faces joined by bevel strips and corner triangles.
	auto Pt = [&](int32 Ax, double S, double U, double W) { FVector P; P[Ax] = S * H[Ax]; P[(Ax + 1) % 3] = U * (H[(Ax + 1) % 3] - B); P[(Ax + 2) % 3] = W * (H[(Ax + 2) % 3] - B); return C + Q.RotateVector(P); };
	auto Face = [&](const FVector& a, const FVector& b, const FVector& c, const FVector& d, const FVector& Out)
	{
		const int32 i = Add(a, FVector2f(0, 0), FVector2f(0, 0)); Add(b, FVector2f(1, 0), FVector2f(1, 0)); Add(c, FVector2f(1, 1), FVector2f(1, 1)); Add(d, FVector2f(0, 1), FVector2f(0, 1));
		const bool bF = (FVector::CrossProduct(b - a, c - a) | Q.RotateVector(Out)) > 0; if (bF) { Tri(i, i + 2, i + 1); Tri(i, i + 3, i + 2); } else { Tri(i, i + 1, i + 2); Tri(i, i + 2, i + 3); }
	};
	for (int32 Ax = 0; Ax < 3; Ax++) for (double S : { -1.0, 1.0 })
	{
		FVector N(0); N[Ax] = S; Face(Pt(Ax, S, -1, -1), Pt(Ax, S, 1, -1), Pt(Ax, S, 1, 1), Pt(Ax, S, -1, 1), N);
		if (B > 0) for (double W : { -1.0, 1.0 }) { const int32 Bx = (Ax + 1) % 3; FVector M = N; M[Bx] = W; Face(Pt(Ax, S, W, -1), Pt(Ax, S, W, 1), Pt(Bx, W, 1, S), Pt(Bx, W, -1, S), M); }
	}
}

void FMCMesh::Append(const FMCMesh& M, const FTransform& X, bool bMirror)
{
	const int32 Base = V.Num(); const FVector3f F(1, bMirror ? -1 : 1, 1);
	for (FVert A : M.V) { A.P = FVector3f(X.TransformPosition(FVector(A.P * F))); A.N = FVector3f(X.TransformVectorNoScale(FVector(A.N * F))); A.T = FVector3f(X.TransformVectorNoScale(FVector(A.T * F))); V.Add(A); }
	for (int32 t = 0; t < M.I.Num(); t += 3) { I.Append({ Base + M.I[t], Base + M.I[t + (bMirror ? 2 : 1)], Base + M.I[t + (bMirror ? 1 : 2)] }); }
	Slot.Append(M.Slot);
}

void FMCMesh::Finish(double CreaseDeg, bool bOcclusion)
{
	const int32 NT = I.Num() / 3; TArray<FVector3f> FN; FN.SetNum(NT);
	auto Key = [](const FVector3f& P) { return FIntVector(FMath::RoundToInt(P.X * 5000), FMath::RoundToInt(P.Y * 5000), FMath::RoundToInt(P.Z * 5000)); };
	TMultiMap<FIntVector, int32> At; At.Reserve(I.Num());
	for (int32 t = 0; t < NT; t++)
	{
		// Unreal uses a left-handed system with clockwise front faces, hence the reversed cross product.
		FN[t] = FVector3f::CrossProduct(V[I[t * 3 + 2]].P - V[I[t * 3]].P, V[I[t * 3 + 1]].P - V[I[t * 3]].P);
		for (int32 k = 0; k < 3; k++) At.Add(Key(V[I[t * 3 + k]].P), t);
	}
	const float Lim = FMath::Cos(FMath::DegreesToRadians(CreaseDeg)); TArray<FVert> Out; Out.Reserve(I.Num()); TArray<uint32> Idx; Idx.Reserve(I.Num());
	TMap<TPair<uint32, FIntVector>, uint32> Share; TArray<int32> Near;
	for (int32 t = 0; t < NT; t++) for (int32 k = 0; k < 3; k++)
	{
		const uint32 Src = I[t * 3 + k]; FVert X = V[Src]; const FVector3f Me = FN[t].GetSafeNormal(1e-20f); FVector3f N(0); float Edge = 0; Near.Reset(); At.MultiFind(Key(X.P), Near);
		for (int32 o : Near) { const FVector3f O = FN[o].GetSafeNormal(1e-20f); if ((O | Me) >= Lim) N += FN[o]; else Edge = 1; }
		X.N = N.GetSafeNormal(1e-20f); if (X.N.IsZero()) X.N = Me; X.Mask.Z = FMath::Max(X.Mask.Z, Edge);
		const TPair<uint32, FIntVector> Id(Src, FIntVector(X.N.X * 512, X.N.Y * 512, X.N.Z * 512));
		if (const uint32* F = Share.Find(Id)) Idx.Add(*F); else { Share.Add(Id, Out.Num()); Idx.Add(Out.Num()); Out.Add(X); }
	}
	V = MoveTemp(Out); I = MoveTemp(Idx);
	for (FVert& X : V) { FVector3f T = FVector3f(1, 0, 0) - X.N * X.N.X; if (T.SizeSquared() < 1e-3f) T = FVector3f(0, 1, 0) - X.N * X.N.Y; X.T = T.GetSafeNormal(); }
	if (bOcclusion) BakeOcclusion();
}

void FMCMesh::BakeOcclusion()
{
	// Hemisphere rays against a median-split BVH. Runs only in the generator.
	const int32 NT = I.Num() / 3; struct FNode { FBox3f B; int32 L = -1, R = -1, First = 0, Num = 0; }; TArray<FNode> Nodes; TArray<int32> Order; TArray<FVector3f> Ctr; TArray<FBox3f> TB;
	for (int32 t = 0; t < NT; t++) { FBox3f B(ForceInit); for (int32 k = 0; k < 3; k++) B += V[I[t * 3 + k]].P; TB.Add(B); Ctr.Add(B.GetCenter()); Order.Add(t); }
	TFunction<int32(int32, int32)> Make = [&](int32 F, int32 N)
	{
		const int32 Id = Nodes.AddDefaulted(); FBox3f B(ForceInit); for (int32 i = F; i < F + N; i++) B += TB[Order[i]]; Nodes[Id].B = B; Nodes[Id].First = F; Nodes[Id].Num = N;
		if (N > 6)
		{
			const FVector3f E = B.GetSize(); const int32 Ax = E.X > E.Y ? (E.X > E.Z ? 0 : 2) : (E.Y > E.Z ? 1 : 2);
			Algo::Sort(MakeArrayView(Order.GetData() + F, N), [&](int32 a, int32 b) { return Ctr[a][Ax] < Ctr[b][Ax]; });
			const int32 L = Make(F, N / 2), R = Make(F + N / 2, N - N / 2); Nodes[Id].L = L; Nodes[Id].R = R; Nodes[Id].Num = 0;
		}
		return Id;
	};
	if (!NT) return; Make(0, NT);
	auto Hit = [&](const FVector3f& O, const FVector3f& D, float Max)
	{
		const FVector3f Inv(1 / (FMath::Abs(D.X) < 1e-8f ? 1e-8f : D.X), 1 / (FMath::Abs(D.Y) < 1e-8f ? 1e-8f : D.Y), 1 / (FMath::Abs(D.Z) < 1e-8f ? 1e-8f : D.Z)); int32 St[64], Sp = 0; St[Sp++] = 0; float Best = Max;
		while (Sp)
		{
			const FNode& N = Nodes[St[--Sp]]; const FVector3f A = (N.B.Min - O) * Inv, B = (N.B.Max - O) * Inv; const float T0 = A.ComponentMin(B).GetMax(), T1 = A.ComponentMax(B).GetMin(); if (T1 < FMath::Max(T0, 0.f) || T0 > Best) continue;
			if (N.L >= 0) { St[Sp++] = N.L; St[Sp++] = N.R; continue; }
			for (int32 i = N.First; i < N.First + N.Num; i++)
			{
				const int32 t = Order[i]; if (Slot[t] == uint8(EMCSlot::Glass)) continue; const FVector3f& a = V[I[t * 3]].P; const FVector3f E1 = V[I[t * 3 + 1]].P - a, E2 = V[I[t * 3 + 2]].P - a, P = FVector3f::CrossProduct(D, E2); const float Det = E1 | P; if (FMath::Abs(Det) < 1e-10f) continue;
				const FVector3f S = O - a; const float U = (S | P) / Det; if (U < 0 || U > 1) continue; const FVector3f Q = FVector3f::CrossProduct(S, E1); const float W = (D | Q) / Det; if (W < 0 || U + W > 1) continue; const float T = (E2 | Q) / Det; if (T > 0 && T < Best) Best = T;
			}
		}
		return Best;
	};
	ParallelFor(V.Num(), [&](int32 i)
	{
		FVert& X = V[i]; MCMath::FRng R(i + 1); float S = 0; constexpr int32 N = 40; const float Max = 2.4f;
		for (int32 k = 0; k < N; k++) { FVector3f D = FVector3f(R.Dir()) + X.N; D = D.GetSafeNormal(); S += FMath::Sqrt(Hit(X.P + X.N * .012f, D, Max) / Max); }
		X.Mask.Y = FMath::Clamp(S / N, 0.f, 1.f);
	});
}

bool FMCMesh::Validate(FString& Why) const
{
	if (I.Num() == 0 || I.Num() % 3 || Slot.Num() * 3 != I.Num()) { Why = TEXT("index count"); return false; }
	for (uint32 A : I) if (A >= uint32(V.Num())) { Why = TEXT("index range"); return false; }
	for (const FVert& X : V)
	{
		if (X.P.ContainsNaN() || X.N.ContainsNaN() || X.UV0.ContainsNaN() || X.UV1.ContainsNaN()) { Why = TEXT("non-finite vertex"); return false; }
		if (FMath::Abs(X.N.Size() - 1) > .01f) { Why = TEXT("normal length"); return false; }
	}
	for (int32 t = 0; t < I.Num(); t += 3)
	{
		const FVector3f N = FVector3f::CrossProduct(V[I[t + 2]].P - V[I[t]].P, V[I[t + 1]].P - V[I[t]].P); if (N.SizeSquared() < 1e-14f) { Why = TEXT("degenerate triangle"); return false; }
		if ((N.GetSafeNormal(1e-20f) | V[I[t]].N) < -.05f) { Why = FString::Printf(TEXT("normal opposes face %d"), t / 3); return false; }
	}
	return true;
}
