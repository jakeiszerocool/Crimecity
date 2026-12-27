#include "UI/STownPlay.h"
#include "CrimeTown.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Player/TownPlayComponent.h"
#include "Player/TownPlayer.h"
#include "Rendering/DrawElements.h"
#include "UI/TownHud.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "World/TownBench.h"

using namespace TownUi;

namespace
{
Town::GameKind PlayKind(const Town::MiniGame& Game) { return Town::FactsOf(Game.What).Kind; }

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
	case Town::Task::LiftWallet: return {TEXT("Their attention"), White(), White()};
	case Town::Task::FollowThem: return {TEXT("Where they're looking"), White(), White()};
	case Town::Task::Strike: return {TEXT("The street"), White(), White()};
	case Town::Task::HoldLine: return {TEXT("The other side of the street"), White(), White()};
	case Town::Task::MovePatient: return {TEXT("The bed"), White(), White()};
	case Town::Task::ChestCompressions: return {TEXT("The beat"), White(), White()};
	case Town::Task::HoldHose: return {TEXT("Your aim"), White(), White()};
	case Town::Task::CloseCase: return {TEXT("The jury"), White(), White()};
	case Town::Task::LoadTrailer: return {TEXT("The next steer"), White(), White()};
	case Town::Task::PlantRows: return {TEXT("The row"), White(), White()};
	case Town::Task::FellTree: return {TEXT("The blade"), White(), White()};
	case Town::Task::Exercise: return {TEXT("Your breath"), White(), White()};
	case Town::Task::LayFloor: return {TEXT("The board"), White(), White()};
	case Town::Task::RaiseFrame: return {TEXT("The wall"), White(), White()};
	case Town::Task::StitchUp: return {TEXT("Your breath"), White(), White()};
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

// What is drawn over the scene: the band to stop in, the numbers on the wires, the reading on the scale.
// Without the scene, which needs the imported kit, it draws the whole thing flat.
class STownPlayBoard : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STownPlayBoard) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&) { SetCanTick(false); ForceVolatile(true); SetVisibility(EVisibility::HitTestInvisible); }

	TWeakObjectPtr<ATownBench> Bench;
	TWeakObjectPtr<ATownPlayer> Mine;
	FTownBenchState Now;

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

	// Where a spot in the world is on this widget, which covers the whole view.
	bool Find(const FGeometry& Where, const FVector& Spot, FVector2f& Out) const
	{
		const APlayerController* Eyes = Mine.IsValid() ? Cast<APlayerController>(Mine->GetController()) : nullptr;
		FVector2D Pixel;
		if (!Eyes || !Eyes->ProjectWorldLocationToScreen(Spot, Pixel, true)) { return false; }
		Out = FVector2f(Pixel) / FMath::Max(0.01f, Where.Scale);
		return true;
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Where, const FSlateRect& MyCullingRect, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		const Town::GameKind Kind = PlayKind(Now.Game);
		if (Kind == Town::GameKind::Swing) { MarkTiming(Out, Layer, Where); return Layer + 6; }
		if (const ATownBench* Scene = Bench.Get())
		{
			if (Kind == Town::GameKind::Fill) { MarkFill(Out, Layer, Where, *Scene); }
			if (Kind == Town::GameKind::Wires) { MarkWires(Out, Layer, Where, *Scene); }
			return Layer + 6;
		}
		if (Now.Board.Style == Town::GameStyle::Pick && Now.Board.Ends.empty()) { return Layer; }
		const FVector2f Size(Where.GetLocalSize()), Room(700.f, 270.f), At((Size - Room) * 0.5f);
		PaintBox(Out, Layer, Where, At - FVector2f(40.f, 40.f), Room + FVector2f(80.f, 80.f), FLinearColor::White, Plate(Ink(0.82f), Ink(), 14.f));
		const FGeometry Flat = Where.MakeChild(Room, FSlateLayoutTransform(At));
		switch (Kind)
		{
		case Town::GameKind::Lock: PaintLock(Out, Layer + 1, Flat); break;
		case Town::GameKind::Safe: PaintSafe(Out, Layer + 1, Flat); break;
		case Town::GameKind::Wires: PaintWires(Out, Layer + 1, Flat); break;
		case Town::GameKind::Fill: PaintFill(Out, Layer + 1, Flat); break;
		case Town::GameKind::Floor: PaintFloor(Out, Layer + 1, Flat); break;
		default: break;
		}
		return Layer + 8;
	}

private:
	FLinearColor Struck(const FLinearColor& Calm) const { return Now.Glad > 0.05f ? FMath::Lerp(Calm, Good(), Now.Glad) : FMath::Lerp(Calm, Bad(), Now.Shake); }

	// A line with the good part on it, and where you are now.
	void MarkTiming(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		constexpr float Wide = 560.f;
		const FVector2f Size(Where.GetLocalSize());
		const FVector2f At((Size.X - Wide) * 0.5f, Size.Y - 176.f);
		const FString Words = LookOf(Now.Game.What).Words;
		const FSlateFontInfo Face = Font(EFace::Bold, 15);
		PaintText(Out, Layer, Where, FVector2f(Size.X * 0.5f - TextWidth(Words, Face) * 0.5f, At.Y - 46.f), Words, Face, White(0.85f));
		const auto Pill = [&](int32 Over, float From, float To, float Tall, const FLinearColor& Color) { PaintBox(Out, Layer + Over, Where, At + FVector2f(From, -Tall * 0.5f), FVector2f(To - From, Tall), Color, Plate(FLinearColor::White, FLinearColor::White, Tall * 0.5f)); };
		Pill(0, -4.f, Wide + 4.f, 14.f, Ink(0.55f));
		Pill(1, 0.f, Wide, 6.f, White(0.35f));
		Pill(2, Wide * Now.Board.Low, Wide * Now.Board.High, 14.f, Struck(Good()));
		const float X = Wide * Town::MeterAt(Now.Game, Now.Time);
		PaintBox(Out, Layer + 3, Where, At + FVector2f(X - 6.f, -23.f), FVector2f(12.f, 46.f), FLinearColor::White, Plate(Accent(), Ink(), 6.f, 2.f));
	}

	// Two lines across the thing you fill. Without a flat face to draw them on, the timing line does it.
	void MarkFill(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const ATownBench& Scene) const
	{
		FVector From, To;
		if (!Scene.GetArea(From, To)) { MarkTiming(Out, Layer, Where); return; }
		const FVector Side = FVector(To.X - From.X, To.Y - From.Y, 0.0);
		const auto Line = [&](float Level, FVector2f& Left, FVector2f& Right)
		{
			const FVector Start(From.X, From.Y, FMath::Lerp(To.Z, From.Z, static_cast<double>(Level)));
			return Find(Where, Start - Side * 0.04, Left) && Find(Where, Start + Side * 1.04, Right);
		};
		FVector2f LowLeft, LowRight, HighLeft, HighRight;
		if (Line(Now.Board.Low, LowLeft, LowRight) && Line(Now.Board.High, HighLeft, HighRight))
		{
			const FLinearColor Color = Struck(White());
			for (const TArray<FVector2f>& Points : {TArray<FVector2f>{LowLeft, LowRight}, TArray<FVector2f>{HighLeft, HighRight}})
			{
				PaintLines(Out, Layer, Where, Points, Ink(0.6f), 6.f);
				PaintLines(Out, Layer + 1, Where, Points, Color, 3.f);
			}
			const FString Words = TEXT("Stop here");
			const FSlateFontInfo Face = Font(EFace::Bold, 15);
			const FVector2f Corner = (LowRight + HighRight) * 0.5f + FVector2f(14.f, -16.f);
			PaintBox(Out, Layer, Where, Corner, FVector2f(TextWidth(Words, Face) + 24.f, 32.f), FLinearColor::White, Plate(Ink(0.7f), Ink(), 7.f));
			PaintText(Out, Layer + 1, Where, Corner + FVector2f(12.f, 5.f), Words, Face, Color);
		}
		FVector2f A, B;
		if (Scene.GetScreen(From, To) && Find(Where, From, A) && Find(Where, To, B))
		{
			const float Middle = (Now.Board.Low + Now.Board.High) * 0.5f, Tall = FMath::Max(12.f, FMath::Abs(A.Y - B.Y));
			const FString Reading = FString::Printf(TEXT("%.1f g"), 3.5f * Town::MeterAt(Now.Game, Now.Time) / FMath::Max(0.01f, Middle));
			const FSlateFontInfo Face = Font(EFace::Black, FMath::RoundToInt32(Tall * 0.62f));
			PaintText(Out, Layer + 1, Where, (A + B) * 0.5f - FVector2f(TextWidth(Reading, Face) * 0.5f, Tall * 0.52f), Reading, Face, Ink(0.9f));
		}
	}

	void MarkWires(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const ATownBench& Scene) const
	{
		const int32 Count = static_cast<int32>(Now.Board.Ends.size());
		const FSlateFontInfo Face = Font(EFace::Bold, 15);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FVector2f At;
			if (Find(Where, Scene.WireSpot(Index, Count, false), At))
			{
				const FString Name = FString::FromInt(Index + 1);
				const FVector2f Middle = At - FVector2f(62.f, 0.f);
				PaintBox(Out, Layer, Where, Middle - FVector2f(17.f, 17.f), FVector2f(34.f, 34.f), FLinearColor::White, Plate(White(), White(), 17.f));
				PaintText(Out, Layer + 1, Where, Middle - FVector2f(TextWidth(Name, Face) * 0.5f, 12.f), Name, Face, Ink());
			}
			if (Now.Board.Ends[static_cast<size_t>(Index)] == Now.Board.Goal && Find(Where, Scene.WireSpot(Now.Board.Goal, Count, true), At))
			{
				const FString Name = ToUnreal(Now.Board.EndName);
				const FVector2f Size(TextWidth(Name, Face) + 24.f, 32.f), Corner = At + FVector2f(Size.X * -0.5f, -80.f);
				PaintBox(Out, Layer, Where, Corner, Size, FLinearColor::White, Plate(Ink(0.8f), Ink(), 7.f));
				PaintText(Out, Layer + 1, Where, Corner + FVector2f(12.f, 5.f), Name, Face, Town::IsCrimeTask(Now.Game.What) ? Bad() : Warn());
			}
		}
	}

	// The flat drawings
	static FVector2f Around(const FVector2f& Center, float Radius, float Degrees)
	{
		const float Angle = FMath::DegreesToRadians(Degrees);
		return Center + FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius;
	}

	void PaintLock(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		const FVector2f Center(350.f + Now.Shake * 8.f * FMath::Sin(Now.Time * 60.f), 188.f);
		PaintArc(Out, Layer, Where, Center, 172.f, -90.f, 90.f, Edge(), 3.f);
		PaintArc(Out, Layer, Where, Center, 74.f, 0.f, 360.f, Dim(), 6.f);
		PaintArc(Out, Layer, Where, Center, 58.f, 0.f, 360.f, Edge(), 2.f);
		// The cylinder turns as far as the pin lets it.
		const float Turned = Now.Give * 90.f;
		PaintLines(Out, Layer + 1, Where, {Around(Center, 44.f, Turned), Around(Center, 44.f, Turned + 180.f)}, FMath::Lerp(White(), Good(), Now.Give), 11.f);
		const float Angle = -90.f + 180.f * Now.Dial;
		PaintLines(Out, Layer + 2, Where, {Around(Center, 20.f, Angle), Around(Center, 180.f, Angle)}, Accent(), 4.f);
	}

	void PaintSafe(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		const FVector2f Center(260.f + Now.Shake * 8.f * FMath::Sin(Now.Time * 60.f), 135.f);
		PaintArc(Out, Layer, Where, Center, 124.f, 0.f, 360.f, Dim(), 6.f);
		const float Turned = -330.f * Now.Dial;
		for (int32 Notch = 0; Notch <= 50; ++Notch)
		{
			const bool bLong = Notch % 5 == 0;
			const float Angle = Turned + 330.f * static_cast<float>(Notch) / 50.f;
			PaintLines(Out, Layer + 1, Where, {Around(Center, 116.f, Angle), Around(Center, bLong ? 98.f : 107.f, Angle)}, bLong ? White() : Dim(), bLong ? 3.f : 1.5f);
			if (bLong) { const FVector2f Text = Around(Center, 82.f, Angle); PaintText(Out, Layer + 2, Where, Text - FVector2f(8.f, 8.f), FString::FromInt(Notch * 2), Font(EFace::Bold, 11), White()); }
		}
		PaintArc(Out, Layer + 1, Where, Center, 46.f, 0.f, 360.f, Dim(), 8.f);
		PaintLines(Out, Layer + 3, Where, {FVector2f(Center.X, 0.f), FVector2f(Center.X, 16.f)}, Accent(), 5.f);
		// The click, as your fingers feel it.
		const float Click = Town::DialFeel(Now.Game, Now.Dial);
		PaintText(Out, Layer + 1, Where, FVector2f(460.f, 40.f), TEXT("Click"), Font(EFace::Bold, 14), Dim());
		for (int32 Bar = 0; Bar < 8; ++Bar)
		{
			const bool bLit = Click * 8.f > static_cast<float>(Bar) + 0.05f;
			const float Tall = 24.f + 14.f * static_cast<float>(Bar);
			PaintBox(Out, Layer + 1, Where, FVector2f(460.f + 24.f * static_cast<float>(Bar), 210.f - Tall), FVector2f(16.f, Tall), bLit ? Good() : Edge());
		}
	}

	void PaintWires(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		const int32 Count = static_cast<int32>(Now.Board.Ends.size());
		const float Gap = 250.f / static_cast<float>(FMath::Max(1, Count));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float From = Gap * (static_cast<float>(Index) + 0.5f), To = Gap * (static_cast<float>(Now.Board.Ends[static_cast<size_t>(Index)]) + 0.5f);
			TArray<FVector2f> Points;
			for (int32 Step = 0; Step <= 60; ++Step)
			{
				const float Along = static_cast<float>(Step) / 60.f;
				const float Sag = 22.f * FMath::Sin(Along * UE_PI) * FMath::Sin(Along * 7.f + static_cast<float>(Index) * 2.1f);
				Points.Add(FVector2f(60.f + 500.f * Along, FMath::Lerp(From, To, FMath::SmoothStep(0.f, 1.f, Along)) + Sag));
			}
			PaintLines(Out, Layer, Where, Points, Ink(), 9.f);
			PaintLines(Out, Layer + 1, Where, Points, Dim(), 4.f);
			PaintText(Out, Layer + 2, Where, FVector2f(30.f, From - 11.f), FString::FromInt(Index + 1), Font(EFace::Black, 16), White());
			const bool bGoal = Now.Board.Ends[static_cast<size_t>(Index)] == Now.Board.Goal;
			const FLinearColor Lit = Town::IsCrimeTask(Now.Game.What) ? Bad() : Accent();
			PaintBox(Out, Layer + 1, Where, FVector2f(560.f, To - 12.f), FVector2f(24.f, 24.f), bGoal ? Lit : Edge());
			if (bGoal) { PaintText(Out, Layer + 2, Where, FVector2f(594.f, To - 10.f), ToUnreal(Now.Board.EndName), Font(EFace::Bold, 14), Lit); }
		}
	}

	void PaintFill(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		constexpr float Top = 15.f, Tall = 240.f, Left = 250.f, Wide = 200.f;
		const float Level = Town::MeterAt(Now.Game, Now.Time);
		const FTaskLook Look = LookOf(Now.Game.What);
		PaintBox(Out, Layer, Where, FVector2f(Left - 10.f, Top), FVector2f(Wide + 20.f, Tall + 10.f), Edge());
		PaintBox(Out, Layer + 1, Where, FVector2f(Left, Top), FVector2f(Wide, Tall), Ink());
		PaintBox(Out, Layer + 2, Where, FVector2f(Left, Top + Tall * (1.f - Level)), FVector2f(Wide, Tall * Level), Look.Main);
		if (Now.Time > 0.6f && Level < 1.f) { PaintBox(Out, Layer + 3, Where, FVector2f(Left + Wide * 0.5f - 6.f, 0.f), FVector2f(12.f, Top + Tall * (1.f - Level)), Look.Mark); }
		PaintBox(Out, Layer + 4, Where, FVector2f(Left - 24.f, Top + Tall * (1.f - Now.Board.High)), FVector2f(Wide + 48.f, 3.f), White());
		PaintBox(Out, Layer + 4, Where, FVector2f(Left - 24.f, Top + Tall * (1.f - Now.Board.Low)), FVector2f(Wide + 48.f, 3.f), White());
	}

	void PaintFloor(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where) const
	{
		constexpr float Tile = 62.f, Left = 164.f, Top = 8.f;
		const FTaskLook Look = LookOf(Now.Game.What);
		for (int32 Index = 0; Index < Town::MopWide * Town::MopTall; ++Index)
		{
			const FVector2f At(Left + Tile * static_cast<float>(Index % Town::MopWide), Top + Tile * static_cast<float>(Index / Town::MopWide));
			PaintBox(Out, Layer, Where, At, FVector2f(Tile - 4.f, Tile - 4.f), Look.Main);
			if ((Now.Game.Dirty >> Index) & 1u) { PaintBox(Out, Layer + 1, Where, At + FVector2f(11.f, 11.f), FVector2f(36.f, 36.f), FLinearColor::White, Plate(Look.Mark, Ink(0.5f), 16.f, 2.f)); }
			if (Index == Now.Game.At) { PaintBox(Out, Layer + 2, Where, At + FVector2f(15.f, 15.f), FVector2f(28.f, 28.f), FLinearColor::White, Plate(Accent(), White(), 6.f, 2.f)); }
		}
	}
};

void STownPlay::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	SetCanTick(true);
	SAssignNew(Drawing, STownPlayBoard);
	if (const UTownPlayComponent* Now = Play())
	{
		Number = Now->GetGame().Number;
		Bench = ATownBench::Open(Me(), Now->GetGame().Task());
	}
	Drawing->Bench = Bench;
	Drawing->Mine = Me();
	const auto ShowIf = [](auto Test) { return TAttribute<EVisibility>::CreateLambda([Test]() { return Test() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }); };

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot() [ SNew(STownScrim).Left(0.4f).Bottom(0.24f).Dark(0.72f) ]
		+ SOverlay::Slot() [ Drawing.ToSharedRef() ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(72.f, 60.f)
		[
			SNew(SBox).WidthOverride(430.f)
			[
				SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(Font(EFace::Black, 42)).ColorAndOpacity(FSlateColor(White())).ShadowOffset(FVector2D(0.0, 2.0)).ShadowColorAndOpacity(Ink(0.7f)).AutoWrapText(true)
					.Text_Lambda([this]() { return FText::FromString(ToUnreal(Board.Title)); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(Font(EFace::Bold, 17)).ColorAndOpacity(FSlateColor(White())).ShadowOffset(FVector2D(0.0, 1.5)).ShadowColorAndOpacity(Ink(0.7f)).AutoWrapText(true)
					.Visibility(ShowIf([this]() { return !bPaper; }))
					.Text_Lambda([this]() { return FText::FromString(bRemembering ? FString(TEXT("Remember this. You won't see it again.")) : ToUnreal(Board.Prompt)); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(Font(EFace::Regular, 14)).ColorAndOpacity(FSlateColor(White(0.88f))).ShadowOffset(FVector2D(0.0, 1.5)).ShadowColorAndOpacity(Ink(0.7f)).AutoWrapText(true)
					.Visibility(ShowIf([this]() { return !Board.Help.empty(); }))
					.Text_Lambda([this]() { return FText::FromString(ToUnreal(Board.Help)); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 22.f, 0.f, 0.f)
				[
					Label(TAttribute<FText>::CreateLambda([this]() { return Status(); }), 15, TAttribute<FSlateColor>::CreateLambda([this]() { return StatusColor(); }), EFace::Bold)
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 72.f, 124.f) [ SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(Board.Ends.empty() ? 470.f : 900.f); }) [ SAssignNew(Choices, SVerticalBox) ] ]
		// The writing on the paper, held in place over it.
		+ SOverlay::Slot()
		[
			SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Top).Padding_Lambda([this]() { return FMargin(SheetAt.X, SheetAt.Y, 0.f, 0.f); })
			.Visibility_Lambda([this]() { return bPaper && SheetSize.X > 1.f ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SBox).WidthOverride_Lambda([this]() { return FOptionalSize(SheetSize.X); }).HeightOverride_Lambda([this]() { return FOptionalSize(SheetSize.Y); }).Padding(FMargin(64.f, 70.f, 64.f, 30.f))
				[
					SAssignNew(Sheet, SVerticalBox)
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 72.f, 56.f)
		[
			SNew(SHorizontalBox).Visibility(EVisibility::HitTestInvisible)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 30.f, 0.f) [ SNew(SBox).Visibility(ShowIf([this]() { return Board.Style == Town::GameStyle::Dial; })) [ Hint(TEXT("Turn, or use the mouse"), TEXT("A D")) ] ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 30.f, 0.f) [ SNew(SBox).Visibility(ShowIf([this]() { return Board.Style == Town::GameStyle::Grid; })) [ Hint(TEXT("Move"), TEXT("W A S D")) ] ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 30.f, 0.f) [ SNew(SBox).Visibility(ShowIf([this]() { return Board.Style == Town::GameStyle::Dial; })) [ Hint(TEXT("Try it"), TEXT("Space")) ] ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 30.f, 0.f) [ SNew(SBox).Visibility(ShowIf([this]() { return Board.Style == Town::GameStyle::Meter; })) [ Hint(TEXT("Now"), TEXT("Space")) ] ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 30.f, 0.f) [ Hint(TEXT("Let your skill decide"), TEXT("R")) ]
			+ SHorizontalBox::Slot().AutoWidth() [ Hint(TEXT("Stop"), TEXT("Esc")) ]
		]
	];
	Fill();
}

STownPlay::~STownPlay() { if (ATownBench* Scene = Bench.Get()) { Scene->Shut(0.35f); } }

UTownPlayComponent* STownPlay::Play() const { return Me() ? Me()->GetPlay() : nullptr; }
float STownPlay::RoundTime() const { return Me() ? static_cast<float>(Me()->GetWorld()->GetTimeSeconds() - RoundStart) : 0.f; }

FSlateColor STownPlay::StatusColor() const
{
	const UTownPlayComponent* Now = Play();
	const bool bGood = Now && (EndedAt > 0.0 ? Now->GetGame().bWon : Now->GetGame().bGood);
	return FSlateColor(FSlateApplication::Get().GetCurrentTime() > FlashUntil && EndedAt == 0.0 ? White(0.8f) : bGood ? Good() : Bad());
}

FText STownPlay::Status() const
{
	const UTownPlayComponent* Now = Play();
	if (!Now) { return FText::GetEmpty(); }
	const FTownGame& Game = Now->GetGame();
	const bool bWork = !Town::IsCrimeTask(Game.Task());
	if (EndedAt > 0.0) { return FText::FromString(bWork ? TEXT("Done") : Game.bWon ? TEXT("Got it") : TEXT("No good")); }
	if (Board.Style == Town::GameStyle::Grid) { return FText::FromString(FString::Printf(TEXT("%s: %d"), LookOf(Game.Task()).Words, Game.Moves)); }
	FString Out = FString::Printf(TEXT("%d of %d"), FMath::Min(Game.Round + 1, Game.Rounds), Game.Rounds);
	if (!bWork) { Out += FString::Printf(TEXT(", %d mistakes left"), FMath::Max(0, Game.MaxMisses - Game.Misses)); }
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
	Drawing->Now.Game = Game.ToBrain();
	if (!bNewRound) { return; }
	SeenRound = Game.Round;
	Board = Town::BoardOf(Drawing->Now.Game);
	Drawing->Now.Board = Board;
	RoundStart = Me()->GetWorld()->GetTimeSeconds();
	if (bWasEmpty) { bRemembering = !Board.Memo.empty(); }
	FVector From, To;
	bPaper = Bench.IsValid() && Board.Style == Town::GameStyle::Pick && Board.Ends.empty() && Bench->GetArea(From, To);

	Choices->ClearChildren();
	Sheet->ClearChildren();
	FirstChoice.Reset();
	SVerticalBox& List = bPaper ? *Sheet : *Choices;
	const FLinearColor Pen = bPaper ? Ink(0.92f) : White();
	if (bPaper && !bRemembering) { List.AddSlot().AutoHeight().Padding(16.f, 0.f, 16.f, 26.f) [ Words(ToUnreal(Board.Prompt), 28, Pen, EFace::Bold) ]; }
	if (bRemembering)
	{
		if (bPaper) { List.AddSlot().AutoHeight().Padding(16.f, 0.f, 16.f, 18.f) [ Words(TEXT("Remember this. You won't see it again."), 16, Ink(0.65f)) ]; }
		const TSharedRef<STextBlock> Memo = Words(ToUnreal(Board.Memo), 26, Pen, EFace::Bold);
		Memo->SetLineHeightPercentage(1.35f);
		List.AddSlot().AutoHeight().Padding(16.f, 0.f, 16.f, 20.f) [ Memo ];
		const TSharedRef<STownOption> Ready = SNew(STownOption).Label(TEXT("I've got it")).Paper(bPaper).Size(bPaper ? 22 : 16).OnPick_Lambda([this]() { bRemembering = false; SeenRound = -1; Fill(); });
		FirstChoice = Ready->GetButton();
		List.AddSlot().AutoHeight() [ Ready ];
	}
	else
	{
		// Wires are picked from a row under them, everything else from a list.
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		if (!Board.Ends.empty()) { List.AddSlot().AutoHeight().HAlign(HAlign_Right) [ Row ]; }
		for (int32 Index = 0; Index < static_cast<int32>(Board.Options.size()); ++Index)
		{
			const FString Name = ToUnreal(Board.Options[static_cast<size_t>(Index)]);
			const bool bWire = !Board.Ends.empty();
			const TSharedRef<STownOption> Fresh = SNew(STownOption).Label(bWire ? (Town::IsCrimeTask(Game.Task()) ? TEXT("Cut wire ") : TEXT("Wire ")) + Name : Name).KeyName(bWire ? FString() : FString::FromInt(Index + 1))
				.Center(bWire).Paper(bPaper).Size(bPaper ? 22 : 16).OnPick_Lambda([this, Index]() { Pick(Index); });
			if (!FirstChoice.IsValid()) { FirstChoice = Fresh->GetButton(); }
			if (bWire) { Row->AddSlot().AutoWidth().Padding(4.f, 0.f, 0.f, 0.f) [ Fresh ]; }
			else { List.AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f) [ Fresh ]; }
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
	FTownBenchState& State = Drawing->Now;
	State.Give = FMath::FInterpTo(State.Give, 0.f, InDeltaTime, 2.2f); // springs back
	State.Shake = FMath::FInterpTo(State.Shake, 0.f, InDeltaTime, 7.f);
	State.Glad = FMath::FInterpTo(State.Glad, 0.f, InDeltaTime, 3.f);
	State.Act = FMath::FInterpTo(State.Act, 0.f, InDeltaTime, 7.f);
	if (Game.Turn != SeenTurn && EndedAt == 0.0)
	{
		FlashUntil = InCurrentTime + 0.6;
		State.Give = Game.bGood ? 1.f : Game.Feel;
		(Game.bGood ? State.Glad : State.Shake) = 1.f;
		if (Game.bActive) { Fill(); }
		else { SeenTurn = Game.Turn; State.Game = Game.ToBrain(); }
	}
	if (Game.bActive)
	{
		Dial = FMath::Clamp(Dial + 0.22f * static_cast<float>(Turning) * InDeltaTime, 0.f, 1.f);
		State.Dial = Dial;
		State.Time = RoundTime();
	}
	if (ATownBench* Scene = Bench.Get())
	{
		Scene->Follow(State, InDeltaTime);
		FVector From, To;
		FVector2f A, B;
		if (bPaper && Scene->GetArea(From, To) && Drawing->Find(AllottedGeometry, From, A) && Drawing->Find(AllottedGeometry, To, B))
		{
			SheetAt = FVector2f(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y));
			SheetSize = FVector2f(FMath::Abs(A.X - B.X), FMath::Abs(A.Y - B.Y));
		}
	}
	if (!Game.bActive)
	{
		if (EndedAt == 0.0) { EndedAt = InCurrentTime; }
		if (InCurrentTime > EndedAt + 0.8) { Close(); }
		return;
	}
	// Nobody stopped it, so it runs over.
	if (Town::FactsOf(Game.Task()).Kind == Town::GameKind::Fill && Town::MeterAt(State.Game, RoundTime()) >= 1.f) { Act(); }
}

void STownPlay::Act()
{
	UTownPlayComponent* Now = Play();
	if (!Now || SeenTurn != Now->GetGame().Turn) { return; } // still waiting for the last one
	if (Board.Style == Town::GameStyle::Dial) { Drawing->Now.Act = 1.f; Now->Move(0, Dial); }
	if (Board.Style == Town::GameStyle::Meter) { Drawing->Now.Act = 1.f; Now->Move(0, RoundTime()); }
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
	static const FKey Digits[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	for (int32 Index = 0; Index < FMath::Min(static_cast<int32>(UE_ARRAY_COUNT(Digits)), static_cast<int32>(Board.Options.size())); ++Index)
	{
		if (Pressed == Digits[Index] && !bRemembering && !InKeyEvent.IsRepeat()) { Pick(Index); return FReply::Handled(); }
	}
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
		// The middle half of the screen is the whole dial.
		const double Wide = MyGeometry.GetLocalSize().X;
		if (Wide > 1.0) { Dial = static_cast<float>(FMath::Clamp(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()).X / Wide * 2.0 - 0.5, 0.0, 1.0)); }
	}
	return STownScreen::OnMouseMove(MyGeometry, MouseEvent);
}

FReply STownPlay::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	Act();
	return STownScreen::OnMouseButtonDown(MyGeometry, MouseEvent);
}
