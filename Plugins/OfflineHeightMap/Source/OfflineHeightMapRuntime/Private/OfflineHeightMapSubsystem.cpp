#include "OfflineHeightMapSubsystem.h"

#include "Engine/AssetManager.h"
#include "EngineUtils.h"
#include "ScenePrivate.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "TextureCompiler.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(OfflineHeightMapSubsystem)

#define LOCTEXT_NAMESPACE "OfflineHeightMapSubsystem"

FORCEINLINE void ResetState()
{
	for (TObjectIterator<UOfflineHeightMapSubsystem> It; It; ++It) // Not only one system, because of multiple worlds. 
	{
		UOfflineHeightMapSubsystem* System = *It;
		if (IsValid(System))
		{
			System->ResetState();
		}
	}
}

static const int32 ConstTileLoadedPerSide = 4;

static TAutoConsoleVariable<bool> CVarOpenOfflineHeightMap(
	TEXT("r.OfflineHeightMapSubsystem.OpenOfflineHeightMap"),
	false,
	TEXT("Open offline height map"),
	FConsoleVariableDelegate::CreateLambda([](const IConsoleVariable* InVariable) {
		ResetState();
		}),
	ECVF_Default | ECVF_Scalability
);

// 目前测试结果，不开启异步贴图加载，加载单张贴图会有约1ms的性能消耗
// 在同时开启异步加载与scrolling的情况下，会出现rendering指令穿插的情况
// 综合下来采用开启异步加载并关闭scrolling，只是会出现个位数的dc增加，性能在保证效果下应该是最优的

UOfflineHeightMapSubsystem::UOfflineHeightMapSubsystem()
{
	bHaveSetState = false;
	bForceUpdate = true;
	bESM_GlobalOfflineHeightMapSentToRT = false;
	bCenterSynced = false;

	CenterTileX = -1;
	CenterTileY = -1;
	PrevCenterTileX = -1;
	PrevCenterTileY = -1;
}

TStatId UOfflineHeightMapSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOfflineHeightMapSubsystem, STATGROUP_Tickables);
}

void UOfflineHeightMapSubsystem::Tick(float DeltaTime)
{
	Tick_Internal();
}

void UOfflineHeightMapSubsystem::LoadTileTexture(TSoftObjectPtr<UTexture2D>* SoftPtr, int32 TileX, int32 TileY, FOfflineHeightMapSceneExtension* SceneExtension)
{
	const FIntVector TileId = FIntVector(TileX, TileY, 0);

	if (SoftPtr)
	{
		if (!FPackageName::DoesPackageExist(SoftPtr->GetLongPackageName()))
		{
			UE_LOG(LogTemp, Warning, TEXT("UOfflineHeightMapSubsystem: Lost Texture TileId:(%d,%d)"), TileX, TileY);
			PendingTextureTileIds.Remove(TileId);
			return;
		}

		// 贴图已加载情况
		if (!SoftPtr->IsPending())
		{
			UTexture2D* LoadTexture = SoftPtr->Get();
			if (LoadTexture == nullptr)
			{
				UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Load Texture Failed TileId:(%d,%d)"), TileX, TileY);
				PendingTextureTileIds.Remove(TileId);
				return;
			}
			// add for Async Texture Compilation after UE 5.0
#if WITH_EDITOR
			FTextureCompilingManager::Get().FinishCompilation({ LoadTexture });

			if (!LoadTexture->IsFullyStreamedIn())
			{
				TRACE_CPUPROFILER_EVENT_SCOPE(DTA_WaitForSrcTextureStreaming);
				UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: Texture %s is not FullyStreamedIn, and Start Wait..."), *LoadTexture->GetPathName());
				LoadTexture->WaitForStreaming();
			}
			if (!LoadTexture->IsFullyStreamedIn() || LoadTexture->IsDefaultTexture())
			{
				UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: Texture %s is not FullyStreamedIn Even After WaitForStreaming()"), *LoadTexture->GetPathName());
			}
#endif
			// end add for Async Texture Compilation after UE 5.0

			// 资源未就绪，延迟到下一帧再检查
			if (LoadTexture->GetResource() == nullptr || LoadTexture->GetResource()->GetTextureRHI() == nullptr)
			{
				ToLoadedTextures.Add(TileId, LoadTexture);
				return;
			}

			// 已就绪，等待全部 tile 加载完成后统一同步
			ToSyncTextures.Add(TileId, LoadTexture);
			PendingTextureTileIds.Remove(TileId);
			return;
		}
		else
		{
			// 贴图异步加载
			auto& AssetLoader = UAssetManager::GetStreamableManager();

			AssetLoader.RequestAsyncLoad(
				SoftPtr->ToSoftObjectPath(),
				FStreamableDelegate::CreateWeakLambda(this, [this, TileId]()
				{
					if (!IsValid(this->OfflineHeightMapActor))
					{
						return;
					}

					// 中心移动后旧请求完成，仅处理当前仍需要的 tile，避免按过期信息同步
					if (!this->PendingTextureTileIds.Contains(TileId))
					{
						return;
					}

					auto SoftPtr = this->OfflineHeightMapActor->SubTexture.Find(TileId);
					if (SoftPtr)
					{
						if (!FPackageName::DoesPackageExist(SoftPtr->GetLongPackageName()))
						{
							UE_LOG(LogTemp, Warning, TEXT("UOfflineHeightMapSubsystem: Lost Texture TileId:(%d,%d)"), TileId.X, TileId.Y);
							this->PendingTextureTileIds.Remove(TileId);
							this->SyncAllTilesIfReady(this->GetSceneExtension());
							return;
						}

						UTexture2D* LoadTexture = SoftPtr->Get();
						if (LoadTexture == nullptr)
						{
							UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Async Load Texture Failed TileId:(%d,%d)"), TileId.X, TileId.Y);
							this->PendingTextureTileIds.Remove(TileId);
							this->SyncAllTilesIfReady(this->GetSceneExtension());
							return;
						}

						// add for Async Texture Compilation after UE 5.0
#if WITH_EDITOR
						FTextureCompilingManager::Get().FinishCompilation({ LoadTexture });

						if (!LoadTexture->IsFullyStreamedIn())
						{
							TRACE_CPUPROFILER_EVENT_SCOPE(DTA_WaitForSrcTextureStreaming);
							UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: Texture %s is not FullyStreamedIn, and Start Wait..."), *LoadTexture->GetPathName());
							LoadTexture->WaitForStreaming();
						}
						if (!LoadTexture->IsFullyStreamedIn() || LoadTexture->IsDefaultTexture())
						{
							UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: Texture %s is not FullyStreamedIn Even After WaitForStreaming()"), *LoadTexture->GetPathName());
						}
#endif
						// end add for Async Texture Compilation after UE 5.0

						// 未加载完毕，延迟到下一帧再同步到GPU
						if (LoadTexture->GetResource() == nullptr || LoadTexture->GetResource()->GetTextureRHI() == nullptr)
						{
							this->ToLoadedTextures.Add(TileId, LoadTexture);
							return;
						}

						// 已就绪，等待全部 tile 加载完成后统一同步
						this->ToSyncTextures.Add(TileId, LoadTexture);
						this->PendingTextureTileIds.Remove(TileId);
						this->SyncAllTilesIfReady(this->GetSceneExtension());
					}
					else
					{
						UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Find Texture Failed TileId:(%d,%d)"), TileId.X, TileId.Y);
						this->PendingTextureTileIds.Remove(TileId);
						this->SyncAllTilesIfReady(this->GetSceneExtension());
					}
				}),
				FStreamableManager::AsyncLoadHighPriority
			);
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Find Texture Failed TileId:(%d,%d)"), TileX, TileY);
		PendingTextureTileIds.Remove(TileId);
	}
}

void UOfflineHeightMapSubsystem::LoadESMTileTexture(TSoftObjectPtr<UTexture2D>* SoftPtr, int32 TileX, int32 TileY, FOfflineHeightMapSceneExtension* SceneExtension)
{
	const FIntVector TileId = FIntVector(TileX, TileY, 0);

	if (SoftPtr)
	{
		if (!FPackageName::DoesPackageExist(SoftPtr->GetLongPackageName()))
		{
			UE_LOG(LogTemp, Warning, TEXT("UOfflineHeightMapSubsystem: Lost ESM Texture TileId:(%d,%d)"), TileX, TileY);
			PendingESMTextureTileIds.Remove(TileId);
			return;
		}

		// 贴图已加载情况
		if (!SoftPtr->IsPending())
		{
			UTexture2D* LoadTexture = SoftPtr->Get();
			if (LoadTexture == nullptr)
			{
				UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Load ESM Texture Failed TileId:(%d,%d)"), TileX, TileY);
				PendingESMTextureTileIds.Remove(TileId);
				return;
			}
#if WITH_EDITOR
			FTextureCompilingManager::Get().FinishCompilation({ LoadTexture });

			if (!LoadTexture->IsFullyStreamedIn())
			{
				TRACE_CPUPROFILER_EVENT_SCOPE(DTA_WaitForSrcTextureStreaming);
				UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: ESM Texture %s is not FullyStreamedIn, and Start Wait..."), *LoadTexture->GetPathName());
				LoadTexture->WaitForStreaming();
			}
			if (!LoadTexture->IsFullyStreamedIn() || LoadTexture->IsDefaultTexture())
			{
				UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: ESM Texture %s is not FullyStreamedIn Even After WaitForStreaming()"), *LoadTexture->GetPathName());
			}
#endif
			// 资源未就绪，延迟到下一帧再检查
			if (LoadTexture->GetResource() == nullptr || LoadTexture->GetResource()->GetTextureRHI() == nullptr)
			{
				ToLoadedESMTextures.Add(TileId, LoadTexture);
				return;
			}

			// 已就绪，等待全部 tile 加载完成后统一同步
			ToSyncESMTextures.Add(TileId, LoadTexture);
			PendingESMTextureTileIds.Remove(TileId);
			return;
		}
		else
		{
			// ESM贴图异步加载
			auto& AssetLoader = UAssetManager::GetStreamableManager();

			AssetLoader.RequestAsyncLoad(
				SoftPtr->ToSoftObjectPath(),
				FStreamableDelegate::CreateWeakLambda(this, [this, TileId]()
				{
					if (!IsValid(this->OfflineHeightMapActor))
					{
						return;
					}

					// 中心移动后旧请求完成，仅处理当前仍需要的 tile，避免按过期信息同步
					if (!this->PendingESMTextureTileIds.Contains(TileId))
					{
						return;
					}

					auto SoftPtr = this->OfflineHeightMapActor->ESM_SubTexture.Find(TileId);
					if (SoftPtr)
					{
						if (!FPackageName::DoesPackageExist(SoftPtr->GetLongPackageName()))
						{
							UE_LOG(LogTemp, Warning, TEXT("UOfflineHeightMapSubsystem: Lost ESM Texture TileId:(%d,%d)"), TileId.X, TileId.Y);
							this->PendingESMTextureTileIds.Remove(TileId);
							this->SyncAllTilesIfReady(this->GetSceneExtension());
							return;
						}

						UTexture2D* LoadTexture = SoftPtr->Get();
						if (LoadTexture == nullptr)
						{
							UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Async Load ESM Texture Failed TileId:(%d,%d)"), TileId.X, TileId.Y);
							this->PendingESMTextureTileIds.Remove(TileId);
							this->SyncAllTilesIfReady(this->GetSceneExtension());
							return;
						}

#if WITH_EDITOR
						FTextureCompilingManager::Get().FinishCompilation({ LoadTexture });

						if (!LoadTexture->IsFullyStreamedIn())
						{
							TRACE_CPUPROFILER_EVENT_SCOPE(DTA_WaitForSrcTextureStreaming);
							UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: ESM Texture %s is not FullyStreamedIn, and Start Wait..."), *LoadTexture->GetPathName());
							LoadTexture->WaitForStreaming();
						}
						if (!LoadTexture->IsFullyStreamedIn() || LoadTexture->IsDefaultTexture())
						{
							UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: ESM Texture %s is not FullyStreamedIn Even After WaitForStreaming()"), *LoadTexture->GetPathName());
						}
#endif
						// 未加载完毕，延迟到下一帧再同步到GPU
						if (LoadTexture->GetResource() == nullptr || LoadTexture->GetResource()->GetTextureRHI() == nullptr)
						{
							this->ToLoadedESMTextures.Add(TileId, LoadTexture);
							return;
						}

						// 已就绪，等待全部 tile 加载完成后统一同步
						this->ToSyncESMTextures.Add(TileId, LoadTexture);
						this->PendingESMTextureTileIds.Remove(TileId);
						this->SyncAllTilesIfReady(this->GetSceneExtension());
					}
					else
					{
						UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Find ESM Texture Failed TileId:(%d,%d)"), TileId.X, TileId.Y);
						this->PendingESMTextureTileIds.Remove(TileId);
						this->SyncAllTilesIfReady(this->GetSceneExtension());
					}
				}),
				FStreamableManager::AsyncLoadHighPriority
			);
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Find ESM Texture Failed TileId:(%d,%d)"), TileX, TileY);
		PendingESMTextureTileIds.Remove(TileId);
	}
}

void UOfflineHeightMapSubsystem::LoadESM_GlobalOfflineHeightMap(FOfflineHeightMapSceneExtension* SceneExtension)
{
	// 处理未加载完成的ESM_GlobalOfflineHeightMap
	if (ToLoadedESM_GlobalOfflineHeightMap && ToLoadedESM_GlobalOfflineHeightMap->GetResource() && ToLoadedESM_GlobalOfflineHeightMap->GetResource()->GetTextureRHI() && !bESM_GlobalOfflineHeightMapSentToRT)
	{
		FTextureRHIRef GlobalTextureRHI = ToLoadedESM_GlobalOfflineHeightMap->GetResource()->GetTextureRHI();
		ENQUEUE_RENDER_COMMAND(UOfflineHeightMapSubsystem_SetESM_GlobalOfflineHeightMap)(
			[SceneExtension, GlobalTextureRHI](FRHICommandListImmediate& RHICmdList)
			{
				SceneExtension->SetESM_GlobalOfflineHeightMap_RenderThread(GlobalTextureRHI);
			});

		ToLoadedESM_GlobalOfflineHeightMap = nullptr;
		bESM_GlobalOfflineHeightMapSentToRT = true;
	}

	if (!bESM_GlobalOfflineHeightMapSentToRT && !OfflineHeightMapActor->ESM_GlobalOfflineHeightMap.IsNull())
	{
		TSoftObjectPtr<UTexture2D>& GlobalSoftPtr = OfflineHeightMapActor->ESM_GlobalOfflineHeightMap;

		// 贴图已加载情况
		if (!GlobalSoftPtr.IsPending())
		{
			UTexture2D* LoadTexture = GlobalSoftPtr.Get();
			if (LoadTexture == nullptr)
			{
				UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Load Global Offline Height Map Failed."));
				return;
			}
			// add for Async Texture Compilation after UE 5.0
			#if WITH_EDITOR
			FTextureCompilingManager::Get().FinishCompilation({ LoadTexture });

			if (!LoadTexture->IsFullyStreamedIn())
			{
				TRACE_CPUPROFILER_EVENT_SCOPE(DTA_WaitForSrcTextureStreaming);
				UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: Texture %s is not FullyStreamedIn, and Start Wait..."), *LoadTexture->GetPathName());
				LoadTexture->WaitForStreaming();
			}
			if (!LoadTexture->IsFullyStreamedIn() || LoadTexture->IsDefaultTexture())
			{
				UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: Texture %s is not FullyStreamedIn Even After WaitForStreaming()"), *LoadTexture->GetPathName());
			}
			#endif
			// end add for Async Texture Compilation after UE 5.0

			// 未加载完毕，延迟到下一帧再同步到GPU
			if (LoadTexture->GetResource() == nullptr || LoadTexture->GetResource()->GetTextureRHI() == nullptr)
			{
				ToLoadedESM_GlobalOfflineHeightMap = LoadTexture;
				return;
			}

			FTextureRHIRef GlobalTextureRHI = LoadTexture->GetResource()->GetTextureRHI();
			ENQUEUE_RENDER_COMMAND(UOfflineHeightMapSubsystem_SetESM_GlobalOfflineHeightMap)(
				[SceneExtension, GlobalTextureRHI](FRHICommandListImmediate& RHICmdList)
				{
					SceneExtension->SetESM_GlobalOfflineHeightMap_RenderThread(GlobalTextureRHI);
				});

			bESM_GlobalOfflineHeightMapSentToRT = true;
		}
		else
		{
			//async loading
			auto& AssetLoader = UAssetManager::GetStreamableManager();

			AssetLoader.RequestAsyncLoad(
				GlobalSoftPtr.ToSoftObjectPath(),
				FStreamableDelegate::CreateWeakLambda(this, [this]()
				{
					if (!IsValid(this->OfflineHeightMapActor))
					{
						return;
					}

					auto SoftPtr = this->OfflineHeightMapActor->ESM_GlobalOfflineHeightMap;
					if (SoftPtr)
					{
						if (!FPackageName::DoesPackageExist(SoftPtr.GetLongPackageName()))
						{
							UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Load Global Offline Height Map Failed."));
							return;
						}

						UTexture2D* LoadTexture = SoftPtr.Get();
						if (LoadTexture == nullptr)
						{
							UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Load Global Offline Height Map Failed."));
							return;
						}

						// add for Async Texture Compilation after UE 5.0
						#if WITH_EDITOR
						FTextureCompilingManager::Get().FinishCompilation({ LoadTexture });

						if (!LoadTexture->IsFullyStreamedIn())
						{
							TRACE_CPUPROFILER_EVENT_SCOPE(DTA_WaitForSrcTextureStreaming);
							UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: Texture %s is not FullyStreamedIn, and Start Wait..."), *LoadTexture->GetPathName());
							LoadTexture->WaitForStreaming();
						}
						if (!LoadTexture->IsFullyStreamedIn() || LoadTexture->IsDefaultTexture())
						{
							UE_LOG(LogTemp, Display, TEXT("[OfflineHeightMap]: Texture %s is not FullyStreamedIn Even After WaitForStreaming()"), *LoadTexture->GetPathName());
						}
						#endif
						// end add for Async Texture Compilation after UE 5.0

						// 未加载完毕，延迟到下一帧再同步到GPU
						if (LoadTexture->GetResource() == nullptr || LoadTexture->GetResource()->GetTextureRHI() == nullptr)
						{
							ToLoadedESM_GlobalOfflineHeightMap = LoadTexture;
							return;
						}

						if (FOfflineHeightMapSceneExtension* CurrentSceneExtension = this->GetSceneExtension())
						{
							FTextureRHIRef GlobalTextureRHI = LoadTexture->GetResource()->GetTextureRHI();
							ENQUEUE_RENDER_COMMAND(UOfflineHeightMapSubsystem_SetESM_GlobalOfflineHeightMap)(
							[CurrentSceneExtension, GlobalTextureRHI](FRHICommandListImmediate& RHICmdList)
							{
								CurrentSceneExtension->SetESM_GlobalOfflineHeightMap_RenderThread(GlobalTextureRHI);
							});
						}

						bESM_GlobalOfflineHeightMapSentToRT = true;
					}
					else
					{
						UE_LOG(LogTemp, Error, TEXT("UOfflineHeightMapSubsystem: Load Global Offline Height Map Failed."));
					}
				}),
				FStreamableManager::AsyncLoadHighPriority
			);
		}
	}
}

void UOfflineHeightMapSubsystem::Tick_Internal()
{
	TRACE_CPUPROFILER_EVENT_SCOPE_STR("UOfflineHeightMapSubsystem::Tick_Internal");

	// Commandlet 环境下不启用 OfflineHeightMap，避免在无渲染场景的资源处理流程中触发贴图异步加载与渲染指令
	if (IsRunningCommandlet())
	{
		return;
	}

	FOfflineHeightMapSceneExtension* SceneExtension = GetSceneExtension();
	if (SceneExtension != nullptr)
	{
		if (!bHaveSetState)
		{
			ResetState();
			bHaveSetState = true;
		}
	}
	else
	{
		return;
	}

	if (OfflineHeightMapActor != nullptr && CVarOpenOfflineHeightMap.GetValueOnGameThread())
	{
		LoadESM_GlobalOfflineHeightMap(SceneExtension);
		
		// 处理资源仍未就绪、延迟到下一帧重试的贴图（普通 / ESM 共用同一份收集逻辑）
		auto CollectPendingLoadedResources = [this](TMap<FIntVector, TObjectPtr<UTexture2D>>& PendingTextures,
			TSet<FIntVector>& PendingTileIds, TMap<FIntVector, TObjectPtr<UTexture2D>>& OutSyncTextures)
		{
			TArray<FIntVector> ToRemoveKeys;
			for (const TPair<FIntVector, TObjectPtr<UTexture2D>>& Pair : PendingTextures)
			{
				UTexture2D* LoadTexture = Pair.Value;
				if (LoadTexture != nullptr && LoadTexture->GetResource() != nullptr && LoadTexture->GetResource()->GetTextureRHI() != nullptr)
				{
					OutSyncTextures.Add(Pair.Key, LoadTexture);
					PendingTileIds.Remove(Pair.Key);
					ToRemoveKeys.Add(Pair.Key);
				}
			}
			for (const FIntVector& Key : ToRemoveKeys)
			{
				PendingTextures.Remove(Key);
			}
		};

		CollectPendingLoadedResources(ToLoadedTextures, PendingTextureTileIds, ToSyncTextures);
		CollectPendingLoadedResources(ToLoadedESMTextures, PendingESMTextureTileIds, ToSyncESMTextures);

		// 当前位置需要的所有 tile 都加载完成后，统一同步贴图与中心 tile 位置
		SyncAllTilesIfReady(SceneExtension);

		// Get HeightMap World Bounds and Parameters
		FBox HeightMapWorldBounds = OfflineHeightMapActor->GetOfflineHeightMapSavedCaptureBounds();
		int32 WorldUnitsPerPixel = 0;
		int32 PixelsPerTile = 0;
		OfflineHeightMapActor->GetOfflineHeightMapParameters(WorldUnitsPerPixel, PixelsPerTile);

		// Get view location
		FVector ViewLocation = FVector::ZeroVector;
		if (UWorld* World = GetWorld())
		{
			APlayerController* PlayerController = UGameplayStatics::GetPlayerController(World, 0);
			if (PlayerController != nullptr)
			{
				ViewLocation = PlayerController->PlayerCameraManager->GetCameraLocation();
			}
			else
			{
				auto ViewLocations = World->ViewLocationsRenderedLastFrame;
				if (ViewLocations.Num() > 0)
				{
					ViewLocation = ViewLocations[0];
				}
			}
		}
		
		bool bNeedUpdate = true;
		int32 TileSizeInWorld = WorldUnitsPerPixel * PixelsPerTile;
		int32 TileLoadedPerSide = ConstTileLoadedPerSide;

		// Skip update when out of bound
		if (ViewLocation.X >= HeightMapWorldBounds.Min.X &&
			ViewLocation.X <= HeightMapWorldBounds.Max.X &&
			ViewLocation.Y >= HeightMapWorldBounds.Min.Y &&
			ViewLocation.Y <= HeightMapWorldBounds.Max.Y)
		{
			// Calculate Center Tile
			CenterTileX = FMath::FloorToInt(ViewLocation.X / TileSizeInWorld);
			CenterTileY = FMath::FloorToInt(ViewLocation.Y / TileSizeInWorld);
			int32 TileOffsetX = CenterTileX - PrevCenterTileX;
			int32 TileOffsetY = CenterTileY - PrevCenterTileY;

			if (TileOffsetX < 0)
			{
				TileOffsetX++;
			}
			if (TileOffsetY < 0)
			{
				TileOffsetY++;
			}

			CenterTileX = PrevCenterTileX + TileOffsetX;
			CenterTileY = PrevCenterTileY + TileOffsetY;

			// No tile update
			if (TileOffsetX == 0 && TileOffsetY == 0)
			{
				bNeedUpdate = false;
			}

			if (bNeedUpdate || bForceUpdate)
			{
				// 重新构建当前需要加载的 tile 集合，并清空上一轮累积的待同步数据
				PendingTextureTileIds.Reset();
				PendingESMTextureTileIds.Reset();
				ToSyncTextures.Reset();
				ToSyncESMTextures.Reset();
				ToLoadedTextures.Reset();
				ToLoadedESMTextures.Reset();
				bCenterSynced = false;

				int32 MinTileX = CenterTileX - TileLoadedPerSide / 2;
				int32 MaxTileX = CenterTileX + (TileLoadedPerSide + 1) / 2;
				int32 MinTileY = CenterTileY - TileLoadedPerSide / 2;
				int32 MaxTileY = CenterTileY + (TileLoadedPerSide + 1) / 2;
				for (int32 TileX = MinTileX; TileX < MaxTileX; ++TileX)
				{
					for (int32 TileY = MinTileY; TileY < MaxTileY; ++TileY)
					{
						const FIntVector TileId = FIntVector(TileX, TileY, 0);
						PendingTextureTileIds.Add(TileId);
						PendingESMTextureTileIds.Add(TileId);
						auto SoftPtr = OfflineHeightMapActor->SubTexture.Find(TileId);
						LoadTileTexture(SoftPtr, TileX, TileY, SceneExtension);
						auto ESMSoftPtr = OfflineHeightMapActor->ESM_SubTexture.Find(TileId);
						LoadESMTileTexture(ESMSoftPtr, TileX, TileY, SceneExtension);
					}
				}
				bForceUpdate = false;

				PrevCenterTileX = CenterTileX;
				PrevCenterTileY = CenterTileY;

				// 全部加载完成后统一同步贴图与中心位置
				SyncAllTilesIfReady(SceneExtension);
			}
		}

#if WITH_EDITOR
		if (OfflineHeightMapActor->bDebugHeightMapBound)
		{
			float TwiceTileSizeInWorld = TileSizeInWorld * 2.0f;
			float FourthTileSizeInWorld = TileSizeInWorld * 4.0f;
			FVector Center(CenterTileX* TileSizeInWorld, CenterTileY* TileSizeInWorld, HeightMapWorldBounds.GetCenter().Z);
			FVector Extent(TwiceTileSizeInWorld, TwiceTileSizeInWorld, HeightMapWorldBounds.GetExtent().Z);
			DrawDebugBox(GetWorld(), Center, Extent, FColor::White);
			DrawDebugBox(GetWorld(), HeightMapWorldBounds.GetCenter(), HeightMapWorldBounds.GetExtent(), FColor::Green);
		}
#endif
	}
}

void UOfflineHeightMapSubsystem::SyncAllTilesIfReady(FOfflineHeightMapSceneExtension* SceneExtension)
{
	if (SceneExtension == nullptr)
	{
		return;
	}

	// 仍有 tile 未加载完成，暂不同步
	if (PendingTextureTileIds.Num() > 0 || PendingESMTextureTileIds.Num() > 0)
	{
		return;
	}

	// 没有新贴图且中心位置已同步过，无需重复同步
	if (ToSyncTextures.Num() == 0 && ToSyncESMTextures.Num() == 0 && bCenterSynced)
	{
		return;
	}

	// 收集已就绪的普通贴图
	TArray<TPair<FIntVector, FTextureResource*>> LoadedTextureResources;
	LoadedTextureResources.Reserve(ToSyncTextures.Num());
	for (const TPair<FIntVector, TObjectPtr<UTexture2D>>& Pair : ToSyncTextures)
	{
		UTexture2D* Texture = Pair.Value;
		if (Texture != nullptr && Texture->GetResource() != nullptr)
		{
			LoadedTextureResources.Add({ Pair.Key, Texture->GetResource() });
		}
	}
	ToSyncTextures.Reset();

	// 收集已就绪的 ESM 贴图
	TArray<TPair<FIntVector, FTextureResource*>> LoadedESMTextureResources;
	LoadedESMTextureResources.Reserve(ToSyncESMTextures.Num());
	for (const TPair<FIntVector, TObjectPtr<UTexture2D>>& Pair : ToSyncESMTextures)
	{
		UTexture2D* Texture = Pair.Value;
		if (Texture != nullptr && Texture->GetResource() != nullptr)
		{
			LoadedESMTextureResources.Add({ Pair.Key, Texture->GetResource() });
		}
	}
	ToSyncESMTextures.Reset();

	bCenterSynced = true;

	// 统一同步：贴图与中心 tile 位置在同一渲染指令中完成，保证纹理内容与 UV 偏移一致
	ENQUEUE_RENDER_COMMAND(UOfflineHeightMapSubsystem_SyncAllTiles)(
		[SceneExtension, CenterTileX = CenterTileX, CenterTileY = CenterTileY, LoadedTextureResources, LoadedESMTextureResources](FRHICommandListImmediate& RHICmdList)
		{
			if (LoadedTextureResources.Num() > 0)
			{
				SceneExtension->AppendNeedUpdateTextureResource_RenderThread(LoadedTextureResources);
			}
			if (LoadedESMTextureResources.Num() > 0)
			{
				SceneExtension->AppendNeedUpdateESMTextureResource_RenderThread(LoadedESMTextureResources);
			}
			SceneExtension->SetCenterTile_RenderThread(CenterTileX, CenterTileY);
		});
}

bool UOfflineHeightMapSubsystem::IsTickableInEditor() const
{
	return true;
}

UOfflineHeightMapSubsystem* UOfflineHeightMapSubsystem::GetSubsystem(const UWorld* InWorld)
{
	if (InWorld)
	{
		return InWorld->GetSubsystem<UOfflineHeightMapSubsystem>();
	}

	return nullptr;
}

FOfflineHeightMapSceneExtension* UOfflineHeightMapSubsystem::GetSceneExtension()
{
	if (GetWorld() == nullptr || GetWorld()->Scene == nullptr || GetWorld()->Scene->GetRenderScene() == nullptr)
	{
		return nullptr;
	}

	FScene* Scene = GetWorld()->Scene->GetRenderScene();
	FOfflineHeightMapSceneExtension *SceneExtension = Scene->GetExtensionPtr<FOfflineHeightMapSceneExtension>();
	return SceneExtension;
}

void UOfflineHeightMapSubsystem::SetOfflineHeightMapActor(AOfflineHeightMapActor* InOfflineHeightActor)
{
	OfflineHeightMapActor = InOfflineHeightActor;
	ResetState();
}

void UOfflineHeightMapSubsystem::CleanOfflineHeightMapActor()
{
	OfflineHeightMapActor = nullptr;
	ResetState();
}

void UOfflineHeightMapSubsystem::ResetState()
{
	bForceUpdate = true;
	bESM_GlobalOfflineHeightMapSentToRT = false;
	ToLoadedESM_GlobalOfflineHeightMap = nullptr;
	PendingTextureTileIds.Reset();
	PendingESMTextureTileIds.Reset();
	ToSyncTextures.Reset();
	ToSyncESMTextures.Reset();
	ToLoadedTextures.Reset();
	ToLoadedESMTextures.Reset();
	bCenterSynced = false;
	int32 WorldUnitsPerPixel = 1;
	int32 PixelsPerTile = 1;
	int32 TileLoadedPerSide = ConstTileLoadedPerSide;
	bool bUseESM = false;
	float ESMExponent = 80.0f;
	FBox GlobalOfflineHeightMapBounds;
	FOfflineHeightMapSceneExtension* SceneExtension = GetSceneExtension();
	if (SceneExtension == nullptr)
	{
		return;
	}

	bool bEnable = OfflineHeightMapActor != nullptr && CVarOpenOfflineHeightMap.GetValueOnGameThread();
	if (bEnable)
	{
		bUseESM = OfflineHeightMapActor->bUseESM;
		ESMExponent = OfflineHeightMapActor->ESMExponent;
		OfflineHeightMapActor->GetOfflineHeightMapParameters(WorldUnitsPerPixel, PixelsPerTile);
		GlobalOfflineHeightMapBounds = OfflineHeightMapActor->GetOfflineHeightMapSavedCaptureBounds();
	}

	ENQUEUE_RENDER_COMMAND(UOfflineHeightMapSubsystem_SetState)(
		[SceneExtension, WorldUnitsPerPixel, PixelsPerTile, TileLoadedPerSide, ESMExponent, GlobalOfflineHeightMapBounds, bEnable, bUseESM](FRHICommandListImmediate& RHICmdList)
		{
			SceneExtension->ResetState_RenderThread(bEnable, bUseESM, WorldUnitsPerPixel, PixelsPerTile, TileLoadedPerSide, ESMExponent, GlobalOfflineHeightMapBounds);
		});
}

#undef LOCTEXT_NAMESPACE