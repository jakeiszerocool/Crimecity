#include "World/TownGameState.h"
#include "Net/UnrealNetwork.h"

void ATownGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATownGameState, TownHour);
	DOREPLIFETIME(ATownGameState, News);
}
