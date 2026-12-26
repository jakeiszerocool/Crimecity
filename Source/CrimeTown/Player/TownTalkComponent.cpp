#include "Player/TownTalkComponent.h"
#include "Core/TownMind.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "NPC/TownNpc.h"
#include "Net/UnrealNetwork.h"
#include "Player/TownPlayer.h"
#include "World/TownSubsystem.h"

UTownTalkComponent::UTownTalkComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
	SetIsReplicatedByDefault(true);
}

void UTownTalkComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UTownTalkComponent, Person, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTownTalkComponent, Lines, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTownTalkComponent, Suggestions, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTownTalkComponent, Mood, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTownTalkComponent, bThinking, COND_OwnerOnly);
}

void UTownTalkComponent::Start(ATownNpc* Who) { if (Who) { ServerStart(Who); } }
void UTownTalkComponent::SayLine(const FString& Line) { if (!Line.TrimStartAndEnd().IsEmpty()) { ServerSay(Line.TrimStartAndEnd().Left(300)); } }
void UTownTalkComponent::Stop() { ServerStop(); }

bool UTownTalkComponent::CanTalkTo(const ATownNpc* Who, double Reach) const
{
	const ATownPlayer* Me = Cast<ATownPlayer>(GetOwner());
	if (!Me || !IsValid(Who) || Who->IsDown() || Me->IsAsleep()) { return false; }
	if (GetWorld()->GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().IsSleeping(Who->GetPersonId())) { return false; }
	return FVector::DistSquared(Who->GetActorLocation(), Me->GetActorLocation()) < FMath::Square(Reach);
}

void UTownTalkComponent::ServerStart_Implementation(ATownNpc* Who)
{
	if (Who == Person || !CanTalkTo(Who, 300.0)) { return; }
	HostEnd();
	Lines.Reset();
	Person = Who;
	Who->BeginTalk(Cast<ATownPlayer>(GetOwner()));
	HostRefresh();
}

void UTownTalkComponent::ServerSay_Implementation(const FString& Line)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Person || Line.Len() > 300 || Now < NextLine || Person->IsThinking() || !CanTalkTo(Person, 450.0)) { return; }
	NextLine = Now + 0.4;
	Person->HearFrom(Cast<ATownPlayer>(GetOwner()), Line);
}

void UTownTalkComponent::ServerStop_Implementation() { HostEnd(); }

void UTownTalkComponent::HostAddLine(ATownNpc* Who, bool bFromPlayer, const FString& Text)
{
	if (!Who || Who != Person) { return; }
	FTownTalkLine Fresh;
	Fresh.bFromPlayer = bFromPlayer;
	Fresh.Text = Text;
	Lines.Add(Fresh);
	while (Lines.Num() > 40) { Lines.RemoveAt(0); }
	HostRefresh();
}

void UTownTalkComponent::HostRefresh()
{
	const ATownPlayer* Me = Cast<ATownPlayer>(GetOwner());
	Suggestions.Reset();
	bThinking = Person && Person->IsThinking();
	if (Person && Me)
	{
		const Town::Sim& Sim = GetWorld()->GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
		Mood = ToUnreal(Town::MoodText(Sim, Person->GetPersonId(), Me->GetPersonId()));
		if (!bThinking)
		{
			for (const std::string& Idea : Town::SuggestLines(Sim, Person->GetPersonId(), Me->GetPersonId(), Person->GetTalkState(Me->GetPersonId()))) { Suggestions.Add(ToUnreal(Idea)); }
		}
	}
	OnChanged.Broadcast(); // the host's own screen gets no replication callbacks
}

void UTownTalkComponent::HostEnd()
{
	if (!Person) { return; }
	if (IsValid(Person)) { Person->EndTalk(Cast<ATownPlayer>(GetOwner())); }
	Person = nullptr;
	HostRefresh();
}

void UTownTalkComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ATownPlayer* Me = Cast<ATownPlayer>(GetOwner());
	if (!Me || !Me->HasAuthority() || !Person) { return; }
	if (!CanTalkTo(Person, 450.0)) { HostEnd(); return; }
	const Town::Reaction Feeling = Person->ReactionTo(Me);
	if (!Person->IsThinking() && (Feeling == Town::Reaction::Fight || Feeling == Town::Reaction::Arrest)) { HostEnd(); return; }
	if (bThinking != Person->IsThinking()) { HostRefresh(); }
}

void UTownTalkComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	const AActor* Me = GetOwner();
	if (Me && Me->HasAuthority() && IsValid(Person)) { Person->EndTalk(Cast<ATownPlayer>(GetOwner())); }
	Person = nullptr;
	Super::EndPlay(EndPlayReason);
}
