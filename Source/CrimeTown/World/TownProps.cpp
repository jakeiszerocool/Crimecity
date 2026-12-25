#include "World/TownProps.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Core/TownSim.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Player/TownPlayer.h"
#include "UObject/ConstructorHelpers.h"
#include "World/TownGameMode.h"
#include "World/TownSubsystem.h"

namespace
{
UStaticMesh* CubeMesh()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	return Cube.Object;
}
}

ATownTestBlock::ATownTestBlock()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	AddBox(TEXT("Ground"), FVector(0.f, 0.f, -50.f), FVector(8000.f, 6000.f, 100.f));
	// Store: open at the front, facing the street.
	AddBox(TEXT("StoreBack"), FVector(0.f, 1400.f, 150.f), FVector(1000.f, 20.f, 300.f));
	AddBox(TEXT("StoreLeft"), FVector(-500.f, 1100.f, 150.f), FVector(20.f, 600.f, 300.f));
	AddBox(TEXT("StoreRight"), FVector(500.f, 1100.f, 150.f), FVector(20.f, 600.f, 300.f));
	AddBox(TEXT("StoreRoof"), FVector(0.f, 1100.f, 310.f), FVector(1040.f, 640.f, 20.f));
	AddBox(TEXT("BuildingA"), FVector(-1700.f, 1200.f, 400.f), FVector(1200.f, 900.f, 800.f));
	AddBox(TEXT("BuildingB"), FVector(1700.f, 1200.f, 300.f), FVector(1200.f, 900.f, 600.f));

	UDirectionalLightComponent* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetRelativeRotation(FRotator(-40.f, 60.f, 0.f));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(8.f);
	Sun->bAtmosphereSunLight = true;
	USkyAtmosphereComponent* Sky = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	USkyLightComponent* Fill = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyFill"));
	Fill->SetupAttachment(RootComponent);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->bRealTimeCapture = true;
}

void ATownTestBlock::AddBox(const TCHAR* Name, const FVector& Center, const FVector& Size)
{
	UStaticMeshComponent* Box = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Box->SetupAttachment(RootComponent);
	Box->SetStaticMesh(CubeMesh());
	Box->SetRelativeLocation(Center);
	Box->SetRelativeScale3D(Size / 100.f); // the engine cube is 100 units wide
}

ATownLoot::ATownLoot()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
	UStaticMeshComponent* Box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetStaticMesh(CubeMesh());
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	Label->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Label->SetHorizontalAlignment(EHTA_Center);
}

void ATownLoot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATownLoot, Value);
}

void ATownLoot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && Value == 0)
	{
		const int32 Now = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().Hour();
		if (Now - EmptiedAtHour >= 24) { Value = 250; }
	}
	Label->SetText(FText::FromString(Value > 0 ? FString::Printf(TEXT("Cash box $%d"), Value) : FString(TEXT("Empty"))));
}

void ATownLoot::Grab(ATownPlayer* Thief)
{
	ATownGameMode* Mode = GetWorld()->GetAuthGameMode<ATownGameMode>();
	if (!Mode || !Thief || Value <= 0) { return; }
	Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();

	// The clerk only knows who did it if they saw it happen.
	const std::vector<Town::PersonId> Seen = Mode->WitnessesOf(Thief);
	Town::PersonId Victim = Town::Nobody;
	for (const Town::PersonId Id : Seen)
	{
		const Town::Npc* Person = Sim.FindNpc(Id);
		if (Person && Person->Job == Town::Role::Clerk) { Victim = Id; }
	}
	Sim.PickUpLoot(Thief->GetPersonId(), Value);
	Sim.Commit(Town::Deed::Robbery, Thief->GetPersonId(), Victim, Town::Place::City, Seen);
	Value = 0;
	EmptiedAtHour = Sim.Hour();
	Thief->RefreshMoney();
}

ATownExit::ATownExit()
{
	bReplicates = true;
	Zone = CreateDefaultSubobject<UBoxComponent>(TEXT("Zone"));
	RootComponent = Zone;
	Zone->SetBoxExtent(FVector(200.f, 300.f, 150.f));
	Zone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	UTextRenderComponent* Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
	Sign->SetupAttachment(RootComponent);
	Sign->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetWorldSize(60.f);
	Sign->SetText(FText::FromString(TEXT("WAY OUT")));
}

void ATownExit::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);
	ATownPlayer* Human = Cast<ATownPlayer>(OtherActor);
	if (!HasAuthority() || !Human) { return; }
	UTownSubsystem* TownData = GetGameInstance()->GetSubsystem<UTownSubsystem>();
	const int32 Amount = TownData->GetSim().Extract(Human->GetPersonId());
	if (Amount > 0)
	{
		Human->RefreshMoney();
		Human->ClientNotice(FString::Printf(TEXT("You got out with $%d."), Amount));
		TownData->SaveTown();
	}
}
