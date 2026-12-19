#pragma once

#include "Components/ActorComponent.h"
#include "Fluid2DSnowInteractionComponent.generated.h"

/** Registers the owner's selected meshes for snow depth capture. */
UCLASS(ClassGroup=(Fluid2D), meta=(BlueprintSpawnableComponent))
class FLUID2DSYSTEMRUNTIME_API UFluid2DSnowInteractionComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	/** Leave empty to capture all visible meshes on this actor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Snow")
	FName MeshTag;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};
