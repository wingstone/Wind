// Copyright TADemo. All Rights Reserved.

#include "Actors/ThunderLightingActor.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Curves/CurveFloat.h"
#include "DrawDebugHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Lightning/ThunderLightingGeometry.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

UE_DISABLE_OPTIMIZATION_SHIP

namespace
{
	const FName LightingIntensityName(TEXT("LightingIntensity"));
	const FName LightingPlayTimeName(TEXT("LightingPlayTime"));
	const FName LightingColorName(TEXT("LightingColor"));
	const FName LightingPositionName(TEXT("LightingPosition"));
}

AThunderLightingActor::AThunderLightingActor()
{
	// 自行驱动，放置到场景里即可工作
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	LightningMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("LightningMesh"));
	LightningMesh->SetupAttachment(RootComponent);
	LightningMesh->SetRelativeLocation(FVector::ZeroVector);
	LightningMesh->SetCollisionProfileName(TEXT("NoCollision"));
	LightningMesh->SetCanEverAffectNavigation(false);
	LightningMesh->SetCastShadow(false);
	LightningMesh->SetGenerateOverlapEvents(false);
	// 不能用父组件包围盒：根组件是纯 USceneComponent，包围盒是零尺寸，
	// 而闪电生成在距 Actor 上百万单位的高空，会导致整个网格被视锥剔除
	LightningMesh->bUseAttachParentBound = false;
	LightningMesh->SetVisibility(false);

	LightningLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("LightningLight"));
	LightningLight->SetupAttachment(RootComponent);
	LightningLight->SetIntensity(0.0f);
	LightningLight->SetCastShadows(false);
	LightningLight->SetAtmosphereSunLight(false);
	LightningLight->SetForwardShadingPriority(-1);

	ThunderstormIntensity = 1.0f;
	bUsePlayerCameraLocation = true;

	ThunderLightingDuration = 0.5f;
	ThunderLightingSpawnLightingHeight = 1500000.0f;
	ThunderLightingSpawnLightingRadius = 1000000.0f;
	ThunderLightingMeshIntensity = 200000.0f;
	ThunderLightingMeshColor = FLinearColor(0.37f, 0.67f, 1.0f);
	ThunderLightingLightIntensity = 10.0f;
	ThunderLightingLightColor = FLinearColor::White;
	ThunderLightingCloudLightIntensity = 300.0f;
	ThunderLightingMeshGeneration = 15.0f;
	ThunderLightingSliceWidth = 2000.0f;
	ThunderLightingMinSliceLength = 3000.0f;
	ThunderLightingMustBranchGeneration = 1.0f;

	bDrawDebugLightningStart = false;
	DebugLightningStartSphereRadius = 10000.0f;
	DebugLightningStartColor = FColor::Yellow;
	DebugLightningDrawDuration = 2.0f;
}

void AThunderLightingActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateThunderLighting(DeltaSeconds);
}

#if WITH_EDITOR
void AThunderLightingActor::PreSave(FObjectPreSaveContext ObjectSaveContext)
{
	Super::PreSave(ObjectSaveContext);
	ClearDynamicMaterials();
}
#endif

void AThunderLightingActor::SetThunderstormIntensity(float InIntensity)
{
	ThunderstormIntensity = FMath::Clamp(InIntensity, 0.0f, 1.0f);
}

void AThunderLightingActor::TriggerLightning()
{
	const FVector ViewLocation = ResolveViewLocation();

	FVector StartPosition;
	FVector EndPosition;
	SpawnLightning(ViewLocation, StartPosition, EndPosition);

	// 云层被照亮的位置只在闪电开始时写入，强度由播放过程更新
	SetCloudLightingPosition(StartPosition);

	DrawDebugLightningStart(StartPosition);

	bPlaying = true;
	bMeshVisible = true;
	AccumulateTime = 0.0f;
	PlayTime = 0.0f;
}

void AThunderLightingActor::SetCloudMaterialInstance(UMaterialInstanceDynamic* InCloudMaterialInstance)
{
	CloudMaterialInstance = InCloudMaterialInstance;
}

FVector AThunderLightingActor::ResolveViewLocation() const
{
	if (bUsePlayerCameraLocation)
	{
		if (const APlayerCameraManager* CameraManager = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			return CameraManager->GetCameraLocation();
		}
	}

	return GetActorLocation();
}

float AThunderLightingActor::EvaluateLightningIntensity(float NormalizeTime) const
{
	if (ThunderLightingCurve)
	{
		return ThunderLightingCurve->GetFloatValue(NormalizeTime);
	}

	// 未配置曲线时使用正弦脉冲，未指定资源的场景也能看到闪烁
	return FMath::Sin(FMath::Clamp(NormalizeTime, 0.0f, 1.0f) * PI);
}

void AThunderLightingActor::UpdateThunderLighting(float DeltaTime)
{
	EnsureDynamicMaterialInstance();
	EnsureLightFunctionMaterial();

	AccumulateTime += DeltaTime;

	if (ThunderstormIntensity > 0.001f)
	{
		const float Interval = FMath::Max(1.0f, (1.0f - ThunderstormIntensity) * 100.0f + ThunderstormIntensity * FMath::RandRange(0.0f, 2.0f));	// 最少间隔一秒
		if (AccumulateTime > Interval + ThunderLightingDuration)
		{
			TriggerLightning();
		}
	}
	else
	{
		bMeshVisible = false;
	}

	if (bPlaying)
	{
		PlayTime += DeltaTime;

		if (PlayTime < ThunderLightingDuration)
		{
			const float NormalizeTime = ThunderLightingDuration > KINDA_SMALL_NUMBER ? PlayTime / ThunderLightingDuration : 1.0f;
			const float LightingIntensity = EvaluateLightningIntensity(NormalizeTime);

			if (LightningMeshMID)
			{
				LightningMeshMID->SetScalarParameterValue(LightingIntensityName, LightingIntensity * ThunderLightingMeshIntensity);
				LightningMeshMID->SetScalarParameterValue(LightingPlayTimeName, NormalizeTime);
				LightningMeshMID->SetVectorParameterValue(LightingColorName, ThunderLightingMeshColor);
			}

			LightningLight->SetIntensity(LightingIntensity * ThunderLightingLightIntensity);
			LightningLight->SetLightColor(ThunderLightingLightColor);

			SetCloudLightingIntensity(LightingIntensity * ThunderLightingCloudLightIntensity);
		}
		else
		{
			bPlaying = false;
			bMeshVisible = false;
			LightningLight->SetIntensity(0.0f);
			ClearCloudLighting();
		}
	}

	LightningMesh->SetVisibility(bMeshVisible);
}

void AThunderLightingActor::SpawnLightning(const FVector& ViewLocation, FVector& OutStartPosition, FVector& OutEndPosition)
{
	ThunderLightingGeometry::GenerateLightingPoint(ViewLocation, ThunderLightingSpawnLightingRadius, ThunderLightingSpawnLightingHeight, OutStartPosition, OutEndPosition);

	const float BranchProbability = FMath::RandRange(0.1f, 0.8f);
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector2D> Uvs;
	TArray<FLinearColor> Colors;
	ThunderLightingGeometry::GenerateLightningMeshData(OutStartPosition, OutEndPosition, ViewLocation,
		true /*RandomSeed*/,
		0 /*Seed*/,
		static_cast<int32>(ThunderLightingMeshGeneration),
		ThunderLightingSliceWidth,
		ThunderLightingMinSliceLength,
		0.5f /*MaxOffsetScale*/,
		static_cast<int32>(ThunderLightingMustBranchGeneration),
		BranchProbability /*BranchProbability*/,
		0.5f /*BranchProbabilityScalePerGen*/,
		1.0f /*BranchLengthScale*/,
		1.0f /*BranchBias*/,
		0.5f /*BranchAlphaScale*/,
		0.3f /*BranchPercentMin*/,
		0.6f /*BranchPercentMax*/,
		20.0f /*BranchRotationMin*/,
		40.0f /*BranchRotationMax*/,
		Vertices, Triangles, Uvs, Colors);

	TArray<FVector> EmptyNormals;
	TArray<FVector2D> EmptyUVs;
	TArray<FProcMeshTangent> EmptyTangents;

	// 几何生成器输出的是世界坐标，转成组件局部坐标，避免 Actor 变换导致闪电偏移
	const FTransform MeshTransform = LightningMesh->GetComponentTransform();
	for (FVector& Vertex : Vertices)
	{
		Vertex = MeshTransform.InverseTransformPosition(Vertex);
	}

	LightningMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, EmptyNormals, Uvs, EmptyUVs, EmptyUVs, EmptyUVs, Colors, EmptyTangents, false);
	LightningLight->SetWorldRotation((ViewLocation - OutStartPosition).Rotation().Quaternion());
}

void AThunderLightingActor::EnsureDynamicMaterialInstance()
{
	if (LightningMeshMID && LightningMeshMID->Parent != ThunderLightingMeshMI)
	{
		// 父材质变化后原有的动态材质实例失效
		LightningMeshMID = nullptr;
	}

	if (ThunderLightingMeshMI && !LightningMeshMID)
	{
		LightningMeshMID = LightningMesh->CreateDynamicMaterialInstance(0, ThunderLightingMeshMI, FName(TEXT("ThunderLightingMID")));
	}

	// 没有材质时网格会用默认材质渲染，几乎看不见，这里提示一次
	if (!ThunderLightingMeshMI && !bWarnedMissingMeshMaterial)
	{
		bWarnedMissingMeshMaterial = true;
		UE_LOG(LogTemp, Warning, TEXT("%s: ThunderLightingMeshMI 未设置，闪电网格将使用默认材质渲染"), *GetName());
	}
}

void AThunderLightingActor::EnsureLightFunctionMaterial()
{
	if (AppliedLightFunctionMI != ThunderLightingFunctionMI)
	{
		AppliedLightFunctionMI = ThunderLightingFunctionMI;
		LightningLight->SetLightFunctionMaterial(AppliedLightFunctionMI);
	}
}

void AThunderLightingActor::SetCloudLightingPosition(const FVector& InPosition)
{
	if (UMaterialInstanceDynamic* CloudMID = CloudMaterialInstance.Get())
	{
		CloudMID->SetVectorParameterValue(LightingPositionName, FLinearColor(InPosition));
	}
}

void AThunderLightingActor::SetCloudLightingIntensity(float InIntensity)
{
	if (UMaterialInstanceDynamic* CloudMID = CloudMaterialInstance.Get())
	{
		CloudMID->SetScalarParameterValue(LightingIntensityName, InIntensity);
	}
}

void AThunderLightingActor::ClearCloudLighting()
{
	if (UMaterialInstanceDynamic* CloudMID = CloudMaterialInstance.Get())
	{
		CloudMID->SetScalarParameterValue(LightingIntensityName, 0.0f);
		CloudMID->SetVectorParameterValue(LightingPositionName, FLinearColor::Black);
	}
}

void AThunderLightingActor::ClearDynamicMaterials()
{
	LightningMesh->SetMaterial(0, ThunderLightingMeshMI);
	LightningMeshMID = nullptr;
}

void AThunderLightingActor::DrawDebugLightningStart(const FVector& InStartPosition) const
{
#if ENABLE_DRAW_DEBUG
	if (!bDrawDebugLightningStart)
	{
		return;
	}

	// 闪电位于高空，关掉深度检测的线框球体更容易在场景里定位
	DrawDebugSphere(GetWorld(), InStartPosition, DebugLightningStartSphereRadius, 16, DebugLightningStartColor,
		false, DebugLightningDrawDuration, 0, 0.0f);
#endif
}

UE_ENABLE_OPTIMIZATION_SHIP
