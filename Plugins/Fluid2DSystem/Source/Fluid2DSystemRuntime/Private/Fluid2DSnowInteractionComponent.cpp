#include "Fluid2DSnowInteractionComponent.h"
#include "Fluid2DSubsystem.h"
#include "Fluid2DFieldSceneExtension.h"
#include "OfflineHeightMapActor.h"
#include "Components/MeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "ScenePrivate.h"
#include "TextureResource.h"

void UFluid2DSnowInteractionComponent::BeginPlay()
{
	Super::BeginPlay();
	if (auto* System = GetWorld()->GetSubsystem<UFluid2DSubsystem>())
		System->RegisterSnowSource(this);
}

void UFluid2DSnowInteractionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* System = GetWorld()->GetSubsystem<UFluid2DSubsystem>())
		System->UnregisterSnowSource(this);
	Super::EndPlay(Reason);
}

void UFluid2DSubsystem::RegisterSnowSource(UFluid2DSnowInteractionComponent* Source)
{
	SnowSources.AddUnique(Source);
}

void UFluid2DSubsystem::UnregisterSnowSource(UFluid2DSnowInteractionComponent* Source)
{
	SnowSources.Remove(Source);
}

void UFluid2DSubsystem::ReleaseSnowCapture()
{
	if (IsValid(SnowCapture))
		SnowCapture->DestroyComponent();
	SnowCapture = nullptr;
	GroundLoad.Reset();
	SnowGround.Reset();
}

void UFluid2DSubsystem::UpdateSnowCapture()
{
	UWorld* World = GetWorld();
	if (!World->IsGameWorld() || !World->Scene || World->GetNetMode() == NM_DedicatedServer ||
		!FluidConfig.IsSolverTypeEnabled(EFluidSolverType::SnowDeformation))
	{
		ReleaseSnowCapture();
		return;
	}

	if (!SnowGround.IsValid())
	{
		ReleaseSnowCapture();
		for (TActorIterator<AOfflineHeightMapActor> It(World); It; ++It)
		{
			if (It->GlobalOfflineHeightMap.IsNull() || It->SubTexture.IsEmpty())
				continue;
			// SynthesizeGlobalHeightMap packs the full tile rectangle, including blank tiles.
			FIntPoint MinTile(MAX_int32, MAX_int32), MaxTile(MIN_int32, MIN_int32);
			for (const auto& Tile : It->SubTexture)
			{
				const FIntPoint XY(Tile.Key.X, Tile.Key.Y);
				MinTile = MinTile.ComponentMin(XY);
				MaxTile = MaxTile.ComponentMax(XY);
			}
			int32 Units, Pixels;
			It->GetOfflineHeightMapParameters(Units, Pixels);
			const FVector2f Count(MaxTile.X - MinTile.X + 1, MaxTile.Y - MinTile.Y + 1);
			const float TileSize = FMath::Max(1, Units * Pixels);
			GroundUV = FVector4f(1.f / (Count.X * TileSize), 1.f / (Count.Y * TileSize),
				-MinTile.X / Count.X, -MinTile.Y / Count.Y);
			SnowGround = *It;
			GroundLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(It->GlobalOfflineHeightMap.ToSoftObjectPath());
			break;
		}
	}
	if (!SnowGround.IsValid())
		return;
	UTexture2D* Ground = SnowGround->GlobalOfflineHeightMap.Get();
	if (!Ground || !Ground->GetResource())
		return;

	const auto& Config = FluidConfig.SnowDeformation;
	const int32 Size = FMath::Max(1, Config.GridSize);
	const float Width = FMath::Max(1.f, Config.WorldSize);
	const double Cell = double(Width) / Size;
	const FVector Focus = GetSampleLocation();
	const FVector2f Center(FMath::GridSnap(Focus.X, Cell), FMath::GridSnap(Focus.Y, Cell));
	if (!IsValid(SnowCapture))
	{
		SnowCapture = NewObject<USceneCaptureComponent2D>(World->GetWorldSettings(), NAME_None, RF_Transient);
		SnowCapture->bCaptureEveryFrame = false;
		SnowCapture->bCaptureOnMovement = false;
		SnowCapture->ProjectionType = ECameraProjectionMode::Orthographic;
		SnowCapture->bAutoCalculateOrthoPlanes = false;
		SnowCapture->bUpdateOrthoPlanes = false;
		SnowCapture->CaptureSource = SCS_SceneDepth;
		SnowCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
		SnowCapture->ShowFlags.SetTemporalAA(false);
		SnowCapture->ShowFlags.SetPostProcessing(false);
		SnowCapture->RegisterComponentWithWorld(World);
	}

	SnowCapture->ClearShowOnlyComponents();
	double Bottom = TNumericLimits<double>::Max();
	double Top = -Bottom;
	for (const auto& Source : SnowSources)
	{
		if (!Source.IsValid() || !Source->GetOwner())
			continue;
		TInlineComponentArray<UMeshComponent*> Meshes(Source->GetOwner());
		for (UMeshComponent* Mesh : Meshes)
		{
			if (!Mesh->IsRegistered() || !Mesh->IsVisible() ||
				(!Source->MeshTag.IsNone() && !Mesh->ComponentHasTag(Source->MeshTag)))
				continue;
			const FBox Box = Mesh->Bounds.GetBox();
			if (Box.Min.X > Center.X + Width/2 || Box.Max.X < Center.X - Width/2 ||
				Box.Min.Y > Center.Y + Width/2 || Box.Max.Y < Center.Y - Width/2)
				continue;
			SnowCapture->ShowOnlyComponent(Mesh);
			Bottom = FMath::Min(Bottom, Box.Min.Z);
			Top = FMath::Max(Top, Box.Max.Z);
		}
	}

	FFluid2DFieldSceneExtension::FSnowFrame Frame;
	Frame.Center = Center;
	Frame.GroundUV = GroundUV;
	const FBox Bounds = SnowGround->GetOfflineHeightMapSavedCaptureBounds();
	Frame.HeightRange = FVector2f(Bounds.Min.Z, Bounds.Max.Z);
	FTextureRenderTargetResource* Target = nullptr;
	if (Bottom < TNumericLimits<double>::Max())
	{
		if (!SnowCapture->TextureTarget || SnowCapture->TextureTarget->SizeX != Size)
		{
			auto* RT = NewObject<UTextureRenderTarget2D>(SnowCapture);
			RT->InitCustomFormat(Size, Size, PF_R32_FLOAT, true);
			SnowCapture->TextureTarget = RT;
		}
		Frame.CaptureZ = float(Bottom - 100.0);
		// Restrict the ortho depth range for centimetre-scale contacts.
		Frame.FarDepth = float(Top - Bottom + 200.0) + Width;
		SnowCapture->MaxViewDistanceOverride = Frame.FarDepth;
		SnowCapture->OrthoWidth = Width;
		SnowCapture->SetWorldLocationAndRotation(FVector(Center.X, Center.Y, Frame.CaptureZ), FRotator(90, 0, 90));
		SnowCapture->CaptureScene();
		Target = SnowCapture->TextureTarget->GameThread_GetRenderTargetResource();
	}

	// Queue after CaptureScene so the scene updater sees a matching origin and depth image.
	ENQUEUE_RENDER_COMMAND(SubmitSnowCapture)(
		[Scene = World->Scene, Frame, Target, Resource = Ground->GetResource()](FRHICommandListImmediate&) mutable
		{
			if (FScene* RenderScene = Scene->GetRenderScene())
			{
				if (auto* Extension = RenderScene->GetExtensionPtr<FFluid2DFieldSceneExtension>())
				{
					Frame.Ground = Resource->TextureRHI;
					if (Target)
						Frame.Depth = Target->GetRenderTargetTexture();
					Extension->PendingSnow = MoveTemp(Frame);
				}
			}
		});
}
