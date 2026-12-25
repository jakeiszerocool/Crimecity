#pragma once
#include "CoreMinimal.h"
#include "Core/TownSim.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TownSubsystem.generated.h"

// Owns the town's brain. Lives outside any one map, so it survives moving between maps. Host only.
UCLASS()
class UTownSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	Town::Sim& GetSim() { return Sim; }
	int32 FindOrAddPlayer(const FString& Name);
	void SaveTown() const;

private:
	Town::Sim Sim;
};
