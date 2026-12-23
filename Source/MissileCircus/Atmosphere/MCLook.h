#pragma once
#include "CoreMinimal.h"
#include "MCRender.h"

/** Light, sky and grade at one moment of the film. */
struct FMCLook
{
	double SunElevation, SunAzimuth, SunLux, Exposure, Contrast, Saturation, Bloom, Haze; FLinearColor SunTint, Shadows, Highlights;
	static FMCLook At(double T);
	/** Fills the environment part of a render frame. */
	static void Apply(double T, FMCFrame& F);
	FVector SunVector() const;      // towards the sun
};
