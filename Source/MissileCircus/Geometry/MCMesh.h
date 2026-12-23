#pragma once
#include "CoreMinimal.h"

/** Material slots shared by every craft. */
enum class EMCSlot : uint8 { Hull, Mech, Glass, Glow, Num };

/** Part ids drive the hull shader (panel layout and livery). */
enum class EMCPart : uint8 { Body = 0, Wing = 1, Tail = 2, Intake = 3, Nozzle = 4, Cockpit = 5, Detail = 6, Pod = 7 };

/** Triangle soup builder. Metres, X forward, Y right, Z up, clockwise front faces as Unreal expects. */
class MISSILECIRCUS_API FMCMesh
{
public:
	struct FVert { FVector3f P, N, T; FVector2f UV0, UV1; FVector3f Mask; };      // Mask: part id / 8, occlusion, edge
	TArray<FVert> V; TArray<uint32> I; TArray<uint8> Slot;                          // Slot is per triangle

	/** One fuselage-like cross section: a superellipse with separate upper and lower heights. */
	struct FRing { double X, Y, Z, W, Up, Down, N; };

	void Begin(EMCSlot S, EMCPart P) { CurSlot = S; CurPart = P; }
	int32 Add(const FVector& P, const FVector2f& UV0, const FVector2f& UV1);
	void Tri(int32 A, int32 B, int32 C);
	/** Rows x Cols grid of points. Flip reverses the facing. */
	void Grid(int32 Rows, int32 Cols, TFunctionRef<void(int32, int32, FVector&, FVector2f&, FVector2f&)> F, bool bFlip = false);
	void Loft(const TArray<FRing>& Keys, int32 Steps, int32 Segs, bool bCapStart, bool bCapEnd, bool bInside = false);
	/** Aerofoil surface between stations. Lead and Trail are points on the leading and trailing edge. */
	struct FStation { FVector Lead, Trail; double Thick; };
	void Wing(const TArray<FStation>& S, int32 SpanSteps, int32 Chord, const FVector& Up, bool bCapRoot = true);
	/** Surface of revolution around X. Profile holds (x, radius); Facets modulates the radius for petals. */
	void Lathe(const FVector& C, const TArray<FVector2D>& Profile, int32 Segs, double Petal = 0, bool bInside = false);
	void Tube(const TArray<FVector>& Path, double R0, double R1, int32 Segs);
	void Ellipsoid(const FVector& C, const FVector& R, int32 Segs, double ZMin = -1);
	void Box(const FVector& C, const FVector& H, double Bevel, const FQuat& Q = FQuat::Identity);

	void Append(const FMCMesh& M, const FTransform& X, bool bMirrorY = false);
	/** Welded, crease-aware normals; then tangents from UV0. */
	void Finish(double CreaseDeg = 38, bool bOcclusion = true);
	bool Validate(FString& Why) const;
	FBox Bounds() const { FBox B(ForceInit); for (const FVert& X : V) B += FVector(X.P); return B; }
	int32 Triangles() const { return I.Num() / 3; }

private:
	void BakeOcclusion();
	EMCSlot CurSlot = EMCSlot::Hull; EMCPart CurPart = EMCPart::Body;
};
