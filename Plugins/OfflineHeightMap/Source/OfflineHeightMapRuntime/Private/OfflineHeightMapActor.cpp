#include "OfflineHeightMapActor.h"
#include "OfflineHeightMapSubsystem.h"

#include "Components/BoxComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "WorldPartition/WorldPartition.h"

#define LOCTEXT_NAMESPACE "OfflineHeightMapActor"

AOfflineHeightMapActor::AOfflineHeightMapActor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, CaptureShowFlags(ESFIM_Game)
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	CustomBoundsComponent = CreateDefaultSubobject<UBoxComponent>(TEXT("CustomBoundsComponent"));
	CustomBoundsComponent->SetBoxExtent(FVector(102400.0f, 102400.0f, 20000.0f));
	CustomBoundsComponent->SetVisibility(false);
	CustomBoundsComponent->SetupAttachment(Root);

	WorldUnitsPerPixel = 20;
	PixelsPerTile = 128;
	CaptureWarmupFrames = 5;
	bCustomCaptureBounds = false;
	SavedCaptureBounds = FBox(FVector(-102400.0f, -102400.0f, -20000.0f), FVector(102400.0f, 102400.0f, 20000.0f));

	GlobalHeightMapMaxResolution = 2048;

	// Initialize capture ShowFlags defaults for depth-only capture
	CaptureShowFlags.Lighting = false;
	CaptureShowFlags.Atmosphere = false;
	CaptureShowFlags.PostProcessing = false;
	CaptureShowFlags.AntiAliasing = false;
	CaptureShowFlags.Fog = false;
	CaptureShowFlags.VolumetricFog = false;
	CaptureShowFlags.DynamicShadows = false;
	CaptureShowFlags.SkyLighting = false;

#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
#endif
}

void AOfflineHeightMapActor::PostRegisterAllComponents()
{
	if (GetWorld())
	{
		UOfflineHeightMapSubsystem* OfflineHeightMapSubsystem = GetWorld()->GetSubsystem<UOfflineHeightMapSubsystem>();
		if (OfflineHeightMapSubsystem)
		{
			OfflineHeightMapSubsystem->SetOfflineHeightMapActor(this);
		}
	}
}

void AOfflineHeightMapActor::PostUnregisterAllComponents()
{
	if (GetWorld())
	{
		UOfflineHeightMapSubsystem* OfflineHeightMapSubsystem = GetWorld()->GetSubsystem<UOfflineHeightMapSubsystem>();
		if (OfflineHeightMapSubsystem)
		{
			OfflineHeightMapSubsystem->CleanOfflineHeightMapActor();
		}
	}
}

FBox AOfflineHeightMapActor::GetOfflineHeightMapWorldBounds() const
{
	return CustomBoundsComponent->Bounds.GetBox();
}

FBox AOfflineHeightMapActor::GetOfflineHeightMapSavedCaptureBounds() const
{
	return SavedCaptureBounds;
}

void AOfflineHeightMapActor::SetOfflineHeightMapSavedCaptureBounds(const FBox& InBounds)
{
	SavedCaptureBounds = InBounds;
}

void AOfflineHeightMapActor::GetOfflineHeightMapParameters(int32& OutWorldUnitsPerPixel, int32& OutPixelsPerTile) const
{
	OutWorldUnitsPerPixel = WorldUnitsPerPixel;
	OutPixelsPerTile = PixelsPerTile;
}

#if WITH_EDITOR
void AOfflineHeightMapActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	// Make sure WorldUnitsPerPixel is a divisor of 100
	if (100 % WorldUnitsPerPixel != 0)
	{
		WorldUnitsPerPixel = 100 / (100 / WorldUnitsPerPixel);
	}

	// Make sure PixelsPerTile is pow of 2
	PixelsPerTile = FMath::RoundUpToPowerOfTwo(PixelsPerTile);

	// Make sure GlobalHeightMapMaxResolution is pow of 2
	GlobalHeightMapMaxResolution = FMath::RoundUpToPowerOfTwo(GlobalHeightMapMaxResolution);

	CustomBoundsComponent->SetVisibility(bCustomCaptureBounds);

	UpdateShowFlags();

	Super::PostEditChangeProperty(PropertyChangedEvent);
}

#endif

void AOfflineHeightMapActor::UpdateShowFlags()
{
	CaptureShowFlags.Particles = bCaptureParticles;
	CaptureShowFlags.SkeletalMeshes = bCaptureSkeletalMeshes;
	CaptureShowFlags.Translucency = bCaptureTranslucency;
	CaptureShowFlags.InstancedGrass = bCaptureInstancedGrass;
}

void AOfflineHeightMapActor::ApplyTagVisibility()
{

}

void AOfflineHeightMapActor::RestoreTagVisibility()
{

}

#undef LOCTEXT_NAMESPACE