#pragma once
#include "Core/TownTypes.h"
#include "UI/TownStyle.h"

class ATownHud;
class ATownPlayer;

// The small display while you walk around: compass, clock, health and needs, news, what people say, and what E would do.
class STownDisplay : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STownDisplay) {}
		SLATE_ARGUMENT(ATownHud*, Hud)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	const ATownPlayer* Me() const;
	TSharedRef<SWidget> Hurt(int32 Which);
	TSharedRef<SWidget> Need(int32 Which);
	TSharedRef<SWidget> Wish(int32 Which);
	TSharedRef<SWidget> Prompt(const TCHAR* KeyName, FString STownDisplay::* Text);
	void Look();

	TWeakObjectPtr<ATownHud> Hud;
	double NextLook = 0.0;
	// Looked up a few times a second, then only read by the widgets.
	FString Clock, Weather, Mood, Money, News, Notice, Speech, PromptE, PromptQ, PromptF, Wanted;
	static constexpr int32 MostHurts = 5;
	FString Hurts[MostHurts];
	int32 HurtStages[MostHurts] = {};
	float Health = 1.f;
	float Breath = 1.f;
	int32 Needs[static_cast<int32>(Town::Feeling::Count)] = {};
	int32 MoodBand = 2;
	static constexpr int32 MostWishes = 4;
	struct FWish { FString Text; float Done = 0.f; bool bDream = false; };
	FWish Wishes[MostWishes];
	bool bAsleep = false;
	bool bWalking = true; // no screen is open
};

// The strip along the top: which way you're facing, and where your home, job and waypoint are.
class STownCompass : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STownCompass) {}
		SLATE_ARGUMENT(ATownHud*, Hud)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(640.0, 58.0); }

private:
	TWeakObjectPtr<ATownHud> Hud;
};
