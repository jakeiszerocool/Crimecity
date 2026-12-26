#include "Player/TownPlayComponent.h"
#include "Core/TownSim.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Player/TownPlayer.h"
#include "UI/TownHud.h"
#include "World/TownGameMode.h"
#include "World/TownSubsystem.h"

void FTownGame::FromBrain(const Town::MiniGame& From)
{
	Kind = static_cast<int32>(From.Kind);
	Seed = static_cast<int32>(From.Seed);
	Number = From.Number;
	Turn = From.Turn;
	bActive = From.Active;
	bWon = From.Won;
	bGood = From.Good;
	Skill = From.Skill;
	Round = From.Round;
	Rounds = From.Rounds;
	Misses = From.Misses;
	MaxMisses = From.MaxMisses;
	Feel = From.Feel;
	At = From.At;
	Dirty = static_cast<int32>(From.Dirty);
	Moves = From.Moves;
}

Town::MiniGame FTownGame::ToBrain() const
{
	Town::MiniGame Out(static_cast<Town::GameKind>(FMath::Clamp(Kind, 0, static_cast<int32>(Town::GameKind::Count) - 1)), static_cast<unsigned>(Seed));
	Out.Skill = Skill;
	Out.Round = Round;
	Out.Rounds = Rounds;
	Out.At = At;
	Out.Dirty = static_cast<unsigned>(Dirty);
	Out.Moves = Moves;
	return Out;
}

UTownPlayComponent::UTownPlayComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UTownPlayComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UTownPlayComponent, Game, COND_OwnerOnly);
}

void UTownPlayComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ATownPlayer* Me = Cast<ATownPlayer>(GetOwner());
	if (!Me) { return; }
	if (Me->HasAuthority()) { HostRefresh(); }
	if (!Me->IsLocallyControlled() || !Game.bActive || Game.Number == ShownNumber) { return; }
	const APlayerController* Human = Cast<APlayerController>(Me->GetController());
	if (ATownHud* Hud = Human ? Cast<ATownHud>(Human->GetHUD()) : nullptr)
	{
		ShownNumber = Game.Number;
		Hud->OpenPlay();
	}
}

void UTownPlayComponent::HostRefresh()
{
	const ATownPlayer* Me = Cast<ATownPlayer>(GetOwner());
	const Town::Sim& Sim = GetWorld()->GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const Town::Player* Human = Sim.FindPlayer(Me->GetPersonId());
	if (!Human) { return; }
	const bool bActive = Sim.GameOf(Human->Id) != nullptr; // being arrested or passing out ends it too
	if (Game.Number != Human->Game.Number || Game.Turn != Human->Game.Turn || Game.bActive != bActive)
	{
		Game.FromBrain(Human->Game);
		Game.bActive = bActive;
	}
	if (TimedNumber != Game.Number || TimedRound != Game.Round)
	{
		TimedNumber = Game.Number;
		TimedRound = Game.Round;
		RoundStart = GetWorld()->GetTimeSeconds();
	}
}

void UTownPlayComponent::Move(int32 Choice, float Value) { if (Game.bActive) { ServerMove(Game.Number, Game.Turn, Choice, Value); } }
void UTownPlayComponent::Settle(bool bSkillDecides) { if (Game.bActive) { ServerSettle(Game.Number, bSkillDecides); } }

void UTownPlayComponent::ServerMove_Implementation(int32 Number, int32 Turn, int32 Choice, float Value)
{
	const ATownPlayer* Me = Cast<ATownPlayer>(GetOwner());
	HostRefresh();
	if (!Me || !Game.bActive || Number != Game.Number || Turn != Game.Turn || !FMath::IsFinite(Value)) { return; }
	// The player's own clock is what they were looking at, so it counts, but only as far as it agrees with the host's.
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - RoundStart);
	Town::GameMove Next;
	Next.Choice = Choice;
	Next.Value = Value;
	switch (Town::StyleOf(static_cast<Town::GameKind>(Game.Kind)))
	{
	case Town::GameStyle::Meter: Next.Value = FMath::Clamp(Value, Elapsed - 0.35f, Elapsed + 0.35f); break;
	case Town::GameStyle::Pick: Next.Value = FMath::Clamp(Value, 0.f, Elapsed + 0.35f); break;
	default: break;
	}
	HostDone(GetWorld()->GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().PlayMove(Me->GetPersonId(), Me->LookAround(), Next));
}

void UTownPlayComponent::ServerSettle_Implementation(int32 Number, bool bSkillDecides)
{
	const ATownPlayer* Me = Cast<ATownPlayer>(GetOwner());
	HostRefresh();
	if (!Me || !Game.bActive || Number != Game.Number) { return; }
	HostDone(GetWorld()->GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Do(Me->GetPersonId(), Me->LookAround(),
		bSkillDecides ? Town::Act::LetSkillDecide : Town::Act::StopGame, 0));
}

void UTownPlayComponent::HostDone(const std::string& Line)
{
	HostRefresh();
	if (Game.bActive) { return; }
	ATownPlayer* Me = Cast<ATownPlayer>(GetOwner());
	Me->RefreshFromTown();
	if (!Line.empty()) { Me->ClientNotice(ToUnreal(Line)); }
	if (ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>()) { Mode->SyncPeople(); Mode->SetClockSpeed(); }
}
