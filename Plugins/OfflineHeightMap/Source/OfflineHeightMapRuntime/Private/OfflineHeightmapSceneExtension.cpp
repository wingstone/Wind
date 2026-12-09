#include "OfflineHeightMapSceneExtension.h"
#include "OfflineHeightMapSubsystem.h"
#include "OfflineHeightMapShaders.h"
#include "ScenePrivate.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderTargetPool.h"
#include "TextureResource.h"

IMPLEMENT_SCENE_EXTENSION(FOfflineHeightMapSceneExtension);

static TAutoConsoleVariable<bool> CVarUseHeightMapRT(
	TEXT("r.OfflineHeightMapSubsystem.UseHeightMapRT"),
	true,
	TEXT("Whether OfflineHeightMapSubsystem use heightmap RT"),
	ECVF_Scalability | ECVF_RenderThreadSafe
);

bool FOfflineHeightMapSceneExtension::ShouldCreateExtension(FScene& InScene)
{
	check(IsInGameThread());

	auto System = UOfflineHeightMapSubsystem::GetSubsystem(InScene.GetWorld());

	return System != nullptr;
}

void FOfflineHeightMapSceneExtension::InitExtension(FScene& InScene)
{
	check(IsInGameThread());

	Scene = &InScene;
	UOfflineHeightMapSubsystem* SubSystem = UOfflineHeightMapSubsystem::GetSubsystem(Scene->GetWorld());
	SubSystem->ResetState();
}

ISceneExtensionUpdater* FOfflineHeightMapSceneExtension::CreateUpdater()
{
	return bEnable ? new FOfflineHeightMapSceneUpdater(this) : nullptr;
}

ISceneExtensionRenderer* FOfflineHeightMapSceneExtension::CreateRenderer(FSceneRendererBase& InSceneRenderer, const FEngineShowFlags& EngineShowFlags)
{
	return new FOfflineHeightMapSceneRenderer(InSceneRenderer, this);
}

void FOfflineHeightMapSceneExtension::ResetState_RenderThread(bool bNewEnable, bool bNewUseESM, float InWorldUnitsPerPixel, float InPixelsPerTile, float InTileLoadedPerSide, float InESMExponent, FBox InGlobalOfflineHeightMapBounds)
{
	check(IsInRenderingThread());

	bEnable = bNewEnable;
	bUseESM = bNewUseESM;
	WorldUnitsPerPixel = InWorldUnitsPerPixel;
	PixelsPerTile = InPixelsPerTile;
	TileLoadedPerSide = InTileLoadedPerSide;
	ESMExponent = InESMExponent;
	GlobalOfflineHeightMapCaptureBounds = InGlobalOfflineHeightMapBounds;

	CenterTileX = -1;
	CenterTileY = -1;

	HeightMapRT = nullptr;
	ESMHeightMapRT = nullptr;
	NeedUpdateTextureResources.Empty();
	NeedUpdateESMTextureResources.Empty();
	ESM_GlobalOfflineHeightMapRHI = nullptr;
}

void FOfflineHeightMapSceneExtension::SetCenterTile_RenderThread(int32 InCenterTileX, int32 InCenterTileY)
{
	check(IsInRenderingThread());

	CenterTileX = InCenterTileX;
	CenterTileY = InCenterTileY;
}

void FOfflineHeightMapSceneExtension::AppendNeedUpdateTextureResource_RenderThread(const TArray<TPair<FIntVector, FTextureResource*>>& LoadedTextureResources)
{
	check(IsInRenderingThread());

	// 立即提取 RHI 引用，避免后续 UTexture2D 被 GC 后底层 FTextureResource 已析构，render thread 悬空访问
	NeedUpdateTextureResources.Reserve(NeedUpdateTextureResources.Num() + LoadedTextureResources.Num());
	for (const TPair<FIntVector, FTextureResource*>& Pair : LoadedTextureResources)
	{
		FTextureRHIRef TextureRHI = (Pair.Value != nullptr) ? Pair.Value->GetTextureRHI() : nullptr;
		NeedUpdateTextureResources.Add({ Pair.Key, TextureRHI });
	}
}

void FOfflineHeightMapSceneExtension::AppendNeedUpdateESMTextureResource_RenderThread(const TArray<TPair<FIntVector, FTextureResource*>>& LoadedTextureResources)
{
	check(IsInRenderingThread());

	NeedUpdateESMTextureResources.Reserve(NeedUpdateESMTextureResources.Num() + LoadedTextureResources.Num());
	for (const TPair<FIntVector, FTextureResource*>& Pair : LoadedTextureResources)
	{
		FTextureRHIRef TextureRHI = (Pair.Value != nullptr) ? Pair.Value->GetTextureRHI() : nullptr;
		NeedUpdateESMTextureResources.Add({ Pair.Key, TextureRHI });
	}
}

void FOfflineHeightMapSceneExtension::SetESM_GlobalOfflineHeightMap_RenderThread(const FTextureRHIRef& InTextureRHI)
{
	check(IsInRenderingThread());

	ESM_GlobalOfflineHeightMapRHI = InTextureRHI;
}

void FOfflineHeightMapSceneUpdater::PreSceneUpdate(FRDGBuilder& GraphBuilder, const FScenePreUpdateChangeSet& ChangeSet)
{
	check(IsInRenderingThread());

	RDG_EVENT_SCOPE(GraphBuilder, "Update Offline Height Map");

	float PixelsPerTile = SceneData->PixelsPerTile;
	float TileLoadedPerSide = SceneData->TileLoadedPerSide;
	float PixelsPerSide = TileLoadedPerSide * SceneData->PixelsPerTile;
	float RTSize = TileLoadedPerSide * SceneData->PixelsPerTile;
	// 世界 tile 坐标 → 绘制位置（相对当前 CenterTile），越界跳过
	const int32 TileLoadedPerSideInt = (int32)TileLoadedPerSide;
	const int32 MinTileX = SceneData->CenterTileX - TileLoadedPerSideInt / 2;
	const int32 MinTileY = SceneData->CenterTileY - TileLoadedPerSideInt / 2;
	if (!SceneData->HeightMapRT.IsValid() || SceneData->HeightMapRT->GetDesc().GetSize().X != RTSize)
	{
		FPooledRenderTargetDesc RTDesc = FPooledRenderTargetDesc::Create2DDesc(
			FIntPoint(RTSize),
			PF_G16,
			FClearValueBinding::Black,
			TexCreate_None,
			TexCreate_ShaderResource | TexCreate_RenderTargetable,
			false
		);
		GRenderTargetPool.FindFreeElement(GraphBuilder.RHICmdList, RTDesc, SceneData->HeightMapRT, TEXT("OfflineHeightMap"));
		// Initialize the freshly allocated height map with a real CLEAR (EClear, clear value 0). It is accumulated across frames via ENoAction tile draws, so its first use must be a Clear/Discard/Copy on a NOT_ZEROED heap. Only runs on (re)allocation.
		{
			FRDGTextureRef InitHeightMapRT = GraphBuilder.RegisterExternalTexture(SceneData->HeightMapRT);
			FRenderTargetParameters* InitClearParams = GraphBuilder.AllocParameters<FRenderTargetParameters>();
			InitClearParams->RenderTargets[0] = FRenderTargetBinding(InitHeightMapRT, ERenderTargetLoadAction::EClear);
			GraphBuilder.AddPass(RDG_EVENT_NAME("InitClearOfflineHeightMap"), InitClearParams, ERDGPassFlags::Raster | ERDGPassFlags::NeverCull, [](FRDGAsyncTask, FRHICommandList&) {});
		}
	}
	auto OfflineHeightMapTexture = GraphBuilder.RegisterExternalTexture(SceneData->HeightMapRT, ERDGTextureFlags::MultiFrame);

	// Init global render staffs
	FGlobalShaderMap* GlobalShaderMap = GetGlobalShaderMap(SceneData->Scene->GetFeatureLevel());
	const TShaderMapRef<FDrawHeightMapTextureVS> VertexShader(GlobalShaderMap);
	const TShaderMapRef<FDrawHeightMapTexturePS> DrawTexturePixelShader(GlobalShaderMap);

	// draw tile
	if (SceneData->NeedUpdateTextureResources.Num() > 0)
	{
		for (int32 i = 0; i < SceneData->NeedUpdateTextureResources.Num(); i++)
		{
			const FTextureRHIRef& TextureRHI = SceneData->NeedUpdateTextureResources[i].Value;
			FScreenPassRenderTarget HeightMapScreenRT = FScreenPassRenderTarget(OfflineHeightMapTexture, ERenderTargetLoadAction::ENoAction);

			// vs
			FDrawHeightMapTextureVS::FParameters* VertexShaderParameters = GraphBuilder.AllocParameters<FDrawHeightMapTextureVS::FParameters>();
			// Key 为世界 tile 坐标，根据当前 CenterTile 重算绘制位置；越界的直接跳过
			const FIntVector TileWorldId = SceneData->NeedUpdateTextureResources[i].Key;
			const int32 DrawTileX = TileWorldId.X - MinTileX;
			const int32 DrawTileY = TileWorldId.Y - MinTileY;
			if (DrawTileX < 0 || DrawTileX >= TileLoadedPerSideInt || DrawTileY < 0 || DrawTileY >= TileLoadedPerSideInt)
			{
				continue;
			}
			VertexShaderParameters->Params0 = FVector4f(DrawTileX / TileLoadedPerSide, DrawTileY / TileLoadedPerSide, 0.0f, 1.0f / TileLoadedPerSide);

			// ps
			FDrawHeightMapTexturePS::FParameters* PixelShaderParameters = GraphBuilder.AllocParameters<FDrawHeightMapTexturePS::FParameters>();
			PixelShaderParameters->RenderTargets[0] = HeightMapScreenRT.GetRenderTargetBinding();
			PixelShaderParameters->DrawTexture = TextureRHI.IsValid() ? TextureRHI : GBlackTexture->GetTextureRHI();
			PixelShaderParameters->DrawTextureSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
					
			GraphBuilder.AddPass(
				RDG_EVENT_NAME("Draw tile %d", i),
				PixelShaderParameters,
				ERDGPassFlags::Raster,
				[VertexShader, VertexShaderParameters, DrawTexturePixelShader, PixelShaderParameters, PixelsPerSide](FRHICommandList& RHICmdList)
			{
				FGraphicsPipelineStateInitializer GraphicsPSOInit;
				RHICmdList.ApplyCachedRenderTargets(GraphicsPSOInit);
				RHICmdList.SetViewport(0.0f, 0.0f, 0.0f, PixelsPerSide, PixelsPerSide, 1.0f);

				GraphicsPSOInit.BlendState = TStaticBlendState<>::GetRHI();
				GraphicsPSOInit.RasterizerState = TStaticRasterizerState<>::GetRHI();
				GraphicsPSOInit.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
				GraphicsPSOInit.PrimitiveType = PT_TriangleList;
				GraphicsPSOInit.BoundShaderState.VertexDeclarationRHI = GFilterVertexDeclaration.VertexDeclarationRHI;
				GraphicsPSOInit.BoundShaderState.VertexShaderRHI = VertexShader.GetVertexShader();
				GraphicsPSOInit.BoundShaderState.PixelShaderRHI = DrawTexturePixelShader.GetPixelShader();
				SetGraphicsPipelineState(RHICmdList, GraphicsPSOInit, 0);

				SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), *VertexShaderParameters);
				SetShaderParameters(RHICmdList, DrawTexturePixelShader, DrawTexturePixelShader.GetPixelShader(), *PixelShaderParameters);

				RHICmdList.SetStreamSource(0, GScreenRectangleVertexBuffer.VertexBufferRHI, 0);

				RHICmdList.DrawIndexedPrimitive(
					GScreenRectangleIndexBuffer.IndexBufferRHI,
					/*BaseVertexIndex=*/ 0,
					/*MinIndex=*/ 0,
					/*NumVertices=*/ 4,
					/*StartIndex=*/ 0,
					/*NumPrimitives=*/ 2,
					/*NumInstances=*/ 1);
			});
		}

		SceneData->NeedUpdateTextureResources.Empty();
	}

	GraphBuilder.UseExternalAccessMode(OfflineHeightMapTexture, ERHIAccess::SRVMask, ERHIPipeline::All);

	// ESM tile RT
	if (!SceneData->ESMHeightMapRT.IsValid() || SceneData->ESMHeightMapRT->GetDesc().GetSize().X != RTSize)
	{
		FPooledRenderTargetDesc ESMRTDesc = FPooledRenderTargetDesc::Create2DDesc(
			FIntPoint(RTSize),
			PF_G16,
			FClearValueBinding::Black,
			TexCreate_None,
			TexCreate_ShaderResource | TexCreate_RenderTargetable,
			false
		);
		GRenderTargetPool.FindFreeElement(GraphBuilder.RHICmdList, ESMRTDesc, SceneData->ESMHeightMapRT, TEXT("ESM_OfflineHeightMap"));
		// Same as HeightMapRT: init the ESM height map with a real CLEAR before its ENoAction tile draws (NOT_ZEROED). Only runs on (re)allocation.
		{
			FRDGTextureRef InitESMHeightMapRT = GraphBuilder.RegisterExternalTexture(SceneData->ESMHeightMapRT);
			FRenderTargetParameters* InitClearESMParams = GraphBuilder.AllocParameters<FRenderTargetParameters>();
			InitClearESMParams->RenderTargets[0] = FRenderTargetBinding(InitESMHeightMapRT, ERenderTargetLoadAction::EClear);
			GraphBuilder.AddPass(RDG_EVENT_NAME("InitClearESMOfflineHeightMap"), InitClearESMParams, ERDGPassFlags::Raster | ERDGPassFlags::NeverCull, [](FRDGAsyncTask, FRHICommandList&) {});
		}
	}
	auto ESMOfflineHeightMapTexture = GraphBuilder.RegisterExternalTexture(SceneData->ESMHeightMapRT, ERDGTextureFlags::MultiFrame);

	// draw ESM tile
	if (SceneData->NeedUpdateESMTextureResources.Num() > 0)
	{
		for (int32 i = 0; i < SceneData->NeedUpdateESMTextureResources.Num(); i++)
		{
			const FTextureRHIRef& TextureRHI = SceneData->NeedUpdateESMTextureResources[i].Value;
			FScreenPassRenderTarget ESMHeightMapScreenRT = FScreenPassRenderTarget(ESMOfflineHeightMapTexture, ERenderTargetLoadAction::ENoAction);

			// vs
			FDrawHeightMapTextureVS::FParameters* ESMVertexShaderParameters = GraphBuilder.AllocParameters<FDrawHeightMapTextureVS::FParameters>();
			// Key 为世界 tile 坐标，根据当前 CenterTile 重算绘制位置；越界的直接跳过
			const FIntVector ESMTileWorldId = SceneData->NeedUpdateESMTextureResources[i].Key;
			const int32 DrawTileX = ESMTileWorldId.X - MinTileX;
			const int32 DrawTileY = ESMTileWorldId.Y - MinTileY;
			if (DrawTileX < 0 || DrawTileX >= TileLoadedPerSideInt || DrawTileY < 0 || DrawTileY >= TileLoadedPerSideInt)
			{
				continue;
			}
			ESMVertexShaderParameters->Params0 = FVector4f(DrawTileX / TileLoadedPerSide, DrawTileY / TileLoadedPerSide, 0.0f, 1.0f / TileLoadedPerSide);

			// ps
			FDrawHeightMapTexturePS::FParameters* ESMPixelShaderParameters = GraphBuilder.AllocParameters<FDrawHeightMapTexturePS::FParameters>();
			ESMPixelShaderParameters->RenderTargets[0] = ESMHeightMapScreenRT.GetRenderTargetBinding();
			ESMPixelShaderParameters->DrawTexture = TextureRHI.IsValid() ? TextureRHI : GBlackTexture->GetTextureRHI();
			ESMPixelShaderParameters->DrawTextureSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();

			GraphBuilder.AddPass(
				RDG_EVENT_NAME("Draw ESM tile %d", i),
				ESMPixelShaderParameters,
				ERDGPassFlags::Raster,
				[VertexShader, ESMVertexShaderParameters, DrawTexturePixelShader, ESMPixelShaderParameters, PixelsPerSide](FRHICommandList& RHICmdList)
			{
				FGraphicsPipelineStateInitializer GraphicsPSOInit;
				RHICmdList.ApplyCachedRenderTargets(GraphicsPSOInit);
				RHICmdList.SetViewport(0.0f, 0.0f, 0.0f, PixelsPerSide, PixelsPerSide, 1.0f);

				GraphicsPSOInit.BlendState = TStaticBlendState<>::GetRHI();
				GraphicsPSOInit.RasterizerState = TStaticRasterizerState<>::GetRHI();
				GraphicsPSOInit.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
				GraphicsPSOInit.PrimitiveType = PT_TriangleList;
				GraphicsPSOInit.BoundShaderState.VertexDeclarationRHI = GFilterVertexDeclaration.VertexDeclarationRHI;
				GraphicsPSOInit.BoundShaderState.VertexShaderRHI = VertexShader.GetVertexShader();
				GraphicsPSOInit.BoundShaderState.PixelShaderRHI = DrawTexturePixelShader.GetPixelShader();
				SetGraphicsPipelineState(RHICmdList, GraphicsPSOInit, 0);

				SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), *ESMVertexShaderParameters);
				SetShaderParameters(RHICmdList, DrawTexturePixelShader, DrawTexturePixelShader.GetPixelShader(), *ESMPixelShaderParameters);

				RHICmdList.SetStreamSource(0, GScreenRectangleVertexBuffer.VertexBufferRHI, 0);

				RHICmdList.DrawIndexedPrimitive(
					GScreenRectangleIndexBuffer.IndexBufferRHI,
					/*BaseVertexIndex=*/ 0,
					/*MinIndex=*/ 0,
					/*NumVertices=*/ 4,
					/*StartIndex=*/ 0,
					/*NumPrimitives=*/ 2,
					/*NumInstances=*/ 1);
			});
		}
		SceneData->NeedUpdateESMTextureResources.Empty();
	}

	GraphBuilder.UseExternalAccessMode(ESMOfflineHeightMapTexture, ERHIAccess::SRVMask, ERHIPipeline::All);
}

BEGIN_SHADER_PARAMETER_STRUCT(FOfflineHeightMapParameters, OFFLINEHEIGHTMAPRUNTIME_API)
	SHADER_PARAMETER(FVector4f, UVScaleOffset)
	SHADER_PARAMETER(FVector4f, DepthScaleOffset)
	SHADER_PARAMETER(FVector4f, HeightMapSizeAndInv)
	SHADER_PARAMETER(FVector4f, AdditionalParams)	// x: ESMExponent, y: CaptureRange, z: OpenESM, w: reserved
	SHADER_PARAMETER_RDG_TEXTURE_SRV(Texture2D, OfflineHeightMapTexture)
	SHADER_PARAMETER_SAMPLER(SamplerState, OfflineHeightMapTextureSampler)
	SHADER_PARAMETER_RDG_TEXTURE_SRV(Texture2D, ESM_OfflineHeightMapTexture)
	SHADER_PARAMETER_SAMPLER(SamplerState, ESM_OfflineHeightMapTextureSampler)
	SHADER_PARAMETER(FVector4f, GlobalOfflineHeightMapScaleOffset)
	SHADER_PARAMETER(FVector4f, GlobalOfflineHeightMapSizeAndInv)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, ESM_GlobalOfflineHeightMapTexture)
	SHADER_PARAMETER_SAMPLER(SamplerState, ESM_GlobalOfflineHeightMapTextureSampler)

END_SHADER_PARAMETER_STRUCT()

DECLARE_SCENE_UB_STRUCT(FOfflineHeightMapParameters, OfflineHeightMap, OFFLINEHEIGHTMAPRUNTIME_API)

namespace OfflineHeightMap
{
	static void GetDefaultParameters(FOfflineHeightMapParameters& OutParameters, FRDGBuilder& GraphBuilder)
	{
		OutParameters.UVScaleOffset = FVector4f::One();
		OutParameters.DepthScaleOffset = FVector4f::One();
		OutParameters.HeightMapSizeAndInv = FVector4f::One();
		OutParameters.AdditionalParams = FVector4f(80.0f, 1000.0f, 0, 0);
		OutParameters.OfflineHeightMapTexture = GraphBuilder.CreateSRV(GSystemTextures.GetBlackDummy(GraphBuilder));
		OutParameters.OfflineHeightMapTextureSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
		OutParameters.ESM_OfflineHeightMapTexture = GraphBuilder.CreateSRV(GSystemTextures.GetBlackDummy(GraphBuilder));
		OutParameters.ESM_OfflineHeightMapTextureSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
		OutParameters.GlobalOfflineHeightMapScaleOffset = FVector4f::One();
		OutParameters.GlobalOfflineHeightMapSizeAndInv = FVector4f::One();
		OutParameters.ESM_GlobalOfflineHeightMapTexture = GSystemTextures.GetBlackDummy(GraphBuilder);
		OutParameters.ESM_GlobalOfflineHeightMapTextureSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
	}
}

IMPLEMENT_SCENE_UB_STRUCT(FOfflineHeightMapParameters, OfflineHeightMap, OfflineHeightMap::GetDefaultParameters);

void FOfflineHeightMapSceneRenderer::UpdateSceneUniformBuffer(FRDGBuilder& GraphBuilder, FSceneUniformBuffer& Buffer)
{
	check(IsInRenderingThread());

	if (!SceneData->bEnable) return;

	FOfflineHeightMapParameters Parameters;

	int32 TileSizeInWorld = SceneData->WorldUnitsPerPixel * SceneData->PixelsPerTile;
	float TwiceTileSizeInWorld = TileSizeInWorld * 2.0f;
	float FourthTileSizeInWorld = TileSizeInWorld * 4.0f;
	float InvFourthTileSizeInWorld = 1.0f / FourthTileSizeInWorld;
	float b = (TwiceTileSizeInWorld - SceneData->CenterTileX * TileSizeInWorld) * InvFourthTileSizeInWorld;
	float a = (TwiceTileSizeInWorld - SceneData->CenterTileY * TileSizeInWorld) * InvFourthTileSizeInWorld;
	float FourthTilePixels = SceneData->PixelsPerTile * 4.0f;
	float InvFourthTilePixels = 1.0f / FourthTilePixels;

	Parameters.UVScaleOffset.Set(InvFourthTileSizeInWorld, InvFourthTileSizeInWorld, b, a);
	float ZRange = FMath::Max(SceneData->GlobalOfflineHeightMapCaptureBounds.Max.Z - SceneData->GlobalOfflineHeightMapCaptureBounds.Min.Z, 0.0001f);
	float OcclusionCaptureHeight = SceneData->GlobalOfflineHeightMapCaptureBounds.Max.Z / ZRange;
	Parameters.DepthScaleOffset.Set(-1.0f / ZRange, OcclusionCaptureHeight, 0, 0);
	Parameters.HeightMapSizeAndInv.Set(FourthTilePixels, FourthTilePixels, InvFourthTilePixels, InvFourthTilePixels);
	Parameters.AdditionalParams = FVector4f(SceneData->ESMExponent, ZRange, SceneData->bUseESM ? 1.0f : 0.0f, 0);

	if (CVarUseHeightMapRT.GetValueOnRenderThread() && SceneData->HeightMapRT.IsValid())
	{
		Parameters.OfflineHeightMapTexture = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalTexture(SceneData->HeightMapRT));
	}
	else
	{
		Parameters.OfflineHeightMapTexture = GraphBuilder.CreateSRV(GSystemTextures.GetBlackDummy(GraphBuilder));
	}
	Parameters.OfflineHeightMapTextureSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();

	// ESM tiled height map
	if (CVarUseHeightMapRT.GetValueOnRenderThread() && SceneData->ESMHeightMapRT.IsValid())
	{
		Parameters.ESM_OfflineHeightMapTexture = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalTexture(SceneData->ESMHeightMapRT));
	}
	else
	{
		Parameters.ESM_OfflineHeightMapTexture = GraphBuilder.CreateSRV(GSystemTextures.GetBlackDummy(GraphBuilder));
	}
	Parameters.ESM_OfflineHeightMapTextureSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();

	// Global offline height map
	auto BoundsSize = SceneData->GlobalOfflineHeightMapCaptureBounds.GetSize();
	if (BoundsSize.X > 0 && BoundsSize.Y > 0)
	{
		Parameters.GlobalOfflineHeightMapScaleOffset.Set(1.0f / BoundsSize.X, 1.0f / BoundsSize.Y, -SceneData->GlobalOfflineHeightMapCaptureBounds.Min.X / BoundsSize.X, -SceneData->GlobalOfflineHeightMapCaptureBounds.Min.Y / BoundsSize.Y);
	}
	else
	{
		Parameters.GlobalOfflineHeightMapScaleOffset = FVector4f::One();
	}

	if (SceneData->ESM_GlobalOfflineHeightMapRHI.IsValid())
	{
		auto TextureSize = SceneData->ESM_GlobalOfflineHeightMapRHI->GetSizeXY();
		Parameters.GlobalOfflineHeightMapSizeAndInv.Set(TextureSize.X, TextureSize.Y, 1.0f / TextureSize.X, 1.0f / TextureSize.Y);
		Parameters.ESM_GlobalOfflineHeightMapTexture = RegisterExternalTexture(GraphBuilder, SceneData->ESM_GlobalOfflineHeightMapRHI, TEXT("ESM_GlobalOfflineHeightMap"), ERDGTextureFlags::SkipTracking);
	}
	else
	{
		Parameters.ESM_GlobalOfflineHeightMapTexture = GSystemTextures.GetBlackDummy(GraphBuilder);
		Parameters.GlobalOfflineHeightMapSizeAndInv = FVector4f::One();
	}
	Parameters.ESM_GlobalOfflineHeightMapTextureSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();


	Buffer.Set(SceneUB::OfflineHeightMap, Parameters);
}
