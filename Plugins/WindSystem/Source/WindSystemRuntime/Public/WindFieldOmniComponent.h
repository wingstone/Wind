// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WindFieldSourceComponent.h"
#include "WindFieldOmniComponent.generated.h"

/**
 * Omni (radial) wind source.
 * Pushes away from the nearest point on the capsule center segment.
 * InnerRadius > Radius swaps the radii and reverses the wind.
 * Suitable for explosions, abilities, fans, etc.
 */
UCLASS(ClassGroup = (Wind), meta = (BlueprintSpawnableComponent, DisplayName = "Wind Field Omni Source"))
class WINDSYSTEMRUNTIME_API UWindFieldOmniComponent : public UWindFieldSourceComponent
{
	GENERATED_BODY()

public:
	UWindFieldOmniComponent();

	/** Base wind strength (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Source")
	float Strength = 300.0f;

	/** Total half-height along local Z including the caps (cm). Values <= outer radius give a sphere. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Source", meta = (ClampMin = "0"))
	float HalfHeight = 0.0f;

	/** Effect radius (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Source", meta = (ClampMin = "1"))
	float Radius = 500.0f;

	/** Inner radius with full strength (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Source", meta = (ClampMin = "0"))
	float InnerRadius = 50.0f;

	/** Falloff exponent (1 = linear, 2 = quadratic, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Source", meta = (ClampMin = "0.001"))
	float FalloffExponent = 1.0f;

	virtual EWindFieldSourceType GetWindType() const override { return EWindFieldSourceType::Omni; }
	virtual FGPUWindSourceData ToGPUData() const override;
	virtual void DrawDebug(float Lifetime = 0.0f) const override;
};
