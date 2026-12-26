#include "NPC/TownNpc.h"
#include "AIController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Player/TownPlayer.h"
#include "Player/TownTalkComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "World/TownGameMode.h"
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

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Shape(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Paint(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetStaticMesh(Shape.Object);
	Body->SetMaterial(0, Paint.Object);
	Body->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.7f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 125.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(22.f);
}

void ATownNpc::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATownNpc, PersonName);
	DOREPLIFETIME(ATownNpc, LastLine);
	DOREPLIFETIME(ATownNpc, bDown);
	DOREPLIFETIME(ATownNpc, JobIndex);
	DOREPLIFETIME(ATownNpc, bLying);
}

void ATownNpc::Setup(int32 InPersonId, const FString& InName, Town::Role InJob)
{
	PersonId = InPersonId;
	PersonName = InName;
	JobIndex = static_cast<uint8>(InJob);
}

void ATownNpc::BeginPlay()
{
	Super::BeginPlay();
	HomeSpot = WanderSpot = GetActorLocation();
	const FLinearColor Colors[] = {FLinearColor(0.5f, 0.5f, 0.5f), FLinearColor(0.1f, 0.6f, 0.2f), FLinearColor(0.05f, 0.15f, 0.8f), FLinearColor(0.6f, 0.05f, 0.05f), FLinearColor(0.9f, 0.4f, 0.05f), FLinearColor(0.15f, 0.2f, 0.3f)};
	if (UMaterialInstanceDynamic* Paint = Body->CreateDynamicMaterialInstance(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), Colors[FMath::Clamp<int32>(JobIndex, 0, static_cast<int32>(UE_ARRAY_COUNT(Colors)) - 1)]);
	}
}

void ATownNpc::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Label->SetText(FText::FromString(LastLine.IsEmpty() ? PersonName : PersonName + TEXT(":<br>") + LastLine));
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Label->SetWorldRotation((Camera->GetCameraLocation() - Label->GetComponentLocation()).Rotation());
	}
	if (!bDown) { Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, bLying ? -58.f : 0.f), bLying ? FRotator(90.f, 90.f, 0.f) : FRotator::ZeroRotator); }
	if (HasAuthority() && !bDown)
	{
		bLying = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().IsSleeping(PersonId);
		if (!LastLine.IsEmpty() && !bThinking && GetWorld()->GetTimeSeconds() > LineUntil) { LastLine.Empty(); }
		Act(DeltaSeconds);
	}
}

bool ATownNpc::CanSee(const AActor* Other) const
{
	if (!Other || bDown || GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().IsSleeping(PersonId)) { return false; }
	const FVector From = GetPawnViewLocation(), To = Other->GetActorLocation();
	double Sight = 2000.0;
	if (const ATownPlayer* Human = Cast<ATownPlayer>(Other)) { Sight *= GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().SightFactor(Human->GetPersonId()); }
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

void ATownNpc::Act(float DeltaSeconds)
{
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const Town::Npc* Me = Sim.FindNpc(PersonId);
	if (!Me || Me->HeldBy != Town::Nobody || Sim.IsSleeping(PersonId)) { return; } // going nowhere
	const double Now = GetWorld()->GetTimeSeconds();
	ATownPlayer* Closest = nullptr;
	double Best = FMath::Square(1500.0);
	for (TActorIterator<ATownPlayer> It(GetWorld()); It; ++It)
	{
		const double Distance = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (Distance < Best && !(It->IsJailed() && JobIndex == static_cast<uint8>(Town::Role::Cop)) && CanSee(*It)) { Best = Distance; Closest = *It; }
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

	// In a conversation: stay put and look at them, unless something worse is going on.
	if (const ATownPlayer* Partner = TalkingTo.Get(); Partner && Mood != Town::Reaction::Arrest && Mood != Town::Reaction::Fight)
	{
		const FRotator Facing(0.0, (Partner->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.0);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, 6.f));
		return;
	}

	switch (Mood)
	{
	case Town::Reaction::Arrest:
		Legs->MaxWalkSpeed = Mode && Mode->IsCrackdown() ? 520.f : 440.f; // the player runs at 480
		AddMovementInput(ToPlayer.GetSafeNormal2D());
		if (Distance < 130.0) { Closest->GetArrested(); Say(TEXT("You're under arrest.")); }
		return;
	case Town::Reaction::Fight:
		Legs->MaxWalkSpeed = 400.f;
		if (Distance > 110.0) { AddMovementInput(ToPlayer.GetSafeNormal2D()); }
		else if (Now > NextPunch) { NextPunch = Now + 1.2; Closest->TakeHit(20); }
		return;
	case Town::Reaction::Flee:
		if (Distance < 900.0)
		{
			Legs->MaxWalkSpeed = 380.f;
			AddMovementInput(-ToPlayer.GetSafeNormal2D());
			return;
		}
		break;
	default:
		break;
	}

	Legs->MaxWalkSpeed = 180.f;
	if (Closest && Distance < 250.0) { return; } // stand still while someone is talking to you
	if (Now > NextWander)
	{
		NextWander = Now + FMath::FRandRange(3.0, 8.0);
		const double Range = JobIndex == static_cast<uint8>(Town::Role::Clerk) ? 120.0 : Sim.IsHome(PersonId) ? 150.0 : 500.0;
		WanderSpot = HomeSpot + FVector(FMath::FRandRange(-Range, Range), FMath::FRandRange(-Range, Range) * 0.5, 0.0);
	}
	const FVector Step = WanderSpot - GetActorLocation();
	if (Step.Size2D() > 60.0) { AddMovementInput(Step.GetSafeNormal2D()); }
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

void ATownNpc::TakeHit(ATownPlayer* Attacker)
{
	const ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>();
	if (bDown || !Attacker || !Mode) { return; }
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	Sim.WakeUp(PersonId);
	const std::vector<Town::PersonId> Seen = Mode->WitnessesOf(Attacker);
	const Town::Npc* Me = Sim.FindNpc(PersonId);
	const Town::Place Here = Me ? Me->Where : Town::Place::City;
	Health -= Sim.PunchDamage(Attacker->GetPersonId());
	if (Health <= 0)
	{
		Sim.Commit(Town::Deed::Kill, Attacker->GetPersonId(), PersonId, Here, Seen);
		Attacker->RefreshFromTown();
		bDown = true;
		LastLine.Empty();
		OnRep_Down();
		SetLifeSpan(120.f);
		return;
	}
	// One beating is one memory, not one per punch.
	if (LastHurtHour != Sim.Hour() || LastHurtBy != Attacker->GetPersonId())
	{
		LastHurtHour = Sim.Hour();
		LastHurtBy = Attacker->GetPersonId();
		Sim.Commit(Town::Deed::Hurt, LastHurtBy, PersonId, Here, Seen);
		Attacker->RefreshFromTown();
	}
}

void ATownNpc::OnRep_Down()
{
	if (!bDown) { return; }
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	Body->SetRelativeLocation(FVector(0.f, 0.f, -60.f));
}
