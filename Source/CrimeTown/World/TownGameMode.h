#pragma once
#include "CoreMinimal.h"
#include "Core/TownTypes.h"
#include "GameFramework/GameModeBase.h"
#include "TownGameMode.generated.h"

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
	static FTransform PlayerSpawn();

	UPROPERTY(EditDefaultsOnly, Category = "Town") float SecondsPerHour = 45.f;

private:
	void PassHour();
	void SyncPeople(); // people come and go as the town moves them between maps

	UPROPERTY() TMap<int32, TObjectPtr<ATownNpc>> Bodies;
	TMap<int32, int32> Grudges;
	int32 CrackdownUntil = 0;
	FTimerHandle Clock;
};
