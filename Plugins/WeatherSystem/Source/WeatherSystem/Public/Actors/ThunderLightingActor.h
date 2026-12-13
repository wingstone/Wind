// Copyright TADemo. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/ObjectSaveContext.h"
#include "ThunderLightingActor.generated.h"

class UCurveFloat;
class UDirectionalLightComponent;
class UMaterialInstance;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

/**
 * 雨天闪电效果。
 *
 * 自带 Tick、网格与光照组件，可以在场景中单独放置运行，不依赖其它天气插件：
 * - 由 ThunderstormIntensity 决定闪电出现的频率，为 0 时停止；
 * - 默认从玩家相机位置生成闪电，也可改用 Actor 自身位置；
 * - 材质与亮度曲线都是可选资源，未设置时使用内置的默认表现。
 * 外部天气系统也可以通过 SetThunderstormIntensity / TriggerLightning 来驱动它。
 */
UCLASS(BlueprintType, Blueprintable)
class WEATHERSYSTEM_API AThunderLightingActor : public AActor
{
	GENERATED_BODY()

public:
	AThunderLightingActor();

	//~ Begin AActor
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }
#if WITH_EDITOR
	virtual void PreSave(FObjectPreSaveContext ObjectSaveContext) override;
#endif
	//~ End AActor

	/** 设置雷暴强度[0,1]，越大闪电越频繁，为 0 时停止生成新的闪电 */
	UFUNCTION(BlueprintCallable, Category = "Weather|ThunderLighting")
	void SetThunderstormIntensity(float InIntensity);

	UFUNCTION(BlueprintPure, Category = "Weather|ThunderLighting")
	float GetThunderstormIntensity() const { return ThunderstormIntensity; }

	/** 立刻生成一道闪电 */
	UFUNCTION(BlueprintCallable, Category = "Weather|ThunderLighting")
	void TriggerLightning();

	/** 设置体积云材质实例，设置后闪电会照亮云层；传入空表示解除 */
	UFUNCTION(BlueprintCallable, Category = "Weather|ThunderLighting")
	void SetCloudMaterialInstance(UMaterialInstanceDynamic* InCloudMaterialInstance);

	UFUNCTION(BlueprintPure, Category = "Weather|ThunderLighting")
	UProceduralMeshComponent* GetLightningMesh() const { return LightningMesh; }

	UFUNCTION(BlueprintPure, Category = "Weather|ThunderLighting")
	UDirectionalLightComponent* GetLightningLight() const { return LightningLight; }

#pragma region Components
	/** 闪电网格组件 */
	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category = "Default")
	TObjectPtr<UProceduralMeshComponent> LightningMesh;

	/** 闪电光照组件 */
	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category = "Default")
	TObjectPtr<UDirectionalLightComponent> LightningLight;
#pragma endregion

#pragma region Controls
	/** 雷暴强度[0,1]，决定闪电出现的频率 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Interp, Category = "Weather|ThunderLighting", meta = (UIMin = "0.0", UIMax = "1.0", ClampMin = "0.0", ClampMax = "1.0"))
	float ThunderstormIntensity;

	/** 是否从玩家相机位置生成闪电，关闭后使用 Actor 自身位置 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting")
	bool bUsePlayerCameraLocation;

	/** 闪电网格材质，未设置时沿用网格组件当前的材质 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting")
	TObjectPtr<UMaterialInstance> ThunderLightingMeshMI;

	/** 闪电光照的 Light Function 材质，用于让闪电带有分叉细节 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting")
	TObjectPtr<UMaterialInstance> ThunderLightingFunctionMI;

	/** 闪电亮度变化曲线，范围0-1，未设置时使用内置的正弦脉冲 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting")
	TObjectPtr<UCurveFloat> ThunderLightingCurve;

	/** 单个闪电持续时间,单位秒 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", Interp)
	float ThunderLightingDuration;

	/** 闪电位置所在的高度 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", Interp)
	float ThunderLightingSpawnLightingHeight;

	/** 闪电位置所在的范围 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", Interp)
	float ThunderLightingSpawnLightingRadius;

	/** 闪电mesh的强度 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", Interp)
	float ThunderLightingMeshIntensity;

	/** 闪电mesh的颜色 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", Interp)
	FLinearColor ThunderLightingMeshColor;

	/** 闪电光照的强度 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", Interp)
	float ThunderLightingLightIntensity;

	/** 闪电光照的颜色 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", Interp)
	FLinearColor ThunderLightingLightColor;

	/** 闪电照亮云层的强度 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", Interp)
	float ThunderLightingCloudLightIntensity;

	/** 闪电迭代次数 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", AdvancedDisplay)
	float ThunderLightingMeshGeneration;

	/** 闪电分段的宽度 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", AdvancedDisplay)
	float ThunderLightingSliceWidth;

	/** 闪电最小分段长度 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", AdvancedDisplay)
	float ThunderLightingMinSliceLength;

	/** 闪电分支最少迭代次数 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting", AdvancedDisplay)
	float ThunderLightingMustBranchGeneration;

	/** 触发闪电时在起点处绘制 Debug 球体 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting|Debug")
	bool bDrawDebugLightningStart;

	/** Debug 球体的半径 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting|Debug", meta = (EditCondition = "bDrawDebugLightningStart", ClampMin = "0.0"))
	float DebugLightningStartSphereRadius;

	/** Debug 球体的颜色 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting|Debug", meta = (EditCondition = "bDrawDebugLightningStart"))
	FColor DebugLightningStartColor;

	/** Debug 球体的持续时间，单位秒 */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Weather|ThunderLighting|Debug", meta = (EditCondition = "bDrawDebugLightningStart", ClampMin = "0.0"))
	float DebugLightningDrawDuration;
#pragma endregion

private:
	/** 每帧推进闪电的生成与播放 */
	void UpdateThunderLighting(float DeltaTime);

	/** 生成一道新的闪电，只负责网格、光照与云层照亮位置 */
	void SpawnLightning(const FVector& ViewLocation, FVector& OutStartPosition, FVector& OutEndPosition);

	/** 闪电生成与光照朝向参考的位置 */
	FVector ResolveViewLocation() const;

	/** 闪电亮度，未配置曲线时使用正弦脉冲 */
	float EvaluateLightningIntensity(float NormalizeTime) const;

	/** 按需创建闪电网格的动态材质实例 */
	void EnsureDynamicMaterialInstance();

	/** 按需设置闪电光照的 Light Function 材质 */
	void EnsureLightFunctionMaterial();

	/** 写入云层被照亮的位置 */
	void SetCloudLightingPosition(const FVector& InPosition);

	/** 写入云层被照亮的强度 */
	void SetCloudLightingIntensity(float InIntensity);

	/** 清除云层的闪电参数 */
	void ClearCloudLighting();

	/** 清空动态材质实例，恢复基础材质（编辑器保存前调用） */
	void ClearDynamicMaterials();

	/** 在闪电起点绘制 Debug 球体 */
	void DrawDebugLightningStart(const FVector& InStartPosition) const;

	/** 闪电网格的动态材质实例 */
	UPROPERTY(Transient, SkipSerialization)
	TObjectPtr<UMaterialInstanceDynamic> LightningMeshMID;

	/** 已应用到光照组件的 Light Function 材质 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstance> AppliedLightFunctionMI;

	/** 可选的体积云材质实例，用于让闪电照亮云层 */
	TWeakObjectPtr<UMaterialInstanceDynamic> CloudMaterialInstance;

	/** 闪电累积时间 */
	float AccumulateTime = 0.0f;
	/** 闪电播放时间 */
	float PlayTime = 0.0f;
	/** 是否正在播放闪电 */
	bool bPlaying = false;
	/** 是否显示闪电网格 */
	bool bMeshVisible = false;

	/** 是否已经提示过未配置闪电材质 */
	bool bWarnedMissingMeshMaterial = false;
};