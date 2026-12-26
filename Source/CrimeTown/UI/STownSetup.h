#pragma once
#include "Core/TownTypes.h"
#include "UI/STownScreen.h"

class SVerticalBox;

// The first screen of a new life: who you are, and where your points go. It can't be skipped, so Escape does nothing.
class STownSetup : public STownScreen
{
public:
	SLATE_BEGIN_ARGS(STownSetup) {}
		SLATE_ARGUMENT(ATownHud*, Hud)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void Fill();
	void Do(Town::Act What, int32 Extra = 0);
	TSharedPtr<SVerticalBox> Rows;
	int32 SeenVersion = -1;
};
