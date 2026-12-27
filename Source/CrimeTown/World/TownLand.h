#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownLand.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

// The brain knows trees and squares of ground by number. See Town::Sim::LandNumber. INDEX_NONE means there is nothing there.
int32 FindTree(const FVector& Near, double Reach);                // the closest one, standing or cut
int32 GroundSquare(const UWorld* World, const FVector& Near);     // the two by two meters under your feet, unless it's paved, built on or under water

// What people did to the land: trees cut down or planted, holes dug and earth piled up. The brain decides; this shows it.
// Where somebody digs, a copy of that piece of ground with the dug squares cut out takes its place, and earth with sloping sides fills the gap.
UCLASS()
class ATownLand : public AActor
{
	GENERATED_BODY()
public:
	ATownLand();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void Sync(); // host only: copies what changed out of the brain
	bool IsDug(int32 Square) const { return Squares.Contains(Square); }

private:
	struct FHiddenTree
	{
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Batch;
		int32 Index = 0;
		FTransform Was;
	};
	struct FCorner
	{
		FVector At, Up, Along;
		FVector2D Picture;
	};
	struct FGroundPart // the triangles of one material, three corners each
	{
		TWeakObjectPtr<UMaterialInterface> Look;
		TArray<FCorner> Corners;
	};
	struct FGroundTile
	{
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Art;
		TArray<FGroundPart> Parts; // empty until somebody digs near it
		TSet<int32> Cut;           // the squares missing from it now
		bool bRead = false;
	};
	UFUNCTION() void OnRep_Land();
	void Show();
	void HideTrees();
	void ShowEarth(TSet<int32>& Drawn);
	void CutTile(int32 Index, const TSet<int32>& Holes);
	void Stand(int32& Used, UStaticMesh* Mesh, const FVector& At, double Turn, double Scale);
	void LiftPeople() const;
	UProceduralMeshComponent* Shape(const FString& Name);
	bool Surface(double X, double Y, double& Height) const; // the height of dug or piled earth, if there is any here
	double Undisturbed(double X, double Y, bool& bFound) const;
	UStaticMeshComponent* NextMark(int32& Used);
	void Mark(int32& Used, bool bStump, bool bCone, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid);
	double GroundHeight(double X, double Y) const;

	UPROPERTY(ReplicatedUsing = OnRep_Land) TArray<int32> Stumps;
	UPROPERTY(ReplicatedUsing = OnRep_Land) TArray<int32> Saplings;
	UPROPERTY(ReplicatedUsing = OnRep_Land) TArray<int32> Squares;
	UPROPERTY(ReplicatedUsing = OnRep_Land) TArray<int8> Steps; // 25 cm each, for the square in the same place
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Marks;
	UPROPERTY() TMap<FString, TObjectPtr<UProceduralMeshComponent>> Shapes;
	TMap<int32, TArray<FHiddenTree>> Hidden;
	TArray<FGroundTile> Tiles;
	TArray<FCorner> Under;           // the undisturbed ground at the dug squares, three corners to a triangle
	TMap<FIntPoint, int32> Changed;  // steps up or down, by square
};
