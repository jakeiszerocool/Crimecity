#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TownPlayer.generated.h"

class ATownLoot;
class ATownNpc;
class SWidget;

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
	bool IsJailed() const { return JailHours > 0; }
	int32 GetJailHours() const { return JailHours; }
	int32 GetCarried() const { return Carried; }
	int32 GetStashed() const { return Stashed; }
	int32 GetHealth() const { return Health; }
	const FString& GetNotice() const { return Notice; }
	ATownNpc* FindNpc() const;
	ATownLoot* FindLoot() const;

	// Host only
	void RefreshMoney();
	void TakeHit(int32 Damage);
	void GetArrested();

	UFUNCTION(Client, Reliable) void ClientNotice(const FString& Text);

private:
	void MoveForward(float Value);
	void MoveBack(float Value) { MoveForward(-Value); }
	void MoveRight(float Value);
	void MoveLeft(float Value) { MoveRight(-Value); }
	void Look(float Value) { AddControllerYawInput(Value); }
	void LookUp(float Value) { AddControllerPitchInput(-Value); }
	void Talk();
	void Punch();
	void Grab();
	void CloseChat();
	void BackToStart();
	bool IsNear(const AActor* Other) const;

	UFUNCTION(Server, Reliable) void ServerTalk(ATownNpc* Who, const FString& Line);
	UFUNCTION(Server, Reliable) void ServerPunch(ATownNpc* Who);
	UFUNCTION(Server, Reliable) void ServerGrab(ATownLoot* What);

	UPROPERTY(Replicated) int32 Carried = 0;
	UPROPERTY(Replicated) int32 Stashed = 0;
	UPROPERTY(Replicated) int32 JailHours = 0;
	UPROPERTY(Replicated) int32 Health = 100;
	int32 PersonId = -1;
	FString Notice;
	double NoticeUntil = 0.0;
	double NextTalk = 0.0;
	double NextPunch = 0.0;
	TSharedPtr<SWidget> ChatBox;
	TWeakObjectPtr<ATownNpc> ChatWith;
};
