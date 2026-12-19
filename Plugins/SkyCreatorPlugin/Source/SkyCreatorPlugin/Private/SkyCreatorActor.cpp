// Copyright 2022 Dmitry Karpukhin. All Rights Reserved.

#include "SkyCreatorActor.h"
#include "Components/SceneComponent.h"
#include "Runtime/CoreUObject/Public/UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Engine/Canvas.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "Runtime/Launch/Resources/Version.h"

// Sets default values
ASkyCreator::ASkyCreator(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{

	//Structure to hold one-time initialization
	struct FConstructorStatics
	{
		// Find Textures
		ConstructorHelpers::FObjectFinder<UTexture2D> BillboardIcon;
		ConstructorHelpers::FObjectFinder<UTexture2D> StarMapTexture;
		ConstructorHelpers::FObjectFinder<UTextureRenderTarget2D> OcclusionRT;
//		ConstructorHelpers::FObjectFinder<UTextureRenderTarget2D> RainRipplesPropagationFrame1;
//		ConstructorHelpers::FObjectFinder<UTextureRenderTarget2D> RainRipplesPropagationFrame2;
//		ConstructorHelpers::FObjectFinder<UTextureRenderTarget2D> RainRipplesPropagationFrame3;
		ConstructorHelpers::FObjectFinder<UTextureRenderTarget2D> RainRipplesNormalRT;
		// Find Materials
		ConstructorHelpers::FObjectFinder<UMaterialInterface> VolumetricCloudMaterial;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> VolumetricCloudMaterial_GC0_MSAOC0;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> VolumetricCloudMaterial_GC0_MSAOC1;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> VolumetricCloudMaterial_GC0_MSAOC2;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> VolumetricCloudMaterial_GC1_MSAOC0;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> VolumetricCloudMaterial_GC1_MSAOC1;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> VolumetricCloudMaterial_GC1_MSAOC2;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> SkySphereMaterial;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> RainRipplesPropagation;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> RainRipplesForce;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> RainRipplesNormal;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> PostProcessWorldHeight;
		ConstructorHelpers::FObjectFinder<UMaterialInterface> DirectionalLightFunction;
		// Find misc
		ConstructorHelpers::FObjectFinder<UNiagaraSystem> NiagaraSystem;
		ConstructorHelpers::FObjectFinder<UStaticMesh> Compass;
		ConstructorHelpers::FObjectFinder<UStaticMesh> SkySphere;
		ConstructorHelpers::FObjectFinder<USkyCreatorWeatherPreset> DefaultWeatherPreset;
		ConstructorHelpers::FObjectFinder<UMaterialParameterCollection> SkyCreatorMPC;

		FConstructorStatics()
			: BillboardIcon(TEXT("Texture2D'/SkyCreatorPlugin/Textures/Icons/T_SkyCreator_BillboardIcon'"))
			, StarMapTexture(TEXT("Texture2D'/SkyCreatorPlugin/Textures/SkySphere/TC_SC_StarMap_4K'"))
			, OcclusionRT(TEXT("Texture2D'/SkyCreatorPlugin/Textures/Occlusion/RT_SC_WorldHeightmap'"))
//			, RainRipplesPropagationFrame1(TEXT("Texture2D'/SkyCreatorPlugin/Textures/WeatherMaterialFX/RT_SC_RainRipples_Propagation_Frame1'"))
//			, RainRipplesPropagationFrame2(TEXT("Texture2D'/SkyCreatorPlugin/Textures/WeatherMaterialFX/RT_SC_RainRipples_Propagation_Frame2'"))
//			, RainRipplesPropagationFrame3(TEXT("Texture2D'/SkyCreatorPlugin/Textures/WeatherMaterialFX/RT_SC_RainRipples_Propagation_Frame3'"))
			, RainRipplesNormalRT(TEXT("Texture2D'/SkyCreatorPlugin/Textures/WeatherMaterialFX/RT_SC_RainRipples_Normal'"))

			, VolumetricCloudMaterial(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/VolumetricClouds/MI_SC_VolumetricClouds.MI_SC_VolumetricClouds'"))
			, VolumetricCloudMaterial_GC0_MSAOC0(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/VolumetricClouds/M_SC_VolumetricClouds_GC0_MSAOC0.M_SC_VolumetricClouds_GC0_MSAOC0'"))
			, VolumetricCloudMaterial_GC0_MSAOC1(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/VolumetricClouds/M_SC_VolumetricClouds_GC0_MSAOC1.M_SC_VolumetricClouds_GC0_MSAOC1'"))
			, VolumetricCloudMaterial_GC0_MSAOC2(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/VolumetricClouds/M_SC_VolumetricClouds_GC0_MSAOC2.M_SC_VolumetricClouds_GC0_MSAOC2'"))
			, VolumetricCloudMaterial_GC1_MSAOC0(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/VolumetricClouds/M_SC_VolumetricClouds_GC1_MSAOC0.M_SC_VolumetricClouds_GC1_MSAOC0'"))
			, VolumetricCloudMaterial_GC1_MSAOC1(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/VolumetricClouds/M_SC_VolumetricClouds_GC1_MSAOC1.M_SC_VolumetricClouds_GC1_MSAOC1'"))
			, VolumetricCloudMaterial_GC1_MSAOC2(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/VolumetricClouds/M_SC_VolumetricClouds_GC1_MSAOC2.M_SC_VolumetricClouds_GC1_MSAOC2'"))
			, SkySphereMaterial(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/SkySphere/MI_SC_SkySphere.MI_SC_SkySphere'"))
			, RainRipplesPropagation(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/WeatherMaterialFX/M_SC_RainRipples_Propagation.M_SC_RainRipples_Propagation'"))
			, RainRipplesForce(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/WeatherMaterialFX/M_SC_RainRipples_Force.M_SC_RainRipples_Force'"))
			, RainRipplesNormal(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/WeatherMaterialFX/M_SC_RainRipples_Normal.M_SC_RainRipples_Normal'"))
			, PostProcessWorldHeight(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/Occlusion/PP_SC_WorldHeight.PP_SC_WorldHeight'"))
			, DirectionalLightFunction(TEXT("MaterialInterface'/SkyCreatorPlugin/Materials/M_SC_DirectionalLightFunction.M_SC_DirectionalLightFunction'"))

			, NiagaraSystem(TEXT("NiagaraSystem'/SkyCreatorPlugin/Effects/SC_WeatherFX_System'"))
			, Compass(TEXT("StaticMesh'/SkyCreatorPlugin/Meshes/SM_SC_Compass'"))
			, SkySphere(TEXT("StaticMesh'/SkyCreatorPlugin/Meshes/SM_SC_SkySphere'"))
			, DefaultWeatherPreset(TEXT("DataAsset'/SkyCreatorPlugin/WeatherPresets/Weather_Default'"))
			, SkyCreatorMPC(TEXT("MaterialParameterCollection'/SkyCreatorPlugin/Materials/MPC_SkyCreator'"))
		{
		}
	};
	static FConstructorStatics ConstructorStatics;

 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bAllowTickOnDedicatedServer = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	NetUpdateFrequency = 100.0f;

	//Set default textures
	StarMapTexture = ConstructorStatics.StarMapTexture.Object;
	OcclusionRenderTarget = ConstructorStatics.OcclusionRT.Object;
//	RainRipplesPropagationFrame0 = ConstructorStatics.RainRipplesPropagationFrame1.Object;
//	RainRipplesPropagationFrame1 = ConstructorStatics.RainRipplesPropagationFrame2.Object;
//	RainRipplesPropagationFrame2 = ConstructorStatics.RainRipplesPropagationFrame3.Object;
	RainRipplesNormalRT = ConstructorStatics.RainRipplesNormalRT.Object;

	//Set default materials
	CurrentVolumetricCloudMaterial = ConstructorStatics.VolumetricCloudMaterial.Object;
	VolumetricCloudMaterials.VolumetricCloudMaterial_GC0_MSAOC0 = ConstructorStatics.VolumetricCloudMaterial_GC0_MSAOC0.Object;
	VolumetricCloudMaterials.VolumetricCloudMaterial_GC0_MSAOC1 = ConstructorStatics.VolumetricCloudMaterial_GC0_MSAOC1.Object;
	VolumetricCloudMaterials.VolumetricCloudMaterial_GC0_MSAOC2 = ConstructorStatics.VolumetricCloudMaterial_GC0_MSAOC2.Object;
	VolumetricCloudMaterials.VolumetricCloudMaterial_GC1_MSAOC0 = ConstructorStatics.VolumetricCloudMaterial_GC1_MSAOC0.Object;
	VolumetricCloudMaterials.VolumetricCloudMaterial_GC1_MSAOC1 = ConstructorStatics.VolumetricCloudMaterial_GC1_MSAOC1.Object;
	VolumetricCloudMaterials.VolumetricCloudMaterial_GC1_MSAOC2 = ConstructorStatics.VolumetricCloudMaterial_GC1_MSAOC2.Object;
	SkySphereMaterial = ConstructorStatics.SkySphereMaterial.Object;
	RainRipplesPropagation = ConstructorStatics.RainRipplesPropagation.Object;
	RainRipplesForce = ConstructorStatics.RainRipplesForce.Object;
	RainRipplesNormal = ConstructorStatics.RainRipplesNormal.Object;

	//Set default misc
	EditorWeatherPreset = ConstructorStatics.DefaultWeatherPreset.Object;
	SkyCreatorMPC = ConstructorStatics.SkyCreatorMPC.Object;

	//Set root
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root Component"));
	Root->SetMobility(EComponentMobility::Type::Static);
	RootComponent = Root;

#if WITH_EDITOR
	//Set billboard
	Billboard = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Billboard Component"));
	if (Billboard)
	{
		Billboard->SetMobility(EComponentMobility::Type::Static);
		Billboard->SetupAttachment(RootComponent);
		Billboard->Sprite = ConstructorStatics.BillboardIcon.Object;
		Billboard->bIsScreenSizeScaled = true;
		Billboard->ScreenSize = 0.001f;
		Billboard->SetRelativeLocation(FVector(0, 0, 100.0f));
	}

	Compass = CreateEditorOnlyDefaultSubobject<UStaticMeshComponent>(TEXT("Compass Mesh Component"));
	if (Compass) {
		Compass->SetMobility(EComponentMobility::Type::Static);
		Compass->SetupAttachment(RootComponent);
		Compass->SetCollisionProfileName("NoCollision", false);
		Compass->SetStaticMesh(ConstructorStatics.Compass.Object);
		Compass->SetRelativeScale3D(FVector(2.0f, 2.0f, 2.0f));
		Compass->SetHiddenInGame(true);
		Compass->SetCastShadow(false);
		Compass->bCastStaticShadow = false;
	}
#endif

	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky Atmosphere Component"));
	if (SkyAtmosphere)
	{
		SkyAtmosphere->SetMobility(SkyAtmosphereMobility);
		SkyAtmosphere->SetupAttachment(RootComponent);
	}

	VolumetricCloud = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Volumetric Cloud Component"));
	if (VolumetricCloud)
	{
		VolumetricCloud->SetMobility(EComponentMobility::Type::Movable);
		VolumetricCloud->SetupAttachment(RootComponent);
	}

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky Light Component"));
	if (SkyLight)
	{
		SkyLight->SetMobility(SkyLightMobility);
		SkyLight->SetupAttachment(RootComponent);
	}

	SunLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun Light Component"));
	if (SunLight)
	{
		SunLight->SetMobility(SunLightMobility);
		SunLight->SetupAttachment(RootComponent);
		SunLight->SetAtmosphereSunLight(true);
		SunLight->SetAtmosphereSunLightIndex(0);
		SunLight->bCastCloudShadows = true;
//		SunLight->bPerPixelAtmosphereTransmittance = true;
		SunLight->CloudShadowExtent = 25.0f;
		SunLight->LightFunctionMaterial = ConstructorStatics.DirectionalLightFunction.Object;
		SunLight->LightFunctionFadeDistance = 0.0f;
		SunLight->DisabledBrightness = 1.0f;
	}

	MoonLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon Light Component"));
	if (MoonLight)
	{
		MoonLight->SetMobility(MoonLightMobility);
		MoonLight->SetupAttachment(RootComponent);
		MoonLight->SetAtmosphereSunLight(true);
		MoonLight->SetAtmosphereSunLightIndex(1);
		MoonLight->bCastCloudShadows = false;
//		MoonLight->bPerPixelAtmosphereTransmittance = true;
		MoonLight->CloudShadowExtent = 25.0f;
		MoonLight->LightFunctionMaterial = ConstructorStatics.DirectionalLightFunction.Object;
		MoonLight->LightFunctionFadeDistance = 0.0f;
		MoonLight->DisabledBrightness = 1.0f;
	}

	ExponentialHeightFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Exponential Height Fog Component"));
	if (ExponentialHeightFog)
	{
		ExponentialHeightFog->SetMobility(EComponentMobility::Type::Movable);
		ExponentialHeightFog->SetupAttachment(RootComponent);

		if (bEnableExponentialHeightFog) {
			ExponentialHeightFog->SetVisibility(true);
			ExponentialHeightFog->SetHiddenInGame(false);
		}
		else {
			ExponentialHeightFog->SetVisibility(false);
			ExponentialHeightFog->SetHiddenInGame(true);
		}
	}

	SkySphere = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sky Sphere Component"));
	if (SkySphere)
	{
		SkySphere->SetMobility(EComponentMobility::Type::Movable);
		SkySphere->SetupAttachment(RootComponent);
		SkySphere->SetCollisionProfileName("NoCollision", false);
		SkySphere->SetStaticMesh(ConstructorStatics.SkySphere.Object);
		SkySphere->SetCastShadow(false);
		SkySphere->SetRelativeScale3D(FVector(SkySphereRadius, SkySphereRadius, SkySphereRadius));
	}

	OcclusionCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Occlusion Capture Component"));
	if (OcclusionCapture)
	{
		OcclusionCapture->SetupAttachment(RootComponent);
		//OcclusionCapture->AttachToComponent(RootComponent, FAttachmentTransformRules(EAttachmentRule::KeepRelative, true));
		OcclusionCapture->SetMobility(EComponentMobility::Type::Movable);
		OcclusionCapture->ProjectionType = ECameraProjectionMode::Orthographic;
		OcclusionCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		OcclusionCapture->bCaptureEveryFrame = false;
		OcclusionCapture->bCaptureOnMovement = false;
		OcclusionCapture->bAlwaysPersistRenderingState = true;
		OcclusionCapture->AddOrUpdateBlendable(ConstructorStatics.PostProcessWorldHeight.Object);
		// General Show Flags
		OcclusionCapture->ShowFlags.AntiAliasing = false;
		OcclusionCapture->ShowFlags.Decals = false;
//		OcclusionCapture->ShowFlags.Fog = false;
		OcclusionCapture->ShowFlags.Particles = false;
		OcclusionCapture->ShowFlags.SkeletalMeshes = false;
		// Advanced Show Flags
		OcclusionCapture->ShowFlags.DeferredLighting = false;
		OcclusionCapture->ShowFlags.InstancedFoliage = false;
//		OcclusionCapture->ShowFlags.InstancedStaticMeshes = true;
		OcclusionCapture->ShowFlags.InstancedGrass = false;
		OcclusionCapture->ShowFlags.Paper2DSprites = false;
		OcclusionCapture->ShowFlags.TextRender = false;
		OcclusionCapture->ShowFlags.TemporalAA = false;
		// Post Processing Show Flags
		OcclusionCapture->ShowFlags.Bloom = false;
		OcclusionCapture->ShowFlags.EyeAdaptation = false;
		OcclusionCapture->ShowFlags.MotionBlur = false;
		OcclusionCapture->ShowFlags.ToneCurve = false;
		// Light Types Show Flags
		OcclusionCapture->ShowFlags.SkyLighting = false;
		// Lighting Components Show Flags
		OcclusionCapture->ShowFlags.AmbientOcclusion = false;
		OcclusionCapture->ShowFlags.DynamicShadows = false;
		// Lighting Features Show Flags
		OcclusionCapture->ShowFlags.AmbientCubemap = false;
		OcclusionCapture->ShowFlags.DistanceFieldAO = false;
		OcclusionCapture->ShowFlags.LightFunctions = false;
		OcclusionCapture->ShowFlags.LightShafts = false;
		OcclusionCapture->ShowFlags.ReflectionEnvironment = false;
		OcclusionCapture->ShowFlags.ScreenSpaceReflections = false;
		OcclusionCapture->ShowFlags.TexturedLightProfiles = false;
		OcclusionCapture->ShowFlags.VolumetricFog = false;
		// Hidden Show Flags
		OcclusionCapture->ShowFlags.Game = false;
		OcclusionCapture->ShowFlags.Lighting = false;
	}

	WeatherFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Weather FX Component"));
	if (WeatherFX)
	{
		WeatherFX->SetupAttachment(RootComponent);
		WeatherFX->SetAsset(ConstructorStatics.NiagaraSystem.Object);
		WeatherFX->BoundsScale = SkySphereRadius;
	}

	Exposure = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Exposure Component"));
	if (Exposure)
	{
		Exposure->SetMobility(EComponentMobility::Type::Static);
		Exposure->SetupAttachment(RootComponent);
		Exposure->Priority = ExposurePriority;
		Exposure->Settings.bOverride_AutoExposureMethod = true;
		Exposure->Settings.bOverride_AutoExposureLowPercent = true;
		Exposure->Settings.bOverride_AutoExposureHighPercent = true;
		Exposure->Settings.bOverride_AutoExposureMinBrightness = true;
		Exposure->Settings.bOverride_AutoExposureMaxBrightness = true;
		Exposure->Settings.bOverride_AutoExposureSpeedUp = true;
		Exposure->Settings.bOverride_AutoExposureSpeedDown = true;
		Exposure->Settings.bOverride_AutoExposureBias = true;
		Exposure->Settings.bOverride_AutoExposureBiasCurve = true;
		Exposure->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		Exposure->Settings.bOverride_AutoExposureMeterMask = true;
		Exposure->Settings.bOverride_HistogramLogMin = true;
		Exposure->Settings.bOverride_HistogramLogMax = true;
		Exposure->Settings.bOverride_AutoExposureCalibrationConstant_DEPRECATED = true;
		Exposure->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;

		// next value might get overwritten by r.DefaultFeature.AutoExposure
		static const auto VarDefaultAutoExposureExtendDefaultLuminanceRange = IConsoleManager::Get().FindTConsoleVariableDataInt(TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"));
		if (VarDefaultAutoExposureExtendDefaultLuminanceRange->GetValueOnAnyThread() != 0)
		{
			bExtendDefaultLuminanceRange = true;
		}
		else
		{
			bExtendDefaultLuminanceRange = false;
		}
	}
	
	EditorIndependentWindSettings.LowCloudWindDirection = 60.0f;
	EditorIndependentWindSettings.LowCloudWindSpeed = 4.0f;
	EditorIndependentWindSettings.CloudNoiseWindSpeedVertical = 2.0f;
	EditorIndependentWindSettings.PrecipitationWindDirection = 60.0f;
	EditorIndependentWindSettings.PrecipitationWindSpeed = 4.0f;
/*
	SunPositionData.Elevation = 0.0;
	SunPositionData.CorrectedElevation = 0.0;
	SunPositionData.Azimuth = 0.0;
	SunPositionData.CelestialNoon = 0.0;
	SunPositionData.CelestialRiseTime = 0.0;
	SunPositionData.CelestialSetTime = 0.0;

	MoonPositionData.Elevation = 0.0;
	MoonPositionData.CorrectedElevation = 0.0;
	MoonPositionData.Azimuth = 0.0;
	MoonPositionData.CelestialNoon = 0.0;
	MoonPositionData.CelestialRiseTime = 0.0;
	MoonPositionData.CelestialSetTime = 0.0;*/
}

// Called when the game starts or when spawned
void ASkyCreator::BeginPlay()
{
	Super::BeginPlay();

	CaptureOcclusion(CameraLocationSnapped);
	SetWeatherMaterialFXStaticSettings();
	SetWeatherMaterialFXSettings(WeatherSettings.WeatherMaterialFXSettings);
	RipplesSolverClearRT();

	if (WeatherFX) {
		WeatherFX->SetNiagaraVariableFloat("Precipitation Spawn Radius", PrecipitationSpawnRadius);
		WeatherFX->SetNiagaraVariableBool("Enable Distant Precipitation", bEnableDistantPrecipitation);
		WeatherFX->SetNiagaraVariableFloat("Distant Precipitation Spawn Radius", DistantPrecipitationSpawnRadius);
		WeatherFX->SetNiagaraVariableFloat("Precipitation Depth Fade Distance", PrecipitationDepthFadeDistance);
		WeatherFX->SetNiagaraVariableFloat("Precipitation Camera Fade Distance", PrecipitationCameraFadeDistance);
		WeatherFX->SetNiagaraVariableFloat("Precipitation Camera Fade Offset", PrecipitationCameraFadeOffset);
		WeatherFX->SetNiagaraVariableFloat("Precipitation Max View Distance", PrecipitationMaxViewDistance);
		WeatherFX->SetNiagaraVariableFloat("Precipitation Vertical Check Distance", PrecipitationVerticalCheckDistance);
		WeatherFX->SetNiagaraVariableInt("Precipitation Collision Channel", UKismetMathLibrary::Conv_ByteToInt(PrecipitationCollisionChannel));
		WeatherFX->SetNiagaraVariableFloat("Cloud Bottom Altitude", LayerBottomAltitude * 100000);

		WeatherFX->SetNiagaraVariableFloat("Rain Distance Scale Factor", RainDistanceScaleFactor);
		WeatherFX->SetNiagaraVariableFloat("Rain Camera Velocity Alignment Scale", RainCameraVelocityAlignmentScale);
		WeatherFX->SetNiagaraVariableFloat("Rain IOR", RainIndexOfRefraction);

		WeatherFX->SetNiagaraVariableFloat("Snow Distance Scale Factor", SnowDistanceScaleFactor);
		WeatherFX->SetNiagaraVariableFloat("Snow Mask Hardness", SnowMaskHardness);
	}
	SetWeatherFXSettings(WeatherSettings.WeatherFXSettings);
}

// Called every frame
void ASkyCreator::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	check(World != nullptr);

	if (World->WorldType == EWorldType::Editor)
	{
#if WITH_EDITOR
		EditorTick(DeltaTime);
#endif
	}
	else
	{
		Super::Tick(DeltaTime);
	}

	RealtimeVolumetricCloudWind(DeltaTime);

	// if in Game and if not a server
	if (World->HasBegunPlay() && !UKismetSystemLibrary::IsDedicatedServer(this)) {
		if (bEnableRainRipplesSolver) RipplesSolverPropagation(DeltaTime);
		if (bEnableOcclusionCapture) CheckOcclusion();
	}
	// if in Editor
	else if (!World->HasBegunPlay()) {
		if (bEnableRainRipplesSolver) RipplesSolverPropagation(DeltaTime);
		if (bEnableOcclusionCapture) CheckOcclusion();
	}
}

void ASkyCreator::RerunConstructionScript()
{
	RerunConstructionScripts();
}

bool ASkyCreator::ShouldTickIfViewportsOnly() const
{
	if (GetWorld() != nullptr && GetWorld()->WorldType == EWorldType::Editor && bIsEditorTickEnabled) {
		return true;
	}
	else {
		return false;
	}

}

void ASkyCreator::CreateVolumetricCloudMID()
{
	if (CurrentVolumetricCloudMaterial) {
		if (!VolumetricCloudMID || (VolumetricCloudMID->Parent != CurrentVolumetricCloudMaterial)) {
			VolumetricCloudMID = UMaterialInstanceDynamic::Create(CurrentVolumetricCloudMaterial, this);
		}
	}
}

void ASkyCreator::CreateAndAssignMID(UMaterialInterface* InMaterial, UMaterialInstanceDynamic* &InMID)
{
	if (InMaterial) {
		if (!InMID || (InMID->Parent != InMaterial)) {
			InMID = UMaterialInstanceDynamic::Create(InMaterial, this);
		}
	}
}

void ASkyCreator::RealtimeVolumetricCloudWind(float DeltaTime)
{
	if (bEnableWind) {

		// Increment cloud map UV offset by DeltaTime each tick
		LowCloudWindOffset = LowCloudWindOffset + ((DeltaTime * WeatherSettings.WindSettings.LowCloudWindSpeed) * FVector(UKismetMathLibrary::DegSin(WeatherSettings.WindSettings.LowCloudWindDirection), UKismetMathLibrary::DegCos(WeatherSettings.WindSettings.LowCloudWindDirection), 0));
		LowCloudWindSkewDirection = FVector(UKismetMathLibrary::DegSin(WeatherSettings.WindSettings.LowCloudWindDirection), UKismetMathLibrary::DegCos(WeatherSettings.WindSettings.LowCloudWindDirection), 0);
		HighCloudWindOffset = HighCloudWindOffset + ((DeltaTime * WeatherSettings.WindSettings.HighCloudWindSpeed) * FVector(UKismetMathLibrary::DegSin(WeatherSettings.WindSettings.HighCloudWindDirection), UKismetMathLibrary::DegCos(WeatherSettings.WindSettings.HighCloudWindDirection), 0));
		CloudNoiseWindOffset = CloudNoiseWindOffset + ((DeltaTime * WeatherSettings.WindSettings.CloudNoiseWindSpeedHorizontal) * FVector(UKismetMathLibrary::DegSin(WeatherSettings.WindSettings.CloudNoiseWindDirection), UKismetMathLibrary::DegCos(WeatherSettings.WindSettings.CloudNoiseWindDirection), 0));
		CloudNoiseWindOffset.Z = CloudNoiseWindOffset.Z + ((DeltaTime * (WeatherSettings.WindSettings.CloudNoiseWindSpeedVertical * -1.0f)));

		// Keeps cloud map UV offset in 0-1 range
		LowCloudWindOffset = FVector(FMath::Fmod(LowCloudWindOffset.X, LowCloudMapScale * 100.0f), FMath::Fmod(LowCloudWindOffset.Y, LowCloudMapScale * 100.0f), 0);
		HighCloudWindOffset = FVector(FMath::Fmod(HighCloudWindOffset.X, HighCloudMapScale * 100.0f), FMath::Fmod(HighCloudWindOffset.Y, HighCloudMapScale * 100.0f), 0);
		CloudNoiseWindOffset = FVector(FMath::Fmod(CloudNoiseWindOffset.X, CurrentShapeNoiseScale * 100.0f), FMath::Fmod(CloudNoiseWindOffset.Y, CurrentShapeNoiseScale * 100.0f), FMath::Fmod(CloudNoiseWindOffset.Z, CurrentShapeNoiseScale * 100.0f));
	}
	else {

		LowCloudWindSkewDirection = FVector(0, 0, 0);
		LowCloudWindSkewForce = 0.0f;
		LowCloudWindOffset = FVector(0, 0, 0);
		CloudNoiseWindOffset = FVector(0, 0, 0);
		HighCloudWindOffset = FVector(0, 0, 0);
	}

//	LowCloudWindSkewForce = CloudWindSkewAmount * (WeatherSettings.WindSettings.LowCloudWindSpeed / 100.0f);

	if (VolumetricCloudMID) {
		VolumetricCloudMID->SetVectorParameterValue("LowCloudMap_WindOffset", LowCloudWindOffset);
		VolumetricCloudMID->SetVectorParameterValue("LowCloudMap_WindSkewDirection", LowCloudWindSkewDirection);
		VolumetricCloudMID->SetScalarParameterValue("LowCloudMap_WindSkewForce", LowCloudWindSkewForce);
		VolumetricCloudMID->SetVectorParameterValue("ShapeNoise_WindOffset", CloudNoiseWindOffset);
		VolumetricCloudMID->SetVectorParameterValue("HighCloudMap_WindOffset", HighCloudWindOffset);
	}
}

void ASkyCreator::RipplesSolverPropagation(float DeltaTime)
{
	UCanvas* Canvas = nullptr;
	FVector2D CanvasSize = FVector2D(0, 0);
	FDrawToRenderTargetContext Context;

	UTextureRenderTarget2D* PropagationFrame0 = nullptr;
	UTextureRenderTarget2D* PropagationFrame1 = nullptr;
	UTextureRenderTarget2D* PropagationFrame2 = nullptr;

	if (!RainRipplesPropagationFrame0) RainRipplesPropagationFrame0 = UKismetRenderingLibrary::CreateRenderTarget2D(this, 256, 256, RTF_R16f);
	if (!RainRipplesPropagationFrame1) RainRipplesPropagationFrame1 = UKismetRenderingLibrary::CreateRenderTarget2D(this, 256, 256, RTF_R16f);
	if (!RainRipplesPropagationFrame2) RainRipplesPropagationFrame2 = UKismetRenderingLibrary::CreateRenderTarget2D(this, 256, 256, RTF_R16f);

	if (RainRipplesPropagationFrame0 && RainRipplesPropagationFrame1 && RainRipplesPropagationFrame2) {

		RainRipplesSolverTimeAccumulator = DeltaTime + RainRipplesSolverTimeAccumulator;
		RainRipplesSolverDelta = 1 / FMath::Min(RainRipplesUpdateRate, 120.0f);

		while (RainRipplesSolverTimeAccumulator >= RainRipplesSolverDelta) {

			RainRipplesSolverTimeAccumulator = RainRipplesSolverTimeAccumulator - RainRipplesSolverDelta;
			//RainRipplesSolverHeightState = FMath::Fmod(RainRipplesSolverHeightState + 1, 3);
			RainRipplesSolverHeightState = (RainRipplesSolverHeightState + 1) % 3;

			if (RainRipplesForce) {
				UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, RipplesSolverGetLastFrame(RainRipplesSolverHeightState, 1), RainRipplesForce);
			}

			if (RainRipplesPropagationMID) {
				RainRipplesPropagationMID->SetTextureParameterValue("Frame 1", RipplesSolverGetLastFrame(RainRipplesSolverHeightState, 1));
				RainRipplesPropagationMID->SetTextureParameterValue("Frame 2", RipplesSolverGetLastFrame(RainRipplesSolverHeightState, 2));

				UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, RipplesSolverGetFrame(RainRipplesSolverHeightState), Canvas, CanvasSize, Context);
				Canvas->K2_DrawMaterial(RainRipplesPropagationMID, FVector2D(0), CanvasSize, FVector2D(0), FVector2D(1, 1));
				UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
			}
			
			if (RainRipplesNormalMID && RainRipplesNormalRT) {
				RainRipplesNormalMID->SetTextureParameterValue("Current Frame", RipplesSolverGetFrame(RainRipplesSolverHeightState));
				UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, RainRipplesNormalRT, RainRipplesNormalMID);
			}
		}
	}
	if (SkyCreatorMPC) {
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Rain Ripples Solver Delta", RainRipplesSolverDelta);
	}
}

void ASkyCreator::RipplesSolverClearRT()
{
	UKismetRenderingLibrary::ClearRenderTarget2D(this, RainRipplesPropagationFrame0);
	UKismetRenderingLibrary::ClearRenderTarget2D(this, RainRipplesPropagationFrame1);
	UKismetRenderingLibrary::ClearRenderTarget2D(this, RainRipplesPropagationFrame2);
	UKismetRenderingLibrary::ClearRenderTarget2D(this, RainRipplesNormalRT);
}

UTextureRenderTarget2D* ASkyCreator::RipplesSolverGetFrame(int32 Index)
{
	UTextureRenderTarget2D* Frame = nullptr;

	switch (Index)
	{
	case 0: {
		Frame = RainRipplesPropagationFrame0;
		break;
	}
	case 1: {
		Frame = RainRipplesPropagationFrame1;
		break;
	}
	case 2: {
		Frame = RainRipplesPropagationFrame2;
		break;
	}
	}

	return Frame;
}

UTextureRenderTarget2D* ASkyCreator::RipplesSolverGetLastFrame(int32 Index, int32 NumFramesOld)
{
	//return RipplesSolverGetFrame(FMath::Fmod(Index - NumFramesOld + 3, 3));
	return RipplesSolverGetFrame((Index - NumFramesOld + 3) % 3);
}

void ASkyCreator::CheckOcclusion()
{
	UWorld* World = GetWorld();
//	check(World != nullptr);
	if (World) {
		auto ViewLocations = World->ViewLocationsRenderedLastFrame;
		if (ViewLocations.Num() == 0)
			return;
		CameraLocation = ViewLocations[0];

		// Snapped Camera Position to avoid pixel bleeding
		CameraLocationSnapped = UKismetMathLibrary::Vector_SnappedToGrid(CameraLocation + FVector(0, 0, OcclusionCaptureHeight), OcclusionCaptureStepSize);

		if (bOcclusionCaptureRealtimeUpdate) {
			// Realtime Update
			CaptureOcclusion(CameraLocationSnapped);
		}
		else {
			// Capture based on max distace with last position
			if (UKismetMathLibrary::Vector_Distance(CameraLocationSnapped, OcclusionCurrentLocation) >= OcclusionCaptureStepDistance) {
				CaptureOcclusion(CameraLocationSnapped);
			}
		}
		//	UE_LOG(LogTemp, Warning, TEXT("Text, %s"), *CameraCurrentPosition.ToString());
	}
}

void ASkyCreator::CaptureOcclusion(FVector CaptureLocation)
{
	OcclusionCurrentLocation = CaptureLocation;
	OcclusionCapture->SetWorldLocation(OcclusionCurrentLocation);
	OcclusionCapture->SetWorldRotation(FRotator(-90, 270, 0));
	UKismetMaterialLibrary::SetVectorParameterValue(this, SkyCreatorMPC, "Occlusion Capture Position", UKismetMathLibrary::Conv_VectorToLinearColor(OcclusionCapture->GetComponentLocation() - FVector(OcclusionCaptureWidth / 2, OcclusionCaptureWidth / 2, 0)));
	OcclusionCapture->CaptureSceneDeferred();
}

void ASkyCreator::SetComponentsSettings()
{
	SkyAtmosphere->TransformMode = TransformMode;
	SkyAtmosphere->BottomRadius = PlanetRadius;
	SkyAtmosphere->AtmosphereHeight = AtmosphereHeight;
	SkyAtmosphere->TraceSampleCountScale = TraceSampleCountScale;

	VolumetricCloud->SetLayerBottomAltitude(LayerBottomAltitude);
	VolumetricCloud->SetLayerHeight(LayerHeight);
	VolumetricCloud->SetTracingStartMaxDistance(TracingStartMaxDistance);
	VolumetricCloud->SetTracingMaxDistance(TracingMaxDistance);
	VolumetricCloud->SetShadowTracingDistance(ShadowTracingDistance);
	VolumetricCloud->SetbUsePerSampleAtmosphericLightTransmittance(bPerSampleAtmosphericLightTransmittance);
	VolumetricCloud->SetViewSampleCountScale(ViewSampleCountScale);
	VolumetricCloud->SetShadowViewSampleCountScale(ShadowViewSampleCountScale);

#if ENGINE_MAJOR_VERSION == 4
	VolumetricCloud->SetReflectionSampleCountScale(ReflectionSampleCountScale);
	VolumetricCloud->SetShadowReflectionSampleCountScale(ShadowReflectionSampleCountScale);
#endif

#if ENGINE_MAJOR_VERSION == 5
	VolumetricCloud->SetReflectionViewSampleCountScale(ReflectionSampleCountScale);
	VolumetricCloud->SetShadowReflectionViewSampleCountScale(ShadowReflectionSampleCountScale);
#endif

	if (!bGroundContribution) {
		switch (MultiScatteringApproximationOctaveCount)
		{
			case 0: {
				CurrentVolumetricCloudMaterial = VolumetricCloudMaterials.VolumetricCloudMaterial_GC0_MSAOC0;
				break;
			}
			case 1: {
				CurrentVolumetricCloudMaterial = VolumetricCloudMaterials.VolumetricCloudMaterial_GC0_MSAOC1;
				break;
			}
			case 2: {
				CurrentVolumetricCloudMaterial = VolumetricCloudMaterials.VolumetricCloudMaterial_GC0_MSAOC2;
				break;
			}
		}
	}
	else {
		switch (MultiScatteringApproximationOctaveCount)
		{
			case 0: {
				CurrentVolumetricCloudMaterial = VolumetricCloudMaterials.VolumetricCloudMaterial_GC1_MSAOC0;
				break;
			}
			case 1: {
				CurrentVolumetricCloudMaterial = VolumetricCloudMaterials.VolumetricCloudMaterial_GC1_MSAOC1;
				break;
			}
			case 2: {
				CurrentVolumetricCloudMaterial = VolumetricCloudMaterials.VolumetricCloudMaterial_GC1_MSAOC2;
				break;
			}
		}
	}

	CreateVolumetricCloudMID();

	if (VolumetricCloudMID) {
		VolumetricCloud->SetMaterial(VolumetricCloudMID);
		VolumetricCloudMID->SetScalarParameterValue("LowCloudMap_Scale", LowCloudMapScale);
		VolumetricCloudMID->SetVectorParameterValue("LowCloudMap_Offset", FLinearColor(LowCloudMapOffset.X, LowCloudMapOffset.Y, 0, 0));
		VolumetricCloudMID->SetScalarParameterValue("HighCloudMap_Scale", HighCloudMapScale);
		VolumetricCloudMID->SetVectorParameterValue("HighCloudMap_Offset", FLinearColor(HighCloudMapOffset.X, HighCloudMapOffset.Y, 0, 0));
		VolumetricCloudMID->SetScalarParameterValue("HighCloud_MaskRadius", TracingMaxDistance);
		VolumetricCloudMID->SetScalarParameterValue("HighCloud_MaskHardness", HighCloudHorizonFadeHardness);

		if (bAutoScale) {
			CurrentShapeNoiseScale = LowCloudMapScale / 12.5f;
			CurrentDetailNoiseScale = LowCloudMapScale / 50.0f;
		}
		else {
			CurrentShapeNoiseScale = ShapeNoiseScale;
			CurrentDetailNoiseScale = DetailNoiseScale;
		}

		VolumetricCloudMID->SetScalarParameterValue("ShapeNoise_Scale", CurrentShapeNoiseScale);
		VolumetricCloudMID->SetScalarParameterValue("DetailNoise_Scale", CurrentDetailNoiseScale);

	}

	SkyLight->SetMobility(SkyLightMobility);
	SkyLight->bRealTimeCapture = bRealTimeCapture;
	SkyLight->bLowerHemisphereIsBlack = bLowerHemisphereIsSolidColor;
//	SkyLight->LowerHemisphereColor = LowerHemisphereColor;

	SunLight->SetMobility(SunLightMobility);
	SunLight->LightSourceAngle = SunAngularDiameter;
	SunLight->bUseTemperature = bSunUseTemperature;
	SunLight->AtmosphereSunDiskColorScale = SunAtmosphereDiskColorScale;
	SunLight->bPerPixelAtmosphereTransmittance = bSunPerPixelAtmosphereTransmittance;
//	SunLight->DisabledBrightness = SunBrightness;

	MoonLight->SetMobility(MoonLightMobility);
	MoonLight->LightSourceAngle = MoonAngularDiameter;
	MoonLight->bUseTemperature = bMoonUseTemperature;
	MoonLight->AtmosphereSunDiskColorScale = MoonAtmosphereDiskColorScale;
	MoonLight->bPerPixelAtmosphereTransmittance = bMoonPerPixelAtmosphereTransmittance;
//	MoonLight->DisabledBrightness = MoonBrightness;

	ExponentialHeightFog->SetMobility(ExponentialHeightFogMobility);
	ExponentialHeightFog->SetVolumetricFog(bVolumetricFog);
	ExponentialHeightFog->SetRelativeLocation(FVector(0, 0, FogHeightOffset));
	ExponentialHeightFog->SecondFogData.FogHeightOffset = SecondFogHeightOffset;
	if (bEnableExponentialHeightFog) {
		ExponentialHeightFog->SetVisibility(true);
		ExponentialHeightFog->SetHiddenInGame(false);
	}
	else {
		ExponentialHeightFog->SetVisibility(false);
		ExponentialHeightFog->SetHiddenInGame(true);
	}

	if (SkySphereMaterial) {
		if (!SkySphereMID || (SkySphereMID->Parent != SkySphereMaterial)) {
			SkySphereMID = UMaterialInstanceDynamic::Create(SkySphereMaterial, this);
		}

		SkySphere->SetMaterial(0, SkySphereMID);
		SkySphere->SetRelativeScale3D(FVector(SkySphereRadius, SkySphereRadius, SkySphereRadius));

		SkySphereMID->SetScalarParameterValue("Moon_AngularDiameter", MoonAngularDiameter);
		SkySphereMID->SetScalarParameterValue("Moon_Phase", MoonPhase);
		SkySphereMID->SetScalarParameterValue("Moon_Rotation", MoonRotation);
		SkySphereMID->SetVectorParameterValue("StarMap_AdditionalRotation", StarMapAdditionalRotation.Vector());
		SkySphereMID->SetTextureParameterValue("StarMap_Texture", StarMapTexture);
	}

	if (OcclusionCapture) {
		if (OcclusionRenderTarget) {
			OcclusionCapture->TextureTarget = OcclusionRenderTarget;
		}
		OcclusionCapture->OrthoWidth = OcclusionCaptureWidth;

		OcclusionCaptureStepSize = OcclusionCaptureWidth / FMath::Max(OcclusionRenderTarget->SizeX, OcclusionRenderTarget->SizeY);

		CheckOcclusion();
	}

	if (WeatherFX) {
		WeatherFX->SetNiagaraVariableFloat("Precipitation Spawn Radius", PrecipitationSpawnRadius);
		WeatherFX->SetNiagaraVariableBool("Enable Distant Precipitation", bEnableDistantPrecipitation);
		WeatherFX->SetNiagaraVariableFloat("Distant Precipitation Spawn Radius", DistantPrecipitationSpawnRadius);
		WeatherFX->SetNiagaraVariableFloat("Precipitation Depth Fade Distance", PrecipitationDepthFadeDistance);
		WeatherFX->SetNiagaraVariableFloat("Precipitation Camera Fade Distance", PrecipitationCameraFadeDistance);
		WeatherFX->SetNiagaraVariableFloat("Precipitation Camera Fade Offset", PrecipitationCameraFadeOffset);
		WeatherFX->SetNiagaraVariableFloat("Precipitation Max View Distance", PrecipitationMaxViewDistance);
		WeatherFX->SetNiagaraVariableFloat("Precipitation Vertical Check Distance", PrecipitationVerticalCheckDistance);
		WeatherFX->SetNiagaraVariableInt("Precipitation Collision Channel", UKismetMathLibrary::Conv_ByteToInt(PrecipitationCollisionChannel));
		WeatherFX->SetNiagaraVariableFloat("Cloud Bottom Altitude", LayerBottomAltitude * 100000);

		WeatherFX->SetNiagaraVariableFloat("Rain Distance Scale Factor", RainDistanceScaleFactor);
		WeatherFX->SetNiagaraVariableFloat("Rain Camera Velocity Alignment Scale", RainCameraVelocityAlignmentScale);
		WeatherFX->SetNiagaraVariableFloat("Rain IOR", RainIndexOfRefraction);

		WeatherFX->SetNiagaraVariableFloat("Snow Distance Scale Factor", SnowDistanceScaleFactor);
		WeatherFX->SetNiagaraVariableFloat("Snow Mask Hardness", SnowMaskHardness);
	}

	SetWeatherMaterialFXStaticSettings();

	CreateAndAssignMID(RainRipplesPropagation, RainRipplesPropagationMID);
	CreateAndAssignMID(RainRipplesNormal, RainRipplesNormalMID);
//	CreateAndAssignMID(RipplesForce, RipplesForceMID);

//	UKismetMaterialLibrary::SetScalarParameterValue(this, WeatherMaterialFXMPC, "Ripple Solver Delta", RippleSolverDelta);

/*	if (!RainRipplesPropagationFrame0) {
		RainRipplesPropagationFrame0 = UKismetRenderingLibrary::CreateRenderTarget2D(this, 256, 256, RTF_R16f, FLinearColor::Black, false);
	}
	
	if (!RainRipplesPropagationFrame1) {
		RainRipplesPropagationFrame1 = UKismetRenderingLibrary::CreateRenderTarget2D(this, 256, 256, RTF_R16f, FLinearColor::Black, false);
	}
*/
	Exposure->bEnabled = bUseExposureSettings;

	if (bUseExposureSettings) {
		Exposure->Priority = ExposurePriority;
		Exposure->Settings.AutoExposureMethod = ExposureMethod;
		Exposure->Settings.AutoExposureLowPercent = ExposureLowPercent;
		Exposure->Settings.AutoExposureHighPercent = ExposureHighPercent;
		Exposure->Settings.AutoExposureSpeedUp = ExposureSpeedUp;
		Exposure->Settings.AutoExposureSpeedDown = ExposureSpeedDown;
//		Exposure->Settings.AutoExposureBias = ExposureSettings.Bias;
		Exposure->Settings.AutoExposureBiasCurve = ExposureBiasCurve;
		Exposure->Settings.AutoExposureMeterMask = ExposureMeterMask;
//		Exposure->Settings.AutoExposureCalibrationConstant_DEPRECATED = ExposureSettings.CalibrationConstant;
//		Exposure->Settings.AutoExposureApplyPhysicalCameraExposure = ExposureSettings.ApplyPhysicalCameraExposure;

		if (bExtendDefaultLuminanceRange) {
			Exposure->Settings.AutoExposureMinBrightness = ExposureMinEV100;
			Exposure->Settings.AutoExposureMaxBrightness = ExposureMaxEV100;
			Exposure->Settings.HistogramLogMin = ExposureHistogramMinEV100;
			Exposure->Settings.HistogramLogMax = ExposureHistogramMaxEV100;
		}
		else {
			Exposure->Settings.AutoExposureMinBrightness = ExposureMinBrightness;
			Exposure->Settings.AutoExposureMaxBrightness = ExposureMaxBrightness;
			Exposure->Settings.HistogramLogMin = ExposureHistogramLogMin;
			Exposure->Settings.HistogramLogMax = ExposureHistogramLogMax;
		}
	}
}

void ASkyCreator::SetWeatherMaterialFXStaticSettings()
{
	if (SkyCreatorMPC) {
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Occlusion Capture Width", OcclusionCaptureWidth);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Occlusion Bias", OcclusionBias);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Occlusion Blur Samples", static_cast<float>(OcclusionBlurSamples));
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Occlusion Blur Distance", OcclusionBlurDistance/OcclusionCaptureWidth); // Blur Distance in world units
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Occlusion Mask Radius", (OcclusionCaptureWidth/2) - OcclusionCaptureStepDistance);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Occlusion Mask Fade Hardness", OcclusionMaskFadeHardness);

		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Wetness Slope Angle", WetnessSlopeAngle);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Wetness Slope Smoothness", WetnessSlopeSmoothness);

		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Puddles Scale", PuddlesMaskScale);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Puddles Roughness", PuddlesRoughness);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Puddles Slope Angle", PuddlesSlopeAngle);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Puddles Slope Smoothness", PuddlesSlopeSmoothness);

		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Rain Ripples Scale", RainRipplesScale);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Rain Ripples Max Density", RainRipplesMaxDensity);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Wind Ripples Scale", WindRipplesScale);

		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Mask Scale", SnowMaskScale);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Scale", SnowScale);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Roughness", SnowRoughness);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Sparkles Scale", SnowSparklesScale);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Sparkles Roughness", SnowSparklesRoughness);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Slope Angle", SnowSlopeAngle);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Slope Smoothness", SnowSlopeSmoothness);
	}
}

void ASkyCreator::SetSkyAtmosphereSettings(FSkyCreatorSkyAtmosphereSettings InSkyAtmosphereSettings)
{
	if (SkyAtmosphere) { 
		WeatherSettings.SkyAtmosphereSettings = InSkyAtmosphereSettings;

		SkyAtmosphere->SetRayleighScatteringScale(WeatherSettings.SkyAtmosphereSettings.RayleighScatteringScale);
		SkyAtmosphere->SetRayleighScattering(WeatherSettings.SkyAtmosphereSettings.RayleighScattering);
		SkyAtmosphere->SetRayleighExponentialDistribution(WeatherSettings.SkyAtmosphereSettings.RayleighExponentialDistribution);
		SkyAtmosphere->SetMieScatteringScale(WeatherSettings.SkyAtmosphereSettings.MieScatteringScale);
		SkyAtmosphere->SetMieScattering(WeatherSettings.SkyAtmosphereSettings.MieScattering);
		SkyAtmosphere->SetMieAbsorptionScale(WeatherSettings.SkyAtmosphereSettings.MieAbsorptionScale);
		SkyAtmosphere->SetMieAbsorption(WeatherSettings.SkyAtmosphereSettings.MieAbsorption);
		SkyAtmosphere->SetMieAnisotropy(WeatherSettings.SkyAtmosphereSettings.MieAnisotropy);
		SkyAtmosphere->SetMieExponentialDistribution(WeatherSettings.SkyAtmosphereSettings.MieExponentialDistribution);
		SkyAtmosphere->SetOtherAbsorptionScale(WeatherSettings.SkyAtmosphereSettings.AbsorptionScale);
		SkyAtmosphere->SetOtherAbsorption(WeatherSettings.SkyAtmosphereSettings.Absorption);
		SkyAtmosphere->SetSkyLuminanceFactor(WeatherSettings.SkyAtmosphereSettings.SkyLuminanceFactor);
		SkyAtmosphere->SetHeightFogContribution(WeatherSettings.SkyAtmosphereSettings.HeightFogContribution);
	}
}

void ASkyCreator::SetVolumetricCloudSettings(FSkyCreatorVolumetricCloudSettings InVolumetricCloudSettings)
{
	if (VolumetricCloud && VolumetricCloudMID) { 
		WeatherSettings.VolumetricCloudSettings = InVolumetricCloudSettings;
	
		VolumetricCloudMID->SetScalarParameterValue("LowCloud_Coverage", WeatherSettings.VolumetricCloudSettings.LowCloudCoverage);
		VolumetricCloudMID->SetScalarParameterValue("LowCloud_Density", WeatherSettings.VolumetricCloudSettings.LowCloudDensity);
		VolumetricCloudMID->SetScalarParameterValue("LowCloud_Altitude", WeatherSettings.VolumetricCloudSettings.LowCloudAltitude);
		VolumetricCloudMID->SetScalarParameterValue("LowCloud_Height", WeatherSettings.VolumetricCloudSettings.LowCloudHeight);
		VolumetricCloudMID->SetScalarParameterValue("LowCloud_HeightVariation", WeatherSettings.VolumetricCloudSettings.LowCloudHeightVariation);

		VolumetricCloudMID->SetScalarParameterValue("LowCloudSecondary_Coverage", WeatherSettings.VolumetricCloudSettings.LowCloudSecondaryCoverage);
		VolumetricCloudMID->SetScalarParameterValue("LowCloudSecondary_Altitude", WeatherSettings.VolumetricCloudSettings.LowCloudSecondaryAltitude);
		VolumetricCloudMID->SetScalarParameterValue("LowCloudSecondary_Height", WeatherSettings.VolumetricCloudSettings.LowCloudSecondaryHeight);

		VolumetricCloudMID->SetScalarParameterValue("HighCloud_Coverage", WeatherSettings.VolumetricCloudSettings.HighCloudCoverage);
		VolumetricCloudMID->SetScalarParameterValue("HighCloud_Density", WeatherSettings.VolumetricCloudSettings.HighCloudDensity);
		VolumetricCloudMID->SetScalarParameterValue("HighCloud_Height", WeatherSettings.VolumetricCloudSettings.HighCloudHeight);
		VolumetricCloudMID->SetScalarParameterValue("HighCloud_Amount_Type_A", WeatherSettings.VolumetricCloudSettings.HighCloudAmountTypeA);
		VolumetricCloudMID->SetScalarParameterValue("HighCloud_Amount_Type_B", WeatherSettings.VolumetricCloudSettings.HighCloudAmountTypeB);
		VolumetricCloudMID->SetScalarParameterValue("HighCloud_Amount_Type_C", WeatherSettings.VolumetricCloudSettings.HighCloudAmountTypeC);

		VolumetricCloudMID->SetVectorParameterValue("Albedo", WeatherSettings.VolumetricCloudSettings.Albedo);
		VolumetricCloudMID->SetVectorParameterValue("AlbedoBottom", WeatherSettings.VolumetricCloudSettings.AlbedoBottom);
		VolumetricCloudMID->SetScalarParameterValue("BottomDarkening", WeatherSettings.VolumetricCloudSettings.BottomDarkening);
		VolumetricCloudMID->SetVectorParameterValue("NightEmissive", WeatherSettings.VolumetricCloudSettings.NightEmissive);
		VolumetricCloudMID->SetScalarParameterValue("PhaseG", WeatherSettings.VolumetricCloudSettings.PhaseG);
		VolumetricCloudMID->SetScalarParameterValue("PhaseG2", WeatherSettings.VolumetricCloudSettings.PhaseG2);
		VolumetricCloudMID->SetScalarParameterValue("PhaseBlend", WeatherSettings.VolumetricCloudSettings.PhaseBlend);
		VolumetricCloudMID->SetScalarParameterValue("MultiScatteringContribution", WeatherSettings.VolumetricCloudSettings.MultiScatteringContribution);
		VolumetricCloudMID->SetScalarParameterValue("MultiScatteringOcclusion", WeatherSettings.VolumetricCloudSettings.MultiScatteringOcclusion);
		VolumetricCloudMID->SetScalarParameterValue("MultiScatteringEccentricity", WeatherSettings.VolumetricCloudSettings.MultiScatteringEccentricity);

		VolumetricCloudMID->SetScalarParameterValue("ShapeNoise_Erosion", WeatherSettings.VolumetricCloudSettings.ShapeNoiseErosion);
		VolumetricCloudMID->SetScalarParameterValue("DetailNoise_Erosion", WeatherSettings.VolumetricCloudSettings.DetailNoiseErosion);
	}
}

void ASkyCreator::SetSkyLightSettings(FSkyCreatorSkyLightSettings InSkyLightSettings)
{
	if (SkyLight) {
		WeatherSettings.SkyLightSettings = InSkyLightSettings;

		SkyLight->SetIntensity(WeatherSettings.SkyLightSettings.Intensity);
		SkyLight->SetLightColor(WeatherSettings.SkyLightSettings.LightColor);
		SkyLight->SetLowerHemisphereColor(WeatherSettings.SkyLightSettings.LowerHemisphereColor);
	}
}

void ASkyCreator::SetSunLightSettings(FSkyCreatorSunLightSettings InSunLightSettings)
{
	if (SunLight) {
		WeatherSettings.SunLightSettings = InSunLightSettings;

		if (bSunConstantAtmosphereDiskColorScale) {
			WeatherSettings.SunLightSettings.AtmosphereDiskColorScale = SunAtmosphereDiskColorScale;
		}

		SunLight->SetIntensity(WeatherSettings.SunLightSettings.Intensity);
		SunLight->SetLightColor(WeatherSettings.SunLightSettings.LightColor);
		SunLight->SetTemperature(WeatherSettings.SunLightSettings.Temperature);
		SunLight->SetVolumetricScatteringIntensity(WeatherSettings.SunLightSettings.VolumetricScatteringIntensity);
		SunLight->AtmosphereSunDiskColorScale = WeatherSettings.SunLightSettings.AtmosphereDiskColorScale;
		SunLight->CloudScatteredLuminanceScale = WeatherSettings.SunLightSettings.CloudScatteredLuminanceScale;
		SunLight->CloudShadowStrength = WeatherSettings.SunLightSettings.CloudShadowStrength;
		SunLight->CloudShadowOnAtmosphereStrength = WeatherSettings.SunLightSettings.CloudShadowOnAtmosphereStrength;
		SunLight->CloudShadowOnSurfaceStrength = WeatherSettings.SunLightSettings.CloudShadowOnSurfaceStrength;
		UpdateSunMoonIntensity(TimeOfDay);
	}
}

void ASkyCreator::SetMoonLightSettings(FSkyCreatorMoonLightSettings InMoonLightSettings)
{
	if (MoonLight && SkySphereMID) {
		WeatherSettings.MoonLightSettings = InMoonLightSettings;

		if (bMoonConstantAtmosphereDiskColorScale) {
			WeatherSettings.MoonLightSettings.AtmosphereDiskColorScale = MoonAtmosphereDiskColorScale;
		}

		MoonLight->SetIntensity(WeatherSettings.MoonLightSettings.Intensity);
		MoonLight->SetLightColor(WeatherSettings.MoonLightSettings.LightColor);
		MoonLight->SetTemperature(WeatherSettings.MoonLightSettings.Temperature);
//		MoonLight->SetVolumetricScatteringIntensity(WeatherSettings.MoonLightSettings.VolumetricScatteringIntensity);
		MoonLight->AtmosphereSunDiskColorScale = WeatherSettings.MoonLightSettings.AtmosphereDiskColorScale;
		SkySphereMID->SetVectorParameterValue("Moon_Color", WeatherSettings.MoonLightSettings.AtmosphereDiskColorScale);
		MoonLight->CloudScatteredLuminanceScale = WeatherSettings.MoonLightSettings.CloudScatteredLuminanceScale;
		MoonLight->CloudShadowStrength = WeatherSettings.MoonLightSettings.CloudShadowStrength;
		MoonLight->CloudShadowOnAtmosphereStrength = WeatherSettings.MoonLightSettings.CloudShadowOnAtmosphereStrength;
		MoonLight->CloudShadowOnSurfaceStrength = WeatherSettings.MoonLightSettings.CloudShadowOnSurfaceStrength;
		UpdateSunMoonIntensity(TimeOfDay);
	}
}

void ASkyCreator::SetExponentialHeightFogSettings(FSkyCreatorExponentialHeightFogSettings InExponentialHeightFogSettings)
{
	if (ExponentialHeightFog) {
		WeatherSettings.ExponentialHeightFogSettings = InExponentialHeightFogSettings;

		ExponentialHeightFog->SetFogDensity(WeatherSettings.ExponentialHeightFogSettings.FogDensity);
		ExponentialHeightFog->SetFogHeightFalloff(WeatherSettings.ExponentialHeightFogSettings.FogHeightFalloff);
		ExponentialHeightFog->SetFogInscatteringColor(WeatherSettings.ExponentialHeightFogSettings.FogInscatteringColor);
		ExponentialHeightFog->SetStartDistance(WeatherSettings.ExponentialHeightFogSettings.FogStartDistance);

		ExponentialHeightFog->SecondFogData.FogDensity = WeatherSettings.ExponentialHeightFogSettings.SecondFogDensity;
		ExponentialHeightFog->SecondFogData.FogHeightFalloff = WeatherSettings.ExponentialHeightFogSettings.SecondFogHeightFalloff;

		ExponentialHeightFog->SetDirectionalInscatteringExponent(WeatherSettings.ExponentialHeightFogSettings.DirectionalInscatteringExponent);
		ExponentialHeightFog->SetDirectionalInscatteringColor(WeatherSettings.ExponentialHeightFogSettings.DirectionalInscatteringColor);
		ExponentialHeightFog->SetDirectionalInscatteringStartDistance(WeatherSettings.ExponentialHeightFogSettings.DirectionalInscatteringStartDistance);

		ExponentialHeightFog->SetVolumetricFogScatteringDistribution(WeatherSettings.ExponentialHeightFogSettings.VolumetricFogScatteringDistribution);
		ExponentialHeightFog->SetVolumetricFogAlbedo(WeatherSettings.ExponentialHeightFogSettings.VolumetricFogAlbedo.ToFColor(true));
		ExponentialHeightFog->SetVolumetricFogEmissive(WeatherSettings.ExponentialHeightFogSettings.VolumetricFogEmissive);
		ExponentialHeightFog->SetVolumetricFogExtinctionScale(WeatherSettings.ExponentialHeightFogSettings.VolumetricFogExtinctionScale);
	}
}

void ASkyCreator::SetStarMapSettings(FSkyCreatorStarMapSettings InStarMapSettings)
{
	if (SkySphere && SkySphereMID) {
		WeatherSettings.StarMapSettings = InStarMapSettings;

		SkySphereMID->SetScalarParameterValue("StarMap_Brightness", WeatherSettings.StarMapSettings.StarMapBrightness);
		SkySphereMID->SetVectorParameterValue("StarMap_ColorTint", WeatherSettings.StarMapSettings.StarMapColorTint);
		SkySphereMID->SetScalarParameterValue("StarMap_TwinkleIntensity", WeatherSettings.StarMapSettings.StarMapTwinkleIntensity);
		SkySphereMID->SetScalarParameterValue("StarMap_TwinkleSaturation", WeatherSettings.StarMapSettings.StarMapTwinkleSaturation);
		SkySphereMID->SetScalarParameterValue("StarMap_TwinkleSpeed", WeatherSettings.StarMapSettings.StarMapTwinkleSpeed);
		SkySphereMID->SetScalarParameterValue("StarMap_HorizontalMask_Multiply", WeatherSettings.StarMapSettings.StarMapHorizonThreshold);
		SkySphereMID->SetScalarParameterValue("StarMap_SkyAtmosphereMask_Multiplier", WeatherSettings.StarMapSettings.StarMapAtmosphereThreshold);
		SkySphereMID->SetVectorParameterValue("Night_ZenithColor", WeatherSettings.StarMapSettings.NightZenithColor); // Fake Night Atmosphere Zenith Color
		SkySphereMID->SetVectorParameterValue("Night_HorizonColor", WeatherSettings.StarMapSettings.NightHorizonColor); // Fake Night Atmosphere Horizon Color
	}
}

void ASkyCreator::SetWeatherFXSettings(FSkyCreatorWeatherFXSettings InWeatherFXSettings)
{
	if (WeatherFX) {
		WeatherSettings.WeatherFXSettings = InWeatherFXSettings;

		WeatherFX->SetNiagaraVariableFloat("Rain Spawn Rate", FMath::Lerp(0.0f, RainSpawnRateMax, WeatherSettings.WeatherFXSettings.RainAmount));
		WeatherFX->SetNiagaraVariableFloat("Rain Distant Spawn Rate", FMath::Lerp(0.0f, RainDistantSpawnRateMax, WeatherSettings.WeatherFXSettings.RainAmount));
		WeatherFX->SetNiagaraVariableLinearColor("Rain Color", WeatherSettings.WeatherFXSettings.RainColor);
		WeatherFX->SetNiagaraVariableFloat("Rain Gravity Min", WeatherSettings.WeatherFXSettings.RainGravityMin);
		WeatherFX->SetNiagaraVariableFloat("Rain Gravity Max", WeatherSettings.WeatherFXSettings.RainGravityMax);
//		WeatherFX->SetFloatParameter("Raindrop Thickness", WeatherSettings.WeatherFXSettings.RaindropThickness);
//		WeatherFX->SetFloatParameter("Raindrop Length", WeatherSettings.WeatherFXSettings.RaindropLength);
		WeatherFX->SetNiagaraVariableFloat("Rain Lifetime Min", WeatherSettings.WeatherFXSettings.RainLifetimeMin);
		WeatherFX->SetNiagaraVariableFloat("Rain Lifetime Max", WeatherSettings.WeatherFXSettings.RainLifetimeMax);
		WeatherFX->SetNiagaraVariableFloat("Rain Size Min", WeatherSettings.WeatherFXSettings.RainSizeMin);
		WeatherFX->SetNiagaraVariableFloat("Rain Size Max", WeatherSettings.WeatherFXSettings.RainSizeMax);
		WeatherFX->SetNiagaraVariableFloat("Rain Length Min", WeatherSettings.WeatherFXSettings.RainLengthMin);
		WeatherFX->SetNiagaraVariableFloat("Rain Length Max", WeatherSettings.WeatherFXSettings.RainLengthMax);

		WeatherFX->SetNiagaraVariableVec2("Rain Splash Min Size", WeatherSettings.WeatherFXSettings.RainSplashSizeMin);
		WeatherFX->SetNiagaraVariableVec2("Rain Splash Max Size", WeatherSettings.WeatherFXSettings.RainSplashSizeMax);

//		WeatherFX->SetNiagaraVariableFloat("Rain Splash Spawn Rate", FMath::Lerp(0.0f, RainSplashSpawnRateMax, WeatherSettings.WeatherFXSettings.RainAmount));
//		WeatherFX->SetColorParameter("Rain Splash Color", WeatherSettings.WeatherFXSettings.RainSplashColor);

		WeatherFX->SetNiagaraVariableFloat("Snow Spawn Rate", FMath::Lerp(0.0f, SnowSpawnRateMax, WeatherSettings.WeatherFXSettings.SnowAmount));
		WeatherFX->SetNiagaraVariableFloat("Snow Distant Spawn Rate", FMath::Lerp(0.0f, SnowDistantSpawnRateMax, WeatherSettings.WeatherFXSettings.SnowAmount));
		WeatherFX->SetNiagaraVariableLinearColor("Snow Color", WeatherSettings.WeatherFXSettings.SnowColor);
		WeatherFX->SetNiagaraVariableFloat("Snow Gravity Min", WeatherSettings.WeatherFXSettings.SnowGravityMin);
		WeatherFX->SetNiagaraVariableFloat("Snow Gravity Max", WeatherSettings.WeatherFXSettings.SnowGravityMax);
		WeatherFX->SetNiagaraVariableFloat("Snow Turbulence", WeatherSettings.WeatherFXSettings.SnowTurbulence);
		WeatherFX->SetNiagaraVariableFloat("Snow Lifetime Min", WeatherSettings.WeatherFXSettings.SnowLifetimeMin);
		WeatherFX->SetNiagaraVariableFloat("Snow Lifetime Max", WeatherSettings.WeatherFXSettings.SnowLifetimeMax);
		WeatherFX->SetNiagaraVariableFloat("Snow Size Min", WeatherSettings.WeatherFXSettings.SnowSizeMin);
		WeatherFX->SetNiagaraVariableFloat("Snow Size Max", WeatherSettings.WeatherFXSettings.SnowSizeMax);
	}
}

void ASkyCreator::SetWeatherMaterialFXSettings(FSkyCreatorWeatherMaterialFXSettings InWeatherMaterialFXSettings)
{
	if (SkyCreatorMPC) {
		WeatherSettings.WeatherMaterialFXSettings = InWeatherMaterialFXSettings;

		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Wetness Amount", WeatherSettings.WeatherMaterialFXSettings.WetnessAmount);
		UKismetMaterialLibrary::SetVectorParameterValue(this, SkyCreatorMPC, "Wetness Color", WeatherSettings.WeatherMaterialFXSettings.WetnessColor);

		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Puddles Amount", WeatherSettings.WeatherMaterialFXSettings.PuddlesAmount);
		UKismetMaterialLibrary::SetVectorParameterValue(this, SkyCreatorMPC, "Puddles Color", WeatherSettings.WeatherMaterialFXSettings.PuddlesColor);

		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Rain Ripples Amount", WeatherSettings.WeatherMaterialFXSettings.RainRipplesAmount);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Rain Ripples Intensity", WeatherSettings.WeatherMaterialFXSettings.RainRipplesIntensity);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Rain Ripples Force Min Radius", WeatherSettings.WeatherMaterialFXSettings.RainRipplesForceMinRadius);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Rain Ripples Force Max Radius", WeatherSettings.WeatherMaterialFXSettings.RainRipplesForceMaxRadius);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Rain Ripples Rings Number", WeatherSettings.WeatherMaterialFXSettings.RainRipplesRingsNumber);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Rain Ripples Rings Delay", WeatherSettings.WeatherMaterialFXSettings.RainRipplesRingsDelay);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Rain Ripples Damping", WeatherSettings.WeatherMaterialFXSettings.RainRipplesDamping);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Wind Ripples Intensity", WeatherSettings.WeatherMaterialFXSettings.WindRipplesIntensity);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Wind Ripples Speed", WeatherSettings.WeatherMaterialFXSettings.WindRipplesSpeed);

		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Amount", WeatherSettings.WeatherMaterialFXSettings.SnowAmount);
		UKismetMaterialLibrary::SetVectorParameterValue(this, SkyCreatorMPC, "Snow Color", WeatherSettings.WeatherMaterialFXSettings.SnowColor);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Intensity", WeatherSettings.WeatherMaterialFXSettings.SnowIntensity);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Sparkles Threshold", WeatherSettings.WeatherMaterialFXSettings.SnowSparklesThreshold);
	}
}

void ASkyCreator::SetWindSettings(FSkyCreatorWindSettings InWindSettings)
{
	if (VolumetricCloud && VolumetricCloudMID && WeatherFX) {
		if (!bIndependentWindControl) {
			WeatherSettings.WindSettings = InWindSettings;

			WeatherFX->SetFloatParameter("Wind Direction", WeatherSettings.WindSettings.PrecipitationWindDirection);
			WeatherFX->SetFloatParameter("Wind Speed", WeatherSettings.WindSettings.PrecipitationWindSpeed);
		}

		LowCloudWindSkewForce = CloudWindSkewAmount * (WeatherSettings.WindSettings.LowCloudWindSpeed / 100.0f);
	}
}

void ASkyCreator::SetWindIndependentSettings(FSkyCreatorWindSettings InWindSettings)
{
	if (VolumetricCloud && VolumetricCloudMID && WeatherFX) {
		if (bIndependentWindControl) {
			WeatherSettings.WindSettings = InWindSettings;

			WeatherFX->SetFloatParameter("Wind Direction", WeatherSettings.WindSettings.PrecipitationWindDirection);
			WeatherFX->SetFloatParameter("Wind Speed", WeatherSettings.WindSettings.PrecipitationWindSpeed);
		}
	}
}

void ASkyCreator::SetExposureSettings(FSkyCreatorExposureSettings InExposureSettings)
{
	if (Exposure) {
		WeatherSettings.ExposureSettings = InExposureSettings;

		Exposure->Settings.AutoExposureBias = WeatherSettings.ExposureSettings.ExposureCompensation;
	}
}

void ASkyCreator::SetWeatherSettings(FSkyCreatorWeatherSettings InWeatherSettings)
{
	SetSkyAtmosphereSettings(InWeatherSettings.SkyAtmosphereSettings);
	SetVolumetricCloudSettings(InWeatherSettings.VolumetricCloudSettings);
	SetSkyLightSettings(InWeatherSettings.SkyLightSettings);
	SetSunLightSettings(InWeatherSettings.SunLightSettings);
	SetMoonLightSettings(InWeatherSettings.MoonLightSettings);
	SetExponentialHeightFogSettings(InWeatherSettings.ExponentialHeightFogSettings);
	SetStarMapSettings(InWeatherSettings.StarMapSettings);
	SetWeatherFXSettings(InWeatherSettings.WeatherFXSettings);
	SetWeatherMaterialFXSettings(InWeatherSettings.WeatherMaterialFXSettings);
	SetWindSettings(InWeatherSettings.WindSettings);
	SetExposureSettings(InWeatherSettings.ExposureSettings);
}


void ASkyCreator::LerpSkyAtmosphereSettings(FSkyCreatorSkyAtmosphereSettings InSkyAtmosphereSettingsA, FSkyCreatorSkyAtmosphereSettings InSkyAtmosphereSettingsB, float Alpha)
{
	if (SkyAtmosphere) {
		FSkyCreatorSkyAtmosphereSettings SkyAtmosphereSettings;

		SkyAtmosphereSettings.RayleighScatteringScale = FMath::Lerp(InSkyAtmosphereSettingsA.RayleighScatteringScale, InSkyAtmosphereSettingsB.RayleighScatteringScale, Alpha);
		SkyAtmosphereSettings.RayleighScattering = FMath::Lerp(InSkyAtmosphereSettingsA.RayleighScattering, InSkyAtmosphereSettingsB.RayleighScattering, Alpha);
		SkyAtmosphereSettings.RayleighExponentialDistribution = FMath::Lerp(InSkyAtmosphereSettingsA.RayleighExponentialDistribution, InSkyAtmosphereSettingsB.RayleighExponentialDistribution, Alpha);
		SkyAtmosphereSettings.MieScatteringScale = FMath::Lerp(InSkyAtmosphereSettingsA.MieScatteringScale, InSkyAtmosphereSettingsB.MieScatteringScale, Alpha);
		SkyAtmosphereSettings.MieScattering = FMath::Lerp(InSkyAtmosphereSettingsA.MieScattering, InSkyAtmosphereSettingsB.MieScattering, Alpha);
		SkyAtmosphereSettings.MieAbsorptionScale = FMath::Lerp(InSkyAtmosphereSettingsA.MieAbsorptionScale, InSkyAtmosphereSettingsB.MieAbsorptionScale, Alpha);
		SkyAtmosphereSettings.MieAbsorption = FMath::Lerp(InSkyAtmosphereSettingsA.MieAbsorption, InSkyAtmosphereSettingsB.MieAbsorption, Alpha);
		SkyAtmosphereSettings.MieAnisotropy = FMath::Lerp(InSkyAtmosphereSettingsA.MieAnisotropy, InSkyAtmosphereSettingsB.MieAnisotropy, Alpha);
		SkyAtmosphereSettings.MieExponentialDistribution = FMath::Lerp(InSkyAtmosphereSettingsA.MieExponentialDistribution, InSkyAtmosphereSettingsB.MieExponentialDistribution, Alpha);
		SkyAtmosphereSettings.AbsorptionScale = FMath::Lerp(InSkyAtmosphereSettingsA.AbsorptionScale, InSkyAtmosphereSettingsB.AbsorptionScale, Alpha);
		SkyAtmosphereSettings.Absorption = FMath::Lerp(InSkyAtmosphereSettingsA.Absorption, InSkyAtmosphereSettingsB.Absorption, Alpha);
		SkyAtmosphereSettings.SkyLuminanceFactor = FMath::Lerp(InSkyAtmosphereSettingsA.SkyLuminanceFactor, InSkyAtmosphereSettingsB.SkyLuminanceFactor, Alpha);
		SkyAtmosphereSettings.HeightFogContribution = FMath::Lerp(InSkyAtmosphereSettingsA.HeightFogContribution, InSkyAtmosphereSettingsB.HeightFogContribution, Alpha);

		SetSkyAtmosphereSettings(SkyAtmosphereSettings);
	}
}

void ASkyCreator::LerpVolumetricCloudSettings(FSkyCreatorVolumetricCloudSettings InVolumetricCloudSettingsA, FSkyCreatorVolumetricCloudSettings InVolumetricCloudSettingsB, float Alpha)
{
	if (VolumetricCloud && VolumetricCloudMID) {
		FSkyCreatorVolumetricCloudSettings VolumetricCloudSettings;

		VolumetricCloudSettings.LowCloudCoverage = FMath::Lerp(InVolumetricCloudSettingsA.LowCloudCoverage, InVolumetricCloudSettingsB.LowCloudCoverage, Alpha);
		VolumetricCloudSettings.LowCloudDensity = FMath::Lerp(InVolumetricCloudSettingsA.LowCloudDensity, InVolumetricCloudSettingsB.LowCloudDensity, Alpha);
		VolumetricCloudSettings.LowCloudAltitude = FMath::Lerp(InVolumetricCloudSettingsA.LowCloudAltitude, InVolumetricCloudSettingsB.LowCloudAltitude, Alpha);
		VolumetricCloudSettings.LowCloudHeight = FMath::Lerp(InVolumetricCloudSettingsA.LowCloudHeight, InVolumetricCloudSettingsB.LowCloudHeight, Alpha);
		VolumetricCloudSettings.LowCloudHeightVariation = FMath::Lerp(InVolumetricCloudSettingsA.LowCloudHeightVariation, InVolumetricCloudSettingsB.LowCloudHeightVariation, Alpha);

		VolumetricCloudSettings.LowCloudSecondaryCoverage = FMath::Lerp(InVolumetricCloudSettingsA.LowCloudSecondaryCoverage, InVolumetricCloudSettingsB.LowCloudSecondaryCoverage, Alpha);
		VolumetricCloudSettings.LowCloudSecondaryAltitude = FMath::Lerp(InVolumetricCloudSettingsA.LowCloudSecondaryAltitude, InVolumetricCloudSettingsB.LowCloudSecondaryAltitude, Alpha);
		VolumetricCloudSettings.LowCloudSecondaryHeight = FMath::Lerp(InVolumetricCloudSettingsA.LowCloudSecondaryHeight, InVolumetricCloudSettingsB.LowCloudSecondaryHeight, Alpha);

		VolumetricCloudSettings.HighCloudCoverage = FMath::Lerp(InVolumetricCloudSettingsA.HighCloudCoverage, InVolumetricCloudSettingsB.HighCloudCoverage, Alpha);
		VolumetricCloudSettings.HighCloudDensity = FMath::Lerp(InVolumetricCloudSettingsA.HighCloudDensity, InVolumetricCloudSettingsB.HighCloudDensity, Alpha);
		VolumetricCloudSettings.HighCloudHeight = FMath::Lerp(InVolumetricCloudSettingsA.HighCloudHeight, InVolumetricCloudSettingsB.HighCloudHeight, Alpha);
		VolumetricCloudSettings.HighCloudAmountTypeA = FMath::Lerp(InVolumetricCloudSettingsA.HighCloudAmountTypeA, InVolumetricCloudSettingsB.HighCloudAmountTypeA, Alpha);
		VolumetricCloudSettings.HighCloudAmountTypeB = FMath::Lerp(InVolumetricCloudSettingsA.HighCloudAmountTypeB, InVolumetricCloudSettingsB.HighCloudAmountTypeB, Alpha);
		VolumetricCloudSettings.HighCloudAmountTypeC = FMath::Lerp(InVolumetricCloudSettingsA.HighCloudAmountTypeC, InVolumetricCloudSettingsB.HighCloudAmountTypeC, Alpha);

		VolumetricCloudSettings.Albedo = FMath::Lerp(InVolumetricCloudSettingsA.Albedo, InVolumetricCloudSettingsB.Albedo, Alpha);
		VolumetricCloudSettings.AlbedoBottom = FMath::Lerp(InVolumetricCloudSettingsA.AlbedoBottom, InVolumetricCloudSettingsB.AlbedoBottom, Alpha);
		VolumetricCloudSettings.BottomDarkening = FMath::Lerp(InVolumetricCloudSettingsA.BottomDarkening, InVolumetricCloudSettingsB.BottomDarkening, Alpha);
		VolumetricCloudSettings.NightEmissive = FMath::Lerp(InVolumetricCloudSettingsA.NightEmissive, InVolumetricCloudSettingsB.NightEmissive, Alpha);
		VolumetricCloudSettings.PhaseG = FMath::Lerp(InVolumetricCloudSettingsA.PhaseG, InVolumetricCloudSettingsB.PhaseG, Alpha);
		VolumetricCloudSettings.PhaseG2 = FMath::Lerp(InVolumetricCloudSettingsA.PhaseG2, InVolumetricCloudSettingsB.PhaseG2, Alpha);
		VolumetricCloudSettings.PhaseBlend = FMath::Lerp(InVolumetricCloudSettingsA.PhaseBlend, InVolumetricCloudSettingsB.PhaseBlend, Alpha);
		VolumetricCloudSettings.MultiScatteringContribution = FMath::Lerp(InVolumetricCloudSettingsA.MultiScatteringContribution, InVolumetricCloudSettingsB.MultiScatteringContribution, Alpha);
		VolumetricCloudSettings.MultiScatteringOcclusion = FMath::Lerp(InVolumetricCloudSettingsA.MultiScatteringOcclusion, InVolumetricCloudSettingsB.MultiScatteringOcclusion, Alpha);
		VolumetricCloudSettings.MultiScatteringEccentricity = FMath::Lerp(InVolumetricCloudSettingsA.MultiScatteringEccentricity, InVolumetricCloudSettingsB.MultiScatteringEccentricity, Alpha);

		VolumetricCloudSettings.ShapeNoiseErosion = FMath::Lerp(InVolumetricCloudSettingsA.ShapeNoiseErosion, InVolumetricCloudSettingsB.ShapeNoiseErosion, Alpha);
		VolumetricCloudSettings.DetailNoiseErosion = FMath::Lerp(InVolumetricCloudSettingsA.DetailNoiseErosion, InVolumetricCloudSettingsB.DetailNoiseErosion, Alpha);

		SetVolumetricCloudSettings(VolumetricCloudSettings);
	}
}

void ASkyCreator::LerpSkyLightSettings(FSkyCreatorSkyLightSettings InSkyLightSettingsA, FSkyCreatorSkyLightSettings InSkyLightSettingsB, float Alpha)
{
	if (SkyLight) {
		FSkyCreatorSkyLightSettings SkyLightSettings;

		SkyLightSettings.Intensity = FMath::Lerp(InSkyLightSettingsA.Intensity, InSkyLightSettingsB.Intensity, Alpha);
		SkyLightSettings.LightColor = FMath::Lerp(InSkyLightSettingsA.LightColor, InSkyLightSettingsB.LightColor, Alpha);
		SkyLightSettings.LowerHemisphereColor = FMath::Lerp(InSkyLightSettingsA.LowerHemisphereColor, InSkyLightSettingsB.LowerHemisphereColor, Alpha);

		SetSkyLightSettings(SkyLightSettings);
	}
}

void ASkyCreator::LerpSunLightSettings(FSkyCreatorSunLightSettings InSunLightSettingsA, FSkyCreatorSunLightSettings InSunLightSettingsB, float Alpha)
{
	if (SunLight) {
		FSkyCreatorSunLightSettings SunLightSettings;

		SunLightSettings.Intensity = FMath::Lerp(InSunLightSettingsA.Intensity, InSunLightSettingsB.Intensity, Alpha);
		SunLightSettings.LightColor = FMath::Lerp(InSunLightSettingsA.LightColor, InSunLightSettingsB.LightColor, Alpha);
		SunLightSettings.Temperature = FMath::Lerp(InSunLightSettingsA.Temperature, InSunLightSettingsB.Temperature, Alpha);
		SunLightSettings.VolumetricScatteringIntensity = FMath::Lerp(InSunLightSettingsA.VolumetricScatteringIntensity, InSunLightSettingsB.VolumetricScatteringIntensity, Alpha);
		SunLightSettings.AtmosphereDiskColorScale = FMath::Lerp(InSunLightSettingsA.AtmosphereDiskColorScale, InSunLightSettingsB.AtmosphereDiskColorScale, Alpha);
		SunLightSettings.CloudScatteredLuminanceScale = FMath::Lerp(InSunLightSettingsA.CloudScatteredLuminanceScale, InSunLightSettingsB.CloudScatteredLuminanceScale, Alpha);
		SunLightSettings.CloudShadowStrength = FMath::Lerp(InSunLightSettingsA.CloudShadowStrength, InSunLightSettingsB.CloudShadowStrength, Alpha);
		SunLightSettings.CloudShadowOnAtmosphereStrength = FMath::Lerp(InSunLightSettingsA.CloudShadowOnAtmosphereStrength, InSunLightSettingsB.CloudShadowOnAtmosphereStrength, Alpha);
		SunLightSettings.CloudShadowOnSurfaceStrength = FMath::Lerp(InSunLightSettingsA.CloudShadowOnSurfaceStrength, InSunLightSettingsB.CloudShadowOnSurfaceStrength, Alpha);

		SetSunLightSettings(SunLightSettings);
	}
}

void ASkyCreator::LerpMoonLightSettings(FSkyCreatorMoonLightSettings InMoonLightSettingsA, FSkyCreatorMoonLightSettings InMoonLightSettingsB, float Alpha)
{
	if (MoonLight && SkySphereMID) {
		FSkyCreatorMoonLightSettings MoonLightSettings;

		MoonLightSettings.Intensity = FMath::Lerp(InMoonLightSettingsA.Intensity, InMoonLightSettingsB.Intensity, Alpha);
		MoonLightSettings.LightColor = FMath::Lerp(InMoonLightSettingsA.LightColor, InMoonLightSettingsB.LightColor, Alpha);
		MoonLightSettings.Temperature = FMath::Lerp(InMoonLightSettingsA.Temperature, InMoonLightSettingsB.Temperature, Alpha);
		MoonLightSettings.VolumetricScatteringIntensity = FMath::Lerp(InMoonLightSettingsA.VolumetricScatteringIntensity, InMoonLightSettingsB.VolumetricScatteringIntensity, Alpha);
		MoonLightSettings.AtmosphereDiskColorScale = FMath::Lerp(InMoonLightSettingsA.AtmosphereDiskColorScale, InMoonLightSettingsB.AtmosphereDiskColorScale, Alpha);
		MoonLightSettings.CloudScatteredLuminanceScale = FMath::Lerp(InMoonLightSettingsA.CloudScatteredLuminanceScale, InMoonLightSettingsB.CloudScatteredLuminanceScale, Alpha);
		MoonLightSettings.CloudShadowStrength = FMath::Lerp(InMoonLightSettingsA.CloudShadowStrength, InMoonLightSettingsB.CloudShadowStrength, Alpha);
		MoonLightSettings.CloudShadowOnAtmosphereStrength = FMath::Lerp(InMoonLightSettingsA.CloudShadowOnAtmosphereStrength, InMoonLightSettingsB.CloudShadowOnAtmosphereStrength, Alpha);
		MoonLightSettings.CloudShadowOnSurfaceStrength = FMath::Lerp(InMoonLightSettingsA.CloudShadowOnSurfaceStrength, InMoonLightSettingsB.CloudShadowOnSurfaceStrength, Alpha);

		SetMoonLightSettings(MoonLightSettings);
	}
}

void ASkyCreator::LerpExponentialHeightFogSettings(FSkyCreatorExponentialHeightFogSettings InExponentialHeightFogSettingsA, FSkyCreatorExponentialHeightFogSettings InExponentialHeightFogSettingsB, float Alpha)
{
	if (ExponentialHeightFog) {
		FSkyCreatorExponentialHeightFogSettings ExponentialHeightFogSettings;

		ExponentialHeightFogSettings.FogDensity = FMath::Lerp(InExponentialHeightFogSettingsA.FogDensity, InExponentialHeightFogSettingsB.FogDensity, Alpha);
		ExponentialHeightFogSettings.FogHeightFalloff = FMath::Lerp(InExponentialHeightFogSettingsA.FogHeightFalloff, InExponentialHeightFogSettingsB.FogHeightFalloff, Alpha);
		ExponentialHeightFogSettings.FogInscatteringColor = FMath::Lerp(InExponentialHeightFogSettingsA.FogInscatteringColor, InExponentialHeightFogSettingsB.FogInscatteringColor, Alpha);
		ExponentialHeightFogSettings.FogStartDistance = FMath::Lerp(InExponentialHeightFogSettingsA.FogStartDistance, InExponentialHeightFogSettingsB.FogStartDistance, Alpha);

		ExponentialHeightFogSettings.SecondFogDensity = FMath::Lerp(InExponentialHeightFogSettingsA.SecondFogDensity, InExponentialHeightFogSettingsB.SecondFogDensity, Alpha);
		ExponentialHeightFogSettings.SecondFogHeightFalloff = FMath::Lerp(InExponentialHeightFogSettingsA.SecondFogHeightFalloff, InExponentialHeightFogSettingsB.SecondFogHeightFalloff, Alpha);

		ExponentialHeightFogSettings.DirectionalInscatteringExponent = FMath::Lerp(InExponentialHeightFogSettingsA.DirectionalInscatteringExponent, InExponentialHeightFogSettingsB.DirectionalInscatteringExponent, Alpha);
		ExponentialHeightFogSettings.DirectionalInscatteringColor = FMath::Lerp(InExponentialHeightFogSettingsA.DirectionalInscatteringColor, InExponentialHeightFogSettingsB.DirectionalInscatteringColor, Alpha);
		ExponentialHeightFogSettings.DirectionalInscatteringStartDistance = FMath::Lerp(InExponentialHeightFogSettingsA.DirectionalInscatteringStartDistance, InExponentialHeightFogSettingsB.DirectionalInscatteringStartDistance, Alpha);

		ExponentialHeightFogSettings.VolumetricFogScatteringDistribution = FMath::Lerp(InExponentialHeightFogSettingsA.VolumetricFogScatteringDistribution, InExponentialHeightFogSettingsB.VolumetricFogScatteringDistribution, Alpha);
		ExponentialHeightFogSettings.VolumetricFogAlbedo = UKismetMathLibrary::Conv_LinearColorToColor(FMath::Lerp(InExponentialHeightFogSettingsA.VolumetricFogAlbedo, InExponentialHeightFogSettingsB.VolumetricFogAlbedo, Alpha));
		ExponentialHeightFogSettings.VolumetricFogEmissive = FMath::Lerp(InExponentialHeightFogSettingsA.VolumetricFogEmissive, InExponentialHeightFogSettingsB.VolumetricFogEmissive, Alpha);
		ExponentialHeightFogSettings.VolumetricFogExtinctionScale = FMath::Lerp(InExponentialHeightFogSettingsA.VolumetricFogExtinctionScale, InExponentialHeightFogSettingsB.VolumetricFogExtinctionScale, Alpha);

		SetExponentialHeightFogSettings(ExponentialHeightFogSettings);
	}
}

void ASkyCreator::LerpStarMapSettings(FSkyCreatorStarMapSettings InStarMapSettingsA, FSkyCreatorStarMapSettings InStarMapSettingsB, float Alpha)
{
//	if (StarMap) {
	if (SkySphere && SkySphereMID) {
		FSkyCreatorStarMapSettings StarMapSettings;

		StarMapSettings.StarMapBrightness = FMath::Lerp(InStarMapSettingsA.StarMapBrightness, InStarMapSettingsB.StarMapBrightness, Alpha);
		StarMapSettings.StarMapColorTint = FMath::Lerp(InStarMapSettingsA.StarMapColorTint, InStarMapSettingsB.StarMapColorTint, Alpha);
		StarMapSettings.StarMapTwinkleIntensity = FMath::Lerp(InStarMapSettingsA.StarMapTwinkleIntensity, InStarMapSettingsB.StarMapTwinkleIntensity, Alpha);
		StarMapSettings.StarMapTwinkleSaturation = FMath::Lerp(InStarMapSettingsA.StarMapTwinkleSaturation, InStarMapSettingsB.StarMapTwinkleSaturation, Alpha);
		StarMapSettings.StarMapTwinkleSpeed = FMath::Lerp(InStarMapSettingsA.StarMapTwinkleSpeed, InStarMapSettingsB.StarMapTwinkleSpeed, Alpha);
		StarMapSettings.StarMapHorizonThreshold = FMath::Lerp(InStarMapSettingsA.StarMapHorizonThreshold, InStarMapSettingsB.StarMapHorizonThreshold, Alpha);
		StarMapSettings.StarMapAtmosphereThreshold = FMath::Lerp(InStarMapSettingsA.StarMapAtmosphereThreshold, InStarMapSettingsB.StarMapAtmosphereThreshold, Alpha);
		StarMapSettings.NightZenithColor = FMath::Lerp(InStarMapSettingsA.NightZenithColor, InStarMapSettingsB.NightZenithColor, Alpha);
		StarMapSettings.NightHorizonColor = FMath::Lerp(InStarMapSettingsA.NightHorizonColor, InStarMapSettingsB.NightHorizonColor, Alpha);

		SetStarMapSettings(StarMapSettings);
	}
}

void ASkyCreator::LerpWeatherFXSettings(FSkyCreatorWeatherFXSettings InWeatherFXSettingsA, FSkyCreatorWeatherFXSettings InWeatherFXSettingsB, float Alpha)
{
	if (WeatherFX) {
		FSkyCreatorWeatherFXSettings WeatherFXSettings;

		WeatherFXSettings.RainAmount = FMath::Lerp(InWeatherFXSettingsA.RainAmount, InWeatherFXSettingsB.RainAmount, Alpha);
		WeatherFXSettings.RainColor = FMath::Lerp(InWeatherFXSettingsA.RainColor, InWeatherFXSettingsB.RainColor, Alpha);
		WeatherFXSettings.RainGravityMin = FMath::Lerp(InWeatherFXSettingsA.RainGravityMin, InWeatherFXSettingsB.RainGravityMin, Alpha);
		WeatherFXSettings.RainGravityMax = FMath::Lerp(InWeatherFXSettingsA.RainGravityMax, InWeatherFXSettingsB.RainGravityMax, Alpha);
		WeatherFXSettings.RainLifetimeMin = FMath::Lerp(InWeatherFXSettingsA.RainLifetimeMin, InWeatherFXSettingsB.RainLifetimeMin, Alpha);
		WeatherFXSettings.RainLifetimeMax = FMath::Lerp(InWeatherFXSettingsA.RainLifetimeMax, InWeatherFXSettingsB.RainLifetimeMax, Alpha);
		WeatherFXSettings.RainSizeMin = FMath::Lerp(InWeatherFXSettingsA.RainSizeMin, InWeatherFXSettingsB.RainSizeMin, Alpha);
		WeatherFXSettings.RainSizeMax = FMath::Lerp(InWeatherFXSettingsA.RainSizeMax, InWeatherFXSettingsB.RainSizeMax, Alpha);
		WeatherFXSettings.RainLengthMin = FMath::Lerp(InWeatherFXSettingsA.RainLengthMin, InWeatherFXSettingsB.RainLengthMin, Alpha);
		WeatherFXSettings.RainLengthMax = FMath::Lerp(InWeatherFXSettingsA.RainLengthMax, InWeatherFXSettingsB.RainLengthMax, Alpha);

		WeatherFXSettings.RainSplashSizeMin = FMath::Lerp(InWeatherFXSettingsA.RainSplashSizeMin, InWeatherFXSettingsB.RainSplashSizeMin, Alpha);
		WeatherFXSettings.RainSplashSizeMax = FMath::Lerp(InWeatherFXSettingsA.RainSplashSizeMax, InWeatherFXSettingsB.RainSplashSizeMax, Alpha);

		WeatherFXSettings.SnowAmount = FMath::Lerp(InWeatherFXSettingsA.SnowAmount, InWeatherFXSettingsB.SnowAmount, Alpha);
		WeatherFXSettings.SnowColor = FMath::Lerp(InWeatherFXSettingsA.SnowColor, InWeatherFXSettingsB.SnowColor, Alpha);
		WeatherFXSettings.SnowGravityMin = FMath::Lerp(InWeatherFXSettingsA.SnowGravityMin, InWeatherFXSettingsB.SnowGravityMin, Alpha);
		WeatherFXSettings.SnowGravityMax = FMath::Lerp(InWeatherFXSettingsA.SnowGravityMax, InWeatherFXSettingsB.SnowGravityMax, Alpha);
		WeatherFXSettings.SnowTurbulence = FMath::Lerp(InWeatherFXSettingsA.SnowTurbulence, InWeatherFXSettingsB.SnowTurbulence, Alpha);
		WeatherFXSettings.SnowLifetimeMin = FMath::Lerp(InWeatherFXSettingsA.SnowLifetimeMin, InWeatherFXSettingsB.SnowLifetimeMin, Alpha);
		WeatherFXSettings.SnowLifetimeMax = FMath::Lerp(InWeatherFXSettingsA.SnowLifetimeMax, InWeatherFXSettingsB.SnowLifetimeMax, Alpha);
		WeatherFXSettings.SnowSizeMin = FMath::Lerp(InWeatherFXSettingsA.SnowSizeMin, InWeatherFXSettingsB.SnowSizeMin, Alpha);
		WeatherFXSettings.SnowSizeMax = FMath::Lerp(InWeatherFXSettingsA.SnowSizeMax, InWeatherFXSettingsB.SnowSizeMax, Alpha);

		SetWeatherFXSettings(WeatherFXSettings);
	}
}

void ASkyCreator::LerpWeatherMaterialFXSettings(FSkyCreatorWeatherMaterialFXSettings InWeatherMaterialFXSettingsA, FSkyCreatorWeatherMaterialFXSettings InWeatherMaterialFXSettingsB, float Alpha)
{
	if (SkyCreatorMPC) {
		FSkyCreatorWeatherMaterialFXSettings WeatherMaterialFXSettings;

		WeatherMaterialFXSettings.WetnessAmount = FMath::Lerp(InWeatherMaterialFXSettingsA.WetnessAmount, InWeatherMaterialFXSettingsB.WetnessAmount, Alpha);
		WeatherMaterialFXSettings.WetnessColor = FMath::Lerp(InWeatherMaterialFXSettingsA.WetnessColor, InWeatherMaterialFXSettingsB.WetnessColor, Alpha);

		WeatherMaterialFXSettings.PuddlesAmount = FMath::Lerp(InWeatherMaterialFXSettingsA.PuddlesAmount, InWeatherMaterialFXSettingsB.PuddlesAmount, Alpha);
		WeatherMaterialFXSettings.PuddlesColor = FMath::Lerp(InWeatherMaterialFXSettingsA.PuddlesColor, InWeatherMaterialFXSettingsB.PuddlesColor, Alpha);

		WeatherMaterialFXSettings.WindRipplesIntensity = FMath::Lerp(InWeatherMaterialFXSettingsA.WindRipplesIntensity, InWeatherMaterialFXSettingsB.WindRipplesIntensity, Alpha);
		WeatherMaterialFXSettings.WindRipplesSpeed = FMath::Lerp(InWeatherMaterialFXSettingsA.WindRipplesSpeed, InWeatherMaterialFXSettingsB.WindRipplesSpeed, Alpha);

		WeatherMaterialFXSettings.RainRipplesAmount = FMath::Lerp(InWeatherMaterialFXSettingsA.RainRipplesAmount, InWeatherMaterialFXSettingsB.RainRipplesAmount, Alpha);
		WeatherMaterialFXSettings.RainRipplesIntensity = FMath::Lerp(InWeatherMaterialFXSettingsA.RainRipplesIntensity, InWeatherMaterialFXSettingsB.RainRipplesIntensity, Alpha);
		WeatherMaterialFXSettings.RainRipplesForceMinRadius = FMath::Lerp(InWeatherMaterialFXSettingsA.RainRipplesForceMinRadius, InWeatherMaterialFXSettingsB.RainRipplesForceMinRadius, Alpha);
		WeatherMaterialFXSettings.RainRipplesForceMaxRadius = FMath::Lerp(InWeatherMaterialFXSettingsA.RainRipplesForceMaxRadius, InWeatherMaterialFXSettingsB.RainRipplesForceMaxRadius, Alpha);
		WeatherMaterialFXSettings.RainRipplesRingsNumber = FMath::Lerp(InWeatherMaterialFXSettingsA.RainRipplesRingsNumber, InWeatherMaterialFXSettingsB.RainRipplesRingsNumber, Alpha);
		WeatherMaterialFXSettings.RainRipplesRingsDelay = FMath::Lerp(InWeatherMaterialFXSettingsA.RainRipplesRingsDelay, InWeatherMaterialFXSettingsB.RainRipplesRingsDelay, Alpha);
		WeatherMaterialFXSettings.RainRipplesDamping = FMath::Lerp(InWeatherMaterialFXSettingsA.RainRipplesDamping, InWeatherMaterialFXSettingsB.RainRipplesDamping, Alpha);
		WeatherMaterialFXSettings.WindRipplesIntensity = FMath::Lerp(InWeatherMaterialFXSettingsA.WindRipplesIntensity, InWeatherMaterialFXSettingsB.WindRipplesIntensity, Alpha);
		WeatherMaterialFXSettings.WindRipplesSpeed = FMath::Lerp(InWeatherMaterialFXSettingsA.WindRipplesSpeed, InWeatherMaterialFXSettingsB.WindRipplesSpeed, Alpha);

		WeatherMaterialFXSettings.SnowAmount = FMath::Lerp(InWeatherMaterialFXSettingsA.SnowAmount, InWeatherMaterialFXSettingsB.SnowAmount, Alpha);
		WeatherMaterialFXSettings.SnowColor = FMath::Lerp(InWeatherMaterialFXSettingsA.SnowColor, InWeatherMaterialFXSettingsB.SnowColor, Alpha);
		WeatherMaterialFXSettings.SnowIntensity = FMath::Lerp(InWeatherMaterialFXSettingsA.SnowIntensity, InWeatherMaterialFXSettingsB.SnowIntensity, Alpha);
		WeatherMaterialFXSettings.SnowSparklesThreshold = FMath::Lerp(InWeatherMaterialFXSettingsA.SnowSparklesThreshold, InWeatherMaterialFXSettingsB.SnowSparklesThreshold, Alpha);

		SetWeatherMaterialFXSettings(WeatherMaterialFXSettings);
	}
}

void ASkyCreator::LerpWindSettings(FSkyCreatorWindSettings InWindSettingsA, FSkyCreatorWindSettings InWindSettingsB, float Alpha)
{
	if (VolumetricCloud && VolumetricCloudMID && WeatherFX) {
		FSkyCreatorWindSettings WindSettings;

		WindSettings.LowCloudWindDirection = FMath::Lerp(InWindSettingsA.LowCloudWindDirection, InWindSettingsB.LowCloudWindDirection, Alpha);
		WindSettings.LowCloudWindSpeed = FMath::Lerp(InWindSettingsA.LowCloudWindSpeed, InWindSettingsB.LowCloudWindSpeed, Alpha);
		WindSettings.HighCloudWindDirection = FMath::Lerp(InWindSettingsA.HighCloudWindDirection, InWindSettingsB.HighCloudWindDirection, Alpha);
		WindSettings.HighCloudWindSpeed = FMath::Lerp(InWindSettingsA.HighCloudWindSpeed, InWindSettingsB.HighCloudWindSpeed, Alpha);
		WindSettings.CloudNoiseWindDirection = FMath::Lerp(InWindSettingsA.CloudNoiseWindDirection, InWindSettingsB.CloudNoiseWindDirection, Alpha);
		WindSettings.CloudNoiseWindSpeedHorizontal = FMath::Lerp(InWindSettingsA.CloudNoiseWindSpeedHorizontal, InWindSettingsB.CloudNoiseWindSpeedHorizontal, Alpha);
		WindSettings.CloudNoiseWindSpeedVertical = FMath::Lerp(InWindSettingsA.CloudNoiseWindSpeedVertical, InWindSettingsB.CloudNoiseWindSpeedVertical, Alpha);

		WindSettings.PrecipitationWindDirection = FMath::Lerp(InWindSettingsA.PrecipitationWindDirection, InWindSettingsB.PrecipitationWindDirection, Alpha);
		WindSettings.PrecipitationWindSpeed = FMath::Lerp(InWindSettingsA.PrecipitationWindSpeed, InWindSettingsB.PrecipitationWindSpeed, Alpha);

		if (!bIndependentWindControl) {
			SetWindSettings(WindSettings);
		}
	}
}

void ASkyCreator::LerpWindIndependentSettings(FSkyCreatorWindSettings InWindSettingsA, FSkyCreatorWindSettings InWindSettingsB, float Alpha)
{
	if (VolumetricCloud && VolumetricCloudMID && WeatherFX) {
		FSkyCreatorWindSettings WindSettings;

		WindSettings.LowCloudWindDirection = FMath::Lerp(InWindSettingsA.LowCloudWindDirection, InWindSettingsB.LowCloudWindDirection, Alpha);
		WindSettings.LowCloudWindSpeed = FMath::Lerp(InWindSettingsA.LowCloudWindSpeed, InWindSettingsB.LowCloudWindSpeed, Alpha);
		WindSettings.HighCloudWindDirection = FMath::Lerp(InWindSettingsA.HighCloudWindDirection, InWindSettingsB.HighCloudWindDirection, Alpha);
		WindSettings.HighCloudWindSpeed = FMath::Lerp(InWindSettingsA.HighCloudWindSpeed, InWindSettingsB.HighCloudWindSpeed, Alpha);
		WindSettings.CloudNoiseWindDirection = FMath::Lerp(InWindSettingsA.CloudNoiseWindDirection, InWindSettingsB.CloudNoiseWindDirection, Alpha);
		WindSettings.CloudNoiseWindSpeedHorizontal = FMath::Lerp(InWindSettingsA.CloudNoiseWindSpeedHorizontal, InWindSettingsB.CloudNoiseWindSpeedHorizontal, Alpha);
		WindSettings.CloudNoiseWindSpeedVertical = FMath::Lerp(InWindSettingsA.CloudNoiseWindSpeedVertical, InWindSettingsB.CloudNoiseWindSpeedVertical, Alpha);

		WindSettings.PrecipitationWindDirection = FMath::Lerp(InWindSettingsA.PrecipitationWindDirection, InWindSettingsB.PrecipitationWindDirection, Alpha);
		WindSettings.PrecipitationWindSpeed = FMath::Lerp(InWindSettingsA.PrecipitationWindSpeed, InWindSettingsB.PrecipitationWindSpeed, Alpha);

		if (bIndependentWindControl) {
			SetWindIndependentSettings(WindSettings);
		}
	}
}

void ASkyCreator::LerpExposureSettings(FSkyCreatorExposureSettings InExposureSettingsA, FSkyCreatorExposureSettings InExposureSettingsB, float Alpha)
{
	if (Exposure) {
		FSkyCreatorExposureSettings LExposureSettings;

		LExposureSettings.ExposureCompensation = FMath::Lerp(InExposureSettingsA.ExposureCompensation, InExposureSettingsB.ExposureCompensation, Alpha);

		SetExposureSettings(LExposureSettings);
	}
}

void ASkyCreator::LerpWeatherSettings(FSkyCreatorWeatherSettings InWeatherSettingsA, FSkyCreatorWeatherSettings InWeatherSettingsB, float Alpha)
{
	LerpSkyAtmosphereSettings(InWeatherSettingsA.SkyAtmosphereSettings, InWeatherSettingsB.SkyAtmosphereSettings, Alpha);
	LerpVolumetricCloudSettings(InWeatherSettingsA.VolumetricCloudSettings, InWeatherSettingsB.VolumetricCloudSettings, Alpha);
	LerpSkyLightSettings(InWeatherSettingsA.SkyLightSettings, InWeatherSettingsB.SkyLightSettings, Alpha);
	LerpSunLightSettings(InWeatherSettingsA.SunLightSettings, InWeatherSettingsB.SunLightSettings, Alpha);
	LerpMoonLightSettings(InWeatherSettingsA.MoonLightSettings, InWeatherSettingsB.MoonLightSettings, Alpha);
	LerpExponentialHeightFogSettings(InWeatherSettingsA.ExponentialHeightFogSettings, InWeatherSettingsB.ExponentialHeightFogSettings, Alpha);
	LerpStarMapSettings(InWeatherSettingsA.StarMapSettings, InWeatherSettingsB.StarMapSettings, Alpha);
	LerpWeatherFXSettings(InWeatherSettingsA.WeatherFXSettings, InWeatherSettingsB.WeatherFXSettings, Alpha);
	LerpWeatherMaterialFXSettings(InWeatherSettingsA.WeatherMaterialFXSettings, InWeatherSettingsB.WeatherMaterialFXSettings, Alpha);
	LerpWindSettings(InWeatherSettingsA.WindSettings, InWeatherSettingsB.WindSettings, Alpha);
	LerpExposureSettings(InWeatherSettingsA.ExposureSettings, InWeatherSettingsB.ExposureSettings, Alpha);
}

void ASkyCreator::LerpWetnessAmount(float WetnessAmountA, float WetnessAmountB, float Alpha)
{
	if (SkyCreatorMPC) {
		WeatherSettings.WeatherMaterialFXSettings.WetnessAmount = FMath::Lerp(WetnessAmountA, WetnessAmountB, Alpha);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Wetness Amount", WeatherSettings.WeatherMaterialFXSettings.WetnessAmount);
	}
}

void ASkyCreator::LerpPuddlesAmount(float PuddlesAmountA, float PuddlesAmountB, float Alpha)
{
	if (SkyCreatorMPC) {
		WeatherSettings.WeatherMaterialFXSettings.PuddlesAmount = FMath::Lerp(PuddlesAmountA, PuddlesAmountB, Alpha);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Puddles Amount", WeatherSettings.WeatherMaterialFXSettings.PuddlesAmount);
	}
}

void ASkyCreator::LerpSnowAmount(float SnowAmountA, float SnowAmountB, float Alpha)
{
	if (SkyCreatorMPC) {
		WeatherSettings.WeatherMaterialFXSettings.SnowAmount = FMath::Lerp(SnowAmountA, SnowAmountB, Alpha);
		UKismetMaterialLibrary::SetScalarParameterValue(this, SkyCreatorMPC, "Snow Amount", WeatherSettings.WeatherMaterialFXSettings.SnowAmount);
	}
}

FRotator ASkyCreator::GetSunPosition(float Time)
{
	FRotator Result;

	SunDawnTime = SunriseTime - SunDawnOffsetTime;
	SunDuskTime = SunsetTime + SunDuskOffsetTime;

	if (SunPositionType == SunPositionType_Simple) {
		float BeforeDawn = FMath::Lerp(90.0f, SunMinAngleAtDawnDusk, FMath::GetMappedRangeValueClamped(FVector2D(0, SunDawnTime), FVector2D(0, 1), Time));
		float BeforeSunset = FMath::Lerp(SunMinAngleAtDawnDusk, 0.0f, FMath::GetMappedRangeValueClamped(FVector2D(SunDawnTime, SunriseTime), FVector2D(0, 1), Time));
		float Midday = FMath::Lerp(0.0f, -180.0f, FMath::GetMappedRangeValueClamped(FVector2D(SunriseTime, SunsetTime), FVector2D(0, 1), Time));
		float AfterSunset = FMath::Lerp(-180.0f, -180.0f - SunMinAngleAtDawnDusk, FMath::GetMappedRangeValueClamped(FVector2D(SunsetTime, SunDuskTime), FVector2D(0, 1), Time));
		float AfterDusk = FMath::Lerp(-180.0f - SunMinAngleAtDawnDusk, -270.0f, FMath::GetMappedRangeValueClamped(FVector2D(SunDuskTime, 24), FVector2D(0, 1), Time));

		bool bBeforeDawn = UKismetMathLibrary::InRange_FloatFloat(Time, 0, SunDawnTime, true, true);
		bool bBeforeSunrise = UKismetMathLibrary::InRange_FloatFloat(Time, 0, SunriseTime, true, true);
		bool bMidday = UKismetMathLibrary::InRange_FloatFloat(Time, SunriseTime, SunsetTime, true, true);
		bool bAfterDusk = UKismetMathLibrary::InRange_FloatFloat(Time, SunDuskTime, 24, true, true);

		float SunAngle = UKismetMathLibrary::SelectFloat(Midday, UKismetMathLibrary::SelectFloat(UKismetMathLibrary::SelectFloat(BeforeDawn, BeforeSunset, bBeforeDawn), UKismetMathLibrary::SelectFloat(AfterDusk, AfterSunset, bAfterDusk), bBeforeSunrise), bMidday);

		Result = UKismetMathLibrary::ComposeRotators(FRotator(SunAngle, 0, 0), FRotator(0, SunAzimuth, SunElevation - 90.0f));
	}
	else {
		SunPositionData = USkyCreatorFunctionLibrary::GetRealSunPosition(Latitude, Longitude, TimeZone, bDaylightSavingTime, Date);
		Result = FRotator(SunPositionData.Elevation + 180.0, SunPositionData.Azimuth, 0);
	}

//	else if (SunOrbitType == OrbitType_FixedElevation) {
//		Result = UKismetMathLibrary::ComposeRotators(FRotator(SunElevation * -1.0f, SunAzimuth, 0), FRotator(0, FMath::Lerp(360.0f, 0.0f, FMath::GetMappedRangeValueClamped(FVector2D(0, 24.0f), FVector2D(0, 1.0f), Time)), 0));
//	}

	return Result;
}

FRotator ASkyCreator::GetMoonPosition(float Time)
{
	FRotator Result;

	if (MoonPositionType == MoonPositionType_Simple) {

		float Midnight = FMath::Lerp(-180.0f, -360.0f, FMath::GetMappedRangeValueClamped(FVector2D(SunriseTime, SunsetTime), FVector2D(0, 1), Time));
		float AfterMoonrise = FMath::Lerp(0.0f, -90.0f, FMath::GetMappedRangeValueClamped(FVector2D(MoonriseTime, 24), FVector2D(0, 1), Time));
		float BeforeMoonset = FMath::Lerp(-90.0f, -180.0f, FMath::GetMappedRangeValueClamped(FVector2D(0, MoonsetTime), FVector2D(0, 1), Time));

		bool bMidnight = UKismetMathLibrary::InRange_FloatFloat(Time, MoonsetTime, MoonriseTime, true, true);
		bool bAfterMoonrise = UKismetMathLibrary::InRange_FloatFloat(Time, MoonriseTime, 24.0f, true, true);

		float MoonAngle = UKismetMathLibrary::SelectFloat(Midnight, UKismetMathLibrary::SelectFloat(AfterMoonrise, BeforeMoonset, bAfterMoonrise), bMidnight);

		Result = UKismetMathLibrary::ComposeRotators(FRotator(MoonAngle, 0, 0), FRotator(0, MoonAzimuth, MoonElevation - 90.0f));
	}
	else if (MoonPositionType == MoonPositionType_SimpleFixedElevation) {
		Result = UKismetMathLibrary::ComposeRotators(FRotator(MoonElevation * -1.0f, MoonAzimuth, 0), FRotator(0, FMath::Lerp(360.0f, 0.0f, FMath::GetMappedRangeValueClamped(FVector2D(0, 24.0f), FVector2D(0, 1.0f), Time)), 0));
	}
	else {
		MoonPositionData = USkyCreatorFunctionLibrary::GetRealMoonPosition(Latitude, Longitude, TimeZone, bDaylightSavingTime, Date);
		Result = FRotator(MoonPositionData.Elevation + 180.0, MoonPositionData.Azimuth, 0);
	}

	return Result;
}

FRotator ASkyCreator::GetStarMapRotation(float Time)
{
	FRotator Result;

	switch (StarMapRotationType)
	{
	case 0: // No Rotation
		Result = FRotator(0, 0, 0);
		break;

	case 1: // Follow Sun
		Result = SunLight->GetRelativeRotation();
		break;

	case 2: // Follow Moon
		Result = MoonLight->GetRelativeRotation();
		break;
	}

	return Result;
}

void ASkyCreator::SetSunMoonPosition(float InTime)
{
	if (bControlSunDirection) {
		SunLight->SetRelativeRotation(GetSunPosition(InTime));
	}
	if (bControlMoonDirection) {
		MoonLight->SetRelativeRotation(GetMoonPosition(InTime));
	}

	if (StarMapRotationType != StarMapRotationType_NoRotation) {
		if (SkySphereMID) {
			SkySphereMID->SetVectorParameterValue("StarMap_Rotation", UKismetMathLibrary::Conv_VectorToLinearColor(GetStarMapRotation(InTime).Vector())); // Star Map Rotation
		}
	}
	if (SkySphereMID) {
		SkySphereMID->SetVectorParameterValue("Moon_Direction", UKismetMathLibrary::Conv_VectorToLinearColor(MoonLight->GetComponentRotation().Vector() * -1.0f));
	}

	UpdateSunMoonIntensity(TimeOfDay);
}

FSkyCreatorSkyAtmosphereSettings ASkyCreator::GetSkyAtmosphereSettings()
{
	return WeatherSettings.SkyAtmosphereSettings;
}

FSkyCreatorVolumetricCloudSettings ASkyCreator::GetVolumetricCloudSettings()
{
	return WeatherSettings.VolumetricCloudSettings;
}

FSkyCreatorSkyLightSettings ASkyCreator::GetSkyLightSettings()
{
	return WeatherSettings.SkyLightSettings;
}

FSkyCreatorSunLightSettings ASkyCreator::GetSunLightSettings()
{
	return WeatherSettings.SunLightSettings;
}

FSkyCreatorMoonLightSettings ASkyCreator::GetMoonLightSettings()
{
	return WeatherSettings.MoonLightSettings;
}

FSkyCreatorExponentialHeightFogSettings ASkyCreator::GetExponentialHeightFogSettings()
{
	return WeatherSettings.ExponentialHeightFogSettings;
}

FSkyCreatorWeatherFXSettings ASkyCreator::GetWeatherFXSettings()
{
	return WeatherSettings.WeatherFXSettings;
}

FSkyCreatorWeatherMaterialFXSettings ASkyCreator::GetWeatherMaterialFXSettings()
{
	return WeatherSettings.WeatherMaterialFXSettings;
}

FSkyCreatorStarMapSettings ASkyCreator::GetStarMapSettings()
{
	return WeatherSettings.StarMapSettings;
}

FSkyCreatorWindSettings ASkyCreator::GetWindSettings()
{
	return WeatherSettings.WindSettings;
}

FSkyCreatorExposureSettings ASkyCreator::GetExposureSettings()
{
	return WeatherSettings.ExposureSettings;
}

FSkyCreatorWeatherSettings ASkyCreator::GetWeatherSettings()
{
	return WeatherSettings;
}

void ASkyCreator::SetTime(float InTime)
{
	InTime = FGenericPlatformMath::Fmod(InTime, 24.0f); // Internal time stays at [0, 24] range
	TimeOfDay = InTime;
	Date = UKismetMathLibrary::MakeDateTime(Year, Month, Day, TimeOfDay, UKismetMathLibrary::Fraction(TimeOfDay) * 60, UKismetMathLibrary::Fraction(UKismetMathLibrary::Fraction(TimeOfDay) * 60) * 60, 0); //UKismetMathLibrary::Fraction(TimeOfDay) * 60

//	FDateTime CalcTime(Year, Month, Day, TimeOfDay);

//	Date = CalcTime;

	SetSunMoonPosition(TimeOfDay);
}

void ASkyCreator::RealtimeTimeOfDay(float DeltaSeconds, float DayCycleDuration)
{
	TimeOfDay = ((DeltaSeconds / (DayCycleDuration)) * 24.0f) + TimeOfDay;
	SetTime(TimeOfDay);
}

float ASkyCreator::GetTime()
{
	return TimeOfDay;
}

void ASkyCreator::SetMoonPhase(float InMoonPhase)
{
	MoonPhase = InMoonPhase;
	SkySphereMID->SetScalarParameterValue("Moon_Phase", MoonPhase);
}

float ASkyCreator::GetMoonPhase()
{
	return MoonPhase;
}

void ASkyCreator::UpdateSunMoonIntensity(float InTime)
{
	SunDawnTime = SunriseTime - SunDawnOffsetTime;
	SunDuskTime = SunsetTime + SunDuskOffsetTime;

	// Optimized SunLight & MoonLight intensity in such a way that they will never illuminate at the same time

	// Old method
	/*
	if (bLightOptimization) {
		if (TimeOfDay < SunriseTime) {
			SunLight->SetIntensity(FMath::Lerp(0.0f, WeatherSettings.SunLightSettings.Intensity, FMath::GetMappedRangeValueClamped(FVector2D(SunDawnTime, SunDawnTime + SunFadeInOutTime), FVector2D(0, 1), TimeOfDay)));
			MoonLight->SetIntensity(FMath::Lerp(0.0f, WeatherSettings.MoonLightSettings.Intensity, FMath::GetMappedRangeValueClamped(FVector2D(SunDawnTime - MoonFadeInOutTime, SunDawnTime), FVector2D(1, 0), TimeOfDay)));
		}
		else if (TimeOfDay > SunsetTime) {
			SunLight->SetIntensity(FMath::Lerp(0.0f, WeatherSettings.SunLightSettings.Intensity, FMath::GetMappedRangeValueClamped(FVector2D(SunDuskTime - SunFadeInOutTime, SunDuskTime), FVector2D(1, 0), TimeOfDay)));
			MoonLight->SetIntensity(FMath::Lerp(0.0f, WeatherSettings.MoonLightSettings.Intensity, FMath::GetMappedRangeValueClamped(FVector2D(SunDuskTime, SunDuskTime + MoonFadeInOutTime), FVector2D(0, 1), TimeOfDay)));
		}
		else if (TimeOfDay > SunriseTime && TimeOfDay < SunsetTime) {
			SunLight->SetIntensity(WeatherSettings.SunLightSettings.Intensity);
			MoonLight->SetIntensity(0.0f);
		}
		else {
			MoonLight->SetIntensity(0.0f);
		}
	}
	else {
		SunLight->SetIntensity(WeatherSettings.SunLightSettings.Intensity);
		MoonLight->SetIntensity(WeatherSettings.MoonLightSettings.Intensity);
	}*/

	float MoonLightIntensity = 0.0f;

	if (bMoonPhaseLightIntensityScale) {
		MoonLightIntensity = FMath::InterpSinInOut(WeatherSettings.MoonLightSettings.Intensity * MoonPhaseLightIntensityMaxScale, WeatherSettings.MoonLightSettings.Intensity * MoonPhaseLightIntensityMinScale, MoonPhase * 2);
		MoonLight->SetIntensity(MoonLightIntensity);
	}

	SunCurrentElevation = SunLight->GetRelativeRotation().Pitch;

	if (bLightTransition) {

		if (UKismetMathLibrary::InRange_FloatFloat(SunCurrentElevation, TransitionStartSunAngle, TransitionEndSunAngle)) {
			SunSurfaceBrightness = FMath::GetMappedRangeValueClamped(FVector2D(TransitionStartSunAngle, TransitionMiddleSunAngle), FVector2D(1, 0), SunCurrentElevation);
			MoonSurfaceBrightness = FMath::GetMappedRangeValueClamped(FVector2D(TransitionMiddleSunAngle, TransitionEndSunAngle), FVector2D(0, 1), SunCurrentElevation);
		}
		else if (SunCurrentElevation < TransitionStartSunAngle) {
			SunSurfaceBrightness = 1.0f;
			MoonSurfaceBrightness = 0.0f;
		}

		else if (SunCurrentElevation > TransitionEndSunAngle) {
			SunSurfaceBrightness = 0.0f;
			MoonSurfaceBrightness = 1.0f;
		}

		// Sun is always dominant
		if (SunLight->DisabledBrightness == 0) {
			SunLight->SetCastShadows(false);
			MoonLight->SetCastShadows(true);
		}
		else {
			SunLight->SetCastShadows(true);
			MoonLight->SetCastShadows(false);
		}
//		SunLight->SetLightBrightness(SunBrightness);
//		MoonLight->SetLightBrightness(MoonBrightness);
	}
	else {
//		SunLight->SetCastShadows(true);
//		MoonLight->SetCastShadows(true);
//		SunLight->SetLightBrightness(SunBrightness);
//		MoonLight->SetLightBrightness(MoonBrightness);
		SunSurfaceBrightness = 1.0f;
		SunLight->SetCastShadows(true);
		MoonSurfaceBrightness = 1.0f;
		MoonLight->SetCastShadows(true);
	}
//	SunLight->SetIntensity(WeatherSettings.SunLightSettings.Intensity);
//	MoonLight->SetIntensity(WeatherSettings.MoonLightSettings.Intensity);

	SunLight->SetLightFunctionDisabledBrightness(SunSurfaceBrightness);
	MoonLight->SetLightFunctionDisabledBrightness(MoonSurfaceBrightness);
	
}

void ASkyCreator::UpdateSettings()
{
	SetComponentsSettings();

	if (bUseEditorTimeOfDay) {
		SetTime(EditorTimeOfDay);
	}

	if (bUseEditorWeatherSettings) {
		if (EditorWeatherType == EditorWeather_WeatherPreset) {

			SetWeatherSettings(EditorWeatherPreset->GetWeatherPresetSettings());
		}
		else if (EditorWeatherType == EditorWeather_WeatherSettings) {
			SetWeatherSettings(EditorWeatherSettings);
		}
	}

	if (bIndependentWindControl) {
		SetWindIndependentSettings(EditorIndependentWindSettings);
	}
}

void ASkyCreator::PostActorCreated()
{
	Super::PostActorCreated();
}

void ASkyCreator::OnConstruction(const FTransform& Transform)
{
	UpdateSettings();
}

#if WITH_EDITOR

void ASkyCreator::PostEditChangeProperty(struct FPropertyChangedEvent& e)
{
	Super::PostEditChangeProperty(e);

	UpdateSettings();
}

void ASkyCreator::PostEditChange()
{
	Super::PostEditChange();

	UpdateSettings();
}
#endif

void ASkyCreator::GetLifetimeReplicatedProps(TArray< FLifetimeProperty >& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ASkyCreator, TimeOfDay);
	DOREPLIFETIME(ASkyCreator, WeatherSettings);
}

void ASkyCreator::OnRep_UpdateTime()
{
	SetTime(TimeOfDay);
}

void ASkyCreator::OnRep_UpdateWeather()
{
	SetWeatherSettings(WeatherSettings);
}