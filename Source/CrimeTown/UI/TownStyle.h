#pragma once
#include "CoreMinimal.h"
#include "Core/TownTypes.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class SButton;
class STextBlock;

// The look of every screen. The town is the picture and the interface stays out of its way: no boxes, white words with a shadow under them,
// darker corners behind words, a solid white row for whatever is picked, and one accent, safety orange.
namespace TownUi
{
inline FLinearColor Hex(uint8 R, uint8 G, uint8 B, float Alpha = 1.f) { FLinearColor Out = FLinearColor::FromSRGBColor(FColor(R, G, B)); Out.A = Alpha; return Out; }
inline FLinearColor Faded(FLinearColor Color, float Alpha) { Color.A = Alpha; return Color; }
inline FLinearColor Ink(float Alpha = 1.f) { return Hex(14, 16, 18, Alpha); }
inline FLinearColor White(float Alpha = 1.f) { return Hex(245, 243, 238, Alpha); }
inline FLinearColor Dim() { return White(0.66f); }
inline FLinearColor Edge() { return White(0.22f); }          // the empty part of a bar, or a thin line
inline FLinearColor Accent() { return Hex(255, 122, 26); }   // where to go, and what to decide
inline FLinearColor Good() { return Hex(127, 208, 138); }
inline FLinearColor Warn() { return Hex(242, 193, 78); }
inline FLinearColor Bad() { return Hex(229, 72, 77); }       // hurting, or against the law
inline FLinearColor Rose() { return Hex(240, 140, 166); }
FLinearColor TierColor(Town::Rarity Tier);                   // gray, green, blue, gold

enum class EFace : uint8 { Regular, Bold, Black, Icon };
FSlateFontInfo Font(EFace Face, int32 Size); // Libre Franklin for reading, Big Shoulders for names and numbers, Phosphor for icons. From Content/UI/Fonts
float TextWidth(const FString& Text, const FSlateFontInfo& Face);

// Icons are letters of the Phosphor font.
namespace Icon
{
constexpr TCHAR House = 0xe2c2, Bed = 0xe0cc, Briefcase = 0xe0ee, Store = 0xe470, Cap = 0xe62c, Plant = 0xebae, Barbell = 0xe0b6, SignOut = 0xe42a, Pin = 0xe316,
	Food = 0xe262, Users = 0xe4d6, Smile = 0xe436, Shower = 0xe776, Bolt = 0xe2de, Cold = 0xe5c8, Heartbeat = 0xe2ac, FirstAid = 0xe56e, Warning = 0xe4e0,
	Chat = 0xe168, Star = 0xe46a, Handshake = 0xe582, Heart = 0xe2a8, Shield = 0xe40a, Fist = 0xe57a, Ghost = 0xe62a, Door = 0xe61c, Sneaker = 0xed60, EyeOff = 0xe224,
	Backpack = 0xe922, Ear = 0xe70c, Leader = 0xe68e, Wind = 0xe5d2, Runner = 0xe730, Hammer = 0xe80e, Seal = 0xe606, Trend = 0xe4ae, Piggy = 0xea04, Book = 0xe0e6,
	Coins = 0xe78e, Lock = 0xe2fe, Police = 0xec4a, Crown = 0xe614, News = 0xe344, Bell = 0xe0ce, Check = 0xe182, Cross = 0xe4f6, Skull = 0xe916, Siren = 0xe9b8,
	Bandaids = 0xe0b2, Moon = 0xe58e, Brain = 0xe74e, Taxi = 0xe902, Eye = 0xe220, Sad = 0xe43e;
}

const FSlateBrush* Fill();                   // plain white, to be tinted
const FSlateBrush* Plate(const FLinearColor& Color, const FLinearColor& Outline, float Radius = 7.f, float Width = 0.f);
const FButtonStyle* Bare();                  // a button that draws nothing itself

TSharedRef<STextBlock> Label(const TAttribute<FText>& Text, int32 Size, const TAttribute<FSlateColor>& Color, EFace Face = EFace::Regular);
TSharedRef<STextBlock> Label(const FString& Text, int32 Size, const FLinearColor& Color, EFace Face = EFace::Regular);
TSharedRef<STextBlock> Words(const FString& Text, int32 Size, const FLinearColor& Color, EFace Face = EFace::Regular); // wraps
TSharedRef<STextBlock> Glyph(TCHAR Icon, int32 Size, const TAttribute<FSlateColor>& Color);
TSharedRef<SWidget> Key(const FString& Name);                         // a key cap
TSharedRef<SWidget> Hint(const FString& Verb, const FString& Name);   // what a key does, then the key

void PaintBox(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& At, const FVector2f& Size, const FLinearColor& Color, const FSlateBrush* Brush = nullptr);
void PaintText(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& At, const FString& Text, const FSlateFontInfo& Face, const FLinearColor& Color); // with a shadow, on this layer and the next
void PaintIcon(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& Middle, TCHAR Icon, int32 Size, const FLinearColor& Color);
void PaintLines(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const TArray<FVector2f>& Points, const FLinearColor& Color, float Width);
void PaintArc(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& Center, float Radius, float From, float To, const FLinearColor& Color, float Width); // degrees, clockwise from the top
void PaintFade(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& At, const FVector2f& Size, const FLinearColor& First, const FLinearColor& Last, bool bAcross); // left to right, or top to bottom

FString ThingName(int32 Thing);     // "Gold watch"
FString ClockText(int32 TownHour); // "8:00 am"
FString DayText(int32 TownHour);   // "Tuesday, day 14"
}

// A soft dark edge, so words can be read over anything. Each side is how much of the screen it reaches across, 0 for none.
class STownScrim : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STownScrim) : _Left(0.f), _Right(0.f), _Top(0.f), _Bottom(0.f), _Dark(0.8f) {}
		SLATE_ARGUMENT(float, Left)
		SLATE_ARGUMENT(float, Right)
		SLATE_ARGUMENT(float, Top)
		SLATE_ARGUMENT(float, Bottom)
		SLATE_ARGUMENT(float, Dark)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	float Left = 0.f, Right = 0.f, Top = 0.f, Bottom = 0.f, Dark = 0.8f;
};

// A bar that fills up to its value when it first shows, and glides when the value changes. With FromMiddle, values run -1 to 1.
class STownBar : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STownBar) : _Value(0.f), _Color(TownUi::White()), _Width(200.f), _Height(5.f), _FromMiddle(false) {}
		SLATE_ATTRIBUTE(float, Value)
		SLATE_ATTRIBUTE(FLinearColor, Color)
		SLATE_ARGUMENT(float, Width)
		SLATE_ARGUMENT(float, Height)
		SLATE_ARGUMENT(bool, FromMiddle)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Wide, Tall); }

private:
	TAttribute<float> Value;
	TAttribute<FLinearColor> Color;
	float Wide = 200.f;
	float Tall = 5.f;
	float Shown = 0.f;
	bool bFromMiddle = false;
};

// One line you can pick with the mouse, or with the arrow keys and Enter. It turns solid white when you're on it.
class STownOption : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STownOption) : _Glyph(0), _Crime(false), _Lit(false), _Center(false), _Paper(false), _Size(16) {}
		SLATE_ARGUMENT(FString, Label)
		SLATE_ARGUMENT(FString, Note)     // small text under the label
		SLATE_ARGUMENT(FString, Aside)    // small text at the far end
		SLATE_ARGUMENT(FString, KeyName)  // a key that picks it too
		SLATE_ARGUMENT(TCHAR, Glyph)      // one of TownUi::Icon
		SLATE_ARGUMENT(bool, Crime)
		SLATE_ATTRIBUTE(bool, Lit)        // stays marked, for the one in use
		SLATE_ARGUMENT(bool, Center)
		SLATE_ARGUMENT(bool, Paper)       // written in ink, on something light
		SLATE_ARGUMENT(int32, Size)
		SLATE_EVENT(FSimpleDelegate, OnPick)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	TSharedPtr<SButton> GetButton() const { return Button; }

private:
	bool IsHot() const;
	TSharedPtr<SButton> Button;
	TAttribute<bool> Lit;
	FSimpleDelegate OnPick;
};
