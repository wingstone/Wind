// Copyright Epic Games, Inc. All Rights Reserved.

#include "WindFieldVortexComponent.h"
#include "DrawDebugHelpers.h"

UWindFieldVortexComponent::UWindFieldVortexComponent()
{
}

FGPUWindSourceData UWindFieldVortexComponent::ToGPUData() const
{
	FGPUWindSourceData Data = {};
	Data.Position = FVector3f(GetComponentLocation());
	Data.Strength = Strength;
	Data.Direction = FVector3f(GetUpVector());
	Data.Radius = FMath::Max(Radius, 1.0f);
	Data.InnerRadius = FMath::Max(InnerRadius, 0.0f);
	Data.InnerRadius = FMath::Min(Data.InnerRadius, Data.Radius);
	Data.HalfHeight = FMath::Max(HalfHeight, Data.Radius);
	Data.FalloffExponent = FalloffExponent;
	Data.WindType = static_cast<uint32>(GetWindType());
	return Data;
}

void UWindFieldVortexComponent::DrawDebug(float Lifetime) const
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
	DrawDebugLine(World, Center - Axis * Data.HalfHeight, Center + Axis * Data.HalfHeight, FColor::Blue, false, Lifetime, 0, 1.5f);
	constexpr int32 NumArrows = 8;
	for (int32 i = 0; i < NumArrows; ++i)
	{
		const float Angle = 2.0f * PI * i / NumArrows;
		const FVector Dir = Rotation.RotateVector(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0));
		const FVector Start = Center + Dir * (0.5f * (Data.Radius + Data.InnerRadius));
		const FVector Tangent = FVector::CrossProduct(Axis, Dir) * (Data.Strength < 0 ? -1.0 : 1.0);
		DrawDebugDirectionalArrow(World, Start, Start + Tangent * (0.25f * Data.Radius), 12.0f, FColor::Green, false, Lifetime, 0, 1.5f);
	}
}
