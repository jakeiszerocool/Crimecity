#include "World/TownProps.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Core/TownSim.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "MaterialShared.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "Player/TownPlayer.h"
#include "PrimitiveSceneProxy.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"
#include "World/TownGameMode.h"
#include "World/TownSky.h"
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
	bool bSeeThrough;
};
const FSolidBox SolidBoxes[] = {
#include "World/CityKitSolid.inl"
};

// Searched by name, because Unreal versions sort imported files into different subfolders.
TMap<FName, FAssetData> KitAssets()
{
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	const FString Folder = TEXT("/Game/CityKit");
	TArray<FAssetData> Found;
#if WITH_EDITOR
	// The saved list of files can be older than the last import, and then new pieces of town would be missing. So look again, once.
	static bool bLooked = false;
	if (!bLooked)
	{
		bLooked = true;
		Registry.ScanPathsSynchronous({Folder}, true);
	}
#endif
	Registry.GetAssetsByPath(FName(*Folder), Found, true);
	TMap<FName, FAssetData> Out;
#if WITH_EDITOR
	// Started with -game, looking again can still miss new files. Load those straight from the folder, once.
	static TArray<FAssetData> Missed;
	static bool bChecked = false;
	if (!bChecked)
	{
		bChecked = true;
		TSet<FName> Known;
		for (const FAssetData& Asset : Found) { Known.Add(Asset.PackageName); }
		TArray<FString> Files;
		IFileManager::Get().FindFilesRecursive(Files, *FPackageName::LongPackageNameToFilename(Folder), TEXT("SM_*.uasset"), true, false);
		for (const FString& File : Files)
		{
			FString Package;
			if (!FPackageName::TryConvertFilenameToLongPackageName(File, Package) || Known.Contains(FName(*Package))) { continue; }
			if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Package + TEXT(".") + FPackageName::GetShortName(Package)))) { Missed.Add(FAssetData(Mesh)); }
		}
		if (Missed.Num() > 0) { UE_LOG(LogCrimeTown, Log, TEXT("Loaded %d city models that the saved list of files left out."), Missed.Num()); }
	}
	Found.Append(Missed);
#endif
	for (const FAssetData& Asset : Found) { if (Asset.AssetName.ToString().StartsWith(TEXT("SM_"))) { Out.Add(Asset.AssetName, Asset); } }
	return Out;
}
}

void ForEachKitPiece(TFunctionRef<void(const TCHAR* Mesh, const FVector& Where)> Visit)
{
	for (const FKitPiece& Piece : KitPieces) { Visit(Piece.Mesh, FVector(Piece.X, Piece.Y, Piece.Z)); }
}

TArray<FTransform> KitSpots(const TCHAR* Mesh)
{
	TArray<FTransform> Out;
	for (const FKitPiece& Piece : KitPieces)
	{
		if (FCString::Strcmp(Piece.Mesh, Mesh) == 0) { Out.Add(FTransform(FRotator(0.f, Piece.Yaw, 0.f), FVector(Piece.X, Piece.Y, Piece.Z))); }
	}
	return Out;
}

UStaticMesh* FindKitMesh(const FString& Name)
{
	const TMap<FName, FAssetData> Assets = KitAssets();
	const FAssetData* Asset = Assets.Find(FName(*Name));
	return Asset ? Cast<UStaticMesh>(Asset->GetAsset()) : nullptr;
}

UMaterialInterface* FindKitMaterial(const FString& Name)
{
	KitAssets(); // makes sure the list is up to date
	TArray<FAssetData> Found;
	FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get().GetAssetsByPath(FName(TEXT("/Game/CityKit")), Found, true);
	for (const FAssetData& Asset : Found) { if (Asset.AssetName == FName(*Name)) { return Cast<UMaterialInterface>(Asset.GetAsset()); } }
	return nullptr;
}

namespace
{
struct FHousePlace
{
	int32 Number; // made from the house's position, so it stays the same when the town is rebuilt
	float X, Y;   // its middle
	float FrontX, FrontY; // a few steps out from the front door
};
const FHousePlace HouseList[] = {
#include "World/CityKitHouses.inl"
};

const TArray<FHousePlace>& AllHouses()
{
	static const TArray<FHousePlace> Houses = []()
	{
		TArray<FHousePlace> Out;
		for (const FHousePlace& House : HouseList)
		{
			bool bTaken = false; // your parents live in one of them
			for (const Town::Spot& Known : Town::Spots()) { bTaken = bTaken || FVector::DistSquared2D(FVector(Known.X, Known.Y, 0.0), FVector(House.X, House.Y, 0.0)) < 90000.0; }
			if (!bTaken) { Out.Add(House); }
		}
		return Out;
	}();
	return Houses;
}

// Real houses come in all sizes, so stand near the middle or near the front door.
double HouseDistance(const FHousePlace& House, const FVector& From)
{
	return FMath::Min(FVector::DistSquared2D(FVector(House.X, House.Y, 0.0), From), FVector::DistSquared2D(FVector(House.FrontX, House.FrontY, 0.0), From));
}
}

int32 FindHouse(const FVector& Near, double Reach)
{
	int32 Best = INDEX_NONE;
	double Closest = Reach * Reach;
	for (const FHousePlace& House : AllHouses())
	{
		const double Distance = HouseDistance(House, Near);
		if (Distance < Closest) { Closest = Distance; Best = House.Number; }
	}
	return Best;
}

int32 HouseRank(int32 House) { return AllHouses().IndexOfByPredicate([House](const FHousePlace& Known) { return Known.Number == House; }); }

FVector HouseFront(int32 House)
{
	const int32 Rank = HouseRank(House);
	if (Rank == INDEX_NONE) { return FVector(0.0, -1200.0, 110.0); }
	return FVector(AllHouses()[Rank].FrontX, AllHouses()[Rank].FrontY, 110.0);
}

TArray<int32> ClosestHouses(const FVector& To, int32 Count)
{
	TArray<TPair<double, int32>> Sorted;
	Sorted.Reserve(AllHouses().Num());
	for (const FHousePlace& House : AllHouses()) { Sorted.Emplace(HouseDistance(House, To), House.Number); }
	Sorted.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	TArray<int32> Out;
	for (int32 Index = 0; Index < FMath::Min(Count, Sorted.Num()); ++Index) { Out.Add(Sorted[Index].Value); }
	return Out;
}

FVector LockupSpot(bool bPrison) { return bPrison ? FVector(330000.0, 330000.0, 110.0) : FVector(330000.0, 300000.0, 110.0); }

ATownLockup::ATownLockup()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	for (const bool bPrison : {false, true})
	{
		const FString Prefix = bPrison ? TEXT("Prison") : TEXT("Jail");
		const FVector Center(LockupSpot(bPrison).X, LockupSpot(bPrison).Y, 0.0);
		const double Half = bPrison ? 2400.0 : 900.0, High = bPrison ? 700.0 : 450.0;
		AddWall(*(Prefix + TEXT("North")), Center + FVector(0.0, Half, High / 2.0), FVector(Half * 2.0, 40.0, High));
		AddWall(*(Prefix + TEXT("South")), Center + FVector(0.0, -Half, High / 2.0), FVector(Half * 2.0, 40.0, High));
		AddWall(*(Prefix + TEXT("East")), Center + FVector(Half, 0.0, High / 2.0), FVector(40.0, Half * 2.0, High));
		AddWall(*(Prefix + TEXT("West")), Center + FVector(-Half, 0.0, High / 2.0), FVector(40.0, Half * 2.0, High));
		// A row of open cells along the north wall, each with a bunk.
		const int32 Cells = bPrison ? 12 : 4;
		const double Width = Half * 2.0 / Cells;
		for (int32 Cell = 0; Cell < Cells; ++Cell)
		{
			const double Left = -Half + Width * Cell;
			if (Cell > 0) { AddWall(*FString::Printf(TEXT("%sCell%d"), *Prefix, Cell), Center + FVector(Left, Half - 200.0, 150.0), FVector(20.0, 380.0, 300.0)); }
			AddWall(*FString::Printf(TEXT("%sBunk%d"), *Prefix, Cell), Center + FVector(Left + 80.0, Half - 130.0, 25.0), FVector(90.0, 200.0, 50.0));
		}
	}
}

void ATownLockup::AddWall(const TCHAR* Name, const FVector& Center, const FVector& Size)
{
	UStaticMeshComponent* Wall = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Wall->SetupAttachment(RootComponent);
	Wall->SetMobility(EComponentMobility::Static);
	Wall->SetStaticMesh(CubeMesh());
	Wall->SetRelativeLocation(Center);
	Wall->SetRelativeScale3D(Size / 100.0);
	Walls.Add(Wall);
}

void ATownLockup::BeginPlay()
{
	Super::BeginPlay();
	// The kit's jail and prison stand in the same place and are solid themselves.
	if (!FindKitMesh(TEXT("SM_JailCounty")) || !FindKitMesh(TEXT("SM_JailWall"))) { return; }
	for (UStaticMeshComponent* Wall : Walls)
	{
		Wall->SetVisibility(false);
		Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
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
		AddBox(*FString::Printf(TEXT("Solid%d"), Number++), FVector(Solid.X, Solid.Y, Solid.Z), FVector(Solid.SizeX, Solid.SizeY, Solid.SizeZ), Solid.bSeeThrough);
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

	const FVector Tubes[] = {FVector(-260.f, 960.f, 285.f), FVector(260.f, 960.f, 285.f), FVector(-260.f, 1200.f, 285.f), FVector(260.f, 1200.f, 285.f)};
	int32 Index = 0;
	for (const FVector& Spot : Tubes)
	{
		UPointLightComponent* Tube = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("ShopLight%d"), Index++));
		Tube->SetupAttachment(RootComponent);
		Tube->SetRelativeLocation(Spot);
		Tube->SetMobility(EComponentMobility::Movable);
		Tube->SetIntensityUnits(ELightUnits::Lumens);
		Tube->SetIntensity(500.f); // see LightRooms in TownSky.cpp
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
	ATownSky* Sky = GetWorld()->SpawnActor<ATownSky>();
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
	TArray<FString> Slow;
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
			|| Name.StartsWith(TEXT("SM_Car")) || Name.StartsWith(TEXT("SM_PowerPole")) || Name == TEXT("SM_UtilityPole") || Name == TEXT("SM_WaterTower") || Name == TEXT("SM_PoolRound") || Name == TEXT("SM_FarmStore")
			|| Name.StartsWith(TEXT("SM_Jail")) || (Name.StartsWith(TEXT("SM_Shop")) && Name != TEXT("SM_ShopTube") && Name != TEXT("SM_ShopPendant"));
		Art->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		// Small things vanish first, trees last.
		const bool bPlant = Name.StartsWith(TEXT("SM_Tree")) || Name.EndsWith(TEXT("Pine"));
		const bool bSmall = Name == TEXT("SM_Shrub") || Name == TEXT("SM_Mailbox") || Name == TEXT("SM_TrashCart") || Name == TEXT("SM_Hydrant");
		if (bPlant) { Art->SetCullDistances(150000, 220000); }
		if (bSmall) { Art->SetCullDistances(9000, 14000); }
		if (Name.StartsWith(TEXT("SM_ShopRoom"))) { Art->SetCullDistances(16000, 20000); }
		else if (Name.StartsWith(TEXT("SM_Shop"))) { Art->SetCullDistances(5000, 7000); } // only seen through a shop window from further away
		// Window glass lets the light through, and a lamp shade right under its bulb would throw a big dark circle on the ceiling.
		if (Name.StartsWith(TEXT("SM_Wires")) || Name.EndsWith(TEXT("Glass")) || Name == TEXT("SM_ShopPendant") || Name == TEXT("SM_FarCountry")) { Art->SetCastShadow(false); }
		Art->SetupAttachment(RootComponent);
		Art->RegisterComponent();
		Art->AddInstances(Place.Value, false);
		UE_LOG(LogCrimeTown, Verbose, TEXT("%s draws %s"), *Art->GetName(), *Name); // Unreal's own warnings only give the first name
		// One see-through material keeps a whole mesh out of Nanite, even on a slot that nothing uses.
		bool bNanite = Mesh->HasValidNaniteData();
		for (int32 Slot = 0; Slot < Art->GetNumMaterials(); ++Slot)
		{
			const UMaterialInterface* Material = Art->GetMaterial(Slot);
			bNanite = bNanite && (!Material || IsOpaqueOrMaskedBlendMode(Material->GetBlendMode()));
		}
		if (Art->CastShadow && !bNanite) { Slow.Add(Name); }
		if (Sky) { Sky->LightUp(Art); }
	}
	// Only Nanite draws the shadows of a whole town quickly. The rest make Unreal warn about a "Non-Nanite Marking Job Queue overflow".
	if (Slow.Num() > 0) { UE_LOG(LogCrimeTown, Warning, TEXT("%d kinds of scenery cast shadows without Nanite. Import the city kit again, then restart Unreal: %s"), Slow.Num(), *FString::Join(Slow, TEXT(", "))); }
	else { UE_LOG(LogCrimeTown, Log, TEXT("All scenery that casts a shadow can use Nanite.")); }
	// What Unreal really made of each mesh is only known a little later, and only when there is a screen.
	FTimerHandle Later;
	GetWorldTimerManager().SetTimer(Later, this, &ATownTestBlock::ReportSlowShadows, 10.f, false);
}

// Lists what could cost Unreal slow shadows, near or far. It can't tell which of them are in view.
void ATownTestBlock::ReportSlowShadows()
{
	TMap<FString, int32> Slow;
	bool bScreen = false;
	for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
	{
		const FPrimitiveSceneProxy* Proxy = It->GetWorld() == GetWorld() ? It->GetSceneProxy() : nullptr;
		if (!Proxy || !It->IsVisible() || It->bHiddenInGame) { continue; }
		bScreen = true;
		if (!It->CastShadow || Proxy->IsNaniteMesh()) { continue; }
		const UStaticMeshComponent* Shape = Cast<UStaticMeshComponent>(*It);
		const UObject* Looks = Shape ? static_cast<const UObject*>(Shape->GetStaticMesh()) : It->GetClass(); // dug ground and bodies have no model of their own
		++Slow.FindOrAdd(FString::Printf(TEXT("%s on %s"), *GetNameSafe(Looks), *GetNameSafe(It->GetOwner() ? It->GetOwner()->GetClass() : nullptr)));
	}
	if (!bScreen) { return; }
	Slow.ValueSort([](int32 A, int32 B) { return A > B; });
	UE_LOG(LogCrimeTown, Log, TEXT("%d kinds of things anywhere in town could cast shadows without Nanite."), Slow.Num());
	for (const TPair<FString, int32>& Kind : Slow) { UE_LOG(LogCrimeTown, Log, TEXT("Without Nanite: %d x %s"), Kind.Value, *Kind.Key); }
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
	const int32 Taken = Sim.PickUpLoot(Thief->GetPersonId(), Value);
	Sim.Commit(Town::Deed::Robbery, Thief->GetPersonId(), Victim, Town::Place::City, Seen);
	Value = 0;
	EmptiedAtHour = Sim.Hour();
	Thief->RefreshFromTown();
	Thief->ClientNotice(FString::Printf(TEXT("You grab $%d. It's yours once you get out of town."), Taken));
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
		Human->RefreshFromTown();
		Human->ClientNotice(FString::Printf(TEXT("You got out with $%d."), Amount));
		TownData->SaveTown();
	}
}
