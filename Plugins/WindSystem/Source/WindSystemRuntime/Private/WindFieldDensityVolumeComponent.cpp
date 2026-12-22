// Copyright TADemo. All Rights Reserved.

#include "WindFieldDensityVolumeComponent.h"
#include "WindSubsystem.h"
#include "Engine/World.h"

UWindFieldDensityVolumeComponent::UWindFieldDensityVolumeComponent()
{
	InitBoxExtent(FVector(500, 500, 200));
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UWindFieldDensityVolumeComponent::OnRegister()
{
	Super::OnRegister();
	if (UWindSubsystem* Wind = UWorld::GetSubsystem<UWindSubsystem>(GetWorld()))
	{
		Wind->DensityVolumes.AddUnique(this);
	}
}

void UWindFieldDensityVolumeComponent::OnUnregister()
{
	if (UWindSubsystem* Wind = UWorld::GetSubsystem<UWindSubsystem>(GetWorld()))
	{
		Wind->DensityVolumes.Remove(this);
	}
	Super::OnUnregister();
}
