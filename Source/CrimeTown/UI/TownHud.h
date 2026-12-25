#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TownHud.generated.h"

UCLASS()
class ATownHud : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
};
