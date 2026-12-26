#pragma once
#include "CoreMinimal.h"
#include "Core/TownTypes.h"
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

	enum class ELook : uint8 { LivedIn, Yours, Empty };
	void Setup(int32 InHouse, ELook InLook = ELook::LivedIn, int32 InFurniture = 0, int32 InFixed = 0xff) // host only, before spawning finishes
	{
		House = InHouse;
		Look = static_cast<uint8>(InLook);
		Furniture = InFurniture;
		Fixed = InFixed;
	}
	bool Shows(ELook InLook, int32 InFurniture, int32 InFixed) const { return Look == static_cast<uint8>(InLook) && Furniture == InFurniture && Fixed == InFixed; }
	void ShowTaken();                              // host only
	int32 GetHouse() const { return House; }

	static FVector EntrySpot(int32 InHouse);
	static FVector PersonSpot(int32 InHouse, int32 Number, bool bSleeping);
	static bool IsAtDoor(int32 InHouse, const FVector& Near);
	static Town::Corner CornerAt(int32 InHouse, const FVector& Near); // which part of the home that is
	static int32 ItemNear(int32 InHouse, const FVector& Near); // INDEX_NONE when nothing is in reach

private:
	void Build();
	UStaticMeshComponent* AddBox(const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true);
	UFUNCTION() void OnRep_House();
	UFUNCTION() void OnRep_Taken();

	UPROPERTY(ReplicatedUsing = OnRep_House) int32 House = INDEX_NONE;
	UPROPERTY(Replicated) uint8 Look = 0;       // an ELook
	UPROPERTY(Replicated) int32 Furniture = 0;  // what you bought, one bit for each Town::Fixture
	UPROPERTY(Replicated) int32 Fixed = 0xff;   // repairs done in a run-down house, one bit each
	UPROPERTY(ReplicatedUsing = OnRep_Taken) int32 Taken = 0; // one bit for each item
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Items;
	int32 Boxes = 0;
};
