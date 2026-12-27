#include "NPC/TownNpc.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Core/TownPool.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "Player/TownPlayer.h"
#include "Player/TownTalkComponent.h"
#include "World/TownGameMode.h"
#include "World/TownLots.h"
#include "World/TownProps.h"
#include "World/TownSubsystem.h"

ATownNpc::ATownNpc()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	GetCharacterMovement()->MaxWalkSpeed = 180.f;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	bUseControllerRotationYaw = false;

	Figure = CreateDefaultSubobject<UTownFigure>(TEXT("Figure"));
	Figure->SetupAttachment(RootComponent);
	// Townspeople pass through each other, or two of them would block a shop door for good. Everything else still stops them.
	GetCapsuleComponent()->SetCollisionObjectType(ECC_Vehicle);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
}

void ATownNpc::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATownNpc, PersonName);
	DOREPLIFETIME(ATownNpc, LastLine);
	DOREPLIFETIME(ATownNpc, bDown);
	DOREPLIFETIME(ATownNpc, Looks);
	DOREPLIFETIME(ATownNpc, bLying);
}

void ATownNpc::Setup(const Town::Npc& Person)
{
	const FTownLooks Now = FTownLooks::Of(Person);
	const bool bChanged = Now != Looks;
	PersonId = Person.Id;
	PersonName = ToUnreal(Person.Name);
	Looks = Now;
	if (bChanged && HasActorBegunPlay()) { OnRep_Looks(); }
}

void ATownNpc::OnRep_Looks()
{
	const float Half = FMath::Max(60.f, static_cast<float>(Looks.Height) / 2.f), Taller = Half - GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	GetCapsuleComponent()->SetCapsuleSize(34.f, Half);
	if (HasAuthority() && Taller > 0.f) { SetActorLocation(GetActorLocation() + FVector(0.0, 0.0, Taller)); } // not into the floor
	Figure->Show(Looks);
}

void ATownNpc::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Looks();
	HomeSpot = WanderSpot = GetActorLocation();
	if (!HasAuthority()) { return; }
	const Town::Npc* Me = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().FindNpc(PersonId);
	if (!Me || Me->House < 0) { return; }
	for (const int32 House : ClosestHouses(HomeSpot, 7))
	{
		const FVector Front = FrontOf(House);
		if (House != Me->House && FVector::DistSquared2D(Front, HomeSpot) < FMath::Square(6000.0)) { Walks.Add(Front); }
	}
}

void ATownNpc::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bDown) { Figure->SetRelativeLocationAndRotation(FVector(0.0, 0.0, bLying ? 25.0 - Looks.Height / 2.0 : 0.0), bLying ? FRotator(90.0, 90.0, 0.0) : FRotator::ZeroRotator); }
	if (!bDown && !bLying && WasRecentlyRendered()) { Figure->Walk(static_cast<float>(GetVelocity().Size2D()), DeltaSeconds); }
	if (HasAuthority() && !bDown)
	{
		bLying = IsResting();
		if (!LastLine.IsEmpty() && !bThinking && GetWorld()->GetTimeSeconds() > LineUntil) { LastLine.Empty(); }
		Act(DeltaSeconds);
	}
}

bool ATownNpc::CanSee(const AActor* Other) const
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const Town::Npc* Me = Sim.FindNpc(PersonId);
	if (!Other || bDown || !Me || Sim.IsSleeping(PersonId)) { return false; }
	const FVector From = GetPawnViewLocation(), To = Other->GetActorLocation();
	double Sight = 2000.0 * FMath::Clamp(Town::LeanOf(*Me, Town::Bent::Notices), 0.6f, 1.4f); // some people see everything
	if (const ATownPlayer* Human = Cast<ATownPlayer>(Other)) { Sight *= Sim.SightFactor(Human->GetPersonId()); }
	if (FVector::DistSquared(From, To) > FMath::Square(Sight)) { return false; }
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(this);
	Query.AddIgnoredActor(Other);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Query);
}

Town::Reaction ATownNpc::ReactionTo(const ATownPlayer* Human) const
{
	const ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>();
	if (Mode && Mode->GetGrudgeAgainst(PersonId) == Human->GetPersonId()) { return Town::Reaction::Fight; }
	return GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().ReactTo(PersonId, Human->GetPersonId());
}

bool ATownNpc::IsResting() const
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	return Sim.IsOut(PersonId) || (Sim.IsSleeping(PersonId) && (!bHasDay || (Feet.IsDone() && !bLeaving))); // bedtime, but not there yet
}

void ATownNpc::Act(float DeltaSeconds)
{
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const Town::Npc* Me = Sim.FindNpc(PersonId);
	if (!Me || Me->HeldBy != Town::Nobody || IsResting()) { return; } // going nowhere
	const double Now = GetWorld()->GetTimeSeconds();
	ATownPlayer* Closest = nullptr;
	double Best = FMath::Square(1500.0);
	for (TActorIterator<ATownPlayer> It(GetWorld()); It; ++It)
	{
		const double Distance = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (Distance < Best && !(It->IsJailed() && (Is(Town::Role::Cop) || Is(Town::Role::Soldier))) && CanSee(*It)) { Best = Distance; Closest = *It; }
	}

	if (Closest && Sim.Spotted(Closest->GetPersonId(), PersonId))
	{
		Say(TEXT("Who's there? Get out of my house!"));
		Closest->RefreshFromTown();
	}
	const ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>();
	const Town::Reaction Mood = Closest ? ReactionTo(Closest) : Town::Reaction::Normal;
	const FVector ToPlayer = Closest ? (Closest->GetActorLocation() - GetActorLocation()) : FVector::ZeroVector;
	const double Distance = ToPlayer.Size2D();
	UCharacterMovementComponent* Legs = GetCharacterMovement();

	// In a conversation, or while somebody picks their pocket or bandages them: stay put, unless something worse is going on.
	const ATownPlayer* Partner = TalkingTo.Get();
	const Town::MiniGame* Game = Closest ? Sim.GameOf(Closest->GetPersonId()) : nullptr;
	if (!Partner && Game && Game->Who == PersonId && Town::IsAboutPerson(*Game)) { Partner = Closest; }
	if (Partner && Mood != Town::Reaction::Arrest && Mood != Town::Reaction::Fight)
	{
		const FRotator Facing(0.0, (Partner->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.0);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, 6.f));
		return;
	}

	const float Pace = Town::PaceOf(*Me);
	bStrayed = bStrayed || Mood == Town::Reaction::Arrest || Mood == Town::Reaction::Fight || (Mood == Town::Reaction::Flee && Distance < 900.0);
	switch (Mood)
	{
	case Town::Reaction::Arrest:
		Legs->MaxWalkSpeed = Mode && Mode->IsCrackdown() ? 520.f : 440.f; // the player runs at 480
		AddMovementInput(ToPlayer.GetSafeNormal2D());
		if (Distance < 130.0) { Closest->GetArrested(); Say(TEXT("You're under arrest.")); }
		return;
	case Town::Reaction::Fight:
		Legs->MaxWalkSpeed = 400.f * Pace;
		if (Distance > 110.0) { AddMovementInput(ToPlayer.GetSafeNormal2D()); }
		else if (Now > NextPunch) { NextPunch = Now + 1.2; Closest->TakeHit(this); }
		return;
	case Town::Reaction::Flee:
		if (Distance < 900.0)
		{
			Legs->MaxWalkSpeed = 380.f * Pace;
			AddMovementInput(-ToPlayer.GetSafeNormal2D());
			return;
		}
		break;
	default:
		break;
	}

	if (bHasDay)
	{
		if (Closest && Closest->GetFocus() == this) { return; } // they have your attention
		FollowDay(DeltaSeconds, Pace);
		return;
	}
	Legs->MaxWalkSpeed = 180.f * Pace;
	if (Closest && Distance < 250.0) { return; } // stand still while someone is talking to you
	if (LeaveBy > 0.0 && Sim.PlanOf(PersonId).At == Town::Site::Block) { LeaveBy = 0.0; } // something came up
	if (LeaveBy > 0.0) { WanderSpot = HomeSpot; }
	else if (Now > NextWander) { PickWander(*Me, Now); }
	const FVector Step = WanderSpot - GetActorLocation();
	if (Step.Size2D() <= 60.0) { NextWander = FMath::Min(NextWander, Now + 8.0); return; } // there. Look around for a moment
	AddMovementInput(Step.GetSafeNormal2D());
	if (Now < NextStuck) { return; }
	// A tree or a parked car in the way: give up and go somewhere else.
	if (LeaveBy <= 0.0 && FVector::DistSquared2D(GetActorLocation(), StuckSpot) < FMath::Square(40.0)) { WanderSpot = GetActorLocation(); NextWander = Now + 1.0; }
	StuckSpot = GetActorLocation();
	NextStuck = Now + 1.0;
}

void ATownNpc::PickWander(const Town::Npc& Me, double Now)
{
	NextWander = Now + FMath::FRandRange(3.0, 8.0);
	NextStuck = Now + 1.0;
	StuckSpot = FVector::ZeroVector;
	const bool bHome = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().IsHome(PersonId);
	const bool bGuard = Is(Town::Role::Soldier); // a post is a post
	if (!bHome && !bGuard && Walks.Num() > 0 && FMath::FRand() < 0.35f * Town::LeanOf(Me, Town::Bent::Roams))
	{
		WanderSpot = Walks[FMath::RandRange(0, Walks.Num() - 1)] + FVector(FMath::FRandRange(-200.0, 200.0), FMath::FRandRange(-200.0, 200.0), 0.0);
		NextWander = Now + FVector::Dist2D(WanderSpot, GetActorLocation()) / 120.0;
		return;
	}
	const bool bStreet = !bHome && Me.House >= 0 && Me.Where == Town::Place::City && Walks.Num() == 0; // up and down the sidewalk, which runs east
	const double Range = Is(Town::Role::Clerk) || bGuard ? 120.0 : bHome ? 150.0 : bStreet ? 1500.0 : 500.0;
	WanderSpot = HomeSpot + FVector(FMath::FRandRange(-Range, Range), FMath::FRandRange(-Range, Range) * (bStreet ? 0.06 : 0.5), 0.0);
	if (bStreet) { NextWander = Now + FVector::Dist2D(WanderSpot, GetActorLocation()) / 120.0; }
}

void ATownNpc::GoHome(const FVector& Door)
{
	if (LeaveBy > 0.0) { return; }
	HomeSpot = Door;
	LeaveBy = GetWorld()->GetTimeSeconds() + 45.0;
}

bool ATownNpc::HasLeft() const
{
	if (LeaveBy <= 0.0 || TalkingTo.IsValid()) { return false; }
	return GetWorld()->GetTimeSeconds() > LeaveBy || FVector::DistSquared2D(GetActorLocation(), HomeSpot) < FMath::Square(150.0);
}

// Out and about

void ATownNpc::StartFrom(const std::vector<Town::GroundPoint>& Way, float InFacing, bool bInStrolls)
{
	bHasDay = true;
	bStrolls = bInStrolls;
	FaceTo = InFacing;
	Destination = Way;
	Feet.PutAt(Way);
}

void ATownNpc::WalkTo(const std::vector<Town::GroundPoint>& Way, float InFacing, bool bInStrolls)
{
	const FVector Here = GetActorLocation();
	bHasDay = true;
	bLeaving = false;
	bStrolls = bInStrolls;
	FaceTo = InFacing;
	Destination = Way;
	Feet.Go({static_cast<float>(Here.X), static_cast<float>(Here.Y)}, Way, PersonId);
	StuckSince = GetWorld()->GetTimeSeconds();
	ClosestYet = TNumericLimits<double>::Max();
}

void ATownNpc::Leave(const std::vector<Town::GroundPoint>& Way)
{
	WalkTo(Way, 0.f, false);
	bLeaving = true;
	SlipBy = 0.0; // through the front door, so there is nothing odd about it
}

void ATownNpc::SlipAway()
{
	bLeaving = true;
	bStrolls = false;
	SlipBy = GetWorld()->GetTimeSeconds() + 30.0;
}

bool ATownNpc::IsWatched(const Town::GroundPoint& Where) const
{
	const FVector Spot(Where.X, Where.Y, GetActorLocation().Z);
	for (TActorIterator<ATownPlayer> It(GetWorld()); It; ++It)
	{
		const FVector Eyes = It->GetPawnViewLocation();
		const double Away = FVector::Dist(Eyes, Spot);
		if (Away > 7000.0) { continue; }
		if (Away < 2000.0) { return true; }
		FCollisionQueryParams Query;
		Query.AddIgnoredActor(this);
		Query.AddIgnoredActor(*It);
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eyes, Spot, ECC_Visibility, Query)) { return true; }
	}
	return false;
}

void ATownNpc::StepTo(const Town::GroundPoint& Where)
{
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(this);
	FHitResult Ground;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Ground, FVector(Where.X, Where.Y, 150.0), FVector(Where.X, Where.Y, -200.0), ECC_Visibility, Query);
	const double Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	SetActorLocation(FVector(Where.X, Where.Y, (bHit ? Ground.ImpactPoint.Z : 12.0) + Half + 3.0), false, nullptr, ETeleportType::TeleportPhysics);
	StuckSince = GetWorld()->GetTimeSeconds();
	ClosestYet = TNumericLimits<double>::Max();
}

void ATownNpc::FollowDay(float DeltaSeconds, float Pace)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Here = GetActorLocation();
	const Town::GroundPoint Spot = {static_cast<float>(Here.X), static_cast<float>(Here.Y)};
	const bool bOnStreet = Here.Y > -1700.0 && Here.Y < 750.0 && FMath::Abs(Here.X) < 21000.0;
	if (bStrayed)
	{
		bStrayed = false;
		StuckSince = Now;
		ClosestYet = TNumericLimits<double>::Max();
		if (bOnStreet) { Feet = Town::Walker(); Feet.Go(Spot, Destination, PersonId); }
	}

	const bool bArrived = Feet.IsDone();
	const Town::GroundPoint Goal = Feet.Target();
	const FVector Step(Goal.X - Here.X, Goal.Y - Here.Y, 0.0);
	const double Left = Step.Size2D();
	if (bArrived && Left < 60.0)
	{
		if (bLeaving) { if (Now >= SlipBy || !IsWatched(Spot)) { Destroy(); } return; }
		if (bStrolls && Now > NextWander)
		{
			NextWander = Now + FMath::FRandRange(4.0, 16.0); // look in a window, then on to the next
			Destination = {Town::BeatSpot(PersonId, ++Leg)};
			Feet.Go(Spot, Destination, PersonId);
			StuckSince = Now;
			ClosestYet = TNumericLimits<double>::Max();
			return;
		}
		if (!bStrolls) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.0, FaceTo, 0.0), DeltaSeconds, 4.f)); }
		return;
	}
	if (!bArrived && Left < 20.0)
	{
		Feet.Reached();
		StuckSince = Now;
		ClosestYet = TNumericLimits<double>::Max();
		return;
	}
	// An hour goes by in under a minute, and nobody can cross town that fast. So whoever isn't being watched skips ahead.
	if (Now > NextSkip)
	{
		NextSkip = Now + 0.25;
		if (!IsWatched(Spot) && !IsWatched(Goal))
		{
			StepTo(Goal);
			Feet.Reached();
			return;
		}
	}
	if (Left < ClosestYet - 5.0) { ClosestYet = Left; StuckSince = Now; }
	const double Stuck = Now - StuckSince;
	// The burger place has a kitchen with no way in but over the counter. Anything else in the way gets a while to move.
	if (Stuck > (Left < 350.0 ? 2.0 : 8.0))
	{
		StepTo(Goal);
		Feet.Reached();
		return;
	}
	GetCharacterMovement()->MaxWalkSpeed = 215.f * Pace;
	const FVector Ahead = Step.GetSafeNormal2D();
	AddMovementInput(Stuck > 0.7 ? (Ahead + FVector(-Ahead.Y, Ahead.X, 0.0)).GetSafeNormal2D() : Ahead); // around whoever is standing there
}

void ATownNpc::Say(const FString& Line)
{
	LastLine = Line;
	LineUntil = GetWorld()->GetTimeSeconds() + 5.0 + Line.Len() * 0.05;
}

void ATownNpc::BeginTalk(ATownPlayer* Speaker)
{
	if (bDown || !Speaker) { return; }
	TalkingTo = Speaker;
	FTownChat& Chat = Chats.FindOrAdd(Speaker->GetPersonId());
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	Say(ToUnreal(Town::OpenTalk(Sim, PersonId, Speaker->GetPersonId(), Chat.Mind)));
	// The AI expects the player to go first.
	Chat.Lines.Reset();
	Chat.Lines.Add({true, TEXT("(walks up to you)")});
	Chat.Lines.Add({false, LastLine});
	Speaker->GetTalk()->HostAddLine(this, false, LastLine);
}

void ATownNpc::EndTalk(const ATownPlayer* Speaker)
{
	if (TalkingTo.Get() == Speaker) { TalkingTo.Reset(); }
}

void ATownNpc::HearFrom(ATownPlayer* Speaker, const FString& Line)
{
	if (bDown || bThinking || !Speaker) { return; }
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	Sim.WakeUp(PersonId);
	const std::string Clean = Town::TrimForPrompt(FromUnreal(Line));
	const int32 SpeakerId = Speaker->GetPersonId();
	FTownChat& Chat = Chats.FindOrAdd(SpeakerId);
	Chat.Lines.Add({true, ToUnreal(Clean)});
	while (Chat.Lines.Num() > 13) { Chat.Lines.RemoveAt(0, 2); } // drop whole exchanges, so it always starts with the player

	bThinking = true;
	Speaker->GetTalk()->HostAddLine(this, true, ToUnreal(Clean));
	// The town works out the answer itself. An AI, if there is one, only puts it into better words.
	const Town::TalkResult Answer = Town::HearLine(Sim, PersonId, SpeakerId, Chat.Mind, Clean);
	Say(TEXT("..."));
	const FString Prompt = ToUnreal(Town::BuildNpcPrompt(Sim, PersonId, SpeakerId, &Answer));
	const TWeakObjectPtr<ATownNpc> Self(this);
	const TWeakObjectPtr<ATownPlayer> Human(Speaker);
	GetGameInstance()->GetSubsystem<UTownAiSubsystem>()->Ask(Prompt, Chat.Lines, [Self, Human, Answer, Clean, SpeakerId](const FTownAiReply& Reply)
	{
		ATownNpc* Me = Self.Get();
		if (!Me) { return; }
		Me->bThinking = false;
		if (Me->bDown) { return; }
		Town::Sim& Brain = Me->GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();

		const Town::TalkResult Result = Reply.bOk ? Town::UseWording(Brain, Me->PersonId, Answer, Clean, FromUnreal(Reply.Say), FromUnreal(Reply.Tone)) : Answer;
		std::vector<Town::PersonId> Seen;
		if (const ATownGameMode* Mode = Me->GetWorld()->GetAuthGameMode<ATownGameMode>())
		{
			if (Human.IsValid()) { Seen = Mode->WitnessesOf(Human.Get()); }
		}
		Town::ApplyTone(Brain, Me->PersonId, SpeakerId, Result.PlayerTone, Seen);
		if (Result.PlayerTone == "kind" || Result.PlayerTone == "neutral") { Brain.HadTalk(SpeakerId, Me->PersonId); }
		Me->Say(ToUnreal(Result.Say));
		Me->Chats.FindOrAdd(SpeakerId).Lines.Add({false, Me->LastLine});
		if (Human.IsValid())
		{
			Human->GetTalk()->HostAddLine(Me, false, Me->LastLine);
			Human->RefreshFromTown();
		}
	});
}

// The town works out what the punch does to them. This only shows it.
void ATownNpc::TakeHit(ATownPlayer* Attacker, Town::BodyPart Where)
{
	const ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>();
	if (bDown || !Attacker || !Mode) { return; }
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const bool bWasOut = Sim.IsOut(PersonId);
	const Town::HitReport Done = Sim.Punch(Attacker->GetPersonId(), PersonId, Where, Mode->WitnessesOf(Attacker));
	if (Done.bDead) { Attacker->ClientNotice(PersonName + TEXT(" is dead.")); }
	else if (Sim.IsOut(PersonId) && !bWasOut) { Attacker->ClientNotice(PersonName + TEXT(" goes down and doesn't get up.")); }
	else if (!Done.Text.empty()) { Attacker->ClientNotice(PersonName + TEXT(" has ") + ToUnreal(Done.Text) + TEXT(".")); }
	Attacker->RefreshFromTown();
	if (Done.bDead) { Fall(); }
}

void ATownNpc::Fall()
{
	bDown = true;
	LastLine.Empty();
	OnRep_Down();
	SetLifeSpan(120.f);
}

void ATownNpc::OnRep_Down()
{
	if (!bDown) { return; }
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Figure->SetRelativeLocationAndRotation(FVector(0.0, 0.0, 15.0 - Looks.Height / 2.0), FRotator(90.0, 0.0, 0.0));
}
