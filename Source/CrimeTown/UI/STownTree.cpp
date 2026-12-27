#include "UI/STownTree.h"
#include "CrimeTown.h"
#include "Player/TownPlayer.h"
#include "Rendering/DrawElements.h"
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
constexpr double TreeWide = 280.0, TreeTall = 440.0, NodeSize = 84.0;
// The middle of each circle, for the four perks of a skill. The first is at the bottom, so a skill grows upward.
const FVector2D NodeSpots[Town::PerksPerSkill] = {FVector2D(140.0, 350.0), FVector2D(68.0, 200.0), FVector2D(212.0, 200.0), FVector2D(140.0, 50.0)};
const TCHAR PerkIcons[] = {Icon::Fist, Icon::Shield, Icon::Skull, Icon::Door, Icon::Sneaker, Icon::EyeOff, Icon::Backpack, Icon::Ghost, Icon::Ear, Icon::Heart, Icon::Leader, Icon::Handshake,
	Icon::Wind, Icon::Food, Icon::Moon, Icon::Runner, Icon::Seal, Icon::Trend, Icon::Piggy, Icon::Book, Icon::Coins, Icon::Lock, Icon::Police, Icon::Crown};
static_assert(UE_ARRAY_COUNT(PerkIcons) == static_cast<int32>(Town::Skill::Count) * Town::PerksPerSkill, "one icon for every perk");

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
			PaintLines(OutDrawElements, LayerId, AllottedGeometry, Points, bBoth ? White() : Edge(), bBoth ? 4.f : 2.f);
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
		+ SVerticalBox::Slot().AutoHeight().Padding(-24.f, 0.f) [ Branches ]
		+ SVerticalBox::Slot().FillHeight(1.f).VAlign(VAlign_Bottom).Padding(0.f, 18.f, 0.f, 0.f) [ Details(Who) ]);
}

TSharedRef<SWidget> STownTree::Branch(const Town::Player& Who, Town::Skill Of)
{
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
		// White is yours, an orange ring can be learned now, and gray has to wait.
		const FSlateBrush* Face = Plate(bLearned ? White() : bOpen && bPicked ? Accent() : Ink(0.55f), bPicked ? White() : bLearned ? White() : bOpen ? Accent() : Edge(), static_cast<float>(NodeSize) * 0.5f, bPicked ? 5.f : 3.f);
		const FLinearColor Tint = bLearned || (bOpen && bPicked) ? Ink() : bOpen ? Accent() : White(0.5f);
		Nodes->AddSlot().Position(NodeSpots[Step] - FVector2D(NodeSize * 0.5, NodeSize * 0.5)).Size(FVector2D(NodeSize, NodeSize))
		[
			SNew(SButton).ButtonStyle(Bare()).ContentPadding(FMargin(0.f)).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
			.OnClicked_Lambda([this, Which]() { Pick(Which); return FReply::Handled(); })
			[
				SNew(SOverlay)
				+ SOverlay::Slot() [ SNew(SBorder).BorderImage(Face) ]
				// Yours is white already, so the one you're looking at gets a second ring.
				+ SOverlay::Slot().Padding(6.f) [ SNew(SBorder).BorderImage(Plate(White(0.f), bPicked && bLearned ? Accent() : White(0.f), static_cast<float>(NodeSize) * 0.5f - 6.f, 4.f)) ]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center) [ Glyph(PerkIcons[Which], 30, FSlateColor(Tint)) ]
			]
		];
		const TSharedRef<STextBlock> Under = Words(FString(UTF8_TO_TCHAR(Facts.Name)), 14, bLearned || bOpen ? White() : White(0.6f), EFace::Bold);
		Under->SetJustification(ETextJustify::Center);
		Under->SetVisibility(EVisibility::HitTestInvisible);
		Nodes->AddSlot().Position(NodeSpots[Step] + FVector2D(-70.0, NodeSize * 0.5 + 6.0)).Size(FVector2D(140.0, 44.0)) [ Under ];
	}
	FString Name(UTF8_TO_TCHAR(Town::ToText(Of)));
	Name[0] = FChar::ToUpper(Name[0]);
	const float Progress = Town::ProgressOf(Who, Of);
	const int32 Level = Town::LevelOf(Who, Of);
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
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 6.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth() [ Label(Name, 26, White(), EFace::Black) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(10.f, 0.f, 0.f, 0.f) [ Label(FString::FromInt(Level), 26, Accent(), EFace::Black) ]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center) [ SNew(STownBar).Width(200.f).Value(Progress) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 7.f, 0.f, 0.f)
			[
				Label(Level >= Town::MaxLevel ? FString(TEXT("Mastered")) : FString::Printf(TEXT("%d%% to level %d"), static_cast<int32>(Progress * 100.f), Level + 1), 13, White(0.75f))
			]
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
	static const TCHAR* const Ways[] = {TEXT("Fighting grows with fights and working out."), TEXT("Sneaking grows with break-ins, casing houses and not being seen."), TEXT("Charisma grows with good talks, kindness, dates and family."),
		TEXT("Endurance grows with running and working out."), TEXT("Work grows with shifts at a job."), TEXT("Streetwise grows with deals, threats and jobs for townspeople.")};
	static_assert(UE_ARRAY_COUNT(Ways) == static_cast<int32>(Town::Skill::Count), "one line for every skill");
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Bottom)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight() [ Label(NameOf(Which), 40, White(), EFace::Black) ]
			+ SVerticalBox::Slot().AutoHeight() [ Label(FString(UTF8_TO_TCHAR(Facts.Text)), 18, White()) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f) [ Label(Needs, 15, State == Town::PerkState::Learned ? Good() : State == Town::PerkState::Open ? Accent() : White(0.75f), EFace::Bold) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f) [ Label(FString(Ways[static_cast<int32>(Facts.Of)]), 15, White(0.75f)) ]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				Label(Points == 1 ? FString(TEXT("1 point to spend")) : FString::Printf(TEXT("%d points to spend"), Points), 26, Points > 0 ? Accent() : White(0.6f), EFace::Black)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 10.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(190.f).Visibility(State == Town::PerkState::Open ? EVisibility::Visible : EVisibility::Hidden)
				[
					SNew(STownOption).Label(TEXT("Learn it")).Size(20).Center(true).Lit(true).OnPick_Lambda([this, Which]() { if (ATownPlayer* Mine = Hud.IsValid() ? Hud->GetTownPlayer() : nullptr) { Mine->LearnPerk(Which); } })
				]
			]
		];
}
