// Copyright TADemo. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Fluid2DDensityVolume.generated.h"

class UFluid2DDensityVolumeComponent;

UCLASS()
class FLUID2DSYSTEMRUNTIME_API AFluid2DDensityVolume : public AActor
{
	GENERATED_BODY()

public:
	AFluid2DDensityVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid2D")
	TObjectPtr<UFluid2DDensityVolumeComponent> DensityVolume;
};
