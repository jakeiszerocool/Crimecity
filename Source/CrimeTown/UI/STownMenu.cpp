#include "UI/STownMenu.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Player/TownPlayer.h"
#include "UI/STownBody.h"
#include "UI/STownMap.h"
#include "UI/STownTree.h"
#include "UI/TownHud.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "World/TownGameState.h"

using namespace TownUi;

namespace
{
constexpr int32 MenuPages = ETownPage::Count;
const TCHAR* const PageNames[MenuPages] = {TEXT("You"), TEXT("Body"), TEXT("Skills"), TEXT("Map"), TEXT("Journal"), TEXT("Game")};

FString Titled(const char* Text)
{
	FString Out(UTF8_TO_TCHAR(Text));
	if (!Out.IsEmpty()) { Out[0] = FChar::ToUpper(Out[0]); }
	return Out;
}

TSharedRef<SWidget> Section(const TCHAR* Name) { return SNew(SBox).Padding(FMargin(0.f, 0.f, 0.f, 8.f)) [ Label(FString(Name), 26, White(), EFace::Black) ]; }

// A name on the left, a value on the right.
TSharedRef<SWidget> Fact(const FString& Name, const FString& Value, const FLinearColor& Color)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 0.f, 8.f) [ Label(Name, 15, Dim()) ]
		+ SHorizontalBox::Slot().AutoWidth() [ Label(Value, 15, Color, EFace::Bold) ];
}
}

void STownMenu::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	SetCanTick(true);
	const TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	Tabs->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 26.f, 0.f) [ Key(TEXT("Q")) ];
	for (int32 Index = 0; Index < MenuPages; ++Index)
	{
		// The page you're on is bigger, the others wait in gray.
		const TSharedPtr<SButton> Tab = SNew(SButton).ButtonStyle(Bare()).ContentPadding(FMargin(0.f)).IsFocusable(false).OnClicked_Lambda([this, Index]() { Turn(Index); return FReply::Handled(); });
		const TWeakPtr<SButton> Self = Tab;
		const TSharedRef<STextBlock> Name = Label(FText::FromString(PageNames[Index]), 34, TAttribute<FSlateColor>::CreateLambda([this, Index, Self]()
		{
			const TSharedPtr<SButton> Mine = Self.Pin();
			return FSlateColor(Page == Index || (Mine.IsValid() && Mine->IsHovered()) ? White() : White(0.5f));
		}), EFace::Black);
		Name->SetFont(TAttribute<FSlateFontInfo>::CreateLambda([this, Index]() { return Font(EFace::Black, Page == Index ? 42 : 34); }));
		Tab->SetContent(Name);
		Tabs->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 26.f, 0.f) [ Tab.ToSharedRef() ];
	}
	Tabs->AddSlot().AutoWidth().VAlign(VAlign_Center) [ Key(TEXT("E")) ];

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBackgroundBlur).BlurStrength(20.f).Padding(FMargin(0.f)).Visibility_Lambda([this]() { return IsOpenAir() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[
				SNew(SBorder).BorderImage(Fill()).BorderBackgroundColor(Ink(0.74f))
			]
		]
		+ SOverlay::Slot()
		[
			SNew(SBox).Visibility_Lambda([this]() { return Page == ETownPage::You ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }) [ SNew(STownScrim).Left(0.46f).Right(0.46f).Top(0.2f).Dark(0.9f) ]
		]
		+ SOverlay::Slot()
		[
			SAssignNew(Holder, SBox).Padding(TAttribute<FMargin>::CreateLambda([this]() { return Page == ETownPage::Map ? FMargin(0.f) : FMargin(96.f, 148.f, 96.f, 92.f); }))
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(96.f, 52.f) [ SNew(SBox).HeightOverride(70.f) [ Tabs ] ]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(96.f, 52.f)
		[
			SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				Label(TAttribute<FText>::CreateLambda([this]() { return Me() ? FText::FromString(FString::Printf(TEXT("$%d"), Me()->GetCarried())) : FText::GetEmpty(); }), 34, FSlateColor(White()), EFace::Black)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				Label(TAttribute<FText>::CreateLambda([this]()
				{
					const ATownGameState* State = Me() ? Me()->GetWorld()->GetGameState<ATownGameState>() : nullptr;
					return State ? FText::FromString(DayText(State->TownHour) + TEXT(", ") + ClockText(State->TownHour)) : FText::GetEmpty();
				}), 14, FSlateColor(White(0.8f)))
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(96.f, 44.f)
		[
			SNew(SBox).MaxDesiredWidth(1100.f).Visibility_Lambda([this]() { return Page == ETownPage::Map ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[
				Label(TAttribute<FText>::CreateLambda([this]() { return Me() && Me()->GetFeed().Num() > 0 ? FText::FromString(Me()->GetFeed().Last()) : FText::GetEmpty(); }), 14, FSlateColor(White(0.8f)))
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(96.f, 40.f) [ SNew(SBox).Visibility(EVisibility::HitTestInvisible) [ Hint(TEXT("Back"), TEXT("Esc")) ] ]
	];
	Turn(InArgs._Page);
}

bool STownMenu::IsOpenAir() const { return Page == ETownPage::Map || (Page == ETownPage::You && Hud.IsValid() && Hud->HasPortrait()); }

void STownMenu::Turn(int32 To)
{
	Page = (To + MenuPages) % MenuPages;
	const ATownPlayer* Mine = Me();
	if (!Mine) { return; }
	Hud->ShowPortrait(Page == ETownPage::You);
	SeenSheet = Mine->GetSheet().Version;
	SeenOptions = Mine->GetOptions().Version;
	const bool bHadFocus = Holder->HasFocusedDescendants();
	switch (Page)
	{
	case ETownPage::You: Holder->SetContent(YouPage()); break;
	case ETownPage::Body: Holder->SetContent(BodyPage()); break;
	case ETownPage::Tree: Holder->SetContent(SNew(STownTree).Hud(Hud.Get())); break;
	case ETownPage::Map: Holder->SetContent(MapPage()); break;
	case ETownPage::Journal: Holder->SetContent(JournalPage()); break;
	default: Holder->SetContent(GamePage()); break;
	}
	if (bHadFocus) { FSlateApplication::Get().SetKeyboardFocus(AsShared()); } // the button that had it is gone
}

void STownMenu::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	STownScreen::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	const ATownPlayer* Mine = Me();
	if (!Mine) { return; }
	// In a shared game the town goes on, so keep these up to date. The tree looks after itself.
	const bool bStale = Mine->GetSheet().Version != SeenSheet || Mine->GetOptions().Version != SeenOptions;
	if (bStale && (Page == ETownPage::You || Page == ETownPage::Body || Page == ETownPage::Journal)) { Turn(Page); }
}

FReply STownMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Pressed = InKeyEvent.GetKey();
	const int32 Asked = Pressed == EKeys::B ? static_cast<int32>(ETownPage::Body) : Pressed == EKeys::K ? static_cast<int32>(ETownPage::Tree) : Pressed == EKeys::M ? static_cast<int32>(ETownPage::Map) : Pressed == EKeys::J ? static_cast<int32>(ETownPage::Journal) : INDEX_NONE;
	if (Pressed == EKeys::Tab || (Asked != INDEX_NONE && Asked == Page)) { Close(); return FReply::Handled(); }
	if (Asked != INDEX_NONE) { Turn(Asked); return FReply::Handled(); }
	if (Pressed == EKeys::Q) { Turn(Page - 1); return FReply::Handled(); }
	if (Pressed == EKeys::E) { Turn(Page + 1); return FReply::Handled(); }
	return STownScreen::OnKeyDown(MyGeometry, InKeyEvent);
}

// Picked by what it is, not by its place in a list that may have changed since.
void STownMenu::Pick(Town::Act What, int32 Extra)
{
	ATownPlayer* Mine = Me();
	if (!Mine) { return; }
	const FTownOptions& Latest = Mine->GetOptions();
	for (int32 Spot = 0; Spot < Latest.Acts.Num(); ++Spot) { if (Latest.Acts[Spot] == static_cast<int32>(What) && Latest.Extras[Spot] == Extra) { Mine->Choose(Spot); return; } }
}

TSharedRef<SWidget> STownMenu::YouPage()
{
	const ATownPlayer* Mine = Me();
	const FTownSheet& Sheet = Mine->GetSheet();
	const FTownOptions& Now = Mine->GetOptions();
	const Town::Player Who = Sheet.ToBrain();

	// The mood and what is behind it, then what would make it better.
	const TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
	const int32 Band = FMath::Clamp(Sheet.MoodBand, 0, static_cast<int32>(Town::MoodBand::Count) - 1);
	static const TCHAR* const Moods[] = {TEXT("Miserable"), TEXT("Feeling down"), TEXT("Feeling fine"), TEXT("Good mood"), TEXT("Feeling great")};
	static const TCHAR* const Learning[] = {TEXT("You learn 30% slower."), TEXT("You learn 15% slower."), TEXT(""), TEXT("You learn 10% faster."), TEXT("You learn 25% faster.")};
	static_assert(UE_ARRAY_COUNT(Learning) == static_cast<int32>(Town::MoodBand::Count) && UE_ARRAY_COUNT(Moods) == UE_ARRAY_COUNT(Learning), "one line for every mood");
	Left->AddSlot().AutoHeight() [ Label(FString(Moods[Band]), 54, White(), EFace::Black) ];
	if (*Learning[Band]) { Left->AddSlot().AutoHeight() [ Label(FString(Learning[Band]), 15, White(0.8f)) ]; }
	const TSharedRef<SVerticalBox> Causes = SNew(SVerticalBox);
	for (int32 Index = 0; Index < FMath::Min(Sheet.MoodCauses.Num(), Sheet.MoodChanges.Num()); ++Index)
	{
		const int32 Change = Sheet.MoodChanges[Index];
		Causes->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 5.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth() [ SNew(SBox).WidthOverride(52.f) [ Label(FString::Printf(TEXT("%s%d"), Change > 0 ? TEXT("+") : TEXT(""), Change), 15, Change > 0 ? Good() : Bad(), EFace::Bold) ] ]
			+ SHorizontalBox::Slot().FillWidth(1.f) [ Words(Sheet.MoodCauses[Index], 15, White(0.85f)) ]
		];
	}
	Left->AddSlot().AutoHeight().Padding(0.f, 16.f, 0.f, 30.f) [ Causes ];
	Left->AddSlot().AutoHeight() [ Section(TEXT("What you want")) ];
	if (Sheet.Wants.Num() == 0) { Left->AddSlot().AutoHeight() [ Label(TEXT("Nothing in particular right now."), 15, Dim()) ]; }
	for (int32 Index = 0; Index < FMath::Min3(Sheet.Wants.Num(), Sheet.WantDone.Num(), Sheet.WantPlaces.Num()); ++Index)
	{
		const bool bDream = Sheet.WantDreams.IsValidIndex(Index) && Sheet.WantDreams[Index];
		const int32 Place = Sheet.WantPlaces[Index];
		bool bCanDrop = false;
		for (int32 Spot = 0; Spot < Now.Acts.Num(); ++Spot) { bCanDrop = bCanDrop || (Now.Acts[Spot] == static_cast<int32>(Town::Act::DropWant) && Now.Extras[Spot] == Place); }
		Left->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 16.f, 0.f) [ Glyph(bDream ? Icon::Star : Icon::Heart, 22, FSlateColor(bDream ? Accent() : White())) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight() [ Words((bDream ? TEXT("Dream: ") : TEXT("")) + Sheet.Wants[Index], 15, White(), EFace::Bold) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 6.f, 0.f, 0.f) [ SNew(STownBar).Width(260.f).Value(Sheet.WantDone[Index]).Color(bDream ? Accent() : White()) ]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
			[
				SNew(SBox).Visibility(bCanDrop ? EVisibility::Visible : EVisibility::Collapsed)
				[
					SNew(STownOption).Label(TEXT("Let go")).Size(13).Center(true).OnPick_Lambda([this, Place]() { Pick(Town::Act::DropWant, Place); })
				]
			]
		];
	}

	const TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	Right->AddSlot().AutoHeight() [ Section(TEXT("How you're doing")) ];
	// Full is good for all of them, so one look is enough.
	const auto Gauge = [&Right](TCHAR Mark, const TCHAR* Name, const FString& State, float Share, const FLinearColor& Color)
	{
		Right->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ SNew(SBox).WidthOverride(36.f) [ Glyph(Mark, 18, FSlateColor(White())) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ SNew(SBox).WidthOverride(106.f) [ Label(FString(Name), 15, White(), EFace::Bold) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ SNew(STownBar).Width(160.f).Value(Share).Color(Color) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 0.f, 0.f) [ Label(State, 13, Color, EFace::Bold) ]
		];
	};
	const float Health = static_cast<float>(Mine->GetHealth()) / static_cast<float>(FMath::Max(1, Mine->GetMaxHealth()));
	Gauge(Icon::Heartbeat, TEXT("Health"), Sheet.bSick ? FString(TEXT("Sick")) : Health < 0.99f ? FString::Printf(TEXT("%d of %d"), Mine->GetHealth(), Mine->GetMaxHealth()) : FString(), Health, Health < 0.35f ? Bad() : Sheet.bSick ? Warn() : White());
	static const struct { TCHAR Mark; const TCHAR* Name; } Needs[] = {{Icon::Food, TEXT("Food")}, {Icon::Bed, TEXT("Rest")}, {Icon::Users, TEXT("Company")}, {Icon::Smile, TEXT("Fun")}, {Icon::Shower, TEXT("Clean")}, {Icon::Bolt, TEXT("Calm")}, {Icon::Cold, TEXT("Warmth")}};
	static_assert(UE_ARRAY_COUNT(Needs) == static_cast<int32>(Town::Feeling::Count), "one name for every feeling");
	for (int32 Index = 0; Index < FMath::Min(Sheet.Feelings.Num(), static_cast<int32>(Town::Feeling::Count)); ++Index)
	{
		const int32 Value = Sheet.Feelings[Index], Stage = Town::FeelingStage(Value);
		Gauge(Needs[Index].Mark, Needs[Index].Name, FString(UTF8_TO_TCHAR(Town::FeelingText(static_cast<Town::Feeling>(Index), Stage))), 1.f - static_cast<float>(Value) / 100.f, Stage >= 3 ? Bad() : Stage == 2 ? Warn() : White());
	}
	Right->AddSlot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f) [ Bag() ];

	Right->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f) [ Section(TEXT("Who you are")) ];
	Right->AddSlot().AutoHeight() [ Fact(TEXT("In the bank"), FString::Printf(TEXT("$%d"), Mine->GetStashed()), White()) ];
	Right->AddSlot().AutoHeight() [ Fact(TEXT("What people think"), Titled(TCHAR_TO_UTF8(*Sheet.Reputation)), White()) ];
	if (Sheet.Wanted > 0) { Right->AddSlot().AutoHeight() [ Fact(TEXT("Wanted"), FString::Printf(TEXT("Level %d of 3"), Sheet.Wanted), Bad()) ]; }
	const TSharedRef<SHorizontalBox> Born = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < static_cast<int32>(Town::Base::Count); ++Index)
	{
		Born->AddSlot().AutoWidth().Padding(0.f, 0.f, 15.f, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight() [ Label(FString::FromInt(Who.Traits[Index]), 28, White(), EFace::Black) ]
			+ SVerticalBox::Slot().AutoHeight() [ Label(Titled(Town::ToText(static_cast<Town::Base>(Index))), 13, White(0.75f)) ]
		];
	}
	Right->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f) [ Born ];

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth() [ SNew(SBox).WidthOverride(500.f) [ SNew(SScrollBox).ScrollBarThickness(FVector2D(4.0, 4.0)) + SScrollBox::Slot() [ Left ] ] ]
		+ SHorizontalBox::Slot().FillWidth(1.f)
		+ SHorizontalBox::Slot().AutoWidth() [ SNew(SBox).WidthOverride(470.f) [ SNew(SScrollBox).ScrollBarThickness(FVector2D(4.0, 4.0)) + SScrollBox::Slot() [ Right ] ] ];
}

// What you carry, best first. The color says how hard a thing is to come by.
TSharedRef<SWidget> STownMenu::Bag()
{
	const FTownSheet& Sheet = Me()->GetSheet();
	struct FItem { int32 Thing = 0, Count = 0, Worth = 0; };
	const TSharedRef<TArray<FItem>> Items = MakeShared<TArray<FItem>>();
	bool bStillThere = false;
	for (int32 Index = 0; Index < FMath::Min3(Sheet.BagThings.Num(), Sheet.BagCounts.Num(), Sheet.BagWorth.Num()); ++Index)
	{
		const int32 Thing = Sheet.BagThings[Index];
		if (Thing < 0 || Thing >= static_cast<int32>(Town::Things().size())) { continue; }
		bStillThere = bStillThere || Thing == PickedThing;
		FItem Next;
		Next.Thing = Thing;
		Next.Count = Sheet.BagCounts[Index];
		Next.Worth = Sheet.BagWorth[Index];
		Items->Add(Next);
	}
	if (!bStillThere) { PickedThing = Items->Num() > 0 ? (*Items)[0].Thing : INDEX_NONE; }
	const TSharedRef<SVerticalBox> Out = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f) [ Section(TEXT("Carrying")) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ Label(Sheet.BagRoom > 0 ? FString::Printf(TEXT("Room for %d more"), Sheet.BagRoom) : FString(TEXT("Full")), 14, Sheet.BagRoom > 0 ? White(0.75f) : Warn()) ]
		];
	if (Items->Num() == 0) { Out->AddSlot().AutoHeight() [ Label(TEXT("Your bag is empty."), 15, Dim()) ]; return Out; }

	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel);
	constexpr int32 Across = 5;
	for (int32 Index = 0; Index < Items->Num(); ++Index)
	{
		const FItem Item = (*Items)[Index];
		const FLinearColor Tier = TierColor(Town::Things()[static_cast<size_t>(Item.Thing)].Tier);
		const TSharedRef<SButton> Tile = SNew(SButton).ButtonStyle(Bare()).ContentPadding(FMargin(0.f)).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
			.OnHovered_Lambda([this, Item]() { PickedThing = Item.Thing; })
			.OnClicked_Lambda([this, Item]() { PickedThing = Item.Thing; return FReply::Handled(); })
			[
				SNew(SOverlay)
				+ SOverlay::Slot() [ SNew(SBorder).BorderImage(Plate(Faded(Tier, 0.34f), Tier, 7.f)) ]
				+ SOverlay::Slot().VAlign(VAlign_Bottom).Padding(5.f, 0.f, 5.f, 0.f) [ SNew(SBox).HeightOverride(4.f) [ SNew(SBorder).BorderImage(Plate(Tier, Tier, 2.f)) ] ]
				+ SOverlay::Slot().Padding(5.f) [ SNew(SImage).Image(Hud->GetThing(Item.Thing)) ]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 8.f, 7.f) [ Label(Item.Count > 1 ? FString::FromInt(Item.Count) : FString(), 14, White(), EFace::Bold) ]
				+ SOverlay::Slot() [ SNew(SBorder).BorderImage_Lambda([this, Item]() { return PickedThing == Item.Thing ? Plate(White(0.f), White(), 7.f, 3.f) : Plate(White(0.f), White(0.f), 7.f); }) ]
			];
		Grid->AddSlot(Index % Across, Index / Across) [ SNew(SBox).WidthOverride(92.f).HeightOverride(92.f).Padding(FMargin(0.f, 0.f, 8.f, 8.f)) [ Tile ] ];
	}
	Out->AddSlot().AutoHeight().HAlign(HAlign_Left) [ Grid ];
	const auto Picked = [this, Items]() { const int32 At = Items->IndexOfByPredicate([this](const FItem& Item) { return Item.Thing == PickedThing; }); return At == INDEX_NONE ? (*Items)[0] : (*Items)[At]; };
	const auto TierOf = [Picked]() { return Town::Things()[static_cast<size_t>(Picked().Thing)].Tier; };
	Out->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f) [ Label(TAttribute<FText>::CreateLambda([Picked]() { return FText::FromString(ThingName(Picked().Thing)); }), 26, FSlateColor(White()), EFace::Black) ];
	Out->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Label(TAttribute<FText>::CreateLambda([TierOf]() { return FText::FromString(FString(UTF8_TO_TCHAR(Town::ToText(TierOf())))); }), 15, TAttribute<FSlateColor>::CreateLambda([TierOf]() { return FSlateColor(TierColor(TierOf())); }), EFace::Bold)
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Label(TAttribute<FText>::CreateLambda([Picked]()
			{
				const FItem Item = Picked();
				return FText::FromString(Item.Worth <= 0 ? FString(TEXT(", not worth selling")) : Item.Count > 1 ? FString::Printf(TEXT(", all %d worth $%d"), Item.Count, Item.Worth) : FString::Printf(TEXT(", worth $%d"), Item.Worth));
			}), 15, FSlateColor(White()))
		]
	];
	return Out;
}

// The figure, what's wrong with the part you picked, layer by layer, and what you can do about it right here.
TSharedRef<SWidget> STownMenu::BodyPage()
{
	const FTownSheet& Sheet = Me()->GetSheet();
	const FTownOptions& Now = Me()->GetOptions();
	const auto StageOf = [&Sheet](int32 Part) { return Sheet.PartStages.IsValidIndex(Part) ? Sheet.PartStages[Part] : 0; };
	if (PickedPart == INDEX_NONE) // start with the worst one
	{
		PickedPart = static_cast<int32>(Town::BodyPart::Chest);
		for (int32 Part = 0; Part < Town::PartCount; ++Part) { if (StageOf(Part) > StageOf(PickedPart)) { PickedPart = Part; } }
	}
	const auto Offer = [this](const FString& Name, int32 Act, int32 Extra)
	{
		return SNew(STownOption).Label(Name).Glyph(Icon::FirstAid).OnPick_Lambda([this, Act, Extra]()
		{
			const Town::Act What = static_cast<Town::Act>(Act);
			Pick(What, Extra);
			// These start a mini-game, which can't open while this page keeps the town paused.
			if (What == Town::Act::StitchWound || What == Town::Act::TakeOutBullet || What == Town::Act::SplintBone) { Close(); }
		});
	};

	const TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox);
	Middle->AddSlot().AutoHeight() [ Section(*Titled(Town::ToText(static_cast<Town::BodyPart>(PickedPart)))) ];
	const FString Wrong = Sheet.PartTexts.IsValidIndex(PickedPart) ? Sheet.PartTexts[PickedPart] : FString();
	Middle->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 18.f) [ Words(Wrong.IsEmpty() ? FString(TEXT("Nothing wrong with it.")) : Wrong, 16, White()) ];
	static const TCHAR* const Layers[] = {TEXT("Skin"), TEXT("Muscle"), TEXT("Bone"), TEXT("Organs")};
	static_assert(UE_ARRAY_COUNT(Layers) == FTownSheet::LayersPerPart, "one name for every layer");
	for (int32 Layer = 0; Layer < FTownSheet::LayersPerPart; ++Layer)
	{
		const int32 Spot = PickedPart * FTownSheet::LayersPerPart + Layer;
		const int32 Harm = Sheet.PartLayers.IsValidIndex(Spot) ? Sheet.PartLayers[Spot] : 0;
		if (Harm < 0) { continue; } // no organs in there
		Middle->AddSlot().AutoHeight() [ Fact(Layers[Layer], Harm == 0 ? FString(TEXT("Whole")) : FString::Printf(TEXT("%d%% damaged"), Harm), Harm >= 50 ? Bad() : Harm > 0 ? Warn() : White()) ];
		Middle->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f) [ SNew(STownBar).Width(400.f).Value(1.f - static_cast<float>(Harm) / 100.f).Color(Harm >= 50 ? Bad() : Harm > 0 ? Warn() : White()) ];
	}
	const auto IsForPart = [&Now](int32 Index) { return Now.IsIn(Index, Town::ChoiceGroup::Body) && Now.Acts[Index] != static_cast<int32>(Town::Act::TakePills); };
	bool bAny = false;
	for (int32 Index = 0; Index < Now.Labels.Num(); ++Index)
	{
		if (!IsForPart(Index) || Now.Extras[Index] != PickedPart) { continue; }
		if (!bAny) { Middle->AddSlot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f) [ Section(TEXT("You could")) ]; }
		bAny = true;
		Middle->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f) [ Offer(Now.Labels[Index], Now.Acts[Index], Now.Extras[Index]) ];
	}
	if (!bAny && StageOf(PickedPart) >= 2)
	{
		Middle->AddSlot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f) [ Words(TEXT("There's nothing more you can do for it with what you have on you. The store sells bandages, disinfectant and painkillers. The farm supply store has suture kits and splints. The hospital does the rest."), 14, Dim()) ];
	}

	const TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	Right->AddSlot().AutoHeight() [ Section(TEXT("How you're holding up")) ];
	Right->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 18.f) [ Words(Sheet.Condition, 15, White()) ];
	for (int32 Index = 0; Index < Now.Labels.Num(); ++Index)
	{
		if (Now.IsIn(Index, Town::ChoiceGroup::Body) && !IsForPart(Index)) { Right->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f) [ Offer(Now.Labels[Index], Now.Acts[Index], Now.Extras[Index]) ]; }
	}
	// Everything that hurts, so the keyboard can get to it too.
	bool bHurt = false;
	for (int32 Stage = 4; Stage >= 1; --Stage)
	{
		for (int32 Part = 0; Part < Town::PartCount; ++Part)
		{
			if (StageOf(Part) != Stage) { continue; }
			if (!bHurt) { Right->AddSlot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f) [ Section(TEXT("Where it hurts")) ]; }
			bHurt = true;
			Right->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
			[
				SNew(STownOption).Label(Titled(Town::ToText(static_cast<Town::BodyPart>(Part)))).Note(Sheet.PartTexts.IsValidIndex(Part) ? Sheet.PartTexts[Part] : FString())
				.Lit(Part == PickedPart).OnPick_Lambda([this, Part]() { PickedPart = Part; Turn(ETownPage::Body); })
			];
		}
	}

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(20.f, 0.f, 80.f, 0.f)
		[
			SNew(STownBody).Sheet(&Sheet).Picked(PickedPart).OnPick_Lambda([this](int32 Part) { PickedPart = Part; Turn(ETownPage::Body); })
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 80.f, 0.f) [ SNew(SBox).WidthOverride(400.f) [ SNew(SScrollBox) + SScrollBox::Slot() [ Middle ] ] ]
		+ SHorizontalBox::Slot().FillWidth(1.f) [ SNew(SBox).MaxDesiredWidth(520.f) [ SNew(SScrollBox) + SScrollBox::Slot() [ Right ] ] ];
}

static FVector2D RideStop(int32 Extra)
{
	const int32 Spot = Extra - Town::RideToSpot, Work = Extra - Town::RideToWork;
	if (Spot >= 0 && Spot < static_cast<int32>(Town::Spots().size())) { return FVector2D(Town::Spots()[static_cast<size_t>(Spot)].X, Town::Spots()[static_cast<size_t>(Spot)].Y); }
	if (Work >= 0 && Work < static_cast<int32>(Town::Workplaces().size())) { return FVector2D(Town::Workplaces()[static_cast<size_t>(Work)].X, Town::Workplaces()[static_cast<size_t>(Work)].Y); }
	return FVector2D(UE_BIG_NUMBER, UE_BIG_NUMBER);
}

TSharedRef<SWidget> STownMenu::MapPage()
{
	TSharedPtr<STownMap> Map;
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	const TSharedRef<SWidget> Out = SNew(SOverlay)
		+ SOverlay::Slot() [ SAssignNew(Map, STownMap).Hud(Hud.Get()) ]
		+ SOverlay::Slot() [ SNew(STownScrim).Left(0.4f).Top(0.2f).Bottom(0.12f).Dark(0.9f) ]
		+ SOverlay::Slot().HAlign(HAlign_Left).Padding(80.f, 160.f, 0.f, 44.f)
		[
			SNew(SBox).WidthOverride(400.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(16.f, 0.f, 0.f, 0.f) [ Section(TEXT("Go to")) ]
				+ SVerticalBox::Slot().FillHeight(1.f) [ SNew(SScrollBox).ScrollBarThickness(FVector2D(4.0, 4.0)) + SScrollBox::Slot() [ List ] ]
				+ SVerticalBox::Slot().AutoHeight().Padding(16.f, 14.f, 0.f, 0.f)
				[
					Words(TEXT("Drag to move, scroll to zoom. Click to set a waypoint, right click to clear it.\nMap data \u00A9 OpenStreetMap contributors"), 13, White(0.75f))
				]
			]
		];
	// Where each ride on offer goes, so a place on the list can have a button for it.
	const FTownOptions& Now = Me()->GetOptions();
	const FTownSheet& Sheet = Me()->GetSheet();
	TArray<TPair<FVector2D, int32>> Rides;
	for (int32 Index = 0; Index < Now.Extras.Num(); ++Index)
	{
		if (Now.Acts[Index] == static_cast<int32>(Town::Act::Ride) && Now.Extras[Index] >= Town::RideToWork) { Rides.Emplace(RideStop(Now.Extras[Index]), Now.Extras[Index]); }
	}
	const auto RideFor = [&Now, &Rides, &Sheet](const FTownPlace& Place)
	{
		const auto IsOffered = [&Now](int32 Extra) { for (int32 Index = 0; Index < Now.Extras.Num(); ++Index) { if (Now.Acts[Index] == static_cast<int32>(Town::Act::Ride) && Now.Extras[Index] == Extra) { return true; } } return false; };
		if (Place.Letter == TEXT("H") && IsOffered(0)) { return 0; }
		if (Place.Letter == TEXT("W") && Sheet.Employer >= 0 && IsOffered(1)) { return 1; }
		for (const TPair<FVector2D, int32>& Next : Rides) { if (FVector2D::DistSquared(Next.Key, Place.At) < 4.0) { return Next.Value; } }
		return static_cast<int32>(INDEX_NONE);
	};
	const FVector From = ATownHud::MapSpotOf(Me());
	TArray<FTownPlace> Places = Hud->Places();
	Places.Sort([&From](const FTownPlace& A, const FTownPlace& B)
	{
		return A.bYours != B.bYours ? A.bYours : FVector2D::DistSquared(A.At, FVector2D(From.X, From.Y)) < FVector2D::DistSquared(B.At, FVector2D(From.X, From.Y));
	});
	for (const FTownPlace& Place : Places)
	{
		const int32 Meters = static_cast<int32>(FVector2D::Distance(Place.At, FVector2D(From.X, From.Y)) / 100.0);
		const TCHAR* Kind = Place.Letter == TEXT("H") ? TEXT("Home, ") : Place.Letter == TEXT("W") ? TEXT("Your job, ") : Place.Letter == TEXT("B") ? TEXT("A place to live, ") : Place.Letter == TEXT("J") ? TEXT("Hiring, ") : Place.Letter == TEXT("L") ? TEXT("Your farm, ") : Place.Letter == TEXT("C") ? TEXT("Courses, ") : Place.Letter == TEXT("F") ? TEXT("Free time, ") : Place.Letter == TEXT("S") ? TEXT("Open for business, ") : TEXT("");
		const int32 Ride = RideFor(Place);
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(STownOption).Label(Place.Name).Glyph(Place.Icon).Note(FString::Printf(TEXT("%s%d m"), Kind, Meters))
				.Lit_Lambda([this, Place]() { return Hud.IsValid() && Hud->Waypoint.IsSet() && Hud->Waypoint->Name == Place.Name; })
				.OnPick_Lambda([this, Map, Place]() { if (Hud.IsValid()) { Hud->Waypoint = Place; } Map->LookAt(Place.At); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(6.f, 0.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(82.f).Visibility(Ride == INDEX_NONE ? EVisibility::Collapsed : EVisibility::Visible)
				[
					SNew(STownOption).Label(TEXT("Ride")).Note(FString::Printf(TEXT("$%d"), Town::RideCost)).OnPick_Lambda([this, Ride]()
					{
						Pick(Town::Act::Ride, Ride);
						Close();
					})
				]
			]
		];
	}
	return Out;
}

TSharedRef<SWidget> STownMenu::JournalPage()
{
	const FTownSheet& Sheet = Me()->GetSheet();
	const FTownOptions& Now = Me()->GetOptions();
	const TSharedRef<SVerticalBox> Notes = SNew(SVerticalBox);
	for (int32 Index = 0; Index < FMath::Min(Sheet.Headings.Num(), Sheet.Entries.Num()); ++Index)
	{
		Notes->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 22.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth() [ SNew(SBox).WidthOverride(210.f) [ Words(Sheet.Headings[Index], 22, White(), EFace::Black) ] ]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				Words(Sheet.Entries[Index], 16, White(0.92f))
			]
		];
	}
	const TSharedRef<SVerticalBox> Side = SNew(SVerticalBox);
	bool bAny = false;
	for (int32 Index = 0; Index < Now.Labels.Num(); ++Index)
	{
		if (!Now.IsIn(Index, Town::ChoiceGroup::Anytime) || Now.Acts[Index] == static_cast<int32>(Town::Act::Ride)) { continue; } // rides are on the map
		if (!bAny) { Side->AddSlot().AutoHeight() [ Section(TEXT("You could")) ]; }
		bAny = true;
		const int32 Act = Now.Acts[Index], Extra = Now.Extras[Index];
		Side->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SNew(STownOption).Label(Now.Labels[Index]).Crime(Town::IsCrime(static_cast<Town::Act>(Act))).OnPick_Lambda([this, Act, Extra]() { Pick(static_cast<Town::Act>(Act), Extra); })
		];
	}
	Side->AddSlot().AutoHeight().Padding(0.f, bAny ? 26.f : 0.f, 0.f, 0.f) [ Section(TEXT("Lately")) ];
	const TArray<FString>& Feed = Me()->GetFeed();
	if (Feed.Num() == 0) { Side->AddSlot().AutoHeight() [ Label(TEXT("Nothing yet. Go outside."), 15, Dim()) ]; }
	for (int32 Index = Feed.Num() - 1; Index >= FMath::Max(0, Feed.Num() - 12); --Index)
	{
		Side->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f) [ Words(Feed[Index], 15, White(0.8f)) ];
	}
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 90.f, 0.f) [ SNew(SScrollBox) + SScrollBox::Slot() [ Notes ] ]
		+ SHorizontalBox::Slot().AutoWidth() [ SNew(SBox).WidthOverride(520.f) [ SNew(SScrollBox) + SScrollBox::Slot() [ Side ] ] ];
}

TSharedRef<SWidget> STownMenu::GamePage()
{
	static const TCHAR* const Keys[][2] = {{TEXT("W A S D"), TEXT("Move")}, {TEXT("Shift"), TEXT("Run")}, {TEXT("Space"), TEXT("Jump")}, {TEXT("E"), TEXT("Talk, or use what's in front of you")},
		{TEXT("Q"), TEXT("Use the place when somebody is standing in it")}, {TEXT("F"), TEXT("Grab the cash")}, {TEXT("Click"), TEXT("Punch. Look up for the head, down for the legs")}, {TEXT("Tab"), TEXT("This menu")}, {TEXT("B"), TEXT("Your body")}, {TEXT("K"), TEXT("Skills")}, {TEXT("M"), TEXT("Map")}, {TEXT("J"), TEXT("Journal")}};
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	List->AddSlot().AutoHeight() [ Section(TEXT("Keys")) ];
	for (const auto& Row : Keys)
	{
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 9.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth() [ SNew(SBox).WidthOverride(130.f).HAlign(HAlign_Left) [ Key(Row[0]) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 4.f, 0.f, 0.f) [ Label(FString(Row[1]), 15, White()) ]
		];
	}
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 90.f, 0.f)
		[
			SNew(SBox).WidthOverride(360.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f) [ SNew(STownOption).Label(TEXT("Back to town")).Size(20).OnPick_Lambda([this]() { Close(); }) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)
				[
					SNew(STownOption).Label(TEXT("Save and quit")).Size(20).OnPick_Lambda([this]()
					{
						// Leaving the town saves it. See ATownGameMode::EndPlay.
						if (Hud.IsValid()) { UKismetSystemLibrary::QuitGame(Hud->GetWorld(), Hud->GetOwningPlayerController(), EQuitPreference::Quit, false); }
					})
				]
				+ SVerticalBox::Slot().AutoHeight() [ Words(TEXT("The town also saves itself every hour, and whenever you're arrested or end up in the hospital."), 14, White(0.75f)) ]
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f) [ List ];
}
