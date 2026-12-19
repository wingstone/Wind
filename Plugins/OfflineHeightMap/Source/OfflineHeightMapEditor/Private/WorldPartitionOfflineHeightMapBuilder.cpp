#include "WorldPartitionOfflineHeightMapBuilder.h"

#include "Engine/World.h"
#include "CoreMinimal.h"
#include "AssetCompilingManager.h"
#include "ContentStreaming.h"
#include "NavigationSystem.h"
#include "Async/ParallelFor.h"
#include "Factories/TextureFactory.h"
#include "Logging/LogMacros.h"
#include "Misc/CommandLine.h"
#include "Navmesh/RecastNavMesh.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectHash.h"
#include "WorldPartition/WorldPartition.h"
#include "WorldPartition/WorldPartitionHelpers.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/SceneCapture2D.h"
#include "Components/SceneCaptureComponent2D.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Misc/Paths.h"
#include "PackageSourceControlHelper.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "WorldPartition/WorldPartitionActorDescInstance.h"
// #include "WorldPartition/NavigationData/NavigationDataChunkActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogWorldPartitionOfflineHeightMapBuilder, All, All);

namespace
{
	FBox CollectWorldBounds(UWorld* World, float MinActorExtent)
	{
		FBox Bounds(ForceInit);

		if (UWorldPartition* WorldPartition = World ? World->GetWorldPartition() : nullptr)
		{
			FWorldPartitionHelpers::ForEachActorDescInstance(WorldPartition, [&Bounds, MinActorExtent](const FWorldPartitionActorDescInstance* ActorDescInstance)
			{
				const FBox ActorBounds = ActorDescInstance->GetEditorBounds();
				if (ActorBounds.IsValid && ActorBounds.GetExtent().GetAbsMax() >= MinActorExtent)
				{
					Bounds += ActorBounds;
				}
				return true;
			});
		}
		else if (World)
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				const AActor* Actor = *It;
				if (Actor == nullptr || Actor->IsA<AWorldSettings>() || Actor->IsA<AOfflineHeightMapActor>())
				{
					continue;
				}

				const FBox ActorBounds = Actor->GetComponentsBoundingBox(true);
				if (ActorBounds.IsValid && ActorBounds.GetExtent().GetAbsMax() >= MinActorExtent)
				{
					Bounds += ActorBounds;
				}
			}
		}

		return Bounds;
	}

	// Fallback for worlds without navmesh bounds: union of actor bounds, ignoring actors smaller than the threshold unless nothing is left.
	FBox GetWorldCaptureBounds(UWorld* World, float BoundsSizeThreshold)
	{
		FBox Bounds = CollectWorldBounds(World, BoundsSizeThreshold);
		if (!Bounds.IsValid)
		{
			Bounds = CollectWorldBounds(World, 0.f);
		}
		return Bounds;
	}

	bool GetWorldNavMeshBounds(UWorld* World, FBox& OutBounds)
	{
		const UNavigationSystemV1* NavigationSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		if (NavigationSystem == nullptr)
		{
			return false;
		}

		OutBounds = NavigationSystem->GetNavigableWorldBounds();
		return OutBounds.IsValid != 0;
	}
}

UWorldPartitionOfflineHeightMapBuilder::UWorldPartitionOfflineHeightMapBuilder(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

float FWorldPartitionOfflineHeightMapHelper::BoundsSizeThreshold = 6400.f;

const FSoftObjectPath FWorldPartitionOfflineHeightMapHelper::WhiteTexturePath(TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));

AOfflineHeightMapActor* FWorldPartitionOfflineHeightMapHelper::GetOfflineHeightMapActor(UWorld* World)
{
	ULevel* PersistentLevel = World->PersistentLevel;
	check(PersistentLevel);

	for (auto Actor : PersistentLevel->Actors)
	{
		if (Actor && Actor->IsA<AOfflineHeightMapActor>())
		{
			return Cast<AOfflineHeightMapActor>(Actor);
		}
	}

	return nullptr;
}

void FWorldPartitionOfflineHeightMapHelper::CalTopViewOfWorld(FMatrix& OutProjectionMatrix, const FBox& WorldBox, uint32 ViewportWidth, uint32 ViewportHeight)
{
	const FVector Origin = WorldBox.GetCenter();

	FVector2D WorldSizeMin2D(WorldBox.Min.X, WorldBox.Min.Y);
	FVector2D WorldSizeMax2D(WorldBox.Max.X, WorldBox.Max.Y);

	FVector2D WorldSize2D = (WorldSizeMax2D - WorldSizeMin2D);
	WorldSize2D.X = FMath::Abs(WorldSize2D.X);
	WorldSize2D.Y = FMath::Abs(WorldSize2D.Y);
	const bool bUseXAxis = (WorldSize2D.X / WorldSize2D.Y) > 1.f;
	const float WorldAxisSize = bUseXAxis ? WorldSize2D.X : WorldSize2D.Y;
	const uint32 ViewportAxisSize = bUseXAxis ? ViewportWidth : ViewportHeight;
	const float OrthoZoom = WorldAxisSize / ViewportAxisSize / 2.f;
	const float OrthoWidth = FMath::Max(1.f, ViewportWidth * OrthoZoom);
	const float OrthoHeight = FMath::Max(1.f, ViewportHeight * OrthoZoom);

	const double ZOffset = UE_FLOAT_HUGE_DISTANCE / 2.0;
	OutProjectionMatrix = FReversedZOrthoMatrix(
		OrthoWidth,
		OrthoHeight,
		0.5f / ZOffset,
		ZOffset
	);

	ensureMsgf(!OutProjectionMatrix.ContainsNaN(), TEXT("Nans found on ProjectionMatrix"));
	if (OutProjectionMatrix.ContainsNaN())
	{
		OutProjectionMatrix.SetIdentity();
	}
}

void FWorldPartitionOfflineHeightMapHelper::CaptureSceneToTexture(UWorld* InWorld, uint32 InTargetSizeX, uint32 InTargetSizeY, UTexture2D*& InOuterForTexture, const FBox& InBounds, ESceneCaptureSource InCaptureSource, uint32 InNumWarmupFrames, bool InCustomProjectionMatrix, const FEngineShowFlags& InShowFlags, const TMap<FString, bool>& TagVisibility)
{
	if (InOuterForTexture == nullptr)
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("CaptureSceneToTexture: InOuterForTexture is null, a new texture need be created."));
		return;
	}
	// Before capturing the scene, make sure all assets are finished compiling
	FAssetCompilingManager::Get().FinishAllCompilation();

	//Calculate Projection matrix based on world bounds.
	FMatrix ProjectionMatrix;
	CalTopViewOfWorld(ProjectionMatrix, InBounds, InTargetSizeX, InTargetSizeY);

	//Using SceneCapture Actor capture the scene to buffer
	UTextureRenderTarget2D* RenderTargetTexture = NewObject<UTextureRenderTarget2D>();
	RenderTargetTexture->ClearColor = FLinearColor::Transparent;
	RenderTargetTexture->InitCustomFormat(InTargetSizeX, InTargetSizeY, PF_R32_FLOAT, false);
	RenderTargetTexture->UpdateResourceImmediate(true);

	FActorSpawnParameters SpawnInfo;
	SpawnInfo.ObjectFlags |= RF_Transient;
	FVector CaptureActorLocation = FVector(InBounds.GetCenter().X, InBounds.GetCenter().Y, InBounds.GetCenter().Z + InBounds.GetExtent().Z);
	FRotator CaptureActorRotation = FRotator(-90.f, 0.f, -90.f);
	ASceneCapture2D* CaptureActor = InWorld->SpawnActor<ASceneCapture2D>(CaptureActorLocation, CaptureActorRotation, SpawnInfo);
	auto CaptureComponent = CaptureActor->GetCaptureComponent2D();
	CaptureComponent->TextureTarget = RenderTargetTexture;
	CaptureComponent->ProjectionType = ECameraProjectionMode::Orthographic;
	CaptureComponent->CaptureSource = InCaptureSource;
	CaptureComponent->OrthoWidth = InBounds.GetSize().X;
	if (InCustomProjectionMatrix)
	{
		CaptureComponent->bUseCustomProjectionMatrix = true;
		CaptureComponent->CustomProjectionMatrix = ProjectionMatrix;
	}
	else
	{
		CaptureComponent->bUseCustomProjectionMatrix = false;
	}
	CaptureComponent->bCaptureEveryFrame = false;
	CaptureComponent->bCaptureOnMovement = false;

	// Apply ShowFlags from actor configuration
	CaptureComponent->ShowFlags = InShowFlags;

	// World Partition can load different actors for each capture.
	TSet<FName> HiddenTags;
	for (const auto& Entry : TagVisibility)
	{
		if (!Entry.Value && !Entry.Key.IsEmpty())
		{
			HiddenTags.Add(FName(*Entry.Key));
		}
	}
	if (!HiddenTags.IsEmpty())
	{
		for (TActorIterator<AActor> It(InWorld); It; ++It)
		{
			if (It->Tags.ContainsByPredicate([&HiddenTags](FName Tag) { return HiddenTags.Contains(Tag); }))
			{
				CaptureComponent->HiddenActors.Add(*It);
			}
		}
	}

	// Disable vignetting, otherwise we'll see it as a pattern between each captured tiles
	CaptureComponent->PostProcessSettings.bOverride_VignetteIntensity = true;
	CaptureComponent->PostProcessSettings.VignetteIntensity = 0.0f;

	for (uint32 i = 0; i < InNumWarmupFrames; i++)
	{
		CaptureComponent->CaptureScene();
	}

	CaptureComponent->CaptureScene();

	InWorld->DestroyActor(CaptureActor);
	CaptureActor = nullptr;

	//Update the output texture
	FText ErrorMessage;
	if (!RenderTargetTexture->UpdateTexture(InOuterForTexture, CTF_Default, /*InAlphaOverride = */nullptr, /*InTextureChangingDelegate =*/ [](UTexture*) {}, &ErrorMessage))
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Error, TEXT("Couldn't copy render target to internal texture: %s"), *ErrorMessage.ToString());
	}
}

void FWorldPartitionOfflineHeightMapHelper::CreateHeightTexture(UWorld* World, UTexture2D*& HeightMapTexture, float SizeX, float SizeY, FString PackageName, UPackage*& Package)
{
	FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	Package = CreatePackage(*PackageName);
	if (!Package->IsFullyLoaded())
	{
		Package->FullyLoad();
	}
	HeightMapTexture = NewObject<UTexture2D>(Package, *FPackageName::GetLongPackageAssetName(PackageName), RF_Public | RF_Standalone);
	if (!HeightMapTexture)
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Error, TEXT("Failed to create FileMediaSource asset %s"), *PackageName);
	}

	HeightMapTexture->PreEditChange(nullptr);
	HeightMapTexture->Source.Init(SizeX, SizeY, 1, 1, TSF_R32F);
	HeightMapTexture->SRGB = false;
	HeightMapTexture->CompressionSettings = TC_SingleFloat;
	HeightMapTexture->MipGenSettings = TMGS_NoMipmaps;
	HeightMapTexture->Filter = TextureFilter::TF_Nearest;
}

void FWorldPartitionOfflineHeightMapHelper::CreateHeightTextureAsset(UWorld* World, UTexture2D* HeightMapTexture, UPackage* Package)
{
	// Make sure all assets and textures are ready
	FAssetCompilingManager::Get().FinishAllCompilation();

	// Reading from RenderTarget will modify the texture settings, reset them here
	HeightMapTexture->SRGB = false;
	HeightMapTexture->CompressionSettings = (HeightMapTexture->Source.GetFormat() == TSF_G16) ? TC_Grayscale : TC_SingleFloat;
	HeightMapTexture->MipGenSettings = TMGS_NoMipmaps;
	HeightMapTexture->Filter = TextureFilter::TF_Nearest;
	// Mark dirty and register the asset with the asset registry
	HeightMapTexture->PostEditChange();
	HeightMapTexture->SetDeterministicLightingGuid(); // ADD BY lihuanyu@kuaishou.com: Stabilize generated height texture lighting GUID
	FAssetRegistryModule::AssetCreated(HeightMapTexture);

	// Save the package
	HeightMapTexture->MarkPackageDirty();
	FString PackageFileName = SourceControlHelpers::PackageFilename(Package);
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.SaveFlags = SAVE_None;
	if (!UPackage::SavePackage(Package, HeightMapTexture, *PackageFileName, SaveArgs))
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Error, TEXT("Failed to save offline height map asset"));
	}
	else
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("Save offline height map asset success"));
	}
}

void FWorldPartitionOfflineHeightMapHelper::NormalizeHeightMapTexture(UTexture2D* HeightMapTexture, float GlobalMin, float GlobalMax)
{
	if (!HeightMapTexture)
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("NormalizeHeightMapTexture: Invalid texture, skip."));
		return;
	}

	// Cancel any in-flight async texture compilation before modifying source data,
	// otherwise modifying a texture still in postcompilation will trigger a Fatal.
	HeightMapTexture->PreEditChange(nullptr);

	const int32 Width = HeightMapTexture->Source.GetSizeX();
	const int32 Height = HeightMapTexture->Source.GetSizeY();
	const int32 TotalPixels = Width * Height;

	float* Data = (float*)HeightMapTexture->Source.LockMip(0);
	if (!Data)
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("NormalizeHeightMapTexture: Failed to lock mip data."));
		return;
	}

	const float Range = GlobalMax - GlobalMin;
	if (Range <= 0.f)
	{
		FMemory::Memzero(Data, TotalPixels * sizeof(float));
	}
	else
	{
		const float InvRange = 1.f / Range;
		for (int32 i = 0; i < TotalPixels; ++i)
		{
			Data[i] = FMath::Clamp((Data[i] - GlobalMin) * InvRange, 0.f, 1.f);
		}
	}

	HeightMapTexture->Source.UnlockMip(0);
}

void FWorldPartitionOfflineHeightMapHelper::NormalizeAllTileTextures(AOfflineHeightMapActor* Actor)
{
	if (!Actor || Actor->SubTexture.Num() == 0)
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("NormalizeAllTileTextures: No tiles to normalize."));
		return;
	}

	// First pass: find global min/max across all tiles
	// Only consider depth values within capture bounds Z range
	FBox Bounds = Actor->GetOfflineHeightMapSavedCaptureBounds();
	float CaptureZRange = Bounds.Max.Z - Bounds.Min.Z;
	float GlobalMin = TNumericLimits<float>::Max();
	float GlobalMax = TNumericLimits<float>::Lowest();
	for (const auto& Pair : Actor->SubTexture)
	{
		UTexture2D* Tex = Pair.Value.Get();
		if (!Tex) Tex = Pair.Value.LoadSynchronous();
		if (!Tex) continue;

		const int32 TotalPixels = Tex->Source.GetSizeX() * Tex->Source.GetSizeY();
		const float* Data = (const float*)Tex->Source.LockMipReadOnly(0);
		if (!Data)
		{
			continue;
		}
		for (int32 i = 0; i < TotalPixels; ++i)
		{
			if (Data[i] >= 0.f && Data[i] <= CaptureZRange)
			{
				GlobalMin = FMath::Min(GlobalMin, Data[i]);
				GlobalMax = FMath::Max(GlobalMax, Data[i]);
			}
		}
		Tex->Source.UnlockMip(0);
	}

	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("NormalizeAllTileTextures: GlobalMin=%.2f, GlobalMax=%.2f across %d tiles"), GlobalMin, GlobalMax, Actor->SubTexture.Num());

	// Update SavedCaptureBounds Z range to match depth normalization
	// rawDepth = CaptureZ - SurfaceZ, so SurfaceZ = CaptureZ - rawDepth
	float CaptureZ = Bounds.Max.Z;
	Bounds.Max.Z = CaptureZ - GlobalMin;  // highest surface Z
	Bounds.Min.Z = CaptureZ - GlobalMax;  // lowest surface Z
	Actor->SetOfflineHeightMapSavedCaptureBounds(Bounds);

	// Second pass: normalize each tile with global min/max
	for (const auto& Pair : Actor->SubTexture)
	{
		UTexture2D* Tex = Pair.Value.Get();
		if (!Tex) Tex = Pair.Value.LoadSynchronous();
		if (!Tex) continue;
		NormalizeHeightMapTexture(Tex, GlobalMin, GlobalMax);
	}
}

void FWorldPartitionOfflineHeightMapHelper::CollectAndReplaceBlankTiles(UWorld* World, AOfflineHeightMapActor* Actor, TArray<TWeakObjectPtr<UPackage>>& OutPackagesToDelete)
{
	if (!Actor || !World)
	{
		return;
	}

	// After normalization, tiles that no geometry covers get clamped to 1 for every pixel;
	const float WhiteThreshold = 1.f - KINDA_SMALL_NUMBER;

	// Only tiles under this generation's OfflineHeightMap sub-directory may be deleted, to avoid touching external assets.
	const FString OfflineHeightMapPackageDir = FPaths::GetPath(World->GetOutermost()->GetName()) / TEXT("OfflineHeightMap");

	auto IsTextureAllOnes = [WhiteThreshold](UTexture2D* Tex) -> bool
	{
		if (!Tex) return false;
		const int32 TotalPixels = Tex->Source.GetSizeX() * Tex->Source.GetSizeY();
		if (TotalPixels <= 0) return false;

		const ETextureSourceFormat Fmt = Tex->Source.GetFormat();
		// Only formats whose bit-width we can safely interpret are handled; any other format is
		// conservatively treated as non-white to avoid silently deleting valid tiles.
		if (Fmt != TSF_R32F && Fmt != TSF_G16)
		{
			return false;
		}

		// LockMipReadOnly does not acquire a lock when it fails, so we must not call UnlockMip on this path -- doing so would fire check(NumLockedMips > 0).
		const uint8* RawData = Tex->Source.LockMipReadOnly(0);
		if (!RawData)
		{
			return false;
		}

		bool bAllOnes = true;
		if (Fmt == TSF_R32F)
		{
			const float* Data = reinterpret_cast<const float*>(RawData);
			for (int32 i = 0; i < TotalPixels; ++i)
			{
				if (Data[i] < WhiteThreshold)
				{
					bAllOnes = false;
					break;
				}
			}
		}
		else // TSF_G16: each pixel is a uint16 in [0, 65535]; full white maps to 0xFFFF.
		{
			const uint16* Data = reinterpret_cast<const uint16*>(RawData);
			for (int32 i = 0; i < TotalPixels; ++i)
			{
				if (Data[i] < MAX_uint16)
				{
					bAllOnes = false;
					break;
				}
			}
		}

		Tex->Source.UnlockMip(0);
		return bAllOnes;
	};

	auto IsInOfflineHeightMapDir = [&OfflineHeightMapPackageDir](UPackage* Package) -> bool
	{
		if (!Package) return false;
		const FString PackageName = Package->GetName();
		// Strict "<dir>/<asset>" prefix match so names like Foo/OfflineHeightMapExt are not accepted.
		return PackageName.StartsWith(OfflineHeightMapPackageDir + TEXT("/"));
	};

	auto ProcessMap = [&](TMap<FIntVector, TSoftObjectPtr<UTexture2D>>& TileMap, const TCHAR* MapName)
	{
		int32 ReplacedCount = 0;
		for (auto& Pair : TileMap)
		{
			// Already pointing at the shared white texture (e.g. reused from an earlier pass) -- skip.
			if (Pair.Value.ToSoftObjectPath() == WhiteTexturePath)
			{
				continue;
			}

			UTexture2D* Tex = Pair.Value.Get();
			if (!Tex) Tex = Pair.Value.LoadSynchronous();
			if (!Tex) continue;

			if (!IsTextureAllOnes(Tex))
			{
				continue;
			}

			UPackage* Package = Tex->GetPackage();
			if (!IsInOfflineHeightMapDir(Package))
			{
				// Not in this generation's directory (e.g. already remapped to an external asset): only replace the soft reference, do not touch the file on disk.
				UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Verbose, TEXT("CollectAndReplaceBlankTiles: skip delete for external package %s"), Package ? *Package->GetName() : TEXT("<null>"));
			}
			else
			{
				OutPackagesToDelete.AddUnique(TWeakObjectPtr<UPackage>(Package));
			}

			Pair.Value = TSoftObjectPtr<UTexture2D>(WhiteTexturePath);
			ReplacedCount++;
		}
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("CollectAndReplaceBlankTiles: Replaced %d blank tiles in %s with WhiteSquareTexture."), ReplacedCount, MapName);
	};

	ProcessMap(Actor->SubTexture, TEXT("SubTexture"));
	ProcessMap(Actor->ESM_SubTexture, TEXT("ESM_SubTexture"));
}

void FWorldPartitionOfflineHeightMapHelper::DeleteBlankTilePackages(const TArray<TWeakObjectPtr<UPackage>>& PackagesToDelete, FPackageSourceControlHelper& PackageHelper)
{
	if (PackagesToDelete.Num() == 0)
	{
		return;
	}

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	int32 DeletedCount = 0;
	int32 FailedCount = 0;
	for (const TWeakObjectPtr<UPackage>& WeakPackage : PackagesToDelete)
	{
		UPackage* Package = WeakPackage.Get();
		if (!Package)
		{
			continue;
		}

		// Snapshot the assets in this package up front, so we can notify AssetRegistry after the physical delete succeeds.
		TArray<UObject*> AssetsInPackage;
		ForEachObjectWithPackage(Package, [&AssetsInPackage](UObject* Obj)
		{
			if (Obj && Obj->IsAsset())
			{
				AssetsInPackage.Add(Obj);
			}
			return true;
		}, /*bIncludeNestedObjects=*/false);

		const FString PackageName = Package->GetName();
		// FPackageSourceControlHelper::Delete handles source control / read-only file cases;
		if (PackageHelper.Delete(Package))
		{
			for (UObject* Asset : AssetsInPackage)
			{
				AssetRegistry.AssetDeleted(Asset);
			}
			DeletedCount++;
		}
		else
		{
			FailedCount++;
			UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("DeleteBlankTilePackages: failed to delete %s"), *PackageName);
		}
	}

	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("DeleteBlankTilePackages: deleted %d, failed %d"), DeletedCount, FailedCount);
}

void FWorldPartitionOfflineHeightMapHelper::ConvertAndSaveTilesAsR16(AOfflineHeightMapActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	auto ConvertTextureToG16 = [](UTexture2D* Tex) -> bool
	{
		if (!Tex) return false;
		const int32 Width = Tex->Source.GetSizeX();
		const int32 Height = Tex->Source.GetSizeY();
		const int32 TotalPixels = Width * Height;

		TArray<float> FloatData;
		FloatData.SetNumUninitialized(TotalPixels);
		{
			const float* SrcData = (const float*)Tex->Source.LockMipReadOnly(0);
			if (!SrcData)
			{
				// Cannot call UnlockMip when the lock was not acquired -- would trip check(NumLockedMips > 0).
				return false;
			}
			FMemory::Memcpy(FloatData.GetData(), SrcData, TotalPixels * sizeof(float));
			Tex->Source.UnlockMip(0);
		}

		Tex->PreEditChange(nullptr);
		Tex->Source.Init(Width, Height, 1, 1, TSF_G16);

		uint16* DstData = (uint16*)Tex->Source.LockMip(0);
		if (DstData)
		{
			for (int32 i = 0; i < TotalPixels; ++i)
			{
				DstData[i] = (uint16)FMath::Clamp(FMath::RoundToInt32(FloatData[i] * 65535.f), 0, 65535);
			}
			Tex->Source.UnlockMip(0);
		}
		return true;
	};

	int32 ConvertedCount = 0;

	// Convert SubTexture tiles
	for (const auto& Pair : Actor->SubTexture)
	{
		// Tiles already replaced with the shared white texture must not be R16-converted, or we would rewrite an /Engine asset.
		if (Pair.Value.ToSoftObjectPath() == WhiteTexturePath)
		{
			continue;
		}
		UTexture2D* Tex = Pair.Value.Get();
		if (!Tex) Tex = Pair.Value.LoadSynchronous();
		if (ConvertTextureToG16(Tex))
		{
			CreateHeightTextureAsset(Actor->GetWorld(), Tex, Tex->GetPackage());
			ConvertedCount++;
		}
	}

	// Convert ESM_SubTexture tiles
	for (const auto& Pair : Actor->ESM_SubTexture)
	{
		// Tiles already replaced with the shared white texture must not be R16-converted, or we would rewrite an /Engine asset.
		if (Pair.Value.ToSoftObjectPath() == WhiteTexturePath)
		{
			continue;
		}
		UTexture2D* Tex = Pair.Value.Get();
		if (!Tex) Tex = Pair.Value.LoadSynchronous();
		if (ConvertTextureToG16(Tex))
		{
			CreateHeightTextureAsset(Actor->GetWorld(), Tex, Tex->GetPackage());
			ConvertedCount++;
		}
	}

	for (const auto& Global : { Actor->GlobalOfflineHeightMap, Actor->ESM_GlobalOfflineHeightMap })
	{
		UTexture2D* Tex = Global.LoadSynchronous();
		if (!Tex) continue;
		if (ConvertTextureToG16(Tex))
		{
			CreateHeightTextureAsset(Actor->GetWorld(), Tex, Tex->GetPackage());
			ConvertedCount++;
		}
	}

	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("ConvertAndSaveTilesAsR16: Converted %d textures to R16 format."), ConvertedCount);
}

void FWorldPartitionOfflineHeightMapHelper::ProcessESMForAllTiles(UWorld* World, AOfflineHeightMapActor* Actor)
{
	if (!Actor || Actor->SubTexture.Num() == 0 || !Actor->bUseESM)
	{
		return;
	}

	const int32 TilePixels = Actor->PixelsPerTile;
	const int32 BlurRadius = Actor->ESMBlurRadius;
	const float ESMExp = Actor->ESMExponent;

	if (BlurRadius <= 0 || ESMExp <= 0.f)
	{
		return;
	}

	// Compute 1D Gaussian kernel (reused for all tiles)
	const int32 KernelSize = BlurRadius * 2 + 1;
	const float Sigma = FMath::Max(BlurRadius / 3.f, 1.f);
	TArray<float> Kernel;
	Kernel.SetNum(KernelSize);
	float KernelSum = 0.f;
	for (int32 k = 0; k < KernelSize; ++k)
	{
		float X = (float)(k - BlurRadius);
		Kernel[k] = FMath::Exp(-0.5f * X * X / (Sigma * Sigma));
		KernelSum += Kernel[k];
	}
	for (int32 k = 0; k < KernelSize; ++k)
	{
		Kernel[k] /= KernelSum;
	}

	// Pre-allocate reusable buffers
	// The blur samples preprocessed neighbors, which themselves need a full window.
	const int32 WindowPixels = KernelSize * KernelSize;
	const int32 Threshold = FMath::FloorToInt32(WindowPixels * FMath::Clamp(Actor->ESMHighValueBelowMeanRatio, 0.f, 1.f));
	const int32 Padding = Threshold > 0 ? 2 * BlurRadius : BlurRadius;
	const int32 ExpandedSize = TilePixels + 2 * Padding;
	const int32 ExpandedTotalPixels = ExpandedSize * ExpandedSize;
	TArray<float> ExpandedBuffer;
	ExpandedBuffer.SetNumUninitialized(ExpandedTotalPixels);
	TArray<float> TempBuffer;
	TempBuffer.SetNumUninitialized(ExpandedTotalPixels);

	// Collect ESM results
	TMap<FIntVector, UTexture2D*> ESMTextures;

	for (const auto& Pair : Actor->SubTexture)
	{
		const FIntVector& TileId = Pair.Key;

		// Load current tile + 8 neighbors into cache
		TMap<FIntVector, TArray<float>> NeighborCache;
		for (int32 dy = -1; dy <= 1; ++dy)
		{
			for (int32 dx = -1; dx <= 1; ++dx)
			{
				FIntVector NeighborId(TileId.X + dx, TileId.Y + dy, 0);
				TSoftObjectPtr<UTexture2D>* Found = Actor->SubTexture.Find(NeighborId);
				if (!Found) continue;

				UTexture2D* Tex = Found->Get();
				if (!Tex) Tex = Found->LoadSynchronous();
				if (!Tex) continue;

				const int32 TexW = Tex->Source.GetSizeX();
				const int32 TexH = Tex->Source.GetSizeY();
				const float* SrcData = (const float*)Tex->Source.LockMipReadOnly(0);
				if (!SrcData)
				{
					continue;
				}

				TArray<float>& CachedData = NeighborCache.Add(NeighborId);
				CachedData.SetNumUninitialized(TexW * TexH);
				FMemory::Memcpy(CachedData.GetData(), SrcData, TexW * TexH * sizeof(float));
				Tex->Source.UnlockMip(0);
			}
		}

		// Build expanded buffer by sampling from neighbor cache
		const TArray<float>* CenterData = NeighborCache.Find(TileId);
		if (!CenterData)
		{
			UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("ProcessESMForAllTiles: Failed to load center tile (%d, %d), skipping."), TileId.X, TileId.Y);
			continue;
		}

		for (int32 ey = 0; ey < ExpandedSize; ++ey)
		{
			for (int32 ex = 0; ex < ExpandedSize; ++ex)
			{
				// Map expanded pixel to local tile coordinate
				int32 LocalX = ex - Padding;
				int32 LocalY = ey - Padding;

				// Determine neighbor offset and pixel within that neighbor
				int32 dx = 0, dy = 0;
				int32 PixelX = LocalX;
				int32 PixelY = LocalY;

				if (PixelX < 0)
				{
					dx = -1;
					PixelX += TilePixels;
				}
				else if (PixelX >= TilePixels)
				{
					dx = 1;
					PixelX -= TilePixels;
				}

				if (PixelY < 0)
				{
					dy = -1;
					PixelY += TilePixels;
				}
				else if (PixelY >= TilePixels)
				{
					dy = 1;
					PixelY -= TilePixels;
				}

				float Value = 0.f;
				if (dx == 0 && dy == 0)
				{
					Value = (*CenterData)[PixelY * TilePixels + PixelX];
				}
				else
				{
					FIntVector NeighborId(TileId.X + dx, TileId.Y + dy, 0);
					const TArray<float>* NeighborData = NeighborCache.Find(NeighborId);
					if (NeighborData && PixelX >= 0 && PixelX < TilePixels && PixelY >= 0 && PixelY < TilePixels)
					{
						Value = (*NeighborData)[PixelY * TilePixels + PixelX];
					}
					else
					{
						// Neighbor doesn't exist: clamp to center tile edge
						int32 ClampX = FMath::Clamp(LocalX, 0, TilePixels - 1);
						int32 ClampY = FMath::Clamp(LocalY, 0, TilePixels - 1);
						Value = (*CenterData)[ClampY * TilePixels + ClampX];
					}
				}

				ExpandedBuffer[ey * ExpandedSize + ex] = Value;
			}
		}

		if (Threshold > 0)
		{
			// Read only original samples. Reuse the other buffer for the blur output after swapping.
			for (int32 Y = BlurRadius; Y < ExpandedSize - BlurRadius; ++Y)
			{
				for (int32 X = BlurRadius; X < ExpandedSize - BlurRadius; ++X)
				{
					const int32 Center = Y * ExpandedSize + X;
					double Sum = 0;
					float Maximum = ExpandedBuffer[Center];
					for (int32 Dy = -BlurRadius; Dy <= BlurRadius; ++Dy)
					{
						const float* Row = ExpandedBuffer.GetData() + Center + Dy * ExpandedSize - BlurRadius;
						for (int32 K = 0; K < KernelSize; ++K)
						{
							Sum += Row[K];
							Maximum = FMath::Max(Maximum, Row[K]);
						}
					}
					const double Mean = Sum / WindowPixels;
					int32 Below = 0;
					for (int32 Dy = -BlurRadius; Dy <= BlurRadius && Below <= Threshold; ++Dy)
					{
						const float* Row = ExpandedBuffer.GetData() + Center + Dy * ExpandedSize - BlurRadius;
						for (int32 K = 0; K < KernelSize; ++K)
						{
							Below += Row[K] < Mean;
						}
					}
					TempBuffer[Center] = Below <= Threshold ? Maximum : ExpandedBuffer[Center];
				}
			}
			Swap(ExpandedBuffer, TempBuffer);
		}

		// Log-space ESM 2D Gaussian blur (Bungie 2009).
		// Compute ln(E[exp(c*d)]) so that summing exp(c*d) directly does not overflow.
		// Formula: result = cd0 + ln(sum(wi*wj * exp(c*dij - cd0))).
		// The final ESM value is (result / c) / ESMExp, clamped to the 0-1 range.
		for (int32 Y = Padding; Y < ExpandedSize - Padding; ++Y)
		{
			for (int32 X = Padding; X < ExpandedSize - Padding; ++X)
			{
				float cd0 = ESMExp * ExpandedBuffer[Y * ExpandedSize + X];
				float Sum = 0.f;
				for (int32 ky = -BlurRadius; ky <= BlurRadius; ++ky)
				{
					for (int32 kx = -BlurRadius; kx <= BlurRadius; ++kx)
					{
						int32 SampleIdx = (Y + ky) * ExpandedSize + (X + kx);
						float cdk = ESMExp * ExpandedBuffer[SampleIdx];
						Sum += Kernel[ky + BlurRadius] * Kernel[kx + BlurRadius] * FMath::Exp(cdk - cd0);
					}
				}
				float LogBlurResult = cd0 + FMath::Loge(FMath::Max(Sum, UE_SMALL_NUMBER));
				TempBuffer[Y * ExpandedSize + X] = FMath::Clamp(LogBlurResult / ESMExp, 0.f, 1.f);
			}
		}



		// Create ESM tile texture and copy center region from expanded buffer
		
		// Encode sign in the name, e.g. Tile_ESM_P5_N3 (i=5, j=-3).
		FString SignX = TileId.X >= 0 ? TEXT("P") : TEXT("N");
		FString SignY = TileId.Y >= 0 ? TEXT("P") : TEXT("N");
		FString ESMTextureName = FString::Format(TEXT("Tile_ESM_{0}{1}_{2}{3}"), {SignX, FMath::Abs(TileId.X), SignY, FMath::Abs(TileId.Y)});
		FString ESMPackageName = FPaths::GetPath(World->GetOutermost()->GetName()) / TEXT("OfflineHeightMap") / ESMTextureName;
		UTexture2D* ESMTileTexture = nullptr;
		UPackage* ESMPackage = nullptr;
		CreateHeightTexture(World, ESMTileTexture, TilePixels, TilePixels, ESMPackageName, ESMPackage);

		if (!ESMTileTexture)
		{
			UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Error, TEXT("ProcessESMForAllTiles: Failed to create ESM texture for tile (%d, %d)."), TileId.X, TileId.Y);
			continue;
		}

		float* DstData = (float*)ESMTileTexture->Source.LockMip(0);
		if (DstData)
		{
			for (int32 Row = 0; Row < TilePixels; ++Row)
			{
				const int32 SrcRow = Row + Padding;
				FMemory::Memcpy(&DstData[Row * TilePixels], &TempBuffer[SrcRow * ExpandedSize + Padding], TilePixels * sizeof(float));
			}
			ESMTileTexture->Source.UnlockMip(0);
		}

		CreateHeightTextureAsset(World, ESMTileTexture, ESMPackage);
		ESMTextures.Add(TileId, ESMTileTexture);

		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("ProcessESMForAllTiles: Processed ESM tile (%d, %d)"), TileId.X, TileId.Y);
	}

	// Store ESM textures into ESM_SubTexture
	for (const auto& Pair : ESMTextures)
	{
		Actor->ESM_SubTexture.Add(Pair.Key, Pair.Value);
	}

	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("ProcessESMForAllTiles: Completed %d ESM tiles"), ESMTextures.Num());
}

bool FWorldPartitionOfflineHeightMapHelper::SynthesizeGlobalHeightMap(UWorld* World, AOfflineHeightMapActor* Actor, bool bESM)
{
	if (!Actor) return false;
	const auto& Tiles = bESM ? Actor->ESM_SubTexture : Actor->SubTexture;
	if (Tiles.IsEmpty())
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("SynthesizeGlobalHeightMap: No tiles to synthesize."));
		return false;
	}

	const int32 SrcPixelsPerTile = Actor->PixelsPerTile;
	const int32 MaxResolution = FMath::Clamp(Actor->GlobalHeightMapMaxResolution, 256, 8192);

	// Calculate tile grid range
	int32 MinTileX = TNumericLimits<int32>::Max();
	int32 MaxTileX = TNumericLimits<int32>::Min();
	int32 MinTileY = TNumericLimits<int32>::Max();
	int32 MaxTileY = TNumericLimits<int32>::Min();
	for (const auto& Pair : Tiles)
	{
		MinTileX = FMath::Min(MinTileX, Pair.Key.X);
		MaxTileX = FMath::Max(MaxTileX, Pair.Key.X);
		MinTileY = FMath::Min(MinTileY, Pair.Key.Y);
		MaxTileY = FMath::Max(MaxTileY, Pair.Key.Y);
	}

	const int32 NumTilesX = MaxTileX - MinTileX + 1;
	const int32 NumTilesY = MaxTileY - MinTileY + 1;
	const int32 FullWidth = NumTilesX * SrcPixelsPerTile;
	const int32 FullHeight = NumTilesY * SrcPixelsPerTile;

	if (FullWidth <= 0 || FullHeight <= 0)
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Error, TEXT("SynthesizeGlobalHeightMap: Invalid tile grid dimensions (%d x %d)."), FullWidth, FullHeight);
		return false;
	}

	// Compute target resolution preserving aspect ratio
	int32 TargetWidth, TargetHeight;
	if (FullWidth >= FullHeight)
	{
		TargetWidth = FMath::Min(FullWidth, MaxResolution);
		TargetHeight = FMath::Max(1, FMath::RoundToInt32((float)FullHeight / FullWidth * TargetWidth));
	}
	else
	{
		TargetHeight = FMath::Min(FullHeight, MaxResolution);
		TargetWidth = FMath::Max(1, FMath::RoundToInt32((float)FullWidth / FullHeight * TargetHeight));
	}

	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("SynthesizeGlobalHeightMap: Tiles %d x %d, Full %d x %d -> Target %d x %d"),
		NumTilesX, NumTilesY, FullWidth, FullHeight, TargetWidth, TargetHeight);

	// Create global texture
	UTexture2D* GlobalTexture = nullptr;
	UPackage* GlobalPackage = nullptr;
	FString GlobalPackageName = FPaths::GetPath(World->GetOutermost()->GetName()) / TEXT("OfflineHeightMap") / (bESM ? TEXT("ESM_GlobalOfflineHeightMap") : TEXT("GlobalOfflineHeightMap"));
	CreateHeightTexture(World, GlobalTexture, TargetWidth, TargetHeight, GlobalPackageName, GlobalPackage);
	if (!GlobalTexture)
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Error, TEXT("SynthesizeGlobalHeightMap: Failed to create global texture."));
		return false;
	}

	// Lock destination buffer
	float* DstData = (float*)GlobalTexture->Source.LockMip(0);
	const int32 DstTotalPixels = TargetWidth * TargetHeight;
	FMemory::Memzero(DstData, DstTotalPixels * sizeof(float));

	const bool bNeedResample = (TargetWidth != FullWidth || TargetHeight != FullHeight);

	// Iterate each tile and copy/resample into destination
	for (const auto& Pair : Tiles)
	{
		const FIntVector& TileId = Pair.Key;
		TSoftObjectPtr<UTexture2D> SoftPtr = Pair.Value;

		UTexture2D* TileTexture = SoftPtr.Get();
		if (!TileTexture)
		{
			TileTexture = SoftPtr.LoadSynchronous();
		}
		if (!TileTexture)
		{
			UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("SynthesizeGlobalHeightMap: Failed to load tile (%d, %d), skipping."), TileId.X, TileId.Y);
			continue;
		}

		const int32 TileSrcW = TileTexture->Source.GetSizeX();
		const int32 TileSrcH = TileTexture->Source.GetSizeY();
		const float* SrcData = (const float*)TileTexture->Source.LockMipReadOnly(0);
		if (!SrcData)
		{
			UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("SynthesizeGlobalHeightMap: Failed to lock tile (%d, %d) mip data."), TileId.X, TileId.Y);
			continue;
		}

		// Tile position in full-resolution pixel space
		const int32 TileOffsetX = (TileId.X - MinTileX) * SrcPixelsPerTile;
		const int32 TileOffsetY = (TileId.Y - MinTileY) * SrcPixelsPerTile;

		if (!bNeedResample)
		{
			// Direct copy: no scaling needed
			for (int32 Row = 0; Row < TileSrcH; ++Row)
			{
				const int32 DstY = TileOffsetY + Row;
				if (DstY < 0 || DstY >= TargetHeight) continue;
				const int32 DstX = TileOffsetX;
				if (DstX < 0 || DstX + TileSrcW > TargetWidth) continue;
				FMemory::Memcpy(&DstData[DstY * TargetWidth + DstX], &SrcData[Row * TileSrcW], TileSrcW * sizeof(float));
			}
		}
		else
		{
			// Bilinear resample from tile into destination region
			const float ScaleX = (float)FullWidth / TargetWidth;
			const float ScaleY = (float)FullHeight / TargetHeight;

			// Destination pixel range for this tile
			const int32 DstMinX = FMath::FloorToInt32((float)TileOffsetX / ScaleX);
			const int32 DstMaxX = FMath::CeilToInt32((float)(TileOffsetX + TileSrcW) / ScaleX);
			const int32 DstMinY = FMath::FloorToInt32((float)TileOffsetY / ScaleY);
			const int32 DstMaxY = FMath::CeilToInt32((float)(TileOffsetY + TileSrcH) / ScaleY);

			for (int32 DstY = FMath::Max(DstMinY, 0); DstY < FMath::Min(DstMaxY, TargetHeight); ++DstY)
			{
				for (int32 DstX = FMath::Max(DstMinX, 0); DstX < FMath::Min(DstMaxX, TargetWidth); ++DstX)
				{
					// Map destination pixel to source tile pixel
					const float SrcXf = DstX * ScaleX - TileOffsetX;
					const float SrcYf = DstY * ScaleY - TileOffsetY;

					const int32 X0 = FMath::Clamp(FMath::FloorToInt32(SrcXf), 0, TileSrcW - 1);
					const int32 Y0 = FMath::Clamp(FMath::FloorToInt32(SrcYf), 0, TileSrcH - 1);
					const int32 X1 = FMath::Min(X0 + 1, TileSrcW - 1);
					const int32 Y1 = FMath::Min(Y0 + 1, TileSrcH - 1);
					const float FracX = SrcXf - FMath::FloorToFloat(SrcXf);
					const float FracY = SrcYf - FMath::FloorToFloat(SrcYf);

					const float V00 = SrcData[Y0 * TileSrcW + X0];
					const float V10 = SrcData[Y0 * TileSrcW + X1];
					const float V01 = SrcData[Y1 * TileSrcW + X0];
					const float V11 = SrcData[Y1 * TileSrcW + X1];

					const float Value = FMath::Lerp(FMath::Lerp(V00, V10, FracX), FMath::Lerp(V01, V11, FracX), FracY);
					DstData[DstY * TargetWidth + DstX] = Value;
				}
			}
		}

		TileTexture->Source.UnlockMip(0);
	}

	GlobalTexture->Source.UnlockMip(0);

	// Save asset
	CreateHeightTextureAsset(World, GlobalTexture, GlobalPackage);
	(bESM ? Actor->ESM_GlobalOfflineHeightMap : Actor->GlobalOfflineHeightMap) = GlobalTexture;

	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("SynthesizeGlobalHeightMap: Successfully saved GlobalHeightMap (%d x %d)"), TargetWidth, TargetHeight);
	return true;
}

bool UWorldPartitionOfflineHeightMapBuilder::PreRun(UWorld* World, FPackageSourceControlHelper& PackageHelper)
{
	bCanCapture = false;
	// Find OfflineHeightMapActor
	OfflineHeightMapActor = FWorldPartitionOfflineHeightMapHelper::GetOfflineHeightMapActor(World);

	if (OfflineHeightMapActor == nullptr)
	{
		return true;
	}
	
	// Compute minimap resolution
	ESMExponent = OfflineHeightMapActor->ESMExponent;
	OfflineHeightMapActor->GetOfflineHeightMapParameters(WorldUnitsPerPixel, PixelsPerTile);

	// Sync ShowFlagSettings -> CaptureShowFlags for commandlet mode
	OfflineHeightMapActor->UpdateShowFlags();

	// Get world bounds
	if (OfflineHeightMapActor->bCustomCaptureBounds)
	{
		IterativeWorldBounds = OfflineHeightMapActor->GetOfflineHeightMapWorldBounds();
	}
	else
	{
		bool bGetNavmeshBoundsSuccess = GetWorldNavMeshBounds(World, IterativeWorldBounds);
		if (!bGetNavmeshBoundsSuccess)
		{
			UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("Failed to get navmesh bounds, use WorldBounds as fallback."));
			IterativeWorldBounds = GetWorldCaptureBounds(World, FWorldPartitionOfflineHeightMapHelper::BoundsSizeThreshold);
		}
	}
	
	// Compute the tiles that cover the whole bound.
	// MaxTile uses Ceil so that when Max lands inside a tile that tile is still included;
	// the loop below iterates with the half-open range i < MaxTile, so MaxTile is really "last tile index + 1".
	// This matters for small regions (extent smaller than one tile, or Max not aligned to a tile boundary):
	// without it the last tile that contains Max would be missed and the capture range would be short.
	float TileSizeInWorld = WorldUnitsPerPixel * PixelsPerTile;
	int32 MinTileX = FMath::FloorToInt32(IterativeWorldBounds.Min.X / TileSizeInWorld);
	int32 MaxTileX = FMath::CeilToInt32(IterativeWorldBounds.Max.X / TileSizeInWorld);
	int32 MinTileY = FMath::FloorToInt32(IterativeWorldBounds.Min.Y / TileSizeInWorld);
	int32 MaxTileY = FMath::CeilToInt32(IterativeWorldBounds.Max.Y / TileSizeInWorld);

	// If Min/Max fall on the same tile boundary, ensure at least one tile is covered.
	if (MaxTileX <= MinTileX) { MaxTileX = MinTileX + 1; }
	if (MaxTileY <= MinTileY) { MaxTileY = MinTileY + 1; }

	// Recompute the actual capture bound from the tile grid, so a stored bound that is not tile-aligned does not shift the capture region.
	IterativeWorldBounds.Min.X = MinTileX * TileSizeInWorld;
	IterativeWorldBounds.Max.X = MaxTileX * TileSizeInWorld;
	IterativeWorldBounds.Min.Y = MinTileY * TileSizeInWorld;
	IterativeWorldBounds.Max.Y = MaxTileY * TileSizeInWorld;

	OfflineHeightMapActor->SetOfflineHeightMapSavedCaptureBounds(IterativeWorldBounds);
	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("IterativeWorldBounds Min: %f, %f, %f"), IterativeWorldBounds.Min.X, IterativeWorldBounds.Min.Y, IterativeWorldBounds.Min.Z);
	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("IterativeWorldBounds Max: %f, %f, %f"), IterativeWorldBounds.Max.X, IterativeWorldBounds.Max.Y, IterativeWorldBounds.Max.Z);

	TextureMemoryByteSize = 0;

	// Remove previously generated tile texture files (the logical package path must be translated to an on-disk absolute path first).
	FString OfflineHeightMapPackageDir = FPaths::GetPath(World->GetOutermost()->GetName()) / TEXT("OfflineHeightMap");
	FString OfflineHeightMapDiskDir;
	FPackageName::TryConvertLongPackageNameToFilename(OfflineHeightMapPackageDir, OfflineHeightMapDiskDir);
	IFileManager::Get().DeleteDirectory(*OfflineHeightMapDiskDir, false, true);

	OfflineHeightMapActor->SubTexture.Empty();
	OfflineHeightMapActor->ESM_SubTexture.Empty();
	OfflineHeightMapActor->GlobalOfflineHeightMap = nullptr;
	OfflineHeightMapActor->ESM_GlobalOfflineHeightMap = nullptr;

	bCanCapture = true;
	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("UWorldPartitionOfflineHeightMapBuilder::PreRun success!!!!"));

	return true;
}

bool UWorldPartitionOfflineHeightMapBuilder::RunInternal(UWorld* World, const FCellInfo& InCellInfo, FPackageSourceControlHelper& PackageHelper)
{
	if (!bCanCapture)
	{
		return true;
	}

	if (OfflineHeightMapActor == nullptr)
	{
		return true;
	}

	// Ignore all skeletal meshes
	for (auto Actor : World->PersistentLevel->Actors)
	{
		if (Actor == nullptr) continue;
		TArray<USkeletalMeshComponent*> SkeletalMeshComponents;
		Actor->GetComponents(USkeletalMeshComponent::StaticClass(), SkeletalMeshComponents, false);

		for (auto SkeletalMeshComponent : SkeletalMeshComponents)
		{
			SkeletalMeshComponent->SetVisibility(false);
		}
	}

	// Process world not world partition 
	if (!World->IsPartitionedWorld())
	{
		return RunInternal_NoWP(World, PackageHelper);
	}

	// Clamp input bounds
	FBox CellBounds = InCellInfo.Bounds;
	CellBounds.Min = InCellInfo.Bounds.Min + IterativeCellOverlapSize;
	CellBounds.Max = InCellInfo.Bounds.Max - IterativeCellOverlapSize;
	const FBox ClampedBounds = CellBounds.Overlap(IterativeWorldBounds);
	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("Process cell Min: %f, %f, %f"), CellBounds.Min.X, CellBounds.Min.Y, CellBounds.Min.Z);
	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("Process cell Max: %f, %f, %f"), CellBounds.Max.X, CellBounds.Max.Y, CellBounds.Max.Z);

	if (!ClampedBounds.IsValid || ClampedBounds.GetVolume() <= 0)
	{
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Warning, TEXT("ClampedBounds is empty, skip capture for this cell"));
		return true;
	}

	// Number of tiles this cell has to be split into for capture.
	int32 PixelsPerCell = CellBounds.GetSize().X / WorldUnitsPerPixel;

	// Compute the tiles that should be captured for the current cell.
	float TileSizeInWorld = WorldUnitsPerPixel * PixelsPerTile;
	int32 MinTileX = FMath::FloorToInt32(ClampedBounds.Min.X / TileSizeInWorld);
	int32 MaxTileX = FMath::FloorToInt32(ClampedBounds.Max.X / TileSizeInWorld);
	int32 MinTileY = FMath::FloorToInt32(ClampedBounds.Min.Y / TileSizeInWorld);
	int32 MaxTileY = FMath::FloorToInt32(ClampedBounds.Max.Y / TileSizeInWorld);

	for (int32 i = MinTileX; i < MaxTileX; i++)
	{
		for (int32 j = MinTileY; j < MaxTileY; j++)
		{
			// Calculate bounds
			FBox TileBounds = IterativeWorldBounds;
			TileBounds.Min.X = i * TileSizeInWorld;
			TileBounds.Max.X = (i + 1) * TileSizeInWorld;
			TileBounds.Min.Y = j * TileSizeInWorld;
			TileBounds.Max.Y = (j + 1) * TileSizeInWorld;

			// Encode sign in the name, e.g. Tile_P5_N3 (i=5, j=-3).
			FString SignX = i >= 0 ? TEXT("P") : TEXT("N");
			FString SignY = j >= 0 ? TEXT("P") : TEXT("N");
			FString TextureName = FString::Format(TEXT("Tile_{0}{1}_{2}{3}"), {SignX, FMath::Abs(i), SignY, FMath::Abs(j)});
			UTexture2D* TileTexture = nullptr;
			UPackage* Package = nullptr;
			FString TexturePackageName = FPaths::GetPath(World->GetOutermost()->GetName()) / TEXT("OfflineHeightMap") / TextureName;

			// Capture raw depth; normalization and ESM processing happen later in PostRun.
			FWorldPartitionOfflineHeightMapHelper::CreateHeightTexture(World, TileTexture, PixelsPerTile, PixelsPerTile, TexturePackageName, Package);
			FWorldPartitionOfflineHeightMapHelper::CaptureSceneToTexture(World, PixelsPerTile, PixelsPerTile, TileTexture, TileBounds, ESceneCaptureSource::SCS_SceneDepth, OfflineHeightMapActor->CaptureWarmupFrames, false, OfflineHeightMapActor->CaptureShowFlags, OfflineHeightMapActor->TagVisibilityMap);

			// UpdateTexture kicks off async texture compilation for TileTexture; we must wait for it to finish before modifying the source data.
			FAssetCompilingManager::Get().FinishAllCompilation();

			// Create and save the asset for this tile.
			FWorldPartitionOfflineHeightMapHelper::CreateHeightTextureAsset(World, TileTexture, Package);
			FIntVector TileId(i, j, 0);
			OfflineHeightMapActor->SubTexture.Add({ TileId, TileTexture });
			
			int32 TileTextureMemoryByteSize = TileTexture->GetResourceSizeBytes(EResourceSizeMode::Exclusive);
			TextureMemoryByteSize += TileTextureMemoryByteSize;
			UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("Save Tile_%d_%d with memory size: %s"), i, j, *FText::AsMemory(TileTextureMemoryByteSize).ToString());
		}
	}

	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("UWorldPartitionOfflineHeightMapBuilder::RunInternal success!!!!"));
	return true;
}

bool UWorldPartitionOfflineHeightMapBuilder::RunInternal_NoWP(UWorld* World, FPackageSourceControlHelper& PackageHelper)
{
	if (OfflineHeightMapActor == nullptr)
	{
		return true;
	}

	float HeightMapTileWorldSize = WorldUnitsPerPixel * PixelsPerTile;

	// Compute the tiles that need to be captured (MaxTile uses Ceil + half-open range semantics, see PreRun).
	int32 MinTileX = FMath::FloorToInt32(IterativeWorldBounds.Min.X / HeightMapTileWorldSize);
	int32 MaxTileX = FMath::CeilToInt32(IterativeWorldBounds.Max.X / HeightMapTileWorldSize);
	int32 MinTileY = FMath::FloorToInt32(IterativeWorldBounds.Min.Y / HeightMapTileWorldSize);
	int32 MaxTileY = FMath::CeilToInt32(IterativeWorldBounds.Max.Y / HeightMapTileWorldSize);
	if (MaxTileX <= MinTileX) { MaxTileX = MinTileX + 1; }
	if (MaxTileY <= MinTileY) { MaxTileY = MinTileY + 1; }

	for (int32 i = MinTileX; i < MaxTileX; i++)
	{
		for (int32 j = MinTileY; j < MaxTileY; j++)
		{
			// Calculate bounds
			FBox TileBounds = IterativeWorldBounds;
			TileBounds.Min.X = i * HeightMapTileWorldSize;
			TileBounds.Max.X = (i + 1) * HeightMapTileWorldSize;
			TileBounds.Min.Y = j * HeightMapTileWorldSize;
			TileBounds.Max.Y = (j + 1) * HeightMapTileWorldSize;

			// Encode sign in the name, e.g. Tile_P5_N3 (i=5, j=-3).
			FString SignX = i >= 0 ? TEXT("P") : TEXT("N");
			FString SignY = j >= 0 ? TEXT("P") : TEXT("N");
			FString TextureName = FString::Format(TEXT("Tile_{0}{1}_{2}{3}"), {SignX, FMath::Abs(i), SignY, FMath::Abs(j)});
			UTexture2D* TileTexture = nullptr;
			UPackage* Package = nullptr;
			FString TexturePackageName = FPaths::GetPath(World->GetOutermost()->GetName()) / TEXT("OfflineHeightMap") / TextureName;

			// Capture raw depth; normalization and ESM processing happen later in PostRun.
			FWorldPartitionOfflineHeightMapHelper::CreateHeightTexture(World, TileTexture, PixelsPerTile, PixelsPerTile, TexturePackageName, Package);
			FWorldPartitionOfflineHeightMapHelper::CaptureSceneToTexture(World, PixelsPerTile, PixelsPerTile, TileTexture, TileBounds, ESceneCaptureSource::SCS_SceneDepth, OfflineHeightMapActor->CaptureWarmupFrames, false, OfflineHeightMapActor->CaptureShowFlags, OfflineHeightMapActor->TagVisibilityMap);

			// UpdateTexture kicks off async texture compilation for TileTexture; we must wait for it to finish before modifying the source data.
			FAssetCompilingManager::Get().FinishAllCompilation();

			FWorldPartitionOfflineHeightMapHelper::CreateHeightTextureAsset(World, TileTexture, Package);
			FIntVector TileId(i, j, 0);
			OfflineHeightMapActor->SubTexture.Add({ TileId, TileTexture });

			int32 TileTextureMemoryByteSize = TileTexture->GetResourceSizeBytes(EResourceSizeMode::Exclusive);
			TextureMemoryByteSize += TileTextureMemoryByteSize;
			UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("Save Tile_%d_%d with memory size: %s"), i, j, *FText::AsMemory(TileTextureMemoryByteSize).ToString());
		}
	}

	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("UWorldPartitionOfflineHeightMapBuilder::RunInternal success!!!!"));
	return true;
}

bool UWorldPartitionOfflineHeightMapBuilder::PostRun(UWorld* World, FPackageSourceControlHelper& PackageHelper, const bool bInRunSuccess)
{
	if (!bInRunSuccess)
	{
		return false;
	}

	if (!bCanCapture)
	{
		return true;
	}

	if (OfflineHeightMapActor == nullptr)
	{
		return true;
	}

	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("Save offline height map total memory: %s"), *FText::AsMemory(TextureMemoryByteSize).ToString());

	// Collect blank tile packages pending deletion; actually delete them only after the save pipeline succeeds so we can roll back on failure.
	TArray<TWeakObjectPtr<UPackage>> BlankTilePackagesToDelete;

	// Snapshot original soft references before rewrite, so we can restore in-memory state if the save fails.
	TMap<FIntVector, TSoftObjectPtr<UTexture2D>> OriginalSubTexture;
	TMap<FIntVector, TSoftObjectPtr<UTexture2D>> OriginalESM_SubTexture;

	// Global normalization: scale using the min/max across all pixels of all tiles.
	if (OfflineHeightMapActor->SubTexture.Num() > 0)
	{
		FWorldPartitionOfflineHeightMapHelper::NormalizeAllTileTextures(OfflineHeightMapActor);

		// Log-space ESM: apply a Gaussian blur to the normalized depth (without an exp transform).
		FWorldPartitionOfflineHeightMapHelper::ProcessESMForAllTiles(World, OfflineHeightMapActor);

		// Build both maps before quantization and blank tile remapping.
		if (!FWorldPartitionOfflineHeightMapHelper::SynthesizeGlobalHeightMap(World, OfflineHeightMapActor, false)
			|| (!OfflineHeightMapActor->ESM_SubTexture.IsEmpty()
				&& !FWorldPartitionOfflineHeightMapHelper::SynthesizeGlobalHeightMap(World, OfflineHeightMapActor, true)))
		{
			return false;
		}

		OriginalSubTexture = OfflineHeightMapActor->SubTexture;
		OriginalESM_SubTexture = OfflineHeightMapActor->ESM_SubTexture;

		// Detect tiles whose pixels are all 1 and only replace the Actor's soft references with the shared white texture.
		FWorldPartitionOfflineHeightMapHelper::CollectAndReplaceBlankTiles(World, OfflineHeightMapActor, BlankTilePackagesToDelete);

		// Convert the remaining textures from R32F to R16 and save (tiles already remapped to the white texture are skipped automatically).
		FWorldPartitionOfflineHeightMapHelper::ConvertAndSaveTilesAsR16(OfflineHeightMapActor);
	}

	// Save HeightMap Package
	bool bSaveSuccess = true;
	if (OfflineHeightMapActor->IsPackageExternal())
	{
		UPackage* HeightMapExternalPackage = OfflineHeightMapActor->GetExternalPackage();
		FString PackageFileName = SourceControlHelpers::PackageFilename(HeightMapExternalPackage);

		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Standalone;
		if (!UPackage::SavePackage(HeightMapExternalPackage, nullptr, *PackageFileName, SaveArgs))
		{
			UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Error, TEXT("Error saving package %s."), *HeightMapExternalPackage->GetName());
			bSaveSuccess = false;
		}
	}
	else
	{
		// Save Level
		ULevel* Level = World->PersistentLevel;
		FString PackageFileName = SourceControlHelpers::PackageFilename(Level->GetPackage());
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Standalone;
		SaveArgs.SaveFlags = SAVE_Async;
		if (!UPackage::SavePackage(Level->GetPackage(), nullptr, *PackageFileName, SaveArgs))
		{
			UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Error, TEXT("Saving %s packages failed."), *PackageFileName);
			bSaveSuccess = false;
		}
		UPackage::WaitForAsyncFileWrites();
	}

	if (!bSaveSuccess)
	{
		// Save failed: restore in-memory soft references and keep the pending tile packages on disk so a retry or manual cleanup can pick them up.
		if (OriginalSubTexture.Num() > 0)
		{
			OfflineHeightMapActor->SubTexture = MoveTemp(OriginalSubTexture);
		}
		if (OriginalESM_SubTexture.Num() > 0)
		{
			OfflineHeightMapActor->ESM_SubTexture = MoveTemp(OriginalESM_SubTexture);
		}
		UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Error, TEXT("PostRun aborted: owner package save failed, keep %d blank tile packages on disk for rollback."), BlankTilePackagesToDelete.Num());
		return false;
	}

	// Only after the Actor/Level save has succeeded and the soft-reference rewrite is committed do we actually delete the original tile uassets.
	FWorldPartitionOfflineHeightMapHelper::DeleteBlankTilePackages(BlankTilePackagesToDelete, PackageHelper);

	UE_LOG(LogWorldPartitionOfflineHeightMapBuilder, Log, TEXT("UWorldPartitionOfflineHeightMapBuilder::PostRun success!!!!"));
	return true;
}
