// Copyright 2022 Dmitry Karpukhin. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "SkyCreatorWeatherSettings.generated.h"

USTRUCT(BlueprintType)
struct FSkyCreatorSkyAtmosphereSettings
{
	GENERATED_BODY()

	/** Rayleigh scattering coefficient scale.*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Rayleigh", DisplayName = "Rayleigh Scattering Scale", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "2.0", SliderExponent = 4.0))
	float RayleighScatteringScale = 0.04f;

	/** The Rayleigh scattering coefficients resulting from molecules in the air at an altitude of 0 kilometer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Rayleigh", DisplayName = "Rayleigh Scattering", meta = (HideAlphaChannel))
	FLinearColor RayleighScattering = FLinearColor(0.144f, 0.387208f, 1.000000f);

	/** The altitude in kilometer at which Rayleigh scattering effect is reduced to 40%.*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Rayleigh", DisplayName = "Rayleigh Exponential Distribution", meta = (ClampMin = "0.001", UIMin = "0.01", UIMax = "20.0", SliderExponent = 5.0))
	float RayleighExponentialDistribution = 8.0f;


	/** Mie scattering coefficient scale.*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Mie", DisplayName = "Mie Scattering Scale", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "5.0", SliderExponent = 4.0))
	float MieScatteringScale = 0.004f;

	/** 
	* The Mie scattering coefficients resulting from particles in the air at an altitude of 0 kilometer. 
	* As it becomes higher, light will be scattered more. 
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Mie", DisplayName = "Mie Scattering", meta = (HideAlphaChannel))
	FLinearColor MieScattering = FLinearColor(1, 1, 1);

	/** Mie absorption coefficient scale.*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Mie", DisplayName = "Mie Absorption Scale", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "5.0", SliderExponent = 4.0))
	float MieAbsorptionScale = 0.008f;

	/** 
	* The Mie absorption coefficients resulting from particles in the air at an altitude of 0 kilometer. 
	* As it becomes higher, light will be absorbed more. 
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Mie", DisplayName = "Mie Absorption", meta = (HideAlphaChannel))
	FLinearColor MieAbsorption = FLinearColor(1, 1, 1);

	/** 
	* A value of 0 mean light is uniformly scattered. 
	* A value closer to 1 means lights will scatter more forward, resulting in halos around light sources. 
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Mie", DisplayName = "Mie Anisotropy", meta = (ClampMin = "0.0", ClampMax = "0.999", UIMin = "0.0", UIMax = "0.999"))
	float MieAnisotropy = 0.8f;

	/** The altitude in kilometer at which Mie effects are reduced to 40%.*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Mie", DisplayName = "Mie Exponential Distribution", meta = (ClampMin = "0.01", UIMin = "0.01", UIMax = "10.0", SliderExponent = 5.0))
	float MieExponentialDistribution = 1.2f;


	/**
	* Absorption coefficients for another atmosphere layer.
	* Density increase from 0 to 1 between 10 to 25km and decreases from 1 to 0 between 25 to 40km.
	* This approximates ozone molecules distribution in the Earth atmosphere.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Absorption", DisplayName = "Absorption Scale", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "0.2", SliderExponent = 3.0))
	float AbsorptionScale = 0.002f;

	/**
	* Absorption coefficients for another atmosphere layer.
	* Density increase from 0 to 1 between 10 to 25km and decreases from 1 to 0 between 25 to 40km.
	* The default values represents ozone molecules absorption in the Earth atmosphere.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Absorption", DisplayName = "Absorption", meta = (HideAlphaChannel))
	FLinearColor Absorption = FLinearColor(1.0f, 0.782712f, 0.130848f);


	/** Scales the luminance of pixels representing the sky, i.e. not belonging to any surface. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Art Direction", DisplayName = "Sky Luminance Factor", meta = (HideAlphaChannel))
	FLinearColor SkyLuminanceFactor = FLinearColor(1, 1, 1);

	/**
	* Scale the sky and atmosphere lights contribution to the height fog when
	* SupportSkyAtmosphereAffectsHeightFog project setting is true.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere|Art Direction", DisplayName = "Height Fog Contribution", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float HeightFogContribution = 0.5f;
};
	/** Description. */
USTRUCT(BlueprintType)
struct FSkyCreatorVolumetricCloudSettings
{
	GENERATED_BODY()

	/** Coverage level of Low Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Low Cloud Layer", DisplayName = "Low Cloud Coverage", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float LowCloudCoverage = 0.5f;

	/** Density level of Low Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Low Cloud Layer", DisplayName = "Low Cloud Density", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float LowCloudDensity = 5.0f;

	/** Altitude of Low Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Low Cloud Layer", DisplayName = "Low Cloud Altitude", meta = (ClampMin = "0.0", ClampMax = "0.05", UIMin = "0.0", UIMax = "0.05"))
	float LowCloudAltitude = 0.01f;

	/** Height of Low Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Low Cloud Layer", DisplayName = "Low Cloud Height", meta = (ClampMin = "0.0", ClampMax = "0.9", UIMin = "0.0", UIMax = "0.9"))
	float LowCloudHeight = 0.2f;

	/** Height Variation of Low Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Low Cloud Layer", DisplayName = "Low Cloud Height Variation", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float LowCloudHeightVariation = 0.5f;

	/** Coverage level of Low Cloud Secondary layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Low Cloud Layer", DisplayName = "Low Cloud Secondary Coverage", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float LowCloudSecondaryCoverage = 0.5f;

	/** Altitude of Low Cloud Secondary layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Low Cloud Layer", DisplayName = "Low Cloud Secondary Altitude", meta = (ClampMin = "0.0", ClampMax = "0.05", UIMin = "0.0", UIMax = "0.05"))
	float LowCloudSecondaryAltitude = 0.015f;

	/** Height of Low Cloud Secondary layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Low Cloud Layer", DisplayName = "Low Cloud Secondary Height", meta = (ClampMin = "0.0", ClampMax = "0.05", UIMin = "0.0", UIMax = "0.05"))
	float LowCloudSecondaryHeight = 0.04f;


	/** Coverage level of High Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|High Cloud Layer", DisplayName = "High Cloud Coverage", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float HighCloudCoverage = 0.5f;

	/** Density level of High Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|High Cloud Layer", DisplayName = "High Cloud Density", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float HighCloudDensity = 1.0f;

	/** Height of High Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|High Cloud Layer", DisplayName = "High Cloud Height", meta = (ClampMin = "0.0", ClampMax = "0.02", UIMin = "0.0", UIMax = "0.02"))
	float HighCloudHeight = 0.01f;

	/** Amount of 'Type A' clouds in High Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|High Cloud Layer", DisplayName = "High Cloud Amount Type A", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float HighCloudAmountTypeA = 1.0f;

	/** Amount of 'Type B' clouds in High Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|High Cloud Layer", DisplayName = "High Cloud Amount Type B", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float HighCloudAmountTypeB = 0.0f;

	/** Amount of 'Type C' clouds in High Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|High Cloud Layer", DisplayName = "High Cloud Amount Type C", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float HighCloudAmountTypeC = 0.0f;


	/** Albedo color of Volumetric Clouds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Lighting", DisplayName = "Albedo")
	FLinearColor Albedo = FLinearColor(1, 1, 1);

	/** Albedo color of the bottom of Low Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Lighting", DisplayName = "Albedo Bottom")
	FLinearColor AlbedoBottom = FLinearColor(0, 0, 0);

	/** Darkening amount of the bottom of Low Cloud layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Lighting", DisplayName = "Bottom Darkening", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float BottomDarkening = 0.25f;

	/** Emissive color of Volumetric Clouds. Better to keep this value low. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Lighting", DisplayName = "Night Emissive")
	FLinearColor NightEmissive = FLinearColor(0.010725f, 0.015880f, 0.025000f);

	/** Phase function describing how much forward (G < 0) of backward (G > 0) light scatter around. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Lighting", DisplayName = "Phase G", meta = (ClampMin = "-1.0", ClampMax = "1.0", UIMin = "-1.0", UIMax = "1.0"))
	float PhaseG = 0.5f;

	/** Second phase function describing how much forward (G < 0) of backward (G > 0) light scatter around. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Lighting", DisplayName = "Phase G2", meta = (ClampMin = "-1.0", ClampMax = "1.0", UIMin = "-1.0", UIMax = "1.0"))
	float PhaseG2 = -0.5f;

	/** Lerp factor when blending the two phase functions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Lighting", DisplayName = "Phase Blend", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float PhaseBlend = 0.2f;

	/**
	* Multi-scattering approximation: represents how much contribution 
	* each successive octave will add. Evaluatead per pixel.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Lighting", DisplayName = "Multi Scattering Contribution", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float MultiScatteringContribution = 0.5f;

	/**
	* Multi-scattering approximation: represents how much occlussion
	* will be reduced for each successive octave. Evaluatead per pixel.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Lighting", DisplayName = "Multi Scattering Occlusion", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float MultiScatteringOcclusion = 0.1f;

	/**
	* Multi-scattering approximation: represents how much the phase 
	* will become isotropic for each successive octave. Evaluatead per pixel.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Lighting", DisplayName = "Multi Scattering Eccentricity", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float MultiScatteringEccentricity = 1.0f;


	/** Erosion amount of 'Shape' 3D Noise. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Noise", DisplayName = "Shape Noise Erosion", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float ShapeNoiseErosion = 0.25f;

	/** Erosion amount of 'Detail' 3D Noise. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud|Cloud Noise", DisplayName = "Detail Noise Erosion", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float DetailNoiseErosion = 0.25f;
};

USTRUCT(BlueprintType)
struct FSkyCreatorSkyLightSettings
{
	GENERATED_BODY()

	/** Total energy that the light emits. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Light", DisplayName = "Intensity", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float Intensity = 1.0f;

	/**
	* Filter color of the light. 
	* Note that this can change the light's effective intensity.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Light", DisplayName = "Light Color")
	FLinearColor LightColor = FLinearColor(1, 1, 1);

	/** Lower Hemisphere Color. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Light", DisplayName = "Lower Hemisphere Color")
	FLinearColor LowerHemisphereColor = FLinearColor(0.0012, 0.0014, 0.002, 1);
};

USTRUCT(BlueprintType)
struct FSkyCreatorSunLightSettings
{
	GENERATED_BODY()

	/** Maximum illumination from the light in lux. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sun Light", DisplayName = "Intensity", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float Intensity = 40.0f;

	/**
	* Filter color of the light.
	* Note that this can change the light's effective intensity.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sun Light", DisplayName = "Light Color")
	FLinearColor LightColor = FLinearColor(1, 1, 1);

	/**
	* Color temperature in Kelvin of the blackbody illuminant.
	* White (D65) is 6500K.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sun Light", DisplayName = "Temperature", meta = (ClampMin = "1700.0", ClampMax = "12000.0", UIMin = "1700.0", UIMax = "12000.0"))
	float Temperature = 5500.0f;

	/**
	* Intensity of the volumetric scattering from sun.
	* This scales Intensity and Light Color.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sun Light", DisplayName = "Volumetric Scattering Intensity", meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0"))
	float VolumetricScatteringIntensity = 1.0f;

	/** A color multiplied with the sun disk luminance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sun Light|Atmosphere And Cloud", DisplayName = "Atmosphere Disk Color Scale")
	FLinearColor AtmosphereDiskColorScale = FLinearColor(1, 1, 1);

	/** Scales the lights contribution when scattered in cloud participating media. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sun Light|Atmosphere And Cloud", DisplayName = "Cloud Scattered Luminance Scale")
	FLinearColor CloudScatteredLuminanceScale = FLinearColor(1, 1, 1);

	/** The overall strength of the cloud shadow, higher value will block more light. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sun Light|Atmosphere And Cloud", DisplayName = "Cloud Shadow Strength", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float CloudShadowStrength = 1.0f;

	/** The strength of the shadow on atmosphere. Disabled when 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sun Light|Atmosphere And Cloud", DisplayName = "Cloud Shadow on Atmosphere Strength", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float CloudShadowOnAtmosphereStrength = 1.0f;

	/** The strength of the shadow on opaque and transparent meshes. Disabled when 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sun Light|Atmosphere And Cloud", DisplayName = "Cloud Shadow on Surface Strength", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float CloudShadowOnSurfaceStrength = 0.9f;
};

USTRUCT(BlueprintType)
struct FSkyCreatorMoonLightSettings
{
	GENERATED_BODY()

	/** Maximum illumination from the light in lux. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moon Light", DisplayName = "Intensity", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float Intensity = 0.02f;

	/**
	* Filter color of the light.
	* Note that this can change the light's effective intensity.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moon Light", DisplayName = "Light Color")
	FLinearColor LightColor = FLinearColor(1, 1, 1);

	/**
	* Color temperature in Kelvin of the blackbody illuminant.
	* White (D65) is 6500K.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moon Light", DisplayName = "Temperature", meta = (ClampMin = "1700.0", ClampMax = "12000.0", UIMin = "1700.0", UIMax = "12000.0"))
	float Temperature = 8500.0f;

	/**
	* Intensity of the volumetric scattering from moon.
	* This scales Intensity and Light Color.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moon Light", DisplayName = "Volumetric Scattering Intensity", meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0"))
	float VolumetricScatteringIntensity = 1.0f;

	/** A color multiplied with the sun disk luminance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moon Light|Atmosphere And Cloud", DisplayName = "Atmosphere Disk Color Scale")
	FLinearColor AtmosphereDiskColorScale = FLinearColor(0.25f, 0.236133, 0.159302);

	/** Scales the lights contribution when scattered in cloud participating media. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moon Light|Atmosphere And Cloud", DisplayName = "Cloud Scattered Luminance Scale")
	FLinearColor CloudScatteredLuminanceScale = FLinearColor(1, 1, 1);

	/** The overall strength of the cloud shadow, higher value will block more light. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moon Light|Atmosphere And Cloud", DisplayName = "Cloud Shadow Strength", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float CloudShadowStrength = 1.0f;

	/** The strength of the shadow on atmosphere. Disabled when 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moon Light|Atmosphere And Cloud", DisplayName = "Cloud Shadow on Atmosphere Strength", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float CloudShadowOnAtmosphereStrength = 1.0f;

	/** The strength of the shadow on opaque and transparent meshes. Disabled when 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moon Light|Atmosphere And Cloud", DisplayName = "Cloud Shadow on Surface Strength", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float CloudShadowOnSurfaceStrength = 0.25f;
};

USTRUCT(BlueprintType)
struct FSkyCreatorExponentialHeightFogSettings
{
	GENERATED_BODY()

	/** Global density factor of fog. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Fog", DisplayName = "Fog Density", meta = (ClampMin = "0.001", ClampMax = "2.0", UIMin = "0.001", UIMax = "10.0"))
	float FogDensity = 0.02f;

	/**
	* Height density factor, controls how the density increases as height decreases.
	* Smaller values make the visible transition larger.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Fog", DisplayName = "Fog Height Falloff", meta = (ClampMin = "0.001", ClampMax = "2.0", UIMin = "0.0", UIMax = "2.0"))
	float FogHeightFalloff = 0.2f;

	/** Fog Inscattering Color. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Fog", DisplayName = "Fog Inscattering Color")
	FLinearColor FogInscatteringColor = FLinearColor(0.001113, 0.001528, 0.002);

	/** Distance from the camera that the fog will start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Fog", DisplayName = "Fog Start Distance", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "5000.0"))
	float FogStartDistance = 0.0f;


	/** Global density factor of secondary fog. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Second Fog", DisplayName = "Second Fog Density", meta = (ClampMin = "0.001", ClampMax = "2.0", UIMin = "0.001", UIMax = "10.0"))
	float SecondFogDensity = 0.0f;

	/**
	* Height density factor, controls how the density increases as height decreases.
	* Smaller values make the visible transition larger.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Second Fog", DisplayName = "Second Fog Height Falloff", meta = (ClampMin = "0.001", ClampMax = "2.0", UIMin = "0.0", UIMax = "2.0"))
	float SecondFogHeightFalloff = 0.2f;


	/**
	* Controls the size of the directional inscattering cone, which is used to approximate inscattering from a directional light.
	* Note: there must be a directional light with bUsedAsAtmosphereSunLight enabled for DirectionalInscattering to be used.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Directional Inscattering", DisplayName = "Directional Inscattering Exponent", meta = (ClampMin = "2.0", ClampMax = "64.0", UIMin = "2.0", UIMax = "64.0"))
	float DirectionalInscatteringExponent = 4.0f;

	/**
	* Controls the start distance from the viewer of the directional inscattering, which is used to approximate inscattering from a directional light.
	* Note: there must be a directional light with bUsedAsAtmosphereSunLight enabled for DirectionalInscattering to be used.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Directional Inscattering", DisplayName = "Directional Inscattering Start Distance", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float DirectionalInscatteringStartDistance = 1000.0f;

	/**
	* Controls the color of the directional inscattering, which is used to approximate inscattering from a directional light.
	* Note: there must be a directional light with bUsedAsAtmosphereSunLight enabled for DirectionalInscattering to be used.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Directional Inscattering", DisplayName = "Directional Inscattering Color")
	FLinearColor DirectionalInscatteringColor = FLinearColor(0, 0, 0);

	/**
	* Controls the scattering phase function - how much incoming light scatters in various directions.
	* A distribution value of 0 scatters equally in all directions, while .9 scatters predominantly in the light direction.
	* In order to have visible volumetric fog light shafts from the side, the distribution will need to be closer to 0.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Volumetric Fog", DisplayName = "Volumetric Fog Scattering Distribution", meta = (ClampMin = "-0.9", ClampMax = "0.9", UIMin = "-0.9", UIMax = "0.9"))
	float VolumetricFogScatteringDistribution = 0.2f;

	/**
	* The height fog particle reflectiveness used by volumetric fog.
	* Water particles in air have an albedo near white, while dust has slightly darker value.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Volumetric Fog", DisplayName = "Volumetric Fog Albedo")
	FLinearColor VolumetricFogAlbedo = FLinearColor(1, 1, 1);

	/**
	* Light emitted by height fog.  This is a density so more light is emitted the further you are looking through the fog.
	* In most cases skylight is a better choice, however right now volumetric fog does not support precomputed lighting,
	* So stationary skylights are unshadowed and static skylights don't affect volumetric fog at all.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Volumetric Fog", DisplayName = "Volumetric Fog Emissive")
	FLinearColor VolumetricFogEmissive = FLinearColor(0, 0, 0);

	/**
	* Scales the height fog particle extinction amount used by volumetric fog.
	* Values larger than 1 cause fog particles everywhere absorb more light.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog|Volumetric Fog", DisplayName = "Volumetric Fog Extinction Scale", meta = (ClampMin = "0.1", ClampMax = "100.0", UIMin = "0.1", UIMax = "10.0"))
	float VolumetricFogExtinctionScale = 1.0f;
};

USTRUCT(BlueprintType)
struct FSkyCreatorStarMapSettings
{
	GENERATED_BODY()

	/** Overall brightness of the Star Map. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Map", DisplayName = "Star Map Brightness", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "10.0"))
	float StarMapBrightness = 1.0f;

	/** Overall color tint of the Star Map. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Map", DisplayName = "Star Map Color Tint")
	FLinearColor StarMapColorTint = FLinearColor(1, 1, 1);

	/** Intensity of twinkling stars. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Map", DisplayName = "Star Map Twinkle Intensity", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float StarMapTwinkleIntensity = 1.0f;

	/** Saturation of twinkling stars. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Map", DisplayName = "Star Map Twinkle Saturation", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float StarMapTwinkleSaturation = 0.25f;

	/** Twinkle speed of stars. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Map", DisplayName = "Star Map Twinkle Speed", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float StarMapTwinkleSpeed = 1.0f;

	/**
	* Indicates how strong the star map can be faded into horizon.
	* Lower values cause more stars appear at horizon.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Map", DisplayName = "Star Map Horizon Threshold", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "16.0"))
	float StarMapHorizonThreshold = 8.0f;

	/**
	* Indicates how strong the star map can be faded into atmosphere.
	* Lower values cause more stars appear at brighter points in atmosphere, e.g. at daytime.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Map", DisplayName = "Star Map Atmosphere Threshold", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "16.0"))
	float StarMapAtmosphereThreshold = 4.0f;

	/** Color tint of the horizon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Map", DisplayName = "Night Horizon Color")
	FLinearColor NightHorizonColor = FLinearColor(0.039463f, 0.050910f, 0.072917f); // (R = 0.039463, G = 0.050910, B = 0.072917, A = 1.000000)

	/** Color tint of the zenith. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Map", DisplayName = "Night Zenith Color")
	FLinearColor NightZenithColor = FLinearColor(0.003460f, 0.005858f, 0.01f); //(R=0.003460,G=0.005858,B=0.010000,A=1.000000)
};

USTRUCT(BlueprintType)
struct FSkyCreatorWeatherFXSettings
{
	GENERATED_BODY()

	/** Rain Precipitation Amount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain", DisplayName = "Rain Amount", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float RainAmount = 0.0f;

	/** Rain Color. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain", DisplayName = "Rain Color")
	FLinearColor RainColor = FLinearColor(0.5, 0.5, 0.5, 0.5);

	/** Minimum gravity of a single raindrop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain", DisplayName = "Rain Gravity Min")
	float RainGravityMin = -1000.0f;

	/** Maximum gravity of a single raindrop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain", DisplayName = "Rain Gravity Max")
	float RainGravityMax = -1200.0f;

	/** Minimum lifetime of a single raindrop. Can affect the performance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain", DisplayName = "Rain Lifetime Min")
	float RainLifetimeMin = 0.3f;

	/** Maximum lifetime of a single raindrop. Can affect the performance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain", DisplayName = "Rain Lifetime Max")
	float RainLifetimeMax = 0.6f;

	/** Minimum size of a single raindrop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain", DisplayName = "Rain Size Min")
	float RainSizeMin = 0.2f;

	/** Maximum size of a single raindrop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain", DisplayName = "Rain Size Max")
	float RainSizeMax = 0.4f;

	/** Minimum length of a single raindrop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain", DisplayName = "Rain Length Min")
	float RainLengthMin = 10.0f;

	/** Maximum length of a single raindrop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain", DisplayName = "Rain Length Max")
	float RainLengthMax = 20.0f;


	/** Minimum size of a rain splash. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain Splash", DisplayName = "Rain Splash Size Min")
	FVector2D RainSplashSizeMin = FVector2D(6.0f, 12.0f);

	/** Maximum size of a rain splash. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Rain Splash", DisplayName = "Rain Splash Size Max")
	FVector2D RainSplashSizeMax = FVector2D(10.0f, 20.0f);


	/** Snow Precipitation Amount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Snow", DisplayName = "Snow Amount", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float SnowAmount = 0.0f;

	/** Snow Color. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Snow", DisplayName = "Snow Color")
	FLinearColor SnowColor = FLinearColor(1, 1, 1, 1);

	/** Minimum gravity of a single snowflake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Snow", DisplayName = "Snow Gravity Min")
	float SnowGravityMin = -100.0f;

	/** Maximum gravity of a single snowflake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Snow", DisplayName = "Snow Gravity Max")
	float SnowGravityMax = -200.0f;

	/** Snow turbulence. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Snow", DisplayName = "Snow Turbulence", meta = (UIMin = "0.0", UIMax = "1000.0"))
	float SnowTurbulence = 100.0f;

	/** Minimum lifetime of a single snowflake. Can affect the performance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Snow", DisplayName = "Snow Lifetime Min")
	float SnowLifetimeMin = 1.0f;

	/** Maximum lifetime of a single snowflake. Can affect the performance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Snow", DisplayName = "Snow Lifetime Max")
	float SnowLifetimeMax = 2.0f;

	/** Minimum size of a single snowflake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Snow", DisplayName = "Snow Size Min", meta = (ClampMin = "0.0", ClampMax = "10.0", UIMin = "0.0", UIMax = "5.0"))
	float SnowSizeMin = 1.0f;

	/** Maximum size of a single snowflake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX|Snow", DisplayName = "Snow Size Max", meta = (ClampMin = "0.0", ClampMax = "10.0", UIMin = "0.0", UIMax = "5.0"))
	float SnowSizeMax = 2.0f;
};

USTRUCT(BlueprintType)
struct FSkyCreatorWeatherMaterialFXSettings
{
	GENERATED_BODY()

	/** Wetness Amount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Wetness", DisplayName = "Wetness Amount", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float WetnessAmount = 0.0f;

	/** Wetness Color. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Wetness", DisplayName = "Wetness Color", meta = (HideAlphaChannel))
	FLinearColor WetnessColor = FLinearColor(0.5, 0.5, 0.5, 1);

	/** Puddles Coverage Amount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Puddles", DisplayName = "Puddles Amount", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float PuddlesAmount = 0.0f;

	/** Puddles Coverage Color. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Puddles", DisplayName = "Puddles Color", meta = (HideAlphaChannel))
	FLinearColor PuddlesColor = FLinearColor(0.3, 0.3, 0.3, 1);


	/** Rain Ripples Amount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Ripples", DisplayName = "Rain Ripples Amount", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float RainRipplesAmount = 0.0f;

	/** Rain Ripples normap map intensity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Ripples", DisplayName = "Rain Ripples Intensity", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float RainRipplesIntensity = 0.1f;

	/** Min Force Radius to write by the Rain Ripples Solver. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Ripples", DisplayName = "Rain Ripples Force Min Radius", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "2.0"))
	float RainRipplesForceMinRadius = 0.5f;

	/** Max Force Radius to write by the Rain Ripples Solver. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Ripples", DisplayName = "Rain Ripples Force Max Radius", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "2.0"))
	float RainRipplesForceMaxRadius = 1.0f;

	/** Number of Rain Ripples Rings to propagate by a single raindrop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Ripples", DisplayName = "Rain Ripples Rings Number", meta = (ClampMin = "0.0", UIMin = "1.0", UIMax = "4.0"))
	float RainRipplesRingsNumber = 2.0f;

	/** Delay of Rain Ripples Rings propagation. Number represents Rain Ripples Solver frames to skip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Ripples", DisplayName = "Rain Ripples Rings Delay", meta = (ClampMin = "0.0", UIMin = "1.0", UIMax = "10.0"))
	float RainRipplesRingsDelay = 8.0f;

	/** Damping of Rain Ripples. Higher values are fading Rain Ripples faster. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Ripples", DisplayName = "Rain Ripples Damping", meta = (ClampMin = "0.001", UIMin = "0.001", UIMax = "1.0"))
	float RainRipplesDamping = 0.05f;

	/** Wind Ripples normap map intensity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Ripples", DisplayName = "Wind Ripples Intensity", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float WindRipplesIntensity = 0.25f;

	/** Speed of the Wind Ripples. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Ripples", DisplayName = "Wind Ripples Speed", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "4.0"))
	float WindRipplesSpeed = 1.0f;


	/** Snow Coverage Amount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Snow", DisplayName = "Snow Amount", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float SnowAmount = 0.0f;

	/** Snow Coverage Color. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Snow", DisplayName = "Snow Color", meta = (HideAlphaChannel))
	FLinearColor SnowColor = FLinearColor(0.9, 0.9, 0.9, 1);

	/** Snow normap map intensity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Snow", DisplayName = "Snow Intensity", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float SnowIntensity = 0.5f;

	/** Snow Sparkles Threshold. Lower values exposes more sparkles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX|Snow", DisplayName = "Snow Sparkles Threshold", meta = (ClampMin = "0.0", UIMin = "0.8", UIMax = "1.0"))
	float SnowSparklesThreshold = 0.95f;
};

USTRUCT(BlueprintType)
struct FSkyCreatorWindSettings
{
	GENERATED_BODY()

	/** Wind direction angle of Low Cloud layer in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Volumetric Cloud", DisplayName = "Low Cloud Wind Direction", meta = (ClampMin = "0.0", ClampMax = "360.0", UIMin = "0.0", UIMax = "360.0"))
	float LowCloudWindDirection = 0.0f;

	/** Wind speed of Low Cloud layer in m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Volumetric Cloud", DisplayName = "Low Cloud Wind Speed", meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0"))
	float LowCloudWindSpeed = 0.0f;

	/** Wind direction angle of High Cloud layer in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Volumetric Cloud", DisplayName = "High Cloud Wind Direction", meta = (ClampMin = "0.0", ClampMax = "360.0", UIMin = "0.0", UIMax = "360.0"))
	float HighCloudWindDirection = 0.0f;

	/** Wind speed of High Cloud layer in m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Volumetric Cloud", DisplayName = "High Cloud Wind Speed", meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0"))
	float HighCloudWindSpeed = 0.0f;

	/** Wind direction angle of Cloud Noise in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Volumetric Cloud", DisplayName = "Cloud Noise Wind Direction", meta = (ClampMin = "0.0", ClampMax = "360.0", UIMin = "0.0", UIMax = "360.0"))
	float CloudNoiseWindDirection = 0.0f;

	/** Horizontal wind speed of Cloud Noise in m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Volumetric Cloud", DisplayName = "Cloud Noise Wind Speed Horizontal", meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0"))
	float CloudNoiseWindSpeedHorizontal = 0.0f;

	/** Vertical wind speed of Cloud Noise in m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Volumetric Cloud", DisplayName = "Cloud Noise Wind Speed Vertical", meta = (UIMin = "-100.0", UIMax = "100.0"))
	float CloudNoiseWindSpeedVertical = 2.0f;

	/** Wind direction angle of precipitation particles in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Weather FX", DisplayName = "Precipitation Wind Direction", meta = (ClampMin = "0.0", ClampMax = "360.0", UIMin = "0.0", UIMax = "360.0"))
	float PrecipitationWindDirection = 0.0f;

	/** Wind speed of precipitation particles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Weather FX", DisplayName = "Precipitation Wind Speed", meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0"))
	float PrecipitationWindSpeed = 0.0f;
};

USTRUCT(BlueprintType)
struct FSkyCreatorExposureSettings
{
	GENERATED_BODY()

	/**
	* Logarithmic adjustment for the exposure. Only used if a tonemapper is specified.
	* 0: no adjustment, -1:2x darker, -2:4x darker, 1:2x brighter, 2:4x brighter, ...
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", DisplayName = "Exposure Compensation", meta = (ClampMin = "-10.0", ClampMax = "10.0", UIMin = "-10.0", UIMax = "10.0"))
	float ExposureCompensation = 0.0f;
};

USTRUCT(BlueprintType)
struct FSkyCreatorWeatherSettings
{
	GENERATED_BODY()

	/** Sky Atmosphere Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Atmosphere", DisplayName = "Sky Atmosphere Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorSkyAtmosphereSettings SkyAtmosphereSettings;

	/** Volumetric Cloud Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volumetric Cloud", DisplayName = "Volumetric Cloud Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorVolumetricCloudSettings VolumetricCloudSettings;

	/** Sky Light Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky Light", DisplayName = "Sky Light Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorSkyLightSettings SkyLightSettings;

	/** Sun Light Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sun Light", DisplayName = "Sun Light Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorSunLightSettings SunLightSettings;

	/** Moon Light Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moon Light", DisplayName = "Moon Light Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorMoonLightSettings MoonLightSettings;

	/** Exponential Height Fog Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exponential Height Fog", DisplayName = "Exponential Height Fog Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorExponentialHeightFogSettings ExponentialHeightFogSettings;

	/** Star Map Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Map", DisplayName = "Star Map Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorStarMapSettings StarMapSettings;

	/** Weather FX Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather FX", DisplayName = "Weather FX Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorWeatherFXSettings WeatherFXSettings;

	/** Weather Material FX Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather Material FX", DisplayName = "Weather Material FX Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorWeatherMaterialFXSettings WeatherMaterialFXSettings;

	/** Wind Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind", DisplayName = "Wind Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorWindSettings WindSettings;

	/** Exposure Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exposure", DisplayName = "Exposure Settings", meta = (ShowOnlyInnerProperties))
	FSkyCreatorExposureSettings ExposureSettings;

};
