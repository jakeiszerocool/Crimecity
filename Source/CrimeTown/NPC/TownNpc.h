#pragma once
#include "CoreMinimal.h"
#include "AI/TownAiSubsystem.h"
#include "Core/TownMind.h"
#include "GameFramework/Character.h"
#include "TownNpc.generated.h"

class ATownPlayer;
class UTextRenderComponent;

// A body for one person in the town. What they know and feel lives in the brain, not here.
UCLASS()
class ATownNpc : public ACharacter
{
	GENERATED_BODY()

public:
	ATownNpc();
	void Setup(int32 InPersonId, const FString& InName, Town::Role InJob);
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	int32 GetPersonId() const { return PersonId; }
	const FString& GetPersonName() const { return PersonName; }
	const FString& GetLastLine() const { return LastLine; }
	bool IsDown() const { return bDown; }
	bool CanSee(const AActor* Other) const;

	// Host only
	void BeginTalk(ATownPlayer* Speaker); // stands still, faces them and says something first
	void EndTalk(const ATownPlayer* Speaker);
	void HearFrom(ATownPlayer* Speaker, const FString& Line);
	bool IsThinking() const { return bThinking; }
	Town::Reaction ReactionTo(const ATownPlayer* Human) const;
	const Town::TalkState& GetTalkState(int32 SpeakerId) { return Chats.FindOrAdd(SpeakerId).Mind; }
	void TakeHit(ATownPlayer* Attacker);

private:
	void Say(const FString& Line);
	void Act(float DeltaSeconds);

	UPROPERTY(Replicated) FString PersonName;
	UPROPERTY(Replicated) FString LastLine;
	UPROPERTY(ReplicatedUsing = OnRep_Down) bool bDown = false;
	UPROPERTY(Replicated) uint8 JobIndex = 0;
	UPROPERTY(Replicated) bool bLying = false; // asleep in bed
	UFUNCTION() void OnRep_Down();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Label;

	struct FTownChat
	{
		TArray<FTownChatLine> Lines; // the last few, for the AI
		Town::TalkState Mind;        // where the conversation stands
	};
	TMap<int32, FTownChat> Chats;    // per player
	TWeakObjectPtr<ATownPlayer> TalkingTo;
	FVector HomeSpot = FVector::ZeroVector;
	FVector WanderSpot = FVector::ZeroVector;
	double NextWander = 0.0;
	double NextPunch = 0.0;
	double LineUntil = 0.0;
	int32 PersonId = -1;
	int32 Health = 100;
	int32 LastHurtHour = -1;
	int32 LastHurtBy = -1;
	bool bThinking = false;
};
