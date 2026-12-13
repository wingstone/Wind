// Copyright TADemo. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * 闪电几何生成工具。
 * 只依赖 Core 的数学库，供 AThunderLightingActor 以及外部的蓝图函数库共用。
 */
namespace ThunderLightingGeometry
{
	/** 在视点周围的圆形范围内随机生成闪电的起点与终点，终点位于起点正下方 */
	void GenerateLightingPoint(const FVector& ViewPosition, float SpawnDistance, float SpawnHeight, FVector& OutLightingStartPosition, FVector& OutLightingEndPosition);

	/** 根据起点与终点生成带分叉的闪电网格数据 */
	void GenerateLightningMeshData(
		const FVector& StartPosition, const FVector& EndPosition, const FVector& ViewLocation,
		bool bRandomSeed, int32 Seed, int32 InGenerationCount, float SliceWidth, float MinSliceLength, float MaxOffsetScale,
		int32 MustBranchGeneration, float BranchProbability, float BranchProbabilityScalePerGen, float BranchLengthScale, float BranchBias, float BranchAlphaScale,
		float BranchPercentMin, float BranchPercentMax, float BranchRotationMin, float BranchRotationMax,
		TArray<FVector>& OutVertices, TArray<int32>& OutTriangles, TArray<FVector2D>& OutUvs, TArray<FLinearColor>& OutColors);
}
