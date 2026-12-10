#include "CasinoSlotWidget.h"
#include "CasinoMath.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

FText UCasinoSlotWidget::SymbolName(int32 Symbol)
{
	static const TCHAR* Names[CasinoMath::NumSymbols] = { TEXT("紋章"), TEXT("船"), TEXT("錨"), TEXT("羅針盤"), TEXT("カモメ"), TEXT("波") };
	return FText::FromString(Symbol >= 0 && Symbol < CasinoMath::NumSymbols ? Names[Symbol] : TEXT("?"));
}

FLinearColor UCasinoSlotWidget::SymbolColor(int32 Symbol)
{
	static const FLinearColor Colors[CasinoMath::NumSymbols] = {
		FLinearColor(1.f, 0.78f, 0.15f), FLinearColor(0.95f, 0.95f, 0.95f), FLinearColor(0.55f, 0.7f, 0.95f),
		FLinearColor(1.f, 0.5f, 0.2f), FLinearColor(0.8f, 0.85f, 0.85f), FLinearColor(0.3f, 0.85f, 1.f) };
	return Symbol >= 0 && Symbol < CasinoMath::NumSymbols ? Colors[Symbol] : FLinearColor::White;
}

UTextBlock* UCasinoSlotWidget::MakeText(int32 Size, const FLinearColor& Color, bool bCenter)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo F = T->GetFont();
	F.Size = Size;
	T->SetFont(F);
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetJustification(bCenter ? ETextJustify::Center : ETextJustify::Left);
	T->SetShadowOffset(FVector2D(1.5f, 1.5f));
	T->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f));
	return T;
}

TSharedRef<SWidget> UCasinoSlotWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Root;
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(FLinearColor(0.03f, 0.01f, 0.02f, 0.82f));
		Panel->SetPadding(FMargin(28.f, 18.f));
		UCanvasPanelSlot* CS = Root->AddChildToCanvas(Panel);
		CS->SetAnchors(FAnchors(0.5f, 0.62f));
		CS->SetAlignment(FVector2D(0.5f, 0.5f));
		CS->SetAutoSize(true);
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Col);

		UTextBlock* Title = MakeText(20, FLinearColor(1.f, 0.8f, 0.35f), true);
		Title->SetText(FText::FromString(TEXT("スロット「波頭」　1 ライン")));
		Col->AddChildToVerticalBox(Title);

		UHorizontalBox* Reels = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Col->AddChildToVerticalBox(Reels)->SetPadding(FMargin(0.f, 10.f));
		Cells.Reset();
		for (int32 R = 0; R < 3; ++R)
		{
			UBorder* Win = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Win->SetBrushColor(FLinearColor(0.92f, 0.9f, 0.84f, 0.12f));
			Win->SetPadding(FMargin(6.f, 4.f));
			USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Size->SetWidthOverride(170.f);
			Size->SetContent(Win);
			Reels->AddChildToHorizontalBox(Size)->SetPadding(FMargin(6.f, 0.f));
			UVerticalBox* RCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Win->SetContent(RCol);
			for (int32 Row = 0; Row < 3; ++Row)
			{
				UTextBlock* T = MakeText(Row == 1 ? 34 : 17, FLinearColor::White, true);
				RCol->AddChildToVerticalBox(T);
				Cells.Add(T);
			}
		}
		InfoText = MakeText(18, FLinearColor(0.95f, 0.95f, 0.95f), true);
		Col->AddChildToVerticalBox(InfoText);
		ResultText = MakeText(22, FLinearColor(1.f, 0.85f, 0.4f), true);
		Col->AddChildToVerticalBox(ResultText)->SetPadding(FMargin(0.f, 4.f));
		UTextBlock* Pays = MakeText(15, FLinearColor(0.8f, 0.78f, 0.72f), true);
		FString P = TEXT("配当（賭け金の倍）：");
		for (int32 S = 0; S < CasinoMath::NumSymbols; ++S)
		{
			P += FString::Printf(TEXT("%s×3 %d　"), *SymbolName(S).ToString(), CasinoMath::TriplePay[S]);
		}
		P += FString::Printf(TEXT("\nカモメ×2 %d　｜　チップは出港と寄港地で 500 補充（上限 5,000）"), CasinoMath::TwoGullPay);
		Pays->SetText(FText::FromString(P));
		Col->AddChildToVerticalBox(Pays)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		UTextBlock* Help = MakeText(15, FLinearColor(0.9f, 0.9f, 0.9f), true);
		Help->SetText(FText::FromString(TEXT("スペース：回す　↑↓：賭け金　マウス：見回す　E：席を立つ")));
		Col->AddChildToVerticalBox(Help)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
	return Super::RebuildWidget();
}

void UCasinoSlotWidget::SetReel(int32 R, int32 Stop, bool bSpinning)
{
	for (int32 Row = 0; Row < 3; ++Row)
	{
		if (!Cells.IsValidIndex(R * 3 + Row) || !Cells[R * 3 + Row])
		{
			continue;
		}
		const int32 Sym = CasinoMath::StripSymbol(Stop - 1 + Row);
		FLinearColor C = SymbolColor(Sym);
		C.A = Row == 1 ? (bSpinning ? 0.55f : 1.f) : 0.35f;
		Cells[R * 3 + Row]->SetText(SymbolName(Sym));
		Cells[R * 3 + Row]->SetColorAndOpacity(FSlateColor(C));
	}
}

void UCasinoSlotWidget::SetInfo(int32 Bet, int64 Chips)
{
	if (InfoText)
	{
		InfoText->SetText(FText::FromString(FString::Printf(TEXT("賭け %d チップ　　手持ち %s チップ"), Bet,
			*FText::AsNumber(Chips).ToString())));
	}
}

void UCasinoSlotWidget::SetResult(const FText& Text, const FLinearColor& Color)
{
	if (ResultText)
	{
		ResultText->SetText(Text);
		ResultText->SetColorAndOpacity(FSlateColor(Color));
	}
}
