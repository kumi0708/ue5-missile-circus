#pragma once
#include "CoreMinimal.h"
#include "MCRender.h"

enum class EMCQuality : uint8 { Low, Medium, High, Ultra };

/** User choices. Stored as JSON in the app's own Saved folder and nowhere else. */
struct FMCSettings
{
	int32 Quality = 2; bool bAutoQuality = false; bool bCel = false, bEnglish = false, bVSync = true, bFullscreen = false; int32 FpsLimit = 0;
	bool bShake = true, bReduceFlash = false, bMotionBlur = true, bHorizonLock = true, bInvertY = false, bLoop = false, bKeepPlayingOnJump = true, bSpatial = true, bAutoHide = true;
	float MouseSpeed = 1, MoveSpeed = 1, Bloom = 1, Grain = .35f, Vignette = 1, Chromatic = .35f, Fisheye = 0, Dof = 1, Master = .85f, Music = .8f, Sfx = .8f, Ambient = .6f;
	bool bSeenIntro = false;
	void Load(); bool Save() const; static FString Dir();

	static FMCQuality Preset(int32 Q); static float Density(int32 Q); static int32 MaxCraft(int32 Q);
	void ApplyEngine() const;       // console variables, vsync, frame limit
};
