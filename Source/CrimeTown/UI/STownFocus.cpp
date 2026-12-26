#include "UI/STownFocus.h"
#include "Framework/Application/SlateApplication.h"
#include "NPC/TownNpc.h"
#include "Player/TownPlayer.h"
#include "Player/TownTalkComponent.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "UI/TownHud.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace TownUi;

void STownFocus::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	Person = InArgs._Person;
	bPerson = InArgs._Person != nullptr;
	SetCanTick(true);
	if (const ATownPlayer* Mine = Me()) { SeenFeed = Mine->GetFeed().Num(); }

	const TSharedRef<SHorizontalBox> Columns = SNew(SHorizontalBox);
	if (bPerson)
	{
		Columns->AddSlot().AutoWidth().Padding(0.f, 0.f, 44.f, 0.f) [ PersonSide() ];
		Columns->AddSlot().FillWidth(1.f).Padding(0.f, 0.f, 44.f, 0.f) [ TalkSide() ];
	}
	else
	{
		Columns->AddSlot().FillWidth(1.f).VAlign(VAlign_Top).Padding(0.f, 0.f, 44.f, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(Font(EFace::Black, 32)).ColorAndOpacity(FSlateColor(White())).AutoWrapText(true)
				.Text_Lambda([this]() { return FText::FromString(Options().Place); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
			[
				SNew(STextBlock).Font(Font(EFace::Regular, 17)).ColorAndOpacity(FSlateColor(Bright())).AutoWrapText(true)
				.Text_Lambda([this]() { return Me() ? FText::FromString(Me()->GetNotice()) : FText::GetEmpty(); })
			]
		];
	}
	Columns->AddSlot().AutoWidth()
	[
		SNew(SBox).WidthOverride(470.f).MaxDesiredHeight(430.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot() [ SAssignNew(Choices, SVerticalBox) ]
		]
	];

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().VAlign(VAlign_Bottom)
		[
			SNew(SBorder).BorderImage(Fill()).BorderBackgroundColor(Ink(0.86f)).Padding(FMargin(64.f, 30.f, 64.f, 26.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight() [ SNew(SBox).MinDesiredHeight(bPerson ? 380.f : 200.f) [ Columns ] ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 14.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth() [ SNew(SBox).Visibility(bPerson ? EVisibility::HitTestInvisible : EVisibility::Collapsed) [ Key(TEXT("T")) ] ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 4.f, 20.f, 0.f) [ Label(bPerson ? TEXT("Type your own words") : TEXT(""), 13, Dim()) ]
					+ SHorizontalBox::Slot().AutoWidth() [ Key(TEXT("Esc")) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 4.f, 0.f, 0.f) [ Label(TEXT("Walk away"), 13, Dim()) ]
				]
			]
		]
	];

	if (UTownTalkComponent* Speech = bPerson ? Talk() : nullptr)
	{
		Listening = Speech->OnChanged.AddSP(this, &STownFocus::ReadTalk);
		Speech->Start(InArgs._Person);
		Mood = Speech->GetPerson() == InArgs._Person ? Speech->GetMood() : FString();
	}
	FillChoices();
}

STownFocus::~STownFocus()
{
	UTownTalkComponent* Speech = bPerson ? Talk() : nullptr;
	if (!Speech) { return; }
	Speech->OnChanged.Remove(Listening);
	Speech->Stop();
}

UTownTalkComponent* STownFocus::Talk() const { return Me() ? Me()->GetTalk() : nullptr; }

const FTownOptions& STownFocus::Options() const
{
	static const FTownOptions None;
	return Me() ? Me()->GetOptions() : None;
}

TSharedRef<SWidget> STownFocus::PersonSide()
{
	return SNew(SBox).WidthOverride(330.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(FText::FromString(Person->GetPersonName())).Font(Font(EFace::Black, 32)).ColorAndOpacity(FSlateColor(White())).AutoWrapText(true)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
			[
				SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(Options().About); }).Font(Font(EFace::Regular, 14)).ColorAndOpacity(FSlateColor(Dim())).AutoWrapText(true)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
			[
				SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(Mood); }).Font(Font(EFace::Regular, 14)).ColorAndOpacity(FSlateColor(Yellow())).AutoWrapText(true)
			]
			+ SVerticalBox::Slot().AutoHeight() [ Fact(&FTownOptions::Looks, Dim(), 8.f) ]
			+ SVerticalBox::Slot().AutoHeight() [ Fact(&FTownOptions::Traits, White(), 4.f) ]
			+ SVerticalBox::Slot().AutoHeight() [ Fact(&FTownOptions::Dream, Bright(), 4.f) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f) [ Fact(&FTownOptions::Wants, Yellow(), 0.f) ]
			+ SVerticalBox::Slot().AutoHeight() [ Feeling(TEXT("Trust"), &FTownOptions::Trust, Bright(), true) ]
			+ SVerticalBox::Slot().AutoHeight() [ Feeling(TEXT("Respect"), &FTownOptions::Respect, Bright(), true) ]
			+ SVerticalBox::Slot().AutoHeight() [ Feeling(TEXT("Fear"), &FTownOptions::Fear, Red(), false) ]
			+ SVerticalBox::Slot().AutoHeight() [ Feeling(TEXT("Love"), &FTownOptions::Love, Rose(), false) ]
		];
}

TSharedRef<SWidget> STownFocus::Fact(FString FTownOptions::* Value, const FLinearColor& Color, float Below)
{
	return SNew(SBox).Padding(FMargin(0.f, 0.f, 0.f, Below))
		.Visibility_Lambda([this, Value]() { return (Options().*Value).IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		[
			SNew(STextBlock).Text_Lambda([this, Value]() { return FText::FromString(Options().*Value); }).Font(Font(EFace::Regular, 13)).ColorAndOpacity(FSlateColor(Color)).AutoWrapText(true)
		];
}

// Fear and love stay hidden until there is some.
TSharedRef<SWidget> STownFocus::Feeling(const TCHAR* Name, int32 FTownOptions::* Value, const FLinearColor& Color, bool bFromMiddle)
{
	return SNew(SVerticalBox)
		.Visibility_Lambda([this, Value, bFromMiddle]() { return bFromMiddle || Options().*Value > 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		+ SVerticalBox::Slot().AutoHeight() [ Label(FString(Name), 13, White(), EFace::Bold) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 13.f)
		[
			SNew(STownBar).Width(330.f).Height(8.f).FromMiddle(bFromMiddle)
			.Value_Lambda([this, Value]() { return static_cast<float>(Options().*Value) / 100.f; })
			.Color_Lambda([this, Value, Color, bFromMiddle]() { return bFromMiddle && Options().*Value < 0 ? Red() : Color; })
		];
}

TSharedRef<SWidget> STownFocus::TalkSide()
{
	static const FEditableTextBoxStyle Box = FEditableTextBoxStyle(FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox"))
		.SetBackgroundImageNormal(*Plate(Panel(), Edge(), 5.f, 1.f))
		.SetBackgroundImageHovered(*Plate(Panel(), Dim(), 5.f, 1.f))
		.SetBackgroundImageFocused(*Plate(Panel(), White(), 5.f, 1.5f))
		.SetBackgroundColor(FSlateColor(FLinearColor::White))
		.SetForegroundColor(FSlateColor(White()))
		.SetFocusedForegroundColor(FSlateColor(White()))
		.SetPadding(FMargin(14.f, 11.f, 14.f, 8.f));
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight() [ SNew(SBox).HeightOverride(310.f).VAlign(VAlign_Bottom) [ SAssignNew(Log, SScrollBox).ScrollBarVisibility(EVisibility::Collapsed) ] ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
		[
			SAssignNew(Typing, SEditableTextBox).Style(&Box).Font(Font(EFace::Regular, 15)).ClearKeyboardFocusOnCommit(false)
			.HintText_Lambda([this]() { return FText::FromString(Talk() && Talk()->IsThinking() ? TEXT("Let them answer...") : TEXT("Say anything...")); })
			.OnTextCommitted(this, &STownFocus::SayTyped)
			.OnKeyDownHandler_Lambda([this](const FGeometry&, const FKeyEvent& Pressed)
			{
				if (Pressed.GetKey() != EKeys::Escape) { return FReply::Unhandled(); }
				Close();
				return FReply::Handled();
			})
		];
}

void STownFocus::SayTyped(const FText& Text, ETextCommit::Type How)
{
	const FString Line = Text.ToString().TrimStartAndEnd().Left(300);
	UTownTalkComponent* Speech = Talk();
	if (How != ETextCommit::OnEnter || Line.IsEmpty() || !Speech || Speech->IsThinking()) { return; } // let them finish; your words stay in the box
	Typing->SetText(FText::GetEmpty());
	Speech->SayLine(Line);
}

void STownFocus::ReadTalk() { bTalkChanged = true; }

void STownFocus::AddLine(const FString& Speaker, const FString& Text, const FLinearColor& Color)
{
	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	if (!Speaker.IsEmpty()) { Lines->AddSlot().AutoHeight() [ Label(Speaker, 12, Dim(), EFace::Bold) ]; }
	Lines->AddSlot().AutoHeight() [ SNew(STextBlock).Text(FText::FromString(Text)).Font(Font(EFace::Regular, 17)).ColorAndOpacity(FSlateColor(Color)).AutoWrapText(true) ];
	Log->AddSlot().Padding(0.f, 0.f, 0.f, 12.f) [ Lines ];
	Log->ScrollToEnd();
}

void STownFocus::FillChoices()
{
	const ATownPlayer* Mine = Me();
	if (!Mine) { return; }
	const bool bHadFocus = Choices->HasFocusedDescendants() || HasKeyboardFocus();
	SeenVersion = Options().Version;
	Choices->ClearChildren();
	FirstChoice.Reset();
	const auto Heading = [this](const TCHAR* Text) { Choices->AddSlot().AutoHeight().Padding(0.f, Choices->GetChildren()->Num() > 0 ? 12.f : 0.f, 0.f, 6.f) [ Label(FString(Text), 13, Dim(), EFace::Bold) ]; };
	const auto Add = [this](const TSharedRef<STownOption>& Fresh)
	{
		if (!FirstChoice.IsValid()) { FirstChoice = Fresh->GetButton(); }
		Choices->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f) [ Fresh ];
	};

	if (const UTownTalkComponent* Speech = bPerson ? Talk() : nullptr)
	{
		const TArray<FString> Ideas = Speech->GetPerson() == Person.Get() ? Speech->GetSuggestions() : TArray<FString>();
		if (Ideas.Num() > 0) { Heading(TEXT("Say")); }
		for (const FString& Idea : Ideas)
		{
			Add(SNew(STownOption).Label(Idea).Size(14).OnPick_Lambda([this, Idea]() { if (UTownTalkComponent* Now = Talk()) { if (!Now->IsThinking()) { Now->SayLine(Idea); } } }));
		}
	}

	const FTownOptions& Now = Options();
	bool bHeading = false;
	for (int32 Index = 0; Index < Now.Labels.Num(); ++Index)
	{
		const Town::Act What = static_cast<Town::Act>(Now.Acts[Index]);
		const bool bTheirs = Now.IsIn(Index, Town::ChoiceGroup::Person) || ((What == Town::Act::DemandRansom || What == Town::Act::Release) && Now.Extras[Index] == Now.PersonId);
		if (bPerson ? !bTheirs : !Now.IsIn(Index, Town::ChoiceGroup::Place)) { continue; }
		if (bPerson && !bHeading) { Heading(TEXT("Do")); bHeading = true; }
		// Picked by what it is, not by its place in a list that may have changed since.
		const int32 Act = Now.Acts[Index], Extra = Now.Extras[Index];
		Add(SNew(STownOption).Label(Now.Labels[Index]).Crime(Town::IsCrime(What)).OnPick_Lambda([this, Act, Extra]()
		{
			ATownPlayer* Player = Me();
			if (!Player) { return; }
			const FTownOptions& Latest = Player->GetOptions();
			for (int32 Spot = 0; Spot < Latest.Acts.Num(); ++Spot) { if (Latest.Acts[Spot] == Act && Latest.Extras[Spot] == Extra) { Player->Choose(Spot); return; } }
		}));
	}
	if (bHadFocus) { FSlateApplication::Get().SetKeyboardFocus(FirstFocus()); }
}

TSharedRef<SWidget> STownFocus::FirstFocus() { return FirstChoice.IsValid() ? FirstChoice.ToSharedRef() : AsShared(); }

void STownFocus::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	STownScreen::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	const ATownPlayer* Mine = Me();
	const ATownNpc* Who = Person.Get();
	const bool bGone = bPerson && (!Who || Who->IsDown() || !Mine || FVector::DistSquared(Who->GetActorLocation(), Mine->GetActorLocation()) > FMath::Square(320.0));
	// Going through a door, being arrested or running out of things to do ends it too.
	const bool bNothing = !bPerson && Options().CountIn(Town::ChoiceGroup::Place) == 0;
	if (!Mine || bGone || bNothing || (bPerson && Mine->IsAsleep())) { Close(); return; }

	bool bRefill = SeenVersion != Options().Version;
	UTownTalkComponent* Speech = bPerson ? Talk() : nullptr;
	if (Speech && Speech->GetPerson() != Who)
	{
		if (bTalking) { Close(); return; } // they walked off, or it came to blows
		// Somebody asleep has nothing to say until you wake them.
		if (InCurrentTime > NextTry) { NextTry = InCurrentTime + 1.0; Speech->Start(Person.Get()); }
	}
	else if (Speech)
	{
		bTalking = true;
		if (bTalkChanged)
		{
			bTalkChanged = false;
			bRefill = true;
			const TArray<FTownTalkLine>& Lines = Speech->GetLines();
			// Old lines fall off the front of a long talk, so find where the new ones begin.
			int32 Gone = 0;
			const auto Fits = [&]()
			{
				for (int32 Index = Gone; Index < Shown.Num(); ++Index) { if (!Lines.IsValidIndex(Index - Gone) || Lines[Index - Gone].Text != Shown[Index]) { return false; } }
				return true;
			};
			while (Gone < Shown.Num() && !Fits()) { ++Gone; }
			for (int32 Index = Shown.Num() - Gone; Index < Lines.Num(); ++Index)
			{
				const bool bMine = Lines[Index].bFromPlayer;
				AddLine(bMine ? TEXT("You") : Who->GetPersonName(), Lines[Index].Text, bMine ? Dim() : White());
			}
			Shown.Reset();
			for (const FTownTalkLine& Line : Lines) { Shown.Add(Line.Text); }
			Mood = Speech->GetMood();
		}
		if (Speech->IsThinking()) { Mood = TEXT("Thinking..."); bWasThinking = true; }
		else if (bWasThinking) { bWasThinking = false; Mood = Speech->GetMood(); }
	}
	// What came of the things you did, in with the talk.
	const TArray<FString>& Feed = Mine->GetFeed();
	for (; SeenFeed < Feed.Num(); ++SeenFeed) { if (Log.IsValid()) { AddLine(FString(), Feed[SeenFeed], Bright()); } }
	if (bRefill) { FillChoices(); }
}

// The key is read as it comes up, so the letter itself doesn't end up in the box.
FReply STownFocus::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (bPerson && InKeyEvent.GetKey() == EKeys::T && !Typing->HasFocusedDescendants() && !Typing->HasKeyboardFocus()) { return FReply::Handled().SetUserFocus(Typing.ToSharedRef(), EFocusCause::SetDirectly); }
	return STownScreen::OnKeyUp(MyGeometry, InKeyEvent);
}
