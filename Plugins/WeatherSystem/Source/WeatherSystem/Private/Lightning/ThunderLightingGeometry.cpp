// Copyright TADemo. All Rights Reserved.

#include "Lightning/ThunderLightingGeometry.h"

#include "Math/RandomStream.h"

namespace
{
	FVector NearestPoint(const FVector& Origin, const FVector& Direction, const FVector& QueryPoint)
	{
		const float ParameterT = (QueryPoint - Origin) | Direction;
		return Origin + ParameterT * Direction;
	}
}

void ThunderLightingGeometry::GenerateLightingPoint(const FVector& ViewPosition, float SpawnDistance, float SpawnHeight, FVector& OutLightingStartPosition, FVector& OutLightingEndPosition)
{
	float RandRadian = FMath::RandRange(0.0f, UE_TWO_PI);
	float PointInCircleX = 0.0f;
	float PointInCircleY = 0.0f;
	FMath::SinCos(&PointInCircleX, &PointInCircleY, RandRadian);

	OutLightingStartPosition = FVector(PointInCircleX * SpawnDistance, PointInCircleY * SpawnDistance, 0.0f) + FVector(ViewPosition.X, ViewPosition.Y, SpawnHeight);
	RandRadian = FMath::RandRange(0.0f, UE_TWO_PI);
	FMath::SinCos(&PointInCircleX, &PointInCircleY, RandRadian);
	float RandomHeight = FMath::RandRange(SpawnHeight * 0.9f, SpawnHeight);
	OutLightingEndPosition = OutLightingStartPosition + FVector(PointInCircleX * SpawnHeight * 0.3, PointInCircleY * SpawnHeight * 0.3, -RandomHeight);
}

void ThunderLightingGeometry::GenerateLightningMeshData(
	const FVector& StartPosition, const FVector& EndPosition, const FVector& ViewLocation,
	bool bRandomSeed, int32 Seed, int32 InGenerationCount, float SliceWidth, float MinSliceLength, float MaxOffsetScale,
	int32 MustBranchGeneration, float BranchProbability, float BranchProbabilityScalePerGen, float BranchLengthScale, float BranchBias, float BranchAlphaScale,
	float BranchPercentMin, float BranchPercentMax, float BranchRotationMin, float BranchRotationMax,
	TArray<FVector>& OutVertices, TArray<int32>& OutTriangles, TArray<FVector2D>& OutUvs, TArray<FLinearColor>& OutColors)
{
	struct FLightingSegment
	{
		FVector StartPos;
		FVector EndPos;
		float StartU;
		float EndU;
		float Alpha = 1.f;
		float SideSign = 1.f;
		FLightingSegment(const FVector& InStartPos, const FVector& InEndPos, float InStartU, float InEndU, float InAlpha, float InSideSign)
			: StartPos(InStartPos), EndPos(InEndPos), StartU(InStartU), EndU(InEndU), Alpha(InAlpha), SideSign(InSideSign)
		{
		}
	};

	FRandomStream RandStream(bRandomSeed ? FMath::Rand() : Seed);

	TArray<FLightingSegment> SegmentList;
	SegmentList.EmplaceAt(0, StartPosition, EndPosition, 0, 1, 1, RandStream.FRand() < 0.5f ? -1.f : 1.f);

	float OriginalSegmentLength;
	FVector OriginalSegmentDirection;
	(EndPosition - StartPosition).ToDirectionAndLength(OriginalSegmentDirection, OriginalSegmentLength);

	FVector ViewDirR = ViewLocation - EndPosition;
	ViewDirR.Z = 0;
	ViewDirR.Normalize();

	const int32 GenerationCount = FMath::Min(InGenerationCount, 20);
	float SplitProbability = BranchProbability;
	for (int32 Idx = 0; Idx < GenerationCount; Idx++)
	{
		TArray<FLightingSegment> Generation = SegmentList;
		SegmentList.Empty(Generation.Num());

		for (int32 SegIdx = 0; SegIdx < Generation.Num(); SegIdx++)
		{
			const FLightingSegment& Segment = Generation[SegIdx];
			FVector AlongDir;
			float SegmentLength;
			(Segment.EndPos - Segment.StartPos).ToDirectionAndLength(AlongDir, SegmentLength);
			if (SegmentLength < MinSliceLength)
			{
				SegmentList.Add(Segment);
				continue;
			}

			const FVector RightDir = AlongDir.Cross(ViewDirR);
			const FVector OutDir = ViewDirR;

			const float Percent = FMath::Lerp(BranchPercentMin, BranchPercentMax, (Idx + 1.f) / GenerationCount);
			FVector MidPos = FMath::Lerp(Segment.StartPos, Segment.EndPos, Percent);
			const float OffsetAmount = SegmentLength * Percent * MaxOffsetScale;
			const float NewSideSign = -Segment.SideSign;
			check(Segment.SideSign != 0);
			const float OffsetSign = Segment.SideSign > 0 ? -1 : 1;
			const float Offset = OffsetSign * RandStream.FRandRange(0, OffsetAmount);
			MidPos += RightDir * Offset;
			const float MidU = FMath::Lerp(Segment.StartU, Segment.EndU, Percent);

			SegmentList.EmplaceAt(SegmentList.Num(), Segment.StartPos, MidPos, Segment.StartU, MidU, Segment.Alpha, NewSideSign);
			SegmentList.EmplaceAt(SegmentList.Num(), MidPos, Segment.EndPos, MidU, Segment.EndU, Segment.Alpha, -NewSideSign);

			if (Idx < MustBranchGeneration || RandStream.FRand() < SplitProbability)
			{
				const FVector BranchDirection = (MidPos - Segment.StartPos).GetSafeNormal();
				const float BranchLengthToEnd = FMath::Sqrt((StartPosition - MidPos).SizeSquared());
				const FVector NearestPointOnLine = NearestPoint(StartPosition, OriginalSegmentDirection, MidPos);
				const float BranchLengthNearest = FMath::Sqrt((NearestPointOnLine - EndPosition).SizeSquared());
				const float BranchLength = FMath::Min(BranchLengthScale * BranchLengthNearest / (Idx + BranchBias), BranchLengthToEnd);

				const float OffsetSign1 = Offset > 0.f ? -1.f : 1.f;
				const float RandomSmallRotation = OffsetSign1 * RandStream.FRandRange(BranchRotationMin, BranchRotationMax);
				const FVector RandomBranchDirection = BranchDirection.RotateAngleAxis(RandomSmallRotation, OutDir);
				const FVector BranchEndPos = MidPos + BranchLength * RandomBranchDirection;
				SegmentList.EmplaceAt(SegmentList.Num(), MidPos, BranchEndPos, MidU, 1.f, Segment.Alpha * BranchAlphaScale, -NewSideSign);
			}
		}
		SplitProbability *= BranchProbabilityScalePerGen;
	}

	int32 BaseIndex = 0;
	for (int32 SegIdx = 0; SegIdx < SegmentList.Num(); ++SegIdx)
	{
		const FLightingSegment& Segment = SegmentList[SegIdx];

		FVector AlongDir;
		float SegmentLength;
		(Segment.EndPos - Segment.StartPos).ToDirectionAndLength(AlongDir, SegmentLength);
		const FVector RightDir = FVector::CrossProduct(AlongDir, ViewDirR);

		FColor VertexColor = FColor::White;
		VertexColor.A = Segment.Alpha * 255;
		{
			const float Width = SliceWidth;
			const FVector CenterPosition = Segment.StartPos - AlongDir * 0.01f * Width;

			OutVertices.Add(CenterPosition + (RightDir * 0.5f * Width));
			OutUvs.Add(FVector2D(Segment.StartU, 0.f));
			OutColors.Add(VertexColor);

			OutVertices.Add(CenterPosition + (-RightDir * 0.5f * Width));
			OutUvs.Add(FVector2D(Segment.StartU, 1.f));
			OutColors.Add(VertexColor);
		}

		{
			const float Width = SliceWidth;
			const FVector CenterPosition = Segment.EndPos + AlongDir * 0.01f * Width;

			OutVertices.Add(CenterPosition + (RightDir * 0.5f * Width));
			OutUvs.Add(FVector2D(Segment.EndU, 0.f));
			OutColors.Add(VertexColor);

			OutVertices.Add(CenterPosition + (-RightDir * 0.5f * Width));
			OutUvs.Add(FVector2D(Segment.EndU, 1.f));
			OutColors.Add(VertexColor);
		}

		const int32 SliceCount = 1;
		const int32 SliceIdx = 0;
		{
			const int32 TL = BaseIndex + 2 * SliceIdx;
			const int32 BL = BaseIndex + 2 * SliceIdx + 1;
			const int32 TR = BaseIndex + 2 * (SliceIdx + 1);
			const int32 BR = BaseIndex + 2 * (SliceIdx + 1) + 1;

			OutTriangles.Add(TL);
			OutTriangles.Add(BL);
			OutTriangles.Add(TR);

			OutTriangles.Add(TR);
			OutTriangles.Add(BL);
			OutTriangles.Add(BR);
		}
		BaseIndex += (SliceCount + 1) * 2;
	}
}
