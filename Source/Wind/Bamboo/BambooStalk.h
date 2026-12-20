// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BambooTypes.h"
#include "BambooBranches.h"
#include "GameFramework/Actor.h"
#include "BambooStalk.generated.h"

class ABambooCutPiece;
class UProceduralMeshComponent;

/**
 * 一根可以砍断的竹子。
 *
 * 本体由 UProceduralMeshComponent 在本地空间生成（Z 轴向上、根部在原点）。砍断时自身网格被
 * 重建成剩下的树桩，同时在切口处生成一个带物理模拟的 ABambooCutPiece 作为倒下的上半段。
 * 切口是一个平面，跟着砍它的东西（剑）的运动方向倾斜；两段都是用同一个平面把整根竹子切开、
 * 再在切口处封口得到的，所以断口严丝合缝。
 *
 * 砍过的树桩**还能继续砍**：每一刀的平面都被记下来，下一刀是在"已经被前面几刀裁过的那一段"
 * 上再切一次，所以可以一节一节往下剁，直到只剩 MinStumpHeight 那么一小截。
 */
UCLASS(meta = (DisplayName = "Bamboo Stalk"))
class ABambooStalk : public AActor
{
	GENERATED_BODY()

public:

	ABambooStalk();

	// AActor interface
	virtual void BeginPlay() override;
	virtual void PostRegisterAllComponents() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** 在本地空间高度 CutHeight 处水平砍断；ImpactSpeed 是砍击速度（厘米/秒），决定断竹被甩出的力度。 */
	UFUNCTION(BlueprintCallable, Category = "Bamboo")
	ABambooCutPiece* Cut(float CutHeight, FVector FallDirection = FVector::ForwardVector, float ImpactSpeed = 0.0f);

	/** 以世界空间命中点的高度作为水平切口。 */
	UFUNCTION(BlueprintCallable, Category = "Bamboo")
	ABambooCutPiece* CutAtLocation(FVector WorldLocation, FVector FallDirection = FVector::ForwardVector, float ImpactSpeed = 0.0f);

	/**
	 * 沿一个平面砍断：WorldPoint 是切口上的一点，WorldNormal 指向倒下的那一半。
	 * 法线会被夹到接近竖直，保证两段还能整段分离；切口越界时会沿 Z 推回竹子内部。
	 * ImpactSpeed 传给断竹作为物理冲量的大小。
	 *
	 * 已经被砍过的竹子还能再砍：这一刀只作用在还立着的那一段上，砍下来的就是两刀之间那段。
	 * 切不动（太低、砍在断口上方、或者上一刀还没过 CutCooldown）时返回 nullptr。
	 */
	UFUNCTION(BlueprintCallable, Category = "Bamboo")
	ABambooCutPiece* CutAlongPlane(FVector WorldPoint, FVector WorldNormal, FVector FallDirection = FVector::ForwardVector, float ImpactSpeed = 0.0f);

	/** 是否已经被砍过（砍过的树桩仍然可以继续砍，见 CanBeCut）。 */
	UFUNCTION(BlueprintPure, Category = "Bamboo")
	bool IsCut() const { return bCut; }

	/**
	 * 这一刀会不会真的砍下来：已经只剩根部那一小截、或者上一刀还没过 CutCooldown 时为 false。
	 * 剑每次扫到竹子都先问这个，避免同一次挥砍在相邻几帧里连着剁出好几段。
	 */
	UFUNCTION(BlueprintPure, Category = "Bamboo")
	bool CanBeCut() const;

	/** 还没被砍掉的部分的高度（轴心处）。 */
	UFUNCTION(BlueprintPure, Category = "Bamboo")
	float GetRemainingHeight() const { return RemainingHeight; }

	/** 竹子的外形参数。 */
	const FBambooStalkParams& GetParams() const { return Params; }

protected:

	/** 重建自身网格：按记录下来的每一刀，把整根竹子裁成还立着的那一段。 */
	void RebuildMesh();

	/** 关掉自定义切面时的那条路：直接调 UKismetProceduralMeshLibrary::SliceProceduralMesh。 */
	ABambooCutPiece* CutWithEngineSlice(FVector WorldPoint, FVector WorldNormal, FVector FallDirection, float ImpactSpeed);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bamboo", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UProceduralMeshComponent> StalkMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bamboo")
	FBambooStalkParams Params;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bamboo")
	FBambooBranchParams BranchParams;

	UPROPERTY(VisibleAnywhere, Category = "Bamboo")
	TObjectPtr<UBambooBranchComponent> Branches;

	/**
	 * 开启时用本项目自带的切面几何：整根竹子建成闭合网格后用平面裁开，切口是环状（中空）、
	 * 沿平面切开内外壁与节内隔膜，断开的两段严丝合缝。
	 * 关闭时直接用引擎的 UKismetProceduralMeshLibrary::SliceProceduralMesh，切口会被封成实心、
	 * 也没有节环/隔膜的额外处理，可以拿来对照。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bamboo")
	bool bUseCustomCutMesh = true;

	/** 砍断后继续使用逐三角形树桩碰撞，适合需要探测内腔的场景；关闭时使用轻量凸包。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bamboo")
	bool bDetailedStumpCollision = false;

	/** 两刀之间的最短间隔（秒），防止同一次挥砍在相邻几帧里连续砍出好几段。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bamboo", meta = (ClampMin = "0"))
	float CutCooldown = 0.2f;

private:

	/**
	 * 按记录下来的每一刀，把整根竹子裁成现在立着的那一段（依次取每个平面的负侧）。
	 * 之后每一刀都以这份几何为输入，所以砍过的树桩可以继续砍。
	 */
	void BuildStandingSections(TArray<FBambooMeshSection>& OutSections) const;

	/** 轴心处还立着的高度：所有刀的平面在轴心处的最低者。 */
	float ComputeRemainingHeight() const;

	/** 砍成功之后记账：记录这一刀、刷新剩余高度与冷却时间。 */
	void RegisterCut(const FBambooCutPlane& Plane);

	/** 砍断后剩下的高度（轴心处）；未砍时等于 Params.Height。 */
	UPROPERTY(VisibleInstanceOnly, Category = "Bamboo", meta = (AllowPrivateAccess = "true"))
	float RemainingHeight = 500.0f;

	UPROPERTY(VisibleInstanceOnly, Category = "Bamboo", meta = (AllowPrivateAccess = "true"))
	bool bCut = false;

	/** 已经砍过的每一刀，按砍的先后顺序。 */
	TArray<FBambooCutPlane> Cuts;

	/** 上一刀的时间（世界时间秒），配合 CutCooldown 用；初始值让第一刀永远可以砍。 */
	float LastCutTime = -1000.0f;
};
