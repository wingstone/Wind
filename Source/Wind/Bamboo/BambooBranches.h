// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "BambooTypes.h"
#include "BambooBranches.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

USTRUCT(BlueprintType)
struct FBambooBranchVariant
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0"))
	float Weight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo")
	bool bDeadBranch = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0"))
	float ScaleMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo")
	FRotator RotationOffset = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo")
	FVector RootOffset = FVector::ZeroVector;
};

UCLASS(BlueprintType)
class UBambooBranchSet : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bamboo")
	TArray<FBambooBranchVariant> Variants;
};

USTRUCT(BlueprintType)
struct FBambooBranchParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo")
	bool bEnableBranches = true;

	/** 只允许在最低枝根下方砍断，整组竹枝随断竹移动，无需拆分实例。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (EditCondition = "bEnableBranches"))
	bool bCutBelowBranchesOnly = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo")
	TObjectPtr<UBambooBranchSet> BranchSet = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo")
	int32 RandomSeed = 12345;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0", ClampMax = "1"))
	float StartHeightRatio = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0", ClampMax = "1"))
	float BranchProbability = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0", ClampMax = "16"))
	int32 MinBranchesPerNode = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0", ClampMax = "16"))
	int32 MaxBranchesPerNode = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0"))
	float MinBranchScale = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0"))
	float MaxBranchScale = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0", Units = "deg"))
	float AzimuthJitter = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0", ClampMax = "1"))
	float DeadBranchProbability = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bamboo", meta = (ClampMin = "0", Units = "cm"))
	float RootInset = 0.5f;
};

struct FBambooBranchInstance
{
	int32 VariantIndex;
	FVector Anchor;
	FTransform LocalTransform;
};

namespace BambooBranches
{
	TArray<FBambooBranchInstance> Generate(const FBambooStalkParams& Stalk, const FBambooBranchParams& Params);
	void Split(TArray<FBambooBranchInstance>& Standing, const FBambooCutPlane& Plane,
		const FTransform& StalkToPiece, TArray<FBambooBranchInstance>& Falling);
}

UCLASS()
class UBambooBranchComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	void Rebuild(const FBambooStalkParams& Stalk, const FBambooBranchParams& Params, const TArray<FBambooCutPlane>& Cuts);
	bool AllowsCut(const FBambooCutPlane& Plane) const;
	void Transfer(const FBambooCutPlane& Plane, UBambooBranchComponent& Piece);

private:
	void Refresh();

	// 有枝叶时缓存包围柱，挥砍只需一次平面高度计算。
	bool bWholeCrown = false;
	double LowestRoot = 0.0;
	double CrownRadius = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UBambooBranchSet> Set;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Groups;

	TArray<FBambooBranchInstance> Instances;
};
