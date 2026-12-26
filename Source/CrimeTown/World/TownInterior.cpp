#include "World/TownInterior.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TownSim.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/TownProps.h"
#include "World/TownSubsystem.h"

namespace
{
constexpr double WallHeight = 290.0, DoorHeight = 215.0, DoorWidth = 130.0;
constexpr double StandHeight = 105.0;

// Four rooms: living room by the front door, study beside it, bedroom behind the living room, kitchen with the back door.
// Mirrored for half the houses. A motel room is just one room.
struct FPlan
{
	FVector Center;
	double HalfX, HalfY;
	double Side; // 1 or -1
	bool bOneRoom;

	FVector At(double X, double Y, double Z) const { return Center + FVector(X * Side, Y, Z); }
};

FPlan PlanFor(int32 House)
{
	// Houses that players built get a row of their own, past all the others.
	const int32 Slot = House >= Town::FirstLot ? 5000 + (House - Town::FirstLot) / 10 % 100 : House >= 0 ? 10 + FMath::Max(0, HouseRank(House)) : FMath::Clamp(-House - 10, 0, 9);
	const int32 Wealth = House >= 0 ? Town::Sim::LookUpHouse(House).Wealth : 2;
	FPlan Out;
	Out.Center = FVector(-200000.0 + 2500.0 * (Slot % 100), 225000.0 + 2500.0 * (Slot / 100), 0.0);
	Out.bOneRoom = House == Town::Sim::HomeInside(static_cast<int32>(Town::Home::Motel));
	Out.HalfX = Out.bOneRoom ? 260.0 : 480.0 + 50.0 * Wealth;
	Out.HalfY = Out.bOneRoom ? 320.0 : 420.0 + 40.0 * Wealth;
	Out.Side = House % 2 == 0 ? 1.0 : -1.0;
	return Out;
}

// Where valuables sit. The furniture under each one is placed to match in Build.
FVector ItemSpot(const FPlan& Plan, int32 Item)
{
	const double X = Plan.HalfX, Y = Plan.HalfY;
	switch (Item)
	{
	case 0: return Plan.At(-X + 60.0, -Y / 2.0, 40.0);        // TV stand
	case 1: return Plan.At(X - 60.0, -Y / 2.0, 74.0);         // desk
	case 2: return Plan.At(-X + 60.0, Y - 330.0, 84.0);       // dresser
	case 3: return Plan.At(X - 45.0, Y / 2.0, 86.0);          // kitchen counter
	case 4: return Plan.At(-60.0, -Y + 45.0, 84.0);           // living room sideboard
	case 5: return Plan.At(-X / 2.0 + 120.0, Y - 45.0, 46.0); // nightstand
	default: return Plan.At(X - 180.0, -Y + 40.0, 0.0);       // study floor
	}
}

// The shower stands in the corner of the bedroom, between the two doorways.
FVector ShowerSpot(const FPlan& Plan) { return Plan.At(-75.0, 75.0, 0.0); }

struct FItemLook { const char* Name; FVector Size; FLinearColor Color; };
const FItemLook ItemLooks[] = {
	{"a jar of cash", FVector(14.0, 14.0, 20.0), FLinearColor(0.25f, 0.45f, 0.25f)},
	{"a television", FVector(12.0, 120.0, 70.0), FLinearColor(0.01f, 0.01f, 0.012f)},
	{"a game console", FVector(28.0, 34.0, 9.0), FLinearColor(0.05f, 0.05f, 0.07f)},
	{"a silverware set", FVector(26.0, 40.0, 10.0), FLinearColor(0.6f, 0.6f, 0.65f)},
	{"a laptop", FVector(26.0, 36.0, 4.0), FLinearColor(0.35f, 0.36f, 0.4f)},
	{"a jewelry box", FVector(20.0, 28.0, 16.0), FLinearColor(0.35f, 0.05f, 0.08f)},
	{"a gold watch", FVector(10.0, 10.0, 8.0), FLinearColor(0.9f, 0.6f, 0.1f)},
	{"a painting", FVector(8.0, 80.0, 60.0), FLinearColor(0.15f, 0.25f, 0.5f)},
	{"the money in the safe", FVector(50.0, 50.0, 60.0), FLinearColor(0.1f, 0.12f, 0.12f)}};
}

ATownInterior::ATownInterior()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void ATownInterior::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATownInterior, House);
	DOREPLIFETIME(ATownInterior, Taken);
	DOREPLIFETIME(ATownInterior, Look);
	DOREPLIFETIME(ATownInterior, Furniture);
	DOREPLIFETIME(ATownInterior, Fixed);
}

void ATownInterior::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority()) { ShowTaken(); }
	Build();
}

void ATownInterior::OnRep_House() { if (HasActorBegunPlay()) { Build(); } }

void ATownInterior::OnRep_Taken()
{
	for (int32 Index = 0; Index < Items.Num(); ++Index) { Items[Index]->SetVisibility(((Taken >> Index) & 1) == 0); }
}

void ATownInterior::ShowTaken()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	Taken = 0;
	for (int32 Index = 0; Index < static_cast<int32>(Town::Sim::ItemsIn(House).size()); ++Index) { if (Sim.IsTaken(House, Index)) { Taken |= 1 << Index; } }
	OnRep_Taken();
}

FVector ATownInterior::EntrySpot(int32 InHouse)
{
	const FPlan Plan = PlanFor(InHouse);
	return Plan.At(Plan.bOneRoom ? 0.0 : -Plan.HalfX / 2.0, -Plan.HalfY + 90.0, StandHeight);
}

FVector ATownInterior::PersonSpot(int32 InHouse, int32 Number, bool bSleeping)
{
	const FPlan Plan = PlanFor(InHouse);
	if (Plan.bOneRoom) { return Plan.At(40.0 + 80.0 * (Number % 2), 0.0, StandHeight); }
	if (bSleeping) { return Plan.At(-Plan.HalfX / 2.0 + (Number % 2 ? 35.0 : -35.0), Plan.HalfY - 110.0, StandHeight + 60.0); }
	return Number % 2 ? Plan.At(Plan.HalfX / 2.0, Plan.HalfY / 2.0, StandHeight) : Plan.At(-Plan.HalfX + 190.0, -Plan.HalfY / 2.0, StandHeight);
}

bool ATownInterior::IsAtDoor(int32 InHouse, const FVector& Near)
{
	const FPlan Plan = PlanFor(InHouse);
	const FVector Back = Plan.At(Plan.HalfX / 2.0, Plan.HalfY - 90.0, StandHeight);
	return FVector::DistSquared2D(EntrySpot(InHouse), Near) < FMath::Square(150.0) || (!Plan.bOneRoom && FVector::DistSquared2D(Back, Near) < FMath::Square(150.0));
}

Town::Corner ATownInterior::CornerAt(int32 InHouse, const FVector& Near)
{
	const FPlan Plan = PlanFor(InHouse);
	if (Plan.bOneRoom) { return Town::Corner::Any; }
	if (FVector::DistSquared2D(ShowerSpot(Plan), Near) < FMath::Square(150.0)) { return Town::Corner::Bath; }
	const bool bLeft = (Near.X - Plan.Center.X) * Plan.Side < 0.0, bFront = Near.Y < Plan.Center.Y;
	return bFront ? (bLeft ? Town::Corner::Lounge : Town::Corner::Bench) : bLeft ? Town::Corner::Bed : Town::Corner::Kitchen;
}

int32 ATownInterior::ItemNear(int32 InHouse, const FVector& Near)
{
	if (InHouse < 0) { return INDEX_NONE; }
	const FPlan Plan = PlanFor(InHouse);
	int32 Best = INDEX_NONE;
	double Closest = FMath::Square(170.0);
	for (int32 Index = 0; Index < static_cast<int32>(Town::Sim::ItemsIn(InHouse).size()); ++Index)
	{
		const double Distance = FVector::DistSquared2D(ItemSpot(Plan, Index), Near);
		if (Distance < Closest) { Closest = Distance; Best = Index; }
	}
	return Best;
}

UStaticMeshComponent* ATownInterior::AddBox(const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid)
{
	// Named the same on every machine, so the network can tell which wall somebody is leaning on.
	UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Box%d"), Boxes++)));
	Box->SetNetAddressable();
	Box->SetMobility(EComponentMobility::Static);
	Box->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Box->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
	Box->SetRelativeLocation(Center);
	Box->SetRelativeScale3D(Size / 100.0);
	if (bSolid) { Box->SetCollisionProfileName(TEXT("BlockAll")); }
	else { Box->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	Box->SetupAttachment(RootComponent);
	Box->RegisterComponent();
	if (UMaterialInstanceDynamic* Paint = Box->CreateDynamicMaterialInstance(0)) { Paint->SetVectorParameterValue(TEXT("Color"), Color); }
	return Box;
}

void ATownInterior::Build()
{
	if (Boxes > 0 || House == INDEX_NONE) { return; }
	const FPlan Plan = PlanFor(House);
	const double X = Plan.HalfX, Y = Plan.HalfY;
	const FLinearColor Walls[] = {FLinearColor(0.72f, 0.68f, 0.58f), FLinearColor(0.55f, 0.62f, 0.62f), FLinearColor(0.68f, 0.58f, 0.5f), FLinearColor(0.6f, 0.65f, 0.55f), FLinearColor(0.75f, 0.74f, 0.7f)};
	const FLinearColor Fabrics[] = {FLinearColor(0.12f, 0.18f, 0.3f), FLinearColor(0.3f, 0.12f, 0.1f), FLinearColor(0.16f, 0.24f, 0.14f), FLinearColor(0.28f, 0.24f, 0.2f)};
	const int32 Style = FMath::Abs(House);
	// Repairs, in the order of Town::Sim's list: wiring, pipes, cabinets, floors, paint.
	const auto IsFixed = [this](int32 Part) { return ((Fixed >> Part) & 1) != 0; };
	const FLinearColor Paint = IsFixed(4) ? Walls[Style % 5] : FLinearColor(0.34f, 0.31f, 0.25f), Fabric = Fabrics[Style / 5 % 4];
	const FLinearColor Wood(0.22f, 0.12f, 0.06f), White(0.8f, 0.8f, 0.78f), Dark(0.06f, 0.05f, 0.05f), Metal(0.35f, 0.36f, 0.38f);
	const bool bLivedIn = Look == static_cast<uint8>(ELook::LivedIn), bYours = Look == static_cast<uint8>(ELook::Yours);
	const auto Bought = [this, bYours](Town::Fixture What) { return bYours && ((Furniture >> static_cast<int32>(What)) & 1) != 0; };

	const auto Put = [&](double AtX, double AtY, double AtZ, double SizeX, double SizeY, double SizeZ, const FLinearColor& Color, bool bSolid = true)
	{
		return AddBox(Plan.At(AtX, AtY, AtZ), FVector(SizeX, SizeY, SizeZ), Color, bSolid);
	};
	// The town's ground does the standing. This is only what the floor looks like.
	Put(0.0, 0.0, 1.0, X * 2.0, Y * 2.0, 2.0, IsFixed(3) ? Wood * 1.6f : FLinearColor(0.2f, 0.19f, 0.17f), false);
	Put(0.0, 0.0, WallHeight + 5.0, X * 2.0 + 20.0, Y * 2.0 + 20.0, 10.0, White);
	Put(0.0, -Y, WallHeight / 2.0, X * 2.0, 20.0, WallHeight, Paint);
	Put(0.0, Y, WallHeight / 2.0, X * 2.0, 20.0, WallHeight, Paint);
	Put(-X, 0.0, WallHeight / 2.0, 20.0, Y * 2.0, WallHeight, Paint);
	Put(X, 0.0, WallHeight / 2.0, 20.0, Y * 2.0, WallHeight, Paint);
	const auto Light = [&](double AtX, double AtY)
	{
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetRelativeLocation(Plan.At(AtX, AtY, WallHeight - 40.0));
		Lamp->SetIntensityUnits(ELightUnits::Lumens);
		Lamp->SetIntensity(IsFixed(0) ? 1100.f : 260.f); // one bare bulb
		Lamp->SetLightColor(FLinearColor(1.f, 0.88f, 0.7f));
		Lamp->SetAttenuationRadius(800.f);
		Lamp->SetupAttachment(RootComponent);
		Lamp->RegisterComponent();
	};
	const auto Bed = [&](double AtX, double Width)
	{
		Put(AtX, Y - 110.0, 25.0, Width, 200.0, 50.0, Fabric);
		Put(AtX, Y - 35.0, 55.0, Width - 20.0, 45.0, 12.0, White, false);
		Put(AtX, Y - 14.0, 60.0, Width, 8.0, 120.0, Wood);
	};

	if (Plan.bOneRoom)
	{
		Put(0.0, -Y + 12.0, DoorHeight / 2.0, 100.0, 8.0, DoorHeight, Wood, false);
		Bed(-X / 2.0, 150.0);
		Put(X - 45.0, -40.0, 30.0, 60.0, 140.0, 60.0, Wood);
		Put(X - 40.0, -40.0, 95.0, 10.0, 90.0, 55.0, Dark, false);
		Put(X - 60.0, Y - 60.0, 45.0, 100.0, 100.0, 90.0, White);
		Light(0.0, 0.0);
	}
	else
	{
		// Inside walls, each with a doorway halfway along both rooms.
		const auto WallPart = [&](bool bAcross, double From, double To, double Low, double High)
		{
			const double Middle = (From + To) / 2.0, Length = To - From;
			if (bAcross) { Put(Middle, 0.0, (Low + High) / 2.0, Length, 14.0, High - Low, Paint); }
			else { Put(0.0, Middle, (Low + High) / 2.0, 14.0, Length, High - Low, Paint); }
		};
		for (const bool bAcross : {true, false})
		{
			const double Half = bAcross ? X : Y, Gap = DoorWidth / 2.0;
			WallPart(bAcross, -Half, -Half / 2.0 - Gap, 0.0, WallHeight);
			WallPart(bAcross, -Half / 2.0 + Gap, Half / 2.0 - Gap, 0.0, WallHeight);
			WallPart(bAcross, Half / 2.0 + Gap, Half, 0.0, WallHeight);
			for (const double Door : {-Half / 2.0, Half / 2.0}) { WallPart(bAcross, Door - Gap, Door + Gap, DoorHeight, WallHeight); }
		}
		Put(-X / 2.0, -Y + 12.0, DoorHeight / 2.0, 100.0, 8.0, DoorHeight, Wood, false);
		Put(X / 2.0, Y - 12.0, DoorHeight / 2.0, 100.0, 8.0, DoorHeight, White, false);

		// Living room
		if (bLivedIn || Bought(Town::Fixture::Couch))
		{
			Put(-X + 330.0, -Y / 2.0 + 40.0, 22.0, 90.0, 160.0, 44.0, Fabric);
			Put(-X + 368.0, -Y / 2.0 + 40.0, 62.0, 16.0, 160.0, 40.0, Fabric);
		}
		if (bLivedIn || Bought(Town::Fixture::Television)) { Put(-X + 60.0, -Y / 2.0, 20.0, 50.0, 170.0, 40.0, Wood); }
		if (Bought(Town::Fixture::Television) || (House < 0 && bLivedIn)) { Put(-X + 60.0, -Y / 2.0, 75.0, 12.0, 120.0, 70.0, Dark, false); }
		if (bLivedIn) { Put(-60.0, -Y + 45.0, 42.0, 90.0, 45.0, 84.0, Wood); }
		if (Bought(Town::Fixture::WoodStove))
		{
			Put(-55.0, -Y + 60.0, 45.0, 70.0, 70.0, 70.0, Dark);
			Put(-55.0, -Y + 60.0, 185.0, 16.0, 16.0, 210.0, Dark, false);
		}
		if (Bought(Town::Fixture::Rug)) { Put(-X + 190.0, -Y / 2.0 + 40.0, 3.0, 180.0, 220.0, 2.0, FLinearColor(0.3f, 0.07f, 0.06f), false); }
		// Study, or a workshop if you buy the things for one
		if (bLivedIn)
		{
			Put(X - 60.0, -Y / 2.0, 37.0, 80.0, 160.0, 74.0, Wood);
			Put(X - 140.0, -Y / 2.0, 23.0, 50.0, 50.0, 46.0, Dark);
		}
		if (bLivedIn || Bought(Town::Fixture::Bookshelf)) { Put(60.0, -Y + 30.0, 100.0, 90.0, 35.0, 200.0, Wood); }
		if (Bought(Town::Fixture::Workbench))
		{
			Put(X - 55.0, -Y / 2.0, 44.0, 75.0, 190.0, 88.0, Wood * 1.4f);
			Put(X - 16.0, -Y / 2.0, 140.0, 6.0, 170.0, 70.0, Metal, false);
		}
		if (Bought(Town::Fixture::WeightBench))
		{
			Put(X / 2.0 - 30.0, -Y + 120.0, 24.0, 40.0, 130.0, 48.0, Dark);
			Put(X / 2.0 - 30.0, -Y + 75.0, 105.0, 170.0, 6.0, 6.0, Metal, false);
			for (const double Side : {-75.0, 75.0}) { Put(X / 2.0 - 30.0 + Side, -Y + 75.0, 105.0, 10.0, 42.0, 42.0, Dark, false); }
		}
		// Bedroom, with the shower in its corner
		if (bLivedIn || Bought(Town::Fixture::GoodBed)) { Bed(-X / 2.0, 160.0); }
		else if (bYours)
		{
			Put(-X / 2.0, Y - 110.0, 10.0, 110.0, 195.0, 20.0, White * 0.7f); // a mattress on the floor
			Put(-X / 2.0, Y - 35.0, 24.0, 60.0, 40.0, 10.0, Fabric, false);
		}
		if (bLivedIn)
		{
			Put(-X / 2.0 + 120.0, Y - 45.0, 23.0, 45.0, 45.0, 46.0, Wood);
			Put(-X + 60.0, Y - 330.0, 42.0, 50.0, 110.0, 84.0, Wood);
		}
		if (Bought(Town::Fixture::Strongbox)) { Put(-X + 45.0, Y - 45.0, 28.0, 55.0, 55.0, 56.0, Metal); }
		{
			const FVector Shower = ShowerSpot(Plan) - Plan.Center;
			const double At = Shower.X * Plan.Side;
			Put(At, Shower.Y, 5.0, 110.0, 110.0, 10.0, White, false);
			Put(At - 55.0, Shower.Y, 100.0, 4.0, 110.0, 190.0, FLinearColor(0.45f, 0.55f, 0.58f), false);
			if (IsFixed(1)) { Put(At + 45.0, Shower.Y, 205.0, 40.0, 10.0, 6.0, Metal, false); }
		}
		// Kitchen
		if (IsFixed(2))
		{
			Put(X - 45.0, Y / 2.0, 43.0, 65.0, 220.0, 86.0, White);
			Put(X - 28.0, Y / 2.0, 190.0, 36.0, 220.0, 70.0, White, false);
		}
		if (bLivedIn || bYours) { Put(X - 45.0, Y - 60.0, 92.0, 70.0, 75.0, 184.0, White * 0.8f); }
		if (Bought(Town::Fixture::Freezer)) { Put(X - 180.0, Y - 50.0, 45.0, 130.0, 65.0, 90.0, White); }
		if (bLivedIn || bYours) { Put(100.0, Y - 60.0, 37.0, 90.0, 90.0, 74.0, Wood); }
		if (Bought(Town::Fixture::Scale)) { Put(100.0, Y - 60.0, 78.0, 22.0, 18.0, 6.0, Metal, false); }
		for (const double RoomX : {-X / 2.0, X / 2.0}) { for (const double RoomY : {-Y / 2.0, Y / 2.0}) { Light(RoomX, RoomY); } }
	}

	for (const Town::HouseItem& Item : Town::Sim::ItemsIn(House))
	{
		const FItemLook* Shape = &ItemLooks[0];
		for (const FItemLook& Known : ItemLooks) { if (FCStringAnsi::Strcmp(Known.Name, Item.Name) == 0) { Shape = &Known; } }
		const FVector Spot = ItemSpot(Plan, Items.Num());
		Items.Add(AddBox(Spot + FVector(0.0, 0.0, Shape->Size.Z / 2.0), Shape->Size, Shape->Color, false));
	}
	OnRep_Taken();
}
