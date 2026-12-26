#pragma once
#include "Styling/SlateBrush.h"
#include "UI/TownStyle.h"

class ATownHud;

// The town from above. Drag to move, wheel to zoom, click to set a waypoint, right click to clear it.
class STownMap : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STownMap) {}
		SLATE_ARGUMENT(ATownHud*, Hud)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void LookAt(const FVector2D& Spot) { Center = Spot; } // a spot in the game world

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(400.0, 400.0); }

private:
	FVector2D ToScreen(const FVector2D& Spot, const FVector2D& Size) const;
	FVector2D ToTown(const FVector2D& Point, const FVector2D& Size) const;
	TWeakObjectPtr<ATownHud> Hud;
	FSlateBrush Big;
	FSlateBrush Small;
	FVector2D Center = FVector2D::ZeroVector; // game centimeters
	double Zoom = 0.0045;                     // screen units in a centimeter
	double Dragged = 0.0;
	bool bDown = false;
};
