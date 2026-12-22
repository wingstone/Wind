// Copyright TADemo. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "WindFieldDensityVolumeComponent.generated.h"

class UMaterialInterface;

UENUM(BlueprintType)
enum class EWindDensityInjectionMode : uint8
{
	Add UMETA(DisplayName="Add"),
	Target UMETA(DisplayName="Target"),
	Remove UMETA(DisplayName="Remove"),
	Impulse UMETA(DisplayName="Impulse")
};

UCLASS(ClassGroup=Wind, meta=(BlueprintSpawnableComponent))
class WINDSYSTEMRUNTIME_API UWindFieldDensityVolumeComponent : public UBoxComponent
{
	GENERATED_BODY()

public:
	UWindFieldDensityVolumeComponent();

	/** 体积材质的消光红通道定义密度分布。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Density")
	TObjectPtr<UMaterialInterface> DensityMaterial;

	/** 每秒注入量、趋近或移除速率，脉冲模式下为单次总量。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Density", meta=(ClampMin="0"))
	float DensityRate = 1.f;

	/** 从边缘向内淡化的距离，占各轴半尺寸的比例。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Density", meta=(ClampMin="0", ClampMax="1"))
	float EdgeFade = 0.1f;

	/** 选择密度混合方式，脉冲需要调用触发函数。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Density")
	EWindDensityInjectionMode InjectionMode = EWindDensityInjectionMode::Add;

	/** 暂停注入时保留风场中的历史密度。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind|Density")
	bool bEnabled = true;

	UFUNCTION(BlueprintCallable, Category="Wind|Density")
	void TriggerImpulse() { ++ImpulseSerial; }

	// 记录已被消费的脉冲序号，供渲染线程去重
	TSharedRef<uint64, ESPMode::ThreadSafe> Consumed = MakeShared<uint64, ESPMode::ThreadSafe>(0);
	uint64 GetImpulseSerial() const { return ImpulseSerial; }

protected:
	virtual void OnRegister() override;
	virtual void OnUnregister() override;

private:
	uint64 ImpulseSerial = 0;
};
