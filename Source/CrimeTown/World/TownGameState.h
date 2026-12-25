#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TownGameState.generated.h"

UCLASS()
class ATownGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated) int32 TownHour = 0;
	UPROPERTY(Replicated) FString News; // the latest thing the game master stirred up
};
