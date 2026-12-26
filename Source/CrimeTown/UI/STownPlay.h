#pragma once
#include "Core/TownTypes.h"
#include "UI/STownScreen.h"

class STownPlayBoard;
class SVerticalBox;
class UTownPlayComponent;

// A mini-game. The town keeps moving behind it. What the rules are is up to the brain; this draws them and passes on moves.
class STownPlay : public STownScreen
{
public:
	SLATE_BEGIN_ARGS(STownPlay) {}
		SLATE_ARGUMENT(ATownHud*, Hud)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual TSharedRef<SWidget> FirstFocus() override;

private:
	UTownPlayComponent* Play() const;
	void Fill();                // what to choose from this round
	void Act();                 // try the lock, stop the pour
	void Pick(int32 Choice);
	float RoundTime() const;
	FText Status() const;

	Town::GameBoard Board;
	int32 Number = 0;
	int32 SeenTurn = -1;
	int32 SeenRound = -1;
	bool bRemembering = false;  // still reading the list
	double RoundStart = 0.0;
	double EndedAt = 0.0;
	double FlashUntil = 0.0;
	int32 Turning = 0;          // -1 or 1 while a key is down
	float Dial = 0.5f;
	TSharedPtr<STownPlayBoard> Drawing;
	TSharedPtr<SVerticalBox> Choices;
	TSharedPtr<SWidget> FirstChoice;
};
