#pragma once
#include "Core/TownTypes.h"
#include "UI/TownStyle.h"

struct FTownSheet;

DECLARE_DELEGATE_OneParam(FOnPartPicked, int32);

// A drawing of your body, seen from the front as in a mirror. Click a part to read about it.
class STownBody : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STownBody) : _Picked(0) {}
		SLATE_ARGUMENT(int32, Picked)
		SLATE_ARGUMENT(const FTownSheet*, Sheet) // copied, not kept
		SLATE_EVENT(FOnPartPicked, OnPick)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(300.0, 590.0); }
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;

	static FLinearColor StageColor(int32 Stage);

private:
	static int32 PartUnder(const FVector2f& At);
	int32 Stages[Town::PartCount] = {};
	int32 Bones[Town::PartCount] = {};
	int32 Marks[Town::PartCount] = {};
	int32 Picked = 0;
	int32 Hovered = INDEX_NONE;
	FOnPartPicked OnPick;
};
