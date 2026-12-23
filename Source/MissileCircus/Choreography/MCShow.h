#pragma once

#include "CoreMinimal.h"
#include "Core/MCMath.h"
#include "MCRender.h"

/** Orientation and position in metres. */
struct FMCPose { FVector P = FVector::ZeroVector; FQuat Q = FQuat::Identity; FVector X() const { return Q.GetAxisX(); } FVector Y() const { return Q.GetAxisY(); } FVector Z() const { return Q.GetAxisZ(); } FVector At(const FVector& L) const { return P + Q.RotateVector(L); } };

struct FMCChapter { const TCHAR* Id; const TCHAR* Ja; const TCHAR* En; double Start, End, Showcase; };

enum class EMCCraft : uint8 { Hero, Escort, Heavy, Drone };
struct FMCActorDef { EMCCraft Kind; const TCHAR* Ja; const TCHAR* En; double From, To; int32 Index; };

/** Categories describe how a trail is drawn, nothing else. */
enum class EMCCurve : uint8 { Direct, Arc, Spiral, Ribbon };

/** One light/smoke trail. Its position is a closed-form function of time: authored start, authored path, blend and flourish. */
struct FMCTrack
{
	int32 Id = 0, Chapter = 0, Group = 0; uint32 Seed = 0;
	EMCCurve Curve = EMCCurve::Direct;
	double T0 = 0, Dur = 5, Join = 3, Lag = 1, Overtake = 0;
	FVector Start = FVector::ZeroVector, StartVel = FVector::ZeroVector, Kick = FVector::ZeroVector, Offset = FVector::ZeroVector;
	double Amp = 0, Freq = 0, Phase = 0, Radius = 0, Twist = 0;
	bool bBraid = false, bBurst = false;
	int32 Smoke = 0; float Width = 1, SmokeLife = 7, SmokeOpacity = 1; FVector3f Light = FVector3f(1, .55f, .2f); float LightLife = .22f;
	double End() const { return T0 + Dur; }
};

struct FMCBlast { double T; FVector P; double Scale; int32 Kind; uint32 Seed; FVector Vel; };    // Kind 0 small, 1 large, 2 dark

/** Everything that happens in the film, as pure functions of demo time. Immutable after Build, so any thread may read it. */
class FMCShow
{
public:
	static constexpr double Duration = 180.0, Bpm = 96.0, Beat = 60.0 / Bpm, Bar = Beat * 4;
	static constexpr uint32 Seed = 960180;
	static const TArray<FMCChapter>& Chapters();
	static int32 ChapterAt(double T);

	/** Density scales secondary trails only; the authored leads are always present. */
	void Build(float Density = 1.f);

	FMCPose Hero(double T) const;
	/** Hero position with a level, slowly turning frame. Cameras hang on this one so that rolls stay visible. */
	FMCPose HeroCalm(double T) const;
	FMCPose Actor(const FMCActorDef& A, double T) const;
	bool ActorAlive(const FMCActorDef& A, double T) const { return T >= A.From && T < A.To; }
	double WingSpread(double T) const;      // 0 swept, 1 spread
	double Thrust(double T) const;          // 0..1.5
	FVector TrackPos(const FMCTrack& K, double T) const;
	FMCPose TrackPose(const FMCTrack& K, double T) const;

	const TArray<FMCActorDef>& Actors() const { return ActorDefs; }
	const TArray<FMCTrack>& Tracks() const { return TrackList; }
	const TArray<FMCBlast>& Blasts() const { return BlastList; }
	/** Indices of tracks alive at T, oldest first. */
	void AliveTracks(double T, TArray<int32>& Out) const;
	int32 CountAlive(double T) const;
	TSharedPtr<FMCStaticData, ESPMode::ThreadSafe> BakeStatic() const;
	uint32 StateHash(double T) const;
	static FVector InfinityCenter() { return FVector(33200, 0, 27600); }

private:
	void BuildTracks(float Density);
	void BuildBlasts();
	FMCPose CalmExact(double T) const;
	static constexpr double CalmFrom = -12, CalmRate = 120;
	TArray<FMCPose> CalmTable;      // HeroCalm sampled at 120 Hz: the bake asks for it millions of times
	MCMath::FSpline Path;
	TArray<FMCActorDef> ActorDefs; TArray<FMCTrack> TrackList; TArray<FMCBlast> BlastList; double MaxDur = 0;
};
