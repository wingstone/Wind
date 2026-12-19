#pragma once

#include "CoreMinimal.h"
#include "WorldPartition/WorldPartitionBuilder.h"
#include "Components/BoxComponent.h"
#include "OfflineHeightMapActor.h"
#include "WorldPartitionOfflineHeightMapBuilder.generated.h"

class FWorldPartitionOfflineHeightMapHelper
{
public:
	static float BoundsSizeThreshold;

	// Blank tiles get remapped to this shared white texture to avoid producing meaningless uassets.
	static const FSoftObjectPath WhiteTexturePath;

	static AOfflineHeightMapActor* GetOfflineHeightMapActor(UWorld* World);
	static void CaptureSceneToTexture(UWorld* InWorld, uint32 InMiniMapSizeX, uint32 InMiniMapSizeY, UTexture2D*& InOuterForTexture, const FBox& InBounds, ESceneCaptureSource InCaptureSource, uint32 InNumWarmupFrames, bool InCustomProjectionMatrix, const FEngineShowFlags& InShowFlags, const TMap<FString, bool>& TagVisibility);
	static void CreateHeightTexture(UWorld* World, UTexture2D*& HeightMapTexture, float SizeX, float SizeY, FString PackageName, UPackage*& Package);
	static void CreateHeightTextureAsset(UWorld* World, UTexture2D* HeightMapTexture, UPackage* Package);
	static void NormalizeHeightMapTexture(UTexture2D* HeightMapTexture, float GlobalMin, float GlobalMax);
	static void NormalizeAllTileTextures(AOfflineHeightMapActor* Actor);
	static void ConvertAndSaveTilesAsR16(AOfflineHeightMapActor* Actor);
	static void ProcessESMForAllTiles(UWorld* World, AOfflineHeightMapActor* Actor);
	static bool SynthesizeGlobalHeightMap(UWorld* World, AOfflineHeightMapActor* Actor, bool bESM);

	/**
	 * Identify tiles whose pixels are all 1 after normalization and rewrite the Actor's soft
	 * references to the shared white texture.
	 * the actual delete runs after the owner package has been saved, so we can roll back.
	 */
	static void CollectAndReplaceBlankTiles(UWorld* World, AOfflineHeightMapActor* Actor, TArray<TWeakObjectPtr<UPackage>>& OutPackagesToDelete);
	static void DeleteBlankTilePackages(const TArray<TWeakObjectPtr<UPackage>>& PackagesToDelete, FPackageSourceControlHelper& PackageHelper);

private:
	static void CalTopViewOfWorld(FMatrix& OutProjectionMatrix, const FBox& WorldBox, uint32 ViewportWidth, uint32 ViewportHeight);
};

UCLASS(config = Engine, defaultconfig, MinimalAPI)
class UWorldPartitionOfflineHeightMapBuilder : public UWorldPartitionBuilder
{
	GENERATED_UCLASS_BODY()

public:
	// UWorldPartitionBuilder interface begin
	virtual bool RequiresCommandletRendering() const override { return true; }
	virtual ELoadingMode GetLoadingMode() const override { return ELoadingMode::IterativeCells2D; }
	virtual bool CanProcessNonPartitionedWorlds() const override { return true; }

protected:
	virtual bool PreRun(UWorld* World, FPackageSourceControlHelper& PackageHelper) override;
	virtual bool RunInternal(UWorld* World, const FCellInfo& InCellInfo, FPackageSourceControlHelper& PackageHelper) override;
	virtual bool PostRun(UWorld* World, FPackageSourceControlHelper& PackageHelper, const bool bInRunSuccess) override;
	// UWorldPartitionBuilder interface end

	bool RunInternal_NoWP(UWorld* World, FPackageSourceControlHelper& PackageHelper);

	// Parameters not world partition
	int32 WorldUnitsPerPixel;
	int32 PixelsPerTile;
	int32 TextureMemoryByteSize;
	float ESMExponent;

	TObjectPtr<AOfflineHeightMapActor> OfflineHeightMapActor = nullptr;

	bool bCanCapture = false;
};
