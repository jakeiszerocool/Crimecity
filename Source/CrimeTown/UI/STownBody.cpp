#include "UI/STownBody.h"
#include "Input/Events.h"
#include "Player/TownSheet.h"
#include "Rendering/DrawElements.h"

using namespace TownUi;

namespace
{
struct FPartBox { float X, Y, Wide, Tall, Round; };
// In the order of Town::BodyPart. Your left is on the left.
const FPartBox PartBoxes[] = {{115.f, 4.f, 70.f, 86.f, 32.f}, {133.f, 92.f, 34.f, 24.f, 6.f}, {92.f, 118.f, 116.f, 122.f, 20.f}, {98.f, 244.f, 104.f, 96.f, 16.f},
	{50.f, 124.f, 36.f, 168.f, 16.f}, {214.f, 124.f, 36.f, 168.f, 16.f}, {46.f, 296.f, 40.f, 46.f, 14.f}, {214.f, 296.f, 40.f, 46.f, 14.f},
	{98.f, 344.f, 49.f, 194.f, 18.f}, {153.f, 344.f, 49.f, 194.f, 18.f}, {80.f, 542.f, 67.f, 36.f, 14.f}, {153.f, 542.f, 67.f, 36.f, 14.f}};
static_assert(UE_ARRAY_COUNT(PartBoxes) == Town::PartCount, "one box for every body part");
}

FLinearColor STownBody::StageColor(int32 Stage)
{
	return Stage <= 0 ? Hex(66, 92, 82) : Stage == 1 ? Hex(150, 140, 70) : Stage == 2 ? Yellow() : Stage == 3 ? Hex(232, 132, 48) : Red();
}

void STownBody::Construct(const FArguments& InArgs)
{
	Picked = InArgs._Picked;
	OnPick = InArgs._OnPick;
	if (!InArgs._Sheet) { return; }
	const FTownSheet& Sheet = *InArgs._Sheet;
	for (int32 Part = 0; Part < Town::PartCount; ++Part)
	{
		const int32 Bone = Part * FTownSheet::LayersPerPart + 2;
		Stages[Part] = Sheet.PartStages.IsValidIndex(Part) ? Sheet.PartStages[Part] : 0;
		Bones[Part] = Sheet.PartLayers.IsValidIndex(Bone) ? Sheet.PartLayers[Bone] : 0;
		Marks[Part] = Sheet.PartMarks.IsValidIndex(Part) ? Sheet.PartMarks[Part] : 0;
	}
}

int32 STownBody::PartUnder(const FVector2f& At)
{
	for (int32 Part = 0; Part < Town::PartCount; ++Part)
	{
		const FPartBox& Box = PartBoxes[Part];
		if (At.X >= Box.X && At.Y >= Box.Y && At.X <= Box.X + Box.Wide && At.Y <= Box.Y + Box.Tall) { return Part; }
	}
	return INDEX_NONE;
}

FReply STownBody::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	const int32 Part = PartUnder(FVector2f(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition())));
	if (Part == INDEX_NONE) { return FReply::Unhandled(); }
	const FOnPartPicked Chosen = OnPick; // the page this is on is about to be made again
	Chosen.ExecuteIfBound(Part);
	return FReply::Handled();
}

FReply STownBody::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	const int32 Part = PartUnder(FVector2f(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition())));
	if (Part != Hovered) { Hovered = Part; Invalidate(EInvalidateWidgetReason::Paint); }
	return FReply::Unhandled();
}

void STownBody::OnMouseLeave(const FPointerEvent& MouseEvent)
{
	SLeafWidget::OnMouseLeave(MouseEvent);
	Hovered = INDEX_NONE;
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 STownBody::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const auto DrawAt = [&](int32 Layer, float X, float Y, float Wide, float Tall, const FLinearColor& Color, const FSlateBrush* Brush = nullptr) { PaintBox(OutDrawElements, LayerId + Layer, AllottedGeometry, FVector2f(X, Y), FVector2f(Wide, Tall), Color, Brush); };
	for (int32 Part = 0; Part < Town::PartCount; ++Part)
	{
		const FPartBox& Box = PartBoxes[Part];
		const bool bLit = Part == Picked || Part == Hovered;
		DrawAt(0, Box.X, Box.Y, Box.Wide, Box.Tall, FLinearColor::White, Plate(StageColor(Stages[Part]), bLit ? White() : Ink(), Box.Round, Part == Picked ? 3.f : 1.5f));

		// The bone inside, whole or in two pieces that don't line up.
		const float Middle = Box.X + Box.Wide * 0.5f, Top = Box.Y + Box.Tall * 0.14f, Long = Box.Tall * 0.72f;
		const bool bBroken = Bones[Part] >= Town::Broken / 100, bCracked = Bones[Part] >= Town::Cracked / 100;
		const FLinearColor Bone = bCracked ? White() : White() * FLinearColor(1.f, 1.f, 1.f, 0.22f);
		if (Part >= static_cast<int32>(Town::BodyPart::LeftArm))
		{
			const float Slip = bBroken ? 5.f : 0.f, Gap = bCracked ? 3.f : 0.f;
			DrawAt(1, Middle - 3.f - Slip, Top, 6.f, Long * 0.5f - Gap, Bone);
			DrawAt(1, Middle - 3.f + Slip, Top + Long * 0.5f + Gap, 6.f, Long * 0.5f - Gap, Bone);
		}
		else if (Part == static_cast<int32>(Town::BodyPart::Chest))
		{
			for (int32 Rib = 0; Rib < 4; ++Rib)
			{
				const float Y = Box.Y + 24.f + 22.f * static_cast<float>(Rib), Drop = bBroken && Rib % 2 ? 6.f : 0.f;
				DrawAt(1, Box.X + 16.f, Y, 36.f, 5.f, Bone);
				DrawAt(1, Box.X + Box.Wide - 52.f, Y + Drop, 36.f, 5.f, Bone);
			}
		}
		else if (bCracked) { DrawAt(1, Box.X + 8.f, Box.Y + Box.Tall * 0.45f, Box.Wide - 16.f, 4.f, Bone); }

		if (Marks[Part] & FTownSheet::Held)
		{
			DrawAt(2, Box.X + 5.f, Top, 5.f, Long, Hex(206, 178, 130));
			DrawAt(2, Box.X + Box.Wide - 10.f, Top, 5.f, Long, Hex(206, 178, 130));
		}
		if (Marks[Part] & FTownSheet::Dressed) { DrawAt(3, Box.X, Box.Y + Box.Tall * 0.36f, Box.Wide, FMath::Min(22.f, Box.Tall * 0.36f), White()); }
		if (Marks[Part] & FTownSheet::Bleeds) { DrawAt(4, Middle - 7.f, Box.Y + Box.Tall * 0.56f, 14.f, 14.f, FLinearColor::White, Plate(Hex(176, 24, 24), White(), 7.f, 1.5f)); }
		if (Marks[Part] & FTownSheet::Lodged) { DrawAt(4, Middle + 9.f, Box.Y + Box.Tall * 0.3f, 10.f, 10.f, FLinearColor::White, Plate(Ink(), White(), 5.f, 1.5f)); }
	}
	const FSlateFontInfo Small = Font(EFace::Bold, 12);
	PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(4.f, 200.f), TEXT("Left"), Small, Dim());
	PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(260.f, 200.f), TEXT("Right"), Small, Dim());
	return LayerId + 5;
}
