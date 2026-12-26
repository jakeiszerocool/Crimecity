#include "UI/TownShots.h"
#include "Containers/Ticker.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NPC/TownNpc.h"
#include "Player/TownPlayer.h"
#include "Player/TownTalkComponent.h"
#include "UI/TownHud.h"
#include "UnrealClient.h"
#include "World/TownProps.h"
#include "World/TownSubsystem.h"

void StartTownShots(ATownHud* Hud)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("TownShots"))) { return; }
	const TWeakObjectPtr<ATownHud> Screen(Hud);
	const auto Shoot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("TownShots") / FString(Name) + TEXT(".png"), true, false); };
	const auto Pick = [](ATownPlayer* Me, Town::Act What, int32 Extra)
	{
		const FTownOptions Now = Me->GetOptions();
		for (int32 Index = 0; Index < Now.Acts.Num(); ++Index) { if (Now.Acts[Index] == static_cast<int32>(What) && Now.Extras[Index] == Extra) { Me->Choose(Index); return; } }
	};
	TArray<TFunction<void(ATownHud&, ATownPlayer&)>> Steps;
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("1_start")); });
	for (int32 Point = 0; Point < 10; ++Point) { Steps.Add([Pick, Point](ATownHud&, ATownPlayer& Me) { Pick(&Me, Town::Act::AddPoint, Point % 4); }); }
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("2_start_done")); });
	Steps.Add([Pick](ATownHud&, ATownPlayer& Me) { Pick(&Me, Town::Act::FinishSetup, 0); });
	Steps.Add([](ATownHud&, ATownPlayer& Me)
	{
		// Some life experience, so the bars and the tree have something to show.
		Town::Sim& Sim = Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
		Town::Player& Who = *Sim.FindPlayer(Me.GetPersonId());
		const int Practice[] = {340, 95, 210, 45, 12, 700};
		for (int32 Index = 0; Index < 6; ++Index) { Who.Practice[Index] = Practice[Index]; }
		Who.Carried = 340;
		Who.Stashed = 1250;
		Who.Hunger = 55;
		Who.Tired = 82;
		Sim.LearnPerk(Who.Id, Town::Perk::HeavyHands);
		Sim.LearnPerk(Who.Id, Town::Perk::Haggler);
		Sim.LearnPerk(Who.Id, Town::Perk::LocksAndWires);
		Me.RefreshFromTown();
		for (TActorIterator<ATownNpc> It(Me.GetWorld()); It; ++It)
		{
			if (It->GetPersonName() != TEXT("Marcus Bell") && It->GetPersonName() != TEXT("Tomas Vega")) { continue; }
			Me.TeleportTo(It->GetActorLocation() + FVector(0.0, -190.0, 0.0), FRotator(0.0, 90.0, 0.0), false, true);
			if (Me.GetController()) { Me.GetController()->SetControlRotation(FRotator(-5.0, 90.0, 0.0)); }
			break;
		}
	});
	Steps.Add([](ATownHud&, ATownPlayer&) {});
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("3_walking")); });
	Steps.Add([](ATownHud& Hud2, ATownPlayer& Me) { Hud2.OpenPerson(Me.FindNpc()); });
	Steps.Add([](ATownHud&, ATownPlayer& Me) { Me.GetTalk()->SayLine(TEXT("Hey. Anything going on in town?")); });
	Steps.Add([Pick](ATownHud&, ATownPlayer& Me) { Pick(&Me, Town::Act::GetToKnow, 0); });
	Steps.Add([](ATownHud&, ATownPlayer&) {});
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("4_talking")); });
	Steps.Add([](ATownHud& Hud2, ATownPlayer&) { Hud2.CloseScreen(); Hud2.OpenPlace(); });
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("5_place")); });
	static const TCHAR* const Pages[] = {TEXT("6_you"), TEXT("7_skill_tree"), TEXT("8_map"), TEXT("9_journal"), TEXT("10_game")};
	for (int32 Page = 0; Page < static_cast<int32>(UE_ARRAY_COUNT(Pages)); ++Page)
	{
		Steps.Add([Page](ATownHud& Hud2, ATownPlayer&)
		{
			Hud2.CloseScreen();
			if (Page == 2) { Hud2.Waypoint = Hud2.Places()[4]; }
			Hud2.OpenMenu(Page);
		});
		Steps.Add([Shoot, Page](ATownHud&, ATownPlayer&) { Shoot(Pages[Page]); });
	}
	Steps.Add([](ATownHud& Hud2, ATownPlayer&) { Hud2.CloseScreen(); });
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("11_waypoint")); });
	Steps.Add([](ATownHud&, ATownPlayer& Me)
	{
		// Next to the closest parked car, facing it.
		FVector Car = FVector::ZeroVector;
		double Closest = TNumericLimits<double>::Max();
		ForEachKitPiece([&](const TCHAR* Mesh, const FVector& Where)
		{
			const double Far = FVector::DistSquared2D(Where, Me.GetActorLocation());
			if (Far < Closest && FCString::Strncmp(Mesh, TEXT("SM_Car"), 6) == 0) { Closest = Far; Car = Where; }
		});
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FRotator Facing(0.0, 90.0 * Side, 0.0);
			if (!Me.TeleportTo(FVector(Car.X, Car.Y, 110.0) - Facing.Vector() * 240.0, Facing)) { continue; }
			if (Me.GetController()) { Me.GetController()->SetControlRotation(Facing); }
			break;
		}
	});
	Steps.Add([](ATownHud&, ATownPlayer&) {});
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("19_parked_car")); });
	static const TCHAR* const Games[] = {TEXT("20_lock"), TEXT("21_safe"), TEXT("22_wires"), TEXT("23_pocket"), TEXT("24_shelves"), TEXT("25_books"), TEXT("26_mop"), TEXT("27_trays"), TEXT("28_pour"), TEXT("29_change")};
	for (int32 Kind = 0; Kind < static_cast<int32>(UE_ARRAY_COUNT(Games)); ++Kind)
	{
		Steps.Add([Kind](ATownHud&, ATownPlayer& Me)
		{
			Town::Player& Who = *Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().FindPlayer(Me.GetPersonId());
			Town::MiniGame Fresh(static_cast<Town::GameKind>(Kind), 4242u);
			Fresh.Number = Who.Game.Number + 1;
			Fresh.Active = true;
			Fresh.Rounds = 3;
			Fresh.MaxMisses = 5;
			Fresh.At = 12;
			Fresh.Dirty = 0x8142A4u;
			Fresh.Moves = 24;
			Who.Game = Fresh;
		});
		Steps.Add([Shoot, Kind](ATownHud&, ATownPlayer&) { Shoot(Games[Kind]); });
	}
	Steps.Add([](ATownHud& Hud2, ATownPlayer&) { Hud2.CloseScreen(); });
	// The same two streets around the clock.
	static const TPair<const TCHAR*, float> Times[] = {{TEXT("dawn"), 5.7f}, {TEXT("noon"), 13.f}, {TEXT("evening"), 19.7f}, {TEXT("dusk"), 20.9f}, {TEXT("night"), 22.f}, {TEXT("late"), 2.f}};
	for (int32 Place = 0; Place < 2; ++Place)
	{
		Steps.Add([Place](ATownHud&, ATownPlayer& Me)
		{
			const FRotator Facing(0.0, Place == 0 ? 180.0 : 90.0, 0.0);
			Me.TeleportTo(Place == 0 ? FVector(6000.0, 0.0, 120.0) : FVector(-48000.0, -40000.0, 120.0), Facing, false, true);
			if (Me.GetController()) { Me.GetController()->SetControlRotation(FRotator(4.0, Facing.Yaw, 0.0)); }
		});
		for (const TPair<const TCHAR*, float>& Time : Times)
		{
			Steps.Add([Time](ATownHud&, ATownPlayer&) { if (IConsoleVariable* Sky = IConsoleManager::Get().FindConsoleVariable(TEXT("town.Hour"))) { Sky->Set(Time.Value); } });
			for (int32 Wait = 0; Wait < 3; ++Wait) { Steps.Add([](ATownHud&, ATownPlayer&) {}); } // eyes need a moment to adjust
			Steps.Add([Shoot, Place, Time](ATownHud&, ATownPlayer&) { Shoot(*FString::Printf(TEXT("%d_%s"), 30 + Place, Time.Key)); });
		}
	}
	// Inside a few shops, the jail and the prison.
	struct FRoomView { const TCHAR* Name; FVector From; double Yaw; };
	static const FRoomView Rooms[] = {{TEXT("40_diner"), FVector(6514.0, -1960.0, 120.0), -70.0}, {TEXT("41_bank"), FVector(3027.0, -1990.0, 120.0), -60.0}, {TEXT("42_jewelry"), FVector(-10301.0, 1040.0, 120.0), 90.0},
		{TEXT("43_cinema"), FVector(-11450.0, 2060.0, 120.0), 90.0}, {TEXT("44_jail"), FVector(330200.0, 299250.0, 110.0), 110.0}, {TEXT("45_prison_yard"), FVector(329100.0, 327900.0, 110.0), 70.0}, {TEXT("46_prison_cells"), FVector(328100.0, 330800.0, 110.0), 30.0}};
	Steps.Add([](ATownHud&, ATownPlayer&) { if (IConsoleVariable* Sky = IConsoleManager::Get().FindConsoleVariable(TEXT("town.Hour"))) { Sky->Set(13.f); } });
	for (const FRoomView& Room : Rooms)
	{
		Steps.Add([Room](ATownHud&, ATownPlayer& Me)
		{
			const FRotator Facing(0.0, Room.Yaw, 0.0);
			Me.TeleportTo(Room.From, Facing, false, true);
			if (Me.GetController()) { Me.GetController()->SetControlRotation(Facing); }
		});
		for (int32 Wait = 0; Wait < 3; ++Wait) { Steps.Add([](ATownHud&, ATownPlayer&) {}); }
		Steps.Add([Shoot, Room](ATownHud&, ATownPlayer&) { Shoot(Room.Name); });
	}

	// One step every second and a half, once the player's sheet is there. Pausing the game doesn't stop this clock.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Screen, Steps, Next = 0](float) mutable
	{
		ATownHud* Now = Screen.Get();
		ATownPlayer* Me = Now ? Now->GetTownPlayer() : nullptr;
		if (!Now) { return false; }
		if (!Me || Me->GetSheet().Version == 0) { return true; }
		if (Steps.IsValidIndex(Next)) { UE_LOG(LogCrimeTown, Display, TEXT("Town shots: step %d"), Next); Steps[Next](*Now, *Me); }
		else if (Next > Steps.Num() + 2) { FPlatformMisc::RequestExit(false); return false; }
		++Next;
		return true;
	}), 1.5f);
}
