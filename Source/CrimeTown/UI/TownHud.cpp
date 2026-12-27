#include "UI/TownHud.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "NPC/TownNpc.h"
#include "Player/TownPlayer.h"
#include "UI/STownDisplay.h"
#include "UI/STownFocus.h"
#include "UI/STownMenu.h"
#include "UI/STownPlay.h"
#include "UI/STownSetup.h"
#include "UI/TownShots.h"
#include "UI/TownStyle.h"
#include "World/TownBench.h"

void ATownHud::BeginPlay()
{
	Super::BeginPlay();
	UGameViewportClient* View = GetWorld()->GetGameViewport();
	if (!View || !PlayerOwner || !PlayerOwner->IsLocalController()) { return; }
	const TSharedRef<STownDisplay> Fresh = SNew(STownDisplay).Hud(this);
	Display = Fresh;
	View->AddViewportWidgetContent(Fresh, 5);
	StartTownShots(this);
}

void ATownHud::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CloseScreen();
	if (UGameViewportClient* View = GetWorld()->GetGameViewport()) { if (Display.IsValid()) { View->RemoveViewportWidgetContent(Display.ToSharedRef()); } }
	Display.Reset();
	Super::EndPlay(EndPlayReason);
}

ATownPlayer* ATownHud::GetTownPlayer() const { return Cast<ATownPlayer>(GetOwningPawn()); }

void ATownHud::DrawHUD()
{
	Super::DrawHUD();
	const ATownPlayer* Me = GetTownPlayer();
	if (Me && Me->GetSheet().Version > 0 && !Me->GetSheet().bReady && !HasScreen()) { Show(SNew(STownSetup).Hud(this), true); }
}

void ATownHud::OpenPerson(ATownNpc* Who)
{
	ATownPlayer* Me = GetTownPlayer();
	if (!Me || !Who || HasScreen()) { return; }
	Me->FocusOn(Who);
	Show(SNew(STownFocus).Hud(this).Person(Who), false);
	bFacing = true;
}

void ATownHud::OpenPlace()
{
	if (HasScreen()) { return; }
	Show(SNew(STownFocus).Hud(this), false);
	bFacing = true;
}

void ATownHud::OpenPlay() { CloseScreen(); Show(SNew(STownPlay).Hud(this), false); }
void ATownHud::OpenMenu(int32 Page) { if (!HasScreen()) { Show(SNew(STownMenu).Hud(this).Page(Page), true); } }

void ATownHud::Show(const TSharedRef<STownScreen>& Fresh, bool bPause)
{
	UGameViewportClient* View = GetWorld()->GetGameViewport();
	if (!View || !PlayerOwner) { return; }
	Screen = Fresh;
	View->AddViewportWidgetContent(Fresh, 10);
	PlayerOwner->FlushPressedKeys(); // or you would keep walking
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Fresh->FirstFocus());
	PlayerOwner->SetInputMode(Mode);
	PlayerOwner->SetShowMouseCursor(true);
	// Time stops only when nobody else is playing.
	const AGameStateBase* State = GetWorld()->GetGameState();
	bPausedGame = bPause && GetNetMode() != NM_Client && State && State->PlayerArray.Num() == 1;
	if (bPausedGame) { PlayerOwner->SetPause(true); }
}

void ATownHud::CloseScreen()
{
	if (!Screen.IsValid()) { return; }
	const TSharedRef<STownScreen> Closing = Screen.ToSharedRef(); // keep it alive while it finishes its own event
	Screen.Reset();
	bFacing = false;
	ShowPortrait(false);
	if (UGameViewportClient* View = GetWorld()->GetGameViewport()) { View->RemoveViewportWidgetContent(Closing); }
	if (ATownPlayer* Me = GetTownPlayer()) { if (Me->GetFocus()) { Me->FocusOn(nullptr); } }
	if (!PlayerOwner) { return; }
	if (bPausedGame) { PlayerOwner->SetPause(false); }
	bPausedGame = false;
	PlayerOwner->SetInputMode(FInputModeGameOnly());
	PlayerOwner->SetShowMouseCursor(false);
}

void ATownHud::ShowPortrait(bool bShow)
{
	if (bShow == Portrait.IsValid()) { return; }
	if (bShow) { Portrait = ATownBench::OpenPortrait(GetTownPlayer()); }
	else { Portrait->Shut(0.f); Portrait.Reset(); }
}

TArray<FTownPlace> ATownHud::Places() const
{
	TArray<FTownPlace> Out;
	const ATownPlayer* Me = GetTownPlayer();
	const FTownSheet Sheet = Me ? Me->GetSheet() : FTownSheet();
	const auto Add = [&Out](const char* Name, const TCHAR* Letter, float X, float Y, bool bYours)
	{
		FTownPlace Next;
		Next.Name = FString(UTF8_TO_TCHAR(Name));
		Next.Name[0] = FChar::ToUpper(Next.Name[0]);
		Next.Letter = Letter;
		switch (Letter[0])
		{
		case TEXT('H'): Next.Icon = TownUi::Icon::House; break;
		case TEXT('B'): Next.Icon = TownUi::Icon::Bed; break;
		case TEXT('C'): Next.Icon = TownUi::Icon::Cap; break;
		case TEXT('F'): Next.Icon = TownUi::Icon::Smile; break;
		case TEXT('L'): Next.Icon = TownUi::Icon::Plant; break;
		case TEXT('S'): Next.Icon = TownUi::Icon::Store; break;
		case TEXT('X'): Next.Icon = TownUi::Icon::SignOut; break;
		default: Next.Icon = TownUi::Icon::Briefcase; break;
		}
		Next.At = FVector2D(X, Y);
		Next.bYours = bYours;
		Out.Add(Next);
	};
	if (Sheet.HomeHouse >= 0) { Add("your house", TEXT("H"), static_cast<float>(Sheet.HomeSpot.X), static_cast<float>(Sheet.HomeSpot.Y), true); }
	// Two jobs in one building share a pin, and so does a farm you rent.
	const auto Jobs = [&Sheet](float X, float Y, bool& bHere, bool& bYours, bool& bFarm)
	{
		bHere = bYours = bFarm = false;
		for (int32 Index = 0; Index < static_cast<int32>(Town::Workplaces().size()); ++Index)
		{
			const Town::Workplace& Known = Town::Workplaces()[static_cast<size_t>(Index)];
			if (FMath::Abs(Known.X - X) > 1.f || FMath::Abs(Known.Y - Y) > 1.f) { continue; }
			bHere = true;
			bYours = bYours || Index == Sheet.Employer;
		}
		for (const int32 Kind : Sheet.Farms)
		{
			const Town::FarmFacts& Known = Town::FactsOf(static_cast<Town::FarmKind>(FMath::Clamp(Kind, 0, static_cast<int32>(Town::FarmKind::Count) - 1)));
			bFarm = bFarm || (FMath::Abs(Known.X - X) < 1.f && FMath::Abs(Known.Y - Y) < 1.f);
		}
	};
	bool bHere = false, bYours = false, bFarm = false;
	for (const Town::Spot& Known : Town::Spots())
	{
		using Kind = Town::Spot::Kind;
		if (Known.What == Kind::Bed)
		{
			const bool bHome = static_cast<int32>(Known.Bed) == Sheet.Lives;
			Add(Known.Name, bHome ? TEXT("H") : TEXT("B"), Known.X, Known.Y, bHome);
			continue;
		}
		Jobs(Known.X, Known.Y, bHere, bYours, bFarm);
		if (!bHere) { Add(Known.Name, Known.What == Kind::College ? TEXT("C") : Known.What == Kind::Fun || Known.What == Kind::Gym ? TEXT("F") : TEXT("S"), Known.X, Known.Y, false); }
	}
	for (int32 Index = 0; Index < static_cast<int32>(Town::Workplaces().size()); ++Index)
	{
		const Town::Workplace& Known = Town::Workplaces()[static_cast<size_t>(Index)];
		if (Out.ContainsByPredicate([&Known](const FTownPlace& Other) { return FVector2D::DistSquared(Other.At, FVector2D(Known.X, Known.Y)) < 1.0; })) { continue; }
		Jobs(Known.X, Known.Y, bHere, bYours, bFarm);
		Add(Known.Name, bYours ? TEXT("W") : bFarm ? TEXT("L") : TEXT("J"), Known.X, Known.Y, bYours || bFarm);
	}
	Add("the way out of town", TEXT("X"), 13000.f, -490.f, false);
	return Out;
}

FVector ATownHud::MapSpotOf(const ATownPlayer* Who)
{
	if (!Who) { return FVector::ZeroVector; }
	return Who->GetSheet().bIndoors ? Who->GetSheet().MapSpot : Who->GetActorLocation();
}

UTexture2D* ATownHud::GetMap(bool bSmall)
{
	TObjectPtr<UTexture2D>& Map = bSmall ? SmallMap : BigMap;
	if (!Map)
	{
		Map = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / (bSmall ? TEXT("UI/TownMapSmall.png") : TEXT("UI/TownMap.png")));
		if (Map) { Map->AddressX = Map->AddressY = TA_Clamp; Map->UpdateResource(); } // or the far side of town shows past the edge
	}
	return Map;
}

const FSlateBrush* ATownHud::GetThing(int32 Thing)
{
	if (const TSharedPtr<FSlateBrush>* Known = ThingBrushes.Find(Thing)) { return Known->Get(); }
	UTexture2D* Picture = FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir() / FString::Printf(TEXT("UI/Things/%d.png"), Thing));
	const TSharedPtr<FSlateBrush> Fresh = MakeShared<FSlateBrush>();
	Fresh->DrawAs = Picture ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
	Fresh->ImageSize = FVector2f(256.f, 256.f);
	if (Picture) { Fresh->SetResourceObject(Picture); }
	ThingPictures.Add(Thing, Picture);
	ThingBrushes.Add(Thing, Fresh);
	return Fresh.Get();
}

// Shared by every screen

FReply STownScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape) { Close(); return FReply::Handled(); }
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

// A click on nothing must not take the keyboard away from the screen.
FReply STownScreen::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) { return FReply::Handled().SetUserFocus(FirstFocus(), EFocusCause::Mouse); }

void STownScreen::Close() { if (ATownHud* Mine = Hud.Get()) { Mine->CloseScreen(); } }
ATownPlayer* STownScreen::Me() const { return Hud.IsValid() ? Hud->GetTownPlayer() : nullptr; }
