#include "Player/TownPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TownSim.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "NPC/TownNpc.h"
#include "Net/UnrealNetwork.h"
#include "Player/TownPlayComponent.h"
#include "Player/TownTalkComponent.h"
#include "UI/TownHud.h"
#include "UObject/ConstructorHelpers.h"
#include "World/TownGameMode.h"
#include "World/TownInterior.h"
#include "World/TownProps.h"
#include "World/TownStash.h"
#include "World/TownSubsystem.h"

ATownPlayer::ATownPlayer()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->MaxWalkSpeed = 480.f;
	Conversation = CreateDefaultSubobject<UTownTalkComponent>(TEXT("Conversation"));
	MiniGame = CreateDefaultSubobject<UTownPlayComponent>(TEXT("MiniGame"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Shape(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMeshComponent* Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetStaticMesh(Shape.Object);
	Body->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.7f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(RootComponent);
	Arm->TargetArmLength = 350.f;
	Arm->SocketOffset = FVector(0.f, 50.f, 60.f);
	Arm->bUsePawnControlRotation = true;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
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
	DOREPLIFETIME_CONDITION(ATownPlayer, Sheet, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATownPlayer, Options, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATownPlayer, Breath, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATownPlayer, MaxBreath, COND_OwnerOnly);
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
	Focus.Reset();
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
	Input->BindKey(EKeys::E, IE_Pressed, this, &ATownPlayer::Interact);
	Input->BindKey(EKeys::Q, IE_Pressed, this, &ATownPlayer::InteractPlace);
	Input->BindKey(EKeys::F, IE_Pressed, this, &ATownPlayer::Grab);
	Input->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ATownPlayer::Punch);
	Input->BindKey(EKeys::LeftShift, IE_Pressed, this, &ATownPlayer::StartRunning);
	Input->BindKey(EKeys::LeftShift, IE_Released, this, &ATownPlayer::StopRunning);
	Input->BindKey(EKeys::Tab, IE_Pressed, this, &ATownPlayer::OpenPage<0>);
	Input->BindKey(EKeys::Escape, IE_Pressed, this, &ATownPlayer::OpenPage<0>);
	Input->BindKey(EKeys::K, IE_Pressed, this, &ATownPlayer::OpenPage<1>);
	Input->BindKey(EKeys::M, IE_Pressed, this, &ATownPlayer::OpenPage<2>);
	Input->BindKey(EKeys::J, IE_Pressed, this, &ATownPlayer::OpenPage<3>);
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
		if (GetWorld()->GetTimeSeconds() > NextMenu) { NextMenu = GetWorld()->GetTimeSeconds() + 0.3; RefreshSheet(); RefreshMenu(); }
	}
	if (IsLocallyControlled()) { AimCamera(DeltaSeconds); }
}

bool ATownPlayer::IsNear(const AActor* Other) const
{
	return IsValid(Other) && FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) < FMath::Square(300.f);
}

ATownNpc* ATownPlayer::FindNpc() const
{
	ATownNpc* Best = nullptr;
	double BestScore = 0.35; // cosine of how far off to the side somebody can be
	const FVector Forward = FRotator(0.0, GetControlRotation().Yaw, 0.0).Vector();
	for (TActorIterator<ATownNpc> It(GetWorld()); It; ++It)
	{
		if (It->IsDown() || !IsNear(*It)) { continue; }
		const double Score = FVector::DotProduct((It->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), Forward) + (*It == LastLookedAt.Get() ? 0.12 : 0.0); // so the prompt doesn't flicker between two people
		if (Score > BestScore) { Best = *It; BestScore = Score; }
	}
	LastLookedAt = Best;
	return Best;
}

ATownLoot* ATownPlayer::FindLoot() const
{
	for (TActorIterator<ATownLoot> It(GetWorld()); It; ++It) { if (It->HasLoot() && IsNear(*It)) { return *It; } }
	return nullptr;
}

ATownHud* ATownPlayer::GetTownHud() const
{
	const APlayerController* Human = Cast<APlayerController>(GetController());
	return Human ? Cast<ATownHud>(Human->GetHUD()) : nullptr;
}

void ATownPlayer::Interact()
{
	ATownHud* Hud = GetTownHud();
	if (!Hud || Hud->HasScreen()) { return; }
	ATownNpc* Who = IsAsleep() ? nullptr : FindNpc();
	if (Who) { Hud->OpenPerson(Who); }
	else { InteractPlace(); }
}

void ATownPlayer::InteractPlace()
{
	ATownHud* Hud = GetTownHud();
	const int32 Count = Options.CountIn(Town::ChoiceGroup::Place);
	if (!Hud || Hud->HasScreen() || Count == 0) { return; }
	if (Count > 1) { Hud->OpenPlace(); return; }
	for (int32 Index = 0; Index < Options.Acts.Num(); ++Index) { if (Options.IsIn(Index, Town::ChoiceGroup::Place)) { Choose(Index); return; } }
}

void ATownPlayer::ShowPage(int32 Page) { if (ATownHud* Hud = GetTownHud()) { if (!Hud->HasScreen()) { Hud->OpenMenu(Page); } } }

void ATownPlayer::FocusOn(ATownNpc* Who)
{
	Focus = Who;
	ServerFocus(Who);
}

void ATownPlayer::ServerFocus_Implementation(ATownNpc* Who)
{
	Focus = IsNear(Who) && !Who->IsDown() ? Who : nullptr;
	RefreshMenu();
}

// Closer, lower and turned to the person you're with. Eases back when you look away.
void ATownPlayer::AimCamera(float DeltaSeconds)
{
	const ATownNpc* Who = Focus.Get();
	Arm->TargetArmLength = FMath::FInterpTo(Arm->TargetArmLength, Who ? 120.f : 350.f, DeltaSeconds, 5.f);
	Arm->SocketOffset = FMath::VInterpTo(Arm->SocketOffset, Who ? FVector(0.f, 62.f, 58.f) : FVector(0.f, 50.f, 60.f), DeltaSeconds, 5.f);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, Who ? 62.f : 90.f, DeltaSeconds, 5.f));
	if (!Who || !GetController()) { return; }
	const FVector Way = Who->GetActorLocation() - GetActorLocation();
	FRotator Wanted = Way.Rotation();
	// The camera is over your right shoulder. Turned a little left, they stand near the middle instead of behind you.
	Wanted.Yaw -= FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(45.0 / FMath::Max(1.0, Way.Size2D()), 0.0, 0.5)));
	Wanted.Pitch = FMath::Clamp(Wanted.Pitch - 8.0, -25.0, 10.0); // leaves room for the panel below them
	GetController()->SetControlRotation(FMath::RInterpTo(GetControlRotation(), Wanted, DeltaSeconds, 6.f));
}

void ATownPlayer::Punch() { if (ATownNpc* Who = FindNpc()) { ServerPunch(Who); } }
void ATownPlayer::Grab() { if (ATownLoot* What = FindLoot()) { ServerGrab(What); } }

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
	MaxBreath = Sim.SprintSeconds(PersonId);
	Breath = FMath::Clamp(Breath + (bRunning ? -DeltaSeconds : DeltaSeconds * 0.5f), 0.f, MaxBreath);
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
	// Choices about a person belong to the one you turned to, not to whoever happens to stand around.
	if (Focus.IsValid() && IsNear(Focus.Get()) && !Focus->IsDown()) { Here.Who = Focus->GetPersonId(); }
	const Town::Player* Self = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().FindPlayer(PersonId);
	if (Self && Self->Inside != -1)
	{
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
	FindStash(GetWorld(), Me, Here);
	if (const ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>()) { Here.Witnesses = Mode->WitnessesOf(this); }
	return Here;
}

void ATownPlayer::RefreshMenu()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const Town::Nearby Here = LookAround();
	FTownOptions Fresh;
	Fresh.Version = Options.Version;
	for (const Town::Choice& Next : Sim.Choices(PersonId, Here))
	{
		Fresh.Labels.Add(ToUnreal(Next.Label));
		Fresh.Acts.Add(static_cast<int32>(Next.What));
		Fresh.Extras.Add(Next.Extra);
	}
	Fresh.Place = ToUnreal(Sim.PlaceName(PersonId, Here));
	const Town::PersonCard Card = Sim.CardOf(PersonId, Here.Who);
	Fresh.PersonId = Here.Who;
	Fresh.Name = ToUnreal(Card.Name);
	Fresh.About = ToUnreal(Card.About);
	Fresh.Trust = Card.Trust;
	Fresh.Fear = Card.Fear;
	Fresh.Respect = Card.Respect;
	Fresh.Love = Card.Love;
	if (Options.Version > 0 && FTownOptions::StaticStruct()->CompareScriptStruct(&Fresh, &Options, PPF_None)) { return; }
	++Fresh.Version;
	Options = MoveTemp(Fresh);
}

void ATownPlayer::RefreshSheet()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const Town::Player* Me = Sim.FindPlayer(PersonId);
	if (!Me) { return; }
	FTownSheet Fresh;
	Fresh.Version = Sheet.Version;
	Fresh.bReady = Me->Ready != 0;
	Fresh.bWoman = Me->Woman != 0;
	Fresh.Points = Me->Points;
	Fresh.Hunger = Me->Hunger;
	Fresh.Tired = Me->Tired;
	Fresh.Lonely = Me->Lonely;
	Fresh.Wanted = Sim.WantedLevel(PersonId);
	Fresh.Lives = Me->Lives;
	Fresh.Employer = Me->Employer;
	Fresh.Reputation = ToUnreal(Sim.Reputation(PersonId));
	for (const int Value : Me->Traits) { Fresh.Traits.Add(Value); }
	for (const int Value : Me->Practice) { Fresh.Practice.Add(Value); }
	for (const int Learned : Me->Perks) { Fresh.Perks.Add(Learned); }
	for (const Town::JournalEntry& Next : Sim.Journal(PersonId))
	{
		Fresh.Headings.Add(ToUnreal(Next.Heading));
		Fresh.Entries.Add(ToUnreal(Next.Text));
	}
	Fresh.bIndoors = Me->Inside != -1 || bLockedUp;
	if (Fresh.bIndoors) { Fresh.MapSpot = bLockedUp ? FVector(-9830.0, -38920.0, 0.0) : !CameFrom.IsZero() ? CameFrom : Me->Inside >= 0 ? HouseFront(Me->Inside) : ATownGameMode::PlayerSpawn().GetLocation(); }
	if (Sheet.Version > 0 && FTownSheet::StaticStruct()->CompareScriptStruct(&Fresh, &Sheet, PPF_None)) { return; }
	++Fresh.Version;
	Sheet = MoveTemp(Fresh);
}

void ATownPlayer::Choose(int32 Index)
{
	if (Options.Acts.IsValidIndex(Index) && Options.Extras.IsValidIndex(Index)) { ServerChoose(Options.Acts[Index], Options.Extras[Index]); }
}

void ATownPlayer::ServerLearnPerk_Implementation(int32 Which)
{
	// The brain checks the level, the order and the points.
	const std::string Line = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().LearnPerk(PersonId, static_cast<Town::Perk>(Which));
	if (Line.empty()) { return; }
	ClientNotice(ToUnreal(Line));
	RefreshFromTown();
}

void ATownPlayer::ServerChoose_Implementation(int32 What, int32 Extra)
{
	const double Now = GetWorld()->GetRealTimeSeconds(); // the menu can be used while the game is paused
	if (Now < NextChoice || What < 0) { return; }
	NextChoice = Now + 0.1;
	// The town checks the choice against what is really on offer here, so a client can't make one up.
	const std::string Line = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Do(PersonId, LookAround(), static_cast<Town::Act>(What), Extra);
	RefreshFromTown();
	if (!Line.empty() && Sheet.bReady) { ClientNotice(ToUnreal(Line)); } // the start screen shows its own points
	if (ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>()) { Mode->SyncPeople(); Mode->SetClockSpeed(); }
	RefreshMenu(); // people may have moved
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
	for (const std::string& News : Sim.TakeMessages(PersonId)) { ClientNotice(ToUnreal(News)); }
	GoThroughDoors();
	GoWhereTheLawSays();
	if (const int32 Harm = Sim.TakeHarm(PersonId)) { TakeHit(Harm); }
	RefreshSheet();
	RefreshMenu(); // Tick stops while the game is paused, and the start screen and pause menu need these too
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
	Feed.Add(Text);
	// Several things can happen at once, so keep the last few lines.
	TArray<FString> Lines;
	Notice.ParseIntoArrayLines(Lines);
	Lines.Add(Text);
	while (Lines.Num() > 5) { Lines.RemoveAt(0); }
	Notice = FString::Join(Lines, TEXT("\n"));
	NoticeUntil = GetWorld()->GetTimeSeconds() + 6.0 + Text.Len() * 0.04;
}
