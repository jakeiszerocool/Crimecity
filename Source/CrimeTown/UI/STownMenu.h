#pragma once
#include "Core/TownTypes.h"
#include "UI/STownScreen.h"

class SBox;

// The pause menu: you, your body, the skill tree, the map, the journal, and the game itself. Q and E flip between the pages.
class STownMenu : public STownScreen
{
public:
	SLATE_BEGIN_ARGS(STownMenu) : _Page(0) {}
		SLATE_ARGUMENT(ATownHud*, Hud)
		SLATE_ARGUMENT(int32, Page)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void Turn(int32 To);
	void Pick(Town::Act What, int32 Extra);
	TSharedRef<SWidget> YouPage();
	TSharedRef<SWidget> BodyPage();
	TSharedRef<SWidget> MapPage();
	TSharedRef<SWidget> JournalPage();
	TSharedRef<SWidget> GamePage();
	TSharedPtr<SBox> Holder;
	int32 Page = 0;
	TSharedRef<SWidget> Bag();
	bool IsOpenAir() const; // the town, or the map, shows behind this page
	int32 PickedPart = INDEX_NONE;  // on the body page
	int32 PickedThing = INDEX_NONE; // in the bag
	int32 SeenSheet = -1;
	int32 SeenOptions = -1;
};
