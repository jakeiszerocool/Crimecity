#pragma once
#include "CoreMinimal.h"
#include "AI/TownAiSubsystem.h"
#include "Core/TownMind.h"
#include "Core/TownRoutine.h"
#include "GameFramework/Character.h"
#include "NPC/TownFigure.h"
#include "TownNpc.generated.h"

class ATownPlayer;

// A body for one person in the town. What they know and feel lives in the brain, not here.
UCLASS()
class ATownNpc : public ACharacter
{
	GENERATED_BODY()

public:
	ATownNpc();
	void Setup(const Town::Npc& Person); // again whenever their name, job or build changes
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	int32 GetPersonId() const { return PersonId; }
	const FString& GetPersonName() const { return PersonName; }
	const FString& GetLastLine() const { return LastLine; }
	bool IsDown() const { return bDown; }   // dead
	bool IsLying() const { return bLying; } // asleep or knocked out
	bool CanSee(const AActor* Other) const;

	// Host only
	void BeginTalk(ATownPlayer* Speaker); // stands still, faces them and says something first
	void EndTalk(const ATownPlayer* Speaker);
	void HearFrom(ATownPlayer* Speaker, const FString& Line);
	bool IsThinking() const { return bThinking; }
	Town::Reaction ReactionTo(const ATownPlayer* Human) const;
	const Town::TalkState& GetTalkState(int32 SpeakerId) { return Chats.FindOrAdd(SpeakerId).Mind; }
	void TakeHit(ATownPlayer* Attacker, Town::BodyPart Where);
	void Fall(); // dead
	void GoHome(const FVector& Door); // walks off
	bool HasLeft() const;             // and is there, or out of time

	// Their day out. ATownGameMode says where to; see TownRoutine.h for how they get there.
	void StartFrom(const std::vector<Town::GroundPoint>& Way, float InFacing = 0.f, bool bInStrolls = false); // already at the end of it
	void WalkTo(const std::vector<Town::GroundPoint>& Way, float InFacing, bool bInStrolls);
	void Leave(const std::vector<Town::GroundPoint>& Way);              // go there, and then they are gone from the street
	void SlipAway();                                                    // gone as soon as nobody is looking

private:
	void Say(const FString& Line);
	void Act(float DeltaSeconds);
	void FollowDay(float DeltaSeconds, float Pace);
	void StepTo(const Town::GroundPoint& Where);                        // there at once, feet on the ground
	bool IsWatched(const Town::GroundPoint& Where) const;               // could a player see somebody there
	bool IsResting() const;                                             // asleep where they are, or knocked out

	UPROPERTY(Replicated) FString PersonName;
	UPROPERTY(Replicated) FString LastLine;
	UPROPERTY(ReplicatedUsing = OnRep_Down) bool bDown = false;
	UPROPERTY(ReplicatedUsing = OnRep_Looks) FTownLooks Looks;
	UPROPERTY(Replicated) bool bLying = false; // asleep in bed, or knocked out
	UFUNCTION() void OnRep_Down();
	UFUNCTION() void OnRep_Looks();
	bool Is(Town::Role What) const { return Looks.Job == static_cast<uint8>(What); }
	void PickWander(const Town::Npc& Me, double Now); // around the yard, or a walk past the neighbors

	UPROPERTY(VisibleAnywhere) TObjectPtr<UTownFigure> Figure;

	struct FTownChat
	{
		TArray<FTownChatLine> Lines; // the last few, for the AI
		Town::TalkState Mind;        // where the conversation stands
	};
	TMap<int32, FTownChat> Chats;    // per player
	TWeakObjectPtr<ATownPlayer> TalkingTo;
	FVector HomeSpot = FVector::ZeroVector;
	FVector WanderSpot = FVector::ZeroVector;
	FVector StuckSpot = FVector::ZeroVector; // where they were a second ago
	TArray<FVector> Walks;                   // the houses close by
	double NextWander = 0.0;
	double NextStuck = 0.0;
	double LeaveBy = 0.0;                    // 0 unless they're on their way home
	double NextPunch = 0.0;
	double LineUntil = 0.0;
	int32 PersonId = -1;

	Town::Walker Feet;
	std::vector<Town::GroundPoint> Destination;
	bool bHasDay = false;    // out in town, rather than in a cell or in somebody's house
	bool bStrolls = false;   // keeps walking up and down 5th Avenue
	bool bLeaving = false;
	bool bStrayed = false;   // ran after somebody, or away from them
	int32 Leg = 0;
	float FaceTo = 0.f;      // which way they stand once they're there
	double SlipBy = 0.0;     // when they go, watched or not
	double NextSkip = 0.0;
	double StuckSince = 0.0;
	double ClosestYet = 0.0; // to the next point on the way
	bool bThinking = false;
};
