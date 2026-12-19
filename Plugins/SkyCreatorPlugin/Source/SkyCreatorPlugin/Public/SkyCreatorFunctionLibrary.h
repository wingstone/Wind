// Copyright 2022 Dmitry Karpukhin. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SkyCreatorFunctionLibrary.generated.h"

/**
 * 
 */
USTRUCT(BlueprintType)
struct SKYCREATORPLUGIN_API FCelestialPositionData
{
    GENERATED_BODY()

public:

	/** Celestial Elevation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Celestial Position")
	float Elevation = 0.0f;

	/** Celestial Elevation, corrected for atmospheric diffraction */
//	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Celestial Position")
//	float CorrectedElevation = 0.0f;

	/** Celestial azimuth */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Celestial Position")
	float Azimuth = 0.0f;

	/** Celestial rise time */
//	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Celestial Position")
//	FTimespan RiseTime = 0;

	/** Celestial set time */
//	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Celestial Position")
//	FTimespan SetTime = 0;

	/** Celestial noon */
//	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Celestial Position")
//	FTimespan NoonTime = 0;
};

UCLASS()
class SKYCREATORPLUGIN_API USkyCreatorFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintPure, Category = "Sun Position")
	static FCelestialPositionData GetRealSunPosition(float Latitude, float Longitude, float TimeZone, bool bIsDaylightSavingTime, const FDateTime DateTime);

	UFUNCTION(BlueprintPure, Category = "Sun Position")
	static FCelestialPositionData GetRealMoonPosition(float Latitude, float Longitude, float TimeZone, bool bIsDaylightSavingTime, const FDateTime DateTime);

private:

	/* Normalize rotation from 0 to 360 */
	static inline double rev(double x) {
		return x - floor(x / 360.0) * 360.0;
	}

	static inline float calculate_julian(int y, int m, int d, int h = 0) {
		return 367 * y - (7 * (y + ((m + 9) / 12))) / 4 + (275 * m) / 9 + d - 730530;
	}

	/* Returns float decimal hours from 24 hour time */
	static inline double time_to_decimal_hours(int h, int m, int s, int t) {
		return h - t + (m / 60.0) + (s / (60.0 * 60.0));
	}

	UFUNCTION(Category = "Sun Position")
	static double ElevationRefraction(double f);
	
};
