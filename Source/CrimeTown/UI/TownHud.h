#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TownHud.generated.h"

class ATownNpc;
class ATownPlayer;
class STownScreen;
class SWidget;
class UTexture2D;

// A place worth finding, for the map and the compass.
struct FTownPlace
{
	FString Name;
	FString Letter;
	FVector2D At = FVector2D::ZeroVector;
	bool bYours = false; // your home and your job
};

// Owns everything on the player's screen: the small display while walking around, and one full screen at a time.
UCLASS()
class ATownHud : public AHUD
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void DrawHUD() override;

	ATownPlayer* GetTownPlayer() const;
	void OpenPerson(ATownNpc* Who);
	void OpenPlace();
	void OpenPlay(); // the mini-game that just began
	void OpenMenu(int32 Page); // 0 you, 1 skill tree, 2 map, 3 journal, 4 game
	void CloseScreen();
	bool HasScreen() const { return Screen.IsValid(); }

	TArray<FTownPlace> Places() const;
	static FVector MapSpotOf(const ATownPlayer* Who); // where the map should show them
	UTexture2D* GetMap(bool bSmall);
	TOptional<FTownPlace> Waypoint;

private:
	void Show(const TSharedRef<STownScreen>& Fresh, bool bPause);
	TSharedPtr<SWidget> Display;
	TSharedPtr<STownScreen> Screen;
	UPROPERTY() TObjectPtr<UTexture2D> BigMap;
	UPROPERTY() TObjectPtr<UTexture2D> SmallMap;
	bool bPausedGame = false;
};
