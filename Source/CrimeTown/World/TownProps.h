#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownProps.generated.h"

class ATownPlayer;
class UBoxComponent;
class UTextRenderComponent;

// Stand-in street made of engine cubes: ground, a store, two buildings, sun and sky.
UCLASS()
class ATownTestBlock : public AActor
{
	GENERATED_BODY()
public:
	ATownTestBlock();
private:
	void AddBox(const TCHAR* Name, const FVector& Center, const FVector& Size);
};

// The store's cash box. Grabbing it is a robbery.
UCLASS()
class ATownLoot : public AActor
{
	GENERATED_BODY()
public:
	ATownLoot();
	void Grab(ATownPlayer* Thief); // host only
	bool HasLoot() const { return Value > 0; }
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
private:
	UPROPERTY(Replicated) int32 Value = 250;
	int32 EmptiedAtHour = 0;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Label;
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
