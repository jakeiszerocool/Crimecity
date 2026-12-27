#pragma once
#include "UI/TownStyle.h"

// Small pills, filled up to a number. For values you can count, like strength 3 of 6.
class STownPips : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STownPips) : _Value(0), _Most(6) {}
		SLATE_ARGUMENT(int32, Value)
		SLATE_ARGUMENT(int32, Most)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs) { Value = InArgs._Value; Most = InArgs._Most; }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Most * 26.0, 8.0); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		for (int32 Index = 0; Index < Most; ++Index)
		{
			TownUi::PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2f(static_cast<float>(Index) * 26.f, 0.f), FVector2f(22.f, 8.f), FLinearColor::White, Index < Value ? TownUi::Plate(TownUi::White(), TownUi::White(), 4.f) : TownUi::Plate(TownUi::Edge(), TownUi::Edge(), 4.f));
		}
		return LayerId;
	}

private:
	int32 Value = 0;
	int32 Most = 6;
};
