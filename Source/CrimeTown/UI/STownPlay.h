#pragma once
#include "Core/TownTypes.h"
#include "UI/STownScreen.h"

class ATownBench;
class STownPlayBoard;
class SVerticalBox;
class UTownPlayComponent;

// A mini-game. ATownBench shows the thing itself, in 3D in front of you, and this writes the words over it and passes on moves. The rules are up to the brain.
class STownPlay : public STownScreen
{
public:
	SLATE_BEGIN_ARGS(STownPlay) {}
		SLATE_ARGUMENT(ATownHud*, Hud)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~STownPlay() override;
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
	FSlateColor StatusColor() const;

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
	TSharedPtr<SVerticalBox> Sheet; // the same, written on the paper in the scene
	bool bPaper = false;
	FVector2f SheetAt = FVector2f::ZeroVector;
	FVector2f SheetSize = FVector2f::ZeroVector;
	TWeakObjectPtr<ATownBench> Bench;
	TSharedPtr<SWidget> FirstChoice;
};
