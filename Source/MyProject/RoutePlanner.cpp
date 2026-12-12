#include "RoutePlanner.h"
#include "ShipVoyageComponent.h"

#include "RouteSaveGame.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	const FLinearColor ColOk(0.2f, 1.f, 0.4f), ColWarn(1.f, 0.8f, 0.1f), ColBad(1.f, 0.15f, 0.1f);
	const FLinearColor ColSel(0.2f, 0.9f, 1.f), ColWp(1.f, 1.f, 1.f), ColEnd(1.f, 0.6f, 0.1f);
	constexpr float KnToCms = 51.444f;

	float Bearing(FVector2D D)
	{
		return FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 360.f, 360.f);
	}

	FString MinSec(float S)
	{
		const int32 T = FMath::Max(0, FMath::RoundToInt(S));
		return FString::Printf(TEXT("%d分%02d秒"), T / 60, T % 60);
	}

	const TCHAR* KindName(int32 K)
	{
		static const TCHAR* Names[] = { TEXT("最短"), TEXT("燃料節約"), TEXT("揺れが少ない"), TEXT("到着時刻に合わせる") };
		return Names[FMath::Clamp(K, 0, 3)];
	}
}

ARoutePlanner::ARoutePlanner()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

// ------------------------------------------------------------------ setup
void ARoutePlanner::BeginPlay()
{
	Super::BeginPlay();
	FindRefs();
	BuildWidgets();
	BuildGuides();
	ApplySuggestion(0);
	Kind = 1;
	Msg.Reset();
	Evaluate();
}

void ARoutePlanner::FindRefs()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->GetClass()->GetName().StartsWith(TEXT("BP_CruiseShip")))
		{
			Ship = *It;
			break;
		}
	}
}

void ARoutePlanner::BuildWidgets()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !ChartClass)
	{
		return;
	}
	Chart = CreateWidget<UUserWidget>(PC, ChartClass);
	if (!Chart)
	{
		return;
	}
	Chart->AddToViewport(5);
	Chart->SetVisibility(ESlateVisibility::HitTestInvisible);
	Chart->SetRenderOpacity(0.f);
	ChartRoot = Chart->GetWidgetFromName(TEXT("ChartRoot"));
	for (int32 i = 0; i < MaxWaypoints; ++i)
	{
		WpMarks.Add(Cast<UImage>(Chart->GetWidgetFromName(*FString::Printf(TEXT("WpMark%d"), i))));
		WpLabels.Add(Cast<UTextBlock>(Chart->GetWidgetFromName(*FString::Printf(TEXT("WpLabel%d"), i))));
		if (i < MaxWaypoints - 1)
		{
			SegLines.Add(Cast<UImage>(Chart->GetWidgetFromName(*FString::Printf(TEXT("SegLine%d"), i))));
		}
	}
	ShipMark = Cast<UImage>(Chart->GetWidgetFromName(TEXT("ShipMark")));
	InfoText = Cast<UTextBlock>(Chart->GetWidgetFromName(TEXT("InfoText")));
	CheckText = Cast<UTextBlock>(Chart->GetWidgetFromName(TEXT("CheckText")));
	CursorText = Cast<UTextBlock>(Chart->GetWidgetFromName(TEXT("CursorText")));

	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(InputMode);
}

void ARoutePlanner::BuildGuides()
{
	auto Make = [this](UStaticMesh* Mesh, const TCHAR* Prefix, int32 Index)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("%s%d"), Prefix, Index));
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(RootComponent);
		C->SetUsingAbsoluteLocation(true);
		C->SetUsingAbsoluteRotation(true);
		C->SetUsingAbsoluteScale(true);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetStaticMesh(Mesh);
		C->RegisterComponent();
		return C;
	};
	for (int32 i = 0; i < MaxWaypoints; ++i)
	{
		MarkerComps.Add(Make(MarkerMesh, TEXT("WpGuide"), i));
		if (i < MaxWaypoints - 1)
		{
			LineComps.Add(Make(LineMesh, TEXT("SegGuide"), i));
		}
	}
}

// ------------------------------------------------------------------ helpers
float ARoutePlanner::NumProp(const UObject* Obj, FName Prop, float Default) const
{
	if (!Obj)
	{
		return Default;
	}
	const FProperty* P = Obj->GetClass()->FindPropertyByName(Prop);
	if (const FNumericProperty* N = CastField<FNumericProperty>(P))
	{
		const void* Ptr = N->ContainerPtrToValuePtr<void>(Obj);
		return N->IsFloatingPoint() ? float(N->GetFloatingPointPropertyValue(Ptr)) : float(N->GetSignedIntPropertyValue(Ptr));
	}
	return Default;
}

UObject* ARoutePlanner::ObjProp(const UObject* Obj, FName Prop) const
{
	if (!Obj)
	{
		return nullptr;
	}
	if (const FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Obj->GetClass()->FindPropertyByName(Prop)))
	{
		return P->GetObjectPropertyValue_InContainer(Obj);
	}
	return nullptr;
}

float ARoutePlanner::ShipNum(FName Prop, float Default) const
{
	return NumProp(Ship, Prop, Default);
}

FVector2D ARoutePlanner::ShipPos() const
{
	return Ship ? FVector2D(Ship->GetActorLocation()) : FVector2D::ZeroVector;
}

float ARoutePlanner::DepthAt(FVector2D P) const
{
	if (DepthGrid.Num() < GridNX * GridNY || GridNX <= 0)
	{
		return 99.f;
	}
	const int32 Col = FMath::Clamp(FMath::FloorToInt((P.Y - GridY0) / CellCm), 0, GridNX - 1);
	const int32 Row = FMath::Clamp(FMath::FloorToInt((P.X - GridX0) / CellCm), 0, GridNY - 1);
	return DepthGrid[Row * GridNX + Col];
}

FVector2D ARoutePlanner::WorldToChartPx(FVector2D W) const
{
	return FVector2D((W.Y - MapY0) / CmPerPx, (MapX1 - W.X) / CmPerPx);
}

FVector2D ARoutePlanner::ChartPxToWorld(FVector2D Px) const
{
	return FVector2D(MapX1 - Px.Y * CmPerPx, MapY0 + Px.X * CmPerPx);
}

FVector2D ARoutePlanner::MouseChartPx() const
{
	const FVector2D M = UWidgetLayoutLibrary::GetMousePositionOnViewport(this);
	return (M - ChartOrigin - Pan) / Zoom;
}

int32 ARoutePlanner::NearestWaypoint(FVector2D Px, float& OutDist) const
{
	int32 Best = -1;
	OutDist = 1e9f;
	for (int32 i = 0; i < Waypoints.Num(); ++i)
	{
		const float D = FVector2D::Distance(WorldToChartPx(Waypoints[i].Pos), Px);
		if (D < OutDist)
		{
			OutDist = D;
			Best = i;
		}
	}
	return Best;
}

int32 ARoutePlanner::NearestLeg(FVector2D Px, float& OutDist) const
{
	int32 Best = -1;
	OutDist = 1e9f;
	for (int32 i = 0; i + 1 < Waypoints.Num(); ++i)
	{
		const FVector2D A = WorldToChartPx(Waypoints[i].Pos), B = WorldToChartPx(Waypoints[i + 1].Pos);
		const FVector2D AB = B - A;
		const float T = FMath::Clamp(FVector2D::DotProduct(Px - A, AB) / FMath::Max(AB.SizeSquared(), 1e-3f), 0.f, 1.f);
		const float D = FVector2D::Distance(A + AB * T, Px);
		if (D < OutDist)
		{
			OutDist = D;
			Best = i;
		}
	}
	return Best;
}

// ------------------------------------------------------------------ evaluation
void ARoutePlanner::Evaluate()
{
	const float MaxKn = ShipNum(TEXT("MaxSpeedKnots"), 22.f);
	const float MaxYaw = ShipNum(TEXT("MaxYawRate"), 1.6f);
	const float FuelPerMin = ShipNum(TEXT("FuelUsePerMin"), 9.9f);
	RMinM = MaxKn * KnToCms / FMath::DegreesToRadians(FMath::Max(MaxYaw, 0.1f)) / 100.f;
	const UObject* Wx = ObjProp(Ship, TEXT("Wx"));
	const int32 WxPlan = FMath::RoundToInt(NumProp(Wx, TEXT("Plan"), 0.f));
	const float ChangeAfter = NumProp(Wx, TEXT("ChangeAfter"), 90.f);

	const FVector2D TssDir = (TssB - TssA).GetSafeNormal();
	const float TssLen = FVector2D::Distance(TssA, TssB);
	const FVector2D TssRight(-TssDir.Y, TssDir.X);

	Legs.Reset();
	TurnFlags.Init(0, Waypoints.Num());
	TurnMessages.Init(FString(), Waypoints.Num());
	Danger = Caution = 0;
	TotalDistM = TotalTimeS = FuelEstPct = 0.f;
	bAck = false;
	float Cum = 0.f;

	for (int32 k = 0; k + 1 < Waypoints.Num(); ++k)
	{
		const FRouteWaypoint& A = Waypoints[k];
		const FVector2D D = Waypoints[k + 1].Pos - A.Pos;
		FRouteLeg L;
		L.DistM = D.Size() / 100.f;
		L.Bearing = Bearing(D);
		L.TimeS = L.DistM / (FMath::Max(A.SpeedKn, 1.f) * 0.5144f);
		L.MinDepthM = 99.f;
		bool bForbid = false, bWrongWay = false, bSepZone = false;
		const int32 Steps = FMath::Max(2, FMath::CeilToInt(L.DistM / SampleStepM));
		const float Along = FVector2D::DotProduct(D, TssDir);
		for (int32 j = 0; j <= Steps; ++j)
		{
			const FVector2D P = A.Pos + D * (float(j) / Steps);
			L.MinDepthM = FMath::Min(L.MinDepthM, DepthAt(P));
			bForbid |= P.X >= ForbidMin.X && P.X <= ForbidMax.X && P.Y >= ForbidMin.Y && P.Y <= ForbidMax.Y;
			const FVector2D R = P - TssA;
			const float Al = FVector2D::DotProduct(R, TssDir), Off = FVector2D::DotProduct(R, TssRight);
			if (Al >= 0.f && Al <= TssLen && FMath::Abs(Off) <= TssSepCm + TssLaneCm)
			{
				if (FMath::Abs(Off) <= TssSepCm)
				{
					bSepZone = true;
				}
				else if ((Off > 0.f && Along < 0.f) || (Off < 0.f && Along > 0.f))
				{
					bWrongWay = true;
				}
			}
		}
		const bool bShallow = L.MinDepthM < Draft + UnderKeelClearance;
		const bool bStorm = WxPlan == 4;
		const bool bLateStorm = WxPlan == 6 && Cum + L.TimeS > ChangeAfter;
		const bool bDanger = (bShallow || bForbid) && !bSceneryChanged;
		const bool bCaution = ((bWrongWay || bSepZone) && !bSceneryChanged) || bStorm || bLateStorm;
		L.Flag = bDanger ? 2 : (bCaution ? 1 : 0);
		if (bDanger || bCaution)
		{
			FString Why;
			if (bShallow)
			{
				Why += L.MinDepthM < 0.5f ? TEXT("陸地にかかる ") : FString::Printf(TEXT("浅瀬（最浅 %.0f m） "), L.MinDepthM);
			}
			if (bForbid) Why += TEXT("進入禁止区域 ");
			if (bWrongWay) Why += TEXT("分離帯を逆走 ");
			if (bSepZone) Why += TEXT("分離帯の中央 ");
			if (bStorm) Why += TEXT("嵐の中 ");
			if (bLateStorm) Why += TEXT("途中で嵐の予報 ");
			L.Message = FString::Printf(TEXT("%s 区間 %d→%d：%s"), bDanger ? TEXT("✖") : TEXT("△"), k, k + 1, *Why);
		}
		Danger += bDanger ? 1 : 0;
		Caution += (!bDanger && bCaution) ? 1 : 0;
		Cum += L.TimeS;
		TotalDistM += L.DistM;
		TotalTimeS += L.TimeS;
		const float Ratio = A.SpeedKn / FMath::Max(MaxKn, 1.f);
		FuelEstPct += FuelPerMin * Ratio * Ratio * Ratio * L.TimeS / 60.f;
		Legs.Add(L);
	}

	for (int32 i = 1; i + 1 < Waypoints.Num(); ++i)
	{
		const float Turn = FMath::Abs(FMath::Fmod(Legs[i].Bearing - Legs[i - 1].Bearing + 540.f, 360.f) - 180.f);
		const float R = Waypoints[i].TurnRadiusM;
		const float Lead = R * FMath::Tan(FMath::DegreesToRadians(Turn * 0.5f));
		const bool bUturn = Turn > 150.f;
		const bool bSmall = R < RMinM;
		const bool bTight = Lead > 0.5f * FMath::Min(Legs[i - 1].DistM, Legs[i].DistM);
		if (bUturn || bSmall || bTight)
		{
			FString Why;
			if (bUturn) Why += TEXT("折り返しが急すぎる ");
			if (bSmall) Why += FString::Printf(TEXT("旋回半径 %.0f m は小さすぎる（最小 %.0f m） "), R, RMinM);
			if (bTight) Why += FString::Printf(TEXT("角が急で曲がりきれない（%.0f°） "), Turn);
			TurnMessages[i] = FString::Printf(TEXT("%s WP%d：%s"), bUturn ? TEXT("✖") : TEXT("△"), i, *Why);
			TurnFlags[i] = bUturn ? 2 : 1;
			Danger += bUturn ? 1 : 0;
			Caution += bUturn ? 0 : 1;
		}
	}
	RefreshChart();
	RefreshGuides();
}

float ARoutePlanner::GetElapsedS() const
{
	return bStarted ? GetWorld()->GetTimeSeconds() - StartTime : 0.f;
}

bool ARoutePlanner::CanDepart() const
{
	return Danger == 0 && (Caution == 0 || bAck);
}

// ------------------------------------------------------------------ chart drawing
void ARoutePlanner::SetCanvasPos(UWidget* W, FVector2D Pos, FVector2D Size)
{
	if (!W)
	{
		return;
	}
	if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(W->Slot))
	{
		S->SetPosition(Pos);
		if (Size.X >= 0.f)
		{
			S->SetSize(Size);
		}
	}
}

void ARoutePlanner::RefreshChart()
{
	if (!Chart)
	{
		return;
	}
	if (ChartRoot)
	{
		ChartRoot->SetRenderScale(FVector2D(Zoom, Zoom));
		ChartRoot->SetRenderTranslation(Pan);
	}
	const int32 N = Waypoints.Num();
	for (int32 i = 0; i < WpMarks.Num(); ++i)
	{
		const bool bOn = i < N;
		const FVector2D P = bOn ? WorldToChartPx(Waypoints[i].Pos) : FVector2D::ZeroVector;
		if (UImage* M = WpMarks[i])
		{
			SetCanvasPos(M, P - FVector2D(8, 8));
			M->SetRenderOpacity(bOn ? 1.f : 0.f);
			FLinearColor C = (i == 0 || i == N - 1) ? ColEnd : ColWp;
			if (bOn && TurnFlags.IsValidIndex(i) && TurnFlags[i] > 0)
			{
				C = TurnFlags[i] == 2 ? ColBad : ColWarn;
			}
			M->SetColorAndOpacity(i == Selected ? ColSel : C);
		}
		if (UTextBlock* T = WpLabels.IsValidIndex(i) ? WpLabels[i].Get() : nullptr)
		{
			SetCanvasPos(T, P + FVector2D(10, -22));
			T->SetRenderOpacity(bOn ? 1.f : 0.f);
		}
	}
	for (int32 k = 0; k < SegLines.Num(); ++k)
	{
		UImage* S = SegLines[k];
		if (!S)
		{
			continue;
		}
		const bool bOn = k + 1 < N;
		S->SetRenderOpacity(bOn ? 1.f : 0.f);
		if (!bOn)
		{
			continue;
		}
		const FVector2D A = WorldToChartPx(Waypoints[k].Pos), B = WorldToChartPx(Waypoints[k + 1].Pos);
		SetCanvasPos(S, A - FVector2D(0, 2.5f), FVector2D(FVector2D::Distance(A, B), 5.f));
		S->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(B.Y - A.Y, B.X - A.X)));
		const int32 F = Legs.IsValidIndex(k) ? Legs[k].Flag : 0;
		S->SetColorAndOpacity(F == 2 ? ColBad : (F == 1 ? ColWarn : ColOk));
	}

	FString Info = FString::Printf(TEXT("ミッション：%s\n保存先：航路%d　%s\n\n"),
		Mode == 1 ? TEXT("自由航海（ゲートなし・北東ターミナルへ）") : TEXT("ハーバーラン（ゲート1〜3を通る）"), Slot, *Msg);
	for (int32 k = 0; k < Legs.Num(); ++k)
	{
		Info += FString::Printf(TEXT("WP%d→WP%d　%.1f km　%03.0f°　%.0f kn　%s\n"), k, k + 1, Legs[k].DistM / 1000.f, Legs[k].Bearing,
			Waypoints[k].SpeedKn, *MinSec(Legs[k].TimeS));
	}
	Info += FString::Printf(TEXT("\n合計 %.1f km　所要 %s（到着予定：出港の %s 後）\n燃料の見込み 約 %.0f%%　この船の最小旋回半径 %.0f m"),
		TotalDistM / 1000.f, *MinSec(TotalTimeS), *MinSec(TotalTimeS), FuelEstPct, RMinM);
	if (Waypoints.IsValidIndex(Selected))
	{
		Info += FString::Printf(TEXT("\n\n選択中 WP%d：速度 %.0f kn・旋回半径 %.0f m"), Selected, Waypoints[Selected].SpeedKn, Waypoints[Selected].TurnRadiusM);
	}
	if (InfoText)
	{
		InfoText->SetText(FText::FromString(Info));
	}

	FString Check = FString::Printf(TEXT("安全チェック（喫水 %.0f m＋余裕 %.0f m）\n"), Draft, UnderKeelClearance);
	for (const FRouteLeg& L : Legs)
	{
		if (!L.Message.IsEmpty()) Check += L.Message + TEXT("\n");
	}
	for (const FString& M : TurnMessages)
	{
		if (!M.IsEmpty()) Check += M + TEXT("\n");
	}
	Check += Danger > 0 ? TEXT("✖ 危険があります。直すまで出港できません")
		: (Caution > 0 ? TEXT("△ 注意があります。Space をもう一度押すと出港します") : TEXT("◎ 問題はありません。出港できます"));
	if (CheckText)
	{
		CheckText->SetText(FText::FromString(Check));
	}
	UpdateCursor();
}

void ARoutePlanner::UpdateCursor()
{
	if (!Chart)
	{
		return;
	}
	if (ShipMark && Ship)
	{
		SetCanvasPos(ShipMark, WorldToChartPx(ShipPos()) - FVector2D(7, 11));
		ShipMark->SetRenderTransformAngle(Ship->GetActorRotation().Yaw);
	}
	if (CursorText && bOpen)
	{
		const FVector2D W = ChartPxToWorld(MouseChartPx());
		const float D = DepthAt(W);
		CursorText->SetText(FText::FromString(FString::Printf(TEXT("カーソル：北 %.2f km・東 %.2f km・水深 %s"), W.X / 100000.f, W.Y / 100000.f,
			D < 0.f ? TEXT("陸地") : *FString::Printf(TEXT("%.0f m"), D))));
	}
}

void ARoutePlanner::RefreshGuides()
{
	const int32 N = Waypoints.Num();
	for (int32 i = 0; i < MarkerComps.Num(); ++i)
	{
		if (UStaticMeshComponent* C = MarkerComps[i])
		{
			const bool bOn = bGuides && i < N;
			C->SetVisibility(bOn);
			if (i < N) C->SetWorldLocation(FVector(Waypoints[i].Pos, 0.f));
		}
	}
	for (int32 k = 0; k < LineComps.Num(); ++k)
	{
		if (UStaticMeshComponent* C = LineComps[k])
		{
			const bool bOn = bGuides && k + 1 < N;
			C->SetVisibility(bOn);
			if (k + 1 < N)
			{
				const FVector2D D = Waypoints[k + 1].Pos - Waypoints[k].Pos;
				C->SetWorldLocation(FVector(Waypoints[k].Pos, 40.f));
				C->SetWorldRotation(FRotator(0.f, Bearing(D), 0.f));
				C->SetWorldScale3D(FVector(FMath::Max(D.Size() / 100.f, 1.f), LineWidthCm / 100.f, 1.f));
			}
		}
	}
}

// ------------------------------------------------------------------ chart editing
void ARoutePlanner::ToggleChart()
{
	bOpen = !bOpen;
	if (Chart)
	{
		Chart->SetRenderOpacity(bOpen ? 1.f : 0.f);
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetShowMouseCursor(bOpen);
	}
	Msg.Reset();
	Evaluate();
}

void ARoutePlanner::ChartPress()
{
	if (!bOpen)
	{
		return;
	}
	const FVector2D Px = MouseChartPx();
	float DW = 0.f, DL = 0.f;
	const int32 W = NearestWaypoint(Px, DW);
	const int32 L = NearestLeg(Px, DL);
	if (W >= 0 && DW < 14.f / Zoom)
	{
		Selected = W;
		bDragging = W > 0 && W < Waypoints.Num() - 1;
	}
	else if (Waypoints.Num() < MaxWaypoints)
	{
		const int32 At = (L >= 0 && DL < 10.f / Zoom) ? L + 1 : FMath::Max(Waypoints.Num() - 1, 1);
		FRouteWaypoint NewWp;
		NewWp.Pos = ChartPxToWorld(Px);
		NewWp.SpeedKn = Waypoints.IsValidIndex(At - 1) ? Waypoints[At - 1].SpeedKn : DefaultSpeedKn;
		NewWp.TurnRadiusM = DefaultTurnRadiusM;
		Waypoints.Insert(NewWp, At);
		Selected = At;
		bDragging = true;
		Msg = FString::Printf(TEXT("WP%d を追加しました"), At);
	}
	else
	{
		Msg = FString::Printf(TEXT("変針点は %d 個までです"), MaxWaypoints);
	}
	Evaluate();
}

void ARoutePlanner::ChartHold()
{
	if (bOpen && bDragging && Waypoints.IsValidIndex(Selected))
	{
		Waypoints[Selected].Pos = ChartPxToWorld(MouseChartPx());
		Evaluate();
	}
}

void ARoutePlanner::ChartRelease()
{
	bDragging = false;
}

void ARoutePlanner::ChartDelete()
{
	if (!bOpen)
	{
		return;
	}
	float DW = 0.f;
	const int32 W = NearestWaypoint(MouseChartPx(), DW);
	if (W > 0 && W < Waypoints.Num() - 1 && DW < 14.f / Zoom)
	{
		Waypoints.RemoveAt(W);
		Selected = -1;
		Msg = FString::Printf(TEXT("WP%d を削除しました"), W);
		Evaluate();
	}
}

void ARoutePlanner::ChartZoom(float Value)
{
	if (!bOpen || Value == 0.f)
	{
		return;
	}
	const FVector2D Px = MouseChartPx();
	const FVector2D M = UWidgetLayoutLibrary::GetMousePositionOnViewport(this);
	Zoom = FMath::Clamp(Zoom * (1.f + 0.12f * Value), 0.35f, 2.5f);
	Pan = M - ChartOrigin - Px * Zoom;
	RefreshChart();
}

void ARoutePlanner::ChartPan(float DX, float DY)
{
	if (!bOpen)
	{
		return;
	}
	Pan += FVector2D(-DX * 80.f, DY * 80.f);
	RefreshChart();
}

void ARoutePlanner::AdjustSelected(float DSpeed, float DRadius)
{
	if (!bOpen || !Waypoints.IsValidIndex(Selected))
	{
		return;
	}
	FRouteWaypoint& W = Waypoints[Selected];
	W.SpeedKn = FMath::Clamp(W.SpeedKn + DSpeed, 3.f, 24.f);
	W.TurnRadiusM = FMath::Clamp(W.TurnRadiusM + DRadius * 100.f, 200.f, 2000.f);
	Evaluate();
}

void ARoutePlanner::ApplySuggestion(int32 InKind)
{
	const TArray<FVector2D>& Src = Mode == 1 ? SuggestFree : SuggestHarbor;
	if (Src.Num() < 2)
	{
		return;
	}
	static const float Base[] = { 18.f, 12.f, 11.f, 15.f };
	const float Spd = Base[FMath::Clamp(InKind, 0, 3)];
	Waypoints.Reset();
	for (int32 i = 0; i < Src.Num() && i < MaxWaypoints; ++i)
	{
		FRouteWaypoint W;
		W.Pos = Src[i];
		W.SpeedKn = i == 0 ? FMath::Min(Spd, 10.f) : (i == Src.Num() - 2 ? 6.f : Spd);
		W.TurnRadiusM = InKind == 2 ? 900.f : DefaultTurnRadiusM;
		Waypoints.Add(W);
	}
	if (bStarted && Waypoints.Num() > 0)
	{
		Waypoints[0].Pos = ShipPos();
	}
	Evaluate();
	if (InKind == 3 && TotalDistM > 0.f)
	{
		const float Kn = FMath::Clamp(TotalDistM / TargetTimeS / 0.5144f, 5.f, 21.f);
		for (int32 i = 1; i + 2 < Waypoints.Num(); ++i)
		{
			Waypoints[i].SpeedKn = Kn;
		}
	}
	Selected = -1;
	Msg = FString::Printf(TEXT("自動提案：%s"), KindName(InKind));
}

void ARoutePlanner::Suggest()
{
	ApplySuggestion(Kind);
	Kind = (Kind + 1) % 4;
	Evaluate();
}

void ARoutePlanner::ResetToSuggestedHarborRoute()
{
	Mode = 0;
	ApplySuggestion(0);
}

void ARoutePlanner::ToggleMode()
{
	if (!bOpen || bStarted)
	{
		return;
	}
	Mode = 1 - Mode;
	Kind = 0;
	Suggest();
}

void ARoutePlanner::CycleSlot()
{
	Slot = Slot % 3 + 1;
	Msg = FString::Printf(TEXT("保存先を 航路%d にしました"), Slot);
	Evaluate();
}

namespace
{
	// v0.34 (the user: 「セーブを全部やめる」): the route slots last until the game is closed, never on disk
	TMap<int32, TStrongObjectPtr<URouteSaveGame>>& RouteSlots()
	{
		static TMap<int32, TStrongObjectPtr<URouteSaveGame>> Slots;
		return Slots;
	}
}

void ARoutePlanner::SaveRoute()
{
	URouteSaveGame* S = Cast<URouteSaveGame>(UGameplayStatics::CreateSaveGameObject(URouteSaveGame::StaticClass()));
	S->Waypoints = Waypoints;
	S->Mode = Mode;
	RouteSlots().Add(Slot, TStrongObjectPtr<URouteSaveGame>(S));
	Msg = FString::Printf(TEXT("航路%d に覚えました（ゲームを終えるまで）"), Slot);
	Evaluate();
}

void ARoutePlanner::LoadRoute()
{
	const TStrongObjectPtr<URouteSaveGame>* Found = RouteSlots().Find(Slot);
	URouteSaveGame* S = Found ? Found->Get() : nullptr;
	if (S && S->Waypoints.Num() >= 2 && !bStarted)
	{
		Waypoints = S->Waypoints;
		Mode = S->Mode;
		Selected = -1;
		Msg = FString::Printf(TEXT("航路%d を読み込みました"), Slot);
	}
	else
	{
		Msg = S ? TEXT("航海中は読み込めません（J で引き直してください）") : FString::Printf(TEXT("航路%d には保存がありません"), Slot);
	}
	Evaluate();
}

void ARoutePlanner::Replan()
{
	if (Waypoints.Num() < 2)
	{
		return;
	}
	const int32 Drop = bStarted ? FMath::Clamp(ActiveLeg - 1, 0, Waypoints.Num() - 2) : 0;
	Waypoints.RemoveAt(0, Drop);
	Waypoints[0].Pos = ShipPos();
	ActiveLeg = 1;
	Msg = TEXT("今の位置から航路を引き直しました");
	Evaluate();
}

void ARoutePlanner::ToggleGuides()
{
	bGuides = !bGuides;
	RefreshGuides();
}

// ------------------------------------------------------------------ voyage
void ARoutePlanner::NoteStart(bool bTried, bool bBegan)
{
	if (bBegan)
	{
		IgnoredCautions = Caution;
		StartTime = GetWorld()->GetTimeSeconds();
		bStarted = true;
		ActiveLeg = 1;
	}
	bAck = bTried && Caution > 0;
}

void ARoutePlanner::FinishVoyage()
{
	if (Ship)
	{
		if (const UShipVoyageComponent* VC = Ship->FindComponentByClass<UShipVoyageComponent>())
		{
			if (VC->Stage == EVoyageStage::Arriving)
			{
				VoyageMath::FLegEvaluation Eval;
				FString Summary;
				if (VC->EvaluateCurrentLeg(Eval, Summary))
				{
					if (FNumericProperty* P = CastField<FNumericProperty>(Ship->GetClass()->FindPropertyByName(TEXT("VoyageRewardMul"))))
					{
						void* Ptr = P->ContainerPtrToValuePtr<void>(Ship);
						if (P->IsFloatingPoint())
						{
							P->SetFloatingPointPropertyValue(Ptr, Eval.CombinedRewardMul);
						}
						else
						{
							P->SetIntPropertyValue(Ptr, int64(FMath::RoundToInt(Eval.CombinedRewardMul)));
						}
					}
					RouteBonus = 1.f;
					ResultText = Summary;
					return;
				}
			}
		}
	}
	const float Elapsed = GetWorld()->GetTimeSeconds() - StartTime;
	const float Err = Elapsed - TotalTimeS;
	RouteBonus = FMath::Max(0.8f, 1.f + (FMath::Abs(Err) < 60.f ? 0.1f : 0.f) - 0.05f * IgnoredCautions);
	ResultText = FString::Printf(TEXT("到着予定との差 %s%s　燃料 %.0f%%（見込み %.0f%%）　注意の無視 %d 件 → 航路の評価 ×%.2f"),
		Err > 0.f ? TEXT("遅れ ") : TEXT("早着 "), *MinSec(FMath::Abs(Err)), 100.f - ShipNum(TEXT("Fuel"), 100.f), FuelEstPct,
		IgnoredCautions, RouteBonus);
}

void ARoutePlanner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateNav();
	if (bOpen)
	{
		UpdateCursor();
	}
	PushHud();
}

void ARoutePlanner::UpdateNav()
{
	if (Waypoints.Num() < 2 || !Ship)
	{
		return;
	}
	ActiveLeg = FMath::Clamp(ActiveLeg, 1, Waypoints.Num() - 1);
	const FVector2D P = ShipPos();
	const FVector2D A = Waypoints[ActiveLeg - 1].Pos, B = Waypoints[ActiveLeg].Pos;
	const FVector2D AB = B - A;
	const float Len = FMath::Max(AB.Size(), 1.f);
	const float Along = FVector2D::DotProduct(P - A, AB) / Len;
	CrossTrackM = FVector2D::CrossProduct(AB, P - A) / Len / 100.f;
	NextDistM = FVector2D::Distance(B, P) / 100.f;
	NextBearing = Bearing(B - P);
	if (bStarted && ActiveLeg < Waypoints.Num() - 1 && (NextDistM < ArriveDistM || Along > Len))
	{
		++ActiveLeg;
	}
	const int32 State = FMath::RoundToInt(ShipNum(TEXT("MissionState"), 0.f));
	// Phase 16e: on the open sea of a real voyage the harbour route means nothing; the voyage banner guides instead
	const UShipVoyageComponent* VC = Ship->FindComponentByClass<UShipVoyageComponent>();
	if (VC && VC->Stage == EVoyageStage::OpenSea)
	{
		bOffRoute = false;
		NavText = TEXT("外洋：O で世界地図（航路・天気・早送り）");
		return;
	}
	bOffRoute = State == 1 && FMath::Abs(CrossTrackM) > OffRouteWarnM;
	if (State == 1)
	{
		NavText = FString::Printf(TEXT("航路：WP%d まで %.1f km・針路 %03.0f°・横ずれ %s %.0f m"), ActiveLeg, NextDistM / 1000.f, NextBearing,
			CrossTrackM > 0.f ? TEXT("右") : TEXT("左"), FMath::Abs(CrossTrackM));
		if (bOffRoute)
		{
			NavText += FString::Printf(TEXT("　⚠ 航路から %.0f m 外れています（このまま戻るか、M→J で今の位置から引き直す）"), FMath::Abs(CrossTrackM));
		}
	}
	else if (State == 2)
	{
		NavText = ResultText;
	}
	else if (Danger > 0)
	{
		NavText = TEXT("✖ 航路に危険があります：出港できません（M で海図を開いて直す）");
	}
	else if (Caution > 0)
	{
		NavText = TEXT("△ 航路に注意があります：Space をもう一度押すと出港します（M で海図）");
	}
	else
	{
		NavText = FString::Printf(TEXT("航路：WP0→WP%d　%.1f km・所要 %s（M で海図を開いて航路を決める）"), Waypoints.Num() - 1, TotalDistM / 1000.f,
			*MinSec(TotalTimeS));
	}
}

void ARoutePlanner::PushHud()
{
	UObject* Hud = ObjProp(Ship, TEXT("HUD"));
	if (!Hud)
	{
		return;
	}
	if (UFunction* F = Hud->FindFunction(TEXT("UpdateRouteHUD")))
	{
		struct FParams
		{
			FString Info;
		} Params{ NavText };
		Hud->ProcessEvent(F, &Params);
	}
}
