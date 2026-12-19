#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "GameFramework/Actor.h"
#include "Components/BoxComponent.h"
#include "ShowFlags.h"
#include "Components/SceneCaptureComponent.h"
#include "OfflineHeightMapActor.generated.h"


UCLASS(Blueprintable, hidecategories=(Collision, Object, Physics, Rendering, Activation, Mobile, Components, Mobility))
class OFFLINEHEIGHTMAPRUNTIME_API AOfflineHeightMapActor : public AActor
{
	GENERATED_UCLASS_BODY()
	
public:

	FBox GetOfflineHeightMapWorldBounds() const;
	FBox GetOfflineHeightMapSavedCaptureBounds() const;
	void SetOfflineHeightMapSavedCaptureBounds(const FBox& InBounds);
	void GetOfflineHeightMapParameters(int32& OutWorldUnitsPerPixel, int32& OutPixelsPerTile) const;

	UPROPERTY(EditAnywhere, Category = WorldPartitionOfflineHeightMap, meta = (UIMin = "1", UIMax = "100"))
	int32 WorldUnitsPerPixel;

	UPROPERTY(EditAnywhere, Category = WorldPartitionOfflineHeightMap, meta = (UIMin = "128", UIMax = "1024"), AdvancedDisplay)
	int32 PixelsPerTile;

	UPROPERTY(EditAnywhere, Category = WorldPartitionOfflineHeightMap, meta = (UIMin = "256", UIMax = "8192"))
	int32 GlobalHeightMapMaxResolution = 2048;

	UPROPERTY(EditAnywhere, Category = WorldPartitionOfflineHeightMap)
	bool bCustomCaptureBounds = false;

	UPROPERTY(EditAnywhere, Category = WorldPartitionOfflineHeightMap, AdvancedDisplay)
	FBox SavedCaptureBounds;

	UPROPERTY(EditAnywhere, Category = WorldPartitionOfflineHeightMap,  meta = (EditCondition=false), AdvancedDisplay)
	bool bUseESM = true;


	UPROPERTY(EditAnywhere, Category = WorldPartitionOfflineHeightMap, meta = (UIMin = "1.0", UIMax = "200.0"), AdvancedDisplay)
	float ESMExponent = 80.f;

	UPROPERTY(EditAnywhere, Category = WorldPartitionOfflineHeightMap, meta = (UIMin = "0", UIMax = "32"), AdvancedDisplay)
	int32 ESMBlurRadius = 4;

	/** Replace the center with the window maximum if at most this fraction is below the mean. Zero disables preprocessing. 2/3 also is good */
	UPROPERTY(EditAnywhere, Category = WorldPartitionOfflineHeightMap, meta = (ClampMin = "0", ClampMax = "1"), AdvancedDisplay)
	float ESMHighValueBelowMeanRatio = 0.0f;

#if WITH_EDITORONLY_DATA
	UPROPERTY(EditAnywhere, Category = WorldPartitionOfflineHeightMap, AdvancedDisplay)
	bool bDebugHeightMapBound = false;
#endif

	FEngineShowFlags CaptureShowFlags;

	UPROPERTY(EditAnywhere, Category = CaptureShowFlagSetting)
	bool bCaptureParticles = false;
	UPROPERTY(EditAnywhere, Category = CaptureShowFlagSetting)
	bool bCaptureSkeletalMeshes = false;
	UPROPERTY(EditAnywhere, Category = CaptureShowFlagSetting)
	bool bCaptureTranslucency = false;
	UPROPERTY(EditAnywhere, Category = CaptureShowFlagSetting)
	bool bCaptureInstancedGrass = true;

	// Tag Visibility filter to control which actors are hidden during offline heightmap baking
#if WITH_EDITORONLY_DATA
	/**
	 * Per-Tag visibility flags. Tags with value=false will be hidden when baking the offline heightmap.
	 * Enter Actor Tags as keys. Any unchecked match excludes the actor from capture.
	 */
	UPROPERTY(EditAnywhere, Category = "Visibility Filter")
	TMap<FString, bool> TagVisibilityMap;
#endif

	void UpdateShowFlags();

	UPROPERTY(EditAnywhere, Category = CaptureShowFlagSetting, meta = (UIMin = "0", UIMax = "10"), AdvancedDisplay)
	uint32 CaptureWarmupFrames;

	UPROPERTY(VisibleAnywhere, Category = "WorldPartitionOfflineHeightMap")
	TMap<FIntVector, TSoftObjectPtr<UTexture2D>> SubTexture; //key for tile id

	UPROPERTY(VisibleAnywhere, Category = "WorldPartitionOfflineHeightMap")
	TMap<FIntVector, TSoftObjectPtr<UTexture2D>> ESM_SubTexture; //key for tile id

	UPROPERTY(VisibleAnywhere, Category = "WorldPartitionOfflineHeightMap")
	TSoftObjectPtr<UTexture2D> GlobalOfflineHeightMap;

	UPROPERTY(VisibleAnywhere, Category = "WorldPartitionOfflineHeightMap")
	TSoftObjectPtr<UTexture2D> ESM_GlobalOfflineHeightMap;

#if WITH_EDITOR
	virtual bool CanChangeIsSpatiallyLoadedFlag() const override { return false; }
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UBoxComponent> CustomBoundsComponent;

protected:
	//~ Begin UObject Interface.
	virtual bool NeedsLoadForServer() const override { return false; }
	//~ End UObject Interface.
	//~ Begin AActor Interface.
	virtual bool IsLevelBoundsRelevant() const override { return false; }

	virtual void PostUnregisterAllComponents() override;
	virtual void PostRegisterAllComponents() override;
	//~ End AActor Interface
};
