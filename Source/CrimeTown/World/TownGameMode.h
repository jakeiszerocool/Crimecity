#pragma once
#include "CoreMinimal.h"
#include "Core/TownRoutine.h"
#include "GameFramework/GameModeBase.h"
#include "TownGameMode.generated.h"

class ATownBarricades;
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
	void SyncBodies();   // only the people: a body for everybody who is out and close to a player
	UFUNCTION(Exec) void SpawnPeople(int32 Count = 8); // for the console: strangers around you, made up on the spot
	UFUNCTION(Exec) void StartUnrest(int32 Stage = 4); // for the console: jumps ahead in the story of the unrest. 1 is the war tax, 4 the troops, 5 the end if the town wins
	void SetClockSpeed(); // hours fly by while everyone is asleep or doing time
	static FTransform PlayerSpawn();

	UPROPERTY(EditDefaultsOnly, Category = "Town") float SecondsPerHour = 45.f;
	UPROPERTY(EditDefaultsOnly, Category = "Town") float SecondsPerSkippedHour = 1.5f;
	UPROPERTY(EditDefaultsOnly, Category = "Town") int32 HousesAround = 40;  // how many houses around each player have people in them
	UPROPERTY(EditDefaultsOnly, Category = "Town") int32 MostStrangers = 140; // people nobody has met, all over town

private:
	void PassHour();
	void SyncDrops(); // today's lost wallets
	void SyncInteriors(); // rooms exist only while a player is in them
	void FillStreets(); // makes up the people around each player, a few houses at a time
	bool IsNearPlayer(const FVector& Spot, double Reach) const;
	ATownNpc* AddBody(const Town::Npc& Person, const FTransform& Spot, uint8 Kind);
	void DropBody(int32 PersonId);
	void SendOut(const Town::Npc& Person); // moves somebody downtown on to the next part of their day
	void ShowOnBlock(const Town::Npc& Person, int32 Number); // somebody out near their own house, if anybody could see them
	void StandGuard(const Town::Npc& Person, int32 Number);  // a soldier
	FVector BlockSpot(const Town::Npc& Person, int32 Number) const;

	UPROPERTY() TMap<int32, TObjectPtr<ATownNpc>> Bodies;
	UPROPERTY() TMap<int32, TObjectPtr<ATownInterior>> Interiors;
	UPROPERTY() TObjectPtr<ATownLand> Land;
	UPROPERTY() TObjectPtr<ATownLots> Sites;
	UPROPERTY() TObjectPtr<ATownBarricades> Barricades;
	TMap<int32, int32> SentTo;     // where each person was last sent: a Town::Site, and where in it
	TMap<int32, std::vector<Town::GroundPoint>> LastWays; // how they get out of wherever they are, for people with no body
	TMap<int32, uint8> BodyPlaces; // which place each body was put in
	TMap<int32, FVector> Eyes;     // where each player was last seen outdoors
	TMap<int32, FVector> Placed;   // people from SpawnPeople, who have no house to stand in front of
	UPROPERTY() TArray<TObjectPtr<ATownDrop>> Drops;
	int32 DropDay = -1;
	TMap<int32, int32> Grudges;
	float ClockSpeed = 0.f;
	int32 CrackdownUntil = 0;
	FTimerHandle Clock;
	FTimerHandle Spawner;
};
