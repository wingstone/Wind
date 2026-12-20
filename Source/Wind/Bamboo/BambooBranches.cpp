// Copyright Epic Games, Inc. All Rights Reserved.

#include "BambooBranches.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

TArray<FBambooBranchInstance> BambooBranches::Generate(const FBambooStalkParams& Stalk, const FBambooBranchParams& Params)
{
	TArray<FBambooBranchInstance> Result;
	if (!Params.bEnableBranches || !IsValid(Params.BranchSet) || Stalk.Height <= 0.f)
	{
		return Result;
	}

	const auto& Variants = Params.BranchSet->Variants;
	TArray<int32> Choices[2];
	float Totals[2] = {};
	for (int32 I = 0; I < Variants.Num(); ++I)
	{
		const auto& V = Variants[I];
		if (IsValid(V.Mesh) && V.Weight > 0.f && V.ScaleMultiplier > 0.f)
		{
			const int32 Group = V.bDeadBranch ? 1 : 0;
			Choices[Group].Add(I);
			Totals[Group] += V.Weight;
		}
	}
	if (Choices[0].IsEmpty() && Choices[1].IsEmpty())
	{
		return Result;
	}

	FRandomStream Random(Params.RandomSeed);
	const float BaseYaw = Random.FRandRange(0.f, 360.f);
	const int32 MinCount = FMath::Clamp(Params.MinBranchesPerNode, 0, 16);
	const int32 MaxCount = FMath::Clamp(Params.MaxBranchesPerNode, MinCount, 16);
	for (int32 Node = 1; Node < Stalk.NodeCount; ++Node)
	{
		const float Ratio = float(Node) / Stalk.NodeCount;
		if (Ratio < Params.StartHeightRatio || Random.FRand() >= Params.BranchProbability)
		{
			continue;
		}

		const float Height = Stalk.Height / Stalk.NodeCount * Node;
		const float Yaw = BaseYaw + Node * 180.f + Random.FRandRange(-Params.AzimuthJitter, Params.AzimuthJitter);
		const int32 Count = Random.RandRange(MinCount, MaxCount);
		for (int32 J = 0; J < Count; ++J)
		{
			// 枯枝集中在下层，靠近梢部的枝条更短、更直立。
			const float DeadChance = Params.DeadBranchProbability;
			const float Bias = DeadChance * (1.f - DeadChance) * (0.6f - Ratio);
			int32 Group = Random.FRand() < DeadChance + Bias ? 1 : 0;
			if (Choices[Group].IsEmpty())
			{
				Group = 1 - Group;
			}
			float Pick = Random.FRand() * Totals[Group];
			int32 Index = Choices[Group].Last();
			for (int32 Candidate : Choices[Group])
			{
				Pick -= Variants[Candidate].Weight;
				if (Pick <= 0.f)
				{
					Index = Candidate;
					break;
				}
			}

			const auto& V = Variants[Index];
			const float Angle = Yaw + (J - 0.5f * (Count - 1)) * 48.f + Random.FRandRange(-8.f, 8.f);
			const float Rad = FMath::DegreesToRadians(Angle);
			const FVector Out(FMath::Cos(Rad), FMath::Sin(Rad), 0);
			const float Radius = FBambooGeometry::SurfaceRadius(Stalk, Height, Rad);
			const FVector Anchor = FVector(0, 0, Height) + Out * Radius;
			const float Top = FMath::SmoothStep(0.7f, 1.f, Ratio);
			const float Tilt = FMath::Lerp(55.f, 18.f, Top) + Random.FRandRange(-9.f, 9.f);
			const FQuat Rotation = FRotator(-Tilt, Angle, 0).Quaternion() * V.RotationOffset.Quaternion();
			const float Scale = V.ScaleMultiplier * Random.FRandRange(Params.MinBranchScale, Params.MaxBranchScale)
				* (1.f - 0.42f * Top) * (J == 0 ? 1.f : 0.78f);
			if (Scale <= KINDA_SMALL_NUMBER)
			{
				continue;
			}
			const FVector Root = Anchor - Out * FMath::Clamp(Params.RootInset, 0.f, Radius);
			const FVector Origin = Root - Rotation.RotateVector(V.RootOffset * Scale);
			Result.Add({Index, Anchor, FTransform(Rotation, Origin, FVector(Scale))});
		}
	}
	return Result;
}

void BambooBranches::Split(TArray<FBambooBranchInstance>& Standing, const FBambooCutPlane& Plane,
	const FTransform& StalkToPiece, TArray<FBambooBranchInstance>& Falling)
{
	Falling.Reset();
	for (int32 I = Standing.Num() - 1; I >= 0; --I)
	{
		auto& Branch = Standing[I];
		if (FVector::DotProduct(Branch.Anchor - Plane.Point, Plane.Normal) > 0.0)
		{
			auto& Moved = Falling.Add_GetRef(Branch);
			Moved.Anchor = StalkToPiece.TransformPosition(Branch.Anchor);
			Moved.LocalTransform = Branch.LocalTransform * StalkToPiece;
			Standing.RemoveAtSwap(I);
		}
	}
}

void UBambooBranchComponent::Rebuild(const FBambooStalkParams& Stalk, const FBambooBranchParams& Params,
	const TArray<FBambooCutPlane>& Cuts)
{
	bWholeCrown = Params.bCutBelowBranchesOnly;
	Set = Params.BranchSet;
	Instances = BambooBranches::Generate(Stalk, Params);
	TArray<FBambooBranchInstance> Removed;
	for (const auto& Plane : Cuts)
	{
		BambooBranches::Split(Instances, Plane, FTransform::Identity, Removed);
	}
	if (bWholeCrown && !Instances.IsEmpty())
	{
		LowestRoot = Instances[0].Anchor.Z;
		CrownRadius = 0.0;
		for (const auto& Instance : Instances)
		{
			LowestRoot = FMath::Min(LowestRoot, Instance.Anchor.Z);
			CrownRadius = FMath::Max(CrownRadius, Instance.Anchor.Size2D());
		}
	}
	Refresh();
}

bool UBambooBranchComponent::AllowsCut(const FBambooCutPlane& Plane) const
{
	if (!bWholeCrown || Instances.IsEmpty())
	{
		return true;
	}
	// 用包围柱内的最高切点约束斜切，不能只判断轴心高度。
	return Plane.IsValid() && Plane.AxisHeight() + CrownRadius * Plane.Normal.Size2D() / Plane.Normal.Z < LowestRoot;
}

void UBambooBranchComponent::Transfer(const FBambooCutPlane& Plane, UBambooBranchComponent& Piece)
{
	if (Instances.IsEmpty())
	{
		return;
	}
	Piece.Set = Set;
	if (bWholeCrown)
	{
		// 保留原有实例缓冲和世界变换，组件的生命周期一并交给断竹。
		for (auto& Group : Groups)
		{
			if (IsValid(Group))
			{
				Group->Rename(nullptr, Piece.GetOwner(), REN_DontCreateRedirectors | REN_NonTransactional);
				Group->AttachToComponent(Piece.GetOwner()->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
			}
		}
		Piece.Groups = MoveTemp(Groups);
		Instances.Empty();
		return;
	}
	const FTransform Relative = GetOwner()->GetActorTransform().GetRelativeTransform(Piece.GetOwner()->GetActorTransform());
	BambooBranches::Split(Instances, Plane, Relative, Piece.Instances);
	if (!Piece.Instances.IsEmpty())
	{
		Refresh();
		Piece.Refresh();
	}
}

void UBambooBranchComponent::Refresh()
{
	for (auto& Group : Groups)
	{
		if (IsValid(Group))
		{
			Group->DestroyComponent();
		}
	}
	Groups.Reset();
	if (!IsValid(Set) || !IsValid(GetOwner()) || !IsValid(GetOwner()->GetRootComponent()))
	{
		return;
	}
	TMap<UStaticMesh*, TArray<FTransform>> Batches;
	for (const auto& Branch : Instances)
	{
		if (Set->Variants.IsValidIndex(Branch.VariantIndex))
		{
			UStaticMesh* Mesh = Set->Variants[Branch.VariantIndex].Mesh;
			if (IsValid(Mesh))
			{
				Batches.FindOrAdd(Mesh).Add(Branch.LocalTransform);
			}
		}
	}
	for (auto& Pair : Batches)
	{
		auto* Group = NewObject<UInstancedStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
		Groups.Add(Group);
		Group->SetupAttachment(GetOwner()->GetRootComponent());
		Group->SetMobility(EComponentMobility::Movable);
		Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Group->SetGenerateOverlapEvents(false);
		Group->SetCanEverAffectNavigation(false);
		Group->SetStaticMesh(Pair.Key);
		Group->AddInstances(Pair.Value, false, false, false);
		Group->RegisterComponent();
	}
}
