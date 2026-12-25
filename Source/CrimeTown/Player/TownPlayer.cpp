#include "Player/TownPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TownSim.h"
#include "CrimeTown.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "NPC/TownNpc.h"
#include "Net/UnrealNetwork.h"
#include "UI/STownChatBox.h"
#include "UObject/ConstructorHelpers.h"
#include "World/TownGameMode.h"
#include "World/TownProps.h"
#include "World/TownSubsystem.h"

ATownPlayer::ATownPlayer()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->MaxWalkSpeed = 480.f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Shape(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMeshComponent* Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetStaticMesh(Shape.Object);
	Body->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.7f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	USpringArmComponent* Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(RootComponent);
	Arm->TargetArmLength = 350.f;
	Arm->SocketOffset = FVector(0.f, 50.f, 60.f);
	Arm->bUsePawnControlRotation = true;
	UCameraComponent* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Arm);
}

void ATownPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATownPlayer, Carried, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATownPlayer, Stashed, COND_OwnerOnly);
	DOREPLIFETIME(ATownPlayer, JailHours);
	DOREPLIFETIME_CONDITION(ATownPlayer, Health, COND_OwnerOnly);
}

void ATownPlayer::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	const APlayerController* Human = Cast<APlayerController>(NewController);
	if (!Human) { return; }
	// The host is always "Player One", so solo progress survives a change of PC name.
	// TODO(co-op): give guests a lasting identity. For now they are matched by order of joining.
	FString Name = TEXT("Player One");
	if (!Human->IsLocalController())
	{
		int32 Order = 1;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It && It->Get() != Human; ++It) { ++Order; }
		Name = FString::Printf(TEXT("Player %d"), FMath::Max(2, Order));
	}
	PersonId = GetGameInstance()->GetSubsystem<UTownSubsystem>()->FindOrAddPlayer(Name);
	RefreshMoney();
}

void ATownPlayer::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CloseChat();
	Super::EndPlay(EndPlayReason);
}

void ATownPlayer::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	// WASD is mapped in Config/DefaultInput.ini, because BindAxisKey is meant for real axes like the mouse.
	Input->BindAxis(TEXT("MoveForward"), this, &ATownPlayer::MoveForward);
	Input->BindAxis(TEXT("MoveRight"), this, &ATownPlayer::MoveRight);
	Input->BindAxisKey(EKeys::MouseX, this, &ATownPlayer::Look);
	Input->BindAxisKey(EKeys::MouseY, this, &ATownPlayer::LookUp);
	Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ACharacter::Jump);
	Input->BindKey(EKeys::E, IE_Pressed, this, &ATownPlayer::Talk);
	Input->BindKey(EKeys::F, IE_Pressed, this, &ATownPlayer::Grab);
	Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ATownPlayer::Punch);
}

void ATownPlayer::MoveForward(float Value)
{
	if (Value != 0.f && !IsJailed()) { AddMovementInput(FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::X), Value); }
}

void ATownPlayer::MoveRight(float Value)
{
	if (Value != 0.f && !IsJailed()) { AddMovementInput(FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y), Value); }
}

void ATownPlayer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Notice.IsEmpty() && GetWorld()->GetTimeSeconds() > NoticeUntil) { Notice.Empty(); }
	if (HasAuthority() && JailHours > 0) { RefreshMoney(); } // picks up time served
	if (ChatBox.IsValid() && (!ChatWith.IsValid() || ChatWith->IsDown())) { CloseChat(); }
}

bool ATownPlayer::IsNear(const AActor* Other) const
{
	return IsValid(Other) && FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) < FMath::Square(300.f);
}

ATownNpc* ATownPlayer::FindNpc() const
{
	ATownNpc* Best = nullptr;
	double BestDistance = TNumericLimits<double>::Max();
	for (TActorIterator<ATownNpc> It(GetWorld()); It; ++It)
	{
		const double Distance = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (!It->IsDown() && IsNear(*It) && Distance < BestDistance) { Best = *It; BestDistance = Distance; }
	}
	return Best;
}

ATownLoot* ATownPlayer::FindLoot() const
{
	for (TActorIterator<ATownLoot> It(GetWorld()); It; ++It) { if (It->HasLoot() && IsNear(*It)) { return *It; } }
	return nullptr;
}

void ATownPlayer::Talk()
{
	APlayerController* Human = Cast<APlayerController>(GetController());
	ATownNpc* Who = FindNpc();
	if (!Human || !Who || ChatBox.IsValid() || IsJailed() || !GEngine || !GEngine->GameViewport) { return; }
	ChatWith = Who;
	const TSharedRef<STownChatBox> Box = SNew(STownChatBox)
		.PersonName(Who->GetPersonName())
		.OnSend_Lambda([this](const FString& Line)
		{
			if (ChatWith.IsValid() && !Line.TrimStartAndEnd().IsEmpty()) { ServerTalk(ChatWith.Get(), Line.Left(300)); }
			CloseChat();
		});
	ChatBox = Box;
	GEngine->GameViewport->AddViewportWidgetContent(Box, 10);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Box->GetTextBox());
	Human->SetInputMode(Mode);
	Human->SetShowMouseCursor(true);
}

void ATownPlayer::CloseChat()
{
	if (!ChatBox.IsValid()) { return; }
	const TSharedRef<SWidget> Closing = ChatBox.ToSharedRef(); // keep it alive while it finishes its own event
	ChatBox.Reset();
	ChatWith.Reset();
	if (GEngine && GEngine->GameViewport) { GEngine->GameViewport->RemoveViewportWidgetContent(Closing); }
	if (APlayerController* Human = Cast<APlayerController>(GetController()))
	{
		Human->SetInputMode(FInputModeGameOnly());
		Human->SetShowMouseCursor(false);
	}
}

void ATownPlayer::Punch() { if (ATownNpc* Who = FindNpc()) { ServerPunch(Who); } }
void ATownPlayer::Grab() { if (ATownLoot* What = FindLoot()) { ServerGrab(What); } }

void ATownPlayer::ServerTalk_Implementation(ATownNpc* Who, const FString& Line)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (IsJailed() || !IsNear(Who) || Now < NextTalk || Line.Len() > 300) { return; }
	NextTalk = Now + 1.0;
	Who->HearFrom(this, Line);
}

void ATownPlayer::ServerPunch_Implementation(ATownNpc* Who)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (IsJailed() || !IsNear(Who) || Now < NextPunch) { return; }
	NextPunch = Now + 0.5;
	Who->TakeHit(this);
}

void ATownPlayer::ServerGrab_Implementation(ATownLoot* What)
{
	if (!IsJailed() && IsNear(What)) { What->Grab(this); }
}

void ATownPlayer::RefreshMoney()
{
	const Town::Player* Me = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().FindPlayer(PersonId);
	if (!Me) { return; }
	Carried = Me->Carried;
	Stashed = Me->Stashed;
	JailHours = Me->JailHours;
}

void ATownPlayer::BackToStart()
{
	Health = 100;
	RefreshMoney();
	TeleportTo(ATownGameMode::PlayerSpawn().GetLocation(), ATownGameMode::PlayerSpawn().Rotator());
	GetGameInstance()->GetSubsystem<UTownSubsystem>()->SaveTown();
}

void ATownPlayer::TakeHit(int32 Damage)
{
	Health -= Damage;
	if (Health > 0) { return; }
	const int32 Lost = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().LoseCarried(PersonId);
	BackToStart();
	ClientNotice(FString::Printf(TEXT("You died and lost the $%d you were carrying."), Lost));
}

void ATownPlayer::GetArrested()
{
	if (IsJailed()) { return; }
	const int32 Lost = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Arrest(PersonId, 1);
	BackToStart();
	ClientNotice(FString::Printf(TEXT("Busted. The cops took $%d."), Lost));
}

void ATownPlayer::ClientNotice_Implementation(const FString& Text)
{
	Notice = Text;
	NoticeUntil = GetWorld()->GetTimeSeconds() + 6.0;
}
