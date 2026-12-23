// Copyright TADemo. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Fluid2DDensityVolumeComponent.generated.h"

class UMaterialInterface;

UENUM(BlueprintType)
enum class EFluid2DDensityInjectionMode : uint8
{
	Add UMETA(DisplayName="Add"),
	Target UMETA(DisplayName="Target"),
	Remove UMETA(DisplayName="Remove"),
	Impulse UMETA(DisplayName="Impulse")
};

UCLASS(ClassGroup=Fluid2D, meta=(BlueprintSpawnableComponent))
class FLUID2DSYSTEMRUNTIME_API UFluid2DDensityVolumeComponent : public UBoxComponent
{
	GENERATED_BODY()

public:
	UFluid2DDensityVolumeComponent();

	/** 体积材质的消光红通道定义密度分布。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid2D|Density")
	TObjectPtr<UMaterialInterface> DensityMaterial;

	/** 每秒注入量、趋近或移除速率，脉冲模式下为单次总量。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid2D|Density", meta=(ClampMin="0"))
	float DensityRate = 1.f;

	/** 从边缘向内淡化的距离，占各轴半尺寸的比例。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid2D|Density", meta=(ClampMin="0", ClampMax="1"))
	float EdgeFade = 0.1f;

	/** 选择密度混合方式，脉冲需要调用触发函数。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid2D|Density")
	EFluid2DDensityInjectionMode InjectionMode = EFluid2DDensityInjectionMode::Add;

	/** 暂停注入时保留 NS 网格中的历史密度。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid2D|Density")
	bool bEnabled = true;

	UFUNCTION(BlueprintCallable, Category="Fluid2D|Density")
	void TriggerImpulse() { ++ImpulseSerial; }

protected:
	virtual void OnRegister() override;
	virtual void OnUnregister() override;

private:
	friend class UFluid2DSubsystem;
	// 游戏线程递增序号，已提交序号仅由渲染线程访问。
	TSharedRef<uint64, ESPMode::ThreadSafe> Consumed = MakeShared<uint64, ESPMode::ThreadSafe>(0);
	uint64 ImpulseSerial = 0;
};
