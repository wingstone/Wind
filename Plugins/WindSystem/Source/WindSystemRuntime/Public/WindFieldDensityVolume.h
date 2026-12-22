// Copyright TADemo. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WindFieldDensityVolume.generated.h"

class UWindFieldDensityVolumeComponent;

UCLASS()
class WINDSYSTEMRUNTIME_API AWindFieldDensityVolume : public AActor
{
	GENERATED_BODY()

public:
	AWindFieldDensityVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Wind")
	TObjectPtr<UWindFieldDensityVolumeComponent> DensityVolume;
};
