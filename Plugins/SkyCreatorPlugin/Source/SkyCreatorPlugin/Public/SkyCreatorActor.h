// Copyright 2022 Dmitry Karpukhin. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Tickable.h"

#include "Components/BillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PostProcessComponent.h"
#include "NiagaraComponent.h"
#include "SkyCreatorWeatherSettings.h"
#include "SkyCreatorWeatherPreset.h"
#include "Engine/EngineTypes.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "SkyCreatorFunctionLibrary.h"
#include "SkyCreatorActor.generated.h"

UENUM(BlueprintType)
enum ESkyCreatorEditorWeatherType
{
	EditorWeather_WeatherPreset UMETA(DisplayName = "Weather Preset"),
	EditorWeather_WeatherSettings UMETA(DisplayName = "Weather Settings")
};

UENUM(BlueprintType)
enum ESkyCreatorSunPositionType
{
	SunPositionType_Simple UMETA(DisplayName = "Simple"),
	SunPositionType_Real UMETA(DisplayName = "Real")
};

UENUM(BlueprintType)
enum ESkyCreatorMoonPositionType
{
	MoonPositionType_Simple UMETA(DisplayName = "Simple"),
	MoonPositionType_SimpleFixedElevation UMETA(DisplayName = "Simple w/ Fixed Elevation"),
	MoonPositionType_Real UMETA(DisplayName = "Real")
};
/*
UENUM(BlueprintType)
enum ESkyCreatorLightOptimizationType
{
	MoonPositionType_Simple UMETA(DisplayName = "Simple"),
	MoonPositionType_FixedElevation UMETA(DisplayName = "Fixed Elevation"),
	MoonPositionType_Real UMETA(DisplayName = "Real")
};*/

UENUM(BlueprintType)
enum ESkyCreatorStarMapRotationType
{
	StarMapRotationType_NoRotation UMETA(DisplayName = "No Rotation"),
//	StarMapRotationType_FixedRotation UMETA(DisplayName = "Fixed Rotation"),
	StarMapRotationType_FollowSun UMETA(DisplayName = "Follow Sun"),
	StarMapRotationType_FollowMoon UMETA(DisplayName = "Follow Moon")
};
/*
UENUM(BlueprintType)
enum ESkyCreatorRippleSolverResolution
{
	RippleSolverResolution_128 UMETA(DisplayName = "128x128"),
	RippleSolverResolution_256 UMETA(DisplayName = "256x256"),
	RippleSolverResolution_512 UMETA(DisplayName = "512x512"),
	RippleSolverResolution_1024 UMETA(DisplayName = "1024x1024")
};*/

USTRUCT(BlueprintType)
struct FSkyCreatorVolumetricCloudMaterials
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volumetric Cloud Materials", DisplayName = "Volumetric Cloud Material GC0 MSAOC0")
	UMaterialInterface* VolumetricCloudMaterial_GC0_MSAOC0 = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volumetric Cloud Materials", DisplayName = "Volumetric Cloud Material GC0 MSAOC1")
	UMaterialInterface* VolumetricCloudMaterial_GC0_MSAOC1 = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volumetric Cloud Materials", DisplayName = "Volumetric Cloud Material GC0 MSAOC2")
	UMaterialInterface* VolumetricCloudMaterial_GC0_MSAOC2 = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volumetric Cloud Materials", DisplayName = "Volumetric Cloud Material GC1 MSAOC0")
	UMaterialInterface* VolumetricCloudMaterial_GC1_MSAOC0 = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volumetric Cloud Materials", DisplayName = "Volumetric Cloud Material GC1 MSAOC1")
	UMaterialInterface* VolumetricCloudMaterial_GC1_MSAOC1 = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volumetric Cloud Materials", DisplayName = "Volumetric Cloud Material GC1 MSAOC2")
	UMaterialInterface* VolumetricCloudMaterial_GC1_MSAOC2 = nullptr;
};

UCLASS()
class SKYCREATORPLUGIN_API ASkyCreator : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	ASkyCreator();

	/** Allows Tick To happen in the editor viewport*/
	virtual bool ShouldTickIfViewportsOnly() const override;

	virtual void PostActorCreated() override;

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(struct FPropertyChangedEvent& e) override;

	void PostEditChange();

	UFUNCTION(BlueprintImplementableEvent, CallInEditor, BlueprintCallable, Category = "Add Event")
		void EditorTick(float DeltaTime);
#endif

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	ASkyCreator(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	USceneComponent* Root;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UBillboardComponent* Billboard;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UStaticMeshComponent* Compass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	USkyAtmosphereComponent* SkyAtmosphere;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UVolumetricCloudComponent* VolumetricCloud;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	USkyLightComponent* SkyLight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UDirectionalLightComponent* SunLight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UDirectionalLightComponent* MoonLight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UExponentialHeightFogComponent* ExponentialHeightFog;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UPostProcessComponent* Exposure;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UStaticMeshComponent* StarMap;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UStaticMeshComponent* SunSphere;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UStaticMeshComponent* MoonSphere;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	USceneCaptureComponent2D* OcclusionCapture;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UNiagaraComponent* WeatherFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator|Components")
	UStaticMeshComponent* SkySphere;



	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator")
	UMaterialInterface* SkySphereMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sky Creator")
	UMaterialInstanceDynamic* SkySphereMID;

	/**
	* Controls Time of Day by Editor.
	* Disable if using a separate controller to drive Time of Day.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "General", DisplayName = "Use Editor Time of Day")
	bool bUseEditorTimeOfDay = true;

	/** Time of Day in Editor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "General", DisplayName = "Editor Time of Day", meta = (UIMin = "0.0", UIMax = "24.0", EditCondition = "bUseEditorTimeOfDay"))
	float EditorTimeOfDay = 12.0f;

	/**
	* Controls Weather Settings by Editor.
	* Disable if using a separate controller to drive Weather Settings.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "General", DisplayName = "Use Editor Weather Settings")
	bool bUseEditorWeatherSettings = true;

	/** Whether to use Editor Weather Preset or Editor Weather Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "General", DisplayName = "Editor Weather Type", meta = (EditCondition = "bUseEditorWeatherSettings"))
	TEnumAsByte<ESkyCreatorEditorWeatherType> EditorWeatherType = ESkyCreatorEditorWeatherType::EditorWeather_WeatherPreset;

	/** Current Weather Preset in Editor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "General", DisplayName = "Editor Weather Preset", meta = (EditCondition = "EditorWeatherType == ESkyCreatorEditorWeatherType::EditorWeather_WeatherPreset && bUseEditorWeatherSettings"))
	USkyCreatorWeatherPreset* EditorWeatherPreset;

	/** Current Weather Settings in Editor allowing to direct variable control. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "General", DisplayName = "Editor Weather Settings", meta = (EditCondition = "EditorWeatherType == ESkyCreatorEditorWeatherType::EditorWeather_WeatherSettings && bUseEditorWeatherSettings"))
	FSkyCreatorWeatherSettings EditorWeatherSettings;





	UPROPERTY(BlueprintReadOnly, Category = "General", DisplayName = "Is Editor Tick Enabled")
	bool bIsEditorTickEnabled = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_UpdateTime, Category = "General", DisplayName = "Time of Day", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	float TimeOfDay = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_UpdateWeather, Category = "General", DisplayName = "Weather Settings", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	FSkyCreatorWeatherSettings WeatherSettings;

	/** Sky Creator Material Parameter Collection. Essential for a number of effects. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "General", DisplayName = "Sky Creator Parameter Collection")
	UMaterialParameterCollection* SkyCreatorMPC;

	/** Sky Sphere mesh radius in kilometers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "General", DisplayName = "Sky Sphere Radius", meta = (ClampMin = "100.0", ClampMax = "10000.0", UIMin = "100.0"))
	float SkySphereRadius = 1000.0f;

	/** Show or Hide debug variables across all sub-categories of settings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "General", DisplayName = "Show Debug Variables")
	bool bShowDebugVariables = false;



	/** Sun Position Type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position", DisplayName = "Sun Position Type")
	TEnumAsByte<ESkyCreatorSunPositionType> SunPositionType = ESkyCreatorSunPositionType::SunPositionType_Simple;

	/** Sun Position Data. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position", DisplayName = "Sun Position Data")
	FCelestialPositionData SunPositionData;

	/** Moon Position Type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position", DisplayName = "Moon Position Type")
	TEnumAsByte<ESkyCreatorMoonPositionType> MoonPositionType = ESkyCreatorMoonPositionType::MoonPositionType_Simple;

	/** Moon Position Data. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position", DisplayName = "Moon Position Data")
	FCelestialPositionData MoonPositionData;


	/** User-defined Sunrise Time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Sunrise Time", meta = (ClampMin = "0.0", ClampMax = "24.0", UIMin = "0.0", UIMax = "24.0", EditCondition = "SunPositionType == ESkyCreatorSunPositionType::SunPositionType_Simple"))
	float SunriseTime = 6.5f;

	/** User-defined Sunset Time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Sunset Time", meta = (ClampMin = "0.0", ClampMax = "24.0", UIMin = "0.0", UIMax = "24.0", EditCondition = "SunPositionType == ESkyCreatorSunPositionType::SunPositionType_Simple"))
	float SunsetTime = 19.5f;

	/** Sets "Sun Dawn Time" depending on "Sunrise Time" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Sun Dawn Offset Time", meta = (ClampMin = "0.0", ClampMax = "4.0", UIMin = "0.0", UIMax = "2.0"))
	float SunDawnOffsetTime = 1.5f;

	/** Sets "Sun Dusk Time" depending on "Sunset Time" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Sun Dusk Offset Time", meta = (ClampMin = "0.0", ClampMax = "4.0", UIMin = "0.0", UIMax = "2.0"))
	float SunDuskOffsetTime = 1.5f;

	/** Sun Dawn Time. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Sun Dawn Time")
	float SunDawnTime = 0.0f;

	/** Sun Dusk Time. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Sun Dusk Time")
	float SunDuskTime = 0.0f;

	/** Sun Elevation angle in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Sun Elevation", meta = (ClampMin = "0.0", ClampMax = "90.0", UIMin = "0.0", UIMax = "90.0"))
	float SunElevation = 55.0f;

	/** Sun Azimuth angle in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Sun Azimuth", meta = (ClampMin = "0.0", ClampMax = "360.0", UIMin = "0.0", UIMax = "360.0"))
	float SunAzimuth = 270.0f;

	/** Minimum Sun angle below horizon at Dawn or Dusk */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Sun Min Angle At Dawn & Dusk", meta = (ClampMin = "0.0", ClampMax = "10.0", UIMin = "0.0", UIMax = "10.0"))
	float SunMinAngleAtDawnDusk = 8.0f;

	/** Fade in/out time for Sun at Dawn or Dusk */
	UPROPERTY(BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Sun Fade In/Out Time", meta = (ClampMin = "0.05", ClampMax = "2.0", UIMin = "0.05", UIMax = "0.5"))
	float SunFadeInOutTime = 0.1f;


	/** User-defined Moonrise Time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Moonrise Time", meta = (ClampMin = "0.0", ClampMax = "24.0", UIMin = "0.0", UIMax = "24.0", EditCondition = "MoonPositionType == ESkyCreatorMoonPositionType::MoonPositionType_Simple"))
	float MoonriseTime = 18.0f;

	/** User-defined Moonset Time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Moonset Time", meta = (ClampMin = "0.0", ClampMax = "24.0", UIMin = "0.0", UIMax = "24.0", EditCondition = "MoonPositionType == ESkyCreatorMoonPositionType::MoonPositionType_Simple"))
	float MoonsetTime = 8.0f;

	/** Moon Elevation angle in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Moon Elevation", meta = (ClampMin = "0.0", ClampMax = "90.0", UIMin = "0.0", UIMax = "90.0"))
	float MoonElevation = 45.0f;

	/** Moon Azimuth angle in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Moon Azimuth", meta = (ClampMin = "0.0", ClampMax = "360.0", UIMin = "0.0", UIMax = "360.0"))
	float MoonAzimuth = 270.0f;

	/** Fade in/out time for Moon at Dawn or Dusk */
	UPROPERTY(BlueprintReadOnly, Category = "Sun & Moon Position|Simple Position", DisplayName = "Moon Fade In/Out Time", meta = (ClampMin = "0.0", ClampMax = "2.0", UIMin = "0.0", UIMax = "2.0"))
	float MoonFadeInOutTime = 0.1f;


	/** Latitude for calculating Real Sun & Moon positioning. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Real Position", DisplayName = "Latitude", meta = (UIMin = "-90.0", UIMax = "90.0", ClampMin = "-90.0", ClampMax = "90.0"))
	float Latitude = 51.509865f;

	/** Longitude for calculating Real Sun & Moon positioning. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Real Position", DisplayName = "Longitude", meta = (UIMin = "-90.0", UIMax = "90.0", ClampMin = "-90.0", ClampMax = "90.0"))
	float Longitude = -0.118092f;

	/** Time Zone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Real Position", DisplayName = "Time Zone", meta = (UIMin = "-12.0", UIMax = "12.0", ClampMin = "-12.0", ClampMax = "12.0"))
	float TimeZone = 0.0f;

	/** Enables Daylight Saving Time (DST). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Real Position", DisplayName = "Daylight Saving Time")
	bool bDaylightSavingTime = false;

	/** Year. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Real Position", DisplayName = "Year", meta = (UIMin = "1900.0", UIMax = "2100.0")) //, ClampMin = "1990.0", ClampMax = "2100.0", ))
	int32 Year = 2022;

	/** Month. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Real Position", DisplayName = "Month", meta = (UIMin = "1.0", UIMax = "12.0", ClampMin = "1.0", ClampMax = "12.0"))
	int32 Month = 5;

	/** Day. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Real Position", DisplayName = "Day", meta = (UIMin = "1.0", UIMax = "31.0", ClampMin = "1.0", ClampMax = "31.0"))
	int32 Day = 10;

	/** Calculated Date. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Real Position", DisplayName = "Date", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	FDateTime Date = NULL;


	/**
	* Enables Light Transition feature which optimizes performance and smoothly transitions between Sun Light & Moon Light.
	* Assumes that Sun Light is always the dominant light source and that both light sources are always affecting atmosphere.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Light Transition", DisplayName = "Light Transition")
	bool bLightTransition = true;

	/** Current Sun Surface Brightness. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Light Transition", DisplayName = "Sun Surface Brightness", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", EditCondition = "bShowDebugVariables", EditConditionHides))
	float SunSurfaceBrightness = 1.0f;

	/** Current Moon Surface Brightness. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Light Transition", DisplayName = "Moon Surface Brightness", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", EditCondition = "bShowDebugVariables", EditConditionHides))
	float MoonSurfaceBrightness = 1.0f;

	/** Current Sun Elevation. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Light Transition", DisplayName = "Sun Current Elevation", meta = (ClampMin = "-90.0", ClampMax = "90.0", UIMin = "-90.0", UIMax = "90.0"))
	float SunCurrentElevation = 0.0f;

	/**
	* The angle of the Sun to start the light transition.
	* From this angle to "Transition Middle Sun Angle" the surface lighting of the Sun linearly fades out.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Light Transition", DisplayName = "Transition Start Sun Angle", meta = (UIMin = "-18.0", UIMax = "18.0"))
	float TransitionStartSunAngle = -6.0f;

	/**
	* The angle to switch the transition.
	* At this angle the Shadow casting feature is switching between Sun & Moon as they're should not cast shadows simultaneously.
	* From this angle to "Transition End Sun Angle" the surface lighting of the Moon linearly fades in.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Light Transition", DisplayName = "Transition Middle Sun Angle", meta = (UIMin = "-18.0", UIMax = "18.0"))
	float TransitionMiddleSunAngle = 0.0f;

	/**
	* The angle to end the transition.
	* From this angle to "Transition Middle Sun Angle" the surface lighting of the Moon linearly fades in.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun & Moon Position|Light Transition", DisplayName = "Transition End Sun Angle", meta = (UIMin = "-18.0", UIMax = "18.0"))
	float TransitionEndSunAngle = 6.0f;



	/** Sky Atmosphere Mobility. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Atmosphere", DisplayName = "Sky Atmosphere Mobility")
	TEnumAsByte<EComponentMobility::Type> SkyAtmosphereMobility = EComponentMobility::Type::Movable;

	/**
	* - Planet Top at Absolute World Position places the top ground level of the atmosphere at the world origin 
	* coordinates (0,0,0) in the scene. The Sky Atmosphere is not movable when this option is selected.
	* - Planet Top at Component Transform places the top ground level of the atmosphere relative to the component's 
	* transform origin. Moving the transform of the Sky Atmosphere component, or one that it is a child of, 
	* moves the atmosphere within the level
	* - Planet Center at Component Transform places the atmosphere centered to the component's transform origin. 
	* Moving the transform of the Sky Atmosphere component, or one that it is a child of, moves the atmosphere within the level.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Atmosphere", DisplayName = "Transform Mode")
	ESkyAtmosphereTransformMode TransformMode = ESkyAtmosphereTransformMode::PlanetTopAtAbsoluteWorldOrigin;

	/** The planet radius (kilometers from the center to the ground level). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Atmosphere", DisplayName = "Planet Radius", meta = (ClampMin = "0.1", ClampMax = "10000.0", UIMin = "1.0", UIMax = "7000.0", SliderExponent = "5.0"))
	float PlanetRadius = 6360.0f;

	/** Atmosphere Height defines the height of the atmosphere above the planet's surface (in kilometers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Atmosphere", DisplayName = "Atmosphere Height", meta = (ClampMin = "0.1", ClampMax = "200.0", UIMin = "1.0", UIMax = "200.0", SliderExponent = "5.0"))
	float AtmosphereHeight = 60.0f;

	/**
	* Scale the atmosphere tracing sample count. Quality level scalability
	* The sample count is still clamped according to scalability setting to 'r.SkyAtmosphere.SampleCountMax' when 'r.SkyAtmosphere.FastSkyLUT' is 0.
	* The sample count is still clamped according to scalability setting to 'r.SkyAtmosphere.FastSkyLUT.SampleCountMax' when 'r.SkyAtmosphere.FastSkyLUT' is 1.
	* The sample count is still clamped for aerial perspective according to  'r.SkyAtmosphere.AerialPerspectiveLUT.SampleCountMaxPerSlice'.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Atmosphere", DisplayName = "Trace Sample Count Scale", meta = (ClampMin = "0.25", ClampMax = "8.0", UIMin = "0.25", UIMax = "8.0"))
	float TraceSampleCountScale = 4.0f;


	/** The altitude at which the cloud layer starts (kilometers above the ground). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds", DisplayName = "Bottom Altitude", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "20.0"))
	float LayerBottomAltitude = 1.5f;

	/** The altitude at which the cloud layer ends (kilometers above the ground). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds", DisplayName = "Max Height", meta = (ClampMin = "0.1", UIMin = "0.1", UIMax = "20.0"))
	float LayerHeight = 6.0f;

	/** The maximum distance of the volumetric surface before which we will accept to start tracing (in kilometers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds", DisplayName = "Tracing Start Max Distance", meta = (ClampMin = "1.0", UIMin = "100.0", UIMax = "500.0"))
	float TracingStartMaxDistance = 350.0f;

	/** The maximum distance that will be traced inside the cloud layer (in kilometers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds", DisplayName = "Tracing Max Distance", meta = (ClampMin = "0.1", UIMin = "1.0", UIMax = "500.0"))
	float TracingMaxDistance = 50.0f;

	/** Whether to apply atmosphere transmittance per sample, instead of using the light global transmittance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds", DisplayName = "Per Sample Atmospheric Light Transmittance")
	bool bPerSampleAtmosphericLightTransmittance = true;


	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds", DisplayName = "Volumetric Cloud Materials", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	FSkyCreatorVolumetricCloudMaterials VolumetricCloudMaterials;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds", DisplayName = "Current Volumetric Cloud Material", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UMaterialInterface* CurrentVolumetricCloudMaterial;

	UPROPERTY(VisibleAnywhere, Category = "Volumetric Clouds", DisplayName = "Volumetric Cloud MID", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UMaterialInstanceDynamic* VolumetricCloudMID;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds", DisplayName = "Current Shape Noise Scale", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	float CurrentShapeNoiseScale;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds", DisplayName = "Current Detail Noise Scale", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	float CurrentDetailNoiseScale;


	/**
	* Sample the shadowed lighting contribution from the ground onto the medium (single scattering).
	* This adds some costs to the tracing when enabled.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Quality", DisplayName = "Ground Contribution")
	bool bGroundContribution = false;

	/**
	* How many octave to use for the multiple-scattering approximation. 
	* This makes the shader more expensive so try to use only a single octave.
	* 0 means single scattering only.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Quality", DisplayName = "Multi Scattering Approximation Octave Count", meta = (ClampMin = "0.0", ClampMax = "2.0", UIMin = "0.0", UIMax = "2.0"))
	int32 MultiScatteringApproximationOctaveCount = 2;

	/**
	* Scale the tracing sample count in primary views. Quality level scalability CVARs affect the maximum range.
	* The sample count resolution is still clamped according to scalability setting to 'r.VolumetricCloud.ViewRaySampleCountMax'.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Quality", DisplayName = "View Sample Count Scale", meta = (ClampMin = "0.25", UIMin = "0.25", UIMax = "8.0"))
	float ViewSampleCountScale = 3.0f;

	/**
	 * Scale the tracing sample count in reflection views. Quality level scalability CVARs affect the maximum range.
	 * The sample count resolution is still clamped according to scalability setting to 'r.VolumetricCloud.ReflectionRaySampleMaxCount'.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Quality", DisplayName = "Reflection Sample Count Scale", meta = (ClampMin = "0.25", UIMin = "0.25", UIMax = "8.0"))
	float ReflectionSampleCountScale = 3.0f;

	/**
	 * Scale the shadow tracing sample count in primary views, only used with Advanced Output ray marched shadows. Quality level scalability CVARs affect the maximum range.
	 * The sample count resolution is still clamped according to scalability setting to 'r.VolumetricCloud.Shadow.ViewRaySampleMaxCount'.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Quality", DisplayName = "Shadow View Sample Count Scale", meta = (ClampMin = "0.25", UIMin = "0.25", UIMax = "8.0"))
	float ShadowViewSampleCountScale = 1.0f;

	/**
	* Scale the shadow tracing sample count in reflection views, only used with Advanced Output ray marched shadows. Quality level scalability CVARs affect the maximum range.
	* The sample count resolution is still clamped according to scalability setting to 'r.VolumetricCloud.Shadow.ReflectionRaySampleMaxCount'.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Quality", DisplayName = "Shadow Reflection Sample Count Scale", meta = (ClampMin = "0.25", UIMin = "0.25", UIMax = "8.0"))
	float ShadowReflectionSampleCountScale = 3.0f;

	/** The shadow tracing distance in kilometers, only used with Advanced Output ray marched shadows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Quality", DisplayName = "Shadow Tracing Distance", meta = (ClampMin = "0.01", UIMin = "0.1", UIMax = "50.0"))
	float ShadowTracingDistance = 10.0f;

	/** Low Cloud Map tileable texture scale in kilometers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Low Cloud Map", DisplayName = "Low Cloud Map Scale", meta = (ClampMin = "10.0", ClampMax = "200.0", UIMin = "1.0", UIMax = "200.0"))
	float LowCloudMapScale = 25.0f;

	/** Low Cloud Map tileable texture UV offset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Low Cloud Map", DisplayName = "Low Cloud Map Offset")
	FVector2D LowCloudMapOffset = FVector2D(0, 0);


	/** High Cloud Map tileable texture scale in kilometers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|High Cloud Map", DisplayName = "High Cloud Map Scale", meta = (ClampMin = "10.0", ClampMax = "200.0", UIMin = "1.0", UIMax = "200.0"))
	float HighCloudMapScale = 25.0f;

	/** High Cloud Map tileable texture UV offset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|High Cloud Map", DisplayName = "High Cloud Map Offset")
	FVector2D HighCloudMapOffset = FVector2D(0, 0);

	/** Hardness of fading High Cloud Map at horizon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|High Cloud Map", DisplayName = "High Cloud Horizon Fade Hardness", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float HighCloudHorizonFadeHardness = 0.5f;


	/** Automatic Cloud 3D Noise Scaling relative to "Low Cloud Map Scale". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Cloud Noise", DisplayName = "Auto Scale")
	bool bAutoScale = true;

	/** Tileable 3D Shape Noise Scale (in kilometers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Cloud Noise", DisplayName = "Shape Noise Scale", meta = (ClampMin = "0.1", ClampMax = "10.0", UIMin = "0.1", UIMax = "10.0", EditCondition = "!bAutoScale"))
	float ShapeNoiseScale = 2.0f;

	/** Tileable 3D Detail Noise Scale (in kilometers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volumetric Clouds|Cloud Noise", DisplayName = "Detail Noise Scale", meta = (ClampMin = "0.1", ClampMax = "10.0", UIMin = "0.1", UIMax = "10.0", EditCondition = "!bAutoScale"))
	float DetailNoiseScale = 0.5f;



	/** Sky Light Mobility. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Light", DisplayName = "Sky Light Mobility")
	TEnumAsByte<EComponentMobility::Type> SkyLightMobility = EComponentMobility::Type::Movable;

	/**
	* When enabled, the sky will be captured and convolved to achieve dynamic diffuse and specular environment lighting.
	* SkyAtmosphere, VolumetricCloud Components as well as sky domes with Sky materials are taken into account.
	* Should be enabled if using dynamic time of day.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Light", DisplayName = "Real Time Capture")
	bool bRealTimeCapture = true;

	/**
	 * Whether all distant lighting from the lower hemisphere should be set to LowerHemisphereColor.
	 * Enabling this is accurate when lighting a scene on a planet where the ground blocks the sky,
	 * However disabling it can be useful to approximate skylight bounce lighting (eg Movable light).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky Light", DisplayName = "Lower Hemisphere Is Solid Color")
	bool bLowerHemisphereIsSolidColor = false;



	/** Sun Light Mobility. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun Light", DisplayName = "Sun Light Mobility")
	TEnumAsByte<EComponentMobility::Type> SunLightMobility = EComponentMobility::Type::Movable;

	/** Whether to control Sun direction automatically by Sky Creator. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun Light", DisplayName = "Control Sun Direction")
	bool bControlSunDirection = true;

	/** Whether to use Color temperature for sun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun Light", DisplayName = "Use Temperature")
	bool bSunUseTemperature = false;

	/**
	 * Angle subtended by light source in degrees (also known as angular diameter).
	 * Defaults to 0.5357 which is the angle for our sun.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun Light", DisplayName = "Angular Diameter", meta = (ClampMin = "0.0", ClampMax = "60.0", UIMin = "0.0", UIMax = "20.0"))
	float SunAngularDiameter = 0.5357f;

	/** Whether to use constant Atmosphere Disk Color Scale for Sun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun Light", DisplayName = "Constant Atmosphere Disk Color Scale")
	bool bSunConstantAtmosphereDiskColorScale = false;

	/** A color multiplied with the sun disk luminance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun Light", DisplayName = "Atmosphere Disk Color Scale", meta = (EditCondition = "bSunConstantAtmosphereDiskColorScale"))
	FLinearColor SunAtmosphereDiskColorScale = FLinearColor(1, 1, 1, 1);

	/** Whether to apply atmosphere transmittance per pixel on opaque meshes, instead of using the light global transmittance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun Light", DisplayName = "Per Pixel Atmosphere Transmittance")
	bool bSunPerPixelAtmosphereTransmittance = false;





	/** Moon Light Mobility. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Moon Light Mobility")
	TEnumAsByte<EComponentMobility::Type> MoonLightMobility = EComponentMobility::Type::Movable;

	/** Whether to control Moon direction automatically by Sky Creator. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Control Moon Direction")
	bool bControlMoonDirection = true;

	/** Whether to use Color temperature for moon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Use Temperature")
	bool bMoonUseTemperature = false;

	/**
	* Angle subtended by light source in degrees (also known as angular diameter).
	* Defaults to 0.5357 which is the angle for our sun.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Angular Diameter", meta = (ClampMin = "0.0", ClampMax = "60.0", UIMin = "0.0", UIMax = "20.0"))
	float MoonAngularDiameter = 0.5357f;

	/** Whether to use constant Atmosphere Disk Color Scale for Moon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Constant Atmosphere Disk Color Scale")
	bool bMoonConstantAtmosphereDiskColorScale = false;

	/** A color multiplied with the moon disk luminance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Atmosphere Disk Color Scale", meta = (EditCondition = "bMoonConstantAtmosphereDiskColorScale"))
	FLinearColor MoonAtmosphereDiskColorScale = FLinearColor(0.25f, 0.236133, 0.159302, 1);

	/** Whether to apply atmosphere transmittance per pixel on opaque meshes, instead of using the light global transmittance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Per Pixel Atmosphere Transmittance")
	bool bMoonPerPixelAtmosphereTransmittance = false;

	/** Moon Disk Phase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Moon Phase", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float MoonPhase = 0.0f;

	/** Whether to scale Moon Light Intensity of the Moon Phase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Moon Phase Light Intensity Scale")
	bool bMoonPhaseLightIntensityScale = false;

	/** Minimum Moon Light Intensity scale of the Moon Phase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Moon Phase Light Intensity Min Scale", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0", EditCondition = "bMoonPhaseLightIntensityScale"))
	float MoonPhaseLightIntensityMinScale = 0.5f;

	/** Maximum Moon Light Intensity scale of the Moon Phase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Moon Phase Light Intensity Max Scale", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0", EditCondition = "bMoonPhaseLightIntensityScale"))
	float MoonPhaseLightIntensityMaxScale = 1.0f;

	/** Moon Disk Rotation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon Light", DisplayName = "Moon Rotation", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float MoonRotation = 0.0f;






	/** Exponential Height Fog Mobility. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exponential Height Fog", DisplayName = "Exponential Height Fog Mobility")
	TEnumAsByte<EComponentMobility::Type> ExponentialHeightFogMobility = EComponentMobility::Type::Movable;

	/** Whether to enable Exponential Height Fog. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exponential Height Fog", DisplayName = "Enable Exponential Height Fog")
	bool bEnableExponentialHeightFog = true;
	
	/** Whether to enable Volumetric fog. Scalability settings control the resolution of the fog simulation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exponential Height Fog", DisplayName = "Volumetric Fog", meta = (EditCondition = "bEnableExponentialHeightFog"))
	bool bVolumetricFog = false;

	/** Fog height offset, relative to the actor position Z. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exponential Height Fog", DisplayName = "Fog Height Offset", meta = (EditCondition = "bEnableExponentialHeightFog"))
	float FogHeightOffset = 0.0f;

	/** Second Fog height offset, relative to the actor position Z. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exponential Height Fog", DisplayName = "Second Fog Height Offset", meta = (EditCondition = "bEnableExponentialHeightFog"))
	float SecondFogHeightOffset = 0.0f;



	/** Star Map Texture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Star Map", DisplayName = "Star Map Texture")
	UTexture2D* StarMapTexture;

	/** Star Map Rotation Type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Star Map", DisplayName = "Rotation Type")
	TEnumAsByte<ESkyCreatorStarMapRotationType> StarMapRotationType = ESkyCreatorStarMapRotationType::StarMapRotationType_FollowMoon;

	/** Star Map Additional Rotation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Star Map", DisplayName = "Additional Rotation")
	FRotator StarMapAdditionalRotation = FRotator(40, 120, 0);



	/** Whether to enable realtime Occlusion Capture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Capture")
	bool bEnableOcclusionCapture = true;

	/** Occlusion Render Target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Render Target")
	UTextureRenderTarget2D* OcclusionRenderTarget;

	/** Occlusion Capture width. Half of this value is a radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Capture Width", meta = (ClampMin = "100.0", UIMin = "1000.0", UIMax = "20000.0"))
	float OcclusionCaptureWidth = 10000.0f;

	/** Occlusion Capture camera height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Capture Height", meta = (ClampMin = "100.0", UIMin = "1000.0", UIMax = "50000.0"))
	float OcclusionCaptureHeight = 10000.0f;

	/** Occlusion Capture realtime update. Expensive, so use with caution. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Capture Realtime Update")
	bool bOcclusionCaptureRealtimeUpdate = false;

	/** Fixed distance step to update Occlusion Capture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Capture Step Distance", meta = (EditCondition = "!bOcclusionCaptureRealtimeUpdate", ClampMin = "10.0", UIMin = "100.0", UIMax = "2000.0"))
	float OcclusionCaptureStepDistance = 500.0f;

	/**
	* Step Size of the Occlusion Capture. Also this will be the size of a single texel of the Occlusion Render Target in world units. 
	* This is done to avoid 'pixel bleeding'.
	*/
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Capture Step Size", meta = (EditCondition = "bShowDebugVariables", EditConditionHides, ClampMin = "1.0", UIMin = "1.0", UIMax = "100.0"))
	float OcclusionCaptureStepSize = 10.0f;

	/** Occlusion Bias works similarly as known 'Shadow Bias' technique in shadow mapping. Low values can cause occlusion artifacts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Bias", meta = (ClampMin = "0.0", UIMin = "0.1", UIMax = "10.0"))
	float OcclusionBias = 5.0f;

	/** Sample count of the Occlusion Blur. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Blur Samples", meta = (ClampMin = "1.0", ClampMax = "64.0", UIMin = "1.0", UIMax = "64.0"))
	int32 OcclusionBlurSamples = 32;

	/** Blurring distance of the Occlusion Blur. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Blur Distance", meta = (ClampMin = "0.0", UIMin = "1.0", UIMax = "100.0"))
	float OcclusionBlurDistance = 20.0f;

	/** Hardness of fading Occlusion radial mask. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Mask Fade Hardness", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float OcclusionMaskFadeHardness = 0.9f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Camera Location", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	FVector CameraLocation = FVector(0, 0, 0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Camera Location Snapped", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	FVector CameraLocationSnapped = FVector(0, 0, 0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Occlusion", DisplayName = "Occlusion Current Location", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	FVector OcclusionCurrentLocation = FVector(0, 0, 0);



	/** Precipitation spawn radius around the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Precipitation General", DisplayName = "Precipitation Spawn Radius")
	float PrecipitationSpawnRadius = 600.0f;

	/**
	* Whether to enable Distant Precipitation particles layer.
	* Increases overall amount of particles so can be turned off as an optimization step.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Precipitation General", DisplayName = "Enable Distant Precipitation")
	bool bEnableDistantPrecipitation = true;

	/** Distant Precipitation spawn radius around the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Precipitation General", DisplayName = "Distant Precipitation Spawn Radius", meta = (EditCondition = "bEnableDistantPrecipitation"))
	float DistantPrecipitationSpawnRadius = 2000.0f;

	/** Max distance at where precipitation particles will be alive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Precipitation General", DisplayName = "Precipitation Max View Distance")
	float PrecipitationMaxViewDistance = 4000.0f;

	/** Distance of vertical linetrace from particle spawn point to check against occlusion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Precipitation General", DisplayName = "Precipitation Vertical Check Distance")
	float PrecipitationVerticalCheckDistance = 10000.0f;

	/** Collision Channel for precipitation particles to check against. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Precipitation General", DisplayName = "Precipitation Collision Channel")
	TEnumAsByte<ECollisionChannel> PrecipitationCollisionChannel = ECollisionChannel::ECC_WorldStatic;

	/** Depth Fade distance for precipitation particles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Precipitation General", DisplayName = "Precipitation Depth Fade Distance")
	float PrecipitationDepthFadeDistance = 100.0f;

	/** Camera Fade distance for precipitation particles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Precipitation General", DisplayName = "Precipitation Camera Fade Distance")
	float PrecipitationCameraFadeDistance = 100.0f;

	/** Camera Fade Offset distance for precipitation particles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Precipitation General", DisplayName = "Precipitation Camera Fade Offset")
	float PrecipitationCameraFadeOffset = 50.0f;



	/**
	* Max number of rain particles to spawn per second. 
	* Value is multiplied by "Rain Amount" value in weather preset.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Rain", DisplayName = "Rain Spawn Rate Max", meta = (UIMin = "100.0", UIMax = "10000.0"))
	float RainSpawnRateMax = 4000.0f;

	/**
	* Max number of distant rain particles to spawn per second.
	* Value is multiplied by "Rain Amount" value in weather preset.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Rain", DisplayName = "Rain Distant Spawn Rate Max", meta = (UIMin = "100.0", UIMax = "10000.0", EditCondition = "bEnableDistantPrecipitation"))
	float RainDistantSpawnRateMax = 2000.0f;

	/** Scale Factor by distance for rain particles (for better visibility). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Rain", DisplayName = "Rain Distance Scale Factor")
	float RainDistanceScaleFactor = 2.0f;

	/**
	* Sets the amount of Camera Velocity Alignment effect.
	* Set 0 to turn it off.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Rain", DisplayName = "Rain Camera Velocity Alignment Scale", meta = (UIMin = "0.0", UIMax = "1.0"))
	float RainCameraVelocityAlignmentScale = 0.5f;

	/**
	* Index of Refraction for rain particles.
	* Set 1.0 for no refraction.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Rain", DisplayName = "Rain Index Of Refraction")
	float RainIndexOfRefraction = 1.33f;

	/**
	* Max number of rain splash particles to spawn per second.
	* Value is multiplied by "Rain Amount" value in weather preset.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Rain Splash", DisplayName = "Rain Splash Spawn Rate Max", meta = (UIMin = "100.0", UIMax = "10000.0"))
	float RainSplashSpawnRateMax = 2000.0f;


	/**
	* Max number of snow particles to spawn per second.
	* Value is multiplied by "Snow Amount" value in weather preset.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Snow", DisplayName = "Snow Spawn Rate Max", meta = (UIMin = "100.0", UIMax = "10000.0"))
	float SnowSpawnRateMax = 2000.0f;

	/**
	* Max number of distant snow particles to spawn per second.
	* Value is multiplied by "Snow Amount" value in weather preset.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Snow", DisplayName = "Snow Distant Spawn Rate Max", meta = (UIMin = "100.0", UIMax = "10000.0", EditCondition = "bEnableDistantPrecipitation"))
	float SnowDistantSpawnRateMax = 1000.0f;

	/** Scale Factor by distance for snow particles (for better visibility). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Snow", DisplayName = "Snow Distance Scale Factor")
	float SnowDistanceScaleFactor = 2.0f;

	/** Mask Hardness for snow particles. Controls how 'soft' they look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather FX|Snow", DisplayName = "Snow Mask Hardness")
	float SnowMaskHardness = 0.5f;



	/** Slope Angle for the Wetness effect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Wetness", DisplayName = "Wetness Slope Angle", meta = (ClampMin = "-1.0", ClampMax = "1.0", UIMin = "-1.0", UIMax = "1.0"))
	float WetnessSlopeAngle = 0.0f;

	/** Slope Smoothness for the Wetness effect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Wetness", DisplayName = "Wetness Slope Smoothness", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float WetnessSlopeSmoothness = 0.5f;


	/** Scale of the Puddles Mask in world units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Puddles", DisplayName = "Puddles Mask Scale", meta = (ClampMin = "1.0", UIMin = "100.0", UIMax = "10000.0"))
	float PuddlesMaskScale = 2000.0f;

	/** Roughness of the Puddles effect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Puddles", DisplayName = "Puddles Roughness", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float PuddlesRoughness = 0.02f;

	/** Slope Angle for the Puddles effect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Puddles", DisplayName = "Puddles Slope Angle", meta = (ClampMin = "-1.0", ClampMax = "1.0", UIMin = "-1.0", UIMax = "1.0"))
	float PuddlesSlopeAngle = 0.75f;

	/** Slope Smoothness for the Puddles effect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Puddles", DisplayName = "Puddles Slope Smoothness", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float PuddlesSlopeSmoothness = 0.5f;


	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", DisplayName = "Enable Rain Ripples Solver", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	bool bEnableRainRipplesSolver = true;

	/** Update Rate of the Rain Ripples Solver. Higher values increases simulation speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", DisplayName = "Rain Ripples Update Rate", meta = (ClampMin = "0.0", ClampMax = "120.0", UIMin = "30.0", UIMax = "120.0"))
	float RainRipplesUpdateRate = 60.0f;

	/** Scale of the Rain Ripples in world units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", DisplayName = "Rain Ripples Scale", meta = (ClampMin = "1.0", UIMin = "100.0", UIMax = "1000.0"))
	float RainRipplesScale = 200.0f;

	/** Max density of Rain Ripples when the amount equals "1". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", DisplayName = "Rain Ripples Max Density", meta = (ClampMin = "0.0", UIMin = "2.0", UIMax = "6.0"))
	float RainRipplesMaxDensity = 6.0f;

	/** Scale of the Wind Ripples in world units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", DisplayName = "Wind Ripples Scale", meta = (ClampMin = "1.0", UIMin = "100.0", UIMax = "1000.0"))
	float WindRipplesScale = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	float RainRipplesSolverTimeAccumulator = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	float RainRipplesSolverDelta = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	int32 RainRipplesSolverHeightState = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UMaterialInterface* RainRipplesPropagation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UMaterialInstanceDynamic* RainRipplesPropagationMID;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UMaterialInterface* RainRipplesForce;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UMaterialInterface* RainRipplesNormal;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UMaterialInstanceDynamic* RainRipplesNormalMID;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UTextureRenderTarget2D* RainRipplesPropagationFrame0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UTextureRenderTarget2D* RainRipplesPropagationFrame1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UTextureRenderTarget2D* RainRipplesPropagationFrame2;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Ripples", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	UTextureRenderTarget2D* RainRipplesNormalRT;


	/** Scale of the Snow Mask in world units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Snow", DisplayName = "Snow Mask Scale", meta = (ClampMin = "1.0", UIMin = "100.0", UIMax = "10000.0"))
	float SnowMaskScale = 500.0f;

	/** Scale of the Snow Material in world units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Snow", DisplayName = "Snow Scale", meta = (ClampMin = "1.0", UIMin = "100.0", UIMax = "4000.0"))
	float SnowScale = 500.0f;

	/** Roughness of the Snow Material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Snow", DisplayName = "Snow Roughness", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float SnowRoughness = 0.4f;

	/** Scale of the Snow Sparkles effect in world units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Snow", DisplayName = "Snow Sparkles Scale", meta = (ClampMin = "1.0", UIMin = "10.0", UIMax = "50.0"))
	float SnowSparklesScale = 25.0f;

	/** Roughness of the Snow Sparkles effect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Snow", DisplayName = "Snow Sparkles Roughness", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float SnowSparklesRoughness = 0.25f;

	/** Slope Angle for the Snow effect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Snow", DisplayName = "Snow Slope Angle", meta = (ClampMin = "-1.0", ClampMax = "1.0", UIMin = "-1.0", UIMax = "1.0"))
	float SnowSlopeAngle = 0.5f;

	/** Slope Smoothness for the Snow effect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather Material FX|Snow", DisplayName = "Snow Slope Smoothness", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float SnowSlopeSmoothness = 0.0f;



	/** Whether to enable Wind. Affects Volumetric Clouds and Weather FX particles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", DisplayName = "Enable Wind")
	bool bEnableWind = true;

	/**
	* If set to true, Cloud & Weather FX Wind is controlled by either static values or by separate controller.
	* If set to false, Cloud & Weather FX Wind will read values from Weather Presets.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", DisplayName = "Independent Wind Control")
	bool bIndependentWindControl = true;

	/** Editor Independent Wind Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind", DisplayName = "Editor Independent Wind Settings", meta = (ShowOnlyInnerProperties, EditCondition = "bIndependentWindControl"))
	FSkyCreatorWindSettings EditorIndependentWindSettings;

	/** Skew clouds towards Low Cloud Wind Direction. Affected by Low Cloud Wind Speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind|Volumetric Cloud", DisplayName = "Cloud Wind Skew Amount", meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "1.0"))
	float CloudWindSkewAmount = 0.25f;


	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind", DisplayName = "Low Cloud Wind Offset", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	FVector LowCloudWindOffset = FVector(0, 0, 0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind", DisplayName = "Low Cloud Wind Skew Direction", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	FVector LowCloudWindSkewDirection = FVector(0, 0, 0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind", DisplayName = "Low Cloud Wind Skew Force", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	float LowCloudWindSkewForce = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind", DisplayName = "High Cloud Wind Offset", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	FVector HighCloudWindOffset = FVector(0, 0, 0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind", DisplayName = "Cloud Noise Wind Offset", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	FVector CloudNoiseWindOffset = FVector(0, 0, 0);



	/** Whether to use built-in Exposure Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure", DisplayName = "Use Exposure Settings")
	bool bUseExposureSettings = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Exposure", DisplayName = "Extend Default Luminance Range", meta = (EditCondition = "bShowDebugVariables", EditConditionHides))
	bool bExtendDefaultLuminanceRange;

	/**
	* Priority of the Exposure component. It will override only Exposure settings from Post Process Volumes with lower priority,
	* unless additional Post Process settings modified on this component.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", meta = (EditCondition = "bUseExposureSettings", DisplayName = "Exposure Priority"))
	float ExposurePriority = 0.0f;

	/** Luminance computation method. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", meta = (EditCondition = "bUseExposureSettings", DisplayName = "Metering Mode"))
	TEnumAsByte<enum EAutoExposureMethod> ExposureMethod;

	/**
	* Exposure compensation based on the scene EV100.
	* Used to calibrate the final exposure differently depending on the average scene luminance.
	* 0: no adjustment, -1:2x darker, -2:4x darker, 1:2x brighter, 2:4x brighter, ...
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", meta = (EditCondition = "bUseExposureSettings", DisplayName = "Exposure Compensation Curve"))
	class UCurveFloat* ExposureBiasCurve = nullptr;

	/**
	* Exposure metering mask. Bright spots on the mask will have high influence on auto-exposure metering
	* and dark spots will have low influence.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", meta = (EditCondition = "bUseExposureSettings", DisplayName = "Exposure Metering Mask"))
	class UTexture* ExposureMeterMask = nullptr;

	/**
	* Auto-Exposure minimum adaptation. Eye Adaptation is disabled if Min = Max.
	* Auto-exposure is implemented by choosing an exposure value for which the average luminance generates a pixel brightness equal to the Constant Calibration value.
	* The Min/Max are expressed in pixel luminance (cd/m2).
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", meta = (ClampMin = "-10.0", UIMax = "20.0", EditCondition = "bUseExposureSettings && !bExtendDefaultLuminanceRange", DisplayName = "Min Brightness"))
	float ExposureMinBrightness = 0.02f;

	/**
	* Auto-Exposure maximum adaptation. Eye Adaptation is disabled if Min = Max.
	* Auto-exposure is implemented by choosing an exposure value for which the average luminance generates a pixel brightness equal to the Constant Calibration value.
	* The Min/Max are expressed in pixel luminance (cd/m2).
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", meta = (ClampMin = "-10.0", UIMax = "20.0", EditCondition = "bUseExposureSettings && !bExtendDefaultLuminanceRange", DisplayName = "Max Brightness"))
	float ExposureMaxBrightness = 20.0f;

	/**
	* Auto-Exposure minimum adaptation. Eye Adaptation is disabled if Min = Max.
	* Auto-exposure is implemented by choosing an exposure value for which the average luminance generates a pixel brightness equal to the Constant Calibration value.
	* The Min/Max are expressed in EV100 when using ExtendDefaultLuminanceRange (see project settings).
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", meta = (ClampMin = "-10.0", UIMax = "20.0", EditCondition = "bUseExposureSettings && bExtendDefaultLuminanceRange", DisplayName = "Min EV100"))
	float ExposureMinEV100 = -6.0f;

	/**
	* Auto-Exposure maximum adaptation. Eye Adaptation is disabled if Min = Max.
	* Auto-exposure is implemented by choosing an exposure value for which the average luminance generates a pixel brightness equal to the Constant Calibration value.
	* The Min/Max are expressed in EV100 when using ExtendDefaultLuminanceRange (see project settings).
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", meta = (ClampMin = "-10.0", UIMax = "20.0", EditCondition = "bUseExposureSettings && bExtendDefaultLuminanceRange", DisplayName = "Max EV100"))
	float ExposureMaxEV100 = 20.0f;

	/** In F-stops per second, should be >0 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", meta = (ClampMin = "0.02", UIMax = "20.0", EditCondition = "bUseExposureSettings", DisplayName = "Speed Up"))
	float ExposureSpeedUp = 4.0f;

	/** In F-stops per second, should be >0 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", meta = (ClampMin = "0.02", UIMax = "20.0", EditCondition = "bUseExposureSettings", DisplayName = "Speed Down"))
	float ExposureSpeedDown = 4.0f;

	/**
	* The eye adaptation will adapt to a value extracted from the luminance histogram of the scene color.
	* The value is defined as having x percent below this brightness. Higher values give bright spots on the screen more priority
	* but can lead to less stable results. Lower values give the medium and darker values more priority but might cause burn out of
	* bright spots.
	* >0, <100, good values are in the range 70 .. 80
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", AdvancedDisplay, meta = (ClampMin = "0.0", ClampMax = "100.0", EditCondition = "bUseExposureSettings", DisplayName = "Low Percent"))
	float ExposureLowPercent = 50.0f;

	/**
	* The eye adaptation will adapt to a value extracted from the luminance histogram of the scene color.
	* The value is defined as having x percent below this brightness. Higher values give bright spots on the screen more priority
	* but can lead to less stable results. Lower values give the medium and darker values more priority but might cause burn out of
	* bright spots.
	* >0, <100, good values are in the range 80 .. 95
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", AdvancedDisplay, meta = (ClampMin = "0.0", ClampMax = "100.0", EditCondition = "bUseExposureSettings", DisplayName = "High Percent"))
	float ExposureHighPercent = 90.0f;

	/** Histogram Min value. Expressed in Log2(Luminance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", AdvancedDisplay, meta = (UIMin = "-16", UIMax = "0.0", EditCondition = "bUseExposureSettings && !bExtendDefaultLuminanceRange", DisplayName = "Histogram Log Min"))
	float ExposureHistogramLogMin = -16.0f;

	/** Histogram Max value. Expressed in Log2(Luminance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", AdvancedDisplay, meta = (UIMin = "0.0", UIMax = "16.0", EditCondition = "bUseExposureSettings && !bExtendDefaultLuminanceRange", DisplayName = "Histogram Log Max"))
	float ExposureHistogramLogMax = 4.0f;

	/** Histogram Min value. Expressed in EV100 when using ExtendDefaultLuminanceRange (see project settings) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", AdvancedDisplay, meta = (UIMin = "-16", UIMax = "0.0", EditCondition = "bUseExposureSettings && bExtendDefaultLuminanceRange", DisplayName = "Histogram Min EV100"))
	float ExposureHistogramMinEV100 = -12.0f;

	/** Histogram Max value. Expressed in EV100 when using ExtendDefaultLuminanceRange (see project settings) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", AdvancedDisplay, meta = (UIMin = "0.0", UIMax = "16.0", EditCondition = "bUseExposureSettings && bExtendDefaultLuminanceRange", DisplayName = "Histogram Max EV100"))
	float ExposureHistogramMaxEV100 = 20.0f;




	UFUNCTION(Category = "Sky Creator")
	void CreateVolumetricCloudMID();

	UFUNCTION(Category = "Sky Creator")
	void CreateAndAssignMID(UMaterialInterface* InMaterial, UMaterialInstanceDynamic* &InMID);

	UFUNCTION(Category = "Sky Creator|Weather")
	FRotator GetSunPosition(float Time);

	UFUNCTION(Category = "Sky Creator|Weather")
	FRotator GetMoonPosition(float Time);

	UFUNCTION(Category = "Sky Creator|Weather")
	FRotator GetStarMapRotation(float Time);


	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetSkyAtmosphereSettings(FSkyCreatorSkyAtmosphereSettings InSkyAtmosphereSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetVolumetricCloudSettings(FSkyCreatorVolumetricCloudSettings InVolumetricCloudSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetSkyLightSettings(FSkyCreatorSkyLightSettings InSkyLightSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetSunLightSettings(FSkyCreatorSunLightSettings InSunLightSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetMoonLightSettings(FSkyCreatorMoonLightSettings InMoonLightSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetExponentialHeightFogSettings(FSkyCreatorExponentialHeightFogSettings InExponentialHeightFogSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetStarMapSettings(FSkyCreatorStarMapSettings InStarMapSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetWeatherFXSettings(FSkyCreatorWeatherFXSettings InWeatherFXSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetWeatherMaterialFXSettings(FSkyCreatorWeatherMaterialFXSettings InWeatherMaterialFXSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetWindSettings(FSkyCreatorWindSettings InWindSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetWindIndependentSettings(FSkyCreatorWindSettings InWindSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetExposureSettings(FSkyCreatorExposureSettings InExposureSettings);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void SetWeatherSettings(FSkyCreatorWeatherSettings InWeatherSettings);


	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpSkyAtmosphereSettings(FSkyCreatorSkyAtmosphereSettings InSkyAtmosphereSettingsA, FSkyCreatorSkyAtmosphereSettings InSkyAtmosphereSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpVolumetricCloudSettings(FSkyCreatorVolumetricCloudSettings InVolumetricCloudSettingsA, FSkyCreatorVolumetricCloudSettings InVolumetricCloudSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpSkyLightSettings(FSkyCreatorSkyLightSettings InSkyLightSettingsA, FSkyCreatorSkyLightSettings InSkyLightSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpSunLightSettings(FSkyCreatorSunLightSettings InSunLightSettingsA, FSkyCreatorSunLightSettings InSunLightSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpMoonLightSettings(FSkyCreatorMoonLightSettings InMoonLightSettingsA, FSkyCreatorMoonLightSettings InMoonLightSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpExponentialHeightFogSettings(FSkyCreatorExponentialHeightFogSettings InExponentialHeightFogSettingsA, FSkyCreatorExponentialHeightFogSettings InExponentialHeightFogSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpStarMapSettings(FSkyCreatorStarMapSettings InStarMapSettingsA, FSkyCreatorStarMapSettings InStarMapSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpWeatherFXSettings(FSkyCreatorWeatherFXSettings InWeatherFXSettingsA, FSkyCreatorWeatherFXSettings InWeatherFXSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpWeatherMaterialFXSettings(FSkyCreatorWeatherMaterialFXSettings InWeatherMaterialFXSettingsA, FSkyCreatorWeatherMaterialFXSettings InWeatherMaterialFXSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpWindSettings(FSkyCreatorWindSettings InWindSettingsA, FSkyCreatorWindSettings InWindSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpWindIndependentSettings(FSkyCreatorWindSettings InWindSettingsA, FSkyCreatorWindSettings InWindSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpExposureSettings(FSkyCreatorExposureSettings InExposureSettingsA, FSkyCreatorExposureSettings InExposureSettingsB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpWeatherSettings(FSkyCreatorWeatherSettings InWeatherSettingsA, FSkyCreatorWeatherSettings InWeatherSettingsB, float Alpha);


	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpWetnessAmount(float WetnessAmountA, float WetnessAmountB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpPuddlesAmount(float PuddlesAmountA, float PuddlesAmountB, float Alpha);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Weather")
	void LerpSnowAmount(float SnowAmountA, float SnowAmountB, float Alpha);


	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorSkyAtmosphereSettings GetSkyAtmosphereSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorVolumetricCloudSettings GetVolumetricCloudSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorSkyLightSettings GetSkyLightSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorSunLightSettings GetSunLightSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorMoonLightSettings GetMoonLightSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorExponentialHeightFogSettings GetExponentialHeightFogSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorStarMapSettings GetStarMapSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorWeatherFXSettings GetWeatherFXSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorWeatherMaterialFXSettings GetWeatherMaterialFXSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorWindSettings GetWindSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorExposureSettings GetExposureSettings();

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Weather")
	FSkyCreatorWeatherSettings GetWeatherSettings();


	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Time")
	void SetTime(float InTime);

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Time")
	float GetTime();

	UFUNCTION(BlueprintCallable, Category = "Sky Creator|Moon")
	void SetMoonPhase(float InMoonPhase);

	UFUNCTION(BlueprintPure, Category = "Sky Creator|Moon")
	float GetMoonPhase();

	UFUNCTION(BlueprintCallable, Category = "Sky Creator")
	void SetSunMoonPosition(float InTime);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator")
	void UpdateSunMoonIntensity(float InTime);

	UFUNCTION(BlueprintCallable, Category = "Sky Creator")
	void RealtimeTimeOfDay(float DeltaSeconds, float DayCycleDuration);

	UFUNCTION(Category = "Sky Creator")
	void RealtimeVolumetricCloudWind(float DeltaTime);

	UFUNCTION(Category = "Sky Creator")
	void RipplesSolverPropagation(float DeltaTime);

	UFUNCTION(Category = "Sky Creator")
	void RipplesSolverClearRT();

	UFUNCTION(Category = "Sky Creator")
	void CheckOcclusion();

	UFUNCTION(Category = "Sky Creator")
	void CaptureOcclusion(FVector CaptureLocation);

	UFUNCTION(Category = "Sky Creator")
	UTextureRenderTarget2D* RipplesSolverGetFrame(int32 Index);

	UFUNCTION(Category = "Sky Creator")
	UTextureRenderTarget2D* RipplesSolverGetLastFrame(int32 Index, int32 NumFramesOld);

private:

	UFUNCTION(BlueprintCallable, Category = "Sky Creator")
	void RerunConstructionScript();

	UFUNCTION(BlueprintCallable, Category = "Sky Creator")
	void SetComponentsSettings();

	UFUNCTION(BlueprintCallable, Category = "Sky Creator")
	void SetWeatherMaterialFXStaticSettings();

	UFUNCTION(BlueprintCallable, Category = "Sky Creator")
	void UpdateSettings();

	UFUNCTION(Category = "Sky Creator|Time")
	void OnRep_UpdateTime();

	UFUNCTION(Category = "Sky Creator|Weather")
	void OnRep_UpdateWeather();

};
