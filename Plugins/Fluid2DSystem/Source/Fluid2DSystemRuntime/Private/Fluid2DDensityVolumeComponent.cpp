// Copyright TADemo. All Rights Reserved.

#include "Fluid2DDensityVolumeComponent.h"
#include "Fluid2DSubsystem.h"
#include "Engine/World.h"

UFluid2DDensityVolumeComponent::UFluid2DDensityVolumeComponent()
{
	InitBoxExtent(FVector(500, 500, 200));
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UFluid2DDensityVolumeComponent::OnRegister()
{
	Super::OnRegister();
	if (UFluid2DSubsystem* Fluid2D = UWorld::GetSubsystem<UFluid2DSubsystem>(GetWorld()))
	{
		Fluid2D->RegisterDensityVolume(this);
	}
}

void UFluid2DDensityVolumeComponent::OnUnregister()
{
	if (UFluid2DSubsystem* Fluid2D = UWorld::GetSubsystem<UFluid2DSubsystem>(GetWorld()))
	{
		Fluid2D->UnregisterDensityVolume(this);
	}
	Super::OnUnregister();
}
