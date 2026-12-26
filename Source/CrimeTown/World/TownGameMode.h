#pragma once
#include "CoreMinimal.h"
#include "Core/TownRoutine.h"
#include "GameFramework/GameModeBase.h"
#include "TownGameMode.generated.h"

class ATownDrop;
class ATownInterior;
class ATownLand;
class ATownLots;
class ATownNpc;

// Host only. Builds the test block, runs the clock and the game master.
UCLASS()
class ATownGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATownGameMode();
	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void RestartPlayer(AController* NewPlayer) override;

	// Everyone on this map who can see the spot right now.
	std::vector<Town::PersonId> WitnessesOf(const AActor* Doer) const;
	bool IsCrackdown() const;
	int32 GetGrudgeAgainst(int32 NpcId) const;
	void SyncPeople();   // people come and go as the town moves them between maps, homes and cells
	void SetClockSpeed(); // hours fly by while everyone is asleep or doing time
	static FTransform PlayerSpawn();

	UPROPERTY(EditDefaultsOnly, Category = "Town") float SecondsPerHour = 45.f;
	UPROPERTY(EditDefaultsOnly, Category = "Town") float SecondsPerSkippedHour = 1.5f;

private:
	void PassHour();
	void SyncDrops(); // today's lost wallets
	void SyncInteriors(); // rooms exist only while a player is in them
	ATownNpc* AddBody(const Town::Npc& Person, const FTransform& Spot, uint8 Kind);
	void SendOut(const Town::Npc& Person); // moves somebody on to the next part of their day

	UPROPERTY() TMap<int32, TObjectPtr<ATownNpc>> Bodies;
	UPROPERTY() TMap<int32, TObjectPtr<ATownInterior>> Interiors;
	UPROPERTY() TObjectPtr<ATownLand> Land;
	UPROPERTY() TObjectPtr<ATownLots> Sites;
	TMap<int32, int32> SentTo;    // where each person was last sent: a Town::Site, and where in it
	TMap<int32, std::vector<Town::GroundPoint>> LastWays; // how they get out of wherever they are, for people with no body
	TMap<int32, uint8> BodyPlaces; // which place each body was put in
	UPROPERTY() TArray<TObjectPtr<ATownDrop>> Drops;
	int32 DropDay = -1;
	TMap<int32, int32> Grudges;
	float ClockSpeed = 0.f;
	int32 CrackdownUntil = 0;
	FTimerHandle Clock;
};
