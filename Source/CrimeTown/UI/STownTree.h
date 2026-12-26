#pragma once
#include "Core/TownTypes.h"
#include "UI/TownStyle.h"

class ATownHud;
class SBox;

// The skill tree. Each skill grows upward: a first perk, two that build on it, and one at the top.
class STownTree : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STownTree) {}
		SLATE_ARGUMENT(ATownHud*, Hud)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	void Fill();
	void Pick(int32 Which);
	TSharedRef<SWidget> Branch(const Town::Player& Who, Town::Skill Of);
	TSharedRef<SWidget> Details(const Town::Player& Who);
	TWeakObjectPtr<ATownHud> Hud;
	TSharedPtr<SBox> Holder;
	int32 Picked = 0;
	int32 SeenVersion = -1;
	bool bRefill = false;
};
