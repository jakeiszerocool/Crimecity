#include "UI/TownStyle.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Core/TownRoutine.h"
#include "CrimeTown.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace TownUi
{
FLinearColor TierColor(Town::Rarity Tier)
{
	switch (Tier)
	{
	case Town::Rarity::Uncommon: return Hex(95, 191, 119);
	case Town::Rarity::Rare: return Hex(76, 155, 232);
	case Town::Rarity::VeryRare: return Hex(242, 182, 50);
	default: return Hex(154, 160, 166);
	}
}

FSlateFontInfo Font(EFace Face, int32 Size)
{
	const auto Load = [](const TCHAR* File) -> TSharedPtr<const FCompositeFont>
	{
		return MakeShared<FStandaloneCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("UI/Fonts") / File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	};
	static const TSharedPtr<const FCompositeFont> Faces[] = {Load(TEXT("LibreFranklin-Medium.ttf")), Load(TEXT("LibreFranklin-Bold.ttf")), Load(TEXT("BigShoulders-ExtraBold.ttf")), Load(TEXT("Phosphor-Fill.ttf"))};
	return FSlateFontInfo(Faces[static_cast<int32>(Face)], static_cast<float>(Size));
}

float TextWidth(const FString& Text, const FSlateFontInfo& Face)
{
	return static_cast<float>(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Face).X);
}

const FSlateBrush* Fill()
{
	static const FSlateColorBrush Brush(FLinearColor::White);
	return &Brush;
}

const FSlateBrush* Plate(const FLinearColor& Color, const FLinearColor& Outline, float Radius, float Width)
{
	struct FMade
	{
		FLinearColor Color, Outline;
		float Radius, Width;
		TUniquePtr<FSlateRoundedBoxBrush> Brush;
	};
	static TArray<FMade> Made; // a handful of looks, kept for good because widgets point at them
	for (const FMade& Old : Made) { if (Old.Color == Color && Old.Outline == Outline && Old.Radius == Radius && Old.Width == Width) { return Old.Brush.Get(); } }
	FMade& Fresh = Made.AddDefaulted_GetRef();
	Fresh.Color = Color;
	Fresh.Outline = Outline;
	Fresh.Radius = Radius;
	Fresh.Width = Width;
	Fresh.Brush = MakeUnique<FSlateRoundedBoxBrush>(Color, Radius, Outline, Width);
	return Fresh.Brush.Get();
}

const FButtonStyle* Bare()
{
	static const FButtonStyle Style = FButtonStyle().SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource()).SetDisabled(FSlateNoResource())
		.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
	return &Style;
}

namespace
{
// Dark words need no shadow, and it would only smear them.
FLinearColor ShadowFor(const FLinearColor& Color) { return Color.GetLuminance() > 0.12f ? Ink(0.7f) : FLinearColor::Transparent; }
}

TSharedRef<STextBlock> Label(const TAttribute<FText>& Text, int32 Size, const TAttribute<FSlateColor>& Color, EFace Face)
{
	return SNew(STextBlock).Text(Text).Font(Font(Face, Size)).ColorAndOpacity(Color).ShadowOffset(FVector2D(0.0, 1.5))
		.ShadowColorAndOpacity_Lambda([Color]() { return ShadowFor(Color.Get().GetSpecifiedColor()); });
}

TSharedRef<STextBlock> Label(const FString& Text, int32 Size, const FLinearColor& Color, EFace Face)
{
	return SNew(STextBlock).Text(FText::FromString(Text)).Font(Font(Face, Size)).ColorAndOpacity(FSlateColor(Color)).ShadowOffset(FVector2D(0.0, 1.5)).ShadowColorAndOpacity(ShadowFor(Color));
}

TSharedRef<STextBlock> Words(const FString& Text, int32 Size, const FLinearColor& Color, EFace Face)
{
	const TSharedRef<STextBlock> Out = Label(Text, Size, Color, Face);
	Out->SetAutoWrapText(true);
	return Out;
}

TSharedRef<STextBlock> Glyph(TCHAR Icon, int32 Size, const TAttribute<FSlateColor>& Color) { return Label(FText::FromString(FString::Chr(Icon)), Size, Color, EFace::Icon); }

TSharedRef<SWidget> Key(const FString& Name)
{
	return SNew(SBox).MinDesiredWidth(32.f).HeightOverride(32.f)
		[
			SNew(SBorder).BorderImage(Plate(White(), White(), 5.f)).Padding(FMargin(9.f, 0.f)).HAlign(HAlign_Center).VAlign(VAlign_Center) [ Label(Name, 13, Ink(), EFace::Bold) ]
		];
}

TSharedRef<SWidget> Hint(const FString& Verb, const FString& Name)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f) [ Label(Verb, 15, White(), EFace::Bold) ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ Key(Name) ];
}

void PaintBox(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& At, const FVector2f& Size, const FLinearColor& Color, const FSlateBrush* Brush)
{
	const FSlateBrush* Look = Brush ? Brush : Fill();
	// A widget would mix in the brush's own color. Drawing by hand has to do it here, or plates come out white.
	FSlateDrawElement::MakeBox(Out, Layer, Where.ToPaintGeometry(Size, FSlateLayoutTransform(At)), Look, ESlateDrawEffect::None, Color * Look->GetTint(FWidgetStyle()));
}

void PaintText(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& At, const FString& Text, const FSlateFontInfo& Face, const FLinearColor& Color)
{
	const FLinearColor Under = ShadowFor(Color);
	if (Under.A > 0.f) { FSlateDrawElement::MakeText(Out, Layer, Where.ToPaintGeometry(FVector2f(600.f, 60.f), FSlateLayoutTransform(At + FVector2f(0.f, 1.5f))), Text, Face, ESlateDrawEffect::None, Faded(Under, Under.A * Color.A)); }
	FSlateDrawElement::MakeText(Out, Layer + 1, Where.ToPaintGeometry(FVector2f(600.f, 60.f), FSlateLayoutTransform(At)), Text, Face, ESlateDrawEffect::None, Color);
}

void PaintIcon(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& Middle, TCHAR Icon, int32 Size, const FLinearColor& Color)
{
	const FString Text = FString::Chr(Icon);
	const FSlateFontInfo Face = Font(EFace::Icon, Size);
	const FVector2f Room(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Face));
	FSlateDrawElement::MakeText(Out, Layer, Where.ToPaintGeometry(Room, FSlateLayoutTransform(Middle - Room * 0.5f)), Text, Face, ESlateDrawEffect::None, Color);
}

void PaintLines(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const TArray<FVector2f>& Points, const FLinearColor& Color, float Width)
{
	FSlateDrawElement::MakeLines(Out, Layer, Where.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Width);
}

void PaintArc(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& Center, float Radius, float From, float To, const FLinearColor& Color, float Width)
{
	TArray<FVector2f> Points;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(FMath::Abs(To - From) / 6.f), 2, 60);
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		const float Angle = FMath::DegreesToRadians(FMath::Lerp(From, To, static_cast<float>(Step) / static_cast<float>(Steps)));
		Points.Add(Center + FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius);
	}
	PaintLines(Out, Layer, Where, Points, Color, Width);
}

void PaintFade(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& At, const FVector2f& Size, const FLinearColor& First, const FLinearColor& Last, bool bAcross)
{
	TArray<FSlateGradientStop> Stops;
	Stops.Add(FSlateGradientStop(FVector2f(0.f, 0.f), First));
	Stops.Add(FSlateGradientStop(Size, Last));
	// The name is for the lines of equal color, not for the way the color changes.
	FSlateDrawElement::MakeGradient(Out, Layer, Where.ToPaintGeometry(Size, FSlateLayoutTransform(At)), Stops, bAcross ? Orient_Vertical : Orient_Horizontal, ESlateDrawEffect::None);
}

FString ThingName(int32 Thing)
{
	FString Out(UTF8_TO_TCHAR(Town::Things()[static_cast<size_t>(Thing)].Name));
	if (!Out.RemoveFromStart(TEXT("a "))) { Out.RemoveFromStart(TEXT("an ")); }
	Out[0] = FChar::ToUpper(Out[0]);
	return Out;
}

FString ClockText(int32 TownHour)
{
	const int32 Hour = TownHour % 24;
	return FString::Printf(TEXT("%d:00 %s"), Hour % 12 == 0 ? 12 : Hour % 12, Hour < 12 ? TEXT("am") : TEXT("pm"));
}

FString DayText(int32 TownHour) { return FString::Printf(TEXT("%s, day %d"), *ToUnreal(Town::DayName(TownHour)), TownHour / 24 + 1); }
}

void STownScrim::Construct(const FArguments& InArgs)
{
	Left = InArgs._Left;
	Right = InArgs._Right;
	Top = InArgs._Top;
	Bottom = InArgs._Bottom;
	Dark = InArgs._Dark;
	SetVisibility(EVisibility::HitTestInvisible);
}

int32 STownScrim::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const FLinearColor Full = TownUi::Ink(Dark), None = TownUi::Ink(0.f);
	if (Left > 0.f) { TownUi::PaintFade(OutDrawElements, LayerId, AllottedGeometry, FVector2f(0.f, 0.f), FVector2f(Size.X * Left, Size.Y), Full, None, true); }
	if (Right > 0.f) { TownUi::PaintFade(OutDrawElements, LayerId, AllottedGeometry, FVector2f(Size.X * (1.f - Right), 0.f), FVector2f(Size.X * Right, Size.Y), None, Full, true); }
	if (Top > 0.f) { TownUi::PaintFade(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(0.f, 0.f), FVector2f(Size.X, Size.Y * Top), Full, None, false); }
	if (Bottom > 0.f) { TownUi::PaintFade(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(0.f, Size.Y * (1.f - Bottom)), FVector2f(Size.X, Size.Y * Bottom), None, Full, false); }
	return LayerId + 1;
}

void STownBar::Construct(const FArguments& InArgs)
{
	Value = InArgs._Value;
	Color = InArgs._Color;
	Wide = InArgs._Width;
	Tall = InArgs._Height;
	bFromMiddle = InArgs._FromMiddle;
	SetCanTick(true);
	ForceVolatile(true);
}

void STownBar::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SLeafWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	Shown = FMath::FInterpTo(Shown, FMath::Clamp(Value.Get(), bFromMiddle ? -1.f : 0.f, 1.f), InDeltaTime, 6.f);
}

int32 STownBar::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float Round = Size.Y * 0.5f;
	const FSlateBrush* Pill = TownUi::Plate(FLinearColor::White, FLinearColor::White, Round);
	TownUi::PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2f(0.f, 0.f), Size, TownUi::Edge(), Pill);
	const float Middle = bFromMiddle ? Size.X * 0.5f : 0.f;
	const float Length = Shown * (bFromMiddle ? Size.X * 0.5f : Size.X);
	if (FMath::Abs(Length) > 0.5f) { TownUi::PaintBox(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(Middle + FMath::Min(Length, 0.f), 0.f), FVector2f(FMath::Abs(Length), Size.Y), Color.Get(), Pill); }
	if (bFromMiddle) { TownUi::PaintBox(OutDrawElements, LayerId + 2, AllottedGeometry, FVector2f(Middle - 1.f, -3.f), FVector2f(2.f, Size.Y + 6.f), TownUi::White()); }
	return LayerId + 2;
}

bool STownOption::IsHot() const { return Button.IsValid() && (Button->IsHovered() || Button->HasKeyboardFocus()); }

void STownOption::Construct(const FArguments& InArgs)
{
	using namespace TownUi;
	Lit = InArgs._Lit;
	OnPick = InArgs._OnPick;
	const bool bCrime = InArgs._Crime, bPaper = InArgs._Paper;
	// White words on the town, dark words on the white row. On paper it is the other way around.
	const auto Tone = [this, bCrime, bPaper](float Alpha) -> TAttribute<FSlateColor>
	{
		return TAttribute<FSlateColor>::CreateLambda([this, bCrime, bPaper, Alpha]() { return FSlateColor((IsHot() && !bCrime) != bPaper ? Ink(Alpha) : White(IsHot() ? 1.f : Alpha)); });
	};
	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	const TSharedRef<STextBlock> Main = TownUi::Label(FText::FromString(InArgs._Label), InArgs._Size, Tone(0.94f), EFace::Bold);
	Main->SetAutoWrapText(!InArgs._Center);
	Lines->AddSlot().AutoHeight().HAlign(InArgs._Center ? HAlign_Center : HAlign_Fill) [ Main ]; // the whole width, or the last word can wrap for want of a pixel
	if (!InArgs._Note.IsEmpty())
	{
		const TSharedRef<STextBlock> Small = TownUi::Label(FText::FromString(InArgs._Note), 13, Tone(0.68f));
		Small->SetAutoWrapText(true);
		Lines->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f) [ Small ];
	}
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	if (!InArgs._KeyName.IsEmpty()) { Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 14.f, 0.f) [ TownUi::Label(FText::FromString(InArgs._KeyName), 15, Tone(0.55f), EFace::Bold) ]; }
	if (InArgs._Glyph != 0 || bCrime)
	{
		const TCHAR Mark = InArgs._Glyph != 0 ? InArgs._Glyph : Icon::Warning;
		const TAttribute<FSlateColor> Color = bCrime ? TAttribute<FSlateColor>::CreateLambda([this]() { return FSlateColor(IsHot() ? White() : Bad()); }) : Tone(0.9f);
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f) [ Glyph(Mark, InArgs._Size + 2, Color) ];
	}
	Row->AddSlot().FillWidth(1.f).VAlign(VAlign_Center) [ Lines ];
	if (!InArgs._Aside.IsEmpty()) { Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 0.f, 0.f) [ TownUi::Label(FText::FromString(InArgs._Aside), 13, Tone(0.7f)) ]; }
	ChildSlot
	[
		SAssignNew(Button, SButton)
		.ButtonStyle(Bare())
		.ContentPadding(FMargin(0.f))
		.OnClicked_Lambda([this]() { const FSimpleDelegate Chosen = OnPick; Chosen.ExecuteIfBound(); return FReply::Handled(); })
		[
			SNew(SBorder)
			.BorderImage_Lambda([this, bCrime, bPaper]()
			{
				if (IsHot()) { return bCrime ? Plate(Hex(176, 38, 42), White(), 7.f) : bPaper ? Plate(Ink(), Ink(), 5.f) : Plate(White(), White(), 7.f); }
				return Lit.Get() ? Plate(bPaper ? Ink(0.08f) : White(0.16f), White(), 7.f) : Plate(White(0.f), White(0.f), 7.f);
			})
			.Padding(FMargin(16.f, 9.f, 16.f, 9.f))
			[
				Row
			]
		]
	];
}
