#include "UI/STownSetup.h"
#include "Player/TownPlayer.h"
#include "UI/TownHud.h"
#include "UI/TownPips.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

using namespace TownUi;

void STownSetup::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	SetCanTick(true);
	ChildSlot
	[
		SNew(SBackgroundBlur).BlurStrength(20.f).Padding(FMargin(0.f))
		[
			SNew(SBorder).BorderImage(TownUi::Fill()).BorderBackgroundColor(Ink(0.72f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(1040.f) [ SAssignNew(Rows, SVerticalBox) ]
			]
		]
	];
	Fill();
}

void STownSetup::Fill()
{
	const ATownPlayer* Mine = Me();
	if (!Mine) { return; }
	const FTownSheet& Sheet = Mine->GetSheet();
	SeenVersion = Sheet.Version;
	Rows->ClearChildren();
	Rows->AddSlot().AutoHeight() [ Label(TEXT("You're 18 and just out of high school"), 54, White(), EFace::Black) ];
	Rows->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 26.f)
	[
		Label(TEXT("Hand out ten points. These never change. Everything else you get better at by doing it."), 17, White(0.8f))
	];
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 24.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
		[
			SNew(SBox).WidthOverride(130.f) [ SNew(STownOption).Label(TEXT("Man")).Center(true).Lit(!Sheet.bWoman).OnPick_Lambda([this]() { if (Me() && Me()->GetSheet().bWoman) { Do(Town::Act::ChooseBody); } }) ]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(130.f) [ SNew(STownOption).Label(TEXT("Woman")).Center(true).Lit(Sheet.bWoman).OnPick_Lambda([this]() { if (Me() && !Me()->GetSheet().bWoman) { Do(Town::Act::ChooseBody); } }) ]
		]
	];
	static const TCHAR* const Names[] = {TEXT("Strength"), TEXT("Toughness"), TEXT("Quickness"), TEXT("Smarts"), TEXT("Looks")};
	static const TCHAR* const Means[] = {TEXT("Hit harder, and carry more out of a house"), TEXT("More health"), TEXT("Move faster"), TEXT("Learn faster, get better jobs, beat alarms and safes"), TEXT("Better luck in love")};
	for (int32 Index = 0; Index < Sheet.Traits.Num() && Index < static_cast<int32>(UE_ARRAY_COUNT(Names)); ++Index)
	{
		const bool bCanAdd = Sheet.Points > 0 && Sheet.Traits[Index] < 6;
		Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight() [ Label(FString(Names[Index]), 20, White(), EFace::Bold) ]
				+ SVerticalBox::Slot().AutoHeight() [ Label(FString(Means[Index]), 15, White(0.75f)) ]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 20.f, 0.f) [ SNew(STownPips).Value(Sheet.Traits[Index]) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(56.f).Visibility(bCanAdd ? EVisibility::Visible : EVisibility::Hidden)
				[
					SNew(STownOption).Label(TEXT("+")).Center(true).OnPick_Lambda([this, Index]() { Do(Town::Act::AddPoint, Index); })
				]
			]
		];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			Sheet.Points > 0 ? Label(FString::Printf(TEXT("%d %s left"), Sheet.Points, Sheet.Points == 1 ? TEXT("point") : TEXT("points")), 28, Accent(), EFace::Black) : Label(TEXT("All points handed out"), 28, White(), EFace::Black)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)
		[
			SNew(SBox).Visibility(Sheet.Points < 10 ? EVisibility::Visible : EVisibility::Hidden) [ SNew(STownOption).Label(TEXT("Take them back")).Size(20).OnPick_Lambda([this]() { Do(Town::Act::StartOver); }) ]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).Visibility(Sheet.Points == 0 ? EVisibility::Visible : EVisibility::Hidden) [ SNew(STownOption).Label(TEXT("Start your life")).Size(20).Lit(true).OnPick_Lambda([this]() { Do(Town::Act::FinishSetup); }) ]
		]
	];
}

void STownSetup::Do(Town::Act What, int32 Extra)
{
	ATownPlayer* Mine = Me();
	if (!Mine) { return; }
	const FTownOptions& Now = Mine->GetOptions();
	for (int32 Index = 0; Index < Now.Acts.Num(); ++Index)
	{
		if (Now.Acts[Index] == static_cast<int32>(What) && Now.Extras[Index] == Extra) { Mine->Choose(Index); return; }
	}
}

void STownSetup::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	STownScreen::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	const ATownPlayer* Mine = Me();
	if (!Mine || Mine->GetSheet().bReady) { Close(); return; }
	if (Mine->GetSheet().Version != SeenVersion) { Fill(); }
}

FReply STownSetup::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	return InKeyEvent.GetKey() == EKeys::Escape ? FReply::Handled() : STownScreen::OnKeyDown(MyGeometry, InKeyEvent);
}
