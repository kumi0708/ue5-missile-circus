#pragma once
#include "CoreMinimal.h"

/** One requested picture. Read from the command line or from a capture plan. */
struct FMCShotRequest
{
	FString Name, File, Camera = TEXT("director"); double Time = 0, Fov = 60; FVector Rel = FVector::ZeroVector, Aim = FVector::ZeroVector; bool bCel = false, bUI = false; int32 Quality = -1, Debug = 0, Warm = 70; FString Layers, Mode, Panel; bool bWire = false, bPaths = false;
	static bool LoadPlan(const FString& File, const FString& OutDir, TArray<FMCShotRequest>& Out);
};

/** Saves viewport pictures as PNG (plus JSON metadata) and reports whether the file really exists. */
class FMCCapture
{
public:
	~FMCCapture();
	using FDone = TFunction<void(bool bOk, const FString& File)>;
	bool Request(const FString& File, bool bUI, const FString& MetaJson, FDone Done);
	bool IsBusy() const { return bBusy; }
	/** Mean and spread of the last picture in 0..1; a flat black or single-colour picture is a failed render. */
	double Mean = 0, Spread = 0, Magenta = 0; FIntPoint Size = FIntPoint::ZeroValue;
private:
	void OnShot(int32 W, int32 H, const TArray<FColor>& Pixels);
	FDelegateHandle Handle; bool bBusy = false; FString Path, Meta; FDone Callback;
};
