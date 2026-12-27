#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TownHud.generated.h"

class ATownBench;
class ATownNpc;
class ATownPlayer;
class STownScreen;
class SWidget;
class UTexture2D;
struct FSlateBrush;

// The pages of the menu, in the order of its tabs.
namespace ETownPage { enum Type : int32 { You, Body, Tree, Map, Journal, Game, Count }; }

// A place worth finding, for the two maps.
struct FTownPlace
{
	FString Name;
	FString Letter;
	TCHAR Icon = 0; // one of TownUi::Icon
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
	void OpenMenu(int32 Page); // one of ETownPage
	void CloseScreen();
	bool HasScreen() const { return Screen.IsValid(); }
	bool IsFacing() const { return bFacing; } // talking to somebody or using a place, with the town still in view
	void ShowPortrait(bool bShow);            // the menu's look at yourself
	bool HasPortrait() const { return Portrait.IsValid(); }

	TArray<FTownPlace> Places() const;
	static FVector MapSpotOf(const ATownPlayer* Who); // where the map should show them
	UTexture2D* GetMap(bool bSmall);
	const FSlateBrush* GetThing(int32 Thing); // its picture, made by Art/Source/things.py
	static FVector2D MapCorner() { return FVector2D(-209900.0, -326300.0); } // EDGES in Art/Source/make_map.py, in game centimeters. The game's Y runs south.
	static FVector2D MapSize() { return FVector2D(397100.0, 509200.0); }
	TOptional<FTownPlace> Waypoint;

private:
	void Show(const TSharedRef<STownScreen>& Fresh, bool bPause);
	TSharedPtr<SWidget> Display;
	TSharedPtr<STownScreen> Screen;
	UPROPERTY() TObjectPtr<UTexture2D> BigMap;
	UPROPERTY() TObjectPtr<UTexture2D> SmallMap;
	UPROPERTY() TMap<int32, TObjectPtr<UTexture2D>> ThingPictures;
	TMap<int32, TSharedPtr<FSlateBrush>> ThingBrushes;
	TWeakObjectPtr<ATownBench> Portrait;
	bool bPausedGame = false;
	bool bFacing = false;
};
