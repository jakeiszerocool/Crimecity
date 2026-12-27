#include "UI/TownShots.h"
#include "AssetCompilingManager.h"
#include "Containers/Ticker.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Math/RandomStream.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NPC/TownNpc.h"
#include "Player/TownPlayer.h"
#include "Player/TownTalkComponent.h"
#include "UI/TownHud.h"
#include "UnrealClient.h"
#include "World/TownGameMode.h"
#include "World/TownLand.h"
#include "World/TownLots.h"
#include "World/TownProps.h"
#include "World/TownSubsystem.h"

void StartTownShots(ATownHud* Hud)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("TownShots"))) { return; }
	const TWeakObjectPtr<ATownHud> Screen(Hud);
	const auto Shoot = [](const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("TownShots") / FString(Name) + TEXT(".png"), true, false); };
	using FStep = TFunction<void(ATownHud&, ATownPlayer&)>;
	TArray<FStep> Steps;
	// The host takes one choice every tenth of a second, so choices wait here for their turn, and so does whatever comes after them.
	const TSharedRef<TArray<FStep>> Queue = MakeShared<TArray<FStep>>();
	const auto Pick = [Queue](Town::Act What, int32 Extra)
	{
		Queue->Add([What, Extra](ATownHud&, ATownPlayer& Me)
		{
			const FTownOptions Now = Me.GetOptions();
			for (int32 Index = 0; Index < Now.Acts.Num(); ++Index) { if (Now.Acts[Index] == static_cast<int32>(What) && Now.Extras[Index] == Extra) { Me.Choose(Index); return; } }
		});
	};
	// The online check looks for these words.
	const auto Check = [](bool bWorked, const TCHAR* What) { if (!bWorked) { UE_LOG(LogCrimeTown, Error, TEXT("Town shots: broken: %s"), What); } };
	const auto SelfOf = [](const ATownPlayer& Me) -> Town::Player& { return *Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().FindPlayer(Me.GetPersonId()); };
	const bool bDrawn = !FParse::Param(FCommandLine::Get(), TEXT("nullrhi")); // with no picture, there is nothing to wait for before one
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("1_start")); });
	for (int32 Point = 0; Point < 10; ++Point) { Steps.Add([Pick, Point](ATownHud&, ATownPlayer&) { Pick(Town::Act::AddPoint, Point % 4); }); }
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("2_start_done")); });
	Steps.Add([Pick](ATownHud&, ATownPlayer&) { Pick(Town::Act::FinishSetup, 0); });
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
		// And a bad week, for the picture of the body.
		Town::PartState& Arm = Who.Flesh.At(Town::BodyPart::LeftArm);
		Arm.Bone = 5400; Arm.Muscle = 3000; Arm.Splint = 80;
		Town::PartState& Leg = Who.Flesh.At(Town::BodyPart::RightLeg);
		Leg.Skin = 3600; Leg.Muscle = 1800; Leg.Bleeding = 180; Leg.Dirt = 40; Leg.Last = static_cast<int32>(Town::HitKind::Cut);
		Who.Flesh.At(Town::BodyPart::Chest).Muscle = 2600;
		Who.Flesh.Blood = 4300;
		for (const char* Thing : {"a bandage", "a suture kit", "a bottle of disinfectant"}) { Who.Bag[Town::ThingCalled(Thing)].Count = 1; }
		// A bag with something of every rarity in it.
		for (const char* Thing : {"a gold watch", "a rare baseball card", "a jewelry box", "a laptop", "a power drill", "a wrapped sandwich", "a coil of copper wire"})
		{
			const int Which = Town::ThingCalled(Thing);
			const int Count = Town::Things()[static_cast<size_t>(Which)].Tier == Town::Rarity::Common ? 2 : 1;
			Who.Bag[Which].Count = Count;
			Who.Bag[Which].Value = Count * Town::Things()[static_cast<size_t>(Which)].Value;
		}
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
	Steps.Add([Pick](ATownHud&, ATownPlayer&) { Pick(Town::Act::GetToKnow, 0); });
	Steps.Add([](ATownHud&, ATownPlayer&) {});
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("4_talking")); });
	// They cut themselves, and you help. The mini-game takes the place of the talk, and still has to know who it's about.
	Steps.Add([Pick](ATownHud&, ATownPlayer& Me)
	{
		Town::Hit Slip;
		Slip.Kind = Town::HitKind::Cut;
		Slip.Where = Town::BodyPart::LeftArm; // a deep cut to the chest makes one in four people pass out, which ends the talk
		Slip.Force = 45.f;
		if (const ATownNpc* Them = Me.GetFocus()) { Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Injure(Them->GetPersonId(), Slip); }
		Me.RefreshFromTown();
		Pick(Town::Act::HelpHurt, 0);
	});
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("18_first_aid")); });
	Steps.Add([Pick, Queue, Check, SelfOf](ATownHud&, ATownPlayer&)
	{
		Pick(Town::Act::LetSkillDecide, 0);
		Queue->Add([Check, SelfOf](ATownHud&, ATownPlayer& Me)
		{
			Check(SelfOf(Me).Feats[static_cast<int32>(Town::Feat::Patched)] > 0, TEXT("first aid on the person you were talking to"));
			SelfOf(Me).Bag[Town::ThingCalled("a bandage")].Count = 1;
		});
	});
	Steps.Add([](ATownHud& Hud2, ATownPlayer&) { Hud2.CloseScreen(); Hud2.OpenPlace(); });
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("5_place")); });
	static const TCHAR* const Pages[] = {TEXT("6_you"), TEXT("38_body"), TEXT("7_skill_tree"), TEXT("8_map"), TEXT("9_journal"), TEXT("10_game")};
	for (int32 Page = 0; Page < static_cast<int32>(UE_ARRAY_COUNT(Pages)); ++Page)
	{
		Steps.Add([Page](ATownHud& Hud2, ATownPlayer&)
		{
			Hud2.CloseScreen();
			if (Page == ETownPage::Map) { Hud2.Waypoint = Hud2.Places()[4]; }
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
	// A tree comes down, then a hole and a mound next to its stump. A tree that kicks back knocks out somebody this badly hurt, and then
	// there's an ambulance instead of a hole. So they do it healthy and good at it, and get their injuries back for the other pictures.
	const TSharedRef<Town::Player> Before = MakeShared<Town::Player>();
	Steps.Add([Before](ATownHud&, ATownPlayer& Me)
	{
		Town::Sim& Sim = Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
		Town::Player& Who = *Sim.FindPlayer(Me.GetPersonId());
		for (const char* Tool : {"an axe", "a shovel", "a sapling"}) { Who.Bag[Town::ThingCalled(Tool)].Count = 1; }
		Who.Tired = 20;
		*Before = Who;
		Who.Flesh = Town::Body();
		for (int& Practised : Who.Practice) { Practised = 100000; }
		int32 Tree = INDEX_NONE;
		for (const Town::LotPlace& Lot : Town::Lots()) { if (Tree == INDEX_NONE) { Tree = FindTree(FVector(Lot.X, Lot.Y, 0.0), 2000.0); } }
		float X = 0.f, Y = 0.f;
		if (Tree == INDEX_NONE) { return; }
		Town::Sim::LandSpot(Tree, X, Y);
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FRotator Facing(0.0, 90.0 * Side, 0.0);
			if (!Me.TeleportTo(FVector(X, Y, 110.0) - Facing.Vector() * 200.0, Facing)) { continue; }
			if (Me.GetController()) { Me.GetController()->SetControlRotation(FRotator(-25.0, Facing.Yaw, 0.0)); }
			break;
		}
		Me.RefreshFromTown();
		UE_LOG(LogCrimeTown, Display, TEXT("Town shots: tree %d"), Tree);
	});
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("14_tree")); });
	Steps.Add([Pick, Queue, Check, SelfOf, Before](ATownHud&, ATownPlayer&)
	{
		Pick(Town::Act::ChopTree, 0);
		Pick(Town::Act::LetSkillDecide, 0);
		Queue->Add([Check, SelfOf, Before](ATownHud&, ATownPlayer& Me)
		{
			Town::Player& Who = SelfOf(Me);
			Check(Who.Logs > 0, TEXT("cutting down a tree"));
			Who.Flesh = Before->Flesh;
			for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Who.Practice)); ++Index) { Who.Practice[Index] = Before->Practice[Index]; }
			Me.RefreshFromTown();
		});
	});
	Steps.Add([](ATownHud& Hud2, ATownPlayer&) { Hud2.CloseScreen(); });
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("15_stump")); });
	Steps.Add([Pick, Queue, Check, SelfOf](ATownHud&, ATownPlayer&)
	{
		for (int32 Load = 0; Load < 4; ++Load) { Pick(Town::Act::DigGround, 0); }
		Queue->Add([Check, SelfOf](ATownHud&, ATownPlayer& Me)
		{
			Check(SelfOf(Me).Earth > 0, TEXT("digging a hole next to a stump"));
			Me.TeleportTo(Me.GetActorLocation() - Me.GetActorForwardVector() * 420.0, Me.GetActorRotation(), false, true);
		});
	});
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("16_hole")); });
	Steps.Add([Pick, Queue](ATownHud&, ATownPlayer&)
	{
		for (int32 Load = 0; Load < 3; ++Load) { Pick(Town::Act::RaiseGround, 0); }
		Queue->Add([](ATownHud&, ATownPlayer& Me) { Me.TeleportTo(Me.GetActorLocation() - Me.GetActorForwardVector() * 420.0 + FVector(0.0, 0.0, 60.0), Me.GetActorRotation(), false, true); });
	});
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("17_mound")); });
	const struct { Town::Task What; const TCHAR* Name; } Games[] = {{Town::Task::PickLock, TEXT("20_lock")}, {Town::Task::CrackSafe, TEXT("21_safe")}, {Town::Task::CutAlarm, TEXT("22_wires")}, {Town::Task::LiftWallet, TEXT("23_pocket")},
		{Town::Task::StockShelves, TEXT("24_shelves")}, {Town::Task::ShelveBooks, TEXT("25_books")}, {Town::Task::MopHall, TEXT("26_mop")}, {Town::Task::DeliverTrays, TEXT("27_trays")}, {Town::Task::PourMetal, TEXT("28_pour")},
		{Town::Task::RingUp, TEXT("29_change")}, {Town::Task::BagUp, TEXT("30_bags")}, {Town::Task::MilkCows, TEXT("31_milk")}, {Town::Task::MendFence, TEXT("32_fence")}, {Town::Task::FellTree, TEXT("33_tree")},
		{Town::Task::SearchRooms, TEXT("34_rooms")}, {Town::Task::Exam, TEXT("35_exam")}, {Town::Task::SetSaw, TEXT("36_saw")}, {Town::Task::ShakeDown, TEXT("37_shakedown")}, {Town::Task::StitchUp, TEXT("39_stitches")}, {Town::Task::SetBone, TEXT("40_bone")},
		{Town::Task::SetFurnace, TEXT("62_furnace")}, {Town::Task::HoldHose, TEXT("63_hose")}, {Town::Task::Cook, TEXT("64_cook")}, {Town::Task::LayFloor, TEXT("65_floor")}, {Town::Task::WireRoom, TEXT("66_wire_room")}, {Town::Task::Exercise, TEXT("67_exercise")}, {Town::Task::PlantRows, TEXT("68_rows")}};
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
		// The camera has to get there, and a texture shows as gray squares until it is built for this machine.
		if (bDrawn)
		{
			Steps.Add([](ATownHud&, ATownPlayer&) {});
			Steps.Add([](ATownHud&, ATownPlayer&)
			{
#if WITH_EDITOR
				FAssetCompilingManager::Get().FinishAllCompilation();
#endif
			});
		}
		Steps.Add([Shoot, Name](ATownHud&, ATownPlayer&) { Shoot(Name); });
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
			for (int32 Wait = 0; bDrawn && Wait < 3; ++Wait) { Steps.Add([](ATownHud&, ATownPlayer&) {}); } // eyes need a moment to adjust
			Steps.Add([Shoot, Place, Time](ATownHud&, ATownPlayer&) { Shoot(*FString::Printf(TEXT("%d_%s"), 30 + Place, Time.Key)); });
		}
	}
	// A street where people live, one of the neighbors, and eight strangers in a row.
	Steps.Add([](ATownHud&, ATownPlayer&) { if (IConsoleVariable* Sky = IConsoleManager::Get().FindConsoleVariable(TEXT("town.Hour"))) { Sky->Set(13.f); } });
	Steps.Add([](ATownHud&, ATownPlayer& Me)
	{
		const FRotator Facing(0.0, 90.0, 0.0);
		Me.TeleportTo(FVector(-48000.0, -40000.0, 120.0), Facing, false, true);
		if (Me.GetController()) { Me.GetController()->SetControlRotation(FRotator(-4.0, Facing.Yaw, 0.0)); }
	});
	for (int32 Wait = 0; Wait < 6; ++Wait) { Steps.Add([](ATownHud&, ATownPlayer&) {}); } // the spawner looks every three seconds
	const auto Neighbors = [](const ATownPlayer& Me)
	{
		const Town::Sim& Sim = Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
		TArray<ATownNpc*> Out;
		for (TActorIterator<ATownNpc> It(Me.GetWorld()); It; ++It)
		{
			const Town::Npc* Person = Sim.FindNpc(It->GetPersonId());
			if (Person && Person->House >= 0 && !It->IsDown() && !It->IsLying() && FVector::DistSquared2D(It->GetActorLocation(), Me.GetActorLocation()) < FMath::Square(20000.0)) { Out.Add(*It); }
		}
		Out.Sort([&Me](const ATownNpc& A, const ATownNpc& B) { return FVector::DistSquared2D(A.GetActorLocation(), Me.GetActorLocation()) < FVector::DistSquared2D(B.GetActorLocation(), Me.GetActorLocation()); });
		return Out;
	};
	Steps.Add([Shoot, Check, Neighbors](ATownHud&, ATownPlayer& Me)
	{
		const Town::Sim& Sim = Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
		const TArray<ATownNpc*> Out = Neighbors(Me);
		UE_LOG(LogCrimeTown, Display, TEXT("Town shots: %d people in town, %d of them out near here at %d:00"), static_cast<int32>(Sim.Npcs().size()), Out.Num(), Sim.Hour() % 24);
		for (int32 Index = 0; Index < FMath::Min(Out.Num(), 12); ++Index) { UE_LOG(LogCrimeTown, Display, TEXT("Town shots: %s, %s"), *Out[Index]->GetPersonName(), *ToUnreal(Town::LooksText(*Sim.FindNpc(Out[Index]->GetPersonId())))); }
		Check(Out.Num() >= 3, TEXT("people out in front of their houses"));
		Shoot(TEXT("48_neighbors"));
	});
	Steps.Add([Neighbors](ATownHud& Hud2, ATownPlayer& Me)
	{
		const TArray<ATownNpc*> Out = Neighbors(Me);
		if (Out.Num() == 0) { return; }
		// Somebody you have talked to a few times, so the card has more to say.
		Town::Sim& Sim = Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
		Sim.FindNpc(Out[0]->GetPersonId())->Opinions[Me.GetPersonId()].Trust = 34.f;
		Me.TeleportTo(Out[0]->GetActorLocation() + FVector(0.0, -170.0, 0.0), FRotator(0.0, 90.0, 0.0), false, true);
		if (Me.GetController()) { Me.GetController()->SetControlRotation(FRotator(-5.0, 90.0, 0.0)); }
		Hud2.OpenPerson(Out[0]);
	});
	for (const TCHAR* Line : {TEXT("What do you do for a living?"), TEXT("What do you do for fun?"), TEXT("Do you need anything?")})
	{
		Steps.Add([Line](ATownHud&, ATownPlayer& Me) { Me.GetTalk()->SayLine(Line); });
		Steps.Add([](ATownHud&, ATownPlayer&) {});
	}
	Steps.Add([Shoot, Check](ATownHud&, ATownPlayer& Me)
	{
		Check(!Me.GetOptions().Traits.IsEmpty(), TEXT("the traits of the person you're talking to"));
		Shoot(TEXT("49_neighbor"));
	});
	Steps.Add([](ATownHud& Hud2, ATownPlayer&) { Hud2.CloseScreen(); });
	Steps.Add([](ATownHud&, ATownPlayer& Me)
	{
		const FRotator Facing(0.0, -90.0, 0.0); // with the sun behind you
		Me.TeleportTo(FVector(-48600.0, -40000.0, 120.0), Facing, false, true);
		if (Me.GetController()) { Me.GetController()->SetControlRotation(FRotator(-8.0, Facing.Yaw, 0.0)); }
	});
	for (int32 Wait = 0; Wait < 3; ++Wait) { Steps.Add([](ATownHud&, ATownPlayer&) {}); }
	Steps.Add([](ATownHud&, ATownPlayer& Me) { if (ATownGameMode* Mode = Me.GetWorld()->GetAuthGameMode<ATownGameMode>()) { Mode->SpawnPeople(8); } });
	Steps.Add([](ATownHud&, ATownPlayer&) {}); // they need a moment to land on their feet
	Steps.Add([Shoot](ATownHud&, ATownPlayer&) { Shoot(TEXT("47_strangers")); });
	// Inside a few shops, the jail and the prison.
	struct FRoomView { const TCHAR* Name; FVector From; double Yaw; };
	static const FRoomView Rooms[] = {{TEXT("40_diner"), FVector(6514.0, -1960.0, 120.0), -70.0}, {TEXT("41_bank"), FVector(3027.0, -1990.0, 120.0), -60.0}, {TEXT("42_jewelry"), FVector(-10301.0, 1040.0, 120.0), 90.0},
		{TEXT("43_cinema"), FVector(-11450.0, 2060.0, 120.0), 90.0}, {TEXT("44_jail"), FVector(330200.0, 299250.0, 110.0), 110.0}, {TEXT("45_prison_yard"), FVector(329100.0, 327900.0, 110.0), 70.0}, {TEXT("46_prison_cells"), FVector(328100.0, 330800.0, 110.0), 30.0}};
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
	// The ambulance takes you to the hospital, and you wake up in the ward.
	Steps.Add([SelfOf](ATownHud&, ATownPlayer& Me) { SelfOf(Me).Rescued = 1; Me.RefreshFromTown(); });
	for (int32 Wait = 0; Wait < 3; ++Wait) { Steps.Add([](ATownHud&, ATownPlayer&) {}); }
	Steps.Add([Shoot, Check](ATownHud&, ATownPlayer& Me)
	{
		const Town::Workplace& Hospital = Town::Workplaces()[Town::HospitalWork];
		Check(FVector::Dist2D(Me.GetActorLocation(), FVector(Hospital.X, Hospital.Y, 0.0)) < 300.0, TEXT("waking up inside the hospital"));
		Shoot(TEXT("50_ward"));
	});
	// The rest of the hospital, the courthouse, the edge of town, and downtown at night. What hour it is matters for the last two.
	struct FTownView { const TCHAR* Name; FVector From; double Yaw; float Hour; };
	static const FTownView Views[] = {{TEXT("51_courtroom"), FVector(-10160.0, -38070.0, 290.0), -90.0, 13.f}, {TEXT("52_court_lobby"), FVector(-9180.0, -38320.0, 290.0), -90.0, 13.f},
		{TEXT("53_reception"), FVector(115123.0, -14300.0, 120.0), -80.0, 13.f}, {TEXT("54_surgery"), FVector(116529.0, -15905.0, 120.0), -90.0, 13.f}, {TEXT("55_edge_of_town"), FVector(-40000.0, -325500.0, 120.0), -90.0, 13.f},
		{TEXT("56_shops_by_day"), FVector(-5000.0, 300.0, 120.0), -60.0, 13.f}, {TEXT("57_downtown_10pm"), FVector(-7000.0, -380.0, 120.0), 0.0, 22.f}, {TEXT("58_neighborhood_10pm"), FVector(-48390.0, -22190.0, 120.0), -90.0, 22.f}, {TEXT("59_neighborhood_dusk"), FVector(-48390.0, -22190.0, 120.0), -90.0, 20.9f}};
	for (const FTownView& View : Views)
	{
		Steps.Add([View](ATownHud&, ATownPlayer& Me)
		{
			if (IConsoleVariable* Sky = IConsoleManager::Get().FindConsoleVariable(TEXT("town.Hour"))) { Sky->Set(View.Hour); }
			const FRotator Facing(0.0, View.Yaw, 0.0);
			Me.TeleportTo(View.From, Facing, false, true);
			if (Me.GetController()) { Me.GetController()->SetControlRotation(Facing); }
		});
		const int32 Settle = View.Hour > 20.f ? 12 : 4; // eyes need a while to get used to the dark
		for (int32 Wait = 0; Wait < Settle; ++Wait) { Steps.Add([](ATownHud&, ATownPlayer&) {}); }
		Steps.Add([Shoot, View](ATownHud&, ATownPlayer&) { Shoot(View.Name); });
	}

	// The unrest: the town's barricade on 5th Avenue, then the same road held by the troops, with soldiers around it.
	for (const bool bTroops : {false, true})
	{
		Steps.Add([bTroops](ATownHud&, ATownPlayer& Me)
		{
			ATownGameMode* Mode = Me.GetWorld()->GetAuthGameMode<ATownGameMode>();
			if (!Mode) { return; }
			if (IConsoleVariable* Sky = IConsoleManager::Get().FindConsoleVariable(TEXT("town.Hour"))) { Sky->Set(13.f); } // in daylight, whatever hour the pictures before it needed
			Mode->StartUnrest(static_cast<int32>(bTroops ? Town::UnrestStage::Lost : Town::UnrestStage::RevoltTalk));
			const FRotator Facing(-4.0, 0.0, 0.0);
			Me.TeleportTo(FVector(2050.0, -650.0, 110.0), FRotator(0.0, 0.0, 0.0), false, true);
			if (Me.GetController()) { Me.GetController()->SetControlRotation(Facing); }
		});
		for (int32 Wait = 0; Wait < 3; ++Wait) { Steps.Add([](ATownHud&, ATownPlayer&) {}); }
		Steps.Add([Check, bTroops](ATownHud&, ATownPlayer& Me)
		{
			const Town::Sim& Sim = Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
			int32 Soldiers = 0;
			for (TActorIterator<ATownNpc> It(Me.GetWorld()); It; ++It) { const Town::Npc* Person = Sim.FindNpc(It->GetPersonId()); Soldiers += Person && Person->Job == Town::Role::Soldier; }
			Check((Soldiers > 0) == bTroops, TEXT("soldiers in town exactly when they should be"));
			Check(Me.LookAround().Post == 0, TEXT("the barricade on 5th Avenue in reach"));
		});
		Steps.Add([Shoot, bTroops](ATownHud&, ATownPlayer&) { Shoot(bTroops ? TEXT("61_checkpoint") : TEXT("60_barricade")); });
	}

	// With -TownMonkey, somebody who picks anything they can, all over town, at twenty times the speed. It finds crashes, not fun.
	const int32 Rounds = FParse::Param(FCommandLine::Get(), TEXT("TownMonkey")) ? 120 : 0;
	const TSharedRef<FRandomStream> Dice = MakeShared<FRandomStream>(20261226);
	if (Rounds > 0) { Steps.Add([](ATownHud&, ATownPlayer& Me) { if (ATownGameMode* Mode = Me.GetWorld()->GetAuthGameMode<ATownGameMode>()) { Mode->StartUnrest(static_cast<int32>(Town::UnrestStage::Occupied)); } }); } // with troops in town there is more to pick from
	for (int32 Round = 0; Round < Rounds; ++Round)
	{
		Steps.Add([Dice, Round, Queue](ATownHud& Hud2, ATownPlayer& Me)
		{
			Town::Sim& Sim = Me.GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
			Town::Player& Who = *Sim.FindPlayer(Me.GetPersonId());
			Me.GetWorld()->GetWorldSettings()->SetTimeDilation(20.f);
			Who.Stashed = FMath::Max(Who.Stashed, 20000);
			for (const char* Tool : {"an axe", "a shovel", "a sapling", "a bandage", "a suture kit", "a splint"}) { Who.Bag[Town::ThingCalled(Tool)].Count = 1; }
			if (Round % 6 == 3) { Me.TakeHit(Me.FindNpc()); Sim.Fell(Who.Id, 5.f); }
			if (Who.Inside == -1)
			{
				const int32 Spots = static_cast<int32>(Town::Spots().size()), Works = static_cast<int32>(Town::Workplaces().size()), Lots = static_cast<int32>(Town::Lots().size());
				const int32 To = Dice->RandRange(0, Spots + Works + Lots - 1), Post = Round % 5 == 2 ? Dice->RandRange(0, Town::PostCount - 1) : INDEX_NONE;
				const FVector2D At = Post != INDEX_NONE ? FVector2D(Town::PostPlaces()[static_cast<size_t>(Post)].X, Town::PostPlaces()[static_cast<size_t>(Post)].Y + 900.f)
					: To < Spots ? FVector2D(Town::Spots()[static_cast<size_t>(To)].X, Town::Spots()[static_cast<size_t>(To)].Y)
					: To < Spots + Works ? FVector2D(Town::Workplaces()[static_cast<size_t>(To - Spots)].X, Town::Workplaces()[static_cast<size_t>(To - Spots)].Y)
					: FVector2D(Town::Lots()[static_cast<size_t>(To - Spots - Works)].X, Town::Lots()[static_cast<size_t>(To - Spots - Works)].Y);
				Me.TeleportTo(FVector(At.X, At.Y, 110.0), FRotator(0.0, 90.0 * (Round % 4), 0.0), false, true);
			}
			if (Round % 3 == 1 && Who.Inside == -1) // time for somebody else
			{
				TArray<ATownNpc*> Around;
				for (TActorIterator<ATownNpc> It(Me.GetWorld()); It; ++It) { if (!It->IsDown()) { Around.Add(*It); } }
				if (Around.Num() > 0)
				{
					const FVector Them = Around[Dice->RandRange(0, Around.Num() - 1)]->GetActorLocation();
					Hud2.CloseScreen();
					Me.TeleportTo(Them + FVector(0.0, -150.0, 0.0), FRotator(0.0, 90.0, 0.0), false, true);
					if (Me.GetController()) { Me.GetController()->SetControlRotation(FRotator(-5.0, 90.0, 0.0)); }
					Hud2.OpenPerson(Me.FindNpc());
				}
			}
			Me.RefreshFromTown();
			for (int32 Time = 0; Time < 12; ++Time)
			{
				Queue->Add([Dice](ATownHud&, ATownPlayer& Self)
				{
					const FTownOptions Now = Self.GetOptions();
					if (Now.Acts.Num() == 0) { return; }
					// There is always a ride and a want to drop, so those come up less often.
					int32 Index = 0;
					for (int32 Try = 0; Try < 12; ++Try)
					{
						Index = Dice->RandRange(0, Now.Acts.Num() - 1);
						if (Now.Acts[Index] != static_cast<int32>(Town::Act::Ride) && Now.Acts[Index] != static_cast<int32>(Town::Act::DropWant)) { break; }
					}
					UE_LOG(LogCrimeTown, Display, TEXT("Town monkey: %s"), *Now.Labels[Index]);
					Self.Choose(Index);
				});
			}
			Queue->Add([Round](ATownHud& After, ATownPlayer&)
			{
				if (Round % 5 == 0) { After.CloseScreen(); After.OpenMenu(Round / 5 % ETownPage::Count); }
				else if (Round % 5 == 2) { After.CloseScreen(); After.OpenPlace(); }
			});
		});
	}

	// One step every second and a half, once the player's sheet is there and nothing is waiting. Pausing the game doesn't stop this clock.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Screen, Steps, Queue, Rounds, Next = 0, NextAt = 0.0](float) mutable
	{
		ATownHud* Now = Screen.Get();
		ATownPlayer* Me = Now ? Now->GetTownPlayer() : nullptr;
		if (!Now) { return false; }
		if (!Me || Me->GetSheet().Version == 0) { return true; }
		const double Time = FPlatformTime::Seconds(), Rest = Next > Steps.Num() - Rounds ? 0.4 : 1.5;
		if (Queue->Num() > 0)
		{
			const FStep First = (*Queue)[0]; // a copy, because it may add more
			Queue->RemoveAt(0);
			First(*Now, *Me);
			NextAt = Time + Rest;
			return true;
		}
		if (Time < NextAt) { return true; }
		NextAt = Time + Rest;
		if (Steps.IsValidIndex(Next)) { UE_LOG(LogCrimeTown, Display, TEXT("Town shots: step %d"), Next); Steps[Next](*Now, *Me); }
		else if (Next > Steps.Num() + 2) { UE_LOG(LogCrimeTown, Display, TEXT("Town shots: all done")); FPlatformMisc::RequestExit(false); return false; }
		++Next;
		return true;
	}), 0.15f);
}
