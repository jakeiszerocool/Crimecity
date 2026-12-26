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
#include "Player/TownTalkComponent.h"
#include "UI/STownChatBox.h"
#include "UObject/ConstructorHelpers.h"
#include "World/TownGameMode.h"
#include "World/TownInterior.h"
#include "World/TownProps.h"
#include "World/TownSubsystem.h"

ATownPlayer::ATownPlayer()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->MaxWalkSpeed = 480.f;
	Conversation = CreateDefaultSubobject<UTownTalkComponent>(TEXT("Conversation"));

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
	DOREPLIFETIME(ATownPlayer, bLockedUp);
	DOREPLIFETIME(ATownPlayer, bAsleep);
	DOREPLIFETIME(ATownPlayer, WalkSpeed);
	DOREPLIFETIME_CONDITION(ATownPlayer, MaxHealth, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATownPlayer, Status, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATownPlayer, MenuLabels, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATownPlayer, MenuActs, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATownPlayer, MenuExtras, COND_OwnerOnly);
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
	RefreshFromTown();
	CameFrom = FVector::ZeroVector; // a saved game can start indoors
	Health = MaxHealth;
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
	Input->BindKey(EKeys::LeftShift, IE_Pressed, this, &ATownPlayer::StartRunning);
	Input->BindKey(EKeys::LeftShift, IE_Released, this, &ATownPlayer::StopRunning);
	Input->BindKey(EKeys::One, IE_Pressed, this, &ATownPlayer::PickSlot<0>);
	Input->BindKey(EKeys::Two, IE_Pressed, this, &ATownPlayer::PickSlot<1>);
	Input->BindKey(EKeys::Three, IE_Pressed, this, &ATownPlayer::PickSlot<2>);
	Input->BindKey(EKeys::Four, IE_Pressed, this, &ATownPlayer::PickSlot<3>);
	Input->BindKey(EKeys::Five, IE_Pressed, this, &ATownPlayer::PickSlot<4>);
	Input->BindKey(EKeys::Six, IE_Pressed, this, &ATownPlayer::PickSlot<5>);
	Input->BindKey(EKeys::Seven, IE_Pressed, this, &ATownPlayer::PickSlot<6>);
	Input->BindKey(EKeys::Eight, IE_Pressed, this, &ATownPlayer::PickSlot<7>);
	Input->BindKey(EKeys::Nine, IE_Pressed, this, &ATownPlayer::NextPage);
}

void ATownPlayer::MoveForward(float Value)
{
	if (Value != 0.f && !IsAsleep()) { AddMovementInput(FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::X), Value); }
}

void ATownPlayer::MoveRight(float Value)
{
	if (Value != 0.f && !IsAsleep()) { AddMovementInput(FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y), Value); }
}

void ATownPlayer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Notice.IsEmpty() && GetWorld()->GetTimeSeconds() > NoticeUntil) { Notice.Empty(); }
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	if (HasAuthority() && PersonId >= 0)
	{
		UpdateRunning(DeltaSeconds);
		if (GetWorld()->GetTimeSeconds() > NextMenu) { NextMenu = GetWorld()->GetTimeSeconds() + 0.3; RefreshMenu(); }
	}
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
	if (!Human || !Who || ChatBox.IsValid() || IsAsleep() || !GEngine || !GEngine->GameViewport) { return; }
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
	if (IsAsleep() || !IsNear(Who) || Now < NextTalk || Line.Len() > 300) { return; }
	NextTalk = Now + 1.0;
	Who->HearFrom(this, Line);
}

void ATownPlayer::ServerPunch_Implementation(ATownNpc* Who)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (IsAsleep() || !IsNear(Who) || Now < NextPunch) { return; }
	NextPunch = Now + 0.5;
	Who->TakeHit(this);
}

void ATownPlayer::ServerGrab_Implementation(ATownLoot* What)
{
	if (!IsJailed() && IsNear(What)) { What->Grab(this); }
}

void ATownPlayer::ServerRun_Implementation(bool bRun) { bWantsRun = bRun; }

void ATownPlayer::UpdateRunning(float DeltaSeconds)
{
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const double Speed = GetVelocity().Size2D();
	const bool bRunning = bWantsRun && Breath > 0.f && Speed > 100.0;
	Breath = FMath::Clamp(Breath + (bRunning ? -DeltaSeconds : DeltaSeconds * 0.5f), 0.f, Sim.SprintSeconds(PersonId));
	if (Breath <= 0.f) { bWantsRun = false; } // out of breath: let go of the key and catch it again
	WalkSpeed = 480.f * Sim.SpeedFactor(PersonId) * (bRunning ? 1.45f : 1.f);
	if (!bRunning) { return; }
	RunDistance += Speed * DeltaSeconds;
	if (RunDistance < 5000.0) { return; } // every 50 meters
	Sim.Ran(PersonId, static_cast<int32>(RunDistance / 100.0));
	RunDistance = 0.0;
	RefreshFromTown();
}

Town::Nearby ATownPlayer::LookAround() const
{
	Town::Nearby Here;
	const FVector Me = GetActorLocation();
	const Town::Player* Self = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().FindPlayer(PersonId);
	if (Self && Self->Inside != -1)
	{
		if (const ATownNpc* Person = FindNpc()) { Here.Who = Person->GetPersonId(); }
		Here.AtDoor = ATownInterior::IsAtDoor(Self->Inside, Me);
		Here.Item = ATownInterior::ItemNear(Self->Inside, Me);
		for (int32 Index = 0; Index < static_cast<int32>(Town::Spots().size()); ++Index)
		{
			const Town::Spot& Known = Town::Spots()[Index];
			if (Known.What == Town::Spot::Kind::Bed && Self->Inside == Town::Sim::HomeInside(static_cast<int32>(Known.Bed))) { Here.Spot = Index; }
		}
		if (const ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>()) { Here.Witnesses = Mode->WitnessesOf(this); }
		return Here;
	}
	const auto IsWithin = [&Me](float X, float Y, float Reach) { return FVector::DistSquared2D(Me, FVector(X, Y, 0.0)) < FMath::Square(static_cast<double>(Reach)); };
	if (const ATownNpc* Person = FindNpc()) { Here.Who = Person->GetPersonId(); }
	for (int32 Index = 0; Index < static_cast<int32>(Town::Workplaces().size()); ++Index)
	{
		const Town::Workplace& Work = Town::Workplaces()[Index];
		if (IsWithin(Work.X, Work.Y, Work.Reach)) { Here.Work = Index; }
	}
	for (int32 Index = 0; Index < static_cast<int32>(Town::Spots().size()); ++Index)
	{
		const Town::Spot& Known = Town::Spots()[Index];
		if (IsWithin(Known.X, Known.Y, Known.Reach)) { Here.Spot = Index; }
	}
	Here.Court = IsWithin(-9830.f, -38920.f, 4500.f);
	if (Here.Spot < 0 && Here.Work < 0) { Here.House = FindHouse(Me, 1300.0); }
	if (const ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>()) { Here.Witnesses = Mode->WitnessesOf(this); }
	return Here;
}

void ATownPlayer::RefreshMenu()
{
	TArray<FString> Labels;
	TArray<int32> Acts, Extras;
	for (const Town::Choice& Next : GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Choices(PersonId, LookAround()))
	{
		Labels.Add(ToUnreal(Next.Label));
		Acts.Add(static_cast<int32>(Next.What));
		Extras.Add(Next.Extra);
	}
	MenuLabels = Labels;
	MenuActs = Acts;
	MenuExtras = Extras;
}

void ATownPlayer::NextPage() { MenuPage = (MenuPage + 1) * 8 < MenuLabels.Num() ? MenuPage + 1 : 0; }

void ATownPlayer::Pick(int32 Slot)
{
	if (MenuPage * 8 >= MenuActs.Num()) { MenuPage = 0; }
	const int32 Index = MenuPage * 8 + Slot;
	if (MenuActs.IsValidIndex(Index) && MenuExtras.IsValidIndex(Index)) { ServerChoose(MenuActs[Index], MenuExtras[Index]); }
	MenuPage = 0;
}

void ATownPlayer::ServerChoose_Implementation(int32 What, int32 Extra)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextChoice || What < 0) { return; }
	NextChoice = Now + 0.2;
	// The town checks the choice against what is really on offer here, so a client can't make one up.
	const std::string Line = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Do(PersonId, LookAround(), static_cast<Town::Act>(What), Extra);
	RefreshFromTown();
	if (!Line.empty()) { ClientNotice(ToUnreal(Line)); }
	if (ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>()) { Mode->SyncPeople(); Mode->SetClockSpeed(); }
	RefreshMenu();
}

void ATownPlayer::RefreshFromTown()
{
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const Town::Player* Me = Sim.FindPlayer(PersonId);
	if (!Me) { return; }
	Carried = Me->Carried;
	Stashed = Me->Stashed;
	bAsleep = Me->Asleep > 0;
	MaxHealth = Sim.MaxHealth(PersonId);
	Health = FMath::Min(Health, MaxHealth);
	Status = ToUnreal(Sim.StatusText(PersonId));
	for (const std::string& News : Sim.TakeMessages(PersonId)) { ClientNotice(ToUnreal(News)); }
	GoThroughDoors();
	GoWhereTheLawSays();
	if (const int32 Harm = Sim.TakeHarm(PersonId)) { TakeHit(Harm); }
}

void ATownPlayer::GoThroughDoors()
{
	const Town::Player* Me = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().FindPlayer(PersonId);
	if (!Me || Me->Inside == InsideNow) { return; }
	const int32 Left = InsideNow;
	InsideNow = Me->Inside;
	if (InsideNow == -1)
	{
		// After loading a game nobody remembers where you came from, so a house lets you out at its front.
		const FVector Out = !CameFrom.IsZero() ? CameFrom : Left >= 0 ? HouseFront(Left) : ATownGameMode::PlayerSpawn().GetLocation();
		TeleportTo(Out, GetActorRotation());
		CameFrom = FVector::ZeroVector;
		return;
	}
	if (Left == -1) { CameFrom = GetActorLocation(); }
	if (ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>()) { Mode->SyncPeople(); } // the rooms have to be there first
	TeleportTo(ATownInterior::EntrySpot(InsideNow), FRotator(0.0, 90.0, 0.0), false, true);
}

void ATownPlayer::GoWhereTheLawSays()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const Town::Player* Me = Sim.FindPlayer(PersonId);
	bLockedUp = Sim.InCustody(PersonId);
	const int32 Wanted = !bLockedUp ? 0 : Me && Me->JailHours > 0 && Me->InPrison ? 2 : 1;
	if (Wanted == HeldIn) { return; }
	HeldIn = Wanted;
	const FVector To = Wanted == 0 ? FVector(-9830.0 + 3000.0, -38920.0, 120.0) : LockupSpot(Wanted == 2); // people are let out at the courthouse
	TeleportTo(To, FRotator::ZeroRotator);
}

void ATownPlayer::HourPassed()
{
	const Town::Player* Me = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().FindPlayer(PersonId);
	if (Me && Me->Hunger < 80) { Health = FMath::Min(Health + 6, MaxHealth); } // heals if you eat
	RefreshFromTown();
}

void ATownPlayer::BackToStart()
{
	RefreshFromTown();
	Health = MaxHealth;
	const FVector To = HeldIn == 0 ? ATownGameMode::PlayerSpawn().GetLocation() : LockupSpot(HeldIn == 2);
	TeleportTo(To, ATownGameMode::PlayerSpawn().Rotator());
	GetGameInstance()->GetSubsystem<UTownSubsystem>()->SaveTown();
}

void ATownPlayer::TakeHit(int32 Damage)
{
	Health -= Damage;
	if (Health > 0) { return; }
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const int32 Lost = Sim.LoseCarried(PersonId);
	Sim.StepOutside(PersonId);
	BackToStart();
	ClientNotice(FString::Printf(TEXT("You died and lost the $%d you were carrying."), Lost));
}

void ATownPlayer::GetArrested()
{
	if (IsJailed()) { return; }
	const int32 Lost = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Arrest(PersonId);
	RefreshFromTown();
	Health = MaxHealth;
	ClientNotice(FString::Printf(TEXT("Busted. The cops took $%d."), Lost));
	if (ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>()) { Mode->SyncPeople(); Mode->SetClockSpeed(); }
	GetGameInstance()->GetSubsystem<UTownSubsystem>()->SaveTown();
}

void ATownPlayer::ClientNotice_Implementation(const FString& Text)
{
	// Several things can happen at once, so keep the last few lines.
	TArray<FString> Lines;
	Notice.ParseIntoArrayLines(Lines);
	Lines.Add(Text);
	while (Lines.Num() > 5) { Lines.RemoveAt(0); }
	Notice = FString::Join(Lines, TEXT("\n"));
	NoticeUntil = GetWorld()->GetTimeSeconds() + 6.0 + Text.Len() * 0.04;
}
