#include "Core/DemoClock.h"
#include "Core/MCMath.h"

const TArray<double>& FDemoClock::Rates() { static const TArray<double> R = { .03, .1, .25, .5, 1, 2 }; return R; }
void FDemoClock::Advance(double D)
{
	if (!bPlaying) return;
	Time += FMath::Clamp(D, 0.0, .25) * Rate * (bReverse ? -1 : 1);
	if (Time >= Duration) { if (bLoop) { Time = FMath::Fmod(Time, Duration); JumpSerial++; } else { Time = Duration; bPlaying = false; } }
	if (Time < 0) { if (bLoop) { Time += Duration; JumpSerial++; } else { Time = 0; bPlaying = false; } }
}
void FDemoClock::Seek(double T) { T = FMath::Clamp(T, 0.0, Duration); if (FMath::Abs(T - Time) > FrameStep * 2.5) JumpSerial++; Time = T; }
void FDemoClock::Toggle() { if (!bPlaying && !bReverse && Time >= Duration) Seek(0); if (!bPlaying && bReverse && Time <= 0) Seek(Duration); bPlaying = !bPlaying; }
double FDemoClock::World(double T)
{
	using MCMath::Smooth;
	return T - 1.0 * (Smooth(65.05, 66.75, T) - Smooth(67.0, 70.2, T)) - 1.1 * (Smooth(93.1, 95.1, T) - Smooth(95.6, 99.0, T));
}
double FDemoClock::FilmFromWorld(double W) { double A = W - .1, B = W + 1.3; for (int32 i = 0; i < 40; i++) { const double M = (A + B) / 2; (World(M) < W ? A : B) = M; } return (A + B) / 2; }
