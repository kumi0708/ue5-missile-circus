#pragma once
#include "CoreMinimal.h"
class FJsonObject;

/** What this program is and where it was built. The build part is baked in by Scripts/build.ps1; nothing here is guessed at run time. */
namespace MCBuildInfo
{
	struct FRow { FString Key, Value; };
	/** Version line for the overlay, e.g. "MISSILE CIRCUS 1.0.0 | UE 5.9.0 | abc1234". */
	FString Short();
	FString Overlay2(bool bEnglish, int32 Quality);     // GPU / RHI line
	TArray<FRow> Build(bool bEn); TArray<FRow> Runtime(bool bEn, FIntPoint Internal); TArray<FRow> Architecture(bool bEn);
	FString Version(); FString Gpu(); FString Cpu(); FString Rhi(); FString WindowsVersion();
	TSharedRef<FJsonObject> ToJson(FIntPoint Internal);
}
