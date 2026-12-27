#pragma once
#include "CoreMinimal.h"
#include "Core/TownTypes.h"
#include "TownSheet.generated.h"

// What the menus show about a player, copied from the brain to that player's own screen. Version goes up when anything changes.
USTRUCT()
struct FTownSheet
{
	GENERATED_BODY()

	UPROPERTY() int32 Version = 0; // 0 until the first copy arrives
	UPROPERTY() bool bReady = true;
	UPROPERTY() bool bWoman = false;
	UPROPERTY() int32 Points = 0;
	UPROPERTY() TArray<int32> Feelings;    // 0 fine, 100 desperate, in the order of Town::Feeling
	UPROPERTY() bool bSick = false;
	UPROPERTY() TArray<FString> PartTexts; // what's wrong with each part of the body, in the order of Town::BodyPart
	UPROPERTY() TArray<int32> PartLayers;  // LayersPerPart for every part: skin, muscle, bone, organs (-1 for none in there), 0..100
	UPROPERTY() TArray<int32> PartStages;  // 0 fine to 4 very bad
	UPROPERTY() TArray<int32> PartMarks;   // Bleeds, Dressed, Held and Lodged added up
	UPROPERTY() FString Condition;         // blood, pain and what they do to you, a line each
	UPROPERTY() TArray<FString> Alarms;    // injuries that can't wait
	UPROPERTY() TArray<int32> AlarmStages; // 1 to 4
	UPROPERTY() int32 Mood = 50;           // 0..100
	UPROPERTY() int32 MoodBand = 2;
	UPROPERTY() TArray<FString> MoodCauses;
	UPROPERTY() TArray<int32> MoodChanges;
	UPROPERTY() TArray<FString> Wants;     // the dream comes last
	UPROPERTY() TArray<float> WantDone;    // 0..1
	UPROPERTY() TArray<int32> WantPlaces;  // which one to let go of
	UPROPERTY() TArray<bool> WantDreams;
	UPROPERTY() int32 DreamsDone = 0;
	UPROPERTY() int32 Wanted = 0;
	UPROPERTY() int32 Lives = 0;
	UPROPERTY() int32 Employer = -1;
	UPROPERTY() int32 HomeHouse = -1;      // the number of the house you own and live in
	UPROPERTY() FVector HomeSpot = FVector::ZeroVector;
	UPROPERTY() TArray<int32> Farms;       // kinds of farm you rent
	UPROPERTY() FString Reputation;
	UPROPERTY() TArray<int32> Traits;
	UPROPERTY() TArray<int32> Practice;
	UPROPERTY() TArray<int32> Perks;
	UPROPERTY() TArray<FString> Headings; // the journal
	UPROPERTY() TArray<FString> Entries;
	UPROPERTY() TArray<int32> BagThings;  // what you carry, best first, as places in Town::Things()
	UPROPERTY() TArray<int32> BagCounts;
	UPROPERTY() TArray<int32> BagWorth;   // all of them together
	UPROPERTY() int32 BagRoom = 0;        // what still fits
	UPROPERTY() bool bIndoors = false;    // rooms and cells stand far from town, so the map uses MapSpot instead
	UPROPERTY() FVector MapSpot = FVector::ZeroVector;

	static constexpr int32 LayersPerPart = 4;
	static constexpr int32 Bleeds = 1, Dressed = 2, Held = 4, Lodged = 8;

	// Enough of a player for the brain's own level and perk rules to work on this side too.
	Town::Player ToBrain() const
	{
		Town::Player Out;
		Out.Points = Points;
		Out.Woman = bWoman ? 1 : 0;
		Out.Feats[static_cast<int32>(Town::Feat::DreamsDone)] = DreamsDone;
		for (int32 Index = 0; Index < FMath::Min(Traits.Num(), static_cast<int32>(Town::Base::Count)); ++Index) { Out.Traits[Index] = Traits[Index]; }
		for (int32 Index = 0; Index < FMath::Min(Practice.Num(), static_cast<int32>(Town::Skill::Count)); ++Index) { Out.Practice[Index] = Practice[Index]; }
		for (const int32 Learned : Perks) { Out.Perks.insert(Learned); }
		return Out;
	}
};

// What the player can do right now, and who they are facing.
USTRUCT()
struct FTownOptions
{
	GENERATED_BODY()

	UPROPERTY() int32 Version = 0;
	UPROPERTY() TArray<FString> Labels;
	UPROPERTY() TArray<int32> Acts;
	UPROPERTY() TArray<int32> Extras;
	UPROPERTY() FString Place;
	UPROPERTY() FString Name;  // the person in focus
	UPROPERTY() FString About;
	UPROPERTY() FString Looks;
	UPROPERTY() FString Traits; // the ones you have noticed
	UPROPERTY() FString Wants;  // empty when they don't want anything, or you don't know them
	UPROPERTY() FString Dream;
	UPROPERTY() int32 PersonId = -1;
	UPROPERTY() int32 Trust = 0;
	UPROPERTY() int32 Fear = 0;
	UPROPERTY() int32 Respect = 0;
	UPROPERTY() int32 Love = 0;

	bool IsIn(int32 Index, Town::ChoiceGroup Group) const { return Acts.IsValidIndex(Index) && Town::GroupOf(static_cast<Town::Act>(Acts[Index])) == Group; }
	int32 CountIn(Town::ChoiceGroup Group) const
	{
		int32 Count = 0;
		for (int32 Index = 0; Index < Acts.Num(); ++Index) { if (IsIn(Index, Group)) { ++Count; } }
		return Count;
	}
};
