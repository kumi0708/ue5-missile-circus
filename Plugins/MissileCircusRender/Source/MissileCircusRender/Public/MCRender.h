#pragma once

#include "CoreMinimal.h"

/** One puff of smoke. The whole film is one array sorted by Birth. Mirrors FPuff in MCSmoke.usf. */
struct FMCPuff
{
	FVector3f P;            // metres, world
	float Birth;            // demo seconds
	FFloat16 Vx, Vy, Vz, Life;
	FFloat16 Size, Grow;    // metres
	uint32 Misc;            // style:3 | opacity:8 | category:3

	/** Bits: 3 style, 8 opacity, 3 category, 16 octahedral axis, 2 spacing (0 = round puff, 1 = 6 m, 2 = 15 m, 3 = 26 m). */
	static uint32 PackMisc(int32 Style, float Opacity, int32 Category, const FVector& Axis = FVector::ForwardVector, int32 Spacing = 0)
	{
		const double S = FMath::Abs(Axis.X) + FMath::Abs(Axis.Y) + FMath::Abs(Axis.Z) + 1e-9; double X = Axis.X / S, Y = Axis.Y / S;
		if (Axis.Z < 0) { const double A = (1 - FMath::Abs(Y)) * (X >= 0 ? 1 : -1), B = (1 - FMath::Abs(X)) * (Y >= 0 ? 1 : -1); X = A; Y = B; }
		const uint32 Ox = uint32(FMath::RoundToInt((X * .5 + .5) * 255)) & 255u, Oy = uint32(FMath::RoundToInt((Y * .5 + .5) * 255)) & 255u;
		return uint32(Style & 7) | (uint32(FMath::Clamp(Opacity, 0.f, 1.f) * 255.f) << 3) | (uint32(Category & 7) << 11) | (Ox << 14) | (Oy << 22) | (uint32(Spacing & 3) << 30);
	}
};
static_assert(sizeof(FMCPuff) == 32);

/** Additive line or point. Mirrors FGlow in MCGlow.usf. */
struct FMCGlow
{
	FVector3f P0; float Width;
	FVector3f P1; float Birth;
	FVector3f Color; float Life;    // for per-frame flares Life is the profile: 0 line, 1 flame, 2 soft point, 3 crisp line
};
static_assert(sizeof(FMCGlow) == 48);

/** Immutable data uploaded once, plus the range lookup tables used every frame. */
struct FMCStaticData
{
	TArray<FMCPuff> Puffs;
	TArray<FMCGlow> Trails;     // sorted by Birth
	TArray<FMCGlow> Sparks;     // sorted by Birth
	float MaxPuffLife = 0, MaxTrailLife = 0, MaxSparkLife = 0;
};

struct FMCQuality
{
	int32 MaxPuffs = 150000;    // drawn puffs
	int32 MaxAlive = 300000;    // evaluated puffs
	float SmokeScale = 0.65f, CloudScale = 0.60f, KeepFar = 0.35f;
	int32 CloudSteps = 72, CloudLightSteps = 5, InfinityCurves = 900, InfinitySegments = 128;
	bool bCloudShadows = true;
};

/** Everything the render thread needs for one frame. Built on the game thread and never modified afterwards. */
struct FMCFrame
{
	FMCFrame() { for (int32 i = 0; i < 8; i++) { LightPos[i] = LightColor[i] = FVector4f(0, 0, 0, 0); Towers[i / 2] = ShockPos[i / 2] = ShockParam[i / 2] = FVector4f(0, 0, 0, 0); } }
	double Time = 0;
	bool bCut = false;                  // discard temporal history
	FVector CameraPos = FVector::ZeroVector;    // metres
	FVector SunDirection = FVector(0.9, 0, 0.3);     // towards the sun
	float CloudBase = 1100, CloudTop = 4200, CloudCover = 0.1f, CloudDensity = 0.03f, Cirrus = 1;
	FVector3f CloudWind = FVector3f::ZeroVector;
	FVector4f Towers[4];           // x, y, radius, strength (metres)
	float Stars = 0, FireGain = 30, PaperWhite = 1, Fisheye = 0;
	FVector4f LightPos[8], LightColor[8];     // absolute metres, luminous strength
	FVector4f ShockPos[4], ShockParam[4];     // absolute metres + radius
	FVector ShadowCenter = FVector::ZeroVector; float ShadowExtent = 1400, ShadowDepth = 3000;
	FVector InfCenter = FVector::ZeroVector; float InfRadius = 600, InfMorph = 0, InfReveal = 0, InfCollapse = 0, InfGain = 0;
	bool bCel = false, bClouds = true, bSmoke = true, bGlow = true, bSea = true, bOutline = true;
	int32 DebugMode = 0;                // 1 normal, 2 base colour, 3 roughness/metal, 4 depth, 5 noise, 6 puff age, 7 category
	FVector3f CelTop = FVector3f(.10f, .28f, .66f), CelMid = FVector3f(.36f, .62f, .90f), CelHaze = FVector3f(.93f, .86f, .78f), CelSea = FVector3f(.10f, .30f, .50f);
	FVector FlareOrigin = FVector::ZeroVector;
	TArray<FMCGlow> Flares;             // relative to FlareOrigin
	FMCQuality Quality;
};

struct FMCStats
{
	uint32 Evaluated = 0, Alive = 0, Drawn = 0, Dropped = 0;
	FIntPoint Internal = FIntPoint::ZeroValue, Smoke = FIntPoint::ZeroValue, Cloud = FIntPoint::ZeroValue;
};

/** Game-thread interface to the renderer. */
class MISSILECIRCUSRENDER_API FMCRenderer
{
public:
	static void Start(UWorld* World);
	static void Stop();
	static void SetStatic(TSharedPtr<const FMCStaticData, ESPMode::ThreadSafe> Data);
	static void SetFrame(FMCFrame&& Frame);
	static FMCStats GetStats();
	static bool IsReady();      // static data uploaded and at least one frame rendered
};
