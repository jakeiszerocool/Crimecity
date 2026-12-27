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
#include "Styling/SlateTypes.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace TownUi
{
FSlateFontInfo Font(EFace Face, int32 Size)
{
	const auto Load = [](const TCHAR* File) -> TSharedPtr<const FCompositeFont>
	{
		return MakeShared<FStandaloneCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("UI/Fonts") / File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	};
	static const TSharedPtr<const FCompositeFont> Faces[] = {Load(TEXT("Overpass-Regular.ttf")), Load(TEXT("Overpass-Bold.ttf")), Load(TEXT("Overpass-Black.ttf"))};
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

TSharedRef<STextBlock> Label(const TAttribute<FText>& Text, int32 Size, const TAttribute<FSlateColor>& Color, EFace Face)
{
	return SNew(STextBlock).Text(Text).Font(Font(Face, Size)).ColorAndOpacity(Color).AutoWrapText(false);
}

TSharedRef<STextBlock> Label(const FString& Text, int32 Size, const FLinearColor& Color, EFace Face)
{
	return SNew(STextBlock).Text(FText::FromString(Text)).Font(Font(Face, Size)).ColorAndOpacity(FSlateColor(Color));
}

TSharedRef<SWidget> Key(const FString& Name)
{
	return SNew(SBorder)
		.BorderImage(Plate(White(), Ink(), 4.f, 0.f))
		.Padding(FMargin(8.f, 4.f, 8.f, 1.f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			Label(Name, 13, Ink(), EFace::Black)
		];
}

void PaintBox(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& At, const FVector2f& Size, const FLinearColor& Color, const FSlateBrush* Brush)
{
	const FSlateBrush* Look = Brush ? Brush : Fill();
	// A widget would mix in the brush's own color. Drawing by hand has to do it here, or plates come out white.
	FSlateDrawElement::MakeBox(Out, Layer, Where.ToPaintGeometry(Size, FSlateLayoutTransform(At)), Look, ESlateDrawEffect::None, Color * Look->GetTint(FWidgetStyle()));
}

void PaintText(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Where, const FVector2f& At, const FString& Text, const FSlateFontInfo& Face, const FLinearColor& Color)
{
	FSlateDrawElement::MakeText(Out, Layer, Where.ToPaintGeometry(FVector2f(400.f, 40.f), FSlateLayoutTransform(At)), Text, Face, ESlateDrawEffect::None, Color);
}

FText HourText(int32 TownHour)
{
	const int32 Hour = TownHour % 24;
	return FText::FromString(FString::Printf(TEXT("%s, day %d, %d:00 %s"), *ToUnreal(Town::DayName(TownHour)).Left(3), TownHour / 24 + 1, Hour % 12 == 0 ? 12 : Hour % 12, Hour < 12 ? TEXT("AM") : TEXT("PM")));
}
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
	TownUi::PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2f(0.f, 0.f), Size, TownUi::Edge());
	const float Middle = bFromMiddle ? Size.X * 0.5f : 0.f;
	const float Length = Shown * (bFromMiddle ? Size.X * 0.5f : Size.X);
	if (FMath::Abs(Length) > 0.5f) { TownUi::PaintBox(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(Middle + FMath::Min(Length, 0.f), 0.f), FVector2f(FMath::Abs(Length), Size.Y), Color.Get()); }
	if (bFromMiddle) { TownUi::PaintBox(OutDrawElements, LayerId + 2, AllottedGeometry, FVector2f(Middle - 1.f, -2.f), FVector2f(2.f, Size.Y + 4.f), TownUi::White()); }
	return LayerId + 2;
}

bool STownOption::IsHot() const { return Button.IsValid() && (Button->IsHovered() || Button->HasKeyboardFocus()); }

void STownOption::Construct(const FArguments& InArgs)
{
	static const FButtonStyle Bare = FButtonStyle().SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource()).SetDisabled(FSlateNoResource())
		.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
	Lit = InArgs._Lit;
	OnPick = InArgs._OnPick;
	const FLinearColor Quiet = InArgs._Crime ? TownUi::Red() : TownUi::White();
	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	Lines->AddSlot().AutoHeight().HAlign(InArgs._Center ? HAlign_Center : HAlign_Fill) // the whole width, or the last word can wrap for want of a pixel
	[
		SNew(STextBlock)
		.Text(FText::FromString(InArgs._Label))
		.Font(TownUi::Font(TownUi::EFace::Bold, InArgs._Size))
		.AutoWrapText(!InArgs._Center)
		.ColorAndOpacity_Lambda([this, Quiet]() { return FSlateColor(IsHot() || Lit.Get() ? TownUi::White() : Quiet); })
	];
	if (!InArgs._Note.IsEmpty())
	{
		Lines->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(FText::FromString(InArgs._Note)).Font(TownUi::Font(TownUi::EFace::Regular, 12)).AutoWrapText(true).ColorAndOpacity(FSlateColor(TownUi::Dim()))
		];
	}
	const bool bCrime = InArgs._Crime;
	ChildSlot
	[
		SAssignNew(Button, SButton)
		.ButtonStyle(&Bare)
		.ContentPadding(FMargin(0.f))
		.OnClicked_Lambda([this]() { const FSimpleDelegate Picked = OnPick; Picked.ExecuteIfBound(); return FReply::Handled(); })
		[
			SNew(SBorder)
			.BorderImage_Lambda([this, bCrime]()
			{
				if (IsHot()) { return bCrime ? TownUi::Plate(TownUi::Hex(134, 40, 32), TownUi::White(), 5.f, 1.5f) : TownUi::Plate(TownUi::Sign(), TownUi::White(), 5.f, 1.5f); }
				return Lit.Get() ? TownUi::Plate(TownUi::Sign(), TownUi::Sign(), 5.f, 1.5f) : TownUi::Plate(TownUi::Hex(24, 36, 31, 0.85f), TownUi::Edge(), 5.f, 1.f);
			})
			.Padding(FMargin(14.f, 10.f, 14.f, 7.f))
			[
				Lines
			]
		]
	];
}
