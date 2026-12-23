#pragma once
#include "Commandlets/Commandlet.h"
#include "MissileCircusGenerateCommandlet.generated.h"

/** Builds every asset of the project from code. Safe to run repeatedly. -Only=Meshes|Materials|Map limits the work. */
UCLASS()
class UMissileCircusGenerateCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	virtual int32 Main(const FString& Params) override;
};

/** Loads the generated assets and checks what a package needs. Exit code is the number of problems. */
UCLASS()
class UMissileCircusValidateCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	virtual int32 Main(const FString& Params) override;
};
