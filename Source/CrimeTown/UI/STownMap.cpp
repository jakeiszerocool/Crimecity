#include "UI/STownMap.h"
#include "Engine/Texture2D.h"
#include "Input/Events.h"
#include "Player/TownPlayer.h"
#include "Rendering/DrawElements.h"
#include "UI/TownHud.h"

using namespace TownUi;

namespace
{
constexpr double ClosestZoom = 0.02;
constexpr double FarthestZoom = 0.0014;
}

void STownMap::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	SetClipping(EWidgetClipping::ClipToBounds);
	ForceVolatile(true);
	if (InArgs._Hud)
	{
		Big.SetResourceObject(InArgs._Hud->GetMap(false));
		Small.SetResourceObject(InArgs._Hud->GetMap(true));
		const FVector Mine = ATownHud::MapSpotOf(InArgs._Hud->GetTownPlayer());
		Center = FVector2D(Mine.X, Mine.Y);
	}
	Big.DrawAs = Small.DrawAs = ESlateBrushDrawType::Image;
}

FVector2D STownMap::ToScreen(const FVector2D& Spot, const FVector2D& Size) const { return (Spot - Center) * Zoom + Size * 0.5; }
FVector2D STownMap::ToTown(const FVector2D& Point, const FVector2D& Size) const { return (Point - Size * 0.5) / Zoom + Center; }

int32 STownMap::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size(AllottedGeometry.GetLocalSize());
	PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2f(0.f, 0.f), FVector2f(Size), Hex(30, 34, 38));
	const FSlateBrush& Picture = Zoom < 0.0035 ? Small : Big; // the big one shimmers when it's shrunk a lot
	if (Picture.GetResourceObject()) { PaintBox(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(ToScreen(ATownHud::MapCorner(), Size)), FVector2f(ATownHud::MapSize() * Zoom), FLinearColor::White, &Picture); }
	const ATownHud* Mine = Hud.Get();
	if (!Mine) { return LayerId + 1; }

	// Names go right of their pin, or left, below or above it when another name is already there. In a crowd some wait for a closer zoom.
	TArray<FBox2f> Taken;
	const TArray<FTownPlace> Known = Mine->Places();
	for (const FTownPlace& Place : Known) { const FVector2f At(ToScreen(Place.At, Size)); Taken.Add(FBox2f(At - FVector2f(13.f, 13.f), At + FVector2f(13.f, 13.f))); }
	const auto Pin = [&](const FTownPlace& Place, const FLinearColor& Color, float Radius, int32 Layer, bool bNamed)
	{
		const FVector2f At(ToScreen(Place.At, Size));
		PaintBox(OutDrawElements, Layer, AllottedGeometry, At - FVector2f(Radius, Radius), FVector2f(Radius * 2.f, Radius * 2.f), FLinearColor::White, Plate(Color, Ink(), Radius, 2.f));
		PaintIcon(OutDrawElements, Layer + 1, AllottedGeometry, At, Place.Icon != 0 ? Place.Icon : Icon::Pin, FMath::RoundToInt(Radius * 0.8f), Ink());
		if (!bNamed) { return; }
		const FSlateFontInfo Face = Font(EFace::Bold, 13);
		const FVector2f Plaque(TextWidth(Place.Name, Face) + 14.f, 22.f);
		const FVector2f Spots[] = {{Radius + 5.f, -11.f}, {-Radius - 5.f - Plaque.X, -11.f}, {-Plaque.X * 0.5f, Radius + 4.f}, {-Plaque.X * 0.5f, -Radius - 26.f}};
		for (const FVector2f& Spot : Spots)
		{
			const FBox2f Room(At + Spot, At + Spot + Plaque);
			if (Taken.ContainsByPredicate([&Room](const FBox2f& Other) { return Other.Intersect(Room); })) { continue; }
			Taken.Add(Room);
			PaintText(OutDrawElements, Layer + 1, AllottedGeometry, Room.Min + FVector2f(7.f, 3.f), Place.Name, Face, White());
			break;
		}
	};
	for (const FTownPlace& Place : Known) { Pin(Place, Place.bYours ? Good() : White(), Place.bYours ? 17.f : 15.f, LayerId + 2, Zoom > 0.0035); }
	if (Mine->Waypoint.IsSet()) { Pin(Mine->Waypoint.GetValue(), Accent(), 18.f, LayerId + 4, false); }

	// You: an arrow that points where you face.
	const ATownPlayer* Self = Mine->GetTownPlayer();
	if (!Self) { return LayerId + 5; }
	const FVector Spot = ATownHud::MapSpotOf(Self);
	const FVector2f At(ToScreen(FVector2D(Spot.X, Spot.Y), Size));
	const double Turn = FMath::DegreesToRadians(Self->GetControlRotation().Yaw);
	const auto Turned = [&](double Ahead, double Side) { return At + FVector2f(FVector2D(Ahead * FMath::Cos(Turn) - Side * FMath::Sin(Turn), Ahead * FMath::Sin(Turn) + Side * FMath::Cos(Turn))); };
	const TArray<FVector2f> Arrow = {Turned(16.0, 0.0), Turned(-11.0, 10.0), Turned(-5.0, 0.0), Turned(-11.0, -10.0), Turned(16.0, 0.0)};
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 6, AllottedGeometry.ToPaintGeometry(), Arrow, ESlateDrawEffect::None, Ink(), true, 8.f);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 7, AllottedGeometry.ToPaintGeometry(), Arrow, ESlateDrawEffect::None, Accent(), true, 4.f);
	return LayerId + 7;
}

FReply STownMap::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton) { if (Hud.IsValid()) { Hud->Waypoint.Reset(); } return FReply::Handled(); }
	bDown = true;
	Dragged = 0.0;
	return FReply::Handled().CaptureMouse(AsShared());
}

FReply STownMap::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!bDown || !HasMouseCapture()) { return FReply::Unhandled(); }
	const FVector2D Moved = FVector2D(MouseEvent.GetCursorDelta()) / FMath::Max(0.01f, MyGeometry.Scale);
	Dragged += Moved.Size();
	Center -= Moved / Zoom;
	Center = FVector2D(FMath::Clamp(Center.X, ATownHud::MapCorner().X, ATownHud::MapCorner().X + ATownHud::MapSize().X), FMath::Clamp(Center.Y, ATownHud::MapCorner().Y, ATownHud::MapCorner().Y + ATownHud::MapSize().Y));
	return FReply::Handled();
}

FReply STownMap::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!bDown) { return FReply::Unhandled(); }
	bDown = false;
	if (Dragged < 5.0 && Hud.IsValid())
	{
		const FVector2D Size(MyGeometry.GetLocalSize());
		const FVector2D Point(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		FTownPlace Fresh;
		Fresh.Name = TEXT("Your waypoint");
		Fresh.At = ToTown(Point, Size);
		// A click on a pin means that place.
		for (const FTownPlace& Known : Hud->Places()) { if (FVector2D::Distance(ToScreen(Known.At, Size), Point) < 18.0) { Fresh = Known; } }
		Hud->Waypoint = Fresh;
	}
	return FReply::Handled().ReleaseMouseCapture();
}

FReply STownMap::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// What is under the pointer stays under it.
	const FVector2D Size(MyGeometry.GetLocalSize());
	const FVector2D Point(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
	const FVector2D Before = ToTown(Point, Size);
	Zoom = FMath::Clamp(Zoom * FMath::Pow(1.2, static_cast<double>(MouseEvent.GetWheelDelta())), FarthestZoom, ClosestZoom);
	Center += Before - ToTown(Point, Size);
	return FReply::Handled();
}
