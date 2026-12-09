#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Interfaces/IHttpRequest.h"
#include "VoyageWeatherSubsystem.generated.h"

/** The real weather at one place and time (Open-Meteo forecast + marine). */
USTRUCT(BlueprintType)
struct FRealWeather
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category = "Weather") bool bValid = false;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float WindKn = 0.f;
	/** Direction the wind comes FROM (deg, meteorological). */
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float WindFromDeg = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float GustKn = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float PrecipMmH = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float SnowCmH = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float CloudLow = 0.f;    // 0..100 %
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float CloudMid = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float CloudHigh = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float VisibilityM = 20000.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float Cape = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") int32 WeatherCode = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float TempC = 15.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float WaveHeightM = 0.f;     // significant, total
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float WindWaveHeightM = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float SwellHeightM = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float SwellPeriodS = 0.f;
	/** Direction the swell comes FROM (deg). */
	UPROPERTY(BlueprintReadOnly, Category = "Weather") float SwellFromDeg = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") bool bHasMarine = false;
};

/**
 * Phase 16d: real weather for the voyage from Open-Meteo (free for non-commercial use, data CC BY 4.0, no key).
 *  - when a voyage is set, one forecast request and one marine request fetch 7 days of hourly data for up to 40 points along the
 *    route (comma-separated coordinates in one call); refreshed every hour of real time, or for the ship's own position if it strays
 *  - only coordinates and the request are sent (no player data); User-Agent is the game name
 *  - every 2 s the weather at the ship's position and voyage time (nearest point, linear in time) drives the game:
 *    the closest of the six weather presets (sun, sky, fog colour ... from the Blueprint) and, on top, the real wind, rain, snow,
 *    cloud, fog and thunder; the FFT sea gets the real wind sea and swell; the sun follows the real date and position
 *  - offline or failing: the last data kept; nothing at all: the presets as before
 */
UCLASS()
class MYPROJECT_API UVoyageWeatherSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return !IsTemplate(); }
	virtual ETickableTickType GetTickableTickType() const override { return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Conditional; }

	static UVoyageWeatherSubsystem* Get(const UObject* WorldContext);

	/** Use the real weather while a voyage is set (off: the Y presets as before). */
	UPROPERTY(BlueprintReadWrite, Category = "Weather") bool bLiveWeather = true;
	UPROPERTY(BlueprintReadOnly, Category = "Weather") FRealWeather Now;
	/** One line for the HUD / world map. */
	UFUNCTION(BlueprintCallable, Category = "Weather") FString Describe() const;
	/** Short status of the data (points, age, errors). */
	UFUNCTION(BlueprintCallable, Category = "Weather") FString DataStatus() const;
	/** Weather at a place and time from the cached data. */
	FRealWeather Sample(double Lon, double Lat, const FDateTime& Utc) const;

private:
	struct FPoint
	{
		double Lon = 0, Lat = 0;
		TArray<int64> Times;                 // unix seconds
		TMap<FName, TArray<float>> F;        // field -> hourly values
		bool bMarine = false;
	};
	void Fetch(const TArray<FVector2D>& Points);
	void OnForecast(FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bOk, TArray<FVector2D> Pts);
	void OnMarine(FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bOk, TArray<FVector2D> Pts);
	bool ParseInto(const FString& Json, const TArray<FVector2D>& Pts, bool bMarine);
	void Apply();
	void ApplySun(class UVoyageSubsystem* V);
	void RegisterCommands();

	TArray<FPoint> Data;
	FDateTime FetchedAt;
	FString RouteKey;
	FString SeenKey;            // the route key last seen, and when it last changed (wait until planning settles)
	FDateTime SeenKeyAt;
	int32 Pending = 0;
	FString LastError;
	float ApplyTimer = 0.f;
	int32 LastPlan = INDEX_NONE;
	TArray<IConsoleObject*> Commands;
	TWeakObjectPtr<UWorld> LastWorld;
};
