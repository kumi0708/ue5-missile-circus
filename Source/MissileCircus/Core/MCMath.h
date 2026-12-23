#pragma once
#include "CoreMinimal.h"

namespace MCMath
{
inline double Smooth(double A, double B, double X) { const double T = FMath::Clamp((X - A) / (B - A), 0.0, 1.0); return T * T * (3 - 2 * T); }
inline double Smoother(double A, double B, double X) { const double T = FMath::Clamp((X - A) / (B - A), 0.0, 1.0); return T * T * T * (T * (T * 6 - 15) + 10); }
/** 1 inside [A, B], fading over F on both sides. */
inline double Window(double A, double B, double F, double X) { return Smooth(A, A + F, X) * (1 - Smooth(B - F, B, X)); }

/** Small deterministic generator. Every event owns one, so adding an event never disturbs another. */
struct FRng
{
	uint32 S;
	explicit FRng(uint32 Seed) : S(Seed * 747796405u + 2891336453u) { Next(); }
	uint32 Next() { S = S * 747796405u + 2891336453u; const uint32 W = ((S >> ((S >> 28) + 4)) ^ S) * 277803737u; return (W >> 22) ^ W; }
	double U() { return Next() / 4294967296.0; }
	double R(double A, double B) { return A + (B - A) * U(); }
	FVector Dir() { const double Z = R(-1, 1), A = R(0, 2 * PI), Q = FMath::Sqrt(FMath::Max(0.0, 1 - Z * Z)); return FVector(Q * FMath::Cos(A), Q * FMath::Sin(A), Z); }
};

/** Natural cubic spline through unevenly timed keys: position, velocity and acceleration are all continuous. */
class FSpline
{
public:
	void Build(TArray<double> InT, TArray<FVector> InP)
	{
		T = MoveTemp(InT); P = MoveTemp(InP);
		const int32 N = T.Num(); M.SetNumZeroed(N); TArray<double> C; TArray<FVector> D; C.SetNumZeroed(N); D.SetNumZeroed(N);
		for (int32 i = 1; i < N - 1; i++)
		{
			const double H0 = T[i] - T[i - 1], H1 = T[i + 1] - T[i]; const FVector R = ((P[i + 1] - P[i]) / H1 - (P[i] - P[i - 1]) / H0) * 6;
			const double B = 2 * (H0 + H1) - H0 * C[i - 1]; C[i] = H1 / B; D[i] = (R - D[i - 1] * H0) / B;
		}
		for (int32 i = N - 2; i > 0; i--) M[i] = D[i] - M[i + 1] * C[i];
	}
	/** Order 0 position, 1 velocity, 2 acceleration. Extends linearly outside the keys. */
	FVector Eval(double X, int32 Order = 0) const
	{
		const int32 N = T.Num();
		if (X < T[0]) { const FVector V = Eval(T[0], 1); return Order == 0 ? P[0] + V * (X - T[0]) : Order == 1 ? V : FVector::ZeroVector; }
		if (X > T[N - 1]) { const FVector V = Eval(T[N - 1], 1); return Order == 0 ? P[N - 1] + V * (X - T[N - 1]) : Order == 1 ? V : FVector::ZeroVector; }
		int32 i = 0, Hi = N - 1; while (Hi - i > 1) { const int32 Mid = (i + Hi) / 2; (T[Mid] <= X ? i : Hi) = Mid; }
		const double H = T[i + 1] - T[i], A = (T[i + 1] - X) / H, B = (X - T[i]) / H;
		if (Order == 0) return P[i] * A + P[i + 1] * B + (M[i] * (A * A * A - A) + M[i + 1] * (B * B * B - B)) * (H * H / 6);
		if (Order == 1) return (P[i + 1] - P[i]) / H + (M[i + 1] * (3 * B * B - 1) - M[i] * (3 * A * A - 1)) * (H / 6);
		return M[i] * A + M[i + 1] * B;
	}
private:
	TArray<double> T; TArray<FVector> P, M;
};

/** Keyframed value with smooth interpolation. */
template <typename V> struct TKeys
{
	TArray<TPair<double, V>> K;
	TKeys(std::initializer_list<TPair<double, V>> In) : K(In) {}
	V At(double X) const
	{
		if (X <= K[0].Key) return K[0].Value;
		for (int32 i = 1; i < K.Num(); i++) if (X < K[i].Key) { const double S = Smooth(K[i - 1].Key, K[i].Key, X); return K[i - 1].Value * (1 - S) + K[i].Value * S; }
		return K.Last().Value;
	}
};
}
