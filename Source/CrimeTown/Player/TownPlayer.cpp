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
#include "World/TownBarricades.h"
#include "World/TownGameMode.h"
#include "World/TownInterior.h"
#include "World/TownLand.h"
#include "World/TownLots.h"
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

	Figure = CreateDefaultSubobject<UTownFigure>(TEXT("Figure"));
	Figure->SetupAttachment(RootComponent);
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
	DOREPLIFETIME(ATownPlayer, Looks);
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
	Input->BindKey(EKeys::Tab, IE_Pressed, this, &ATownPlayer::OpenPage<ETownPage::You>);
	Input->BindKey(EKeys::Escape, IE_Pressed, this, &ATownPlayer::OpenPage<ETownPage::You>);
	Input->BindKey(EKeys::B, IE_Pressed, this, &ATownPlayer::OpenPage<ETownPage::Body>);
	Input->BindKey(EKeys::K, IE_Pressed, this, &ATownPlayer::OpenPage<ETownPage::Tree>);
	Input->BindKey(EKeys::M, IE_Pressed, this, &ATownPlayer::OpenPage<ETownPage::Map>);
	Input->BindKey(EKeys::J, IE_Pressed, this, &ATownPlayer::OpenPage<ETownPage::Journal>);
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
		if (GetWorld()->GetTimeSeconds() > NextMenu) { NextMenu = GetWorld()->GetTimeSeconds() + 0.3; RefreshSheet(); RefreshMenu(); RefreshLooks(); }
	}
	Figure->Walk(static_cast<float>(GetVelocity().Size2D()), DeltaSeconds);
	const double Feet = GetActorLocation().Z;
	FallTop = GetCharacterMovement()->IsFalling() ? FMath::Max(FallTop, Feet) : Feet;
	if (IsLocallyControlled()) { AimCamera(DeltaSeconds); }
}

// The higher the fall, the more breaks. The town decides what.
void ATownPlayer::Landed(const FHitResult& Ground)
{
	Super::Landed(Ground);
	const double Meters = (FallTop - GetActorLocation().Z) / 100.0;
	FallTop = GetActorLocation().Z;
	if (!HasAuthority() || PersonId < 0 || Meters <= 2.5) { return; }
	GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Fell(PersonId, static_cast<float>(Meters));
	RefreshFromTown();
}

// Being put somewhere else is not a fall.
void ATownPlayer::TeleportSucceeded(bool bIsATest)
{
	Super::TeleportSucceeded(bIsATest);
	if (!bIsATest) { FallTop = GetActorLocation().Z; }
}

bool ATownPlayer::CanJumpInternal_Implementation() const { return MaxBreath > 0.f && !IsAsleep() && Super::CanJumpInternal_Implementation(); } // not on a broken leg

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

// Where you look is where it lands: up for the head, down for the legs, off to the side for an arm.
void ATownPlayer::Punch()
{
	ATownNpc* Who = FindNpc();
	if (!Who) { return; }
	const FVector Way = Who->GetActorLocation() - GetActorLocation();
	const FVector At = FRotator(0.0, GetControlRotation().Yaw, 0.0).Vector() * Way.Size2D() - FVector(Way.X, Way.Y, 0.0);
	const float Pitch = static_cast<float>(FRotator::NormalizeAxis(GetControlRotation().Pitch));
	ServerPunch(Who, 0.82f + 0.0135f * Pitch, static_cast<float>(FVector::DotProduct(At, Who->GetActorRightVector()) / 40.0));
}
void ATownPlayer::Grab() { if (ATownLoot* What = FindLoot()) { ServerGrab(What); } }

void ATownPlayer::ServerPunch_Implementation(ATownNpc* Who, float Height, float Side)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (IsAsleep() || !IsNear(Who) || Now < NextPunch) { return; }
	NextPunch = Now + 0.5;
	// Nobody's aim is perfect.
	const auto Shaky = [](float Value, float Spread) { return (FMath::IsFinite(Value) ? FMath::Clamp(Value, -1.f, 1.f) : 0.f) + FMath::FRandRange(-Spread, Spread); };
	Who->TakeHit(this, Town::PartAt(Shaky(Height, 0.05f), Shaky(Side, 0.3f)));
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
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const Town::Player* Self = Sim.FindPlayer(PersonId);
	// A mini-game takes the place of the screen where you turned to them, but it's still about them.
	if (Self && Self->Game.Active && Town::IsAboutPerson(Self->Game))
	{
		for (TActorIterator<ATownNpc> It(GetWorld()); It; ++It) { if (It->GetPersonId() == Self->Game.Who && IsNear(*It) && !It->IsDown()) { Here.Who = Self->Game.Who; } }
	}
	if (Self && Self->Inside != -1)
	{
		Here.At = ATownInterior::CornerAt(Self->Inside, Me);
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
	// Shops stand side by side, so the closest one wins, measured against how far each one reaches.
	const auto ShareOf = [&Me](float X, float Y, float Reach) { return FVector::Dist2D(Me, FVector(X, Y, 0.0)) / static_cast<double>(Reach); };
	double Closest = 1.0;
	for (int32 Index = 0; Index < static_cast<int32>(Town::Workplaces().size()); ++Index)
	{
		const Town::Workplace& Work = Town::Workplaces()[Index];
		const double Share = ShareOf(Work.X, Work.Y, Work.Reach);
		if (Share < Closest) { Closest = Share; Here.Work = Index; }
	}
	Closest = 1.0;
	for (int32 Index = 0; Index < static_cast<int32>(Town::Spots().size()); ++Index)
	{
		const Town::Spot& Known = Town::Spots()[Index];
		const double Share = ShareOf(Known.X, Known.Y, Known.Reach);
		if (Share < Closest) { Closest = Share; Here.Spot = Index; }
	}
	Here.Court = ShareOf(-9830.f, -38920.f, 4500.f) < 1.0;
	Here.Post = FindPost(Me, 1500.0);
	if (Here.Spot < 0 && Here.Work < 0)
	{
		const int32 Lot = FindLot(Me, 1300.0);
		Here.House = Lot == INDEX_NONE ? FindHouse(Me, 1300.0) : Sim.HouseOnLot(Lot) >= 0 ? Sim.HouseOnLot(Lot) : Town::FirstLot + Lot * 10;
	}
	FindStash(GetWorld(), Me, Here);
	// Trees and ground matter only to somebody with the tools for them.
	const auto Carries = [Self](const char* Thing) { return Self && Self->Bag.count(Town::ThingCalled(Thing)) > 0; };
	if (Carries("an axe") || Carries("a chainsaw") || Carries("a sapling")) { Here.Tree = FindTree(Me, 260.0); }
	if (Carries("a shovel")) { Here.Ground = GroundSquare(GetWorld(), Me); }
	if (Here.Tree >= 0 || Here.Ground >= 0)
	{
		const int32 Neighbor = FindHouse(Me, 1800.0);
		Here.Yard = Neighbor != INDEX_NONE && !Sim.EstateOf(PersonId, Neighbor);
	}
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
	Fresh.Looks = ToUnreal(Card.Looks);
	Fresh.Traits = ToUnreal(Card.Traits);
	Fresh.Wants = ToUnreal(Card.Wants);
	Fresh.Dream = ToUnreal(Card.Dream);
	Fresh.Trust = Card.Trust;
	Fresh.Fear = Card.Fear;
	Fresh.Respect = Card.Respect;
	Fresh.Love = Card.Love;
	if (Options.Version > 0 && FTownOptions::StaticStruct()->CompareScriptStruct(&Fresh, &Options, PPF_None)) { return; }
	++Fresh.Version;
	Options = MoveTemp(Fresh);
}

// You look as strong as you are, and you wear what the job gives you.
void ATownPlayer::RefreshLooks()
{
	const Town::Player* Me = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().FindPlayer(PersonId);
	if (!Me) { return; }
	FTownLooks Fresh;
	Fresh.bWoman = Me->Woman != 0;
	Fresh.Height = static_cast<uint8>(Fresh.bWoman ? 166 : 176);
	Fresh.Muscle = static_cast<uint8>(FMath::Clamp(18 + 11 * Me->Traits[static_cast<int32>(Town::Base::Strength)], 0, 100));
	Fresh.Fat = 28;
	Fresh.Cut = static_cast<uint8>(Fresh.bWoman ? 3 : 0);
	Fresh.Shirt = static_cast<uint8>(PersonId * 5 % 12);
	const bool bPolice = Me->OnShift != 0 && Me->Employer >= 0 && Town::Workplaces()[static_cast<size_t>(Me->Employer)].Needs == Town::Course::PoliceAcademy;
	Fresh.Job = static_cast<uint8>(bLockedUp ? Town::Role::Inmate : bPolice ? Town::Role::Cop : Town::Role::Civilian);
	if (Looks == Fresh && Figure->IsBuilt()) { return; }
	Looks = Fresh;
	OnRep_Looks();
}

void ATownPlayer::OnRep_Looks()
{
	Figure->SetRelativeLocation(FVector(0.0, 0.0, Looks.Height / 2.0 - 88.0)); // feet on the ground, whatever their height
	Figure->Show(Looks);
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
	for (int32 Index = 0; Index < static_cast<int32>(Town::Feeling::Count); ++Index) { Fresh.Feelings.Add(Town::LevelOf(*Me, static_cast<Town::Feeling>(Index))); }
	Fresh.bSick = Sim.Hour() < Me->SickUntil;
	for (const Town::InjuryCard& Next : Sim.InjuriesOf(PersonId))
	{
		Fresh.PartTexts.Add(ToUnreal(Next.Text));
		for (const int Layer : {Next.Skin, Next.Muscle, Next.Bone, Next.Organs}) { Fresh.PartLayers.Add(Layer); }
		Fresh.PartStages.Add(Next.Stage);
		Fresh.PartMarks.Add((Next.Bleeds ? FTownSheet::Bleeds : 0) + (Next.Dressed ? FTownSheet::Dressed : 0) + (Next.Held ? FTownSheet::Held : 0) + (Next.Lodged ? FTownSheet::Lodged : 0));
	}
	Fresh.Condition = ToUnreal(Sim.ConditionOf(PersonId));
	for (const Town::BodyAlarm& Next : Sim.AlarmsOf(PersonId))
	{
		Fresh.Alarms.Add(ToUnreal(Next.Text));
		Fresh.AlarmStages.Add(Next.Stage);
	}
	Fresh.Mood = Sim.MoodOf(PersonId);
	Fresh.MoodBand = static_cast<int32>(Sim.BandOf(PersonId));
	for (const Town::MoodPart& Part : Sim.MoodParts(PersonId))
	{
		Fresh.MoodCauses.Add(ToUnreal(Part.Text));
		Fresh.MoodChanges.Add(Part.Change);
	}
	for (const Town::WantCard& Next : Sim.WantsOf(PersonId))
	{
		Fresh.Wants.Add(ToUnreal(Next.Text));
		Fresh.WantDone.Add(Next.Done);
		Fresh.WantPlaces.Add(Next.Slot);
		Fresh.WantDreams.Add(Next.bDream);
	}
	Fresh.DreamsDone = Me->Feats[static_cast<int32>(Town::Feat::DreamsDone)];
	Fresh.HomeHouse = Me->Lives == static_cast<int>(Town::Home::House) ? Me->HomeHouse : -1;
	if (Fresh.HomeHouse >= 0) { Fresh.HomeSpot = FrontOf(Fresh.HomeHouse); }
	for (const Town::Farm& Mine : Me->Farms) { Fresh.Farms.Add(Mine.Kind); }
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
	TArray<int32> Carrying;
	for (const auto& [Thing, Held] : Me->Bag) { if (Held.Count > 0) { Carrying.Add(Thing); } }
	Carrying.StableSort([](int32 A, int32 B) { return Town::Things()[static_cast<size_t>(A)].Tier > Town::Things()[static_cast<size_t>(B)].Tier; });
	for (const int32 Thing : Carrying)
	{
		const Town::HeldThings& Held = Me->Bag.at(Thing);
		Fresh.BagThings.Add(Thing);
		Fresh.BagCounts.Add(Held.Count);
		Fresh.BagWorth.Add(Held.Value);
	}
	Fresh.BagRoom = Sim.BagRoom(PersonId);
	Fresh.bIndoors = Me->Inside != -1 || bLockedUp;
	if (Fresh.bIndoors) { Fresh.MapSpot = bLockedUp ? FVector(-9830.0, -38920.0, 0.0) : !CameFrom.IsZero() ? CameFrom : Me->Inside >= 0 ? FrontOf(Me->Inside) : ATownGameMode::PlayerSpawn().GetLocation(); }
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
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	const Town::Player* Self = Sim.FindPlayer(PersonId);
	const int32 Had = Self ? Self->Carried + Self->Stashed : 0;
	const std::string Line = Sim.Do(PersonId, LookAround(), static_cast<Town::Act>(What), Extra);
	RefreshFromTown();
	if (static_cast<Town::Act>(What) == Town::Act::Ride && Self && Self->Carried + Self->Stashed < Had) // paid, so somebody took you
	{
		float X = 0.f, Y = 0.f;
		int32 To = -1;
		if (Sim.RideTo(PersonId, Extra, X, Y, To))
		{
			const FVector Front = To >= 0 ? FrontOf(To) : FVector(X, Y, 0.0);
			TakeRide(Front.X, Front.Y, To >= 0 ? 600.0 : 6000.0);
		}
	}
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
	Health = Sim.HealthOf(PersonId);
	for (const std::string& News : Sim.TakeMessages(PersonId)) { ClientNotice(ToUnreal(News)); }
	GoThroughDoors();
	GoWhereTheLawSays();
	if (Sim.TakeRescue(PersonId)) // you went down, and an ambulance came
	{
		Focus = nullptr;
		const Town::Workplace& Hospital = Town::Workplaces()[Town::HospitalWork];
		if (!WakeInside(Hospital.X, Hospital.Y)) { TakeRide(Hospital.X, Hospital.Y, 6000.0); }
		if (ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>()) { Mode->SetClockSpeed(); }
		GetGameInstance()->GetSubsystem<UTownSubsystem>()->SaveTown();
	}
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
		const FVector Out = !CameFrom.IsZero() ? CameFrom : Left >= 0 ? FrontOf(Left) : ATownGameMode::PlayerSpawn().GetLocation();
		TeleportTo(Out, GetActorRotation());
		CameFrom = FVector::ZeroVector;
		return;
	}
	if (Left == -1) { CameFrom = GetActorLocation(); }
	if (ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>()) { Mode->SyncPeople(); } // the rooms have to be there first
	TeleportTo(ATownInterior::EntrySpot(InsideNow), FRotator(0.0, 90.0, 0.0), false, true);
}

// Lets you out at the closest open spot, because the middle of a workplace is usually a wall or a roof.
void ATownPlayer::TakeRide(double X, double Y, double Reach)
{
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(this);
	for (double Far = 0.0; Far <= Reach; Far += 250.0)
	{
		const int32 Ways = Far < 1.0 ? 1 : 12;
		for (int32 Way = 0; Way < Ways; ++Way)
		{
			const double Angle = UE_TWO_PI * Way / Ways;
			const FVector At(X + Far * FMath::Cos(Angle), Y + Far * FMath::Sin(Angle), 0.0);
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.0, 0.0, 4000.0), At - FVector(0.0, 0.0, 100.0), ECC_Visibility, Query) || Hit.ImpactPoint.Z > 60.0) { continue; }
			const FRotator Facing(0.0, Far < 1.0 ? 90.0 : FMath::RadiansToDegrees(Angle) + 180.0, 0.0);
			if (!TeleportTo(FVector(At.X, At.Y, Hit.ImpactPoint.Z + 110.0), Facing)) { continue; }
			if (GetController()) { GetController()->SetControlRotation(Facing); }
			return;
		}
	}
}

bool ATownPlayer::WakeInside(double X, double Y)
{
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(this);
	FHitResult Hit; // from below the ceiling
	if (!GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, 250.0), FVector(X, Y, -100.0), ECC_Visibility, Query) || Hit.bStartPenetrating || Hit.ImpactPoint.Z > 60.0) { return false; }
	// Before the rooms were built there was only grass in there, with no way out.
	const UStaticMeshComponent* Floor = Cast<UStaticMeshComponent>(Hit.GetComponent());
	if (!Floor || !Floor->GetStaticMesh() || Floor->GetStaticMesh()->GetName().StartsWith(TEXT("SM_Ground"))) { return false; }
	const FRotator Facing(0.0, 90.0, 0.0);
	if (!TeleportTo(FVector(X, Y, Hit.ImpactPoint.Z + 110.0), Facing)) { return false; }
	if (GetController()) { GetController()->SetControlRotation(Facing); }
	return true;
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

void ATownPlayer::HourPassed() { RefreshFromTown(); }

void ATownPlayer::TakeHit(const ATownNpc* From)
{
	if (!From) { return; }
	GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Attacked(PersonId, From->GetPersonId());
	RefreshFromTown();
}

void ATownPlayer::GetArrested()
{
	if (IsJailed()) { return; }
	const int32 Lost = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Arrest(PersonId);
	RefreshFromTown();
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
