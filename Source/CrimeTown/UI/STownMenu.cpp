#include "UI/STownMenu.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Player/TownPlayer.h"
#include "UI/STownMap.h"
#include "UI/STownTree.h"
#include "UI/TownHud.h"
#include "UI/TownPips.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "World/TownGameState.h"

using namespace TownUi;

namespace
{
constexpr int32 MenuPages = 5;
const TCHAR* const PageNames[MenuPages] = {TEXT("You"), TEXT("Skill tree"), TEXT("Map"), TEXT("Journal"), TEXT("Game")};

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
	case 0: Holder->SetContent(YouPage()); break;
	case 1: Holder->SetContent(SNew(STownTree).Hud(Hud.Get())); break;
	case 2: Holder->SetContent(MapPage()); break;
	case 3: Holder->SetContent(JournalPage()); break;
	default: Holder->SetContent(GamePage()); break;
	}
	if (bHadFocus) { FSlateApplication::Get().SetKeyboardFocus(AsShared()); } // the button that had it is gone
}

void STownMenu::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	STownScreen::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	const ATownPlayer* Mine = Me();
	if (!Mine) { return; }
	// In a shared game the town goes on, so keep these two up to date. The tree looks after itself.
	const bool bStale = Mine->GetSheet().Version != SeenSheet || Mine->GetOptions().Version != SeenOptions;
	if (bStale && (Page == 0 || Page == 3)) { Turn(Page); }
}

FReply STownMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Pressed = InKeyEvent.GetKey();
	const int32 Asked = Pressed == EKeys::K ? 1 : Pressed == EKeys::M ? 2 : Pressed == EKeys::J ? 3 : INDEX_NONE;
	if (Pressed == EKeys::Tab || (Asked != INDEX_NONE && Asked == Page)) { Close(); return FReply::Handled(); }
	if (Asked != INDEX_NONE) { Turn(Asked); return FReply::Handled(); }
	if (Pressed == EKeys::Q) { Turn(Page - 1); return FReply::Handled(); }
	if (Pressed == EKeys::E) { Turn(Page + 1); return FReply::Handled(); }
	return STownScreen::OnKeyDown(MyGeometry, InKeyEvent);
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
		Left->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f) [ SNew(STownBar).Width(440.f).Height(8.f).Value(Share).Color(Color) ];
	};
	const auto Worse = [](int32 Value) { return Value >= 80 ? Red() : Value >= 50 ? Yellow() : Bright(); };
	const auto Word = [](int32 Value, const TCHAR* Fine, const TCHAR* Some, const TCHAR* Bad) { return FString(Value >= 80 ? Bad : Value >= 50 ? Some : Fine); };
	const float Health = static_cast<float>(Mine->GetHealth()) / static_cast<float>(FMath::Max(1, Mine->GetMaxHealth()));
	Gauge(TEXT("Health"), FString::Printf(TEXT("%d of %d"), Mine->GetHealth(), Mine->GetMaxHealth()), Health, Health < 0.35f ? Red() : Bright());
	Gauge(TEXT("Hunger"), Word(Sheet.Hunger, TEXT("Fed"), TEXT("Hungry"), TEXT("Starving")), static_cast<float>(Sheet.Hunger) / 100.f, Worse(Sheet.Hunger));
	Gauge(TEXT("Tiredness"), Word(Sheet.Tired, TEXT("Rested"), TEXT("Tired"), TEXT("Worn out")), static_cast<float>(Sheet.Tired) / 100.f, Worse(Sheet.Tired));
	Gauge(TEXT("Loneliness"), Word(Sheet.Lonely, TEXT("Fine"), TEXT("Could use company"), TEXT("Alone")), static_cast<float>(Sheet.Lonely) / 100.f, Worse(Sheet.Lonely));
	Left->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f) [ Fact(TEXT("On you"), FString::Printf(TEXT("$%d"), Mine->GetCarried()), White()) ];
	Left->AddSlot().AutoHeight() [ Fact(TEXT("In the bank"), FString::Printf(TEXT("$%d"), Mine->GetStashed()), White()) ];
	Left->AddSlot().AutoHeight() [ Fact(TEXT("What people think"), Titled(TCHAR_TO_UTF8(*Sheet.Reputation)), White()) ];
	if (Sheet.Wanted > 0) { Left->AddSlot().AutoHeight() [ Fact(TEXT("Wanted"), FString::Printf(TEXT("Level %d of 3"), Sheet.Wanted), Red()) ]; }

	const TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox);
	Middle->AddSlot().AutoHeight() [ Section(TEXT("Born with")) ];
	for (int32 Index = 0; Index < static_cast<int32>(Town::Base::Count); ++Index)
	{
		Middle->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 20.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f) [ Label(Titled(Town::ToText(static_cast<Town::Base>(Index))), 16, White(), EFace::Bold) ]
			+ SVerticalBox::Slot().AutoHeight() [ SNew(STownPips).Value(Who.Traits[Index]) ]
		];
	}

	static const TCHAR* const Ways[] = {TEXT("Fights, and working out"), TEXT("Break-ins, casing houses, not being seen"), TEXT("Good talks, kindness, dates and family"),
		TEXT("Running, and working out"), TEXT("Shifts at a job"), TEXT("Deals, threats, and jobs for townspeople")};
	const TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	Right->AddSlot().AutoHeight() [ Section(TEXT("Learned by doing")) ];
	for (int32 Index = 0; Index < static_cast<int32>(Town::Skill::Count); ++Index)
	{
		const Town::Skill What = static_cast<Town::Skill>(Index);
		const int32 Level = Town::LevelOf(Who, What);
		const float Share = Town::ProgressOf(Who, What);
		Right->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 20.f)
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
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 6.f) [ SNew(STownBar).Width(560.f).Height(10.f).Value(Share) ]
				+ SVerticalBox::Slot().AutoHeight() [ Label(FString(Ways[Index]), 13, Dim()) ]
			]
		];
	}
	if (const int32 Points = Town::PerkPointsOf(Who); Points > 0)
	{
		Right->AddSlot().AutoHeight().HAlign(HAlign_Left)
		[
			SNew(STownOption).Label(Points == 1 ? FString(TEXT("Spend your point in the skill tree")) : FString::Printf(TEXT("Spend your %d points in the skill tree"), Points)).Center(true).OnPick_Lambda([this]() { Turn(1); })
		];
	}

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 90.f, 0.f) [ SNew(SBox).WidthOverride(440.f) [ Left ] ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 90.f, 0.f) [ SNew(SBox).WidthOverride(200.f) [ Middle ] ]
		+ SHorizontalBox::Slot().FillWidth(1.f) [ SNew(SBox).MaxDesiredWidth(700.f) [ Right ] ];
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
	const FVector From = ATownHud::MapSpotOf(Me());
	TArray<FTownPlace> Places = Hud->Places();
	Places.Sort([&From](const FTownPlace& A, const FTownPlace& B)
	{
		return A.bYours != B.bYours ? A.bYours : FVector2D::DistSquared(A.At, FVector2D(From.X, From.Y)) < FVector2D::DistSquared(B.At, FVector2D(From.X, From.Y));
	});
	for (const FTownPlace& Place : Places)
	{
		const int32 Meters = static_cast<int32>(FVector2D::Distance(Place.At, FVector2D(From.X, From.Y)) / 100.0);
		const TCHAR* Kind = Place.Letter == TEXT("H") ? TEXT("Home, ") : Place.Letter == TEXT("W") ? TEXT("Your job, ") : Place.Letter == TEXT("B") ? TEXT("A place to live, ") : Place.Letter == TEXT("J") ? TEXT("Hiring, ") : TEXT("");
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SNew(STownOption).Label(Place.Name).Note(FString::Printf(TEXT("%s%d m"), Kind, Meters))
			.Lit_Lambda([this, Place]() { return Hud.IsValid() && Hud->Waypoint.IsSet() && Hud->Waypoint->Name == Place.Name; })
			.OnPick_Lambda([this, Map, Place]() { if (Hud.IsValid()) { Hud->Waypoint = Place; } Map->LookAt(Place.At); })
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
		if (!Now.IsIn(Index, Town::ChoiceGroup::Anytime)) { continue; }
		if (!bAny) { Side->AddSlot().AutoHeight() [ Section(TEXT("You could")) ]; }
		bAny = true;
		const int32 Act = Now.Acts[Index], Extra = Now.Extras[Index];
		Side->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SNew(STownOption).Label(Now.Labels[Index]).Crime(Town::IsCrime(static_cast<Town::Act>(Act))).OnPick_Lambda([this, Act, Extra]()
			{
				ATownPlayer* Mine = Me();
				if (!Mine) { return; }
				const FTownOptions& Latest = Mine->GetOptions();
				for (int32 Spot = 0; Spot < Latest.Acts.Num(); ++Spot) { if (Latest.Acts[Spot] == Act && Latest.Extras[Spot] == Extra) { Mine->Choose(Spot); return; } }
			})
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
		{TEXT("Q"), TEXT("Use the place when somebody is standing in it")}, {TEXT("F"), TEXT("Grab the cash")}, {TEXT("Click"), TEXT("Punch")}, {TEXT("Tab"), TEXT("This menu")}, {TEXT("K"), TEXT("Skill tree")}, {TEXT("M"), TEXT("Map")}, {TEXT("J"), TEXT("Journal")}};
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
				+ SVerticalBox::Slot().AutoHeight() [ SNew(STextBlock).Text(FText::FromString(TEXT("The town also saves itself every hour, and whenever you're arrested or killed."))).Font(Font(EFace::Regular, 13)).ColorAndOpacity(FSlateColor(Dim())).AutoWrapText(true) ]
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f) [ List ];
}
