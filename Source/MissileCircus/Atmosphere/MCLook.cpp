#include "Atmosphere/MCLook.h"
#include "Choreography/MCShow.h"
#include "Core/MCMath.h"

using namespace MCMath;

FMCLook FMCLook::At(double T)
{
	using K = TKeys<double>; using C = TKeys<FLinearColor>;
	static const K Elev{ { 0, 8 }, { 18, 10 }, { 30, 19 }, { 48, 17 }, { 60, 8.5 }, { 76, 9 }, { 90, 20 }, { 108, 19 }, { 130, 13 }, { 150, 6 }, { 180, 2 } };
	static const K Azim{ { 0, -28 }, { 20, -34 }, { 50, -30 }, { 60, -16 }, { 78, -20 }, { 90, -48 }, { 110, -52 }, { 150, -38 }, { 180, -30 } };
	static const K Lux{ { 0, 10 }, { 180, 10 } };
	static const K Expo{ { 0, .35 }, { 20, .15 }, { 34, -.25 }, { 50, -.3 }, { 60, -.4 }, { 78, -.35 }, { 88, -.2 }, { 110, -.1 }, { 130, .1 }, { 150, .55 }, { 180, .6 } };
	static const K Cont{ { 0, 1.06 }, { 60, 1.10 }, { 90, 1.04 }, { 150, 1.10 }, { 180, 1.10 } };
	static const K Satu{ { 0, 1.10 }, { 40, 1.06 }, { 60, 1.14 }, { 90, 1.06 }, { 150, 1.12 }, { 180, 1.10 } };
	static const K Blm{ { 0, .55 }, { 60, .65 }, { 90, .5 }, { 150, .8 }, { 180, .9 } };
	static const C Sh{ { 0, FLinearColor(.97f, .99f, 1.05f) }, { 60, FLinearColor(1.02f, .99f, .99f) }, { 90, FLinearColor(.97f, 1.f, 1.05f) }, { 150, FLinearColor(.95f, .99f, 1.08f) } };
	static const C Hi{ { 0, FLinearColor(1.05f, 1.f, .94f) }, { 60, FLinearColor(1.06f, .99f, .92f) }, { 90, FLinearColor(1.02f, 1.f, .98f) }, { 150, FLinearColor(1.03f, 1.f, .97f) } };
	return { Elev.At(T), Azim.At(T), Lux.At(T), Expo.At(T), Cont.At(T), Satu.At(T), Blm.At(T), 1, FLinearColor::White, Sh.At(T), Hi.At(T) };
}
FVector FMCLook::SunVector() const { return FRotator(SunElevation, SunAzimuth, 0).Vector(); }

void FMCLook::Apply(double T, FMCFrame& F)
{
	using K = TKeys<double>;
	static const K Cover{ { 0, .30 }, { 24, .20 }, { 44, .22 }, { 58, .30 }, { 70, .16 }, { 78, .12 }, { 90, .14 }, { 120, .22 }, { 180, .26 } };
	static const K Cirrus{ { 0, 1.1 }, { 30, .8 }, { 60, .5 }, { 90, .9 }, { 116, .8 }, { 126, 0 } };
	static const K Stars{ { 0, 0 }, { 126, 0 }, { 146, .55 }, { 160, 1 } };
	F.CloudCover = Cover.At(T); F.Cirrus = Cirrus.At(T); F.Stars = Stars.At(T);
	F.CloudBase = 1100; F.CloudTop = 4200; F.CloudDensity = .050f; F.CloudWind = FVector3f(T * 6, T * 2.5, T * .8);
	// Authored cumulus towers: framing in the prelude, the corridor walls in Breakthrough, a landmark in Counterpoint.
	F.Towers[0] = FVector4f(7200, -2600, 1500, .55f); F.Towers[1] = FVector4f(12300, 2500, 1300, .62f); F.Towers[2] = FVector4f(14300, -2300, 1300, .60f); F.Towers[3] = FVector4f(23800, 2900, 1900, .55f);
	F.FireGain = 7.5;
	F.InfCenter = FMCShow::InfinityCenter(); F.InfRadius = 640;
	F.InfReveal = Smooth(150.2, 157, T); F.InfCollapse = Smooth(173.4, 178.2, T); F.InfMorph = Smooth(156.6, 161, T) + Smooth(163.6, 168, T) + Smooth(170.2, 173.6, T);
	F.InfGain = .30f * Smooth(149.8, 153, T) * (1 + 1.6 * Smooth(174.5, 178, T)) * (1 - .55 * Smooth(178.4, 179.8, T));
	// Cel palette follows the light: gold morning, blue noon, ember, indigo.
	using C = TKeys<FVector>;
	static const C Top{ { 0, FVector(.12, .27, .60) }, { 30, FVector(.05, .27, .70) }, { 60, FVector(.17, .16, .40) }, { 90, FVector(.05, .28, .72) }, { 118, FVector(.04, .18, .55) }, { 140, FVector(.015, .035, .17) } };
	static const C Mid{ { 0, FVector(.52, .60, .74) }, { 30, FVector(.27, .60, .92) }, { 60, FVector(.78, .42, .34) }, { 90, FVector(.28, .64, .94) }, { 118, FVector(.18, .48, .86) }, { 140, FVector(.04, .11, .36) } };
	static const C Haze{ { 0, FVector(1, .78, .52) }, { 30, FVector(.80, .92, .97) }, { 60, FVector(1, .66, .36) }, { 90, FVector(.84, .93, .96) }, { 118, FVector(.66, .84, .97) }, { 140, FVector(.32, .48, .80) } };
	F.CelTop = FVector3f(Top.At(T)); F.CelMid = FVector3f(Mid.At(T)); F.CelHaze = FVector3f(Haze.At(T)); F.CelSea = FVector3f(Mid.At(T) * .45);
}
