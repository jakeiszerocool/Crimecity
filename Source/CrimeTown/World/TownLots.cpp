#include "World/TownLots.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TownSim.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "World/TownProps.h"
#include "World/TownSubsystem.h"

namespace
{
constexpr double SlabHigh = 20.0, WallHigh = 280.0;

FTransform LotFrame(int32 Lot) // X points at the street
{
	const Town::LotPlace& Place = Town::Lots()[static_cast<size_t>(Lot)];
	return FTransform(FRotator(0.f, Place.Yaw, 0.f), FVector(Place.X, Place.Y, 0.f));
}
FVector2D HalfSize(int32 House) // half as deep and half as wide as a house that nice
{
	const double Nice = House % 10;
	return FVector2D(270.0 + 45.0 * Nice, 330.0 + 75.0 * Nice);
}
}

int32 FindLot(const FVector& Near, double Reach)
{
	int32 Best = INDEX_NONE;
	double Closest = Reach * Reach;
	for (int32 Index = 0; Index < static_cast<int32>(Town::Lots().size()); ++Index)
	{
		const Town::LotPlace& Place = Town::Lots()[static_cast<size_t>(Index)];
		const double Distance = FVector::DistSquared2D(FVector(Place.X, Place.Y, 0.f), Near);
		if (Distance < Closest) { Closest = Distance; Best = Index; }
	}
	return Best;
}

FVector FrontOf(int32 House)
{
	const int32 Lot = House >= Town::FirstLot ? (House - Town::FirstLot) / 10 : INDEX_NONE;
	if (Lot < 0 || Lot >= static_cast<int32>(Town::Lots().size())) { return HouseFront(House); }
	return LotFrame(Lot).TransformPosition(FVector(HalfSize(House).X + 180.0, 0.0, 110.0));
}

ATownLots::ATownLots()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void ATownLots::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATownLots, Houses);
	DOREPLIFETIME(ATownLots, Stages);
}

void ATownLots::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority()) { Sync(); }
	OnRep_Sites();
}

void ATownLots::Sync()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	TArray<int32> NewHouses, NewStages;
	for (int32 Lot = 0; Lot < static_cast<int32>(Town::Lots().size()); ++Lot)
	{
		const Town::Estate* Site = Sim.EstateOn(Lot);
		NewHouses.Add(Sim.HouseOnLot(Lot));
		NewStages.Add(Site ? Site->Stage : NewHouses.Last() >= 0 ? Town::BuildStages : -1);
	}
	if (NewHouses == Houses && NewStages == Stages) { return; }
	Houses = MoveTemp(NewHouses);
	Stages = MoveTemp(NewStages);
	OnRep_Sites();
}

void ATownLots::OnRep_Sites()
{
	if (!HasActorBegunPlay() || Houses.Num() != Stages.Num()) { return; }
	while (Built.Num() < Houses.Num()) { Built.Add(FIntPoint(-2, -2)); }
	for (int32 Lot = 0; Lot < Houses.Num(); ++Lot) { if (Built[Lot] != FIntPoint(Houses[Lot], Stages[Lot])) { Built[Lot] = FIntPoint(Houses[Lot], Stages[Lot]); Build(Lot); } }
}

void ATownLots::AddPart(int32 Lot, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid, float Lean)
{
	// Named after what it belongs to, so the network can tell which floor somebody is standing on.
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Lot%dHouse%dStage%dPart%d"), Lot, FMath::Max(0, Houses[Lot]) % 10, Stages[Lot] + 1, PartCount++)));
	Part->SetNetAddressable();
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Part->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
	Part->SetRelativeTransform(FTransform(FRotator(Lean, 0.f, 0.f), Center, Size / 100.0) * LotFrame(Lot));
	if (bSolid) { Part->SetCollisionProfileName(TEXT("BlockAll")); }
	else { Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	Part->SetupAttachment(RootComponent);
	Part->RegisterComponent();
	if (UMaterialInstanceDynamic* Paint = Part->CreateDynamicMaterialInstance(0)) { Paint->SetVectorParameterValue(TEXT("Color"), Color); }
	Parts.Add(Part);
	PartLots.Add(Lot);
}

void ATownLots::Build(int32 Lot)
{
	for (int32 Index = Parts.Num() - 1; Index >= 0; --Index)
	{
		if (PartLots[Index] != Lot) { continue; }
		if (IsValid(Parts[Index])) { Parts[Index]->DestroyComponent(); }
		Parts.RemoveAt(Index);
		PartLots.RemoveAt(Index);
	}
	PartCount = 0;
	const FLinearColor Lumber(0.45f, 0.29f, 0.14f), Soil(0.13f, 0.075f, 0.04f), Concrete(0.36f, 0.36f, 0.34f), Sheathing(0.5f, 0.36f, 0.19f), White(0.8f, 0.8f, 0.78f), Glass(0.03f, 0.05f, 0.07f);
	const auto Put = [&](double X, double Y, double Z, double Deep, double Wide, double High, const FLinearColor& Color, bool bSolid = true, float Lean = 0.f) { AddPart(Lot, FVector(X, Y, Z), FVector(Deep, Wide, High), Color, bSolid, Lean); };
	const int32 House = Houses[Lot], Stage = Stages[Lot];

	if (Stage < 1)
	{
		// Stakes in the corners, and a blank sign by the road while it's for sale.
		for (const double X : {-450.0, 450.0}) { for (const double Y : {-550.0, 550.0}) { Put(X, Y, 30.0, 6.0, 6.0, 60.0, Lumber, false); } }
		if (House < 0) { Put(520.0, 0.0, 60.0, 9.0, 9.0, 120.0, Lumber); Put(526.0, 0.0, 115.0, 4.0, 90.0, 60.0, White, false); }
		if (Stage < 0) { return; }
	}
	const FVector2D Half = HalfSize(House);
	const double X = Half.X, Y = Half.Y;
	if (Stage == 0) { Put(-X - 130.0, 0.0, 40.0, 120.0, 260.0, 80.0, Lumber); return; } // the first load of lumber
	if (Stage == 1)
	{
		for (const double Side : {-1.0, 1.0})
		{
			Put(Side * X, 0.0, 3.0, 60.0, Y * 2.0 + 60.0, 6.0, Soil, false);
			Put(0.0, Side * Y, 3.0, X * 2.0, 60.0, 6.0, Soil, false);
		}
		Put(-X - 130.0, 0.0, 40.0, 120.0, 260.0, 80.0, Lumber);
		Put(0.0, -Y - 150.0, 35.0, 200.0, 160.0, 70.0, Soil);
		return;
	}

	Put(0.0, 0.0, SlabHigh / 2.0, X * 2.0 + 20.0, Y * 2.0 + 20.0, SlabHigh, Concrete);
	if (Stage == 2) { Put(-X - 130.0, 0.0, 40.0, 120.0, 260.0, 80.0, Lumber); return; }

	const double Top = SlabHigh + WallHigh, DoorHalf = 55.0;
	const bool bWalls = Stage >= 5, bDone = Stage >= Town::BuildStages;
	if (!bWalls)
	{
		// Bare studs, with a gap where the door goes.
		for (double Along = -Y; Along <= Y + 1.0; Along += Y / 5.0)
		{
			Put(-X, Along, SlabHigh + WallHigh / 2.0, 14.0, 9.0, WallHigh, Lumber);
			if (FMath::Abs(Along) > DoorHalf) { Put(X, Along, SlabHigh + WallHigh / 2.0, 14.0, 9.0, WallHigh, Lumber); }
		}
		for (double Along = -X * 0.6; Along < X * 0.7; Along += X * 0.4) { for (const double Side : {-Y, Y}) { Put(Along, Side, SlabHigh + WallHigh / 2.0, 9.0, 14.0, WallHigh, Lumber); } }
		for (const double Side : {-1.0, 1.0})
		{
			Put(Side * X, 0.0, Top - 5.0, 14.0, Y * 2.0, 10.0, Lumber);
			Put(0.0, Side * Y, Top - 5.0, X * 2.0, 14.0, 10.0, Lumber);
		}
	}
	else
	{
		static const FLinearColor Sidings[] = {FLinearColor(0.55f, 0.6f, 0.62f), FLinearColor(0.62f, 0.55f, 0.42f), FLinearColor(0.36f, 0.42f, 0.33f), FLinearColor(0.72f, 0.7f, 0.64f), FLinearColor(0.3f, 0.36f, 0.45f)};
		const FLinearColor Skin = bDone ? Sidings[(Lot * 3 + House) % 5] : Sheathing;
		Put(-X, 0.0, SlabHigh + WallHigh / 2.0, 16.0, Y * 2.0, WallHigh, Skin);
		for (const double Side : {-1.0, 1.0})
		{
			Put(0.0, Side * Y, SlabHigh + WallHigh / 2.0, X * 2.0 + 16.0, 16.0, WallHigh, Skin);
			Put(X, Side * (Y + DoorHalf) / 2.0, SlabHigh + WallHigh / 2.0, 16.0, Y - DoorHalf, WallHigh, Skin);
		}
		Put(X, 0.0, Top - 32.0, 16.0, DoorHalf * 2.0, 64.0, Skin);
		Put(X - 2.0, 0.0, SlabHigh + 108.0, 10.0, DoorHalf * 2.0, 216.0, bDone ? FLinearColor(0.25f, 0.06f, 0.05f) : Lumber); // shut. GoIn takes you to the rooms
		if (Stage >= 6)
		{
			for (const double Side : {-1.0, 1.0})
			{
				Put(X + 7.0, Side * (Y + DoorHalf) / 2.0, SlabHigh + 160.0, 6.0, 150.0, 120.0, White, false);
				Put(X + 9.0, Side * (Y + DoorHalf) / 2.0, SlabHigh + 160.0, 6.0, 130.0, 100.0, Glass, false);
				Put(0.0, Side * (Y + 9.0), SlabHigh + 160.0, 130.0, 6.0, 100.0, Glass, false);
			}
		}
		if (bDone) { Put(X + 70.0, 0.0, 8.0, 120.0, 180.0, 16.0, Concrete); }
	}

	// The roof: two slopes that meet along the middle, first as rafters and then covered.
	const double Rise = X * 0.55, Slope = FMath::Sqrt(X * X + Rise * Rise) + 45.0;
	const float Pitch = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Rise, X)));
	for (const double Side : {-1.0, 1.0})
	{
		const FVector Middle(Side * X * 0.54, 0.0, Top + Rise * 0.46);
		if (Stage >= 4) { Put(Middle.X, 0.0, Middle.Z, Slope, Y * 2.0 + 60.0, 12.0, FLinearColor(0.09f, 0.085f, 0.08f), true, static_cast<float>(-Side) * Pitch); }
		else { for (double Along = -Y; Along <= Y + 1.0; Along += Y / 4.0) { Put(Middle.X, Along, Middle.Z, Slope, 9.0, 14.0, Lumber, false, static_cast<float>(-Side) * Pitch); } }
		// The triangle under the roof at each end, in steps the slope covers.
		if (bWalls) { for (int32 Row = 0; Row < 4; ++Row) { Put(0.0, Side * Y, Top + Rise * (0.11 + 0.22 * Row), X * 2.0 * (0.8 - 0.22 * Row), 14.0, Rise * 0.22, bDone ? White : Sheathing, false); } }
	}
}
