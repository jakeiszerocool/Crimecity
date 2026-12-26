#pragma once
#include "CoreMinimal.h"
#include "Core/TownTypes.h"
#include "GameFramework/Actor.h"
#include "TownStash.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

// Trash carts, dumpsters, mailboxes and parked cars are part of the city kit. Each one is known by a number made from its position.
// Host only. Fills in the closest one that hasn't been searched, or a wallet somebody dropped.
void FindStash(const UWorld* World, const FVector& Near, Town::Nearby& Here);

// A lost wallet on the sidewalk. The host puts a few out every day, near the houses of the people who lost them.
UCLASS()
class ATownDrop : public AActor
{
	GENERATED_BODY()
public:
	ATownDrop();
	int32 House = INDEX_NONE; // host only: who lost it
private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Wallet;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glint;
};
