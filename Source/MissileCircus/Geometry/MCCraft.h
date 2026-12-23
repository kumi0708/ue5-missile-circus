#pragma once
#include "Geometry/MCMesh.h"

/** The five original craft. Lod 0 is for close-ups, 1 for mid distance, 2 for swarms. */
namespace MCCraft
{
struct FEntry { const TCHAR* Name; TFunction<FMCMesh(int32 Lod)> Make; int32 Livery; int32 Lods; };
MISSILECIRCUS_API const TArray<FEntry>& All();
/** Wing hinge of the hero in metres (right side; mirror Y for the left). */
inline FVector HeroHinge() { return FVector(-1.9, 1.55, .12); }
}
