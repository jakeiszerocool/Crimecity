#pragma once
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class SButton;
class STextBlock;

// The look of every screen: dark spruce, reflective white, and road-sign green for whatever is picked or filled.
namespace TownUi
{
inline FLinearColor Hex(uint8 R, uint8 G, uint8 B, float Alpha = 1.f) { FLinearColor Out = FLinearColor::FromSRGBColor(FColor(R, G, B)); Out.A = Alpha; return Out; }
inline FLinearColor Ink(float Alpha = 1.f) { return Hex(13, 21, 18, Alpha); }
inline FLinearColor Panel() { return Hex(24, 36, 31); }
inline FLinearColor Edge() { return Hex(58, 78, 69); }
inline FLinearColor White() { return Hex(241, 243, 234); }
inline FLinearColor Dim() { return Hex(160, 180, 170); }
inline FLinearColor Sign() { return Hex(29, 122, 84); }     // highway green
inline FLinearColor Bright() { return Hex(82, 196, 143); }
inline FLinearColor Yellow() { return Hex(244, 196, 48); }  // something to decide or go to
inline FLinearColor Red() { return Hex(226, 88, 70); }      // against the law, or hurting
inline FLinearColor Rose() { return Hex(226, 128, 150); }

enum class EFace : uint8 { Regular, Bold, Black };
FSlateFontInfo Font(EFace Face, int32 Size); // Overpass, from Content/UI/Fonts
float TextWidth(const FString& Text, const FSlateFontInfo& Face);

const FSlateBrush* Fill();                   // plain white, to be tinted
const FSlateBrush* Plate(const FLinearColor& Color, const FLinearColor& Outline, float Radius = 6.f, float Width = 1.f);

TSharedRef<STextBlock> Label(const TAttribute<FText>& Text, int32 Size, const TAttribute<FSlateColor>& Color, EFace Face = EFace::Regular);
TSharedRef<STextBlock> Label(const FString& Text, int32 Size, const FLinearColor& Color, EFace Face = EFace::Regular);
TSharedRef<SWidget> Key(const FString& Name); // a key cap

void PaintBox(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& At, const FVector2f& Size, const FLinearColor& Color, const FSlateBrush* Brush = nullptr);
void PaintText(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& At, const FString& Text, const FSlateFontInfo& Face, const FLinearColor& Color);

FText HourText(int32 TownHour); // "Wed, day 3, 8:00 AM"
}

// A bar that fills up to its value when it first shows, and glides when the value changes. With FromMiddle, values run -1 to 1.
class STownBar : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STownBar) : _Value(0.f), _Color(TownUi::Bright()), _Width(200.f), _Height(8.f), _FromMiddle(false) {}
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
	float Tall = 8.f;
	float Shown = 0.f;
	bool bFromMiddle = false;
};

// One line you can pick with the mouse, or with the arrow keys and Enter.
class STownOption : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STownOption) : _Crime(false), _Lit(false), _Center(false), _Size(15) {}
		SLATE_ARGUMENT(FString, Label)
		SLATE_ARGUMENT(FString, Note)     // small text under the label
		SLATE_ARGUMENT(bool, Crime)
		SLATE_ATTRIBUTE(bool, Lit)        // stays green, for the open tab
		SLATE_ARGUMENT(bool, Center)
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
