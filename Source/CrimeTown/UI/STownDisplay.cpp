#include "UI/STownDisplay.h"
#include "CrimeTown.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "NPC/TownNpc.h"
#include "Player/TownPlayer.h"
#include "Rendering/DrawElements.h"
#include "UI/TownHud.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "World/TownGameState.h"
#include "World/TownProps.h"

using namespace TownUi;

namespace
{
FLinearColor StageTint(int32 Stage) { return Stage >= 3 ? Bad() : Stage == 2 ? Warn() : White(); }

// A need: its icon, and a ring that empties.
class STownRing : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STownRing) : _Glyph(0), _Value(0.f), _Color(FLinearColor::White) {}
		SLATE_ARGUMENT(TCHAR, Glyph)
		SLATE_ATTRIBUTE(float, Value)
		SLATE_ATTRIBUTE(FLinearColor, Color)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs) { Mark = InArgs._Glyph; Value = InArgs._Value; Color = InArgs._Color; ForceVolatile(true); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(50.0, 50.0); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		const FVector2f Middle(25.f, 25.f);
		PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2f(0.f, 0.f), FVector2f(50.f, 50.f), FLinearColor::White, Plate(Ink(0.62f), Ink(), 25.f));
		PaintArc(OutDrawElements, LayerId + 1, AllottedGeometry, Middle, 22.5f, 0.f, 360.f, Edge(), 3.5f);
		const float Left = FMath::Clamp(Value.Get(), 0.f, 1.f);
		if (Left > 0.01f) { PaintArc(OutDrawElements, LayerId + 2, AllottedGeometry, Middle, 22.5f, 0.f, 360.f * Left, Color.Get(), 3.5f); }
		PaintIcon(OutDrawElements, LayerId + 3, AllottedGeometry, Middle, Mark, 18, White());
		return LayerId + 3;
	}

private:
	TCHAR Mark = 0;
	TAttribute<float> Value;
	TAttribute<FLinearColor> Color;
};
}

void STownDisplay::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	SetCanTick(true);
	SetVisibility(EVisibility::HitTestInvisible);
	Began = FSlateApplication::Get().GetCurrentTime();
	const auto ShowIf = [](auto Test) { return TAttribute<EVisibility>::CreateLambda([Test]() { return Test() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }); };
	const auto Read = [](const FString& Text) { return TAttribute<FText>::CreateLambda([Source = &Text]() { return FText::FromString(*Source); }); };
	const auto Now = []() { return FSlateApplication::Get().GetCurrentTime(); };
	const TSharedRef<SVerticalBox> Pains = SNew(SVerticalBox);
	for (int32 Index = 0; Index < MostHurts; ++Index) { Pains->AddSlot().AutoHeight() [ Hurt(Index) ]; }
	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
	for (int32 Index = 0; Index <= Feelings; ++Index) { Column->AddSlot().AutoHeight() [ Need(Index) ]; }
	const TSharedRef<SVerticalBox> Wishlist = SNew(SVerticalBox);
	for (int32 Index = 0; Index < MostWishes; ++Index) { Wishlist->AddSlot().AutoHeight() [ Wish(Index) ]; }

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot() [ SNew(SBox).Visibility(ShowIf([this]() { return bWalking; })) [ SNew(STownScrim).Top(0.24f).Bottom(0.34f).Dark(0.58f) ] ]
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(Fill()).BorderBackgroundColor(Ink(0.86f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
			.Visibility(ShowIf([this]() { return bAsleep; }))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center) [ Glyph(Icon::Moon, 48, FSlateColor(White())) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 14.f, 0.f, 0.f) [ Label(FString(TEXT("Asleep")), 48, White(), EFace::Black) ]
			]
		]
		// What just happened
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(56.f, 48.f)
		[
			SNew(SBox).WidthOverride(500.f).Visibility(ShowIf([this]() { return bWalking; }))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight() [ Toast(Icon::Bell, Accent(), &STownDisplay::Notice, &STownDisplay::NoticeUntil) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 18.f)
				[
					SNew(SHorizontalBox).Visibility(ShowIf([this, Now]() { return Found != INDEX_NONE && Now() < FoundUntil; }))
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(84.f).HeightOverride(84.f)
						[
							SNew(SBorder).Padding(FMargin(6.f)).BorderImage_Lambda([this]() { return Plate(Faded(TierColor(Tier()), 0.45f), TierColor(Tier()), 8.f, 2.f); })
							[
								SNew(SImage).Image_Lambda([this]() { return Hud.IsValid() && Found != INDEX_NONE ? Hud->GetThing(Found) : nullptr; })
							]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18.f, 0.f, 0.f, 0.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight() [ Label(TAttribute<FText>::CreateLambda([this]() { return FText::FromString(Found == INDEX_NONE ? FString() : ThingName(Found)); }), 24, FSlateColor(White()), EFace::Black) ]
						+ SVerticalBox::Slot().AutoHeight()
						[
							Label(TAttribute<FText>::CreateLambda([this]() { return FText::FromString(FString(UTF8_TO_TCHAR(Town::ToText(Tier())))); }), 14, TAttribute<FSlateColor>::CreateLambda([this]() { return FSlateColor(TierColor(Tier())); }), EFace::Bold)
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight() [ Toast(Icon::News, White(), &STownDisplay::News, &STownDisplay::NewsUntil) ]
			]
		]
		// The time and the money, and for a while what you want
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(56.f, 40.f)
		[
			SNew(SVerticalBox).Visibility(ShowIf([this]() { return bWalking; }))
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right) [ Label(Read(Clock), 36, FSlateColor(White()), EFace::Black) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 2.f, 0.f, 0.f) [ Label(Read(Weather), 14, FSlateColor(White(0.8f))) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 10.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth() [ Label(Read(Money), 28, FSlateColor(White()), EFace::Black) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(14.f, 0.f, 0.f, 2.f)
				[
					SNew(SBox).Visibility(ShowIf([this, Now]() { return Now() < GainedUntil; }))
					[
						Label(Read(Gained), 22, TAttribute<FSlateColor>::CreateLambda([this]() { return FSlateColor(bGainedMore ? Good() : Bad()); }), EFace::Black)
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 12.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox).Visibility(ShowIf([this]() { return !Wanted.IsEmpty(); }))
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f) [ Glyph(Icon::Siren, 20, FSlateColor(Bad())) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ Label(Read(Wanted), 16, FSlateColor(White()), EFace::Bold) ]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 22.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(330.f).Visibility(ShowIf([this, Now]() { return bWalking && !bAsleep && Now() < WishesUntil; })) [ Wishlist ]
			]
		]
		// Where you are and how you are
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(56.f, 48.f)
		[
			SNew(SHorizontalBox).Visibility(ShowIf([this]() { return bWalking && !bAsleep; }))
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f) [ Pains ]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox).Visibility(ShowIf([this]() { return !Goal.IsEmpty(); }))
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 8.f) [ Glyph(Icon::Pin, 16, FSlateColor(Accent())) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 0.f, 8.f) [ Label(Read(Goal), 15, FSlateColor(White()), EFace::Bold) ]
				]
				+ SVerticalBox::Slot().AutoHeight() [ SNew(STownMinimap).Hud(InArgs._Hud) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f) [ SNew(STownBar).Width(300.f).Height(6.f).Value_Lambda([this]() { return Health; }).Color_Lambda([this]() { return Health < 0.35f ? Bad() : White(); }) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(STownBar).Width(300.f).Height(3.f).Value_Lambda([this]() { return Breath; }).Color(Accent())
					.Visibility(TAttribute<EVisibility>::CreateLambda([this]() { return Breath < 0.99f ? EVisibility::HitTestInvisible : EVisibility::Hidden; }))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(20.f, 0.f, 0.f, 12.f) [ Column ]
		]
		// What people say
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 120.f)
		[
			SNew(SBox).MaxDesiredWidth(780.f).Visibility(ShowIf([this]() { return bWalking && !Speech.IsEmpty(); }))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center) [ Label(Read(Speaker), 14, FSlateColor(White(0.75f)), EFace::Bold) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 0.f)
				[
					SNew(STextBlock).Text(Read(Speech)).Font(Font(EFace::Regular, 19)).ColorAndOpacity(FSlateColor(White())).AutoWrapText(true).Justification(ETextJustify::Center)
					.ShadowOffset(FVector2D(0.0, 2.0)).ShadowColorAndOpacity(Ink(0.85f))
				]
			]
		]
		// What the keys would do
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(56.f, 52.f)
		[
			SNew(SVerticalBox).Visibility(ShowIf([this]() { return bWalking && !bAsleep; }))
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right) [ Prompt(TEXT("E"), &STownDisplay::PromptE) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right) [ Prompt(TEXT("Q"), &STownDisplay::PromptQ) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right) [ Prompt(TEXT("F"), &STownDisplay::PromptF) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 14.f, 0.f, 0.f)
			[
				// Only until you know it's there.
				SNew(SBox).Visibility(ShowIf([this, Now]() { return Now() < Began + 90.0; })) [ Hint(TEXT("Menu"), TEXT("Tab")) ]
			]
		]
	];
}

Town::Rarity STownDisplay::Tier() const { return Found == INDEX_NONE ? Town::Rarity::Common : Town::Things()[static_cast<size_t>(Found)].Tier; }

TSharedRef<SWidget> STownDisplay::Toast(TCHAR Mark, const FLinearColor& Color, FString STownDisplay::* Text, double STownDisplay::* Until)
{
	const TSharedRef<STextBlock> Line = Label(TAttribute<FText>::CreateLambda([this, Text]() { return FText::FromString(this->*Text); }), 16, FSlateColor(White()), EFace::Bold);
	Line->SetAutoWrapText(true);
	return SNew(SHorizontalBox)
		.Visibility_Lambda([this, Text, Until]() { return (this->*Text).IsEmpty() || FSlateApplication::Get().GetCurrentTime() > this->*Until ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, 0.f, 16.f, 18.f) [ Glyph(Mark, 26, FSlateColor(Color)) ]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Top).Padding(0.f, 5.f, 0.f, 18.f) [ Line ];
}

// An injury that can't wait. The rest is on the body page.
TSharedRef<SWidget> STownDisplay::Hurt(int32 Which)
{
	const TAttribute<FSlateColor> Color = TAttribute<FSlateColor>::CreateLambda([this, Which]() { return FSlateColor(StageTint(HurtStages[Which])); });
	return SNew(SHorizontalBox)
		.Visibility_Lambda([this, Which]() { return Hurts[Which].IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 6.f) [ Glyph(Icon::Bandaids, 17, Color) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 0.f, 6.f) [ Label(TAttribute<FText>::CreateLambda([this, Which]() { return FText::FromString(Hurts[Which]); }), 14, Color, EFace::Bold) ];
}

// A need stays out of sight until it starts to matter, and gets a word with it when it can't be put off much longer.
TSharedRef<SWidget> STownDisplay::Need(int32 Which)
{
	static const TCHAR Icons[] = {Icon::Food, Icon::Bed, Icon::Users, Icon::Smile, Icon::Shower, Icon::Bolt, Icon::Cold, Icon::Sad};
	static_assert(UE_ARRAY_COUNT(Icons) == Feelings + 1, "one icon for every feeling, and one for the mood");
	const auto Stage = [this, Which]() { return Town::FeelingStage(Needs[Which]); };
	return SNew(SHorizontalBox)
		.Visibility_Lambda([Stage]() { return Stage() > 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(STownRing).Glyph(Icons[Which]).Value_Lambda([this, Which]() { return 1.f - static_cast<float>(Needs[Which]) / 100.f; }).Color_Lambda([Stage]() { return StageTint(Stage()); })
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 8.f, 0.f, 0.f)
		[
			SNew(SBox).Visibility_Lambda([Stage]() { return Stage() >= 2 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				Label(TAttribute<FText>::CreateLambda([Stage, Which]() { return FText::FromString(Which == Feelings ? FString(TEXT("Miserable")) : FString(UTF8_TO_TCHAR(Town::FeelingText(static_cast<Town::Feeling>(Which), Stage())))); }), 14, FSlateColor(White()), EFace::Bold)
			]
		];
}

// Something you want right now. The dream comes last, in orange.
TSharedRef<SWidget> STownDisplay::Wish(int32 Which)
{
	const TSharedRef<STextBlock> Line = Label(TAttribute<FText>::CreateLambda([this, Which]() { return FText::FromString(Wishes[Which].Text); }), 14,
		TAttribute<FSlateColor>::CreateLambda([this, Which]() { return FSlateColor(Wishes[Which].bDream ? Accent() : White()); }), EFace::Bold);
	Line->SetAutoWrapText(true);
	Line->SetJustification(ETextJustify::Right);
	return SNew(SVerticalBox)
		.Visibility_Lambda([this, Which]() { return Wishes[Which].Text.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		+ SVerticalBox::Slot().AutoHeight() [ Line ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 4.f, 0.f, 0.f)
		[
			SNew(STownBar).Width(130.f).Height(4.f).Value_Lambda([this, Which]() { return Wishes[Which].Done; }).Color_Lambda([this, Which]() { return Wishes[Which].bDream ? Accent() : White(); })
			.Visibility(TAttribute<EVisibility>::CreateLambda([this, Which]() { return Wishes[Which].Done > 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }))
		]
		+ SVerticalBox::Slot().AutoHeight() [ SNew(SBox).HeightOverride(10.f) ];
}

TSharedRef<SWidget> STownDisplay::Prompt(const TCHAR* KeyName, FString STownDisplay::* Text)
{
	return SNew(SHorizontalBox)
		.Visibility_Lambda([this, Text]() { return (this->*Text).IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 14.f, 14.f, 0.f) [ Label(TAttribute<FText>::CreateLambda([this, Text]() { return FText::FromString(this->*Text); }), 17, FSlateColor(White()), EFace::Bold) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 14.f, 0.f, 0.f) [ Key(KeyName) ];
}

const ATownPlayer* STownDisplay::Me() const { return Hud.IsValid() ? Hud->GetTownPlayer() : nullptr; }

void STownDisplay::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	if (InCurrentTime < NextLook) { return; }
	NextLook = InCurrentTime + 0.1;
	Look(InCurrentTime);
}

void STownDisplay::Look(double Time)
{
	const ATownPlayer* Mine = Me();
	bWalking = Mine && !Hud->HasScreen();
	if (!Mine) { return; }
	const FTownSheet& Sheet = Mine->GetSheet();
	const FTownOptions& Options = Mine->GetOptions();
	const ATownGameState* State = Mine->GetWorld()->GetGameState<ATownGameState>();
	Clock = State ? ClockText(State->TownHour) : FString();
	Weather = State ? DayText(State->TownHour) + FString::Printf(TEXT(", %d\u00B0"), Town::TemperatureAt(State->TownHour)) : FString();
	const FString Heard = State ? State->News : FString();
	if (Heard != News) { News = Heard; NewsUntil = Time + 14.0; }
	if (Mine->GetNotice() != Notice) { Notice = Mine->GetNotice(); NoticeUntil = Time + 9.0; }

	const int32 Cash = Mine->GetCarried(), All = Cash + Mine->GetStashed();
	Money = FString::Printf(TEXT("$%d"), Cash);
	if (LastMoney != MIN_int32 && All != LastMoney)
	{
		bGainedMore = All > LastMoney;
		Gained = FString::Printf(TEXT("%s$%d"), bGainedMore ? TEXT("+") : TEXT("-"), FMath::Abs(All - LastMoney));
		GainedUntil = Time + 5.0;
	}
	if (Sheet.Version > 0) { LastMoney = All; }

	// Something new in the bag gets its picture on the screen.
	if (Sheet.Version != LastBagVersion)
	{
		TMap<int32, int32> Bag;
		for (int32 Index = 0; Index < FMath::Min(Sheet.BagThings.Num(), Sheet.BagCounts.Num()); ++Index)
		{
			const int32 Thing = Sheet.BagThings[Index], Count = Sheet.BagCounts[Index];
			if (Thing < 0 || Thing >= static_cast<int32>(Town::Things().size())) { continue; }
			Bag.Add(Thing, Count);
			if (LastBagVersion > 0 && Count > LastBag.FindRef(Thing) && (FoundUntil < Time || Town::Things()[static_cast<size_t>(Thing)].Tier > Tier())) { Found = Thing; FoundUntil = Time + 5.0; }
		}
		LastBag = MoveTemp(Bag);
		LastBagVersion = Sheet.Version;
	}

	Wanted = Sheet.Wanted > 0 ? FString::Printf(TEXT("Wanted, level %d of 3"), Sheet.Wanted) : FString();
	Health = static_cast<float>(Mine->GetHealth()) / static_cast<float>(FMath::Max(1, Mine->GetMaxHealth()));
	Breath = Mine->GetMaxBreath() > 0.f ? Mine->GetBreath() / Mine->GetMaxBreath() : 1.f; // nobody runs on a broken leg, so there is nothing to show
	// The worst first, because there is only room for a few.
	int32 Row = 0;
	for (int32 Stage = 4; Stage >= 1; --Stage)
	{
		for (int32 Index = 0; Index < FMath::Min(Sheet.Alarms.Num(), Sheet.AlarmStages.Num()) && Row < MostHurts; ++Index)
		{
			if (Sheet.AlarmStages[Index] == Stage) { Hurts[Row] = Sheet.Alarms[Index]; HurtStages[Row++] = Stage; }
		}
	}
	for (; Row < MostHurts; ++Row) { Hurts[Row].Empty(); }
	for (int32 Index = 0; Index < Feelings; ++Index) { Needs[Index] = Sheet.Feelings.IsValidIndex(Index) ? Sheet.Feelings[Index] : 0; }
	Needs[Feelings] = Sheet.MoodBand <= 0 ? FMath::Max(100 - Sheet.Mood, 80) : 0;
	FString Listed;
	for (int32 Index = 0; Index < MostWishes; ++Index)
	{
		Wishes[Index].Text = Sheet.Wants.IsValidIndex(Index) ? Sheet.Wants[Index] : FString();
		Wishes[Index].Done = Sheet.WantDone.IsValidIndex(Index) ? Sheet.WantDone[Index] : 0.f;
		Wishes[Index].bDream = Sheet.WantDreams.IsValidIndex(Index) && Sheet.WantDreams[Index];
		Listed += Wishes[Index].Text + FString::Printf(TEXT("%.2f"), Wishes[Index].Done);
	}
	if (Listed != LastWishes) { LastWishes = Listed; WishesUntil = Time + 14.0; }
	bAsleep = Mine->IsAsleep();
	const FVector From = ATownHud::MapSpotOf(Mine);
	Goal = Hud->Waypoint.IsSet() ? FString::Printf(TEXT("%s, %d m"), *Hud->Waypoint->Name, static_cast<int32>(FVector2D::Distance(Hud->Waypoint->At, FVector2D(From.X, From.Y)) / 100.0)) : FString();

	const ATownNpc* Near = bAsleep ? nullptr : Mine->FindNpc();
	const int32 Count = Options.CountIn(Town::ChoiceGroup::Place);
	FString Place = Options.Place;
	if (Count == 1)
	{
		// Only one thing to do, so the key does it right away.
		for (int32 Index = 0; Index < Options.Acts.Num(); ++Index) { if (Options.IsIn(Index, Town::ChoiceGroup::Place)) { Place = Options.Labels[Index]; } }
	}
	else if (Count == 0) { Place.Empty(); }
	PromptE = Near ? (Near->IsLying() ? TEXT("Check on ") : TEXT("Talk to ")) + Near->GetPersonName() : Place;
	PromptQ = Near ? Place : FString();
	const ATownLoot* Drawer = Mine->FindLoot();
	PromptF = Drawer ? FString::Printf(TEXT("Grab the $%d"), Drawer->GetValue()) : FString();

	// What the closest talking person says, as a subtitle.
	Speech.Empty();
	double Closest = FMath::Square(1200.0);
	for (TActorIterator<ATownNpc> It(Mine->GetWorld()); It; ++It)
	{
		const double Distance = FVector::DistSquared(It->GetActorLocation(), Mine->GetActorLocation());
		if (It->GetLastLine().IsEmpty() || It->IsDown() || Distance > Closest) { continue; }
		Closest = Distance;
		Speaker = It->GetPersonName();
		Speech = It->GetLastLine();
	}
}

void STownMinimap::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	ForceVolatile(true);
	Picture.DrawAs = ESlateBrushDrawType::Image;
	if (InArgs._Hud) { Picture.SetResourceObject(InArgs._Hud->GetMap(false)); }
}

int32 STownMinimap::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const ATownPlayer* Mine = Hud.IsValid() ? Hud->GetTownPlayer() : nullptr;
	if (!Mine) { return LayerId; }
	const FVector2f Size(AllottedGeometry.GetLocalSize()), Middle = Size * 0.5f + FVector2f(0.f, Size.Y * 0.12f); // more of what's ahead than of what's behind
	constexpr double Zoom = 0.0085; // screen units in a centimeter
	constexpr float Round = 14.f;
	const FVector From = ATownHud::MapSpotOf(Mine);
	const FVector2D Here(From.X, From.Y);
	const double Facing = FMath::DegreesToRadians(Mine->GetControlRotation().Yaw);
	const FVector2D Ahead(FMath::Cos(Facing), FMath::Sin(Facing)), Right(-Ahead.Y, Ahead.X);

	// The map, turned, cut to a rectangle with round corners. Drawn as a fan of triangles because a picture can only be cut square.
	PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2f(0.f, 0.f), Size, FLinearColor::White, Plate(Hex(30, 34, 38), Ink(), Round));
	if (Picture.GetResourceObject())
	{
		const FSlateRenderTransform Placed = AllottedGeometry.ToPaintGeometry().GetAccumulatedRenderTransform();
		TArray<FSlateVertex> Spots;
		TArray<SlateIndex> Order;
		const auto Add = [&](const FVector2f& At)
		{
			const FVector2D Off = FVector2D(At - Middle) / Zoom;
			const FVector2D Spot = (Here - Ahead * Off.Y + Right * Off.X - ATownHud::MapCorner()) / ATownHud::MapSize();
			Spots.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Placed, At, FVector2f(Spot), FColor::White));
		};
		Add(Size * 0.5f);
		const FVector2f Corners[] = {{Size.X - Round, Round}, {Size.X - Round, Size.Y - Round}, {Round, Size.Y - Round}, {Round, Round}};
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			for (int32 Step = 0; Step <= 6; ++Step)
			{
				const float Angle = FMath::DegreesToRadians(90.f * static_cast<float>(Corner) + 15.f * static_cast<float>(Step));
				Add(Corners[Corner] + FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)) * Round);
			}
		}
		for (int32 Index = 1; Index < Spots.Num(); ++Index)
		{
			Order.Add(0);
			Order.Add(static_cast<SlateIndex>(Index));
			Order.Add(static_cast<SlateIndex>(Index + 1 < Spots.Num() ? Index + 1 : 1));
		}
		FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId + 1, FSlateApplication::Get().GetRenderer()->GetResourceHandle(Picture), Spots, Order, nullptr, 0, 0);
	}
	PaintBox(OutDrawElements, LayerId + 2, AllottedGeometry, FVector2f(0.f, 0.f), Size, FLinearColor::White, Plate(FLinearColor::Transparent, White(0.3f), Round, 2.f));

	const auto Find = [&](const FVector2D& Spot, bool bKeep, FVector2f& Out)
	{
		const FVector2D Way = (Spot - Here) * Zoom;
		const FVector2f At = Middle + FVector2f(static_cast<float>(FVector2D::DotProduct(Way, Right)), static_cast<float>(-FVector2D::DotProduct(Way, Ahead)));
		Out = FVector2f(FMath::Clamp(At.X, 16.f, Size.X - 16.f), FMath::Clamp(At.Y, 16.f, Size.Y - 16.f));
		return bKeep || Out.Equals(At, 0.5f);
	};
	const auto Pin = [&](const FVector2f& At, TCHAR Mark, const FLinearColor& Color, int32 Layer)
	{
		PaintBox(OutDrawElements, Layer, AllottedGeometry, At - FVector2f(12.f, 12.f), FVector2f(24.f, 24.f), FLinearColor::White, Plate(Color, Ink(), 12.f, 2.f));
		PaintIcon(OutDrawElements, Layer + 1, AllottedGeometry, At, Mark, 10, Ink());
	};
	FVector2f At;
	// Yours first, then whatever still has room around it. Downtown is crowded.
	TArray<FVector2f> Taken;
	const TArray<FTownPlace> Places = Hud->Places();
	for (const bool bYours : {true, false})
	{
		for (const FTownPlace& Known : Places)
		{
			if (Known.bYours != bYours || !Find(Known.At, bYours, At) || Taken.ContainsByPredicate([&At](const FVector2f& Other) { return FVector2f::Distance(Other, At) < 27.f; })) { continue; }
			Taken.Add(At);
			Pin(At, Known.Icon, bYours ? Good() : White(), LayerId + (bYours ? 5 : 3));
		}
	}
	if (Find(Here + FVector2D(0.0, -1.0e7), true, At)) { PaintText(OutDrawElements, LayerId + 7, AllottedGeometry, At - FVector2f(5.f, 11.f), TEXT("N"), Font(EFace::Black, 14), White()); }
	if (Hud->Waypoint.IsSet())
	{
		Find(Hud->Waypoint.GetValue().At, true, At);
		PaintBox(OutDrawElements, LayerId + 7, AllottedGeometry, At - FVector2f(10.f, 10.f), FVector2f(20.f, 20.f), FLinearColor::White, Plate(Accent(), Ink(), 10.f, 3.f));
	}
	// You, in the middle, always facing up.
	const TArray<FVector2f> Arrow = {Middle + FVector2f(0.f, -13.f), Middle + FVector2f(9.f, 10.f), Middle + FVector2f(0.f, 5.f), Middle + FVector2f(-9.f, 10.f), Middle + FVector2f(0.f, -13.f)};
	PaintLines(OutDrawElements, LayerId + 9, AllottedGeometry, Arrow, Ink(), 8.f);
	PaintLines(OutDrawElements, LayerId + 10, AllottedGeometry, Arrow, White(), 4.f);
	return LayerId + 10;
}
