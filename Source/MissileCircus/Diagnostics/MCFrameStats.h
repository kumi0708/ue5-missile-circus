#pragma once
#include "CoreMinimal.h"

/** Real frame timing, independent of demo time. Average FPS and frame time always describe the same window. */
class FMCFrameStats
{
public:
	static constexpr double Window = .5;
	void Frame();                   // once per rendered frame
	void Reset();                   // after focus loss, suspend or a long load
	bool HasValue() const { return Fps > 0; }
	double GetFps() const { return Fps; } double GetMs() const { return Fps > 0 ? 1000 / Fps : 0; }
	double GameMs = 0, RenderMs = 0, RhiMs = 0, GpuMs = 0;     // 0 means not available
	struct FSummary { int32 Frames = 0; double Seconds = 0, AvgFps = 0, Low1Fps = 0, P50 = 0, P95 = 0, P99 = 0, Max = 0; };
	static FSummary Summarise(TArray<float> Ms);
	FSummary Recent() const { return Summarise(History); }
	const TArray<float>& GetHistory() const { return History; }         // last 600 frame times in ms
	/** While set, every frame time is appended here. */
	TArray<float>* Record = nullptr; TArray<float>* RecordGpu = nullptr;
private:
	double Last = 0, Start = 0; int32 Count = 0; double Fps = 0; TArray<float> History;
};
