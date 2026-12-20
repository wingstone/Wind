// Copyright Epic Games, Inc. All Rights Reserved.

#include "BambooStalk.h"

#include "BambooCutPiece.h"
#include "Async/ParallelFor.h"
#include "Engine/World.h"
#include "KismetProceduralMeshLibrary.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Wind.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** 砍断后至少留下的树桩高度，避免在根部生成退化几何。 */
	constexpr float MinStumpHeight = 10.0f;

	/** 上半段短于这个长度就不再生成掉落 Actor，只留树桩。 */
	constexpr float MinPieceLength = 10.0f;

	/** 切面法线至少要有这么多"竖直"分量，否则两段分不开。 */
	constexpr float MinCutNormalZ = 0.35f;
}

ABambooStalk::ABambooStalk()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	StalkMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("StalkMesh"));
	SetRootComponent(StalkMesh);
	Branches = CreateDefaultSubobject<UBambooBranchComponent>(TEXT("Branches"));
	static ConstructorHelpers::FObjectFinderOptional<UBambooBranchSet> DefaultSet(
		TEXT("/Game/ArtLab/CutBamboo/DA_BambooBranchSet.DA_BambooBranchSet"));
	BranchParams.BranchSet = DefaultSet.Get();
	StalkMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	StalkMesh->SetCollisionObjectType(ECC_WorldStatic);
	StalkMesh->SetCollisionResponseToAllChannels(ECR_Block);
	StalkMesh->bUseComplexAsSimpleCollision = true;
}

void ABambooStalk::BeginPlay()
{
	// PIE 复制关卡时不会复制非反射的枝条逻辑数组。
	Branches->Rebuild(Params, BranchParams, Cuts);
	Super::BeginPlay();
}

void ABambooStalk::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	// 已保存关卡中的实例不一定执行构造脚本，临时渲染组件需要在加载时重建。
	if (HasAnyFlags(RF_WasLoaded) && IsValid(Branches) && IsValid(StalkMesh) && !HasActorBegunPlay())
	{
		Branches->Rebuild(Params, BranchParams, Cuts);
	}
}

void ABambooStalk::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	bCut = Cuts.Num() > 0;
	RemainingHeight = Cuts.Num() > 0 ? ComputeRemainingHeight() : Params.Height;
	RebuildMesh();
	Branches->Rebuild(Params, BranchParams, Cuts);
}

bool ABambooStalk::CanBeCut() const
{
	// 只剩根部那一小截就不再掉东西了
	if (RemainingHeight <= MinStumpHeight + KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}

	return static_cast<float>(World->GetTimeSeconds()) - LastCutTime >= CutCooldown;
}

ABambooCutPiece* ABambooStalk::Cut(float CutHeight, FVector FallDirection, float ImpactSpeed)
{
	const FTransform& Transform = GetActorTransform();
	return CutAlongPlane(
		Transform.TransformPosition(FVector(0.0f, 0.0f, CutHeight)),
		Transform.TransformVectorNoScale(FVector::UpVector),
		FallDirection,
		ImpactSpeed);
}

ABambooCutPiece* ABambooStalk::CutAtLocation(FVector WorldLocation, FVector FallDirection, float ImpactSpeed)
{
	const FVector LocalLocation = GetActorTransform().InverseTransformPosition(WorldLocation);
	return Cut(static_cast<float>(LocalLocation.Z), FallDirection, ImpactSpeed);
}

ABambooCutPiece* ABambooStalk::CutAlongPlane(FVector WorldPoint, FVector WorldNormal, FVector FallDirection, float ImpactSpeed)
{
	if (!CanBeCut())
	{
		return nullptr;
	}

	if (!bUseCustomCutMesh)
	{
		return CutWithEngineSlice(WorldPoint, WorldNormal, FallDirection, ImpactSpeed);
	}

	const FTransform& Transform = GetActorTransform();

	FBambooCutPlane Plane;
	Plane.Point = Transform.InverseTransformPosition(WorldPoint);
	Plane.Normal = Transform.InverseTransformVectorNoScale(WorldNormal).GetSafeNormal();
	if (Plane.Normal.IsNearlyZero())
	{
		Plane.Normal = FVector::UpVector;
	}
	if (Plane.Normal.Z < 0.0)
	{
		Plane.Normal = -Plane.Normal;
	}

	// 切面太竖（例如几乎平行于竹子轴）就把法线掰回接近竖直，否则分不出上下两段
	Plane.Normal.Z = FMath::Max(Plane.Normal.Z, MinCutNormalZ);
	Plane.Normal.Normalize();
	if (!Branches->AllowsCut(Plane))
	{
		return nullptr;
	}

	// 下刀的对象是"已经砍过几刀之后还立着的那一段"，前面每一刀都已经在几何里了
	TArray<FBambooMeshSection> StandingSections;
	if (!FBambooGeometry::ReadSections(StalkMesh, StandingSections))
	{
		BuildStandingSections(StandingSections);
	}
	if (!FBambooGeometry::HasGeometry(StandingSections))
	{
		return nullptr;
	}

	// 切口必须留在还立着的那一段里：太低就把平面整体抬到 MinStumpHeight 之上
	float MinHeight = 0.0f;
	float MaxHeight = 0.0f;
	FBambooGeometry::GetPlaneHeightRange(StandingSections, Plane, MinHeight, MaxHeight);
	if (MinHeight < MinStumpHeight)
	{
		Plane.Point.Z += MinStumpHeight - MinHeight;
		if (!Branches->AllowsCut(Plane))
		{
			return nullptr;
		}
	}

	const float AxisHeight = Plane.AxisHeight();

	// 树桩留下法线负侧，倒下的那一段是正侧；两半用的是同一个平面，切口形状完全一致
	TArray<FBambooMeshSection> StumpSections;
	TArray<FBambooMeshSection> PieceSections;
	// 两侧只读同一份网格，所有组件操作均在两侧裁剪完成后回到游戏线程执行。
	const bool bSmall = StandingSections[FBambooGeometry::SectionOuterWall].Triangles.Num() < 12000;
	ParallelFor(2, [&](int32 Side)
	{
		const bool bUpper = Side == 1;
		FBambooGeometry::ClipByPlane(StandingSections, Plane, bUpper, bUpper ? AxisHeight : 0.f,
			bUpper ? PieceSections : StumpSections);
	}, bSmall ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None);

	// 这一刀没碰到还立着的那一段（比如砍在上一刀留下的断口上方）：什么都不发生
	if (!FBambooGeometry::HasGeometry(StumpSections) || !FBambooGeometry::HasGeometry(PieceSections))
	{
		return nullptr;
	}


	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 上半段沿用原竹子的变换，只是整体抬到切口高度；切口本身就是它的网格原点
	const FTransform PieceTransform = FTransform(FVector(0.0f, 0.0f, AxisHeight)) * Transform;

	ABambooCutPiece* Piece = World->SpawnActor<ABambooCutPiece>(
		ABambooCutPiece::StaticClass(), PieceTransform, SpawnParameters);
	if (!Piece)
	{
		UE_LOG(LogWind, Warning, TEXT("Bamboo '%s' failed to spawn its cut piece."), *GetName());
		return nullptr;
	}

	// 断竹复用本体每个材质槽的材质，断口看起来才和原来一致
	TArray<UMaterialInterface*> SectionMaterials;
	SectionMaterials.Reserve(PieceSections.Num());
	for (int32 SectionIndex = 0; SectionIndex < PieceSections.Num(); ++SectionIndex)
	{
		SectionMaterials.Add(StalkMesh ? StalkMesh->GetMaterial(SectionIndex) : nullptr);
	}

	FBambooCutImpact Impact;
	Impact.Point = WorldPoint;
	Impact.Direction = FallDirection;
	Impact.Speed = FMath::Max(ImpactSpeed, 0.0f);

	// 断竹网格已经以切口为原点，切面在它的本地空间里就是过原点的那张平面
	FBambooCutPlane PieceLocalPlane = Plane;
	PieceLocalPlane.Point = Plane.Point - FVector(0.0f, 0.0f, AxisHeight);

	RegisterCut(Plane);
	StalkMesh->bUseComplexAsSimpleCollision = bDetailedStumpCollision;
	FBambooGeometry::ApplyToComponent(StalkMesh, StumpSections, bDetailedStumpCollision);
	if (!bDetailedStumpCollision)
	{
		FBambooGeometry::SetSimpleCollision(StalkMesh);
	}
	Branches->Transfer(Plane, Piece->GetBranches());
	Piece->InitPiece(MoveTemp(PieceSections), Impact, SectionMaterials, PieceLocalPlane);
	return Piece;
}

void ABambooStalk::BuildStandingSections(TArray<FBambooMeshSection>& OutSections) const
{
	const bool bSeparateDiaphragm = StalkMesh && StalkMesh->GetMaterial(FBambooGeometry::SectionDiaphragm);
	FBambooGeometry::BuildSection(Params, 0.0f, Params.Height, OutSections, bSeparateDiaphragm);

	// 每一刀都只留下自己平面下方的部分，所以依次裁一遍就是现在还立着的那一段
	for (const FBambooCutPlane& Cut : Cuts)
	{
		if (!Cut.IsValid())
		{
			continue;
		}

		TArray<FBambooMeshSection> Clipped;
		FBambooGeometry::ClipByPlane(OutSections, Cut, false, 0.0f, Clipped);
		OutSections = MoveTemp(Clipped);
	}
}

float ABambooStalk::ComputeRemainingHeight() const
{
	float Height = Params.Height;
	for (const FBambooCutPlane& Cut : Cuts)
	{
		Height = FMath::Min(Height, static_cast<float>(Cut.AxisHeight()));
	}
	return Height;
}

void ABambooStalk::RegisterCut(const FBambooCutPlane& Plane)
{
	Cuts.Add(Plane);

	bCut = true;
	RemainingHeight = ComputeRemainingHeight();

	const UWorld* World = GetWorld();
	if (World)
	{
		LastCutTime = static_cast<float>(World->GetTimeSeconds());
	}
}

void ABambooStalk::RebuildMesh()
{
	if (!StalkMesh)
	{
		return;
	}

	TArray<FBambooMeshSection> Sections;
	BuildStandingSections(Sections);
	StalkMesh->bUseComplexAsSimpleCollision = true;
	FBambooGeometry::ApplyToComponent(StalkMesh, Sections);
}

ABambooCutPiece* ABambooStalk::CutWithEngineSlice(FVector WorldPoint, FVector WorldNormal, FVector FallDirection, float ImpactSpeed)
{
	UWorld* World = GetWorld();
	if (!World || !StalkMesh)
	{
		return nullptr;
	}

	const FTransform& Transform = GetActorTransform();

	// 与自定义切面共用同一套平面整理规则，两种模式的手感才一致
	FVector Normal = Transform.InverseTransformVectorNoScale(WorldNormal).GetSafeNormal();
	if (Normal.IsNearlyZero())
	{
		Normal = FVector::UpVector;
	}
	if (Normal.Z < 0.0)
	{
		Normal = -Normal;
	}
	Normal.Z = FMath::Max(Normal.Z, MinCutNormalZ);
	Normal.Normalize();

	FBambooCutPlane Plane;
	Plane.Point = Transform.InverseTransformPosition(WorldPoint);
	Plane.Normal = Normal;

	// 这一刀同样不能砍到根部：把平面整体平移到 [MinStumpHeight, 剩余高度 - 最短断竹] 之间
	const float MaxCutHeight = FMath::Max(RemainingHeight - MinPieceLength, MinStumpHeight);
	const float AxisHeight = FMath::Clamp(static_cast<float>(Plane.AxisHeight()), MinStumpHeight, MaxCutHeight);
	Plane.Point.Z += AxisHeight - Plane.AxisHeight();
	if (!Branches->AllowsCut(Plane))
	{
		return nullptr;
	}
	WorldPoint = Transform.TransformPosition(Plane.Point);

	// SliceProceduralMesh 把法线正侧的几何留在原组件里，所以传反向法线：竹子留下下半段
	const FVector SliceNormal = Transform.TransformVectorNoScale(-Normal).GetSafeNormal();

	// 引擎切片也会逐段提交，先移除旧的三角形碰撞标记，最后统一更新。
	for (int32 I = 0; I < StalkMesh->GetNumSections(); ++I)
	{
		StalkMesh->GetProcMeshSection(I)->bEnableCollision = false;
	}
	UProceduralMeshComponent* OtherHalf = nullptr;
	UKismetProceduralMeshLibrary::SliceProceduralMesh(
		StalkMesh,
		WorldPoint,
		SliceNormal,
		true,
		OtherHalf,
		EProcMeshSliceCapOption::CreateNewSectionForCap,
		StalkMesh->GetMaterial(FBambooGeometry::SectionCut));

	if (bDetailedStumpCollision)
	{
		StalkMesh->bUseComplexAsSimpleCollision = true;
		for (int32 I = 0; I < StalkMesh->GetNumSections(); ++I)
		{
			FProcMeshSection* Section = StalkMesh->GetProcMeshSection(I);
			Section->bEnableCollision = !Section->ProcIndexBuffer.IsEmpty();
		}
		StalkMesh->ClearCollisionConvexMeshes();
	}
	else
	{
		FBambooGeometry::SetSimpleCollision(StalkMesh);
	}

	if (!OtherHalf)
	{
		return nullptr;
	}

	// 引擎是直接在组件上原地切的，所以树桩本身已经更新好了，这里只需要记账
	RegisterCut(Plane);

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 切片出来的顶点仍然是竹子本地的坐标，所以掉落段的原点直接取竹子的变换
	ABambooCutPiece* Piece = World->SpawnActor<ABambooCutPiece>(
		ABambooCutPiece::StaticClass(), Transform, SpawnParameters);
	if (!Piece)
	{
		OtherHalf->DestroyComponent();
		UE_LOG(LogWind, Warning, TEXT("Bamboo '%s' failed to spawn its cut piece."), *GetName());
		return nullptr;
	}

	FBambooCutImpact Impact;
	Impact.Point = WorldPoint;
	Impact.Direction = FallDirection;
	Impact.Speed = FMath::Max(ImpactSpeed, 0.0f);

	Branches->Transfer(Plane, Piece->GetBranches());
	if (!Piece->InitPieceFromComponent(OtherHalf, Impact, Plane))
	{
		Piece->Destroy();
		return nullptr;
	}

	return Piece;
}
