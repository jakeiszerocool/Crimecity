#include "UI/STownPlay.h"
#include "CrimeTown.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Player/TownPlayComponent.h"
#include "Player/TownPlayer.h"
#include "Rendering/DrawElements.h"
#include "UI/TownHud.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace TownUi;

namespace
{
Town::GameKind KindOf(const Town::MiniGame& Game) { return Town::FactsOf(Game.What).Kind; }

// The rules are the same for a mold and a milk line, so what tells them apart is the words and the colors.
struct FTaskLook
{
	const TCHAR* Words; // what the bar stands for, or what runs out
	FLinearColor Main;
	FLinearColor Mark;
};
FTaskLook LookOf(Town::Task What)
{
	const FLinearColor Tile = Hex(66, 84, 78), Mud = Hex(112, 74, 40), Water = Hex(70, 140, 170);
	switch (What)
	{
	case Town::Task::LiftWallet: return {TEXT("Their attention"), Sign(), White()};
	case Town::Task::FollowThem: return {TEXT("Where they're looking"), Sign(), White()};
	case Town::Task::Strike: return {TEXT("The street"), Sign(), White()};
	case Town::Task::HoldLine: return {TEXT("The other side of the street"), Sign(), White()};
	case Town::Task::MovePatient: return {TEXT("The bed"), Sign(), White()};
	case Town::Task::ChestCompressions: return {TEXT("The beat"), Sign(), White()};
	case Town::Task::HoldHose: return {TEXT("Your aim"), Sign(), White()};
	case Town::Task::CloseCase: return {TEXT("The jury"), Sign(), White()};
	case Town::Task::LoadTrailer: return {TEXT("The next steer"), Sign(), White()};
	case Town::Task::PlantRows: return {TEXT("The row"), Sign(), White()};
	case Town::Task::FellTree: return {TEXT("The blade"), Sign(), White()};
	case Town::Task::Exercise: return {TEXT("Your breath"), Sign(), White()};
	case Town::Task::LayFloor: return {TEXT("The board"), Sign(), White()};
	case Town::Task::RaiseFrame: return {TEXT("The wall"), Sign(), White()};
	case Town::Task::StitchUp: return {TEXT("Your breath"), Sign(), White()};
	case Town::Task::PourMetal: return {TEXT(""), Hex(240, 120, 32), Hex(255, 190, 80)};
	case Town::Task::BagUp: return {TEXT(""), Hex(108, 140, 74), Hex(150, 180, 110)};
	case Town::Task::MilkCows: return {TEXT(""), Hex(232, 230, 218), Hex(250, 250, 244)};
	case Town::Task::FillTruck: return {TEXT(""), Hex(150, 112, 62), Hex(178, 140, 88)};
	case Town::Task::LoadLogs: return {TEXT(""), Hex(122, 82, 46), Hex(150, 106, 64)};
	case Town::Task::FillSandbags: return {TEXT(""), Hex(196, 172, 118), Hex(222, 202, 150)};
	case Town::Task::Cook: return {TEXT(""), Hex(170, 92, 44), Hex(210, 140, 80)};
	case Town::Task::FixPipes: return {TEXT(""), Water, Hex(140, 200, 220)};
	case Town::Task::PourSlab: return {TEXT(""), Hex(140, 142, 138), Hex(176, 178, 172)};
	case Town::Task::MopHall: return {TEXT("Water left"), Tile, Mud};
	case Town::Task::GrindEdges: return {TEXT("Wheel left"), Hex(74, 78, 84), Hex(196, 110, 50)};
	case Town::Task::SearchRooms: return {TEXT("Air left"), Hex(58, 52, 50), Hex(216, 120, 44)};
	case Town::Task::MuckOut: return {TEXT("Time left"), Hex(120, 104, 70), Hex(74, 52, 28)};
	case Town::Task::PaintWalls: return {TEXT("Paint left"), Hex(150, 172, 160), Hex(96, 88, 76)};
	case Town::Task::DigFooting: return {TEXT("Daylight left"), Hex(60, 40, 24), Hex(84, 116, 58)};
	case Town::Task::ShingleRoof: return {TEXT("Time left"), Hex(52, 52, 56), Hex(176, 134, 82)};
	default: return {TEXT("Steps left"), Tile, Mud};
	}
}
}

// The picture in the middle: a lock, a dial, wires, a mold, a hallway.
class STownPlayBoard : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STownPlayBoard) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&) { SetCanTick(true); ForceVolatile(true); }

	Town::MiniGame Game;
	Town::GameBoard Board;
	float Dial = 0.5f;
	float Time = 0.f;
	float Give = 0.f;  // how far the lock is turned right now
	float Shake = 0.f;

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(700.0, 270.0); }

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
	{
		SLeafWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
		Give = FMath::FInterpTo(Give, 0.f, InDeltaTime, 2.2f); // springs back
		Shake = FMath::FInterpTo(Shake, 0.f, InDeltaTime, 8.f);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Where, const FSlateRect& MyCullingRect, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		switch (KindOf(Game))
		{
		case Town::GameKind::Lock: PaintLock(Out, Layer, Where); break;
		case Town::GameKind::Safe: PaintSafe(Out, Layer, Where); break;
		case Town::GameKind::Wires: PaintWires(Out, Layer, Where); break;
		case Town::GameKind::Swing: PaintSwing(Out, Layer, Where); break;
		case Town::GameKind::Fill: PaintFill(Out, Layer, Where); break;
		case Town::GameKind::Floor: PaintFloor(Out, Layer, Where); break;
		default: break;
		}
		return Layer + 6;
	}

private:
	static void Lines(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const TArray<FVector2f>& Points, const FLinearColor& Color, float Width)
	{
		FSlateDrawElement::MakeLines(Out, Layer, Where.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Width);
	}
	static FVector2f Around(const FVector2f& Center, float Radius, float Degrees)
	{
		const float Angle = FMath::DegreesToRadians(Degrees);
		return Center + FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius;
	}
	static void Arc(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& Center, float Radius, float From, float To, const FLinearColor& Color, float Width)
	{
		TArray<FVector2f> Points;
		for (int32 Step = 0; Step <= 48; ++Step) { Points.Add(Around(Center, Radius, FMath::Lerp(From, To, static_cast<float>(Step) / 48.f))); }
		Lines(Out, Layer, Where, Points, Color, Width);
	}

	void PaintLock(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		const FVector2f Center(350.f + Shake * 8.f * FMath::Sin(Time * 60.f), 188.f);
		Arc(Out, Layer, Where, Center, 172.f, -90.f, 90.f, Edge(), 3.f);
		Arc(Out, Layer, Where, Center, 74.f, 0.f, 360.f, Dim(), 6.f);
		Arc(Out, Layer, Where, Center, 58.f, 0.f, 360.f, Edge(), 2.f);
		// The cylinder turns as far as the pin lets it.
		const float Turned = Give * 90.f;
		Lines(Out, Layer + 1, Where, {Around(Center, 44.f, Turned), Around(Center, 44.f, Turned + 180.f)}, FMath::Lerp(White(), Bright(), Give), 11.f);
		const float Angle = -90.f + 180.f * Dial;
		Lines(Out, Layer + 2, Where, {Around(Center, 20.f, Angle), Around(Center, 180.f, Angle)}, Yellow(), 4.f);
	}

	void PaintSafe(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		const FVector2f Center(260.f + Shake * 8.f * FMath::Sin(Time * 60.f), 135.f);
		Arc(Out, Layer, Where, Center, 124.f, 0.f, 360.f, Dim(), 6.f);
		const float Turned = -330.f * Dial;
		for (int32 Notch = 0; Notch <= 50; ++Notch)
		{
			const bool bLong = Notch % 5 == 0;
			const float Angle = Turned + 330.f * static_cast<float>(Notch) / 50.f;
			Lines(Out, Layer + 1, Where, {Around(Center, 116.f, Angle), Around(Center, bLong ? 98.f : 107.f, Angle)}, bLong ? White() : Dim(), bLong ? 3.f : 1.5f);
			if (bLong) { const FVector2f Text = Around(Center, 82.f, Angle); PaintText(Out, Layer + 2, Where, Text - FVector2f(8.f, 8.f), FString::FromInt(Notch * 2), Font(EFace::Bold, 11), White()); }
		}
		Arc(Out, Layer + 1, Where, Center, 46.f, 0.f, 360.f, Dim(), 8.f);
		Lines(Out, Layer + 3, Where, {FVector2f(Center.X, 0.f), FVector2f(Center.X, 16.f)}, Yellow(), 5.f);
		// The click, as your fingers feel it.
		const float Click = Town::DialFeel(Game, Dial);
		PaintText(Out, Layer + 1, Where, FVector2f(460.f, 40.f), TEXT("Click"), Font(EFace::Bold, 14), Dim());
		for (int32 Bar = 0; Bar < 8; ++Bar)
		{
			const bool bLit = Click * 8.f > static_cast<float>(Bar) + 0.05f;
			const float Tall = 24.f + 14.f * static_cast<float>(Bar);
			PaintBox(Out, Layer + 1, Where, FVector2f(460.f + 24.f * static_cast<float>(Bar), 210.f - Tall), FVector2f(16.f, Tall), bLit ? Bright() : Edge());
		}
	}

	void PaintWires(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		const int32 Count = static_cast<int32>(Board.Ends.size());
		const float Gap = 250.f / static_cast<float>(FMath::Max(1, Count));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float From = Gap * (static_cast<float>(Index) + 0.5f), To = Gap * (static_cast<float>(Board.Ends[static_cast<size_t>(Index)]) + 0.5f);
			TArray<FVector2f> Points;
			for (int32 Step = 0; Step <= 60; ++Step)
			{
				const float Along = static_cast<float>(Step) / 60.f;
				const float Sag = 22.f * FMath::Sin(Along * UE_PI) * FMath::Sin(Along * 7.f + static_cast<float>(Index) * 2.1f);
				Points.Add(FVector2f(60.f + 500.f * Along, FMath::Lerp(From, To, FMath::SmoothStep(0.f, 1.f, Along)) + Sag));
			}
			Lines(Out, Layer, Where, Points, Ink(), 9.f);
			Lines(Out, Layer + 1, Where, Points, Dim(), 4.f);
			PaintText(Out, Layer + 2, Where, FVector2f(30.f, From - 11.f), FString::FromInt(Index + 1), Font(EFace::Black, 16), White());
			const bool bGoal = Board.Ends[static_cast<size_t>(Index)] == Board.Goal;
			const FLinearColor Lit = Town::IsCrimeTask(Game.What) ? Red() : Yellow();
			PaintBox(Out, Layer + 1, Where, FVector2f(560.f, To - 12.f), FVector2f(24.f, 24.f), bGoal ? Lit : Edge());
			if (bGoal) { PaintText(Out, Layer + 2, Where, FVector2f(594.f, To - 10.f), ToUnreal(Board.EndName), Font(EFace::Bold, 14), Lit); }
		}
	}

	void PaintSwing(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		const auto X = [](float Value) { return 30.f + 640.f * Value; };
		PaintText(Out, Layer, Where, FVector2f(30.f, 78.f), LookOf(Game.What).Words, Font(EFace::Bold, 14), Dim());
		PaintBox(Out, Layer, Where, FVector2f(30.f, 110.f), FVector2f(640.f, 44.f), Hex(110, 44, 36));
		PaintBox(Out, Layer + 1, Where, FVector2f(X(Board.Low), 110.f), FVector2f(X(Board.High) - X(Board.Low), 44.f), Sign());
		PaintBox(Out, Layer + 2, Where, FVector2f(X(Town::MeterAt(Game, Time)) - 4.f, 98.f), FVector2f(8.f, 68.f), White());
	}

	void PaintFill(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		constexpr float Top = 15.f, Tall = 240.f, Left = 250.f, Wide = 200.f;
		const float Level = Town::MeterAt(Game, Time);
		const FTaskLook Look = LookOf(Game.What);
		PaintBox(Out, Layer, Where, FVector2f(Left - 10.f, Top), FVector2f(Wide + 20.f, Tall + 10.f), Edge());
		PaintBox(Out, Layer + 1, Where, FVector2f(Left, Top), FVector2f(Wide, Tall), Ink());
		PaintBox(Out, Layer + 2, Where, FVector2f(Left, Top + Tall * (1.f - Level)), FVector2f(Wide, Tall * Level), Look.Main);
		if (Time > 0.6f && Level < 1.f) { PaintBox(Out, Layer + 3, Where, FVector2f(Left + Wide * 0.5f - 6.f, 0.f), FVector2f(12.f, Top + Tall * (1.f - Level)), Look.Mark); }
		PaintBox(Out, Layer + 4, Where, FVector2f(Left - 24.f, Top + Tall * (1.f - Board.High)), FVector2f(Wide + 48.f, 3.f), Bright());
		PaintBox(Out, Layer + 4, Where, FVector2f(Left - 24.f, Top + Tall * (1.f - Board.Low)), FVector2f(Wide + 48.f, 3.f), Bright());
	}

	void PaintFloor(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		constexpr float Tile = 62.f, Left = 164.f, Top = 8.f;
		const FTaskLook Look = LookOf(Game.What);
		for (int32 Index = 0; Index < Town::MopWide * Town::MopTall; ++Index)
		{
			const FVector2f At(Left + Tile * static_cast<float>(Index % Town::MopWide), Top + Tile * static_cast<float>(Index / Town::MopWide));
			PaintBox(Out, Layer, Where, At, FVector2f(Tile - 4.f, Tile - 4.f), Look.Main);
			if ((Game.Dirty >> Index) & 1u) { PaintBox(Out, Layer + 1, Where, At + FVector2f(11.f, 11.f), FVector2f(36.f, 36.f), FLinearColor::White, Plate(Look.Mark, Ink(0.5f), 16.f, 2.f)); }
			if (Index == Game.At) { PaintBox(Out, Layer + 2, Where, At + FVector2f(15.f, 15.f), FVector2f(28.f, 28.f), FLinearColor::White, Plate(Yellow(), White(), 6.f, 2.f)); }
		}
	}
};

void STownPlay::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	SetCanTick(true);
	if (const UTownPlayComponent* Now = Play()) { Number = Now->GetGame().Number; }

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 70.f)
		[
			SNew(SBorder).BorderImage(Plate(Ink(0.92f), Edge(), 10.f, 1.f)).Padding(FMargin(40.f, 28.f, 40.f, 22.f))
			[
				SNew(SBox).WidthOverride(700.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f) [ SNew(STextBlock).Font(Font(EFace::Black, 28)).ColorAndOpacity(FSlateColor(White())).Text_Lambda([this]() { return FText::FromString(ToUnreal(Board.Title)); }) ]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock).Font(Font(EFace::Bold, 14)).Text(this, &STownPlay::Status)
							.ColorAndOpacity_Lambda([this]()
							{
								const UTownPlayComponent* Now = Play();
								const bool bGood = Now && (EndedAt > 0.0 ? Now->GetGame().bWon : Now->GetGame().bGood);
								return FSlateColor(FSlateApplication::Get().GetCurrentTime() > FlashUntil && EndedAt == 0.0 ? Dim() : bGood ? Bright() : Red());
							})
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 16.f)
					[
						SNew(STextBlock).Font(Font(EFace::Regular, 19)).ColorAndOpacity(FSlateColor(White())).AutoWrapText(true)
						.Text_Lambda([this]() { return FText::FromString(bRemembering ? FString(TEXT("Remember this. You won't see it again.")) : ToUnreal(Board.Prompt)); })
					]
					+ SVerticalBox::Slot().AutoHeight() [ SAssignNew(Drawing, STownPlayBoard) ]
					+ SVerticalBox::Slot().AutoHeight() [ SAssignNew(Choices, SVerticalBox) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
					[
						SNew(STextBlock).Font(Font(EFace::Regular, 14)).ColorAndOpacity(FSlateColor(Dim())).AutoWrapText(true)
						.Visibility_Lambda([this]() { return Board.Help.empty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
						.Text_Lambda([this]() { return FText::FromString(ToUnreal(Board.Help)); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SHorizontalBox).Visibility_Lambda([this]() { return Board.Style == Town::GameStyle::Pick ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SBox).Visibility_Lambda([this]() { return Board.Style == Town::GameStyle::Meter ? EVisibility::Collapsed : EVisibility::HitTestInvisible; }) [ Key(TEXT("Arrows")) ]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 4.f, 18.f, 0.f)
							[
								SNew(STextBlock).Font(Font(EFace::Regular, 13)).ColorAndOpacity(FSlateColor(Dim()))
								.Visibility_Lambda([this]() { return Board.Style == Town::GameStyle::Meter ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
								.Text_Lambda([this]() { return FText::FromString(Board.Style == Town::GameStyle::Grid ? TEXT("Move") : TEXT("or mouse")); })
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SBox).Visibility_Lambda([this]() { return Board.Style == Town::GameStyle::Grid ? EVisibility::Collapsed : EVisibility::HitTestInvisible; }) [ Key(TEXT("Space")) ]
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 4.f, 18.f, 0.f)
							[
								SNew(STextBlock).Font(Font(EFace::Regular, 13)).ColorAndOpacity(FSlateColor(Dim()))
								.Visibility_Lambda([this]() { return Board.Style == Town::GameStyle::Grid ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
								.Text(FText::FromString(TEXT("or click")))
							]
						]
						+ SHorizontalBox::Slot().FillWidth(1.f)
						+ SHorizontalBox::Slot().AutoWidth() [ Key(TEXT("R")) ]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 4.f, 18.f, 0.f) [ Label(TEXT("Let your skill decide"), 13, Dim()) ]
						+ SHorizontalBox::Slot().AutoWidth() [ Key(TEXT("Esc")) ]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 4.f, 0.f, 0.f) [ Label(TEXT("Stop"), 13, Dim()) ]
					]
				]
			]
		]
	];
	Fill();
}

UTownPlayComponent* STownPlay::Play() const { return Me() ? Me()->GetPlay() : nullptr; }
float STownPlay::RoundTime() const { return Me() ? static_cast<float>(Me()->GetWorld()->GetTimeSeconds() - RoundStart) : 0.f; }

FText STownPlay::Status() const
{
	const UTownPlayComponent* Now = Play();
	if (!Now) { return FText::GetEmpty(); }
	const FTownGame& Game = Now->GetGame();
	const bool bWork = !Town::IsCrimeTask(Game.Task());
	if (EndedAt > 0.0) { return FText::FromString(bWork ? TEXT("Done") : Game.bWon ? TEXT("Got it") : TEXT("No good")); }
	if (Board.Style == Town::GameStyle::Grid) { return FText::FromString(FString::Printf(TEXT("%s: %d"), LookOf(Game.Task()).Words, Game.Moves)); }
	FString Out = FString::Printf(TEXT("%d of %d"), FMath::Min(Game.Round + 1, Game.Rounds), Game.Rounds);
	if (!bWork) { const int32 Left = FMath::Max(0, Game.MaxMisses - Game.Misses); Out += FString::Printf(TEXT("   Mistakes left: %d"), Left); }
	return FText::FromString(Out);
}

void STownPlay::Fill()
{
	const UTownPlayComponent* Now = Play();
	if (!Now) { return; }
	const FTownGame& Game = Now->GetGame();
	const bool bNewRound = SeenRound != Game.Round;
	const bool bWasEmpty = SeenTurn < 0;
	SeenTurn = Game.Turn;
	Drawing->Game = Game.ToBrain();
	if (!bNewRound) { return; }
	SeenRound = Game.Round;
	Board = Town::BoardOf(Drawing->Game);
	Drawing->Board = Board;
	RoundStart = Me()->GetWorld()->GetTimeSeconds();
	if (bWasEmpty) { bRemembering = !Board.Memo.empty(); }
	const bool bDrawn = Board.Style != Town::GameStyle::Pick || !Board.Ends.empty();
	Drawing->SetVisibility(bDrawn ? EVisibility::HitTestInvisible : EVisibility::Collapsed);

	Choices->ClearChildren();
	FirstChoice.Reset();
	if (bRemembering)
	{
		Choices->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 16.f) [ SNew(STextBlock).Text(FText::FromString(ToUnreal(Board.Memo))).Font(Font(EFace::Bold, 22)).ColorAndOpacity(FSlateColor(Yellow())).LineHeightPercentage(1.35f) ];
		const TSharedRef<STownOption> Ready = SNew(STownOption).Label(TEXT("I've got it")).OnPick_Lambda([this]() { bRemembering = false; SeenRound = -1; Fill(); });
		FirstChoice = Ready->GetButton();
		Choices->AddSlot().AutoHeight() [ Ready ];
	}
	else
	{
		for (int32 Index = 0; Index < static_cast<int32>(Board.Options.size()); ++Index)
		{
			const FString Words = ToUnreal(Board.Options[static_cast<size_t>(Index)]);
			const TSharedRef<STownOption> Fresh = SNew(STownOption).Label(Board.Ends.empty() ? Words : (Town::IsCrimeTask(Game.Task()) ? TEXT("Cut wire ") : TEXT("Wire ")) + Words).OnPick_Lambda([this, Index]() { Pick(Index); });
			if (!FirstChoice.IsValid()) { FirstChoice = Fresh->GetButton(); }
			Choices->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f) [ Fresh ];
		}
	}
	if (!bWasEmpty) { FSlateApplication::Get().SetKeyboardFocus(FirstFocus()); } // the first time, the screen's owner does it
}

TSharedRef<SWidget> STownPlay::FirstFocus() { return FirstChoice.IsValid() ? FirstChoice.ToSharedRef() : AsShared(); }

void STownPlay::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	STownScreen::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	UTownPlayComponent* Now = Play();
	if (!Now) { Close(); return; }
	const FTownGame& Game = Now->GetGame();
	if (Game.Number != Number) { Close(); return; }
	if (!Game.bActive)
	{
		if (EndedAt == 0.0) { EndedAt = InCurrentTime; Drawing->Game = Game.ToBrain(); }
		if (InCurrentTime > EndedAt + 0.7) { Close(); }
		return;
	}
	if (Game.Turn != SeenTurn)
	{
		FlashUntil = InCurrentTime + 0.6;
		Drawing->Give = Game.bGood ? 1.f : Game.Feel;
		if (!Game.bGood) { Drawing->Shake = 1.f; }
		Fill();
	}
	Dial = FMath::Clamp(Dial + 0.22f * static_cast<float>(Turning) * InDeltaTime, 0.f, 1.f);
	Drawing->Dial = Dial;
	Drawing->Time = RoundTime();
	// Nobody stopped it, so it runs over.
	if (Town::FactsOf(Game.Task()).Kind == Town::GameKind::Fill && Town::MeterAt(Drawing->Game, RoundTime()) >= 1.f) { Act(); }
}

void STownPlay::Act()
{
	UTownPlayComponent* Now = Play();
	if (!Now || SeenTurn != Now->GetGame().Turn) { return; } // still waiting for the last one
	if (Board.Style == Town::GameStyle::Dial) { Now->Move(0, Dial); }
	if (Board.Style == Town::GameStyle::Meter) { Now->Move(0, RoundTime()); }
}

void STownPlay::Pick(int32 Choice) { if (UTownPlayComponent* Now = Play()) { Now->Move(Choice, RoundTime()); } }

FReply STownPlay::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Pressed = InKeyEvent.GetKey();
	UTownPlayComponent* Now = Play();
	if (!Now) { return STownScreen::OnKeyDown(MyGeometry, InKeyEvent); }
	if (Pressed == EKeys::Escape) { Now->Settle(false); Close(); return FReply::Handled(); }
	if (Pressed == EKeys::R && !InKeyEvent.IsRepeat()) { Now->Settle(true); return FReply::Handled(); }
	const int32 Way = Pressed == EKeys::Up || Pressed == EKeys::W ? 0 : Pressed == EKeys::Right || Pressed == EKeys::D ? 1 : Pressed == EKeys::Down || Pressed == EKeys::S ? 2 : Pressed == EKeys::Left || Pressed == EKeys::A ? 3 : -1;
	if (Board.Style == Town::GameStyle::Grid && Way >= 0) { Now->Move(Way, 0.f); return FReply::Handled(); }
	if (Board.Style == Town::GameStyle::Dial && (Way == 1 || Way == 3)) { Turning = Way == 1 ? 1 : -1; return FReply::Handled(); }
	if (Board.Style != Town::GameStyle::Pick && (Pressed == EKeys::SpaceBar || Pressed == EKeys::Enter)) { if (!InKeyEvent.IsRepeat()) { Act(); } return FReply::Handled(); }
	return STownScreen::OnKeyDown(MyGeometry, InKeyEvent);
}

FReply STownPlay::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Let = InKeyEvent.GetKey();
	if (Let == EKeys::Right || Let == EKeys::D || Let == EKeys::Left || Let == EKeys::A) { Turning = 0; }
	return STownScreen::OnKeyUp(MyGeometry, InKeyEvent);
}

FReply STownPlay::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (Board.Style == Town::GameStyle::Dial && !MouseEvent.GetCursorDelta().IsNearlyZero())
	{
		const FGeometry& Area = Drawing->GetCachedGeometry();
		const double Wide = Area.GetLocalSize().X;
		if (Wide > 1.0) { Dial = static_cast<float>(FMath::Clamp(Area.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()).X / Wide, 0.0, 1.0)); }
	}
	return STownScreen::OnMouseMove(MyGeometry, MouseEvent);
}

FReply STownPlay::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	Act();
	return STownScreen::OnMouseButtonDown(MyGeometry, MouseEvent);
}
