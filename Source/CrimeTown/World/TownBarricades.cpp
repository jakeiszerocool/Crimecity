#include "World/TownBarricades.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TownSim.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "World/TownSubsystem.h"

namespace
{
constexpr int32 Checkpoint = 4;

FTransform PostFrame(int32 Post) // X runs along the road
{
	const Town::PostPlace& Place = Town::PostPlaces()[static_cast<size_t>(Post)];
	return FTransform(FRotator(0.f, Place.Yaw, 0.f), FVector(Place.X, Place.Y, 0.f));
}
}

int32 FindPost(const FVector& Near, double Reach)
{
	for (int32 Post = 0; Post < Town::PostCount; ++Post)
	{
		const Town::PostPlace& Place = Town::PostPlaces()[static_cast<size_t>(Post)];
		if (FVector::DistSquared2D(FVector(Place.X, Place.Y, 0.f), Near) < Reach * Reach) { return Post; }
	}
	return INDEX_NONE;
}

FVector ATownBarricades::GuardSpot(int32 Post, int32 Number)
{
	const double Row = Number % 2 ? 330.0 : -330.0, Along = 190.0 * (Number / 2 % 3 - 1);
	if (Post < 0 || Post >= Town::PostCount) { return FVector(-11500.0 + 170.0 * (Number % 7 - 3), -46450.0, 110.0); } // on the grass between the police station and the road
	return PostFrame(Post).TransformPosition(FVector(Row, Along, 110.0));
}

ATownBarricades::ATownBarricades()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void ATownBarricades::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATownBarricades, Levels);
}

void ATownBarricades::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority()) { Sync(); }
	OnRep_Levels();
}

void ATownBarricades::Sync()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	TArray<int32> Fresh;
	for (int32 Post = 0; Post < Town::PostCount; ++Post)
	{
		const int32 State = Sim.PostState(Post);
		Fresh.Add(State == Town::HeldPost ? Checkpoint : State <= 0 ? 0 : State < 35 ? 1 : State < 70 ? 2 : 3);
	}
	if (Fresh == Levels) { return; }
	Levels = MoveTemp(Fresh);
	OnRep_Levels();
}

void ATownBarricades::OnRep_Levels()
{
	if (!HasActorBegunPlay()) { return; }
	while (Built.Num() < Levels.Num()) { Built.Add(0); }
	for (int32 Post = 0; Post < Levels.Num(); ++Post) { if (Built[Post] != Levels[Post]) { Built[Post] = Levels[Post]; Build(Post); } }
}

void ATownBarricades::AddPart(int32 Post, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid, const FRotator& Turn, bool bRound)
{
	// Named after what it belongs to, so the network can tell what somebody is standing on.
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Post%dLevel%dPart%d"), Post, Levels[Post], PartCount++)));
	Part->SetNetAddressable();
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, bRound ? TEXT("/Engine/BasicShapes/Cylinder.Cylinder") : TEXT("/Engine/BasicShapes/Cube.Cube")));
	Part->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
	Part->SetRelativeTransform(FTransform(Turn, Center, Size / 100.0) * PostFrame(Post));
	if (bSolid) { Part->SetCollisionProfileName(TEXT("BlockAll")); }
	else { Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	Part->SetCullDistance(20000.f); // a full barricade is over a hundred pieces
	Part->SetupAttachment(RootComponent);
	Part->RegisterComponent();
	if (UMaterialInstanceDynamic* Paint = Part->CreateDynamicMaterialInstance(0)) { Paint->SetVectorParameterValue(TEXT("Color"), Color); }
	Parts.Add(Part);
	PartPosts.Add(Post);
}

void ATownBarricades::Build(int32 Post)
{
	for (int32 Index = Parts.Num() - 1; Index >= 0; --Index)
	{
		if (PartPosts[Index] != Post) { continue; }
		if (IsValid(Parts[Index])) { Parts[Index]->DestroyComponent(); }
		Parts.RemoveAt(Index);
		PartPosts.RemoveAt(Index);
	}
	PartCount = 0;
	const int32 Level = Levels[Post];
	if (Level < 1) { return; }
	const double Half = Town::PostPlaces()[static_cast<size_t>(Post)].Wide / 2.0;
	const FLinearColor Lumber(0.45f, 0.29f, 0.14f), Rubber(0.02f, 0.02f, 0.02f), Concrete(0.42f, 0.42f, 0.4f), Olive(0.09f, 0.1f, 0.045f), Steel(0.3f, 0.31f, 0.32f), Lamp(1.f, 0.95f, 0.8f), Glass(0.03f, 0.05f, 0.07f);
	const auto Put = [&](double X, double Y, double Z, double Deep, double Wide, double High, const FLinearColor& Color, bool bSolid = true, const FRotator& Turn = FRotator::ZeroRotator, bool bRound = false) { AddPart(Post, FVector(X, Y, Z), FVector(Deep, Wide, High), Color, bSolid, Turn, bRound); };
	FRandomStream Luck(Post * 31 + 7); // the same pile for everybody

	if (Level == Checkpoint)
	{
		// Two rows of concrete with a gap you zigzag through, lights on masts, and a truck.
		for (const double Side : {-1.0, 1.0})
		{
			for (double Y = -Half + 100.0; Y < Half - 60.0; Y += 210.0)
			{
				if (FMath::Abs(Y - Side * Half * 0.45) < 130.0) { continue; }
				Put(Side * 150.0, Y, 15.0, 60.0, 200.0, 30.0, Concrete);
				Put(Side * 150.0, Y, 55.0, 28.0, 200.0, 50.0, Concrete);
			}
			Put(Side * 60.0, Side * (Half + 20.0), 250.0, 10.0, 10.0, 500.0, Steel, true, FRotator::ZeroRotator, true);
			Put(Side * 60.0, Side * (Half + 20.0), 490.0, 20.0, 110.0, 40.0, Steel, false);
			Put(Side * 72.0, Side * (Half + 20.0), 490.0, 4.0, 100.0, 32.0, Lamp, false);
		}
		const double TruckX = 820.0, TruckY = -Half + 160.0; // behind where the soldiers stand
		Put(TruckX + 60.0, TruckY, 175.0, 420.0, 220.0, 170.0, Olive); // the canvas over the back
		Put(TruckX - 235.0, TruckY, 150.0, 130.0, 210.0, 130.0, Olive);
		Put(TruckX - 345.0, TruckY, 115.0, 100.0, 200.0, 70.0, Olive);
		Put(TruckX - 302.0, TruckY, 178.0, 6.0, 180.0, 55.0, Glass, false);
		for (const double X : {-340.0, 90.0, 200.0}) { for (const double Side : {-1.0, 1.0}) { Put(TruckX + X, TruckY + Side * 95.0, 48.0, 96.0, 96.0, 34.0, Rubber, true, FRotator(0.f, 0.f, 90.f), true); } }
		return;
	}

	// Sandbags first, laid like bricks. Then boards, tires and whatever people had in the garage.
	const int32 Rows = Level == 1 ? 3 : Level == 2 ? 5 : 6;
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		for (double Y = -Half + (Row % 2 ? 75.0 : 37.0); Y < Half - 20.0; Y += 76.0)
		{
			if (Row == Rows - 1 && Luck.FRand() < 0.35f) { continue; }
			const float Shade = Luck.FRandRange(0.85f, 1.1f);
			Put(Luck.FRandRange(-6.f, 6.f), Y, 11.0 + 20.0 * Row, 46.0 - 3.0 * Row, 74.0, 21.0, FLinearColor(0.42f * Shade, 0.36f * Shade, 0.23f * Shade), true, FRotator(0.f, Luck.FRandRange(-5.f, 5.f), 0.f));
		}
	}
	if (Level < 2) { return; }
	for (double Y = -Half + 90.0; Y < Half; Y += 230.0)
	{
		for (int32 High = 0; High < 3; ++High) { Put(95.0, Y, 13.0 + 24.0 * High, 72.0, 72.0, 24.0, Rubber, true, FRotator::ZeroRotator, true); }
	}
	if (Level < 3) { return; }
	for (double Y = -Half + 30.0; Y < Half; Y += 34.0)
	{
		const double High = Luck.FRandRange(170.f, 235.f);
		Put(-52.0, Y, High / 2.0, 5.0, 28.0, High, Lumber * Luck.FRandRange(0.75f, 1.1f), true, FRotator(-9.f, 0.f, Luck.FRandRange(-4.f, 4.f)));
	}
	Put(-78.0, 0.0, 120.0, 9.0, Half * 2.0, 14.0, Lumber);
	Put(-85.0, Half * 0.35, 150.0, 3.0, 240.0, 80.0, FLinearColor(0.8f, 0.79f, 0.75f), false, FRotator(-9.f, 0.f, 0.f)); // a bedsheet, with nothing painted on it
}
