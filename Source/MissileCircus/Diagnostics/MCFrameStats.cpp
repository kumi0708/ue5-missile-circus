#include "Diagnostics/MCFrameStats.h"
#include "DynamicRHI.h"
#include "HAL/PlatformTime.h"
#include "RenderTimer.h"
#include "RHI.h"

void FMCFrameStats::Reset() { Last = Start = 0; Count = 0; Fps = 0; }
void FMCFrameStats::Frame()
{
	const double Now = FPlatformTime::Seconds();
	GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime); RenderMs = FPlatformTime::ToMilliseconds(GRenderThreadTime); GpuMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	if (Last <= 0) { Last = Start = Now; Count = 0; return; }
	const double D = Now - Last; Last = Now;
	if (D > 1.0) { Start = Now; Count = 0; Fps = 0; return; }       // suspended or minimised: start a new window
	if (History.Num() >= 600) History.RemoveAt(0, 1, EAllowShrinking::No); History.Add(D * 1000);
	if (Record) Record->Add(D * 1000); if (RecordGpu && GpuMs > 0) RecordGpu->Add(GpuMs);
	Count++; if (Now - Start >= Window) { Fps = Count / (Now - Start); Start = Now; Count = 0; }
}
FMCFrameStats::FSummary FMCFrameStats::Summarise(TArray<float> A)
{
	FSummary S; S.Frames = A.Num(); if (!A.Num()) return S; for (float X : A) S.Seconds += X / 1000; S.AvgFps = A.Num() / S.Seconds; A.Sort();
	auto P = [&](double Q) { return double(A[FMath::Clamp(int32(Q * (A.Num() - 1) + .5), 0, A.Num() - 1)]); }; S.P50 = P(.5); S.P95 = P(.95); S.P99 = P(.99); S.Max = A.Last();
	const int32 N = FMath::Max(1, A.Num() / 100); double Sum = 0; for (int32 i = 0; i < N; i++) Sum += A[A.Num() - 1 - i]; S.Low1Fps = 1000 * N / Sum; return S;
}
