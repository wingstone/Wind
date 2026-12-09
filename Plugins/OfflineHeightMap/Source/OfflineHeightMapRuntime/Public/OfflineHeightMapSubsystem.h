#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "OfflineHeightMapActor.h"
#include "OfflineHeightMapSceneExtension.h"
#include "TextureResource.h"
#include "OfflineHeightMapSubsystem.generated.h"

DECLARE_STATS_GROUP(TEXT("OfflineHeightMapSubsystem"), STATGROUP_OfflineHeightMapSubsystem, STATCAT_Advanced);

class FOfflineHeightMapSceneExtension;

UCLASS()
class OFFLINEHEIGHTMAPRUNTIME_API UOfflineHeightMapSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UOfflineHeightMapSubsystem();

	// FTickableGameObject implementation Begin
	virtual TStatId GetStatId() const override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickableInEditor() const override;
	// FTickableGameObject implementation End

	void SetOfflineHeightMapActor(AOfflineHeightMapActor * OfflineHeightActor);
	void CleanOfflineHeightMapActor();

	/** Static helper function to get a UOfflineHeightMapSubsystem from a world, returns nullptr if world or subsystem don't exist */
	static UOfflineHeightMapSubsystem* GetSubsystem(const UWorld* InWorld);

	void ResetState();

private:
	FOfflineHeightMapSceneExtension* GetSceneExtension();
	void Tick_Internal();
	void LoadTileTexture(TSoftObjectPtr<UTexture2D>* SoftPtr, int32 TileX, int32 TileY, FOfflineHeightMapSceneExtension* SceneExtension);
	void LoadESMTileTexture(TSoftObjectPtr<UTexture2D>* SoftPtr, int32 TileX, int32 TileY, FOfflineHeightMapSceneExtension* SceneExtension);
	void LoadESM_GlobalOfflineHeightMap(FOfflineHeightMapSceneExtension* SceneExtension);
	/** 当前位置需要的所有 tile 都加载完成后，统一同步贴图与中心 tile 位置到渲染线程 */
	void SyncAllTilesIfReady(FOfflineHeightMapSceneExtension* SceneExtension);
	
	bool bHaveSetState;
	bool bForceUpdate;
	bool bESM_GlobalOfflineHeightMapSentToRT;
	bool bCenterSynced;

	int32 CenterTileX;
	int32 CenterTileY;
	int32 PrevCenterTileX;
	int32 PrevCenterTileY;
	UPROPERTY(Transient)
	TObjectPtr<AOfflineHeightMapActor> OfflineHeightMapActor;

	// 当前需要加载的 tile（世界 tile 坐标），全部加载完成前不进行同步
	TSet<FIntVector> PendingTextureTileIds;
	TSet<FIntVector> PendingESMTextureTileIds;

	// 已加载完成、等待全部 tile 就绪后统一同步的贴图（世界 tile 坐标）
	UPROPERTY(Transient)
	TMap<FIntVector, TObjectPtr<UTexture2D>> ToSyncTextures;
	UPROPERTY(Transient)
	TMap<FIntVector, TObjectPtr<UTexture2D>> ToSyncESMTextures;

	// 贴图对象已加载但资源(RHI)未就绪，延迟到下一帧重试的贴图（世界 tile 坐标）
	UPROPERTY(Transient)
	TMap<FIntVector, TObjectPtr<UTexture2D>> ToLoadedTextures;
	UPROPERTY(Transient)
	TMap<FIntVector, TObjectPtr<UTexture2D>> ToLoadedESMTextures;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> ToLoadedESM_GlobalOfflineHeightMap;
};
