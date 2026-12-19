// Copyright Epic Games, Inc. All Rights Reserved.

#include "WindFieldOmniComponent.h"
#include "DrawDebugHelpers.h"

UWindFieldOmniComponent::UWindFieldOmniComponent()
{
}

FGPUWindSourceData UWindFieldOmniComponent::ToGPUData() const
{
	FGPUWindSourceData Data = {};
	Data.Position = FVector3f(GetComponentLocation());
	Data.Strength = Strength;
	Data.Direction = FVector3f(GetUpVector());
	Data.Radius = FMath::Max(Radius, 1.0f);
	Data.InnerRadius = FMath::Max(InnerRadius, 0.0f);
	// Preserve the original suction convention for both CPU and GPU sampling.
	if (Data.InnerRadius > Data.Radius)
	{
		Swap(Data.InnerRadius, Data.Radius);
		Data.Strength = -Strength;
	}
	Data.HalfHeight = FMath::Max(HalfHeight, Data.Radius);
	Data.FalloffExponent = FalloffExponent;
	Data.WindType = static_cast<uint32>(GetWindType());
	return Data;
}

void UWindFieldOmniComponent::DrawDebug(float Lifetime) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector Center = GetComponentLocation();
	const FGPUWindSourceData Data = ToGPUData();
	const float SegmentHalf = Data.HalfHeight - Data.Radius;
	const FQuat Rotation = GetComponentQuat();
	DrawDebugCapsule(World, Center, Data.HalfHeight, Data.Radius, Rotation, FColor::Cyan, false, Lifetime, 0, 1.5f);
	if (Data.InnerRadius > KINDA_SMALL_NUMBER)
	{
		DrawDebugCapsule(World, Center, SegmentHalf + Data.InnerRadius, Data.InnerRadius, Rotation, FColor::Yellow, false, Lifetime, 0, 0.75f);
	}

	const FVector Axis = GetUpVector();
	auto DrawArrow = [&](const FVector& Origin, const FVector& Dir)
	{
		const FVector Start = Origin + Dir * (0.25f * Data.Radius);
		const FVector End = Origin + Dir * (0.8f * Data.Radius);
		DrawDebugDirectionalArrow(World, Data.Strength < 0 ? End : Start, Data.Strength < 0 ? Start : End,
			15.0f, FColor::Green, false, Lifetime, 0, 1.5f);
	};
	DrawArrow(Center + Axis * SegmentHalf, Axis);
	DrawArrow(Center - Axis * SegmentHalf, -Axis);
	constexpr int32 NumArrows = 8;
	for (int32 i = 0; i < NumArrows; ++i)
	{
		const float Angle = 2.0f * PI * i / NumArrows;
		const FVector Dir = Rotation.RotateVector(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0));
		DrawArrow(Center, Dir);
	}
}
