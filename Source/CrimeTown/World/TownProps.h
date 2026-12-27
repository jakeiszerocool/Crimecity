#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownProps.generated.h"

class ATownPlayer;
class UBoxComponent;

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

// Finds a mesh from the city kit by name. Null until the CityKit files in Art/Export have been imported into /Game/CityKit.
UStaticMesh* FindKitMesh(const FString& Name);
UMaterialInterface* FindKitMaterial(const FString& Name);

// Everything the kit layout puts in town: mesh name and position.
void ForEachKitPiece(TFunctionRef<void(const TCHAR* Mesh, const FVector& Where)> Visit);

TArray<FTransform> KitSpots(const TCHAR* Mesh); // every place this one mesh stands, and which way it faces

// Houses are known by a number made from their position. INDEX_NONE when none is that close.
int32 FindHouse(const FVector& Near, double Reach);
int32 HouseRank(int32 House);                    // its place among the houses only, INDEX_NONE if it isn't one
FVector HouseFront(int32 House);                 // the spot outside the front door
TArray<int32> ClosestHouses(const FVector& To, int32 Count);

// Where people are held, far outside town: the middle of the jail's dayroom or of the prison yard. antigo_jail.py builds around the same spots.
FVector LockupSpot(bool bPrison);

// Antigo, with 5th Avenue downtown at its center. Plain cubes do the collision there and stand in for the art until the kit is imported.
UCLASS()
class ATownTestBlock : public AActor
{
	GENERATED_BODY()
public:
	ATownTestBlock();
	virtual void BeginPlay() override;
private:
	void AddBox(const TCHAR* Name, const FVector& Center, const FVector& Size, bool bSeeThrough = false);
	void ReportSlowShadows(); // to the log, for Unreal's shadow warnings
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Boxes;
};

// The store's cash box. Grabbing it is a robbery.
UCLASS()
class ATownLoot : public AActor
{
	GENERATED_BODY()
public:
	ATownLoot();
	virtual void BeginPlay() override;
	void Grab(ATownPlayer* Thief); // host only
	bool HasLoot() const { return Value > 0; }
	int32 GetValue() const { return Value; }
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
private:
	UPROPERTY(Replicated) int32 Value = 250;
	int32 EmptiedAtHour = 0;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Box;
};

// Plain walls that stand in for the county jail and the state prison until the kit is imported.
UCLASS()
class ATownLockup : public AActor
{
	GENERATED_BODY()
public:
	ATownLockup();
	virtual void BeginPlay() override;
private:
	void AddWall(const TCHAR* Name, const FVector& Center, const FVector& Size);
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Walls;
};

// The way out of the city. Reaching it is what makes loot yours.
UCLASS()
class ATownExit : public AActor
{
	GENERATED_BODY()
public:
	ATownExit();
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Zone;
};
