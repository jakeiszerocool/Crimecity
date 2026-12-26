#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TownTalkComponent.generated.h"

class ATownNpc;

USTRUCT()
struct FTownTalkLine
{
	GENERATED_BODY()
	UPROPERTY() bool bFromPlayer = false;
	UPROPERTY() FString Text;
};

// The conversation a player is having. The host runs it; the player's own screen reads it and sends lines.
UCLASS()
class UTownTalkComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTownTalkComponent();

	// For the player's own screen
	void Start(ATownNpc* Who);
	void SayLine(const FString& Line); // typed, or one of the suggestions
	void Stop();
	ATownNpc* GetPerson() const { return Person; }                          // null when no conversation is open
	const TArray<FTownTalkLine>& GetLines() const { return Lines; }         // stays readable after it ends, until the next one starts
	const TArray<FString>& GetSuggestions() const { return Suggestions; }
	const FString& GetMood() const { return Mood; }                         // "wary of you"
	bool IsThinking() const { return bThinking; }
	FSimpleMulticastDelegate OnChanged;

	// Host only. Ignored unless the conversation is with this person.
	void HostAddLine(ATownNpc* Who, bool bFromPlayer, const FString& Text);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION(Server, Reliable) void ServerStart(ATownNpc* Who);
	UFUNCTION(Server, Reliable) void ServerSay(const FString& Line);
	UFUNCTION(Server, Reliable) void ServerStop();
	UFUNCTION() void OnRep_Talk() { OnChanged.Broadcast(); }

	bool CanTalkTo(const ATownNpc* Who, double Reach) const;
	void HostEnd();
	void HostRefresh();

	UPROPERTY(ReplicatedUsing = OnRep_Talk) TObjectPtr<ATownNpc> Person;
	UPROPERTY(ReplicatedUsing = OnRep_Talk) TArray<FTownTalkLine> Lines;
	UPROPERTY(ReplicatedUsing = OnRep_Talk) TArray<FString> Suggestions;
	UPROPERTY(ReplicatedUsing = OnRep_Talk) FString Mood;
	UPROPERTY(ReplicatedUsing = OnRep_Talk) bool bThinking = false;
	double NextLine = 0.0;
};
