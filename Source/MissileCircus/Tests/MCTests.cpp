#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Audio/MCSynth.h"
#include "Camera/MCDirector.h"
#include "Core/DemoClock.h"
#include "Core/MCSettings.h"
#include "Diagnostics/MCFrameStats.h"
#include "Geometry/MCCraft.h"

#define MC_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "MissileCircus." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
static const FMCShow& Show() { static TUniquePtr<FMCShow> S; if (!S) { S = MakeUnique<FMCShow>(); S->Build(1); } return *S; }

MC_TEST(FMCClockTest, "Clock")
bool FMCClockTest::RunTest(const FString&)
{
	FDemoClock C; C.bPlaying = true; for (int32 i = 0; i < 600; i++) C.Advance(1 / 60.0); TestTrue(TEXT("ten seconds"), FMath::IsNearlyEqual(C.Time, 10, 1e-6)); C.Rate = .1; C.Advance(.1); TestTrue(TEXT("slow"), FMath::IsNearlyEqual(C.Time, 10.01, 1e-6)); C.bReverse = true; C.Rate = 2; C.Advance(.1); TestTrue(TEXT("reverse"), C.Time < 10); C.Step(FDemoClock::FrameStep); TestFalse(TEXT("a step pauses"), C.bPlaying);
	C.Seek(999); TestEqual(TEXT("clamped"), C.Time, 180.0); double Last = -1; bool bMono = true; for (double T = 0; T <= 180; T += .01) { const double W = FDemoClock::World(T); bMono &= W > Last; Last = W; } TestTrue(TEXT("world time never runs backwards"), bMono); TestTrue(TEXT("world time ends with the film"), FMath::IsNearlyEqual(FDemoClock::World(180), 180, 1e-6));
	for (double T : { 10., 66., 68., 95., 170. }) TestTrue(TEXT("world time inverts"), FMath::IsNearlyEqual(FDemoClock::FilmFromWorld(FDemoClock::World(T)), T, 1e-4)); return true;
}
MC_TEST(FMCDeterminismTest, "Determinism")
bool FMCDeterminismTest::RunTest(const FString&)
{
	FMCShow A, B; A.Build(.5f); B.Build(.5f); for (double T : { 5., 30., 66., 100., 140., 170. }) { TestEqual(TEXT("same seed, same state"), A.StateHash(T), B.StateHash(T)); } const uint32 H = A.StateHash(66); A.StateHash(170); TestEqual(TEXT("no hidden state"), A.StateHash(66), H); TestNotEqual(TEXT("state changes with time"), A.StateHash(66), A.StateHash(67));
	const auto S = A.BakeStatic(), R = B.BakeStatic(); TestEqual(TEXT("puff count"), S->Puffs.Num(), R->Puffs.Num()); TestTrue(TEXT("identical puffs"), S->Puffs.Num() == R->Puffs.Num() && !FMemory::Memcmp(S->Puffs.GetData(), R->Puffs.GetData(), S->Puffs.Num() * sizeof(FMCPuff))); return true;
}
MC_TEST(FMCShowTest, "Choreography")
bool FMCShowTest::RunTest(const FString&)
{
	const FMCShow& S = Show(); const auto& Ch = FMCShow::Chapters(); TestEqual(TEXT("seven chapters"), Ch.Num(), 7); TestEqual(TEXT("ends at 180"), Ch.Last().End, 180.0); for (int32 i = 1; i < Ch.Num(); i++) TestEqual(TEXT("chapters touch"), Ch[i].Start, Ch[i - 1].End);
	int32 Peak = 0, Bad = 0; for (double T = 0; T < 180; T += .5) Peak = FMath::Max(Peak, S.CountAlive(T)); AddInfo(FString::Printf(TEXT("%d trails, at most %d at once"), S.Tracks().Num(), Peak)); { auto In = [&](double A, double B) { int32 N = 0; for (const FMCTrack& K : S.Tracks()) N += K.T0 < B && K.End() > A; return N; }; int32 Best = 0; for (int32 A = 0; A <= 136; A++) if (FMath::Abs(In(A, A + 44) - 632) < FMath::Abs(In(Best, Best + 44) - 632)) Best = A; AddInfo(FString::Printf(TEXT("44 s window closest to 632 trails: %d-%d s with %d (44-88 s: %d)"), Best, Best + 44, In(Best, Best + 44), In(44, 88))); }
	{ FMCShow H; H.Build(FMCSettings::Density(1)); int32 N = 0; for (const FMCTrack& K : H.Tracks()) N += K.T0 < 88 && K.End() > 44; AddInfo(FString::Printf(TEXT("medium quality, 44-88 s: %d trails of %d"), N, H.Tracks().Num())); }
	TestTrue(TEXT("enough trails"), S.Tracks().Num() >= 2500); TestTrue(TEXT("enough at once"), Peak >= 600);
	double MaxStep = 0; for (const FMCTrack& K : S.Tracks()) { FVector P = S.TrackPos(K, K.T0); for (double T = K.T0; T <= K.End(); T += .05) { const FVector Q = S.TrackPos(K, T); if (Q.ContainsNaN()) Bad++; MaxStep = FMath::Max(MaxStep, FVector::Dist(P, Q) / .05); P = Q; } } TestEqual(TEXT("no invalid positions"), Bad, 0); AddInfo(FString::Printf(TEXT("fastest trail %.0f m/s"), MaxStep)); TestTrue(TEXT("no trail teleports"), MaxStep < 6000);
	FQuat Q = S.Hero(0).Q; double MaxTurn = 0, WorstAt = 0; for (double T = 0; T < 180; T += .02) { const FMCPose P = S.Hero(T); { const double Rate = FMath::RadiansToDegrees(P.Q.AngularDistance(Q)) / .02; if (Rate > MaxTurn) { MaxTurn = Rate; WorstAt = T; } } Q = P.Q; if (P.P.Z < 1500) Bad++; } AddInfo(FString::Printf(TEXT("fastest hero turn %.0f deg/s at %.2f s"), MaxTurn, WorstAt)); TestTrue(TEXT("hero turns smoothly"), MaxTurn < 420); TestEqual(TEXT("hero stays up"), Bad, 0); return true;
}
MC_TEST(FMCDirectorTest, "Director")
bool FMCDirectorTest::RunTest(const FString&)
{
	const FMCDirector D(Show()); const auto& L = D.Shots(); TestTrue(TEXT("enough shots"), L.Num() >= 30); for (int32 i = 1; i < L.Num(); i++) TestEqual(TEXT("no gaps"), L[i].T0, L[i - 1].T1); TestEqual(TEXT("starts at 0"), L[0].T0, 0.0); FMCCamera P; int32 Low = 0, Inside = 0; double Worst = 0; int32 WorstShot = -1;
	for (double T = 0; T < 180; T += .05) { const FMCCamera C = D.Eval(T); if (C.P.ContainsNaN() || C.P.Z < 100) Low++; if (FVector::Dist(C.P, Show().Hero(FDemoClock::World(T)).P) < 5.5) Inside++; if (T > 0 && C.Shot == P.Shot) { const double A = FMath::RadiansToDegrees(C.Q.AngularDistance(P.Q)) / .05; if (A > Worst) { Worst = A; WorstShot = C.Shot; } } P = C; }
	AddInfo(FString::Printf(TEXT("%d shots, fastest pan %.0f deg/s in shot %d"), L.Num(), Worst, WorstShot + 1)); TestEqual(TEXT("camera stays above the sea"), Low, 0); TestEqual(TEXT("camera stays outside the hero craft"), Inside, 0); TestTrue(TEXT("no whip inside a shot"), Worst < 260); return true;
}
MC_TEST(FMCMeshTest, "Geometry")
bool FMCMeshTest::RunTest(const FString&)
{
	for (const MCCraft::FEntry& E : MCCraft::All()) { int32 Last = MAX_int32; for (int32 L = 0; L < E.Lods; L++) { const FMCMesh M = E.Make(L); FString Why; TestTrue(*FString::Printf(TEXT("%s LOD%d %s"), E.Name, L, *Why), M.Validate(Why)); TestTrue(TEXT("LODs shrink"), M.Triangles() < Last); Last = M.Triangles(); AddInfo(FString::Printf(TEXT("%s LOD%d %d triangles"), E.Name, L, Last)); } } return true;
}
MC_TEST(FMCAudioTest, "Audio")
bool FMCAudioTest::RunTest(const FString&)
{
	MCSynth::FClips C; MCSynth::RenderClips(C); for (int32 i = 0; i < MCSynth::NumClips; i++) { int32 P = 0; for (int16 V : C.Pcm[i]) P = FMath::Max(P, FMath::Abs(int32(V))); TestTrue(*FString::Printf(TEXT("clip %d has a healthy level"), i), P > 9000 && P < 32700); }
	MCSynth::FScore S; MCSynth::RenderScore(S); TestEqual(TEXT("180 seconds"), S.Frames, 180 * MCSynth::Rate); int32 Quiet = 0, Clip = 0; for (int32 s = 0; s < 178; s++) { double E = 0; for (int32 i = 0; i < MCSynth::Rate * 2; i += 3) { const double V = S.Pcm[s * MCSynth::Rate * 2 + i] / 32768.0; E += V * V; Clip += FMath::Abs(V) > .985; } if (FMath::Sqrt(E * 3 / (MCSynth::Rate * 2)) < .004) Quiet++; } TestEqual(TEXT("no silent second"), Quiet, 0); TestTrue(TEXT("no clipping"), Clip < 50); return true;
}
MC_TEST(FMCStatsTest, "FrameStats")
bool FMCStatsTest::RunTest(const FString&)
{
	TArray<float> A; A.Init(10, 990); for (int32 i = 0; i < 10; i++) A.Add(50); const auto S = FMCFrameStats::Summarise(A); TestTrue(TEXT("average"), FMath::IsNearlyEqual(S.AvgFps, 1000 / 10.4, .01)); TestTrue(TEXT("1% low"), FMath::IsNearlyEqual(S.Low1Fps, 20, .01)); TestEqual(TEXT("p50"), S.P50, 10.0); FMCFrameStats E; TestFalse(TEXT("no value before measuring"), E.HasValue());
	for (int32 Q = 1; Q < 4; Q++) TestTrue(TEXT("presets grow"), FMCSettings::Preset(Q).MaxPuffs > FMCSettings::Preset(Q - 1).MaxPuffs && FMCSettings::Density(Q) > FMCSettings::Density(Q - 1)); return true;
}
#endif
