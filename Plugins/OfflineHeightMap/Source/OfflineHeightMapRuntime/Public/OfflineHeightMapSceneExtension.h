#pragma once

#include "CoreMinimal.h"
#include "SceneExtensions.h"
#include "RendererInterface.h"
#include "ScreenPass.h"
#include "OfflineHeightMapSubsystem.h"
#include "Containers/StaticArray.h"

class FOfflineHeightMapSceneExtension : public ISceneExtension
{
	DECLARE_SCENE_EXTENSION(OFFLINEHEIGHTMAPRUNTIME_API, FOfflineHeightMapSceneExtension);

public:
	using ISceneExtension::ISceneExtension;

	friend class FOfflineHeightMapSceneUpdater;
	friend class FOfflineHeightMapSceneRenderer;

	static bool ShouldCreateExtension(FScene& InScene);

	virtual void InitExtension(FScene& InScene) override;
	virtual ISceneExtensionUpdater* CreateUpdater() override;
	virtual ISceneExtensionRenderer* CreateRenderer(FSceneRendererBase& InSceneRenderer, const FEngineShowFlags& EngineShowFlags) override;

	void ResetState_RenderThread(bool bNewEnable, bool bUseESM, float InWorldUnitsPerPixel, float InPixelsPerTile, float InTileLoadedPerSide, float InESMExponent, FBox InGlobalOfflineHeightMapBounds);
	void SetCenterTile_RenderThread(int32 InCenterTileX, int32 InCenterTileY);
	void AppendNeedUpdateTextureResource_RenderThread(const TArray<TPair<FIntVector, FTextureResource*>>& LoadedTextureResources);
	void AppendNeedUpdateESMTextureResource_RenderThread(const TArray<TPair<FIntVector, FTextureResource*>>& LoadedTextureResources);
	void SetESM_GlobalOfflineHeightMap_RenderThread(const FTextureRHIRef& InTextureRHI);

	FScene* Scene;

	bool bEnable;
	bool bUseESM;
	float WorldUnitsPerPixel;
	float PixelsPerTile;
	float TileLoadedPerSide;
	float ESMExponent;

	int32 CenterTileX;
	int32 CenterTileY;

	FBox GlobalOfflineHeightMapCaptureBounds;

	// 持有 RHI 引用而非裸 FTextureResource*，确保 UTexture2D 被 GC 后底层 RHI 资源仍存活，避免 use-after-free
	// Key 为世界 tile 坐标（非绘制位置）；PreSceneUpdate 根据当前 CenterTile 重算绘制位置，越界跳过
	TArray<TPair<FIntVector, FTextureRHIRef>> NeedUpdateTextureResources;
	TArray<TPair<FIntVector, FTextureRHIRef>> NeedUpdateESMTextureResources;
	FTextureRHIRef ESM_GlobalOfflineHeightMapRHI;
	TRefCountPtr<IPooledRenderTarget> HeightMapRT;
	TRefCountPtr<IPooledRenderTarget> ESMHeightMapRT;
};

class FOfflineHeightMapSceneUpdater : public ISceneExtensionUpdater
{
	DECLARE_SCENE_EXTENSION_UPDATER(FOfflineHeightMapSceneUpdater, FOfflineHeightMapSceneExtension);

	void PreSceneUpdate(FRDGBuilder& GraphBuilder, const FScenePreUpdateChangeSet& ChangeSet) override;

public:
	FOfflineHeightMapSceneUpdater(FOfflineHeightMapSceneExtension* InSceneData) : SceneData(InSceneData) {}

private:
	FOfflineHeightMapSceneExtension* SceneData = nullptr;
};

class FOfflineHeightMapSceneRenderer : public ISceneExtensionRenderer
{
	DECLARE_SCENE_EXTENSION_RENDERER(FOfflineHeightMapSceneRenderer, FOfflineHeightMapSceneExtension);

public:
	FOfflineHeightMapSceneRenderer(FSceneRendererBase& InSceneRenderer, FOfflineHeightMapSceneExtension* InSceneData) : ISceneExtensionRenderer(InSceneRenderer), SceneData(InSceneData) {}

	void UpdateSceneUniformBuffer(FRDGBuilder& GraphBuilder, FSceneUniformBuffer& Buffer) override;

private:
	FOfflineHeightMapSceneExtension* SceneData = nullptr;
};