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

// The one place that talks to the online AI. Runs on the host only.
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
	FString BuildBody(const FString& SystemPrompt, const TArray<FTownChatLine>& History) const;
	bool ReadReply(const FString& Body, FTownAiReply& Reply, int32& InputTokens, int32& OutputTokens) const;
	void LoadSpend();
	void SaveSpend() const;

	Town::SpendGuard Guard;
	FString Key;
	FString Month;
	int32 InFlight = 0;
};
