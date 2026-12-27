#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownBarricades.generated.h"

class UStaticMeshComponent;

int32 FindPost(const FVector& Near, double Reach); // index into Town::PostPlaces(), INDEX_NONE when none is that close

// What stands across the four roads during the unrest: the town's barricades, higher the more people work on them, or the troops' checkpoints.
// The sidewalks stay open, so nobody gets stuck.
UCLASS()
class ATownBarricades : public AActor
{
	GENERATED_BODY()
public:
	ATownBarricades();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void Sync(); // host only: copies what changed out of the brain
	static FVector GuardSpot(int32 Post, int32 Number); // where a soldier stands. INDEX_NONE is the police station

private:
	UFUNCTION() void OnRep_Levels();
	void Build(int32 Post);
	void AddPart(int32 Post, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid = true, const FRotator& Turn = FRotator::ZeroRotator, bool bRound = false);

	UPROPERTY(ReplicatedUsing = OnRep_Levels) TArray<int32> Levels; // 0 nothing, 1 to 3 for a barricade, 4 for a checkpoint
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	TArray<int32> PartPosts; // which road each part stands on
	TArray<int32> Built;     // what the parts show now
	int32 PartCount = 0;
};
