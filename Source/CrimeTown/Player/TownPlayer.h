#pragma once
#include "CoreMinimal.h"
#include "Core/TownTypes.h"
#include "GameFramework/Character.h"
#include "NPC/TownFigure.h"
#include "Player/TownSheet.h"
#include "TownPlayer.generated.h"

class ATownHud;
class ATownLoot;
class ATownNpc;
class UCameraComponent;
class USpringArmComponent;
class UTownPlayComponent;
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
	virtual void Landed(const FHitResult& Ground) override;
	virtual void TeleportSucceeded(bool bIsATest) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	int32 GetPersonId() const { return PersonId; }
	bool IsJailed() const { return bLockedUp; }
	bool IsAsleep() const { return bAsleep; }
	int32 GetCarried() const { return Carried; }
	int32 GetStashed() const { return Stashed; }
	int32 GetHealth() const { return Health; }
	int32 GetMaxHealth() const { return MaxHealth; }
	float GetBreath() const { return Breath; }
	float GetMaxBreath() const { return MaxBreath; }
	const FTownSheet& GetSheet() const { return Sheet; }
	const FTownOptions& GetOptions() const { return Options; }
	const FString& GetNotice() const { return Notice; }
	const TArray<FString>& GetFeed() const { return Feed; } // every notice since the game started
	ATownNpc* FindNpc() const;  // the one you're looking at
	UTownTalkComponent* GetTalk() const { return Conversation; } // the open conversation, if any
	UTownPlayComponent* GetPlay() const { return MiniGame; }         // the mini-game, if any
	ATownLoot* FindLoot() const;

	// From the screens, on the player's own machine
	void FocusOn(ATownNpc* Who); // null to look away
	ATownNpc* GetFocus() const { return Focus.Get(); }
	void Choose(int32 Index);    // one of GetOptions()
	void LearnPerk(int32 Which) { ServerLearnPerk(Which); }

	// Host only
	void RefreshFromTown();
	void HourPassed();
	Town::Nearby LookAround() const;
	void TakeHit(const ATownNpc* From);
	void GetArrested();

	UFUNCTION(Client, Reliable) void ClientNotice(const FString& Text);

private:
	void MoveForward(float Value);
	void MoveRight(float Value);
	void Look(float Value) { if (!Focus.IsValid()) { AddControllerYawInput(Value); } }
	void LookUp(float Value) { if (!Focus.IsValid()) { AddControllerPitchInput(-Value); } }
	void Interact();
	void InteractPlace();
	template <int32 Page> void OpenPage() { ShowPage(Page); }
	void ShowPage(int32 Page);
	void AimCamera(float DeltaSeconds);
	ATownHud* GetTownHud() const;
	void StartRunning() { ServerRun(true); }
	void StopRunning() { ServerRun(false); }
	void UpdateRunning(float DeltaSeconds);
	void RefreshMenu();
	void RefreshSheet();
	void GoThroughDoors();
	void TakeRide(double X, double Y, double Reach);
	bool WakeInside(double X, double Y); // puts you on the floor of the room there, if the building has one
	void GoWhereTheLawSays();
	void Punch();
	void Grab();
	bool IsNear(const AActor* Other) const;
	virtual bool CanJumpInternal_Implementation() const override;

	UFUNCTION(Server, Reliable) void ServerFocus(ATownNpc* Who);
	UFUNCTION(Server, Reliable) void ServerPunch(ATownNpc* Who, float Height, float Side); // where on them, see Town::PartAt
	UFUNCTION(Server, Reliable) void ServerGrab(ATownLoot* What);
	UFUNCTION(Server, Reliable) void ServerRun(bool bRun);
	UFUNCTION(Server, Reliable) void ServerChoose(int32 What, int32 Extra);
	UFUNCTION(Server, Reliable) void ServerLearnPerk(int32 Which);

	UPROPERTY(Replicated) int32 Carried = 0;
	UPROPERTY(Replicated) int32 Stashed = 0;
	UPROPERTY(Replicated) bool bLockedUp = false;
	UPROPERTY(Replicated) bool bAsleep = false;
	UPROPERTY(Replicated) float WalkSpeed = 480.f;
	UPROPERTY(Replicated) int32 MaxHealth = 100;
	UPROPERTY(Replicated) FTownSheet Sheet;
	UPROPERTY(Replicated) FTownOptions Options;
	UPROPERTY(Replicated) float Breath = 6.f;    // seconds of sprinting left
	UPROPERTY(Replicated) float MaxBreath = 6.f;
	UPROPERTY(ReplicatedUsing = OnRep_Looks) FTownLooks Looks;
	UFUNCTION() void OnRep_Looks();
	void RefreshLooks();
	UPROPERTY() TObjectPtr<UTownFigure> Figure;
	UPROPERTY() TObjectPtr<USpringArmComponent> Arm;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(Replicated) int32 Health = 100;
	int32 PersonId = -1;
	FString Notice;
	double NoticeUntil = 0.0;
	double NextPunch = 0.0;
	double NextChoice = 0.0;
	double NextMenu = 0.0;
	int32 InsideNow = -1;    // the interior this body was last put in
	FVector CameFrom = FVector::ZeroVector;
	int32 HeldIn = 0;        // 0 free, 1 jail, 2 prison
	bool bWantsRun = false;
	double RunDistance = 0.0;
	double FallTop = -1.0e9; // the highest point since your feet left the ground
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTownTalkComponent> Conversation;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UTownPlayComponent> MiniGame;
	TArray<FString> Feed;
	mutable TWeakObjectPtr<ATownNpc> LastLookedAt;
	TWeakObjectPtr<ATownNpc> Focus; // set on the host and on the player's own machine
};
