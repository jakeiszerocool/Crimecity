#include "World/TownGameMode.h"
#include "Core/TownDice.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NPC/TownNpc.h"
#include "Player/TownPlayer.h"
#include "TimerManager.h"
#include "UI/TownHud.h"
#include "World/TownBarricades.h"
#include "World/TownGameState.h"
#include "World/TownInterior.h"
#include "World/TownLand.h"
#include "World/TownLots.h"
#include "World/TownProps.h"
#include "World/TownStash.h"
#include "World/TownSubsystem.h"

ATownGameMode::ATownGameMode()
{
	DefaultPawnClass = ATownPlayer::StaticClass();
	HUDClass = ATownHud::StaticClass();
	GameStateClass = ATownGameState::StaticClass();
}

FTransform ATownGameMode::PlayerSpawn() { return FTransform(FRotator(0.f, 90.f, 0.f), FVector(0.f, -1200.f, 120.f)); }

void ATownGameMode::StartPlay()
{
	UWorld* World = GetWorld();
	World->SpawnActor<ATownTestBlock>();
	World->SpawnActor<ATownLoot>(ATownLoot::StaticClass(), FTransform(FVector(0.f, 1150.f, 60.f)));
	World->SpawnActor<ATownExit>(ATownExit::StaticClass(), FTransform(FVector(13000.f, -490.f, 100.f)));
	World->SpawnActor<ATownLockup>();
	Land = World->SpawnActor<ATownLand>();
	Sites = World->SpawnActor<ATownLots>();
	Barricades = World->SpawnActor<ATownBarricades>();
	// The people from the houses around downtown are out and about from the start. Everyone else exists once a player comes close.
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	for (const int32 House : ClosestHouses(FVector::ZeroVector, 14)) { Sim.MeetHousehold(House); }
	SyncPeople();
	Super::StartPlay();
	SetClockSpeed();
	GetWorldTimerManager().SetTimer(Spawner, this, &ATownGameMode::FillStreets, 3.f, true, 0.5f);
	if (ATownGameState* State = GetGameState<ATownGameState>()) { State->TownHour = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Hour(); }
}

void ATownGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UGameInstance* Game = GetGameInstance()) { Game->GetSubsystem<UTownSubsystem>()->SaveTown(); }
	Super::EndPlay(EndPlayReason);
}

void ATownGameMode::RestartPlayer(AController* NewPlayer)
{
	if (NewPlayer) { RestartPlayerAtTransform(NewPlayer, PlayerSpawn()); }
}

std::vector<Town::PersonId> ATownGameMode::WitnessesOf(const AActor* Doer) const
{
	std::vector<Town::PersonId> Seen;
	for (TActorIterator<ATownNpc> It(GetWorld()); It; ++It)
	{
		if (It->CanSee(Doer)) { Seen.push_back(It->GetPersonId()); }
	}
	return Seen;
}

bool ATownGameMode::IsCrackdown() const
{
	return GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Hour() < CrackdownUntil;
}

int32 ATownGameMode::GetGrudgeAgainst(int32 NpcId) const
{
	const int32* Found = Grudges.Find(NpcId);
	return Found ? *Found : Town::Nobody;
}

void ATownGameMode::PassHour()
{
	UTownSubsystem* TownData = GetGameInstance()->GetSubsystem<UTownSubsystem>();
	Town::Sim& Sim = TownData->GetSim();

	for (TActorIterator<ATownPlayer> It(GetWorld()); It; ++It)
	{
		const Town::Player* Human = Sim.FindPlayer(It->GetPersonId());
		if (!Human) { continue; }
		// Anything overhead keeps the weather off.
		FHitResult Roof;
		FCollisionQueryParams Query;
		Query.AddIgnoredActor(*It);
		const FVector Head = It->GetActorLocation() + FVector(0.0, 0.0, 90.0);
		Sim.NoteRoof(Human->Id, Human->Inside != -1 || GetWorld()->LineTraceSingleByChannel(Roof, Head, Head + FVector(0.0, 0.0, 3000.0), ECC_Visibility, Query));
		// Leaving work early ends the shift.
		if (Human->OnShift && !Sim.IsAtWork(Human->Id, It->LookAround()))
		{
			Sim.EndShift(Human->Id);
			It->ClientNotice(TEXT("You walked off the job, so your shift is over."));
		}
	}
	Sim.AdvanceHour();

	ATownGameState* State = GetGameState<ATownGameState>();
	Town::WorldEvent Event;
	if (Sim.Direct(Event))
	{
		if (Event.What == Town::WorldEvent::Kind::Crackdown || Event.What == Town::WorldEvent::Kind::KillerScare) { CrackdownUntil = Sim.Hour() + 12; }
		if (Event.What == Town::WorldEvent::Kind::Revenge) { Grudges.Add(Event.Who, Event.Against); }
		if (State) { State->News = ToUnreal(Event.Text); }
	}
	if (State) { State->TownHour = Sim.Hour(); }
	SyncPeople();
	for (TActorIterator<ATownPlayer> It(GetWorld()); It; ++It) { It->HourPassed(); }
	SetClockSpeed();
	TownData->SaveTown();
}

void ATownGameMode::SetClockSpeed()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	int32 Humans = 0, Skipping = 0;
	for (TActorIterator<ATownPlayer> It(GetWorld()); It; ++It)
	{
		++Humans;
		if (Sim.CanSkipTime(It->GetPersonId())) { ++Skipping; }
	}
	const float Wanted = Humans > 0 && Skipping == Humans ? SecondsPerSkippedHour : SecondsPerHour;
	if (Wanted == ClockSpeed) { return; }
	ClockSpeed = Wanted;
	GetWorldTimerManager().SetTimer(Clock, this, &ATownGameMode::PassHour, Wanted, true);
}

void ATownGameMode::FillStreets()
{
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	TMap<int32, FVector> Seen;
	bool bArrived = false; // a ride across town, or a fresh start: the street shouldn't fill up while you watch
	for (TActorIterator<ATownPlayer> It(GetWorld()); It; ++It)
	{
		const Town::Player* Human = Sim.FindPlayer(It->GetPersonId());
		if (!Human) { continue; }
		const FVector* Before = Eyes.Find(Human->Id);
		const bool bOutside = Human->Inside == -1 && !Sim.InCustody(Human->Id);
		const FVector Now = bOutside ? It->GetActorLocation() : Before ? *Before : FVector::ZeroVector;
		bArrived |= !Before || FVector::DistSquared2D(*Before, Now) > FMath::Square(8000.0);
		Seen.Add(Human->Id, Now);
	}
	Eyes = MoveTemp(Seen);
	TArray<TArray<int32>> Lists;
	for (const TPair<int32, FVector>& Next : Eyes) { Lists.Add(ClosestHouses(Next.Value, HousesAround)); }
	std::vector<int> Near; // everybody's closest house first, then everybody's second closest
	for (int32 Index = 0; Index < HousesAround; ++Index) { for (const TArray<int32>& List : Lists) { if (List.IsValidIndex(Index)) { Near.push_back(List[Index]); } } }
	// Nobody is forgotten while they stand in front of you, however far from home they are.
	for (const TPair<int32, TObjectPtr<ATownNpc>>& Next : Bodies)
	{
		const Town::Npc* Person = Sim.FindNpc(Next.Key);
		if (Person && Person->House >= 0 && IsValid(Next.Value) && IsNearPlayer(Next.Value->GetActorLocation(), 12000.0)) { Near.push_back(Person->House); }
	}
	for (int32 Doors = bArrived ? 24 : 3; Doors > 0 && Sim.FillStreets(Near, MostStrangers) > 0; --Doors) {}
	SyncBodies();
}

bool ATownGameMode::IsNearPlayer(const FVector& Spot, double Reach) const
{
	if (Eyes.Num() == 0) { return FVector::DistSquared2D(Spot, PlayerSpawn().GetLocation()) < FMath::Square(Reach); }
	for (const TPair<int32, FVector>& Next : Eyes) { if (FVector::DistSquared2D(Spot, Next.Value) < FMath::Square(Reach)) { return true; } }
	return false;
}

bool ATownGameMode::IsDowntown(const Town::Npc& Person) const
{
	if (Person.House < 0 || Person.Where != Town::Place::City) { return false; }
	const int32 Hour = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Hour();
	return Town::Luck::Scramble(Person.Id, Hour / 3, 700u) % 100u < 40u && FrontOf(Person.House).Size2D() < 45000.0;
}

void ATownGameMode::SpawnPeople(int32 Count)
{
	const ATownPlayer* Human = nullptr;
	for (TActorIterator<ATownPlayer> It(GetWorld()); It && !Human; ++It) { Human = *It; }
	if (!Human) { return; }
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const FRotator Facing(0.0, Human->GetActorRotation().Yaw, 0.0);
	const int32 People = FMath::Clamp(Count, 1, 40);
	for (int32 Index = 0; Index < People; ++Index)
	{
		const double Row = Index / 8, Column = Index % 8 - (FMath::Min(People, 8) - 1) / 2.0;
		Placed.Add(Sim.Arrive(Town::Role::Civilian), Human->GetActorLocation() + Facing.RotateVector(FVector(450.0 + 160.0 * Row, 110.0 * Column, 10.0)));
	}
	SyncBodies();
}

void ATownGameMode::StartUnrest(int32 Stage)
{
	GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().SkipToUnrest(static_cast<Town::UnrestStage>(FMath::Clamp(Stage, 0, static_cast<int32>(Town::UnrestStage::Count))));
	SyncPeople();
	for (TActorIterator<ATownPlayer> It(GetWorld()); It; ++It) { It->RefreshFromTown(); }
}

FVector ATownGameMode::SpotFor(const Town::Npc& Person, int32 Number, bool bDowntown) const
{
	if (const FVector* Spot = Person.House < 0 && Person.Where == Town::Place::City ? Placed.Find(Person.Id) : nullptr) { return *Spot; }
	if (bDowntown)
	{
		// Somewhere on the four blocks of 5th Avenue.
		const uint32 Where = Town::Luck::Scramble(Person.Id, GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Hour() / 3, 701u);
		return FVector(-9000.0 + static_cast<double>(Where % 18000u), Where / 18000u % 2u ? -1560.0 : 610.0, 110.0);
	}
	if (Person.Where == Town::Place::Jail || Person.Where == Town::Place::Prison)
	{
		return LockupSpot(Person.Where == Town::Place::Prison) + FVector(-500.0 + 250.0 * (Number % 5), -350.0 + 220.0 * (Number % 3), 0.0);
	}
	if (Person.Job == Town::Role::Soldier) { return ATownBarricades::GuardSpot(GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().GuardPost(Person.Id), Number); }
	if (Person.Where == Town::Place::Motel) { return FVector(112100.0 - 700.0 + 280.0 * (Number % 6), -221400.0 - 3200.0, 110.0); }
	if (Person.House >= 0) { return FrontOf(Person.House) + FVector(120.0 * (Number % 2), 0.0, 0.0); }
	// The clerk stands behind the counter; everyone else is spread along both sidewalks.
	return Person.Job == Town::Role::Clerk ? FVector(0.0, 1265.0, 105.0) : FVector(-1500.0 + 330.0 * (Number % 14), (Number % 2) ? -1560.0 : 610.0, 110.0);
}

void ATownGameMode::SyncInteriors()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	TSet<int32> Wanted;
	for (TActorIterator<ATownPlayer> It(GetWorld()); It; ++It)
	{
		const Town::Player* Human = Sim.FindPlayer(It->GetPersonId());
		if (Human && Human->Inside != -1) { Wanted.Add(Human->Inside); }
	}
	struct FRooms { ATownInterior::ELook Look; int32 Bought; int32 Fixed; };
	// Your own place shows what you bought for it. An empty house shows nothing but the work it needs.
	const auto RoomsOf = [&Sim](int32 House)
	{
		const bool bRunDown = Town::Sim::IsRunDown(House), bEmpty = Sim.IsVacant(House);
		FRooms Out = {bEmpty ? ATownInterior::ELook::Empty : ATownInterior::ELook::LivedIn, 0, bEmpty && bRunDown ? 0 : 0xff};
		for (const Town::Player& Human : Sim.Players())
		{
			const Town::Estate* Mine = Sim.EstateOf(Human.Id, House);
			if (Mine && bRunDown) { Out.Fixed = Mine->Fixed; }
			const bool bRooms = Human.Lives == static_cast<int>(Town::Home::Apartment) || Human.Lives == static_cast<int>(Town::Home::House);
			if (Human.Inside == House && bRooms && Sim.HomeNumber(Human.Id) == House) { Out.Look = ATownInterior::ELook::Yours; Out.Bought = Human.Furniture; }
		}
		return Out;
	};
	for (auto It = Interiors.CreateIterator(); It; ++It)
	{
		const FRooms Now = RoomsOf(It->Key);
		if (Wanted.Contains(It->Key) && IsValid(It->Value) && It->Value->Shows(Now.Look, Now.Bought, Now.Fixed)) { It->Value->ShowTaken(); Wanted.Remove(It->Key); continue; }
		if (IsValid(It->Value)) { It->Value->Destroy(); }
		It.RemoveCurrent();
	}
	for (const int32 House : Wanted)
	{
		const FRooms Now = RoomsOf(House);
		ATownInterior* Fresh = GetWorld()->SpawnActorDeferred<ATownInterior>(ATownInterior::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Fresh->Setup(House, Now.Look, Now.Bought, Now.Fixed);
		Fresh->FinishSpawning(FTransform::Identity);
		Interiors.Add(House, Fresh);
	}
}

void ATownGameMode::SyncDrops()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	if (const int32 Today = Sim.Hour() / 24; Today != DropDay)
	{
		DropDay = Today;
		for (const TObjectPtr<ATownDrop>& Old : Drops) { if (IsValid(Old)) { Old->Destroy(); } }
		Drops.Reset();
		// The same day always gives the same wallets, so loading a save doesn't bring them back. A few are always near downtown.
		FRandomStream Luck(Today * 7919 + 17);
		const TArray<int32> Houses = ClosestHouses(FVector::ZeroVector, 900);
		TSet<int32> Used;
		for (int32 Index = 0; Index < 14 && Houses.Num() > 0; ++Index)
		{
			const int32 House = Houses[Luck.RandRange(0, FMath::Min(Houses.Num(), Index < 5 ? 60 : 900) - 1)];
			const FVector Spot = HouseFront(House) + FVector(Luck.FRandRange(-350.f, 350.f), Luck.FRandRange(-350.f, 350.f), 0.f);
			if (Used.Contains(House)) { continue; }
			Used.Add(House);
			FHitResult Ground;
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Ground, Spot + FVector(0.0, 0.0, 60.0), Spot - FVector(0.0, 0.0, 400.0), ECC_Visibility);
			if (Ground.bStartPenetrating || (bHit && Ground.ImpactNormal.Z < 0.8)) { continue; } // inside a wall or a car
			ATownDrop* Fresh = GetWorld()->SpawnActor<ATownDrop>(ATownDrop::StaticClass(), FTransform(FRotator(0.0, Luck.FRandRange(0.f, 360.f), 0.0), FVector(Spot.X, Spot.Y, bHit ? Ground.ImpactPoint.Z + 2.0 : 4.0)));
			if (!Fresh) { continue; }
			Fresh->House = House;
			Drops.Add(Fresh);
		}
	}
	for (int32 Index = Drops.Num() - 1; Index >= 0; --Index)
	{
		if (IsValid(Drops[Index]) && !Sim.IsSearched(Town::StashKind::Wallet, Drops[Index]->House)) { continue; }
		if (IsValid(Drops[Index])) { Drops[Index]->Destroy(); }
		Drops.RemoveAt(Index);
	}
}

void ATownGameMode::SyncPeople()
{
	SyncDrops();
	SyncInteriors();
	if (Land) { Land->Sync(); }
	if (Sites) { Sites->Sync(); }
	if (Barricades) { Barricades->Sync(); }
	SyncBodies();
}

void ATownGameMode::SyncBodies()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	// Strangers from the far side of town aren't kept in memory, and neither are their bodies.
	for (auto It = Bodies.CreateIterator(); It; ++It)
	{
		if (Sim.FindNpc(It->Key)) { continue; }
		if (IsValid(It->Value)) { It->Value->Destroy(); }
		BodyPlaces.Remove(It->Key);
		It.RemoveCurrent();
	}
	int32 Number = 0;
	for (const Town::Npc& Person : Sim.Npcs())
	{
		++Number;
		TObjectPtr<ATownNpc>* Body = Bodies.Find(Person.Id);
		if (!Person.Alive)
		{
			// Bodies on the ground stay for a while. See ATownNpc::Fall.
			if (Body && IsValid(*Body) && !(*Body)->IsDown()) { (*Body)->Fall(); }
			continue;
		}
		// Someone at home, or held at a player's place, has a body only while a player is in there with them.
		int32 Room = -1;
		if (Person.HeldBy != Town::Nobody)
		{
			if (Sim.FindPlayer(Person.HeldBy)) { Room = Sim.HomeNumber(Person.HeldBy); }
		}
		else if (Sim.IsHome(Person.Id)) { Room = Person.House; }
		const bool bIndoors = Room != -1 && Interiors.Contains(Room);
		const bool bSleeping = Sim.IsSleeping(Person.Id) && !Sim.IsOut(Person.Id); // knocked out people stay where they fell
		constexpr uint8 AtHome = 100, InBed = 101, Downtown = 102, OnGuard = 111; // soldiers move when a road changes hands
		const uint8* PutIn = BodyPlaces.Find(Person.Id);
		const bool bBody = Body && IsValid(*Body);
		bool bDowntown = !bIndoors && IsDowntown(Person);
		// Nobody vanishes from in front of you because it's time for an errand.
		if (bBody && PutIn && (*PutIn == Downtown || *PutIn == static_cast<uint8>(Town::Place::City)) && Person.Where == Town::Place::City && IsNearPlayer((*Body)->GetActorLocation(), 8000.0)) { bDowntown = *PutIn == Downtown; }
		const uint8 Wanted = bIndoors ? (bSleeping ? InBed : AtHome) : bDowntown ? Downtown : Person.Job == Town::Role::Soldier && Person.Where == Town::Place::City ? static_cast<uint8>(OnGuard + Sim.GuardPost(Person.Id)) : static_cast<uint8>(Person.Where);
		const FTransform Spot(bIndoors ? ATownInterior::PersonSpot(Room, Number, bSleeping) : SpotFor(Person, Number, bDowntown));
		const bool bOut = Person.HeldBy == Town::Nobody && Person.Where != Town::Place::Home && Person.Where != Town::Place::SalesCenter && Person.Where != Town::Place::Away && !Sim.IsHome(Person.Id);
		// The people the town started with are always there. Everybody else needs a body only while somebody could see it.
		const bool bNear = Person.House < 0 || IsNearPlayer(bBody ? (*Body)->GetActorLocation() : Spot.GetLocation(), bBody ? 26000.0 : 20000.0);
		const bool bHere = bIndoors || (bOut && bNear);
		// On their way in: they walk off first, if you're there to see it.
		if (!bHere && bBody && bNear && Person.HeldBy == Town::Nobody && Person.House >= 0 && Sim.IsHome(Person.Id) && PutIn && *PutIn != AtHome && *PutIn != InBed && IsNearPlayer((*Body)->GetActorLocation(), 8000.0))
		{
			(*Body)->GoHome(FrontOf(Person.House));
			if (!(*Body)->HasLeft()) { continue; }
		}
		if (Body && (!bHere || !bBody || !PutIn || !(*PutIn == Wanted || (*PutIn == InBed && Wanted == AtHome))))
		{
			if (IsValid(*Body)) { (*Body)->Destroy(); }
			Bodies.Remove(Person.Id);
			Body = nullptr;
		}
		if (Body) { (*Body)->Setup(Person); } // a new job or a new name shows
		if (!bHere || Body) { continue; }

		ATownNpc* Fresh = GetWorld()->SpawnActorDeferred<ATownNpc>(ATownNpc::StaticClass(), Spot, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		Fresh->Setup(Person);
		Fresh->FinishSpawning(Spot);
		Bodies.Add(Person.Id, Fresh);
		BodyPlaces.Add(Person.Id, Wanted);
	}
}
