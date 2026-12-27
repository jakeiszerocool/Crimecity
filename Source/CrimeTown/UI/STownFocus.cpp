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

	const TSharedRef<SOverlay> Parts = SNew(SOverlay)
		+ SOverlay::Slot() [ SNew(STownScrim).Right(0.5f).Left(bPerson ? 0.4f : 0.f).Bottom(0.45f).Dark(0.8f) ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(56.f, 48.f) [ bPerson ? PersonSide() : PlaceSide() ]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(56.f, 48.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).WidthOverride(500.f).MaxDesiredHeight(620.f).Visibility_Lambda([this]() { return bTyping ? EVisibility::Hidden : EVisibility::Visible; })
				[
					SNew(SScrollBox).ScrollBarThickness(FVector2D(4.0, 4.0))
					+ SScrollBox::Slot() [ SAssignNew(Choices, SVerticalBox) ]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 22.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 28.f, 0.f)
				[
					SNew(SBox).Visibility_Lambda([this]() { return bPerson && !bTyping ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }) [ Hint(TEXT("Say something else"), TEXT("T")) ]
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).Visibility_Lambda([this]() { return bTyping ? EVisibility::Collapsed : EVisibility::HitTestInvisible; }) [ Hint(bPerson ? TEXT("Walk away") : TEXT("Leave it"), TEXT("Esc")) ]
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).Visibility_Lambda([this]() { return bTyping ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }) [ Hint(TEXT("Back"), TEXT("Esc")) ]
				]
			]
		];
	// What you have to spend. The clock and the money of the walking display are under the shade here.
	Parts->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(56.f, 40.f)
	[
		Label(TAttribute<FText>::CreateLambda([this]() { return Me() ? FText::FromString(FString::Printf(TEXT("$%d"), Me()->GetCarried())) : FText::GetEmpty(); }), 34, FSlateColor(White()), EFace::Black)
	];
	if (bPerson) { Parts->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 48.f) [ TalkSide() ]; }
	ChildSlot [ Parts ];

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

TSharedRef<SWidget> STownFocus::PlaceSide()
{
	const TSharedRef<STextBlock> Name = Label(TAttribute<FText>::CreateLambda([this]() { return FText::FromString(Options().Place); }), 40, FSlateColor(White()), EFace::Black);
	Name->SetAutoWrapText(true);
	const TSharedRef<STextBlock> Note = Label(TAttribute<FText>::CreateLambda([this]() { return Me() ? FText::FromString(Me()->GetNotice()) : FText::GetEmpty(); }), 16, FSlateColor(White(0.85f)));
	Note->SetAutoWrapText(true);
	return SNew(SBox).WidthOverride(640.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight() [ Name ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f) [ Note ]
		];
}

TSharedRef<SWidget> STownFocus::PersonSide()
{
	return SNew(SBox).WidthOverride(400.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight() [ Words(Person->GetPersonName(), 40, White(), EFace::Black) ]
			+ SVerticalBox::Slot().AutoHeight() [ Fact(&FTownOptions::About, White(0.85f), 4.f) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f) [ Label(TAttribute<FText>::CreateLambda([this]() { return FText::FromString(Mood.IsEmpty() ? Mood : Mood.Left(1).ToUpper() + Mood.Mid(1)); }), 15, FSlateColor(Accent()), EFace::Bold) ]
			+ SVerticalBox::Slot().AutoHeight() [ Fact(&FTownOptions::Looks, Dim(), 6.f) ]
			+ SVerticalBox::Slot().AutoHeight() [ Fact(&FTownOptions::Traits, White(), 6.f) ]
			+ SVerticalBox::Slot().AutoHeight() [ Fact(&FTownOptions::Dream, White(), 6.f) ]
			+ SVerticalBox::Slot().AutoHeight() [ Fact(&FTownOptions::Wants, Warn(), 6.f) ]
			+ SVerticalBox::Slot().AutoHeight() [ SNew(SBox).HeightOverride(12.f) ]
			+ SVerticalBox::Slot().AutoHeight() [ Feeling(Icon::Handshake, TEXT("Trust"), &FTownOptions::Trust, White(), true) ]
			+ SVerticalBox::Slot().AutoHeight() [ Feeling(Icon::Star, TEXT("Respect"), &FTownOptions::Respect, White(), true) ]
			+ SVerticalBox::Slot().AutoHeight() [ Feeling(Icon::Skull, TEXT("Fear"), &FTownOptions::Fear, Bad(), false) ]
			+ SVerticalBox::Slot().AutoHeight() [ Feeling(Icon::Heart, TEXT("Love"), &FTownOptions::Love, Rose(), false) ]
		];
}

TSharedRef<SWidget> STownFocus::Fact(FString FTownOptions::* Value, const FLinearColor& Color, float Below)
{
	const TSharedRef<STextBlock> Line = Label(TAttribute<FText>::CreateLambda([this, Value]() { return FText::FromString(Options().*Value); }), 14, FSlateColor(Color));
	Line->SetAutoWrapText(true);
	return SNew(SBox).Padding(FMargin(0.f, 0.f, 0.f, Below))
		.Visibility_Lambda([this, Value]() { return (Options().*Value).IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		[ Line ];
}

// Fear and love stay hidden until there is some.
TSharedRef<SWidget> STownFocus::Feeling(TCHAR Mark, const TCHAR* Name, int32 FTownOptions::* Value, const FLinearColor& Color, bool bFromMiddle)
{
	return SNew(SHorizontalBox)
		.Visibility_Lambda([this, Value, bFromMiddle]() { return bFromMiddle || Options().*Value > 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 6.f, 12.f, 6.f) [ Glyph(Mark, 17, FSlateColor(Color)) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ SNew(SBox).WidthOverride(84.f) [ Label(FString(Name), 14, White(), EFace::Bold) ] ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(STownBar).Width(250.f).Height(5.f).FromMiddle(bFromMiddle)
			.Value_Lambda([this, Value]() { return static_cast<float>(Options().*Value) / 100.f; })
			.Color_Lambda([this, Value, Color, bFromMiddle]() { return bFromMiddle && Options().*Value < 0 ? Bad() : Color; })
		];
}

// The last few lines, and the box for your own words once you ask for it.
TSharedRef<SWidget> STownFocus::TalkSide()
{
	static const FEditableTextBoxStyle Box = FEditableTextBoxStyle(FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox"))
		.SetBackgroundImageNormal(*Plate(White(), White(), 7.f))
		.SetBackgroundImageHovered(*Plate(White(), White(), 7.f))
		.SetBackgroundImageFocused(*Plate(White(), White(), 7.f))
		.SetBackgroundColor(FSlateColor(FLinearColor::White))
		.SetForegroundColor(FSlateColor(Ink()))
		.SetFocusedForegroundColor(FSlateColor(Ink()))
		.SetPadding(FMargin(18.f, 13.f, 18.f, 13.f));
	return SNew(SBox).WidthOverride(720.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).MaxDesiredHeight(230.f).VAlign(VAlign_Bottom) [ SAssignNew(Log, SScrollBox).ScrollBarVisibility(EVisibility::Collapsed) ]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
			[
				SNew(SBox).Visibility_Lambda([this]() { return bTyping ? EVisibility::Visible : EVisibility::Collapsed; })
				[
					SAssignNew(Typing, SEditableTextBox).Style(&Box).Font(Font(EFace::Regular, 17)).ClearKeyboardFocusOnCommit(false)
					.HintText_Lambda([this]() { return FText::FromString(Talk() && Talk()->IsThinking() ? TEXT("Let them answer...") : TEXT("Say anything...")); })
					.OnTextCommitted(this, &STownFocus::SayTyped)
					.OnKeyDownHandler_Lambda([this](const FGeometry&, const FKeyEvent& Pressed)
					{
						if (Pressed.GetKey() != EKeys::Escape) { return FReply::Unhandled(); }
						OpenTyping(false);
						return FReply::Handled();
					})
				]
			]
		];
}

void STownFocus::OpenTyping(bool bOpen)
{
	bTyping = bOpen;
	FSlateApplication::Get().SetKeyboardFocus(bOpen ? StaticCastSharedRef<SWidget>(Typing.ToSharedRef()) : FirstFocus());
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
	if (!Speaker.IsEmpty()) { Lines->AddSlot().AutoHeight().HAlign(HAlign_Center) [ Label(Speaker, 13, White(0.7f), EFace::Bold) ]; }
	const TSharedRef<STextBlock> Line = Words(Text, 18, Color);
	Line->SetJustification(ETextJustify::Center);
	Lines->AddSlot().AutoHeight() [ Line ];
	Log->AddSlot().Padding(0.f, 0.f, 0.f, 12.f) [ Lines ];
	ToEndUntil = FSlateApplication::Get().GetCurrentTime() + 0.5; // it only knows how long it is once the words have wrapped
}

void STownFocus::FillChoices()
{
	const ATownPlayer* Mine = Me();
	if (!Mine) { return; }
	const bool bHadFocus = Choices->HasFocusedDescendants() || HasKeyboardFocus();
	SeenVersion = Options().Version;
	Choices->ClearChildren();
	FirstChoice.Reset();
	const auto Heading = [this](const TCHAR* Text) { Choices->AddSlot().AutoHeight().Padding(0.f, Choices->GetChildren()->Num() > 0 ? 16.f : 0.f, 0.f, 4.f) [ Label(FString(Text), 22, White(), EFace::Black) ]; };
	const auto Add = [this](const TSharedRef<STownOption>& Fresh)
	{
		if (!FirstChoice.IsValid()) { FirstChoice = Fresh->GetButton(); }
		Choices->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 2.f) [ Fresh ];
	};

	if (const UTownTalkComponent* Speech = bPerson ? Talk() : nullptr)
	{
		const TArray<FString> Ideas = Speech->GetPerson() == Person.Get() ? Speech->GetSuggestions() : TArray<FString>();
		if (Ideas.Num() > 0) { Heading(TEXT("Say")); }
		for (const FString& Idea : Ideas)
		{
			Add(SNew(STownOption).Label(Idea).Size(15).OnPick_Lambda([this, Idea]() { if (UTownTalkComponent* Now = Talk()) { if (!Now->IsThinking()) { Now->SayLine(Idea); } } }));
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
	if (bHadFocus && !bTyping) { FSlateApplication::Get().SetKeyboardFocus(FirstFocus()); }
}

TSharedRef<SWidget> STownFocus::FirstFocus() { return bTyping ? StaticCastSharedRef<SWidget>(Typing.ToSharedRef()) : FirstChoice.IsValid() ? FirstChoice.ToSharedRef() : AsShared(); }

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
				AddLine(bMine ? TEXT("You") : Who->GetPersonName(), Lines[Index].Text, bMine ? White(0.72f) : White());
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
	for (; SeenFeed < Feed.Num(); ++SeenFeed) { if (Log.IsValid()) { AddLine(FString(), Feed[SeenFeed], Warn()); } }
	if (Log.IsValid() && InCurrentTime < ToEndUntil) { Log->ScrollToEnd(); }
	if (bRefill) { FillChoices(); }
}

// The key is read as it comes up, so the letter itself doesn't end up in the box.
FReply STownFocus::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (bPerson && !bTyping && InKeyEvent.GetKey() == EKeys::T) { OpenTyping(true); return FReply::Handled(); }
	return STownScreen::OnKeyUp(MyGeometry, InKeyEvent);
}
