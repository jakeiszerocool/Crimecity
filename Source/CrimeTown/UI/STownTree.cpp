#include "UI/STownTree.h"
#include "Brushes/SlateNoResource.h"
#include "CrimeTown.h"
#include "Player/TownPlayer.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateTypes.h"
#include "UI/TownHud.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCanvas.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace TownUi;

namespace
{
constexpr double TreeWide = 262.0, TreeTall = 400.0, NodeSize = 58.0;
// The middle of each circle, for the four perks of a skill.
const FVector2D NodeSpots[Town::PerksPerSkill] = {FVector2D(131.0, 335.0), FVector2D(66.0, 195.0), FVector2D(196.0, 195.0), FVector2D(131.0, 50.0)};

// The lines between the circles. They light up where you've been.
class STreeLines : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STreeLines) {}
		SLATE_ARGUMENT(int32, LearnedBits)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs) { Bits = InArgs._LearnedBits; }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(TreeWide, TreeTall); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		static const int32 Links[][2] = {{0, 1}, {0, 2}, {1, 3}, {2, 3}};
		for (const auto& Link : Links)
		{
			const bool bBoth = ((Bits >> Link[0]) & 1) && ((Bits >> Link[1]) & 1);
			const TArray<FVector2f> Points = {FVector2f(NodeSpots[Link[0]]), FVector2f(NodeSpots[Link[1]])};
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, bBoth ? Bright() : Edge(), true, bBoth ? 4.f : 2.f);
		}
		return LayerId;
	}

private:
	int32 Bits = 0;
};
}

void STownTree::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	SetCanTick(true);
	ChildSlot [ SAssignNew(Holder, SBox) ];
	Fill();
}

void STownTree::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	const ATownPlayer* Mine = Hud.IsValid() ? Hud->GetTownPlayer() : nullptr;
	if (Mine && (bRefill || Mine->GetSheet().Version != SeenVersion)) { Fill(); }
}

void STownTree::Pick(int32 Which) { Picked = Which; bRefill = true; }

void STownTree::Fill()
{
	const ATownPlayer* Mine = Hud.IsValid() ? Hud->GetTownPlayer() : nullptr;
	if (!Mine) { return; }
	SeenVersion = Mine->GetSheet().Version;
	bRefill = false;
	const Town::Player Who = Mine->GetSheet().ToBrain();
	const TSharedRef<SHorizontalBox> Branches = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < static_cast<int32>(Town::Skill::Count); ++Index) { Branches->AddSlot().FillWidth(1.f).HAlign(HAlign_Center) [ Branch(Who, static_cast<Town::Skill>(Index)) ]; }
	Holder->SetContent(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight() [ Branches ]
		+ SVerticalBox::Slot().FillHeight(1.f).VAlign(VAlign_Bottom).Padding(0.f, 18.f, 0.f, 0.f) [ Details(Who) ]);
}

TSharedRef<SWidget> STownTree::Branch(const Town::Player& Who, Town::Skill Of)
{
	static const FButtonStyle Bare = FButtonStyle().SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource()).SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
	const int32 First = static_cast<int32>(Of) * Town::PerksPerSkill;
	int32 Bits = 0;
	for (int32 Step = 0; Step < Town::PerksPerSkill; ++Step) { if (Who.Perks.count(First + Step)) { Bits |= 1 << Step; } }
	const TSharedRef<SCanvas> Nodes = SNew(SCanvas);
	for (int32 Step = 0; Step < Town::PerksPerSkill; ++Step)
	{
		const int32 Which = First + Step;
		const Town::PerkFacts& Facts = Town::Perks()[static_cast<size_t>(Which)];
		const Town::PerkState State = Town::StateOf(Who, static_cast<Town::Perk>(Which));
		const bool bLearned = State == Town::PerkState::Learned, bOpen = State == Town::PerkState::Open, bPicked = Which == Picked;
		const FSlateBrush* Face = Plate(bLearned ? Sign() : Panel(), bPicked ? White() : bLearned ? Bright() : bOpen ? Yellow() : Edge(), static_cast<float>(NodeSize) * 0.5f, bPicked ? 4.f : bOpen ? 3.f : 2.f);
		Nodes->AddSlot().Position(NodeSpots[Step] - FVector2D(NodeSize * 0.5, NodeSize * 0.5)).Size(FVector2D(NodeSize, NodeSize))
		[
			SNew(SButton).ButtonStyle(&Bare).ContentPadding(FMargin(0.f)).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
			.OnClicked_Lambda([this, Which]() { Pick(Which); return FReply::Handled(); })
			[
				SNew(SBorder).BorderImage(Face).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(0.f, 5.f, 0.f, 0.f))
				[
					Label(FString::FromInt(Facts.Level), 17, bLearned ? White() : bOpen ? Yellow() : Dim(), EFace::Black)
				]
			]
		];
		Nodes->AddSlot().Position(NodeSpots[Step] + FVector2D(-64.0, NodeSize * 0.5 + 5.0)).Size(FVector2D(128.0, 40.0))
		[
			SNew(STextBlock).Text(FText::FromString(FString(UTF8_TO_TCHAR(Facts.Name)))).Font(Font(EFace::Bold, 12)).Justification(ETextJustify::Center).AutoWrapText(true)
			.ColorAndOpacity(FSlateColor(bLearned || bOpen ? White() : Dim())).Visibility(EVisibility::HitTestInvisible)
		];
	}
	FString Name(UTF8_TO_TCHAR(Town::ToText(Of)));
	Name[0] = FChar::ToUpper(Name[0]);
	const float Progress = Town::ProgressOf(Who, Of);
	return SNew(SBox).WidthOverride(static_cast<float>(TreeWide))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).HeightOverride(static_cast<float>(TreeTall))
				[
					SNew(SOverlay)
					+ SOverlay::Slot() [ SNew(STreeLines).LearnedBits(Bits) ]
					+ SOverlay::Slot() [ Nodes ]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 14.f, 0.f, 6.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom) [ Label(Name, 18, White(), EFace::Black) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(8.f, 0.f, 0.f, 0.f) [ Label(FString::Printf(TEXT("%d"), Town::LevelOf(Who, Of)), 18, Bright(), EFace::Black) ]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center) [ SNew(STownBar).Width(190.f).Height(7.f).Value(Progress) ]
		];
}

TSharedRef<SWidget> STownTree::Details(const Town::Player& Who)
{
	const Town::PerkFacts& Facts = Town::Perks()[static_cast<size_t>(Picked)];
	const Town::PerkState State = Town::StateOf(Who, static_cast<Town::Perk>(Picked));
	const int32 Points = Town::PerkPointsOf(Who), Step = Picked % Town::PerksPerSkill, First = Picked - Step;
	const FString Skill(UTF8_TO_TCHAR(Town::ToText(Facts.Of)));
	const auto NameOf = [](int32 Which) { return FString(UTF8_TO_TCHAR(Town::Perks()[static_cast<size_t>(Which)].Name)); };
	const bool bLevel = Town::LevelOf(Who, Facts.Of) >= Facts.Level;
	const FString Needs = State == Town::PerkState::Learned ? FString(TEXT("Learned"))
		: State == Town::PerkState::Open ? FString(TEXT("Ready to learn"))
		: !bLevel ? FString::Printf(TEXT("Needs %s level %d. You're at %d."), *Skill, Facts.Level, Town::LevelOf(Who, Facts.Of))
		: State == Town::PerkState::NeedsPoint ? FString(TEXT("Needs a point. Every two skill levels give you one."))
		: Facts.Row == 1 ? TEXT("Learn ") + NameOf(First) + TEXT(" first.") : TEXT("Learn ") + NameOf(First + 1) + TEXT(" or ") + NameOf(First + 2) + TEXT(" first.");
	const int32 Which = Picked;
	return SNew(SBorder).BorderImage(Plate(Panel(), Edge(), 6.f, 1.f)).Padding(FMargin(26.f, 20.f, 26.f, 16.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight() [ Label(NameOf(Which), 22, White(), EFace::Black) ]
				+ SVerticalBox::Slot().AutoHeight() [ Label(FString(UTF8_TO_TCHAR(Facts.Text)), 15, White()) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f) [ Label(Needs, 13, State == Town::PerkState::Learned ? Bright() : State == Town::PerkState::Open ? Yellow() : Dim()) ]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(20.f, 4.f, 24.f, 0.f)
			[
				Label(Points == 1 ? FString(TEXT("1 point to spend")) : FString::Printf(TEXT("%d points to spend"), Points), 16, Points > 0 ? Yellow() : Dim(), EFace::Bold)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(150.f).Visibility(State == Town::PerkState::Open ? EVisibility::Visible : EVisibility::Hidden)
				[
					SNew(STownOption).Label(TEXT("Learn it")).Center(true).Lit(true).OnPick_Lambda([this, Which]() { if (ATownPlayer* Mine = Hud.IsValid() ? Hud->GetTownPlayer() : nullptr) { Mine->LearnPerk(Which); } })
				]
			]
		];
}
