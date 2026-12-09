#include "VoyageWeatherSubsystem.h"
#include "VoyageSubsystem.h"
#include "OceanFFTSubsystem.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogVoyageWeather, Log, All);

namespace
{
	const TCHAR* ForecastFields = TEXT("wind_speed_10m,wind_direction_10m,wind_gusts_10m,precipitation,snowfall,cloud_cover_low,cloud_cover_mid,cloud_cover_high,visibility,cape,weather_code,temperature_2m");
	const TCHAR* MarineFields = TEXT("wave_height,wind_wave_height,swell_wave_height,swell_wave_period,swell_wave_direction");
	constexpr int32 MaxPoints = 40;
	// Open-Meteo's free API allows 600 calls a minute, 5,000 an hour and 10,000 a day per IP, and a request for
	// N places counts as N calls (more with over 10 fields). One fetch here is up to 40 places x 2 APIs (~90 calls).
	constexpr double SettleSeconds = 3.0;      // the route must stay the same this long (clicking ports on the map)
	constexpr double MinGapSeconds = 60.0;     // never two fetches closer than this

	float Clamp01(float X) { return FMath::Clamp(X, 0.f, 1.f); }

	/** Interpolates a direction (deg) the short way round. */
	float LerpDeg(float A, float B, float T)
	{
		const float D = FMath::FindDeltaAngleDegrees(A, B);
		return FMath::Fmod(A + D * T + 360.f, 360.f);
	}

	FString Compass(float FromDeg)
	{
		static const TCHAR* N[] = { TEXT("北"), TEXT("北北東"), TEXT("北東"), TEXT("東北東"), TEXT("東"), TEXT("東南東"), TEXT("南東"), TEXT("南南東"),
			TEXT("南"), TEXT("南南西"), TEXT("南西"), TEXT("西南西"), TEXT("西"), TEXT("西北西"), TEXT("北西"), TEXT("北北西") };
		return N[(FMath::RoundToInt(FromDeg / 22.5f) % 16 + 16) % 16];
	}
}

UVoyageWeatherSubsystem* UVoyageWeatherSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UVoyageWeatherSubsystem>() : nullptr;
}

void UVoyageWeatherSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UVoyageSubsystem>();
	Super::Initialize(Collection);
	RegisterCommands();
}

void UVoyageWeatherSubsystem::Deinitialize()
{
	for (IConsoleObject* C : Commands)
	{
		IConsoleManager::Get().UnregisterConsoleObject(C);
	}
	Commands.Reset();
	Super::Deinitialize();
}

TStatId UVoyageWeatherSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UVoyageWeatherSubsystem, STATGROUP_Tickables);
}

// ------------------------------------------------------------------ fetching
void UVoyageWeatherSubsystem::Fetch(const TArray<FVector2D>& Pts)
{
	if (Pts.Num() == 0 || Pending > 0)
	{
		return;
	}
	TArray<FString> Lats, Lons;
	for (const FVector2D& P : Pts)
	{
		Lats.Add(FString::Printf(TEXT("%.3f"), P.Y));
		Lons.Add(FString::Printf(TEXT("%.3f"), P.X));
	}
	const FString Coords = FString::Printf(TEXT("latitude=%s&longitude=%s"), *FString::Join(Lats, TEXT(",")), *FString::Join(Lons, TEXT(",")));
	auto Make = [&](const FString& Url)
	{
		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> R = FHttpModule::Get().CreateRequest();
		R->SetURL(Url);
		R->SetVerb(TEXT("GET"));
		R->SetHeader(TEXT("User-Agent"), TEXT("WaveCrest/1.0 (personal, non-commercial game)"));
		R->SetTimeout(30.f);
		return R;
	};
	auto F = Make(FString::Printf(TEXT("https://api.open-meteo.com/v1/forecast?%s&hourly=%s&wind_speed_unit=kn&timeformat=unixtime&timezone=GMT&forecast_days=7"),
		*Coords, ForecastFields));
	F->OnProcessRequestComplete().BindUObject(this, &UVoyageWeatherSubsystem::OnForecast, Pts);
	auto M = Make(FString::Printf(TEXT("https://marine-api.open-meteo.com/v1/marine?%s&hourly=%s&timeformat=unixtime&timezone=GMT&forecast_days=7"),
		*Coords, MarineFields));
	M->OnProcessRequestComplete().BindUObject(this, &UVoyageWeatherSubsystem::OnMarine, Pts);
	Pending = 2;
	FetchedAt = FDateTime::UtcNow();
	UE_LOG(LogVoyageWeather, Log, TEXT("Open-Meteo: requesting %d points"), Pts.Num());
	F->ProcessRequest();
	M->ProcessRequest();
}

bool UVoyageWeatherSubsystem::ParseInto(const FString& Json, const TArray<FVector2D>& Pts, bool bMarine)
{
	// one location -> an object; several -> an array of objects, in the order asked
	TArray<TSharedPtr<FJsonValue>> Items;
	TSharedPtr<FJsonValue> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root.IsValid())
	{
		return false;
	}
	if (Root->Type == EJson::Array)
	{
		Items = Root->AsArray();
	}
	else
	{
		Items.Add(Root);
	}
	if (Data.Num() != Pts.Num())
	{
		Data.SetNum(Pts.Num());
	}
	for (int32 i = 0; i < Items.Num() && i < Pts.Num(); ++i)
	{
		const TSharedPtr<FJsonObject> O = Items[i]->AsObject();
		const TSharedPtr<FJsonObject>* Hourly = nullptr;
		if (!O.IsValid() || !O->TryGetObjectField(TEXT("hourly"), Hourly))
		{
			continue;
		}
		FPoint& P = Data[i];
		P.Lon = Pts[i].X;
		P.Lat = Pts[i].Y;
		const TArray<TSharedPtr<FJsonValue>>* T = nullptr;
		if ((*Hourly)->TryGetArrayField(TEXT("time"), T) && (P.Times.Num() == 0 || !bMarine))
		{
			P.Times.Reset();
			for (const TSharedPtr<FJsonValue>& V : *T)
			{
				P.Times.Add(int64(V->AsNumber()));
			}
		}
		for (const auto& KV : (*Hourly)->Values)
		{
			if (KV.Key == TEXT("time") || KV.Value->Type != EJson::Array)
			{
				continue;
			}
			TArray<float>& Out = P.F.FindOrAdd(FName(*KV.Key));
			Out.Reset();
			for (const TSharedPtr<FJsonValue>& V : KV.Value->AsArray())
			{
				Out.Add(V->Type == EJson::Number ? float(V->AsNumber()) : NAN);   // null over land (marine) -> NaN
			}
		}
		if (bMarine)
		{
			P.bMarine = true;
		}
	}
	return true;
}

void UVoyageWeatherSubsystem::OnForecast(FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bOk, TArray<FVector2D> Pts)
{
	--Pending;
	if (!bOk || !Resp.IsValid() || Resp->GetResponseCode() != 200 || !ParseInto(Resp->GetContentAsString(), Pts, false))
	{
		LastError = FString::Printf(TEXT("forecast: %s"), Resp.IsValid() ? *FString::Printf(TEXT("HTTP %d %s"), Resp->GetResponseCode(), *Resp->GetContentAsString().Left(160)) : TEXT("no response"));
		UE_LOG(LogVoyageWeather, Warning, TEXT("Open-Meteo %s"), *LastError);
		return;
	}
	LastError.Reset();
	UE_LOG(LogVoyageWeather, Log, TEXT("Open-Meteo forecast: %d points"), Data.Num());
}

void UVoyageWeatherSubsystem::OnMarine(FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bOk, TArray<FVector2D> Pts)
{
	--Pending;
	if (!bOk || !Resp.IsValid() || Resp->GetResponseCode() != 200 || !ParseInto(Resp->GetContentAsString(), Pts, true))
	{
		UE_LOG(LogVoyageWeather, Warning, TEXT("Open-Meteo marine: %s"), Resp.IsValid() ? *FString::Printf(TEXT("HTTP %d"), Resp->GetResponseCode()) : TEXT("no response"));
		return;
	}
	UE_LOG(LogVoyageWeather, Log, TEXT("Open-Meteo marine: %d points"), Data.Num());
}

// ------------------------------------------------------------------ sampling
FRealWeather UVoyageWeatherSubsystem::Sample(double Lon, double Lat, const FDateTime& Utc) const
{
	FRealWeather W;
	// nearest point that has forecast data
	const FPoint* Best = nullptr;
	double BestKm = 1e18;
	for (const FPoint& P : Data)
	{
		if (P.Times.Num() < 2)
		{
			continue;
		}
		const double D = UVoyageSubsystem::GreatCircleKm(Lon, Lat, P.Lon, P.Lat);
		if (D < BestKm)
		{
			BestKm = D;
			Best = &P;
		}
	}
	if (!Best)
	{
		return W;
	}
	const int64 T = Utc.ToUnixTimestamp();
	const int32 N = Best->Times.Num();
	int32 i = FMath::Clamp(int32(Algo::UpperBound(Best->Times, T)) - 1, 0, N - 2);
	const float A = Clamp01(float(double(T - Best->Times[i]) / double(FMath::Max<int64>(Best->Times[i + 1] - Best->Times[i], 1))));
	auto Get = [&](const TCHAR* Name, float Default) -> float
	{
		const TArray<float>* V = Best->F.Find(FName(Name));
		if (!V || V->Num() <= i + 1)
		{
			return Default;
		}
		const float X = (*V)[i], Y = (*V)[i + 1];
		if (FMath::IsNaN(X) || FMath::IsNaN(Y))
		{
			return FMath::IsNaN(X) ? (FMath::IsNaN(Y) ? Default : Y) : X;
		}
		return FMath::Lerp(X, Y, A);
	};
	auto GetDir = [&](const TCHAR* Name) -> float
	{
		const TArray<float>* V = Best->F.Find(FName(Name));
		return (V && V->Num() > i + 1 && !FMath::IsNaN((*V)[i]) && !FMath::IsNaN((*V)[i + 1])) ? LerpDeg((*V)[i], (*V)[i + 1], A) : 0.f;
	};
	W.bValid = true;
	W.WindKn = Get(TEXT("wind_speed_10m"), 10.f);
	W.WindFromDeg = GetDir(TEXT("wind_direction_10m"));
	W.GustKn = Get(TEXT("wind_gusts_10m"), W.WindKn);
	W.PrecipMmH = Get(TEXT("precipitation"), 0.f);
	W.SnowCmH = Get(TEXT("snowfall"), 0.f);
	W.CloudLow = Get(TEXT("cloud_cover_low"), 0.f);
	W.CloudMid = Get(TEXT("cloud_cover_mid"), 0.f);
	W.CloudHigh = Get(TEXT("cloud_cover_high"), 0.f);
	W.VisibilityM = Get(TEXT("visibility"), 20000.f);
	W.Cape = Get(TEXT("cape"), 0.f);
	W.WeatherCode = FMath::RoundToInt(Get(TEXT("weather_code"), 0.f));
	W.TempC = Get(TEXT("temperature_2m"), 15.f);
	W.WaveHeightM = Get(TEXT("wave_height"), -1.f);
	W.bHasMarine = W.WaveHeightM >= 0.f;
	W.WindWaveHeightM = Get(TEXT("wind_wave_height"), FMath::Max(W.WaveHeightM, 0.f));
	W.SwellHeightM = Get(TEXT("swell_wave_height"), 0.f);
	W.SwellPeriodS = Get(TEXT("swell_wave_period"), 10.f);
	W.SwellFromDeg = GetDir(TEXT("swell_wave_direction"));
	return W;
}

FString UVoyageWeatherSubsystem::Describe() const
{
	if (!Now.bValid)
	{
		return Pending > 0 ? TEXT("天気：取得中…") : TEXT("天気：データなし");
	}
	FString S = FString::Printf(TEXT("風 %s %.0f kn"), *Compass(Now.WindFromDeg), Now.WindKn);
	if (Now.bHasMarine)
	{
		S += FString::Printf(TEXT("  波 %.1f m（うねり %.1f m・%.0f 秒）"), Now.WaveHeightM, Now.SwellHeightM, Now.SwellPeriodS);
	}
	if (Now.SnowCmH > 0.02f) { S += FString::Printf(TEXT("  雪 %.1f cm/h"), Now.SnowCmH); }
	else if (Now.PrecipMmH > 0.05f) { S += FString::Printf(TEXT("  雨 %.1f mm/h"), Now.PrecipMmH); }
	S += FString::Printf(TEXT("  雲 %.0f%%  視程 %.0f km  %.0f℃"), FMath::Max3(Now.CloudLow, Now.CloudMid, Now.CloudHigh), Now.VisibilityM / 1000.f, Now.TempC);
	if (Now.WeatherCode >= 95) { S += TEXT("  雷雨"); }
	return S;
}

FString UVoyageWeatherSubsystem::DataStatus() const
{
	return FString::Printf(TEXT("points %d  fetched %s UTC  pending %d  %s"), Data.Num(), *FetchedAt.ToString(TEXT("%H:%M")), Pending,
		LastError.IsEmpty() ? TEXT("") : *LastError);
}

// ------------------------------------------------------------------ driving the game
void UVoyageWeatherSubsystem::Tick(float DeltaTime)
{
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	UWorld* W = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!V || !W || !W->IsGameWorld())
	{
		return;
	}
	const bool bVoyage = bLiveWeather && (V->State == EVoyageState::Planned || V->State == EVoyageState::AtSea);
	if (!bVoyage)
	{
		if (UOceanFFTSubsystem* Fft = UOceanFFTSubsystem::Get(W); Fft && Fft->HasExternalSea())
		{
			Fft->ClearExternalSea();   // back to the Y presets
		}
		LastPlan = INDEX_NONE;
		RouteKey.Reset();
		return;
	}
	// (re)fetch: a new route/leg, an hour old, or the ship far from every point
	const FString Key = FString::Printf(TEXT("%d:%d:%d:%d"), V->CurrentLeg, V->Route.FromPort, V->Route.ToPort, V->ItineraryPorts.Num());
	const FDateTime UtcNow = FDateTime::UtcNow();
	if (Key != SeenKey)
	{
		SeenKey = Key;
		SeenKeyAt = UtcNow;
	}
	const bool bSettled = (UtcNow - SeenKeyAt).GetTotalSeconds() >= SettleSeconds;
	const bool bGapOk = FetchedAt.GetTicks() == 0 || (UtcNow - FetchedAt).GetTotalSeconds() >= MinGapSeconds;
	bool bNeed = (Key != RouteKey && bSettled) || (UtcNow - FetchedAt).GetTotalMinutes() > 60.0;
	if (!bNeed && Data.Num() && Key == RouteKey)
	{
		double Nearest = 1e18;
		for (const FPoint& P : Data) { Nearest = FMath::Min(Nearest, UVoyageSubsystem::GreatCircleKm(V->Lon, V->Lat, P.Lon, P.Lat)); }
		bNeed = Nearest > 400.0;
	}
	if (bNeed && Pending == 0 && bGapOk)
	{
		TArray<FVector2D> Pts;
		if (V->Route.IsValid() && Key != RouteKey)
		{
			const int32 Count = FMath::Clamp(int32(V->Route.TotalKm / 250.0) + 1, 2, MaxPoints);
			for (int32 k = 0; k < Count; ++k)
			{
				double Lo, La, B;
				const double Km = V->Route.TotalKm * k / (Count - 1);
				const int32 Seg = FMath::Clamp(int32(Algo::UpperBound(V->Route.CumKm, Km)) - 1, 0, V->Route.Points.Num() - 2);
				const FVector2D P0 = V->Route.Points[Seg], P1 = V->Route.Points[Seg + 1];
				B = UVoyageSubsystem::InitialBearingDeg(P0.X, P0.Y, P1.X, P1.Y);
				UVoyageSubsystem::Destination(P0.X, P0.Y, B, Km - V->Route.CumKm[Seg], Lo, La);
				Pts.Add(FVector2D(Lo, La));
			}
		}
		else
		{
			Pts.Add(FVector2D(V->Lon, V->Lat));
			for (const FPoint& P : Data) { if (Pts.Num() < MaxPoints) { Pts.Add(FVector2D(P.Lon, P.Lat)); } }
		}
		RouteKey = Key;
		Data.Reset();
		Fetch(Pts);
	}
	ApplyTimer -= DeltaTime;
	if (ApplyTimer <= 0.f)
	{
		ApplyTimer = 2.f;
		Now = Sample(V->Lon, V->Lat, V->UtcNow);
		Apply();
	}
	ApplySun(V);   // every frame: at x1000 the sun moves fast
}

void UVoyageWeatherSubsystem::Apply()
{
	UWorld* W = GetGameInstance()->GetWorld();
	if (!Now.bValid || !W)
	{
		return;
	}
	// the ship Blueprint keeps the weather manager in Wx and the chosen preset in WPlan
	AActor* Ship = nullptr;
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		if (It->GetClass()->FindPropertyByName(TEXT("Wx")) && It->GetClass()->FindPropertyByName(TEXT("WPlan")))
		{
			Ship = *It;
			break;
		}
	}
	const FObjectPropertyBase* WxP = Ship ? CastField<FObjectPropertyBase>(Ship->GetClass()->FindPropertyByName(TEXT("Wx"))) : nullptr;
	UObject* Wx = WxP ? WxP->GetObjectPropertyValue_InContainer(Ship) : nullptr;
	if (!Wx)
	{
		return;
	}
	const float Cloud = Clamp01(FMath::Max3(Now.CloudLow, Now.CloudMid * 0.85f, Now.CloudHigh * 0.4f) / 100.f);
	const bool bThunder = Now.WeatherCode >= 95;
	const bool bSnow = Now.SnowCmH > 0.05f || (Now.PrecipMmH > 0.1f && Now.TempC < 0.5f);
	// 1) the closest preset for everything the Blueprint derives from it (sun and sky light, fog colour, lightning ...)
	int32 Plan = 0;   // 0 clear, 1 cloudy, 2 rain, 3 fog, 4 storm, 5 snow
	if (bThunder || Now.WindKn >= 34.f) { Plan = 4; }
	else if (Now.VisibilityM < 1000.f) { Plan = 3; }
	else if (bSnow) { Plan = 5; }
	else if (Now.PrecipMmH > 0.3f) { Plan = 2; }
	else if (Cloud > 0.6f) { Plan = 1; }
	if (Plan != LastPlan)
	{
		if (UFunction* Choose = Wx->FindFunction(TEXT("ChoosePlan")))
		{
			if (FNumericProperty* PlanP = CastField<FNumericProperty>(Ship->GetClass()->FindPropertyByName(TEXT("WPlan"))))
			{
				PlanP->SetIntPropertyValue(PlanP->ContainerPtrToValuePtr<void>(Ship), int64(Plan));
			}
			struct { int32 P; } Params{ Plan };
			Wx->ProcessEvent(Choose, &Params);
			// at sea the change blends over BlendTime (about 40 s) instead of the quick port blend
			FNumericProperty* Speed = CastField<FNumericProperty>(Wx->GetClass()->FindPropertyByName(TEXT("BlendSpeed")));
			const FNumericProperty* Time = CastField<FNumericProperty>(Wx->GetClass()->FindPropertyByName(TEXT("BlendTime")));
			if (Speed && Time && LastPlan != INDEX_NONE)
			{
				const double Bt = FMath::Max(Time->GetFloatingPointPropertyValue(Time->ContainerPtrToValuePtr<void>(Wx)), 1.0);
				Speed->SetFloatingPointPropertyValue(Speed->ContainerPtrToValuePtr<void>(Wx), 3.0 / Bt);
			}
			UE_LOG(LogVoyageWeather, Log, TEXT("Real weather -> preset %d: %s"), Plan, *Describe());
		}
		LastPlan = Plan;
	}
	// 2) the real values on top (targets; the Blueprint blends the current values toward them)
	auto SetT = [&](const TCHAR* Name, float Value)
	{
		if (FNumericProperty* P = CastField<FNumericProperty>(Wx->GetClass()->FindPropertyByName(Name)))
		{
			P->SetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(Wx), Value);
		}
	};
	const float Toward = FMath::DegreesToRadians(Now.WindFromDeg + 180.f);   // game +X = north, +Y = east
	SetT(TEXT("TWindX"), Now.WindKn * FMath::Cos(Toward));
	SetT(TEXT("TWindY"), Now.WindKn * FMath::Sin(Toward));
	SetT(TEXT("TRain"), bSnow ? 0.f : Clamp01(Now.PrecipMmH / 4.f));
	SetT(TEXT("TSnow"), bSnow ? Clamp01(FMath::Max(Now.SnowCmH / 1.5f, Now.PrecipMmH / 2.f)) : 0.f);
	SetT(TEXT("TCloud"), -0.4f + 1.4f * Cloud);
	SetT(TEXT("TCloudDen"), 0.008f + 0.05f * Clamp01(FMath::Max(Now.CloudLow, Now.CloudMid) / 100.f));
	SetT(TEXT("TStorm"), bThunder ? 1.f : Clamp01((Now.Cape - 800.f) / 1500.f) * Clamp01(Now.PrecipMmH / 2.f));
	SetT(TEXT("TFog"), FMath::Clamp(0.005f * 20000.f / FMath::Max(Now.VisibilityM, 200.f), 0.005f, 0.45f));
	SetT(TEXT("TLight"), bThunder ? 1.f : 0.f);
	// 3) the FFT sea: real wind sea (fetch solved for the forecast wind-wave height) and swell
	if (UOceanFFTSubsystem* Fft = UOceanFFTSubsystem::Get(W))
	{
		FOceanSeaParams P;
		P.WindKn = Now.WindKn;
		P.WindDeg = Now.WindFromDeg + 180.f;
		P.FetchKm = Now.bHasMarine && Now.WindWaveHeightM > 0.05f ? UOceanFFTSubsystem::FetchForHs(Now.WindKn, Now.WindWaveHeightM) : 300.f;
		P.Gamma = 3.3f;
		P.SpreadDeg = 35.f;
		P.SwellHeightM = Now.bHasMarine ? Now.SwellHeightM : 0.5f;
		P.SwellPeriodS = FMath::Clamp(Now.SwellPeriodS, 5.f, 20.f);
		P.SwellDeg = Now.SwellFromDeg + 180.f;
		P.SwellSpreadDeg = 12.f;
		P.HeightScale = 1.f;
		P.Choppiness = FMath::Lerp(0.5f, 0.85f, Clamp01(Now.WindKn / 40.f));
		Fft->SetExternalSea(P);
	}
}

void UVoyageWeatherSubsystem::ApplySun(UVoyageSubsystem* V)
{
	UWorld* W = GetGameInstance()->GetWorld();
	if (!W)
	{
		return;
	}
	double El, Az;
	V->GetSun(El, Az);
	const double E = FMath::DegreesToRadians(El), A = FMath::DegreesToRadians(Az);
	const FVector ToSun(FMath::Cos(E) * FMath::Cos(A), FMath::Cos(E) * FMath::Sin(A), FMath::Sin(E));   // +X north, +Y east
	for (TActorIterator<ADirectionalLight> It(W); It; ++It)
	{
		UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (L && L->IsUsedAsAtmosphereSunLight() && L->GetAtmosphereSunLightIndex() == 0)
		{
			It->SetActorRotation(FRotationMatrix::MakeFromX(-ToSun).Rotator());
			break;
		}
	}
}

// ------------------------------------------------------------------ console
void UVoyageWeatherSubsystem::RegisterCommands()
{
	IConsoleManager& CM = IConsoleManager::Get();
	if (!CM.FindConsoleObject(TEXT("Voyage.Weather")))
	{
		Commands.Add(CM.RegisterConsoleCommand(TEXT("Voyage.Weather"), TEXT("Print the real weather at the ship (Open-Meteo)"),
			FConsoleCommandWithArgsDelegate::CreateLambda([this](const TArray<FString>&)
			{
				UE_LOG(LogVoyageWeather, Log, TEXT("%s | %s"), *Describe(), *DataStatus());
			}), ECVF_Default));
		Commands.Add(CM.RegisterConsoleCommand(TEXT("Voyage.LiveWeather"), TEXT("Voyage.LiveWeather 0|1: real weather on / off"),
			FConsoleCommandWithArgsDelegate::CreateLambda([this](const TArray<FString>& A)
			{
				bLiveWeather = A.Num() == 0 || FCString::Atoi(*A[0]) != 0;
				UE_LOG(LogVoyageWeather, Log, TEXT("LiveWeather %d"), bLiveWeather ? 1 : 0);
			}), ECVF_Default));
	}
}
