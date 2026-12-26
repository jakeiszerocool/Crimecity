#pragma once
#include "CoreMinimal.h"
#include "Core/TownTypes.h"
#include "GameFramework/Character.h"
#include "TownPlayer.generated.h"

class ATownLoot;
class ATownNpc;
class SWidget;
class UTownTalkComponent;

UCLASS()
class ATownPlayer : public ACharacter
{
	GENERATED_BODY()

public:
	ATownPlayer();
	virtual void PossessedBy(AController* NewController) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	int32 GetPersonId() const { return PersonId; }
	bool IsJailed() const { return bLockedUp; }
	bool IsAsleep() const { return bAsleep; }
	int32 GetCarried() const { return Carried; }
	int32 GetStashed() const { return Stashed; }
	int32 GetHealth() const { return Health; }
	int32 GetMaxHealth() const { return MaxHealth; }
	const FString& GetStatus() const { return Status; }
	const TArray<FString>& GetMenu() const { return MenuLabels; }
	int32 GetMenuPage() const { return MenuPage; }
	const FString& GetNotice() const { return Notice; }
	UTownTalkComponent* GetTalk() const { return Conversation; } // the open conversation, if any
	ATownNpc* FindNpc() const;
	ATownLoot* FindLoot() const;

	// Host only
	void RefreshFromTown();
	void HourPassed();
	Town::Nearby LookAround() const;
	void TakeHit(int32 Damage);
	void GetArrested();

	UFUNCTION(Client, Reliable) void ClientNotice(const FString& Text);

private:
	void MoveForward(float Value);
	void MoveRight(float Value);
	void Look(float Value) { AddControllerYawInput(Value); }
	void LookUp(float Value) { AddControllerPitchInput(-Value); }
	void Talk();
	template <int32 Slot> void PickSlot() { Pick(Slot); }
	void Pick(int32 Slot);
	void NextPage();
	void StartRunning() { ServerRun(true); }
	void StopRunning() { ServerRun(false); }
	void UpdateRunning(float DeltaSeconds);
	void RefreshMenu();
	void GoThroughDoors();
	void GoWhereTheLawSays();
	void Punch();
	void Grab();
	void CloseChat();
	void BackToStart();
	bool IsNear(const AActor* Other) const;

	UFUNCTION(Server, Reliable) void ServerTalk(ATownNpc* Who, const FString& Line);
	UFUNCTION(Server, Reliable) void ServerPunch(ATownNpc* Who);
	UFUNCTION(Server, Reliable) void ServerGrab(ATownLoot* What);
	UFUNCTION(Server, Reliable) void ServerRun(bool bRun);
	UFUNCTION(Server, Reliable) void ServerChoose(int32 What, int32 Extra);

	UPROPERTY(Replicated) int32 Carried = 0;
	UPROPERTY(Replicated) int32 Stashed = 0;
	UPROPERTY(Replicated) bool bLockedUp = false;
	UPROPERTY(Replicated) bool bAsleep = false;
	UPROPERTY(Replicated) float WalkSpeed = 480.f;
	UPROPERTY(Replicated) int32 MaxHealth = 100;
	UPROPERTY(Replicated) FString Status;            // skills, needs, work, court, family
	UPROPERTY(Replicated) TArray<FString> MenuLabels; // what the number keys do right now
	UPROPERTY(Replicated) TArray<int32> MenuActs;
	UPROPERTY(Replicated) TArray<int32> MenuExtras;
	UPROPERTY(Replicated) int32 Health = 100;
	int32 PersonId = -1;
	FString Notice;
	double NoticeUntil = 0.0;
	double NextTalk = 0.0;
	double NextPunch = 0.0;
	double NextChoice = 0.0;
	double NextMenu = 0.0;
	int32 MenuPage = 0;
	int32 InsideNow = -1;    // the interior this body was last put in
	FVector CameFrom = FVector::ZeroVector;
	int32 HeldIn = 0;        // 0 free, 1 jail, 2 prison
	bool bWantsRun = false;
	float Breath = 6.f;      // seconds of sprinting left
	double RunDistance = 0.0;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTownTalkComponent> Conversation;
	TSharedPtr<SWidget> ChatBox;
	TWeakObjectPtr<ATownNpc> ChatWith;
};
