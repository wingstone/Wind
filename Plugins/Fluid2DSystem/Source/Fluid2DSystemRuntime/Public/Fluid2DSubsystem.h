// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/UnrealType.h"
#include "Fluid2DFluidTypes.h"
#include "Fluid2DSimulationStep.h"
#include "Fluid2DSubsystem.generated.h"

class FFluid2DFieldSceneExtension;
class UFluid2DInteractionComponent;
class UFluid2DDensityVolumeComponent;
class UFluid2DFluidConfigComponent;
class AFluid2DFlowVolume;
class UFluid2DSystemSettings;

/**
 * World subsystem managing 2D water fluid simulation
 * Handles player/object interactions with water using shallow water equations
 */
UCLASS()
class FLUID2DSYSTEMRUNTIME_API UFluid2DSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	UFluid2DSubsystem();

	void RegisterDensityVolume(UFluid2DDensityVolumeComponent* Volume);
	void UnregisterDensityVolume(UFluid2DDensityVolumeComponent* Volume);

	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// UTickableWorldSubsystem interface
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickableInEditor() const override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// --- Fluid Simulation Configuration ---
	/** Project-settings defaults; FluidConfig is the effective configuration pushed to the render thread. */
	FFluid2DFluidConfig DefaultFluidConfig;

	/** Effective configuration: project defaults with the per-layer overrides of the registered config components applied. */
	FFluid2DFluidConfig FluidConfig;

	/** True when the layer of InSolverType is simulated this frame. */
	bool IsSolverTypeEnabled(EFluidSolverType InSolverType) const { return FluidConfig.IsSolverTypeEnabled(InSolverType); }

	/** Configuration (domain + solver parameters) of a single solver layer. */
	const FFluid2DSolverConfigBase& GetSolverConfig(EFluidSolverType InSolverType) const { return FluidConfig.GetSolverConfig(InSolverType); }

	/** Rest fluid level (cm) of a single solver layer, used by submerged tests. */
	float GetFluidLevel(EFluidSolverType InSolverType) const { return GetSolverConfig(InSolverType).Fluid2DLevel; }

	void LoadGlobalFluidConfig(const UFluid2DSystemSettings* Settings, EPropertyChangeType::Type ChangeType);
	void ResetState();
	
	void RegisterInteractionComponent(UFluid2DInteractionComponent* Component);
	void UnregisterInteractionComponent(UFluid2DInteractionComponent* Component);

	void RegisterFluidConfigComponent(UFluid2DFluidConfigComponent* Component);
	void UnregisterFluidConfigComponent(UFluid2DFluidConfigComponent* Component);

	void InsertFlowVolume(AFluid2DFlowVolume* Volume);
	void RemoveFlowVolume(AFluid2DFlowVolume* Volume);

	/**
	 * Sample the flow velocity at a world-space location for the primary solver layer (CPU-side approximation).
	 * Uses the same priority-first + BlendRadius blend as the render-thread flow, but
	 * substitutes the mean of FlowNoiseIntensityMin/Max for the noise texture value
	 * since we do not sample the noise texture on the CPU.
	 * Returns FVector2D::ZeroVector when no volume affects the point.
	 */
	FVector2D GetFlowVelocityAt(const FVector& WorldPos) const;

	/** Same as above, restricted to the flow volumes that target the given solver layer. */
	FVector2D GetFlowVelocityAt(const FVector& WorldPos, EFluidSolverType SolverType) const;

	FFluid2DFieldSceneExtension* GetSceneExtension() const;

	void RegisterSnowSource(class UFluid2DSnowInteractionComponent* Source);
	void UnregisterSnowSource(class UFluid2DSnowInteractionComponent* Source);

private:
	TArray<TWeakObjectPtr<UFluid2DDensityVolumeComponent>> DensityVolumes;
	void UpdateSnowCapture();
	void ReleaseSnowCapture();
	TArray<TWeakObjectPtr<class UFluid2DSnowInteractionComponent>> SnowSources;
	TWeakObjectPtr<class AOfflineHeightMapActor> SnowGround;
	TSharedPtr<struct FStreamableHandle> GroundLoad;
	FVector4f GroundUV = FVector4f::Zero();

	UPROPERTY(Transient)
	TObjectPtr<class USceneCaptureComponent2D> SnowCapture;


	UPROPERTY()
	TArray<TObjectPtr<UFluid2DInteractionComponent>> RegisteredInteractionComponents;
	UPROPERTY()
	TArray<TObjectPtr<UFluid2DFluidConfigComponent>> RegisteredFluidConfigComponents;
	UPROPERTY()
	TArray<TObjectPtr<AFluid2DFlowVolume>> FlowVolumes;

	FIntVector2 LastScrollTargetLocationInts[Fluid2DSolverType::Count];

	/** Real time accumulated per layer and not yet converted into a fixed simulation step. */
	// 不足一个 NS 步的运动片段留到下一帧。
	TArray<FFluid2DInteractionData> PartialNSInteractions;
	void CollectNSInteractions(float DeltaTime, float PendingTime, int32 NumSteps,
		TArray<TArray<FFluid2DInteractionData>>& OutSteps);

	FFluid2DFixedStepAccumulator PendingSteps[Fluid2DSolverType::Count];

	/** Compute the world-space location the simulation is sampling around this frame (player pawn / camera / last rendered view). */
	FVector GetSampleLocation() const;

	/**
	 * Resolve the flow volume that should drive the given solver layer at WorldPos.
	 * Returns the winning volume (or nullptr) and the blend weight in [0, 1].
	 */
	AFluid2DFlowVolume* ResolveFlowVolumeAt(const FVector& WorldPos, EFluidSolverType SolverType, float& OutBlendWeight) const;

	void ScrollWorldGrid();

	/**
	 * Converts the elapsed real time of this frame into whole fixed steps per layer and queues them on the
	 * render thread. Ties the simulation update rate to TimeStep instead of the frame rate: a high frame rate
	 * queues no step on most frames, a low frame rate queues several so the simulation keeps up with real time.
	 */
	void UpdateSolverStepRequests(float DeltaTime);

	/** Update fluid configuration on render thread */
	void UpdateFluidConfig();

	/** Send interaction to render thread */
	void UpdateInteractions();

	/** Send global flow data to render thread */
	void UpdateGlobalFlow();
};
