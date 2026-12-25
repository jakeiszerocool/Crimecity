#include "World/TownGameMode.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NPC/TownNpc.h"
#include "Player/TownPlayer.h"
#include "TimerManager.h"
#include "UI/TownHud.h"
#include "World/TownGameState.h"
#include "World/TownProps.h"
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
	SyncPeople();
	Super::StartPlay();
	GetWorldTimerManager().SetTimer(Clock, this, &ATownGameMode::PassHour, SecondsPerHour, true);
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
	Sim.AdvanceHour();

	ATownGameState* State = GetGameState<ATownGameState>();
	Town::WorldEvent Event;
	if (Sim.Direct(Event))
	{
		if (Event.What == Town::WorldEvent::Kind::Crackdown) { CrackdownUntil = Sim.Hour() + 12; }
		if (Event.What == Town::WorldEvent::Kind::Revenge) { Grudges.Add(Event.Who, Event.Against); }
		if (State) { State->News = ToUnreal(Event.Text); }
	}
	if (State) { State->TownHour = Sim.Hour(); }
	SyncPeople();
	TownData->SaveTown();
}

void ATownGameMode::SyncPeople()
{
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	int32 Index = 0;
	for (const Town::Npc& Person : Sim.Npcs())
	{
		++Index;
		const bool bHere = Person.Alive && Person.Where == Town::Place::City;
		TObjectPtr<ATownNpc>* Body = Bodies.Find(Person.Id);
		if (!bHere)
		{
			if (Body && IsValid(*Body) && Person.Alive) { (*Body)->Destroy(); }
			if (Body && Person.Alive) { Bodies.Remove(Person.Id); }
			continue;
		}
		if (Body && IsValid(*Body)) { continue; }

		// The clerk stands behind the counter; everyone else is spread along both sidewalks.
		const FVector Spot = Person.Job == Town::Role::Clerk ? FVector(0.f, 1265.f, 105.f)
			: FVector(-1500.f + 330.f * Index, (Index % 2) ? -1560.f : 610.f, 110.f);
		ATownNpc* Fresh = GetWorld()->SpawnActorDeferred<ATownNpc>(ATownNpc::StaticClass(), FTransform(Spot), nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		Fresh->Setup(Person.Id, ToUnreal(Person.Name), Person.Job);
		Fresh->FinishSpawning(FTransform(Spot));
		Bodies.Add(Person.Id, Fresh);
	}
}
