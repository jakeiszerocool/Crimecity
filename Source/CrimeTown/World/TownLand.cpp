#include "World/TownLand.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TownSim.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "World/TownProps.h"
#include "World/TownSubsystem.h"

namespace
{
constexpr double WoodsCell = 1000.0;
constexpr double SquareSize = 200.0;
constexpr double StepHeight = 25.0;

struct FTreePlace
{
	int32 Number;
	FVector2D At;
};

FIntPoint WoodsCellOf(const FVector2D& At) { return FIntPoint(FMath::FloorToInt32(At.X / WoodsCell), FMath::FloorToInt32(At.Y / WoodsCell)); }
bool IsTreeMesh(const FString& Mesh) { return Mesh.StartsWith(TEXT("SM_Tree"), ESearchCase::CaseSensitive) || Mesh.EndsWith(TEXT("Pine"), ESearchCase::CaseSensitive); }

const TMap<FIntPoint, TArray<FTreePlace>>& AllTrees()
{
	static const TMap<FIntPoint, TArray<FTreePlace>> Places = []()
	{
		TMap<FIntPoint, TArray<FTreePlace>> Out;
		TMap<const void*, bool> Known; // by where the name is stored, since the layout repeats the same few
		ForEachKitPiece([&](const TCHAR* Mesh, const FVector& Where)
		{
			const bool* bTree = Known.Find(Mesh);
			if (!bTree) { bTree = &Known.Add(Mesh, IsTreeMesh(FString(Mesh))); }
			if (!*bTree) { return; }
			FTreePlace Next;
			Next.At = FVector2D(Where.X, Where.Y);
			Next.Number = Town::Sim::LandNumber(static_cast<float>(Where.X), static_cast<float>(Where.Y));
			if (Next.Number >= 0) { Out.FindOrAdd(WoodsCellOf(Next.At)).Add(Next); }
		});
		return Out;
	}();
	return Places;
}

FVector SpotOf(int32 Number)
{
	float X = 0.f, Y = 0.f;
	Town::Sim::LandSpot(Number, X, Y);
	return FVector(X, Y, 0.0);
}
}

int32 FindTree(const FVector& Near, double Reach)
{
	const FVector2D Me(Near.X, Near.Y);
	const FIntPoint Middle = WoodsCellOf(Me);
	int32 Best = INDEX_NONE;
	double Closest = Reach * Reach;
	for (int32 X = -1; X <= 1; ++X)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			const TArray<FTreePlace>* Cell = AllTrees().Find(Middle + FIntPoint(X, Y));
			if (!Cell) { continue; }
			for (const FTreePlace& Next : *Cell)
			{
				const double Distance = FVector2D::DistSquared(Next.At, Me);
				if (Distance < Closest) { Closest = Distance; Best = Next.Number; }
			}
		}
	}
	return Best;
}

int32 GroundSquare(const UWorld* World, const FVector& Near)
{
	const FVector Middle(FMath::RoundToDouble(Near.X / SquareSize) * SquareSize, FMath::RoundToDouble(Near.Y / SquareSize) * SquareSize, 0.0);
	FCollisionQueryParams Query;
	for (TActorIterator<ATownLand> It(World); It; ++It) { Query.AddIgnoredActor(*It); }
	const int32 Trunk = FindTree(Middle, 120.0);
	if (Trunk != INDEX_NONE && World->GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().TreeState(Trunk) != 1) { return INDEX_NONE; } // anything but a stump is in the way
	for (const FVector& Corner : {FVector::ZeroVector, FVector(80.0, 80.0, 0.0), FVector(-80.0, 80.0, 0.0), FVector(80.0, -80.0, 0.0), FVector(-80.0, -80.0, 0.0)})
	{
		FHitResult Hit;
		const auto LookDown = [&]() { return World->LineTraceSingleByChannel(Hit, Middle + Corner + FVector(0.0, 0.0, 3000.0), Middle + Corner - FVector(0.0, 0.0, 60.0), ECC_Visibility, Query) && Hit.ImpactPoint.Z > 45.0; };
		while (LookDown())
		{
			// Anything taller than a curb is a wall, a roof or a parked car. Branches overhead don't stop a shovel.
			const UStaticMeshComponent* Above = Cast<UStaticMeshComponent>(Hit.GetComponent());
			if (!Above || !Above->GetStaticMesh() || !IsTreeMesh(Above->GetStaticMesh()->GetName())) { return INDEX_NONE; }
			Query.AddIgnoredComponent(Above);
		}
	}
	return Town::Sim::LandNumber(static_cast<float>(Middle.X), static_cast<float>(Middle.Y));
}

ATownLand::ATownLand()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void ATownLand::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATownLand, Stumps);
	DOREPLIFETIME(ATownLand, Saplings);
	DOREPLIFETIME(ATownLand, Squares);
	DOREPLIFETIME(ATownLand, Steps);
}

void ATownLand::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Land();
}

// A moment later, so the town has put its trees up first.
void ATownLand::OnRep_Land() { if (HasActorBegunPlay()) { GetWorldTimerManager().SetTimerForNextTick(this, &ATownLand::Show); } }

void ATownLand::Sync()
{
	const Town::Sim& Sim = GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	TArray<int32> NewStumps, NewSaplings, NewSquares;
	TArray<int8> NewSteps;
	for (const auto& Tree : Sim.Cut()) { (Sim.TreeState(Tree.first) == 2 ? NewSaplings : NewStumps).Add(Tree.first); }
	for (const auto& Square : Sim.Dug()) { if (Square.second != 0) { NewSquares.Add(Square.first); NewSteps.Add(static_cast<int8>(Square.second)); } }
	if (NewStumps == Stumps && NewSaplings == Saplings && NewSquares == Squares && NewSteps == Steps) { return; }
	Stumps = MoveTemp(NewStumps);
	Saplings = MoveTemp(NewSaplings);
	Squares = MoveTemp(NewSquares);
	Steps = MoveTemp(NewSteps);
	OnRep_Land();
}

double ATownLand::GroundHeight(double X, double Y) const
{
	FHitResult Hit;
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(this);
	return GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, 45.0), FVector(X, Y, -60.0), ECC_Visibility, Query) && !Hit.bStartPenetrating ? Hit.ImpactPoint.Z : 0.0;
}

void ATownLand::Mark(int32& Used, bool bStump, bool bCone, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid)
{
	if (!Marks.IsValidIndex(Used))
	{
		// Named the same on every machine, so the network can tell which pile somebody is standing on.
		UStaticMeshComponent* Fresh = NewObject<UStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Mark%d"), Marks.Num())));
		Fresh->SetNetAddressable();
		Fresh->SetMobility(EComponentMobility::Movable);
		Fresh->SetupAttachment(RootComponent);
		Fresh->RegisterComponent();
		Marks.Add(Fresh);
	}
	UStaticMeshComponent* Shape = Marks[Used++];
	Shape->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, bCone ? TEXT("/Engine/BasicShapes/Cone.Cone") : bStump ? TEXT("/Engine/BasicShapes/Cylinder.Cylinder") : TEXT("/Engine/BasicShapes/Cube.Cube")));
	Shape->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
	Shape->SetWorldLocation(Center);
	Shape->SetWorldScale3D(Size / 100.0);
	Shape->SetVisibility(true);
	if (bSolid) { Shape->SetCollisionProfileName(TEXT("BlockAll")); }
	else { Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	if (UMaterialInstanceDynamic* Paint = Shape->CreateDynamicMaterialInstance(0)) { Paint->SetVectorParameterValue(TEXT("Color"), Color); }
}

void ATownLand::Show()
{
	const FLinearColor Bark(0.16f, 0.09f, 0.045f), Leaves(0.07f, 0.2f, 0.05f), Soil(0.13f, 0.075f, 0.04f), Deep(0.03f, 0.018f, 0.012f);
	HideTrees();
	int32 Used = 0;
	for (const int32 Number : Stumps)
	{
		const FVector At = SpotOf(Number);
		Mark(Used, true, false, At + FVector(0.0, 0.0, GroundHeight(At.X, At.Y) + 17.0), FVector(48.0, 48.0, 34.0), Bark, false);
	}
	for (const int32 Number : Saplings)
	{
		const FVector At = SpotOf(Number);
		Mark(Used, false, true, At + FVector(0.0, 0.0, GroundHeight(At.X, At.Y) + 65.0), FVector(70.0, 70.0, 130.0), Leaves, false);
	}
	for (int32 Index = 0; Index < FMath::Min(Squares.Num(), Steps.Num()); ++Index)
	{
		const FVector At = SpotOf(Squares[Index]);
		const double Ground = GroundHeight(At.X, At.Y), High = StepHeight * Steps[Index];
		if (High > 0.0) { Mark(Used, false, false, At + FVector(0.0, 0.0, Ground + High / 2.0), FVector(SquareSize, SquareSize, High), Soil, true); }
		else { Mark(Used, false, false, At + FVector(0.0, 0.0, Ground + 1.0), FVector(SquareSize, SquareSize, 4.0), FMath::Lerp(Soil, Deep, FMath::Min(1.f, static_cast<float>(-Steps[Index]) / 6.f)), false); }
	}
	for (; Used < Marks.Num(); ++Used)
	{
		Marks[Used]->SetVisibility(false);
		Marks[Used]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

// Cut trees shrink to nothing in the town's own batches, and come back once they have grown again.
void ATownLand::HideTrees()
{
	TSet<int32> Gone;
	Gone.Append(Stumps);
	Gone.Append(Saplings);
	for (auto It = Hidden.CreateIterator(); It; ++It)
	{
		if (Gone.Contains(It->Key)) { continue; }
		for (const FHiddenTree& Tree : It->Value) { if (Tree.Batch.IsValid()) { Tree.Batch->UpdateInstanceTransform(Tree.Index, Tree.Was, true, true, true); } }
		It.RemoveCurrent();
	}
	for (const int32 Number : Gone)
	{
		if (Hidden.Contains(Number)) { continue; }
		const FVector At = SpotOf(Number);
		TArray<FHiddenTree> Found;
		for (TActorIterator<ATownTestBlock> Block(GetWorld()); Block; ++Block)
		{
			TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Batches(*Block);
			for (UHierarchicalInstancedStaticMeshComponent* Batch : Batches)
			{
				if (!Batch->GetStaticMesh() || !IsTreeMesh(Batch->GetStaticMesh()->GetName())) { continue; }
				for (const int32 Index : Batch->GetInstancesOverlappingSphere(At, 100.f, true))
				{
					FHiddenTree Tree;
					if (!Batch->GetInstanceTransform(Index, Tree.Was, true)) { continue; }
					const FVector Where = Tree.Was.GetLocation();
					if (Town::Sim::LandNumber(static_cast<float>(Where.X), static_cast<float>(Where.Y)) != Number) { continue; } // only its branches reach here
					Tree.Batch = Batch;
					Tree.Index = Index;
					Found.Add(Tree);
				}
			}
		}
		for (const FHiddenTree& Tree : Found)
		{
			FTransform Tiny = Tree.Was;
			Tiny.SetScale3D(FVector(0.001));
			Tree.Batch->UpdateInstanceTransform(Tree.Index, Tiny, true, true, true);
		}
		Hidden.Add(Number, MoveTemp(Found));
	}
}
