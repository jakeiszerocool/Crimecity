#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownInterior.generated.h"

class UStaticMeshComponent;

// The inside of one house, built from its number. Interiors stand far north of town and only exist while a player is in them.
// The number is a house in the kit layout, or Town::Sim::HomeInside() for a player's own place.
UCLASS()
class ATownInterior : public AActor
{
	GENERATED_BODY()
public:
	ATownInterior();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void Setup(int32 InHouse) { House = InHouse; } // host only, before spawning finishes
	void ShowTaken();                              // host only
	int32 GetHouse() const { return House; }

	static FVector EntrySpot(int32 InHouse);
	static FVector PersonSpot(int32 InHouse, int32 Number, bool bSleeping);
	static bool IsAtDoor(int32 InHouse, const FVector& Near);
	static int32 ItemNear(int32 InHouse, const FVector& Near); // INDEX_NONE when nothing is in reach

private:
	void Build();
	UStaticMeshComponent* AddBox(const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true);
	UFUNCTION() void OnRep_House();
	UFUNCTION() void OnRep_Taken();

	UPROPERTY(ReplicatedUsing = OnRep_House) int32 House = INDEX_NONE;
	UPROPERTY(ReplicatedUsing = OnRep_Taken) int32 Taken = 0; // one bit for each item
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Items;
	int32 Boxes = 0;
};
