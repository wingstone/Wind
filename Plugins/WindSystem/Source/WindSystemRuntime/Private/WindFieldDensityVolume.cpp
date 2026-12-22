// Copyright TADemo. All Rights Reserved.

#include "WindFieldDensityVolume.h"
#include "WindFieldDensityVolumeComponent.h"

AWindFieldDensityVolume::AWindFieldDensityVolume()
{
	DensityVolume = CreateDefaultSubobject<UWindFieldDensityVolumeComponent>(TEXT("DensityVolume"));
	SetRootComponent(DensityVolume);
}
