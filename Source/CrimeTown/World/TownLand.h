#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownLand.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMeshComponent;

// The brain knows trees and squares of ground by number. See Town::Sim::LandNumber. INDEX_NONE means there is nothing there.
int32 FindTree(const FVector& Near, double Reach);                // the closest one, standing or cut
int32 GroundSquare(const UWorld* World, const FVector& Near);     // the two by two meters under your feet, unless something is built there

// What people did to the land: trees cut down or planted, holes dug and earth piled up. The brain decides; this shows it.
// Holes are only drawn as bare earth for now, because the ground itself can't bend yet.
UCLASS()
class ATownLand : public AActor
{
	GENERATED_BODY()
public:
	ATownLand();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void Sync(); // host only: copies what changed out of the brain

private:
	struct FHiddenTree
	{
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Batch;
		int32 Index = 0;
		FTransform Was;
	};
	UFUNCTION() void OnRep_Land();
	void Show();
	void HideTrees();
	void Mark(int32& Used, bool bStump, bool bCone, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid);
	double GroundHeight(double X, double Y) const;

	UPROPERTY(ReplicatedUsing = OnRep_Land) TArray<int32> Stumps;
	UPROPERTY(ReplicatedUsing = OnRep_Land) TArray<int32> Saplings;
	UPROPERTY(ReplicatedUsing = OnRep_Land) TArray<int32> Squares;
	UPROPERTY(ReplicatedUsing = OnRep_Land) TArray<int8> Steps; // 25 cm each, for the square in the same place
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Marks;
	TMap<int32, TArray<FHiddenTree>> Hidden;
};
