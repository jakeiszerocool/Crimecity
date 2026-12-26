#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/TownTypes.h"
#include "TownPlayComponent.generated.h"

// A mini-game as the brain has it, copied to the player's own screen.
USTRUCT()
struct FTownGame
{
	GENERATED_BODY()

	UPROPERTY() int32 What = 0;    // a Town::Task
	UPROPERTY() int32 Subject = 0;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() int32 Number = 0;
	UPROPERTY() int32 Turn = 0;
	UPROPERTY() bool bActive = false;
	UPROPERTY() bool bWon = false;
	UPROPERTY() bool bGood = false;
	UPROPERTY() int32 Skill = 0;
	UPROPERTY() int32 Round = 0;
	UPROPERTY() int32 Rounds = 1;
	UPROPERTY() int32 Misses = 0;
	UPROPERTY() int32 MaxMisses = 0;
	UPROPERTY() float Feel = 0.f;
	UPROPERTY() int32 At = 0;
	UPROPERTY() int32 Dirty = 0;
	UPROPERTY() int32 Moves = 0;

	Town::Task Task() const { return static_cast<Town::Task>(FMath::Clamp(What, 0, static_cast<int32>(Town::Task::Count) - 1)); }
	void FromBrain(const Town::MiniGame& Game);
	Town::MiniGame ToBrain() const;
};

// Runs the mini-game a player is in. The host judges every move; the player's own screen draws it and sends them.
UCLASS()
class UTownPlayComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTownPlayComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// For the player's own screen
	const FTownGame& GetGame() const { return Game; }
	void Move(int32 Choice, float Value);
	void Settle(bool bSkillDecides); // let the character's skill decide, or stop

private:
	UFUNCTION(Server, Reliable) void ServerMove(int32 Number, int32 Turn, int32 Choice, float Value);
	UFUNCTION(Server, Reliable) void ServerSettle(int32 Number, bool bSkillDecides);
	void HostRefresh();
	void HostDone(const std::string& Line);

	UPROPERTY(Replicated) FTownGame Game;
	int32 ShownNumber = 0;    // the last one that was put on screen
	int32 TimedNumber = 0;    // host: which game and round the clock below belongs to
	int32 TimedRound = -1;
	double RoundStart = 0.0;
};
