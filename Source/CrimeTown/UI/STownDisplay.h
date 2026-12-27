#pragma once
#include "Core/TownTypes.h"
#include "UI/TownStyle.h"

class ATownHud;
class ATownPlayer;

// The small display while you walk around. The clock, the money and a small map are always there. Everything else shows up when it matters:
// a need once you feel it, an injury that can't wait, something you picked up, what a key would do, what people say.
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
	TSharedRef<SWidget> Toast(TCHAR Mark, const FLinearColor& Color, FString STownDisplay::* Text, double STownDisplay::* Until);
	Town::Rarity Tier() const; // of the thing you just picked up
	void Look(double Time);

	TWeakObjectPtr<ATownHud> Hud;
	double NextLook = 0.0;
	double Began = 0.0;
	// Looked up a few times a second, then only read by the widgets.
	FString Clock, Weather, Money, Gained, News, Notice, Speaker, Speech, PromptE, PromptQ, PromptF, Wanted;
	double NoticeUntil = 0.0, NewsUntil = 0.0, GainedUntil = 0.0, WishesUntil = 0.0, FoundUntil = 0.0; // when each goes away
	int32 LastMoney = MIN_int32;
	bool bGainedMore = true;
	FString LastWishes;
	TMap<int32, int32> LastBag;
	int32 LastBagVersion = 0;
	int32 Found = INDEX_NONE; // the thing you just picked up
	static constexpr int32 MostHurts = 4;
	FString Hurts[MostHurts];
	int32 HurtStages[MostHurts] = {};
	float Health = 1.f;
	float Breath = 1.f;
	static constexpr int32 Feelings = static_cast<int32>(Town::Feeling::Count);
	int32 Needs[Feelings + 1] = {}; // the last one is the mood, upside down
	static constexpr int32 MostWishes = 4;
	struct FWish { FString Text; float Done = 0.f; bool bDream = false; };
	FWish Wishes[MostWishes];
	bool bAsleep = false;
	bool bWalking = true; // no screen is open
	bool bInTown = true;  // the town is in view
};

// The map in the corner. It turns with you, so up is always the way you face.
class STownMinimap : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STownMinimap) {}
		SLATE_ARGUMENT(ATownHud*, Hud)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(300.0, 206.0); }

private:
	TWeakObjectPtr<ATownHud> Hud;
	FSlateBrush Picture;
};
