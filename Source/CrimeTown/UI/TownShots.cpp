#include "UI/TownShots.h"
#include "Containers/Ticker.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NPC/TownNpc.h"
#include "Player/TownPlayer.h"
#include "Player/TownTalkComponent.h"
#include "UI/TownHud.h"
#include "UnrealClient.h"
#include "World/TownGameMode.h"
#include "World/TownLots.h"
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
		Who.Tired = 88;
		Who.Stress = 72;
		Who.Moments[static_cast<int32>(Town::Moment::GoodWork)] = Sim.Hour() + 6;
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
	// Home, with furniture in it, then an empty lot with a house halfway built.
	Steps.Add([](ATownHud&, ATownPlayer& Me)
	{
		Town::Sim& Sim = Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
		Town::Player& Who = *Sim.FindPlayer(Me.GetPersonId());
		Who.Lives = static_cast<int32>(Town::Home::Apartment);
		Who.Furniture = 0xfff;
		Who.Inside = Sim.HomeNumber(Who.Id);
		Me.RefreshFromTown();
	});
	Steps.Add([](ATownHud&, ATownPlayer&) {});
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("12_home")); });
	for (int32 Stage = 3; Stage <= Town::BuildStages; Stage += 2)
	{
		Steps.Add([Stage](ATownHud&, ATownPlayer& Me)
		{
			Town::Sim& Sim = Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
			Town::Player& Who = *Sim.FindPlayer(Me.GetPersonId());
			if (Who.Estates.empty()) { Who.Estates.push_back(Town::Estate()); }
			Who.Estates[0].House = Town::FirstLot + 3;
			Who.Estates[0].Stage = Stage;
			Sim.StepOutside(Who.Id);
			Me.RefreshFromTown();
			if (ATownGameMode* Mode = Me.GetWorld()->GetAuthGameMode<ATownGameMode>()) { Mode->SyncPeople(); }
			const FVector Front = FrontOf(Town::FirstLot + 3);
			const Town::LotPlace& Lot = Town::Lots()[0];
			const FVector Middle(Lot.X, Lot.Y, Front.Z);
			const FVector Away = (Front - Middle).GetSafeNormal2D();
			const FRotator Facing = (-Away).Rotation();
			Me.TeleportTo(Front + Away * 700.0, Facing, false, true);
			if (Me.GetController()) { Me.GetController()->SetControlRotation(Facing); }
		});
		Steps.Add([](ATownHud&, ATownPlayer&) {});
		Steps.Add([Shoot, Stage](ATownHud&, ATownPlayer&) { Shoot(*FString::Printf(TEXT("13_building_%d"), Stage)); });
	}
	const struct { Town::Task What; const TCHAR* Name; } Games[] = {{Town::Task::PickLock, TEXT("20_lock")}, {Town::Task::CrackSafe, TEXT("21_safe")}, {Town::Task::CutAlarm, TEXT("22_wires")}, {Town::Task::LiftWallet, TEXT("23_pocket")},
		{Town::Task::StockShelves, TEXT("24_shelves")}, {Town::Task::ShelveBooks, TEXT("25_books")}, {Town::Task::MopHall, TEXT("26_mop")}, {Town::Task::DeliverTrays, TEXT("27_trays")}, {Town::Task::PourMetal, TEXT("28_pour")},
		{Town::Task::RingUp, TEXT("29_change")}, {Town::Task::BagUp, TEXT("30_bags")}, {Town::Task::MilkCows, TEXT("31_milk")}, {Town::Task::MendFence, TEXT("32_fence")}, {Town::Task::FellTree, TEXT("33_tree")},
		{Town::Task::SearchRooms, TEXT("34_rooms")}, {Town::Task::Exam, TEXT("35_exam")}, {Town::Task::SetSaw, TEXT("36_saw")}, {Town::Task::ShakeDown, TEXT("37_shakedown")}};
	for (const auto& Known : Games)
	{
		const Town::Task What = Known.What;
		const TCHAR* const Name = Known.Name;
		Steps.Add([What](ATownHud&, ATownPlayer& Me)
		{
			Town::Player& Who = *Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().FindPlayer(Me.GetPersonId());
			Town::MiniGame Fresh(What, 4242u);
			Fresh.Number = Who.Game.Number + 1;
			Fresh.Active = true;
			Fresh.Subject = What == Town::Task::Exam ? static_cast<int32>(Town::Course::LawSchool) : 0;
			Fresh.Rounds = 3;
			Fresh.MaxMisses = 5;
			Fresh.At = 12;
			Fresh.Dirty = 0x8142A4u;
			Fresh.Moves = 24;
			Who.Game = Fresh;
		});
		Steps.Add([Shoot, Name](ATownHud&, ATownPlayer&) { Shoot(Name); });
	}
	Steps.Add([](ATownHud& Hud2, ATownPlayer&) { Hud2.CloseScreen(); });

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
