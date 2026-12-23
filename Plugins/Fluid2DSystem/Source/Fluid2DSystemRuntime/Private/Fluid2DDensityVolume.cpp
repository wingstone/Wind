// Copyright TADemo. All Rights Reserved.

#include "Fluid2DDensityVolume.h"
#include "Fluid2DDensityVolumeComponent.h"

AFluid2DDensityVolume::AFluid2DDensityVolume()
{
	DensityVolume = CreateDefaultSubobject<UFluid2DDensityVolumeComponent>(TEXT("DensityVolume"));
	SetRootComponent(DensityVolume);
}
