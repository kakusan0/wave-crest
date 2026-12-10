// Phase 19b: the slot machine's screen while seated (built in code, no widget asset).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CasinoSlotWidget.generated.h"

class UTextBlock;

UCLASS()
class MYPROJECT_API UCasinoSlotWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** reel R shows the stops Stop-1 (top), Stop (the line) and Stop+1 (bottom); bSpinning dims and blurs it */
	void SetReel(int32 R, int32 Stop, bool bSpinning);
	void SetInfo(int32 Bet, int64 Chips);
	void SetResult(const FText& Text, const FLinearColor& Color);
	static FText SymbolName(int32 Symbol);
	static FLinearColor SymbolColor(int32 Symbol);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
private:
	UTextBlock* MakeText(int32 Size, const FLinearColor& Color, bool bCenter);
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> Cells;   // reel * 3 + row
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResultText;
};
