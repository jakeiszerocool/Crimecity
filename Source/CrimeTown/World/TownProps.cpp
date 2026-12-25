#include "World/TownProps.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Core/TownSim.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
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

struct FKitPiece
{
	const TCHAR* Mesh;
	float X, Y, Z, Yaw, ScaleX, ScaleY, ScaleZ;
};
const FKitPiece KitPieces[] = {
#include "World/CityKitLayout.inl"
};

struct FSolidBox
{
	float X, Y, Z, SizeX, SizeY, SizeZ;
};
const FSolidBox SolidBoxes[] = {
#include "World/CityKitSolid.inl"
};

// Searched by name, because Unreal versions sort imported files into different subfolders.
TMap<FName, FAssetData> KitAssets()
{
	const IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	TArray<FAssetData> Found;
	Registry.GetAssetsByPath(FName(TEXT("/Game/CityKit")), Found, true);
	TMap<FName, FAssetData> Out;
	for (const FAssetData& Asset : Found) { if (Asset.AssetName.ToString().StartsWith(TEXT("SM_"))) { Out.Add(Asset.AssetName, Asset); } }
	return Out;
}
}

UStaticMesh* FindKitMesh(const FString& Name)
{
	const TMap<FName, FAssetData> Assets = KitAssets();
	const FAssetData* Asset = Assets.Find(FName(*Name));
	return Asset ? Cast<UStaticMesh>(Asset->GetAsset()) : nullptr;
}

ATownTestBlock::ATownTestBlock()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	// Ground and buildings, generated with the art. The town's own ground meshes add curbs and lawns once imported.
	AddBox(TEXT("Everywhere"), FVector(0.f, 0.f, -50.f), FVector(800000.f, 800000.f, 100.f));
	int32 Number = 0;
	for (const FSolidBox& Solid : SolidBoxes)
	{
		AddBox(*FString::Printf(TEXT("Solid%d"), Number++), FVector(Solid.X, Solid.Y, Solid.Z), FVector(Solid.SizeX, Solid.SizeY, Solid.SizeZ));
	}
	// Store, facing the street. The windows can be seen through, so people outside can be witnesses.
	for (const float Side : {-1.f, 1.f})
	{
		const bool bLeft = Side < 0.f;
		AddBox(bLeft ? TEXT("FrontLeft") : TEXT("FrontRight"), FVector(Side * 287.f, 787.f, 38.f), FVector(425.f, 25.f, 76.f));
		AddBox(bLeft ? TEXT("WindowLeft") : TEXT("WindowRight"), FVector(Side * 287.f, 787.f, 185.f), FVector(425.f, 25.f, 218.f), true);
		AddBox(bLeft ? TEXT("ShelfLeft") : TEXT("ShelfRight"), FVector(Side * 320.f, 1010.f, 90.f), FVector(84.f, 240.f, 156.f));
		AddBox(bLeft ? TEXT("FridgeLeft") : TEXT("FridgeRight"), FVector(Side * 340.f, 1335.f, 115.f), FVector(180.f, 70.f, 206.f));
	}
	AddBox(TEXT("Counter"), FVector(0.f, 1150.f, 60.f), FVector(272.f, 75.f, 97.f));
	AddBox(TEXT("StoreBack"), FVector(0.f, 1400.f, 150.f), FVector(1000.f, 20.f, 300.f));
	AddBox(TEXT("StoreLeft"), FVector(-500.f, 1100.f, 150.f), FVector(20.f, 600.f, 300.f));
	AddBox(TEXT("StoreRight"), FVector(500.f, 1100.f, 150.f), FVector(20.f, 600.f, 300.f));
	AddBox(TEXT("StoreRoof"), FVector(0.f, 1100.f, 310.f), FVector(1040.f, 640.f, 20.f));

	UDirectionalLightComponent* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetRelativeRotation(FRotator(-40.f, 29.f, 0.f)); // a summer afternoon
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(8.f);
	Sun->bAtmosphereSunLight = true;
	USkyAtmosphereComponent* Sky = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	USkyLightComponent* Fill = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyFill"));
	Fill->SetupAttachment(RootComponent);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->bRealTimeCapture = true;

	const FVector Tubes[] = {FVector(-260.f, 960.f, 285.f), FVector(260.f, 960.f, 285.f), FVector(-260.f, 1200.f, 285.f), FVector(260.f, 1200.f, 285.f)};
	int32 Index = 0;
	for (const FVector& Spot : Tubes)
	{
		UPointLightComponent* Tube = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("ShopLight%d"), Index++));
		Tube->SetupAttachment(RootComponent);
		Tube->SetRelativeLocation(Spot);
		Tube->SetMobility(EComponentMobility::Movable);
		Tube->SetIntensityUnits(ELightUnits::Lumens);
		Tube->SetIntensity(1600.f);
		Tube->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
		Tube->SetAttenuationRadius(700.f);
		Tube->SetSourceLength(110.f);
	}
}

void ATownTestBlock::AddBox(const TCHAR* Name, const FVector& Center, const FVector& Size, bool bSeeThrough)
{
	UStaticMeshComponent* Box = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Box->SetupAttachment(RootComponent);
	Box->SetMobility(EComponentMobility::Static);
	Box->SetStaticMesh(CubeMesh());
	Box->SetRelativeLocation(Center);
	Box->SetRelativeScale3D(Size / 100.f); // the engine cube is 100 units wide
	if (bSeeThrough)
	{
		// Glass: people can't walk through it, but witnesses can look through it.
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		Box->SetVisibility(false);
	}
	Boxes.Add(Box);
}

void ATownTestBlock::BeginPlay()
{
	Super::BeginPlay();
	const UStaticMesh* Store = FindKitMesh(TEXT("SM_CornerStore"));
	if (!Store)
	{
		UE_LOG(LogCrimeTown, Log, TEXT("City kit not imported yet, so the street is plain cubes. See Art/README.md."));
		return;
	}
	if (Store->GetBounds().Origin.Y < 0.0)
	{
		UE_LOG(LogCrimeTown, Warning, TEXT("The city kit came in facing the wrong way. Check the import rotation: the store should sit on positive Y."));
	}
	for (UStaticMeshComponent* Box : Boxes) { Box->SetVisibility(false); } // still solid, just not drawn
	// Thousands of houses, trees and cars share a few dozen meshes, so draw each mesh as one batch.
	TMap<FName, TArray<FTransform>> Places;
	for (const FKitPiece& Piece : KitPieces)
	{
		Places.FindOrAdd(FName(Piece.Mesh)).Add(FTransform(FRotator(0.f, Piece.Yaw, 0.f), FVector(Piece.X, Piece.Y, Piece.Z),
			FVector(Piece.ScaleX, Piece.ScaleY, Piece.ScaleZ)));
	}
	const TMap<FName, FAssetData> Assets = KitAssets();
	for (const TPair<FName, TArray<FTransform>>& Place : Places)
	{
		const FString Name = Place.Key.ToString();
		if (Name == TEXT("SM_CashRegister")) { continue; } // the loot actor is the register
		const FAssetData* Asset = Assets.Find(Place.Key);
		UStaticMesh* Mesh = Asset ? Cast<UStaticMesh>(Asset->GetAsset()) : nullptr;
		if (!Mesh) { UE_LOG(LogCrimeTown, Warning, TEXT("City kit is missing %s"), *Name); continue; }

		UHierarchicalInstancedStaticMeshComponent* Art = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Art->SetMobility(EComponentMobility::Static);
		Art->SetStaticMesh(Mesh);
		// Downtown has its own collision boxes. Lawns, houses and the wider town use their real shape.
		const bool bSolid = Name.StartsWith(TEXT("SM_Ground")) || Name.StartsWith(TEXT("SM_Blocks")) || Name.StartsWith(TEXT("SM_House"))
			|| Name.StartsWith(TEXT("SM_Garage")) || Name.StartsWith(TEXT("SM_Car")) || Name.StartsWith(TEXT("SM_PowerPole")) || Name == TEXT("SM_UtilityPole") || Name == TEXT("SM_WaterTower") || Name == TEXT("SM_FarmStore");
		Art->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		// Small things vanish first, trees last.
		const bool bPlant = Name.StartsWith(TEXT("SM_Tree")) || Name.EndsWith(TEXT("Pine"));
		const bool bSmall = Name == TEXT("SM_Shrub") || Name == TEXT("SM_Mailbox") || Name == TEXT("SM_TrashCart") || Name == TEXT("SM_Hydrant");
		if (bPlant) { Art->SetCullDistances(60000, 90000); }
		if (bSmall) { Art->SetCullDistances(9000, 14000); }
		if (Name.StartsWith(TEXT("SM_Wires"))) { Art->SetCastShadow(false); }
		Art->SetupAttachment(RootComponent);
		Art->RegisterComponent();
		Art->AddInstances(Place.Value, false);
	}
}

ATownLoot::ATownLoot()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
	Box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetMobility(EComponentMobility::Movable);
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

void ATownLoot::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Register = FindKitMesh(TEXT("SM_CashRegister")))
	{
		Box->SetStaticMesh(Register);
		SetActorLocation(FVector(0.f, 1145.f, 109.f)); // on the counter
		Label->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	}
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
	Zone->SetBoxExtent(FVector(300.f, 900.f, 150.f));
	Zone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	UTextRenderComponent* Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
	Sign->SetupAttachment(RootComponent);
	Sign->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetWorldSize(60.f);
	Sign->SetText(FText::FromString(TEXT("US 45 - WAY OUT")));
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
