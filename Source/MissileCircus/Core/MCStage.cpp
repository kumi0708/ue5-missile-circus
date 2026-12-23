#include "Core/MCStage.h"
#include "Atmosphere/MCLook.h"
#include "CineCameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Geometry/MCCraft.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace MCMath;
DEFINE_LOG_CATEGORY_STATIC(LogMCStage, Log, All);

AMCStage::AMCStage()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); SetRootComponent(Root);
	Air = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Air")); Air->SetupAttachment(Root);
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun")); Sun->SetupAttachment(Root); Sun->SetMobility(EComponentMobility::Movable); Sun->bAtmosphereSunLight = true; Sun->LightSourceAngle = .6f; Sun->DynamicShadowDistanceMovableLight = 60000;
	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky")); Sky->SetupAttachment(Root); Sky->SetMobility(EComponentMobility::Movable); Sky->bRealTimeCapture = true; Sky->bLowerHemisphereIsBlack = true; Sky->LowerHemisphereColor = FLinearColor(.5f, .52f, .56f);
	Camera = CreateDefaultSubobject<UCineCameraComponent>(TEXT("Camera")); Camera->SetupAttachment(Root);
	for (int32 i = 0; i < 4; i++) { UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Lamp%d"), i)); L->SetupAttachment(Root); L->SetMobility(EComponentMobility::Movable); L->SetCastShadows(false); L->bUseInverseSquaredFalloff = true; L->SetIntensity(0); Lamps.Add(L); }
}
void AMCStage::EndPlay(const EEndPlayReason::Type R) { FMCRenderer::Stop(); Super::EndPlay(R); }

static UStaticMesh* LoadCraft(const TCHAR* Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/MissileCircus/Generated/Meshes/SM_%s.SM_%s"), Name, Name)); }

UStaticMeshComponent* AMCStage::AddMesh(const TCHAR* Name, float Livery, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Mids)
{
	UStaticMesh* M = LoadCraft(Name); if (!M) return nullptr;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->SetupAttachment(GetRootComponent()); C->BoundsScale = 1.1f; C->RegisterComponent();
	for (int32 i = 0; i < M->GetStaticMaterials().Num(); i++) { UMaterialInstanceDynamic* D = C->CreateDynamicMaterialInstance(i); D->SetScalarParameterValue(TEXT("Livery"), Livery); Mids.Add(D); Keep.Add(D); }
	Keep.Add(C); return C;
}

bool AMCStage::Setup(const FMCSettings& S)
{
	Show = MakeUnique<FMCShow>(); Show->Build(FMCSettings::Density(S.Quality)); Director = MakeUnique<FMCDirector>(*Show);
	for (const FMCActorDef& D : Show->Actors())
	{
		FCraft C; C.Def = D; const TCHAR* Names[] = { TEXT("HeroBody"), TEXT("Escort"), TEXT("Heavy"), TEXT("Drone") }; const int32 K = int32(D.Kind);
		C.Parts.Add(AddMesh(Names[K], K, C.Mids)); if (D.Kind == EMCCraft::Hero) { C.Parts.Add(AddMesh(TEXT("HeroWing"), 0, C.Mids)); C.Parts.Add(AddMesh(TEXT("HeroWing"), 0, C.Mids)); }
		for (UStaticMeshComponent* P : C.Parts) if (!P) { UE_LOG(LogMCStage, Error, TEXT("Missing craft mesh; run Scripts/generate.ps1")); return false; }
		Craft.Add(MoveTemp(C));
	}
	UStaticMesh* M = LoadCraft(TEXT("Projectile")); if (!M) return false;
	Swarm = NewObject<UInstancedStaticMeshComponent>(this); Swarm->SetMobility(EComponentMobility::Movable); Swarm->SetStaticMesh(M); Swarm->SetCollisionEnabled(ECollisionEnabled::NoCollision); Swarm->SetupAttachment(GetRootComponent()); Swarm->SetCastShadow(false); Swarm->SetHasPerInstancePrevTransforms(true); Swarm->RegisterComponent();
	for (int32 i = 0; i < M->GetStaticMaterials().Num(); i++) { UMaterialInstanceDynamic* D = Swarm->CreateDynamicMaterialInstance(i); D->SetScalarParameterValue(TEXT("Livery"), 4); D->SetScalarParameterValue(TEXT("Thrust"), 1.1f); Keep.Add(D); }
	FMCRenderer::Start(GetWorld()); Bake(S.Quality); S.ApplyEngine(); return true;
}
void AMCStage::Bake(int32 Q)
{
	const double T0 = FPlatformTime::Seconds(); if (BakedQuality >= 0) Show->Build(FMCSettings::Density(Q));
	const double T1 = FPlatformTime::Seconds(); const auto Data = Show->BakeStatic(); FMCRenderer::SetStatic(Data); BakedQuality = Q; Counters.TotalTracks = Show->Tracks().Num(); Counters.TotalPuffs = Data->Puffs.Num(); Counters.TotalSparks = Data->Sparks.Num(); Counters.TotalSegments = Data->Trails.Num(); Counters.Blasts = Show->Blasts().Num(); Counters.BakeSeconds = FPlatformTime::Seconds() - T0;
	UE_LOG(LogMCStage, Display, TEXT("Choreography: %d trails, %d puffs, %d sparks, %d light segments, %d bursts, baked in %.2f s (bake alone %.2f)"), Counters.TotalTracks, Counters.TotalPuffs, Counters.TotalSparks, Counters.TotalSegments, Counters.Blasts, Counters.BakeSeconds, FPlatformTime::Seconds() - T1);
}
void AMCStage::ApplySettings(const FMCSettings& S) { if (S.Quality != BakedQuality) Bake(S.Quality); S.ApplyEngine(); }

static FTransform ToUE(const FMCPose& P) { return FTransform(P.Q, P.P * 100); }

void AMCStage::PlaceCraft(double W, double)
{
	Counters.Craft = 0;
	for (FCraft& C : Craft)
	{
		const bool bOn = bCraft && Show->ActorAlive(C.Def, W); for (UStaticMeshComponent* P : C.Parts) P->SetVisibility(bOn); if (!bOn) continue;
		Counters.Craft++; C.Last = Show->Actor(C.Def, W); const bool bHero = C.Def.Kind == EMCCraft::Hero; C.Parts[0]->SetWorldTransform(ToUE(C.Last));
		if (bHero)
		{
			// 0 = spread (swept forward), 1 rad back = swept
			const double A = (1 - Show->WingSpread(W)) * 1.18; const FVector H = MCCraft::HeroHinge();
			for (int32 s = 0; s < 2; s++) { const double Sg = s ? -1 : 1; FTransform X(FQuat(FVector::UpVector, A * Sg), H * FVector(1, Sg, 1) * 100, FVector(1, Sg, 1)); C.Parts[1 + s]->SetWorldTransform(X * ToUE(C.Last)); }
		}
		const float Th = bHero ? Show->Thrust(W) : C.Def.Kind == EMCCraft::Heavy ? .6f : .85f; for (UMaterialInstanceDynamic* M : C.Mids) { M->SetScalarParameterValue(TEXT("Thrust"), Th); M->SetScalarParameterValue(TEXT("DemoTime"), W); }
	}
}

void AMCStage::PlaceTracks(double W, double PrevW, const FVector& Cam, const FMCSettings& S, TArray<FMCGlow>& Flares, const FVector& Origin)
{
	TArray<int32> Alive; Show->AliveTracks(W, Alive); Counters.AliveTracks = Alive.Num(); const int32 Max = FMCSettings::MaxCraft(S.Quality);
	TArray<FTransform> Now, Prev; const FTransform Hidden(FQuat::Identity, Cam * 100 - FVector(0, 0, 500000), FVector(.001)); int32 Shown = 0;
	auto Glow = [&](const FVector& A, const FVector& B, float Wd, const FVector3f& C, float Kind) { Flares.Add({ FVector3f(A - Origin), Wd, FVector3f(B - Origin), 0, C, Kind }); };
	for (int32 Id : Alive)
	{
		if (Shown >= Max) break;
		const FMCTrack& K = Show->Tracks()[Id]; const FMCPose P = Show->TrackPose(K, W); const double D = FVector::Dist(P.P, Cam); Shown++;
		if (bCraft && D < 2600 && K.Chapter < 5) { Now.Add(ToUE(P)); Prev.Add(ToUE(Show->TrackPose(K, FMath::Clamp(PrevW, K.T0, K.End())))); }
		const FVector Tail = P.P - P.X() * 1.95; const float Fl = 1 + .18f * FMath::Sin(W * 63 + K.Phase * 9); const float Fade = Smooth(0, .15, W - K.T0) * (1 - Smooth(K.Dur - .25, K.Dur, W - K.T0)) * (.06 + .94 * Smooth(12, 60, D));
		Glow(Tail, Tail - P.X() * 5.5 * Fl, .30f, K.Light * 60 * Fade, 1); if (D < 6000) Glow(Tail, Tail, 1.5f, K.Light * 7.f * Fade, 2);
	}
	Counters.ShownTracks = Shown; while (Now.Num() % 64 || !Now.Num()) { Now.Add(Hidden); Prev.Add(Hidden); }
	if (Now.Num() > Swarm->GetInstanceCount()) { TArray<FTransform> Add; Add.Init(Hidden, Now.Num() - Swarm->GetInstanceCount()); Swarm->AddInstances(Add, false, true); }
	while (Now.Num() < Swarm->GetInstanceCount()) { Now.Add(Hidden); Prev.Add(Hidden); }
	Swarm->BatchUpdateInstancesTransforms(0, Now, Prev, true, true, false);

	// Engine flames of the crewed craft, with shock diamonds
	for (const FCraft& C : Craft)
	{
		if (!bCraft || !Show->ActorAlive(C.Def, W)) continue; const FMCPose& P = C.Last; const bool bHero = C.Def.Kind == EMCCraft::Hero;
		TArray<FVector, TInlineAllocator<6>> N; double R = .5, Th = .8, X = -9.5;
		if (bHero) { N = { FVector(-9.6, 1.04, .01), FVector(-9.6, -1.04, .01) }; R = .50; Th = Show->Thrust(W); } else if (C.Def.Kind == EMCCraft::Escort) { N = { FVector(-6.3, 0, .02) }; R = .38; Th = .85 + .4 * Window(110, 150, 2, W); }
		else if (C.Def.Kind == EMCCraft::Drone) { N = { FVector(-2.7, 0, .02) }; R = .20; Th = .7; } else { for (int32 s = -1; s <= 1; s += 2) for (int32 e = 0; e < 3; e++) N.Add(FVector(-40 + e * 1.5, s * (13 + e * 7.5), 1.6 - e * .2)); R = 1.4; Th = .45; }
		for (const FVector& L : N)
		{
			const FVector A = P.At(L); const float J = 1 + .05f * FMath::Sin(W * 71 + L.Y * 3); const double Len = R * (4 + 15 * Th * Th) * J; const FVector3f Hot(1.f, .60f, .30f), Cold(.42f, .52f, 1.f); const FVector3f Col = FMath::Lerp(Hot, Cold, float(FMath::Clamp(Th - .75, 0., .6)));
			Glow(A, A - P.X() * Len, R * .92f, Col * float(5 + 26 * Th * Th), 1); Glow(A, A - P.X() * Len * .55, R * .45f, FVector3f(1, .92f, .82f) * float(30 * Th * Th), 1);
			if (Th > .9) for (int32 k = 0; k < 6; k++) Glow(A - P.X() * (R * (1.4 + k * 1.9)), A - P.X() * (R * (1.9 + k * 1.9)), R * (.40f - .045f * k), FVector3f(1, .80f, .62f) * float(26 * (Th - .8) * FMath::Exp(-.35 * k)), 2);
			Glow(A, A, R * 3.2f, Col * float(1.2 * Th * Th), 2);
		}
	}
}

void AMCStage::AddWire(TArray<FMCGlow>& Flares, const FVector& Origin, double W) const
{
	auto Edges = [](const FMCMesh& M, TArray<TPair<FVector3f, FVector3f>>& Out) { TSet<TPair<FIntVector, FIntVector>> Seen; auto K = [](const FVector3f& P) { return FIntVector(P.X * 1000, P.Y * 1000, P.Z * 1000); }; for (int32 t = 0; t < M.I.Num(); t += 3) for (int32 k = 0; k < 3; k++) { const FVector3f A = M.V[M.I[t + k]].P, B = M.V[M.I[t + (k + 1) % 3]].P; const FIntVector a = K(A), b = K(B); const bool bLess = a.X != b.X ? a.X < b.X : a.Y != b.Y ? a.Y < b.Y : a.Z < b.Z; const TPair<FIntVector, FIntVector> E(bLess ? a : b, bLess ? b : a); if (!Seen.Contains(E)) { Seen.Add(E); Out.Add({ A, B }); } } };
	if (!WireBody.Num()) { Edges(MCCraft::All()[0].Make(1), WireBody); Edges(MCCraft::All()[1].Make(1), WireWing); }
	const FMCPose H = Show->Hero(W); const FVector3f C(.25f, .75f, 1.f); auto Line = [&](const FVector& A, const FVector& B) { Flares.Add({ FVector3f(H.At(A) - Origin), .004f, FVector3f(H.At(B) - Origin), 0, C * 3.f, 3 }); };
	for (const auto& E : WireBody) Line(FVector(E.Key), FVector(E.Value));
	const double A = (1 - Show->WingSpread(W)) * 1.18; for (int32 s = 0; s < 2; s++) { const double Sg = s ? -1 : 1; const FTransform X(FQuat(FVector::UpVector, A * Sg), MCCraft::HeroHinge() * FVector(1, Sg, 1), FVector(1, Sg, 1)); for (const auto& E : WireWing) Line(X.TransformPosition(FVector(E.Key)), X.TransformPosition(FVector(E.Value))); }
}

void AMCStage::Evaluate(double T, const FMCCamera& Cam, const FMCSettings& S, bool bPlaying, bool bCut, bool bFilm, float ExpOff)
{
	const double W = FDemoClock::World(T), PrevW = bCut || !bPlaying ? W : LastW; LastW = W;
	const FMCLook L = FMCLook::At(T); FMCFrame F; F.Time = W; F.bCut = bCut || bLastCel != S.bCel; bLastCel = S.bCel; F.CameraPos = Cam.P; F.Quality = FMCSettings::Preset(S.Quality); FMCLook::Apply(T, F); F.FlareOrigin = Cam.P;
	PlaceCraft(W, PrevW); PlaceTracks(W, PrevW, Cam.P, S, F.Flares, F.FlareOrigin); if (bWire) AddWire(F.Flares, F.FlareOrigin, W);
	if (bPaths) for (int32 i = 0; i < Show->Tracks().Num(); i++)
	{
		const FMCTrack& K = Show->Tracks()[i]; if (W < K.T0 - .2 || W > K.End() + 1.5 || (i % 3 && i != HighlightTrack)) continue; static const FVector3f Cat[4] = { FVector3f(.95f), FVector3f(1, .5f, .1f), FVector3f(.2f, .6f, 1), FVector3f(1, .25f, .4f) };
		FVector P = Show->TrackPos(K, K.T0); const int32 N = 36; for (int32 k = 1; k <= N; k++) { const FVector Q = Show->TrackPos(K, K.T0 + K.Dur * k / N); if (K.Curve != EMCCurve::Ribbon || k % 4 < 2) F.Flares.Add({ FVector3f(P - Cam.P), i == HighlightTrack ? .8f : .12f, FVector3f(Q - Cam.P), 0, Cat[int32(K.Curve)] * (i == HighlightTrack ? 9.f : 2.2f), 3 }); P = Q; }
	}

	// Bursts: flash, light on smoke and craft, refraction shell
	const float Flash = S.bReduceFlash ? .25f : 1.f; struct FLit { double I; const FMCBlast* B; double Age; }; TArray<FLit> Lit;
	for (const FMCBlast& B : Show->Blasts())
	{
		if (B.T > W) break; const double Age = W - B.T; if (Age > 2.6) continue; const double Env = Smooth(0, .03, Age) * (.9 * FMath::Exp(-Age * 7) + .32 * FMath::Exp(-Age * 1.7)); const double I = Env * B.Scale * B.Scale * (B.Kind == 2 ? .6 : 1);
		Lit.Add({ I / (1 + FVector::DistSquared(B.P, Cam.P) / 1.5e6), &B, Age }); const FVector O = B.P - Cam.P;
		if (Age < .5) { const float A = float(FMath::Exp(-Age * 14)) * Flash; F.Flares.Add({ FVector3f(O), float(B.Scale * (9 + 24 * Age)), FVector3f(O), 0, FVector3f(1, .78f, .50f) * 46.f * A, 2 }); F.Flares.Add({ FVector3f(O), float(B.Scale * 34), FVector3f(O), 0, FVector3f(1, .52f, .22f) * 3.2f * A, 2 }); }
	}
	Lit.Sort([](const FLit& A, const FLit& B) { return A.I > B.I; }); int32 Sh = 0;
	for (int32 i = 0; i < 8; i++) if (i < Lit.Num()) { F.LightPos[i] = FVector4f(FVector3f(Lit[i].B->P), 0); const float K = float(Lit[i].I * 26000) * (S.bReduceFlash ? .4f : 1.f); F.LightColor[i] = FVector4f(K, K * .52f, K * .20f, 0); }
	for (const FLit& X : Lit) if (Sh < 4 && X.B->Kind > 0 && X.Age < 1.1) { F.ShockPos[Sh] = FVector4f(FVector3f(X.B->P), float(10 + 300 * X.Age * (1 - .32 * X.Age))); F.ShockParam[Sh++] = FVector4f(float(FMath::Square(1 - X.Age / 1.1) * .8), 0, 0, 0); }
	for (int32 i = 0; i < Lamps.Num(); i++) { const bool bOn = i < Lit.Num() && Lit[i].I > .003; Lamps[i]->SetVisibility(bOn); if (bOn) { Lamps[i]->SetWorldLocation(Lit[i].B->P * 100); Lamps[i]->SetAttenuationRadius(40000); Lamps[i]->SetLightColor(FLinearColor(1, .56f, .26f)); Lamps[i]->SetIntensityUnits(ELightUnits::Unitless); 
		// Unitless is 1/625 candela. Cap what reaches the hero at about the strength of the sun, so a close burst colours the hull instead of erasing it.
		const double Reach = FMath::Max(FVector::DistSquared(Lit[i].B->P, Show->Hero(W).P), 400.0), Cd = FMath::Min(Lit[i].I * 9.0e4, 11.0 * Reach / (1 + i)); Lamps[i]->SetIntensity(float(Cd * 625) * (S.bReduceFlash ? .4f : 1.f)); } }

	// Sun, sky and camera
	const FVector SunV = L.SunVector(); F.SunDirection = SunV; Sun->SetWorldRotation((-SunV).Rotation()); Sun->SetIntensity(L.SunLux); Sun->SetLightColor(L.SunTint); Sky->SetIntensity(1.15f); Sky->SetWorldLocation(Cam.P * 100);
	Camera->SetWorldLocationAndRotation(Cam.P * 100, Cam.Q); FCameraFilmbackSettings FB = Camera->Filmback; FB.SensorWidth = 36; FB.SensorHeight = 20.25f; Camera->SetFilmback(FB); Camera->LensSettings.MinFocalLength = 4; Camera->LensSettings.MaxFocalLength = 1000; Camera->bConstrainAspectRatio = false; Camera->SetFieldOfView(Cam.Fov); Camera->SetCustomNearClippingPlane(20);
	// Smoke and clouds write no depth, so a shallow focus is only safe when the subject fills the picture.
	const float Dof = S.Dof * (1 - Smooth(18, 40, Cam.Focus)); Camera->SetCurrentAperture(FMath::Lerp(22.f, 2.8f, Dof)); FCameraFocusSettings Fo = Camera->FocusSettings; Fo.FocusMethod = Dof > .01f && bFilm && !S.bCel ? ECameraFocusMethod::Manual : ECameraFocusMethod::DoNotOverride; Fo.ManualFocusDistance = FMath::Clamp(Cam.Focus, 4., 3000.) * 100; Camera->SetFocusSettings(Fo);
	FPostProcessSettings& P = Camera->PostProcessSettings;
	const float Exposure = L.Exposure + ExpOff; P.bOverride_AutoExposureMethod = true; P.AutoExposureMethod = AEM_Manual; P.bOverride_AutoExposureApplyPhysicalCameraExposure = true; P.AutoExposureApplyPhysicalCameraExposure = false; P.bOverride_AutoExposureBias = true; P.AutoExposureBias = Exposure;
	P.bOverride_BloomIntensity = P.bOverride_BloomThreshold = true; P.BloomIntensity = L.Bloom * S.Bloom * (S.bCel ? .45f : 1.f); P.BloomThreshold = -1; P.bOverride_VignetteIntensity = true; P.VignetteIntensity = .38f * S.Vignette; P.bOverride_SceneFringeIntensity = true; P.SceneFringeIntensity = S.bCel ? 0 : S.Chromatic; P.bOverride_FilmGrainIntensity = true; P.FilmGrainIntensity = S.bCel ? 0 : S.Grain * .35f;
	P.bOverride_MotionBlurAmount = P.bOverride_MotionBlurMax = true; P.MotionBlurAmount = S.bMotionBlur && bPlaying && !S.bCel ? .35f : 0.f; P.MotionBlurMax = 2; P.bOverride_ColorContrast = P.bOverride_ColorSaturation = P.bOverride_ColorGainShadows = P.bOverride_ColorGainHighlights = true;
	P.ColorContrast = FVector4(1, 1, 1, S.bCel ? 1.0 : L.Contrast); P.ColorSaturation = FVector4(1, 1, 1, S.bCel ? 1.08 : L.Saturation); P.ColorGainShadows = FVector4(L.Shadows.R, L.Shadows.G, L.Shadows.B, 1); P.ColorGainHighlights = FVector4(L.Highlights.R, L.Highlights.G, L.Highlights.B, 1); P.bOverride_AmbientOcclusionIntensity = P.bOverride_AmbientOcclusionRadius = true; P.AmbientOcclusionIntensity = .6f; P.AmbientOcclusionRadius = 160;

	F.PaperWhite = .82f / FMath::Pow(2.f, Exposure); F.Fisheye = S.Fisheye; F.bCel = S.bCel; F.bSmoke = bSmoke; F.bClouds = bClouds; F.bGlow = bGlow; F.bSea = bSea; F.bOutline = bOutline; F.DebugMode = DebugMode;
	// Smoke shadow box: centred in front of the camera, pulled towards the hero when it is in reach.
	const FVector Fw = Cam.Q.GetForwardVector(), Hero = Show->Hero(W).P; const double HD = FVector::Dist(Hero, Cam.P); F.ShadowExtent = FMath::Clamp(HD * 1.6, 420.0, 1700.0); F.ShadowCenter = Cam.P + Fw * F.ShadowExtent * .75; F.ShadowDepth = F.ShadowExtent * 1.7f;
	FMCRenderer::SetFrame(MoveTemp(F));
}
