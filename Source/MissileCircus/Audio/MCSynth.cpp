#include "Audio/MCSynth.h"
#include "Async/ParallelFor.h"
#include "Core/MCMath.h"
#include "Misc/ScopeLock.h"

using namespace MCMath;
namespace MCSynth
{
static constexpr float SR = Rate; static constexpr double BeatS = .625;
static float Hz(float Midi) { return 440.f * FMath::Pow(2.f, (Midi - 69) / 12); }
struct FNoise { uint32 S; explicit FNoise(uint32 Seed) : S(Seed * 747796405u + 2891336453u) {} float operator()() { S ^= S << 13; S ^= S >> 17; S ^= S << 5; return float(int32(S)) * 4.6566129e-10f; } };
/** Zero-delay state variable filter. */
struct FSvf { float A = 0, B = 0, G = 0, K = 1, A1 = 0, A2 = 0, A3 = 0; void Set(float Fc, float Q) { G = FMath::Tan(PI * FMath::Clamp(Fc, 10.f, 21000.f) / SR); K = 1 / Q; A1 = 1 / (1 + G * (G + K)); A2 = G * A1; A3 = G * A2; } float L = 0, Bp = 0, H = 0; void Tick(float X) { const float V3 = X - B, V1 = A1 * A + A2 * V3, V2 = B + A2 * A + A3 * V3; A = 2 * V1 - A; B = 2 * V2 - B; L = V2; Bp = V1; H = X - K * V1 - V2; } };
/** Band-limited saw. */
struct FSaw { float P = 0; float operator()(float Dt) { P += Dt; if (P >= 1) P -= 1; float V = 2 * P - 1; if (P < Dt) { const float T = P / Dt; V -= T + T - T * T - 1; } else if (P > 1 - Dt) { const float T = (P - 1) / Dt; V -= T * T + T + T + 1; } return V; } };
static float Env(float T, float A, float D, float S, float Hold, float R) { float V = T < A ? T / A : T < A + D ? FMath::Lerp(1.f, S, (T - A) / D) : S; if (T > Hold) { const float X = 1 - (T - Hold) / R; V *= X > 0 ? X * X : 0; } return V; }

enum class EInst : uint8 { Pad, Strings, Ostinato, Bass, Sub, Brass, Lead, Bell, Choir, Kick, Snare, Hat, OpenHat, Taiko, Crash, Riser, Impact, Shimmer };
struct FNote { EInst I; double Beat, Len; float Midi, Vel, Pan; float X = 0; };

static void Render(const FNote& N, uint32 Seed, TArray<float>& L, TArray<float>& R, float& Send)
{
	const float Hold = N.Len * BeatS, F = Hz(N.Midi); FNoise Nz(Seed); auto Size = [&](float S) { const int32 C = int32(S * SR); L.SetNumZeroed(C); R.SetNumZeroed(C); return C; }; const float PL = FMath::Cos((N.Pan + 1) * PI / 4) * 1.414f, PR = FMath::Sin((N.Pan + 1) * PI / 4) * 1.414f, V = N.Vel; Send = .25f;
	auto Stack = [&](int32 Voices, float Detune, float Rel, float A, float D, float S, auto Cut, float Q, float Gain, float Vib)
	{
		const int32 C = Size(Hold + Rel); TArray<FSaw> O; O.SetNum(Voices * 2); for (FSaw& X : O) X.P = Nz() * .5f + .5f; FSvf Fl, Fr; for (int32 i = 0; i < C; i++)
		{
			const float T = i / SR; if (i % 32 == 0) { const float Fc = Cut(T); Fl.Set(Fc, Q); Fr.Set(Fc * 1.03f, Q); } const float Vb = 1 + Vib * FMath::Sin(T * 33) * FMath::Min(1.f, T * 2.5f); float A0 = 0, B0 = 0; for (int32 k = 0; k < Voices; k++) { const float De = Voices > 1 ? (float(k) / (Voices - 1) - .5f) * Detune : 0; A0 += O[k * 2](F * Vb * (1 + De) / SR); B0 += O[k * 2 + 1](F * Vb * (1 - De * .93f) / SR); }
			Fl.Tick(A0); Fr.Tick(B0); const float E = Env(T, A, D, S, Hold, Rel) * Gain * V / FMath::Sqrt(float(Voices)); L[i] = Fl.L * E * PL; R[i] = Fr.L * E * PR;
		}
	};
	switch (N.I)
	{
	case EInst::Pad: Send = .55f; Stack(4, .012f, 1.6f, .55f, 1.f, .85f, [&](float T) { return (260 + N.X * 2600) * (.8f + .35f * FMath::Sin(T * .9f + N.Midi)); }, .8f, .11f, 0); break;
	case EInst::Strings: Send = .5f; Stack(4, .009f, .5f, .11f, .3f, .82f, [&](float T) { return 1500 + 2600 * V; }, .7f, .14f, .0035f); break;
	case EInst::Ostinato: Send = .30f; Stack(3, .008f, .10f, .006f, .11f, .25f, [&](float T) { return 700 + 5200 * V * FMath::Exp(-T * 13); }, .9f, .22f, 0); break;
	case EInst::Bass: Send = .04f; Stack(2, .006f, .07f, .004f, .16f, .6f, [&](float T) { return 120 + (500 + 1700 * N.X) * FMath::Exp(-T * 9); }, 1.6f, .30f, 0); break;
	case EInst::Brass: Send = .42f; Stack(5, .008f, .28f, .055f, .25f, .8f, [&](float T) { return 380 + 3800 * V * FMath::Min(1.f, T * 9) * (.55f + .45f * FMath::Exp(-T * 2)); }, .8f, .17f, .002f); break;
	case EInst::Lead: Send = .45f; Stack(3, .007f, .32f, .02f, .3f, .8f, [&](float T) { return 1400 + 5200 * V; }, .8f, .17f, .005f); break;
	case EInst::Sub: { Send = 0; const int32 C = Size(Hold + .08f); float P = 0; for (int32 i = 0; i < C; i++) { P += F / SR; L[i] = R[i] = FMath::Sin(P * 2 * PI) * Env(i / SR, .01f, .1f, .9f, Hold, .08f) * V * .30f; } break; }
	case EInst::Choir:
	{
		Send = .65f; const int32 C = Size(Hold + .9f); FSaw O[4]; for (FSaw& X : O) X.P = Nz() * .5f + .5f; FSvf A[3], B[3]; const float Fm[3] = { 620, 1150, 2750 }, Gm[3] = { 1.f, .55f, .22f }; for (int32 k = 0; k < 3; k++) { A[k].Set(Fm[k], 6); B[k].Set(Fm[k] * 1.04f, 6); }
		for (int32 i = 0; i < C; i++) { const float T = i / SR, Vb = 1 + .006f * FMath::Sin(T * 31 + N.Midi) * FMath::Min(1.f, T); const float X = O[0](F * Vb * .996f / SR) + O[1](F * Vb * 1.004f / SR) + Nz() * .05f, Y = O[2](F * Vb * .998f / SR) + O[3](F * Vb * 1.006f / SR) + Nz() * .05f; float SL = 0, SRr = 0; for (int32 k = 0; k < 3; k++) { A[k].Tick(X); B[k].Tick(Y); SL += A[k].Bp * Gm[k]; SRr += B[k].Bp * Gm[k]; } const float E = Env(T, .35f, .3f, .9f, Hold, .9f) * V * .16f; L[i] = SL * E * PL; R[i] = SRr * E * PR; } break;
	}
	case EInst::Bell: case EInst::Shimmer:
	{
		Send = .6f; const bool bSh = N.I == EInst::Shimmer; const float Rt[5] = { 1, 2.005f, 3.01f, 4.2f, 6.8f }, G[5] = { 1, .45f, .22f, .12f, .05f }; const int32 C = Size(bSh ? 1.8f : 2.6f); for (int32 k = 0; k < 5; k++) { if (F * Rt[k] > 18000) break; const float W = 2 * PI * F * Rt[k] / SR, Dk = FMath::Exp(-(bSh ? 3.f : 1.7f) * (1 + k * .8f) / SR); float E = G[k] * V * .17f, S = 0, Cs = 1; const float Cw = FMath::Cos(W), Sw = FMath::Sin(W); for (int32 i = 0; i < C; i++) { const float S2 = S * Cw + Cs * Sw; Cs = Cs * Cw - S * Sw; S = S2; E *= Dk; const float At = FMath::Min(1.f, i / 90.f) * FMath::Min(1.f, (C - i) / 4000.f); L[i] += S * E * At * PL; R[i] += S * E * At * PR; } } break;
	}
	case EInst::Kick: { Send = .05f; const int32 C = Size(.5f); float P = 0; for (int32 i = 0; i < C; i++) { const float T = i / SR; P += (43 + 150 * FMath::Exp(-T * 38)) / SR; const float X = FMath::Sin(P * 2 * PI) * FMath::Exp(-T * 6.5f) + Nz() * .25f * FMath::Exp(-T * 260); L[i] = R[i] = FMath::Tanh(X * 1.7f) * V * .52f * FMath::Min(1.f, (C - i) / 800.f); } break; }
	case EInst::Snare: { Send = .30f; const int32 C = Size(.4f); FSvf B; B.Set(1900, .7f); float P = 0; for (int32 i = 0; i < C; i++) { const float T = i / SR; P += (178 + 60 * FMath::Exp(-T * 40)) / SR; B.Tick(Nz()); const float Cl = FMath::Exp(-T * 15) + .5f * FMath::Exp(-FMath::Abs(T - .011f) * 420); const float X = (B.H * .4f + B.Bp * .7f) * Cl + FMath::Sin(P * 2 * PI) * .55f * FMath::Exp(-T * 20); L[i] = R[i] = X * V * .36f; } break; }
	case EInst::Hat: case EInst::OpenHat: { Send = .08f; const bool bO = N.I == EInst::OpenHat; const int32 C = Size(bO ? .34f : .08f); FSvf B; B.Set(8200, .8f); for (int32 i = 0; i < C; i++) { B.Tick(Nz()); const float E = FMath::Exp(-(i / SR) * (bO ? 11.f : 62.f)) * V * .15f; L[i] = B.H * E * PL; R[i] = B.H * E * PR; } break; }
	case EInst::Taiko: { Send = .5f; const int32 C = Size(1.5f); float P = 0; FSvf B; B.Set(320, .8f); for (int32 i = 0; i < C; i++) { const float T = i / SR; P += F * (1 + .7f * FMath::Exp(-T * 24)) / SR; B.Tick(Nz()); const float X = FMath::Sin(P * 2 * PI) * FMath::Exp(-T * 4.2f) + B.Bp * 1.1f * FMath::Exp(-T * 22); const float Y = FMath::Tanh(X * 1.4f) * V * .46f * FMath::Min(1.f, (C - i) / 2000.f); L[i] = Y * PL; R[i] = Y * PR; } break; }
	case EInst::Crash: { Send = .45f; const int32 C = Size(3.6f); FSvf A, B; A.Set(5200, .6f); B.Set(6100, .6f); FNoise N2(Seed + 77); for (int32 i = 0; i < C; i++) { const float T = i / SR; A.Tick(Nz()); B.Tick(N2()); const float E = FMath::Exp(-T * 1.5f) * FMath::Min(1.f, i / 200.f) * V * .17f * FMath::Min(1.f, (C - i) / 9000.f); L[i] = A.H * E; R[i] = B.H * E; } break; }
	case EInst::Riser: { Send = .5f; const int32 C = Size(Hold); FSvf A, B; FNoise N2(Seed + 5); FSaw O; for (int32 i = 0; i < C; i++) { const float T = float(i) / C; if (i % 64 == 0) { A.Set(300 + 8200 * T * T, 2.2f); B.Set(320 + 8900 * T * T, 2.2f); } const float S = O(F * FMath::Pow(2.f, T * 2) / SR) * .3f; A.Tick(Nz() + S); B.Tick(N2() + S); const float E = T * T * V * .16f * FMath::Min(1.f, (C - i) / 1500.f); L[i] = A.Bp * E; R[i] = B.Bp * E; } break; }
	case EInst::Impact: { Send = .6f; const int32 C = Size(4.f); float P = 0; FSvf B; for (int32 i = 0; i < C; i++) { const float T = i / SR; if (i % 64 == 0) B.Set(90 + 2600 * FMath::Exp(-T * 5), .7f); P += (31 + 42 * FMath::Exp(-T * 3.2f)) / SR; B.Tick(Nz()); const float X = FMath::Sin(P * 2 * PI) * FMath::Exp(-T * 1.15f) + B.L * .9f * FMath::Exp(-T * 2.2f); L[i] = R[i] = FMath::Tanh(X * 1.5f) * V * .46f * FMath::Min(1.f, (C - i) / 9000.f) * FMath::Min(1.f, i / 60.f); } break; }
	}
}

/** The score: harmony, theme and orchestration for 72 bars. */
static void Compose(TArray<FNote>& N)
{
	struct FChord { int32 Root; int32 T[4]; };
	auto Ch = [](int32 Root, int32 a, int32 b, int32 c, int32 d) { return FChord{ Root, { a, b, c, d } }; };
	const FChord Dm = Ch(38, 62, 65, 69, 76), Bb = Ch(34, 62, 65, 70, 74), Fm = Ch(41, 60, 65, 69, 79), C = Ch(36, 60, 64, 67, 74), Gm = Ch(31, 58, 62, 67, 74), A = Ch(33, 61, 64, 69, 73), As = Ch(33, 62, 64, 69, 74), Am = Ch(33, 60, 64, 69, 76);
	const FChord Em = Ch(40, 64, 67, 71, 78), CM = Ch(36, 60, 64, 67, 74), D = Ch(38, 62, 66, 69, 74), G = Ch(31, 62, 67, 71, 74), B = Ch(35, 63, 66, 71, 75), Bs = Ch(35, 64, 66, 71, 76), Cm = Ch(36, 60, 63, 67, 74), Bm = Ch(35, 62, 66, 71, 78);
	const FChord Bars[72] = { Dm, Bb, Fm, C, Dm, Bb, Gm, As,   Dm, Bb, Fm, C, Dm, Bb, Gm, A, Dm, Fm, Bb, A,   Dm, Dm, Bb, Bb, Gm, Gm, A, A, Dm, Fm, Bb, A,   Fm, C, Dm, Bb, Fm, C, Bb, C, Gm, Am, Bb, C,
		Bb, C, Dm, Fm, Bb, C, Dm, A,   CM, D, Em, G, CM, D, Bs, B,   CM, D, Em, Bm, CM, D, G, Em, CM, Cm,   G, G };
	FRng Rn(48000); auto Add = [&](EInst I, double Bt, double Len, float M, float V, float P = 0, float X = 0) { N.Add({ I, Bt, Len, M, V, P, X }); };
	auto Theme = [&](EInst I, int32 Bar0, int32 Semi, float V, float P, int32 Phrase)
	{
		static const float P1[][3] = { { 0, 69, 2 }, { 2, 74, 1 }, { 3, 76, 1 }, { 4, 77, 3 }, { 7, 76, .5f }, { 7.5f, 74, .5f }, { 8, 72, 2 }, { 10, 69, 1 }, { 11, 72, 1 }, { 12, 76, 2.5f }, { 14.5f, 74, .5f }, { 15, 72, 1 } };
		static const float P2[][3] = { { 0, 69, 2 }, { 2, 74, 1 }, { 3, 76, 1 }, { 4, 77, 2 }, { 6, 79, 1 }, { 7, 81, 1 }, { 8, 79, 2 }, { 10, 77, 1 }, { 11, 74, 1 }, { 12, 76, 2.8f }, { 15, 73, 1 } };
		if (Phrase == 0) { for (const auto& X : P1) Add(I, Bar0 * 4 + X[0], X[2] * .96, X[1] + Semi, V, P); } else for (const auto& X : P2) Add(I, Bar0 * 4 + X[0], X[2] * .96, X[1] + Semi, V, P);
	};
	for (int32 b = 0; b < 72; b++)
	{
		const FChord& K = Bars[b]; const double Bt = b * 4; const int32 Sec = b < 8 ? 0 : b < 20 ? 1 : b < 32 ? 2 : b < 44 ? 3 : b < 60 ? 4 : b < 70 ? 5 : 6;
		static const float PadV[] = { .75f, .5f, .5f, .7f, .7f, .95f, 1.f }, Bright[] = { .15f, .45f, .4f, .5f, .6f, .75f, .4f }; for (int32 k = 0; k < 4; k++) Add(EInst::Pad, Bt, Sec == 6 && b == 71 ? 2.2 : 4, K.T[k] - (k == 3 ? 0 : 0), PadV[Sec], (k - 1.5f) * .45f, Bright[Sec] + (Sec == 0 ? b * .03f : 0));
		if (Sec != 0 || b >= 4) Add(EInst::Sub, Bt, 3.95, K.Root + (K.Root < 34 ? 12 : 0), Sec == 0 ? .5f : Sec == 6 ? .5f : .75f);
		// 16th figures: strings in the action, bells where the film breathes
		if (Sec == 1 || Sec == 2 || (Sec == 4 && b >= 46)) for (int32 s = 0; s < 16; s++) { static const int32 Ar[16] = { 0, 1, 2, 1, 0, 1, 2, 3, 0, 1, 2, 1, 3, 2, 1, 2 }; const float Ac = s % 4 == 0 ? 1.f : s % 4 == 2 ? .72f : .52f; const float Gr = Sec == 1 ? FMath::Lerp(.35f, .85f, (b - 8) / 11.f) : Sec == 2 ? .8f : FMath::Lerp(.35f, .9f, (b - 46) / 13.f); Add(EInst::Ostinato, Bt + s * .25, .2, K.T[Ar[s]] - (Sec == 2 ? 12 : 0), Ac * Gr, FMath::Sin(s * .8f) * .5f); if (Sec == 4 && b >= 52 && s % 2 == 0) Add(EInst::Ostinato, Bt + s * .25, .2, K.T[Ar[s]] + 12, Ac * Gr * .5f, -.6f); }
		if (Sec == 3 || Sec == 0 || Sec == 5) for (int32 s = 0; s < 8; s++) { static const int32 Ar[8] = { 0, 2, 1, 3, 2, 1, 3, 2 }; if (Sec == 0 && s % 2) continue; Add(EInst::Bell, Bt + s * .5, .5, K.T[Ar[s]] + 12, (Sec == 3 ? .52f : Sec == 0 ? .30f + b * .02f : .42f) * (s % 4 ? .75f : 1.f), FMath::Sin(s * 1.7f + b) * .7f); }
		// Bass and drums
		if (Sec == 1 && b >= 10) for (int32 s = 0; s < 8; s++) Add(EInst::Bass, Bt + s * .5, .4, K.Root + (s == 7 ? 12 : 0), .75f, 0, (b - 8) / 14.f);
		if (Sec == 2) for (int32 s = 0; s < 16; s++) if (s % 4 != 0 || b % 4 < 2) Add(EInst::Bass, Bt + s * .25, .2, K.Root + (s % 8 == 6 ? 12 : 0), s % 4 == 0 ? .9f : .7f, 0, .75f);
		if (Sec == 3) for (double s : { 0., 1.5, 3. }) Add(EInst::Bass, Bt + s, 1, K.Root, .62f, 0, .25f);
		if (Sec == 4) for (int32 s = 0; s < 8; s++) Add(EInst::Bass, Bt + s * .5, .42, K.Root + (s % 4 == 3 ? 12 : 0), .72f, 0, .5f + (b - 44) * .02f);
		if (Sec == 5) Add(EInst::Bass, Bt, 3.9, K.Root, .6f, 0, .15f);
		if (Sec == 1) { if (b >= 12) for (int32 q = 0; q < 4; q++) Add(EInst::Kick, Bt + q, 1, 0, .85f); else Add(EInst::Kick, Bt, 1, 0, .8f); if (b >= 12) { Add(EInst::Snare, Bt + 1, 1, 0, .7f); Add(EInst::Snare, Bt + 3, 1, 0, .8f); } for (int32 s = 0; s < 16; s++) if (b >= 10) Add(EInst::Hat, Bt + s * .25, 1, 0, s % 4 == 2 ? .8f : .42f, .3f); if (b < 12) for (double s : { 0., .75, 1.5, 2.5, 3.25 }) Add(EInst::Taiko, Bt + s, 1, 38, s == 0 ? .8f : .5f, float(s / 4 - .5)); }
		if (Sec == 2) { const bool bDrop = b == 26; if (!bDrop) { for (double s : { 0., .75, 1.75, 2.5 }) Add(EInst::Kick, Bt + s, 1, 0, s == 0 ? 1.f : .8f); Add(EInst::Snare, Bt + 1, 1, 0, .9f); Add(EInst::Snare, Bt + 3, 1, 0, 1); if (b % 2) for (double s : { 3.5, 3.75 }) Add(EInst::Snare, Bt + s, 1, 0, .5f); for (int32 s = 0; s < 16; s++) Add(s % 8 == 6 ? EInst::OpenHat : EInst::Hat, Bt + s * .25, 1, 0, s % 2 ? .4f : .75f, .3f); } for (double s : { 0., 1.5, 2.25, 3. }) Add(EInst::Taiko, Bt + s, 1, 34 + (s > 2 ? 5 : 0), s == 0 ? .95f : .6f, float(.5 - s / 3)); }
		if (Sec == 3 && b >= 36) { Add(EInst::Kick, Bt, 1, 0, .6f); Add(EInst::Kick, Bt + 2.5, 1, 0, .5f); Add(EInst::Snare, Bt + 2, 1, 0, .34f); for (int32 s = 0; s < 8; s++) Add(EInst::Hat, Bt + s * .5, 1, 0, s % 2 ? .55f : .3f, -.3f); }
		if (Sec == 4) { if (b >= 48) for (int32 q = 0; q < 4; q++) Add(EInst::Kick, Bt + q, 1, 0, .9f); else { Add(EInst::Kick, Bt, 1, 0, .85f); Add(EInst::Kick, Bt + 2, 1, 0, .75f); } if (b >= 48) { Add(EInst::Snare, Bt + 1, 1, 0, .8f); Add(EInst::Snare, Bt + 3, 1, 0, .9f); } for (int32 s = 0; s < (b >= 48 ? 16 : 8); s++) Add(EInst::Hat, Bt + s * (b >= 48 ? .25 : .5), 1, 0, s % 4 == 2 ? .8f : .42f, .3f); for (double s : { 0., 2.5 }) Add(EInst::Taiko, Bt + s, 1, 36, .7f, 0); if (b == 59) for (int32 s = 0; s < 16; s++) Add(EInst::Snare, Bt + s * .25, 1, 0, .3f + s * .04f); }
		if (Sec == 5) { if (b == 60 || b == 64 || b == 66) Add(EInst::Taiko, Bt, 1, 31, .8f); for (int32 s = 0; s < 6; s++) Add(EInst::Shimmer, Bt + Rn.R(0, 4), 1, K.T[int32(Rn.U() * 3.999)] + 24, Rn.R(.12, .3), Rn.R(-1, 1)); }
		if (Sec >= 4) for (int32 k = 0; k < 3; k++) if (Sec == 5 || b >= 52) Add(EInst::Choir, Bt, 3.95, K.T[k] + (k == 0 && Sec == 5 ? 12 : 0), Sec == 5 ? .8f : .6f, (k - 1) * .5f);
	}
	// Theme: fragment, statement, brass in the breakthrough, counterpoint in canon, full orchestra, broad farewell
	Theme(EInst::Bell, 4, 0, .5f, .1f, 0); Theme(EInst::Strings, 12, 0, .7f, -.2f, 1); Theme(EInst::Lead, 16, 0, .5f, .15f, 0); Theme(EInst::Brass, 20, 0, .85f, 0, 0); Theme(EInst::Brass, 28, 0, .95f, 0, 1); Theme(EInst::Brass, 28, 12, .4f, .3f, 1);
	for (int32 k = 0; k < 2; k++) { static const float Cn[][3] = { { 0, 72, 3 }, { 3, 74, 1 }, { 4, 76, 2.5f }, { 6.5f, 74, .5f }, { 7, 72, 1 }, { 8, 69, 3 }, { 11, 72, 1 }, { 12, 70, 2 }, { 14, 74, 2 } }; for (const auto& X : Cn) { Add(EInst::Strings, (34 + k * 4) * 4 + X[0], X[2], X[1], .65f, -.45f); Add(EInst::Lead, (34 + k * 4) * 4 + X[0] + 2, X[2], X[1] + 12, .30f, .5f); } }
	Theme(EInst::Strings, 46, 0, .85f, -.2f, 1); Theme(EInst::Brass, 48, -12, .6f, .2f, 0); Theme(EInst::Lead, 54, 2, .7f, 0, 1); Theme(EInst::Brass, 54, 2, .9f, 0, 1); Theme(EInst::Strings, 54, 14, .6f, -.3f, 1); Theme(EInst::Strings, 62, 2, .8f, 0, 0); Theme(EInst::Choir, 62, 2, .7f, 0, 0); Theme(EInst::Lead, 64, 2, .3f, .3f, 1);
	for (int32 k = 0; k < 4; k++) { const float M[] = { 74, 79, 83, 86 }; Add(EInst::Bell, 280 + k * .75, 2, M[k] + 0, .6f, k * .3f - .4f); } Add(EInst::Strings, 280, 5.6, 79, .5f, 0); Add(EInst::Choir, 280, 5.2, 67, .7f, 0);
	// Transitions, one per cut between chapters
	for (int32 b : { 8, 12, 20, 28, 32, 44, 48, 52, 60, 66, 70 }) { Add(EInst::Crash, b * 4, 1, 0, b == 32 ? .5f : .9f); if (b != 12 && b != 28) Add(EInst::Riser, b * 4 - (b == 60 ? 8 : 4), b == 60 ? 8 : 4, 57, .9f); }
	for (int32 b : { 8, 20, 27, 44, 60, 70 }) Add(EInst::Impact, b * 4, 1, 0, b == 70 ? .8f : 1.f);
}

/** Eight-line feedback delay network with damping. */
struct FReverb
{
	static constexpr int32 N = 8; TArray<float> D[N]; int32 P[N] = {}; float Lp[N] = {}; const int32 Len[N] = { 1931, 2273, 2689, 3079, 3541, 4001, 4483, 5081 }; float Pre[4096] = {}; int32 Pp = 0;
	FReverb() { for (int32 i = 0; i < N; i++) D[i].SetNumZeroed(Len[i]); }
	void Tick(float X, float& L, float& R) { const float In = Pre[Pp]; Pre[Pp] = X; Pp = (Pp + 1) % 1200; float V[N], S = 0; for (int32 i = 0; i < N; i++) { V[i] = D[i][P[i]]; Lp[i] += (V[i] - Lp[i]) * .42f; S += Lp[i]; } S *= 2.f / N; L = V[0] - V[2] + V[4] - V[6]; R = V[1] - V[3] + V[5] - V[7]; for (int32 i = 0; i < N; i++) { const float G = FMath::Pow(10.f, -3.f * Len[i] / (2.9f * SR)); D[i][P[i]] = In * .35f + (Lp[i] - S) * G; if (++P[i] >= Len[i]) P[i] = 0; } }
};

void RenderScore(FScore& Out)
{
	TArray<FNote> Notes; Compose(Notes); const int32 F = 180 * Rate; Out.Frames = F; TArray<float> Mix, Send; Mix.SetNumZeroed(F * 2); Send.SetNumZeroed(F); constexpr int32 Bucket = Rate; TArray<FCriticalSection> Locks; Locks.SetNum(F / Bucket + 1);
	ParallelFor(Notes.Num(), [&](int32 n)
	{
		const FNote& N = Notes[n]; TArray<float> L, R; float Sd = 0; Render(N, uint32(n) * 7919u + 13, L, R, Sd); const int32 At = int32(N.Beat * BeatS * Rate);
		// Pads and strings make room for the kick in the driving chapters
		const bool bDuck = (N.I == EInst::Pad || N.I == EInst::Sub || N.I == EInst::Choir) && ((N.Beat >= 48 && N.Beat < 80) || (N.Beat >= 192 && N.Beat < 240)); if (bDuck) for (int32 i = 0; i < L.Num(); i++) { const float Ph = float(FMath::Frac((At + i) / (BeatS * Rate))); const float G = .45f + .55f * FMath::Min(1.f, Ph * 2.4f); L[i] *= G; R[i] *= G; }
		for (int32 i = 0; i < L.Num();) { const int32 A = At + i; if (A >= F) break; if (A < 0) { i++; continue; } const int32 B = A / Bucket, E = FMath::Min(L.Num(), (B + 1) * Bucket - At); FScopeLock K(&Locks[B]); for (; i < E && At + i < F; i++) { const int32 X = At + i; Mix[X * 2] += L[i]; Mix[X * 2 + 1] += R[i]; Send[X] += (L[i] + R[i]) * .5f * Sd; } }
	}, EParallelForFlags::BackgroundPriority | EParallelForFlags::Unbalanced);
	Out.Pcm.SetNumUninitialized(F * 2); FReverb Rv; float Hl = 0, Hr = 0, Pl = 0, Pr = 0, Gain = 1; TArray<float> Peak; Peak.SetNumZeroed(F / 64 + 2);
	for (int32 i = 0; i < F; i++) { float L, R; Rv.Tick(Send[i], L, R); L = Mix[i * 2] + L * .85f; R = Mix[i * 2 + 1] + R * .85f; Hl += (L - Pl) - Hl * .0032f; Hr += (R - Pr) - Hr * .0032f; Pl = L; Pr = R; Mix[i * 2] = Hl; Mix[i * 2 + 1] = Hr; float& K = Peak[i / 64]; K = FMath::Max(K, FMath::Max(FMath::Abs(Hl), FMath::Abs(Hr))); }
	// Look-ahead limiter towards a common loudness, then a soft clip
	for (int32 i = 0; i < F; i++) { if (i % 64 == 0) { float K = 0; for (int32 k = 0; k < 8 && i / 64 + k < Peak.Num(); k++) K = FMath::Max(K, Peak[i / 64 + k]); const float Want = FMath::Min(1.25f, .82f / FMath::Max(K, .05f)); Gain += (Want - Gain) * (Want < Gain ? .35f : .0016f); } const float Fd = FMath::Min(1.f, (F - i) / float(Rate) / 1.1f) * FMath::Min(1.f, i / 4800.f); for (int32 c = 0; c < 2; c++) Out.Pcm[i * 2 + c] = int16(FMath::Clamp(FMath::Tanh(Mix[i * 2 + c] * Gain * 1.05f) * Fd, -1.f, 1.f) * 32000); }
}

void RenderClips(FClips& Out)
{
	auto Put = [](TArray<int16>& O, TArray<float>& X, float Peak) { float M = 1e-4f; for (float V : X) M = FMath::Max(M, FMath::Abs(V)); O.SetNumUninitialized(X.Num()); for (int32 i = 0; i < X.Num(); i++) O[i] = int16(X[i] / M * Peak * 32000); };
	ParallelFor(NumClips, [&](int32 c)
	{
		TArray<float> X; FNoise N(c * 1013 + 7), N2(c * 733 + 91);
		if (c <= BigB)
		{
			const bool bBig = c >= BigA; const float Len = bBig ? 5.5f : 2.4f; X.SetNumZeroed(int32(Len * SR)); FSvf A, B; float P = 0, Cr = 0; const float V = 1 + .16f * ((c % 3) - 1);
			for (int32 i = 0; i < X.Num(); i++) { const float T = i / SR; if (i % 32 == 0) { A.Set((bBig ? 60 : 110) + (bBig ? 5200 : 7000) * FMath::Exp(-T * (bBig ? 6.f : 11.f) * V), .7f); B.Set(420 * V, .9f); } const float W = N(); A.Tick(W); if (FMath::Abs(N2()) > .9996f - .0007f * FMath::Exp(-T * 2)) Cr = N2(); Cr *= .985f; B.Tick(Cr); P += ((bBig ? 27 : 38) + (bBig ? 55 : 95) * FMath::Exp(-T * 7)) * V / SR; X[i] = FMath::Tanh((A.L * 1.6f * FMath::Exp(-T * (bBig ? 1.1f : 2.6f)) + FMath::Sin(P * 2 * PI) * .95f * FMath::Exp(-T * (bBig ? 1.3f : 3.4f)) + B.Bp * .9f * FMath::Exp(-T * 1.4f)) * 1.5f) * FMath::Min(1.f, i / 40.f) * FMath::Min(1.f, (X.Num() - i) / 12000.f); }
		}
		else if (c <= WhooshC) { const float Len = 1.9f, V = 1 + .22f * (c - WhooshB); X.SetNumZeroed(int32(Len * SR)); FSvf A, B; for (int32 i = 0; i < X.Num(); i++) { const float T = i / SR; if (i % 32 == 0) { A.Set((900 + 3600 * FMath::Exp(-T * 2.6f)) * V, 1.3f); B.Set(260 * V, .8f); } const float W = N(); A.Tick(W); B.Tick(W); X[i] = (A.Bp + B.L * 1.2f) * FMath::Min(1.f, T * 26) * FMath::Exp(-T * 2.3f) * (1 + .25f * FMath::Sin(T * 190 + 3 * FMath::Sin(T * 31))) * FMath::Min(1.f, (X.Num() - i) / 6000.f); } }
		else
		{
			// Seamless loop: the tail is cross-faded into the head
			const int32 L = 6 * Rate, Fd = Rate; TArray<float> Y; Y.SetNumZeroed(L + Fd); FSvf A, B, D; float P = 0; for (int32 i = 0; i < Y.Num(); i++) { const float T = i / SR; if (i % 64 == 0) { if (c == Engine) { A.Set(170, .8f); B.Set(1250 + 200 * FMath::Sin(T * 2.1f), 1.1f); D.Set(3800, .8f); } else { A.Set(330 + 150 * FMath::Sin(T * 1.05f), .9f); B.Set(900 + 420 * FMath::Sin(T * .73f + 1), 1.6f); D.Set(4200, .7f); } } const float W = N(); A.Tick(W); B.Tick(W); D.Tick(N2()); P += 71.f / SR; Y[i] = c == Engine ? A.L * 2.2f + B.Bp * .55f + D.Bp * .16f + FMath::Sin(P * 2 * PI) * .12f : A.L * 1.2f + B.Bp * .5f * (1 + .6f * FMath::Sin(T * 1.7f)); }
			X.SetNumUninitialized(L); for (int32 i = 0; i < L; i++) { const float K = i < Fd ? float(i) / Fd : 1; X[i] = i < Fd ? Y[i] * FMath::Sqrt(K) + Y[L + i] * FMath::Sqrt(1 - K) : Y[i]; }
		}
		Put(Out.Pcm[c], X, c >= Engine ? .7f : .95f);
	});
}
}
