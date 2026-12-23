#pragma once
#include "Camera/MCDirector.h"
#include "Core/DemoClock.h"
#include "Core/MCSettings.h"
#include "GameFramework/Actor.h"
#include "MCStage.generated.h"

class UInstancedStaticMeshComponent; class UStaticMeshComponent; class UMaterialInstanceDynamic; class UCineCameraComponent; class UDirectionalLightComponent; class USkyLightComponent; class USkyAtmosphereComponent; class UPointLightComponent;

struct FMCStageStats { int32 AliveTracks = 0, ShownTracks = 0, Craft = 0, TotalTracks = 0, TotalPuffs = 0, TotalSparks = 0, TotalSegments = 0, Blasts = 0; double BakeSeconds = 0; };

/** Places everything visible for a given time. It holds no simulation state: the same time always gives the same world. */
UCLASS()
class AMCStage : public AActor
{
	GENERATED_BODY()
public:
	AMCStage();
	virtual void EndPlay(const EEndPlayReason::Type R) override;

	/** Loads assets, bakes the choreography and starts the renderer. */
	bool Setup(const FMCSettings& S);
	void ApplySettings(const FMCSettings& S);
	/** Film time T, camera in metres. bCut drops temporal history. */
	void Evaluate(double T, const FMCCamera& Cam, const FMCSettings& S, bool bPlaying, bool bCut, bool bFilmCamera, float ExposureOffset);

	const FMCShow& GetShow() const { return *Show; }
	const FMCDirector& GetDirector() const { return *Director; }
	const FMCStageStats& Stats() const { return Counters; }

	int32 DebugMode = 0; bool bSmoke = true, bClouds = true, bGlow = true, bSea = true, bCraft = true, bOutline = true, bWire = false, bPaths = false; int32 HighlightTrack = -1;

private:
	struct FCraft { FMCActorDef Def; TArray<TObjectPtr<UStaticMeshComponent>> Parts; TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids; FMCPose Last; };
	UStaticMeshComponent* AddMesh(const TCHAR* Name, float Livery, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Mids);
	void Bake(int32 Quality);
	void PlaceCraft(double W, double PrevW);
	void PlaceTracks(double W, double PrevW, const FVector& Cam, const FMCSettings& S, TArray<FMCGlow>& Flares, const FVector& Origin);
	void AddWire(TArray<FMCGlow>& Flares, const FVector& Origin, double W) const;

	TUniquePtr<FMCShow> Show; TUniquePtr<FMCDirector> Director; TArray<FCraft> Craft; FMCStageStats Counters; int32 BakedQuality = -1; double LastW = 0; bool bLastCel = false;
	mutable TArray<TPair<FVector3f, FVector3f>> WireBody, WireWing;
	UPROPERTY() TObjectPtr<UCineCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY() TObjectPtr<USkyAtmosphereComponent> Air;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Swarm;
	UPROPERTY() TArray<TObjectPtr<UObject>> Keep;
};
