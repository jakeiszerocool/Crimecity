#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownLots.generated.h"

class UStaticMeshComponent;

int32 FindLot(const FVector& Near, double Reach); // index into Town::Lots(), INDEX_NONE when none is that close
FVector FrontOf(int32 House);                     // HouseFront(), and it knows the houses players built too

// The empty lots around town and whatever stands on them: a stake with a blank sign, a building site, or a finished house.
// Every job done adds something you can see.
UCLASS()
class ATownLots : public AActor
{
	GENERATED_BODY()
public:
	ATownLots();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void Sync(); // host only: copies what changed out of the brain

private:
	UFUNCTION() void OnRep_Sites();
	void Build(int32 Lot);
	void AddPart(int32 Lot, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true, float Lean = 0.f);

	UPROPERTY(ReplicatedUsing = OnRep_Sites) TArray<int32> Houses; // the number of the house on each lot, INDEX_NONE when it's for sale
	UPROPERTY(ReplicatedUsing = OnRep_Sites) TArray<int32> Stages; // jobs done, -1 before there is a plan
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	TArray<int32> PartLots; // which lot each part stands on
	TArray<FIntPoint> Built; // what the parts show now
	int32 PartCount = 0;
};
