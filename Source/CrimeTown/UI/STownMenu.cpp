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
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "World/TownGameState.h"

using namespace TownUi;

namespace
{
constexpr int32 MenuPages = ETownPage::Count;
const TCHAR* const PageNames[MenuPages] = {TEXT("You"), TEXT("Body"), TEXT("Skill tree"), TEXT("Map"), TEXT("Journal"), TEXT("Game")};

FString Titled(const char* Text)
{
	FString Out(UTF8_TO_TCHAR(Text));
	if (!Out.IsEmpty()) { Out[0] = FChar::ToUpper(Out[0]); }
	return Out;
}

TSharedRef<SWidget> Section(const TCHAR* Name) { return SNew(SBox).Padding(FMargin(0.f, 0.f, 0.f, 12.f)) [ Label(FString(Name), 20, White(), EFace::Black) ]; }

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
	for (int32 Index = 0; Index < MenuPages; ++Index)
	{
		Tabs->AddSlot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
		[
			SNew(STownOption).Label(PageNames[Index]).Size(17).Center(true).Lit_Lambda([this, Index]() { return Page == Index; }).OnPick_Lambda([this, Index]() { Turn(Index); })
		];
	}
	ChildSlot
	[
		SNew(SBorder).BorderImage(Fill()).BorderBackgroundColor(Ink(0.95f)).Padding(FMargin(70.f, 40.f, 70.f, 30.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 30.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f) [ Key(TEXT("Q")) ]
				+ SHorizontalBox::Slot().AutoWidth() [ Tabs ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 0.f, 0.f) [ Key(TEXT("E")) ]
				+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right).VAlign(VAlign_Center)
				[
					Label(TAttribute<FText>::CreateLambda([this]()
					{
						const ATownGameState* State = Me() ? Me()->GetWorld()->GetGameState<ATownGameState>() : nullptr;
						return State ? HourText(State->TownHour) : FText::GetEmpty();
					}), 17, FSlateColor(White()), EFace::Bold)
				]
			]
			+ SVerticalBox::Slot().FillHeight(1.f) [ SAssignNew(Holder, SBox) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					Label(TAttribute<FText>::CreateLambda([this]() { return Me() && Me()->GetFeed().Num() > 0 ? FText::FromString(Me()->GetFeed().Last()) : FText::GetEmpty(); }), 14, FSlateColor(Bright()))
				]
				+ SHorizontalBox::Slot().AutoWidth() [ Key(TEXT("Tab")) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 4.f, 0.f, 0.f) [ Label(TEXT("Back to town"), 13, Dim()) ]
			]
		]
	];
	Turn(InArgs._Page);
}

void STownMenu::Turn(int32 To)
{
	Page = (To + MenuPages) % MenuPages;
	const ATownPlayer* Mine = Me();
	if (!Mine) { return; }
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
	const Town::Player Who = Sheet.ToBrain();

	const TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
	Left->AddSlot().AutoHeight() [ Section(TEXT("How you're doing")) ];
	const auto Gauge = [&Left](const TCHAR* Name, const FString& Value, float Share, const FLinearColor& Color)
	{
		Left->AddSlot().AutoHeight() [ Fact(Name, Value, White()) ];
		Left->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 9.f) [ SNew(STownBar).Width(380.f).Height(6.f).Value(Share).Color(Color) ];
	};
	const float Health = static_cast<float>(Mine->GetHealth()) / static_cast<float>(FMath::Max(1, Mine->GetMaxHealth()));
	Gauge(TEXT("Health"), FString::Printf(TEXT("%d of %d%s"), Mine->GetHealth(), Mine->GetMaxHealth(), Sheet.bSick ? TEXT(", sick") : TEXT("")), Health, Health < 0.35f ? Red() : Bright());
	static const TCHAR* const Names[] = {TEXT("Hunger"), TEXT("Tiredness"), TEXT("Loneliness"), TEXT("Boredom"), TEXT("Dirt"), TEXT("Stress"), TEXT("Cold")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(Town::Feeling::Count), "one name for every feeling");
	for (int32 Index = 0; Index < FMath::Min(Sheet.Feelings.Num(), static_cast<int32>(Town::Feeling::Count)); ++Index)
	{
		const int32 Value = Sheet.Feelings[Index], Stage = Town::FeelingStage(Value);
		Gauge(Names[Index], Stage > 0 ? FString(UTF8_TO_TCHAR(Town::FeelingText(static_cast<Town::Feeling>(Index), Stage))) : FString(TEXT("Fine")), static_cast<float>(Value) / 100.f, Stage >= 3 ? Red() : Stage > 0 ? Yellow() : Bright());
	}
	Left->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f) [ Fact(TEXT("On you"), FString::Printf(TEXT("$%d"), Mine->GetCarried()), White()) ];
	Left->AddSlot().AutoHeight() [ Fact(TEXT("In the bank"), FString::Printf(TEXT("$%d"), Mine->GetStashed()), White()) ];
	Left->AddSlot().AutoHeight() [ Fact(TEXT("What people think"), Titled(TCHAR_TO_UTF8(*Sheet.Reputation)), White()) ];
	if (Sheet.Wanted > 0) { Left->AddSlot().AutoHeight() [ Fact(TEXT("Wanted"), FString::Printf(TEXT("Level %d of 3"), Sheet.Wanted), Red()) ]; }

	// The mood and what is behind it, then what would make it better.
	const TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox);
	const int32 Band = FMath::Clamp(Sheet.MoodBand, 0, static_cast<int32>(Town::MoodBand::Count) - 1);
	const FLinearColor BandColor = Band <= 0 ? Red() : Band == 1 ? Yellow() : Band == 2 ? White() : Bright();
	static const TCHAR* const Learning[] = {TEXT("You learn 30% slower."), TEXT("You learn 15% slower."), TEXT(""), TEXT("You learn 10% faster."), TEXT("You learn 25% faster.")};
	static_assert(UE_ARRAY_COUNT(Learning) == static_cast<int32>(Town::MoodBand::Count), "one line for every mood");
	Middle->AddSlot().AutoHeight() [ Section(TEXT("Your mood")) ];
	Middle->AddSlot().AutoHeight() [ Fact(FString(UTF8_TO_TCHAR(Town::ToText(static_cast<Town::MoodBand>(Band)))) + TEXT(".  ") + Learning[Band], FString::FromInt(Sheet.Mood), BandColor) ];
	Middle->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f) [ SNew(STownBar).Width(380.f).Height(10.f).Value(static_cast<float>(Sheet.Mood) / 100.f).Color(BandColor) ];
	for (int32 Index = 0; Index < FMath::Min(Sheet.MoodCauses.Num(), Sheet.MoodChanges.Num()); ++Index)
	{
		const int32 Change = Sheet.MoodChanges[Index];
		Middle->AddSlot().AutoHeight() [ Fact(Sheet.MoodCauses[Index], FString::Printf(TEXT("%s%d"), Change > 0 ? TEXT("+") : TEXT(""), Change), Change > 0 ? Bright() : Red()) ];
	}
	Middle->AddSlot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f) [ Section(TEXT("What you want")) ];
	const FTownOptions& Now = Mine->GetOptions();
	for (int32 Index = 0; Index < FMath::Min3(Sheet.Wants.Num(), Sheet.WantDone.Num(), Sheet.WantPlaces.Num()); ++Index)
	{
		const bool bDream = Sheet.WantDreams.IsValidIndex(Index) && Sheet.WantDreams[Index];
		const int32 Place = Sheet.WantPlaces[Index];
		int32 Drop = INDEX_NONE;
		for (int32 Spot = 0; Spot < Now.Acts.Num(); ++Spot) { if (Now.Acts[Spot] == static_cast<int32>(Town::Act::DropWant) && Now.Extras[Spot] == Place) { Drop = Spot; } }
		const TSharedRef<SWidget> Words = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(FText::FromString((bDream ? TEXT("Dream: ") : TEXT("")) + Sheet.Wants[Index])).Font(Font(EFace::Bold, 15)).ColorAndOpacity(FSlateColor(bDream ? Yellow() : White())).AutoWrapText(true)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f) [ SNew(STownBar).Width(250.f).Height(5.f).Value(Sheet.WantDone[Index]).Color(bDream ? Yellow() : Bright()) ];
		Middle->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center) [ Words ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
			[
				SNew(SBox).Visibility(Drop == INDEX_NONE ? EVisibility::Hidden : EVisibility::Visible)
				[
					SNew(STownOption).Label(TEXT("Let go")).Size(12).Center(true).OnPick_Lambda([this, Place]() { Pick(Town::Act::DropWant, Place); })
				]
			]
		];
	}
	if (Sheet.Wants.Num() == 0) { Middle->AddSlot().AutoHeight() [ Label(TEXT("Nothing in particular right now."), 15, Dim()) ]; }

	static const TCHAR* const Ways[] = {TEXT("Fights, and working out"), TEXT("Break-ins, casing houses, not being seen"), TEXT("Good talks, kindness, dates and family"),
		TEXT("Running, and working out"), TEXT("Shifts at a job"), TEXT("Deals, threats, and jobs for townspeople")};
	const TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	Right->AddSlot().AutoHeight() [ Section(TEXT("Born with")) ];
	const TSharedRef<SHorizontalBox> Born = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < static_cast<int32>(Town::Base::Count); ++Index)
	{
		Born->AddSlot().FillWidth(1.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight() [ Label(FString::FromInt(Who.Traits[Index]), 24, White(), EFace::Black) ]
			+ SVerticalBox::Slot().AutoHeight() [ Label(Titled(Town::ToText(static_cast<Town::Base>(Index))), 13, Dim()) ]
		];
	}
	Right->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 22.f) [ Born ];
	Right->AddSlot().AutoHeight() [ Section(TEXT("Learned by doing")) ];
	for (int32 Index = 0; Index < static_cast<int32>(Town::Skill::Count); ++Index)
	{
		const Town::Skill What = static_cast<Town::Skill>(Index);
		const int32 Level = Town::LevelOf(Who, What);
		const float Share = Town::ProgressOf(Who, What);
		Right->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 13.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(62.f) [ Label(FString::FromInt(Level), 34, Level > 0 ? White() : Dim(), EFace::Black) ]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f) [ Label(Titled(Town::ToText(What)), 17, White(), EFace::Bold) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						Label(Level >= Town::MaxLevel ? FString(TEXT("Mastered")) : FString::Printf(TEXT("%d%% to level %d"), static_cast<int32>(Share * 100.f), Level + 1), 13, Dim())
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 6.f) [ SNew(STownBar).Width(480.f).Height(10.f).Value(Share) ]
				+ SVerticalBox::Slot().AutoHeight() [ Label(FString(Ways[Index]), 13, Dim()) ]
			]
		];
	}
	if (const int32 Points = Town::PerkPointsOf(Who); Points > 0)
	{
		Right->AddSlot().AutoHeight().HAlign(HAlign_Left)
		[
			SNew(STownOption).Label(Points == 1 ? FString(TEXT("Spend your point in the skill tree")) : FString::Printf(TEXT("Spend your %d points in the skill tree"), Points)).Center(true).OnPick_Lambda([this]() { Turn(ETownPage::Tree); })
		];
	}

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 90.f, 0.f) [ SNew(SBox).WidthOverride(380.f) [ Left ] ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 90.f, 0.f) [ SNew(SBox).WidthOverride(380.f) [ SNew(SScrollBox) + SScrollBox::Slot() [ Middle ] ] ]
		+ SHorizontalBox::Slot().FillWidth(1.f) [ SNew(SBox).MaxDesiredWidth(620.f) [ Right ] ];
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
		return SNew(STownOption).Label(Name).OnPick_Lambda([this, Act, Extra]()
		{
			const Town::Act What = static_cast<Town::Act>(Act);
			Pick(What, Extra);
			// These start a mini-game, which can't open while this page keeps the town paused.
			if (What == Town::Act::StitchWound || What == Town::Act::TakeOutBullet || What == Town::Act::SplintBone) { Close(); }
		});
	};
	const auto Words = [](const FString& Text, int32 Size, const FLinearColor& Color)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(Font(EFace::Regular, Size)).ColorAndOpacity(FSlateColor(Color)).AutoWrapText(true).LineHeightPercentage(1.15f);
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
		Middle->AddSlot().AutoHeight() [ Fact(Layers[Layer], Harm == 0 ? FString(TEXT("Whole")) : FString::Printf(TEXT("%d%% damaged"), Harm), Harm >= 50 ? Red() : Harm > 0 ? Yellow() : White()) ];
		Middle->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f) [ SNew(STownBar).Width(400.f).Height(8.f).Value(1.f - static_cast<float>(Harm) / 100.f).Color(Harm >= 50 ? Red() : Harm > 0 ? Yellow() : Bright()) ];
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
	const TSharedRef<SWidget> Out = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 30.f, 0.f) [ SAssignNew(Map, STownMap).Hud(Hud.Get()) ]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(360.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight() [ Section(TEXT("Go to")) ]
				+ SVerticalBox::Slot().FillHeight(1.f) [ SNew(SScrollBox) + SScrollBox::Slot() [ List ] ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("Drag to move, scroll to zoom. Click to set a waypoint, right click to clear it.\nMap data \u00A9 OpenStreetMap contributors")))
					.Font(Font(EFace::Regular, 12)).ColorAndOpacity(FSlateColor(Dim())).AutoWrapText(true)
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
				SNew(STownOption).Label(Place.Name).Note(FString::Printf(TEXT("%s%d m"), Kind, Meters))
				.Lit_Lambda([this, Place]() { return Hud.IsValid() && Hud->Waypoint.IsSet() && Hud->Waypoint->Name == Place.Name; })
				.OnPick_Lambda([this, Map, Place]() { if (Hud.IsValid()) { Hud->Waypoint = Place; } Map->LookAt(Place.At); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(6.f, 0.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(74.f).Visibility(Ride == INDEX_NONE ? EVisibility::Collapsed : EVisibility::Visible)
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
			+ SHorizontalBox::Slot().AutoWidth() [ SNew(SBox).WidthOverride(170.f) [ Label(Sheet.Headings[Index], 17, White(), EFace::Black) ] ]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(STextBlock).Text(FText::FromString(Sheet.Entries[Index])).Font(Font(EFace::Regular, 16)).ColorAndOpacity(FSlateColor(White())).AutoWrapText(true).LineHeightPercentage(1.15f)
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
		Side->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f) [ SNew(STextBlock).Text(FText::FromString(Feed[Index])).Font(Font(EFace::Regular, 14)).ColorAndOpacity(FSlateColor(Dim())).AutoWrapText(true) ];
	}
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 90.f, 0.f) [ SNew(SScrollBox) + SScrollBox::Slot() [ Notes ] ]
		+ SHorizontalBox::Slot().AutoWidth() [ SNew(SBox).WidthOverride(520.f) [ SNew(SScrollBox) + SScrollBox::Slot() [ Side ] ] ];
}

TSharedRef<SWidget> STownMenu::GamePage()
{
	static const TCHAR* const Keys[][2] = {{TEXT("W A S D"), TEXT("Move")}, {TEXT("Shift"), TEXT("Run")}, {TEXT("Space"), TEXT("Jump")}, {TEXT("E"), TEXT("Talk, or use what's in front of you")},
		{TEXT("Q"), TEXT("Use the place when somebody is standing in it")}, {TEXT("F"), TEXT("Grab the cash")}, {TEXT("Click"), TEXT("Punch. Look up for the head, down for the legs")}, {TEXT("Tab"), TEXT("This menu")}, {TEXT("B"), TEXT("Your body")}, {TEXT("K"), TEXT("Skill tree")}, {TEXT("M"), TEXT("Map")}, {TEXT("J"), TEXT("Journal")}};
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
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f) [ SNew(STownOption).Label(TEXT("Back to town")).Size(18).OnPick_Lambda([this]() { Close(); }) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)
				[
					SNew(STownOption).Label(TEXT("Save and quit")).Size(18).OnPick_Lambda([this]()
					{
						// Leaving the town saves it. See ATownGameMode::EndPlay.
						if (Hud.IsValid()) { UKismetSystemLibrary::QuitGame(Hud->GetWorld(), Hud->GetOwningPlayerController(), EQuitPreference::Quit, false); }
					})
				]
				+ SVerticalBox::Slot().AutoHeight() [ SNew(STextBlock).Text(FText::FromString(TEXT("The town also saves itself every hour, and whenever you're arrested or end up in the hospital."))).Font(Font(EFace::Regular, 13)).ColorAndOpacity(FSlateColor(Dim())).AutoWrapText(true) ]
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f) [ List ];
}
