#pragma once
#include "CoreMinimal.h"
#include "Core/TownTypes.h"
#include "GameFramework/Actor.h"
#include "TownBench.generated.h"

class ATownPlayer;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

// What a mini-game's scene needs to know to move its parts. The rules stay with the brain; this only shows them.
struct FTownBenchState
{
	Town::MiniGame Game;
	Town::GameBoard Board;
	float Dial = 0.5f;  // where the dial or the pick stands
	float Time = 0.f;   // seconds since the round began
	float Give = 0.f;   // how far the lock is turned right now
	float Act = 0.f;    // 1 the moment you try something, then back to 0
	float Shake = 0.f;  // the same, after a mistake
	float Glad = 0.f;   // the same, after something went right
};

// The scene of a mini-game, close up and in 3D: the lock, the safe, the mold, the wires. It stands in front of you in the real town, with your
// eyes on it and the town out of focus behind it. Only the player's own machine has one. The scenes come from Art/Source/bench.py.
UCLASS()
class ATownBench : public AActor
{
	GENERATED_BODY()
public:
	ATownBench();
	static ATownBench* Open(ATownPlayer* Mine, Town::Task What); // null when this task has no scene, or the kit isn't imported
	static ATownBench* OpenPortrait(ATownPlayer* Mine);          // looks at you instead, for the menu. Null when there's no room for it
	void Follow(const FTownBenchState& Now, float DeltaSeconds);
	void Shut(float Blend); // back to the player's own eyes
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Spots in the world, for the words the screen writes over the scene. False when this scene has none.
	bool GetArea(FVector& From, FVector& To) const;   // where the writing, the fill or the wires go: top left, bottom right
	bool GetScreen(FVector& From, FVector& To) const; // the little display on the scale
	FVector WireSpot(int32 Index, int32 Count, bool bEnd) const;

private:
	UStaticMeshComponent* AddPiece(UStaticMesh* Mesh, USceneComponent* On, const FVector& At);
	void LookFrom(const FVector& From, const FVector& To, float Angle, float Focus);
	void LayFloor(const FTownBenchState& Now, float DeltaSeconds);
	void LayWires(const FTownBenchState& Now);
	void TakeOver(ATownPlayer* Mine, float Blend, bool bHideThem);

	int32 Stage = INDEX_NONE;
	TWeakObjectPtr<ATownPlayer> Watcher;
	bool bHidThem = false;
	FVector Tool = FVector::ZeroVector;
	unsigned WiredFor = 0;
	int32 WiredRound = INDEX_NONE;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USpotLightComponent> Lamp;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces; // in the order of the stage
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Tiles;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Dirt;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Ends;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Wires;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Meat;
};
