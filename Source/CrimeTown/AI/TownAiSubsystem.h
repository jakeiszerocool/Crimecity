#pragma once
#include "CoreMinimal.h"
#include "Core/TownTalk.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TownAiSubsystem.generated.h"

struct FTownChatLine
{
	bool bFromPlayer = false;
	FString Text;
};

struct FTownAiReply
{
	bool bOk = false; // false: use the pre-written lines instead
	FString Say;
	FString Tone;
};

// Where a request goes: the online service, or an AI running on this PC.
struct FTownAiRoute
{
	bool bAnthropic = false;
	bool bLocal = false; // free, so it does not count against the spending cap
	FString Url;
	FString Model;
};

// The one place that talks to an AI. Runs on the host only.
UCLASS()
class UTownAiSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// Always answers exactly once, on the game thread. History must end with the player's new line.
	void Ask(const FString& SystemPrompt, const TArray<FTownChatLine>& History, TFunction<void(const FTownAiReply&)> Done);

	double GetSpentThisMonth() const { return Guard.Spent(); }

private:
	bool FindRoute(FTownAiRoute& Out);
	void LookForLocalAi();
	FString BuildBody(const FTownAiRoute& Route, const FString& SystemPrompt, const TArray<FTownChatLine>& History) const;
	bool ReadReply(const FTownAiRoute& Route, const FString& Body, FTownAiReply& Reply, int32& InputTokens, int32& OutputTokens) const;
	void LoadSpend();
	void SaveSpend() const;

	Town::SpendGuard Guard;
	FString Key;
	FString Month;
	int32 InFlight = 0;
	FString FoundModel;          // the model loaded in the AI on this PC, empty if there is none
	double NextLook = 0.0;
	bool bLooking = false;
};
