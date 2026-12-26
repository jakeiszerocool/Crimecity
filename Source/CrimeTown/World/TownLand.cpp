#include "World/TownLand.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TownSim.h"
#include "CrimeTown.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"
#include "StaticMeshResources.h"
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

FIntPoint SquareOf(double X, double Y) { return FIntPoint(FMath::RoundToInt32(X / SquareSize), FMath::RoundToInt32(Y / SquareSize)); }

// Lawns, woods and fields. Not roads, driveways, ball courts or water.
bool IsSoft(const UMaterialInterface* Look)
{
	const FString Name = Look ? Look->GetName() : FString();
	return Name == TEXT("M_Grass") || Name == TEXT("M_Country") || Name == TEXT("M_ForestFloor") || Name == TEXT("M_Field") || Name == TEXT("M_Dirt");
}

// Bare earth is never quite flat. The same spot always gives the same bump, so squares meet without a gap.
double Bump(int32 X, int32 Y)
{
	const uint32 Hash = HashCombine(GetTypeHash(X), GetTypeHash(Y));
	return (static_cast<double>(Hash % 1000u) / 999.0 - 0.5) * 7.0;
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
	const int32 Trunk = FindTree(Middle, 120.0);
	if (Trunk != INDEX_NONE && World->GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim().TreeState(Trunk) != 1) { return INDEX_NONE; } // anything but a stump is in the way
	const int32 Number = Town::Sim::LandNumber(static_cast<float>(Middle.X), static_cast<float>(Middle.Y));
	for (TActorIterator<ATownLand> It(World); It; ++It) { if (It->IsDug(Number)) { return Number; } } // it was fine to dig here before
	bool bKit = false; // without it the town is plain boxes, and only their height tells what can be dug
	for (TActorIterator<ATownTestBlock> It(World); It; ++It) { bKit = It->FindComponentByClass<UHierarchicalInstancedStaticMeshComponent>() != nullptr; }
	FCollisionQueryParams Query;
	Query.bReturnFaceIndex = true;
	for (int32 Spot = 0; Spot < 9; ++Spot)
	{
		const FVector Corner((Spot % 3 - 1) * 95.0, (Spot / 3 - 1) * 95.0, 0.0);
		FHitResult Hit;
		while (World->LineTraceSingleByChannel(Hit, Middle + Corner + FVector(0.0, 0.0, 3000.0), Middle + Corner - FVector(0.0, 0.0, 100.0), ECC_Visibility, Query))
		{
			// Branches overhead don't stop a shovel.
			const UStaticMeshComponent* Above = Cast<UStaticMeshComponent>(Hit.GetComponent());
			if (Above && Above->GetStaticMesh() && IsTreeMesh(Above->GetStaticMesh()->GetName())) { Query.AddIgnoredComponent(Above); continue; }
			int32 Section = 0;
			const UMaterialInterface* Look = Hit.GetComponent() ? Hit.GetComponent()->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section) : nullptr;
			if (IsSoft(Look)) { break; }
			if (bKit || Hit.ImpactPoint.Z > 45.0) { return INDEX_NONE; } // paved, built or under water
			break;
		}
	}
	return Number;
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
	for (const UStaticMeshComponent* Old : Marks) { Query.AddIgnoredComponent(Old); }
	return GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, 45.0), FVector(X, Y, -60.0), ECC_Visibility, Query) && !Hit.bStartPenetrating ? Hit.ImpactPoint.Z : 0.0;
}

UStaticMeshComponent* ATownLand::NextMark(int32& Used)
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
	return Marks[Used++];
}

void ATownLand::Stand(int32& Used, UStaticMesh* Mesh, const FVector& At, double Turn, double Scale)
{
	UStaticMeshComponent* Thing = NextMark(Used);
	Thing->EmptyOverrideMaterials();
	Thing->SetStaticMesh(Mesh);
	Thing->SetWorldLocationAndRotation(At, FRotator(0.0, Turn, 0.0));
	Thing->SetWorldScale3D(FVector(Scale));
	Thing->SetVisibility(true);
	Thing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// Plain shapes, for when the city kit has not been imported.
void ATownLand::Mark(int32& Used, bool bStump, bool bCone, const FVector& Center, const FVector& Size, const FLinearColor& Color, bool bSolid)
{
	UStaticMeshComponent* Block = NextMark(Used);
	Block->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, bCone ? TEXT("/Engine/BasicShapes/Cone.Cone") : bStump ? TEXT("/Engine/BasicShapes/Cylinder.Cylinder") : TEXT("/Engine/BasicShapes/Cube.Cube")));
	Block->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
	Block->SetWorldLocationAndRotation(Center, FRotator::ZeroRotator);
	Block->SetWorldScale3D(Size / 100.0);
	Block->SetVisibility(true);
	if (bSolid) { Block->SetCollisionProfileName(TEXT("BlockAll")); }
	else { Block->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	if (UMaterialInstanceDynamic* Paint = Block->CreateDynamicMaterialInstance(0)) { Paint->SetVectorParameterValue(TEXT("Color"), Color); }
}

void ATownLand::Show()
{
	const FLinearColor Bark(0.16f, 0.09f, 0.045f), Leaves(0.07f, 0.2f, 0.05f), Soil(0.13f, 0.075f, 0.04f), Deep(0.03f, 0.018f, 0.012f);
	HideTrees();
	TSet<int32> Drawn;
	ShowEarth(Drawn);
	const auto Height = [this](const FVector& At) { double High = 0.0; return Surface(At.X, At.Y, High) ? High : GroundHeight(At.X, At.Y); };
	UStaticMesh* StumpArt = Stumps.IsEmpty() ? nullptr : FindKitMesh(TEXT("SM_Stump"));
	UStaticMesh* SaplingArt = Saplings.IsEmpty() ? nullptr : FindKitMesh(TEXT("SM_Sapling"));
	int32 Used = 0;
	for (const int32 Number : Stumps)
	{
		const FVector At = SpotOf(Number), Foot = At + FVector(0.0, 0.0, Height(At));
		if (!StumpArt) { Mark(Used, true, false, Foot + FVector(0.0, 0.0, 17.0), FVector(48.0, 48.0, 34.0), Bark, false); continue; }
		double Tall = 1100.0; // a taller tree leaves a thicker stump
		if (const TArray<FHiddenTree>* Was = Hidden.Find(Number))
		{
			for (const FHiddenTree& Tree : *Was) { if (Tree.Batch.IsValid()) { Tall = Tree.Batch->GetStaticMesh()->GetBounds().BoxExtent.Z * 2.0 * Tree.Was.GetScale3D().Z; } }
		}
		Stand(Used, StumpArt, Foot, Number % 360, FMath::Clamp(Tall / 1100.0, 0.6, 1.8));
	}
	for (const int32 Number : Saplings)
	{
		const FVector At = SpotOf(Number), Foot = At + FVector(0.0, 0.0, Height(At));
		if (SaplingArt) { Stand(Used, SaplingArt, Foot, Number % 360, 1.0); }
		else { Mark(Used, false, true, Foot + FVector(0.0, 0.0, 65.0), FVector(70.0, 70.0, 130.0), Leaves, false); }
	}
	for (int32 Index = 0; Index < FMath::Min(Squares.Num(), Steps.Num()); ++Index)
	{
		if (Drawn.Contains(Squares[Index])) { continue; }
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
	LiftPeople();
}

UProceduralMeshComponent* ATownLand::Shape(const FString& Name)
{
	TObjectPtr<UProceduralMeshComponent>& Found = Shapes.FindOrAdd(Name);
	if (!Found)
	{
		Found = NewObject<UProceduralMeshComponent>(this, FName(*Name));
		Found->SetNetAddressable(); // named the same on every machine, because people stand on it
		Found->SetMobility(EComponentMobility::Movable);
		Found->SetupAttachment(RootComponent);
		Found->bUseAsyncCooking = false; // or people would fall through the ground for a moment
		Found->SetCollisionProfileName(TEXT("BlockAll"));
		Found->RegisterComponent();
	}
	return Found;
}

double ATownLand::Undisturbed(double X, double Y, bool& bFound) const
{
	double High = -1.0e9;
	for (int32 First = 0; First + 2 < Under.Num(); First += 3)
	{
		const FVector &A = Under[First].At, &B = Under[First + 1].At, &C = Under[First + 2].At;
		const double Area = (B.X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (B.Y - A.Y);
		if (FMath::Abs(Area) < 0.01) { continue; }
		const double U = ((X - A.X) * (C.Y - A.Y) - (C.X - A.X) * (Y - A.Y)) / Area, V = ((B.X - A.X) * (Y - A.Y) - (X - A.X) * (B.Y - A.Y)) / Area;
		if (U < -0.001 || V < -0.001 || U + V > 1.001) { continue; }
		High = FMath::Max(High, A.Z + U * (B.Z - A.Z) + V * (C.Z - A.Z));
	}
	bFound = High > -1.0e8;
	return bFound ? High : 0.0;
}

// Flat in the middle, sloping to meet whatever is next door: the lawn at its old height, or another dug square halfway.
bool ATownLand::Surface(double X, double Y, double& Height) const
{
	const FIntPoint Square = SquareOf(X, Y);
	const int32* Mine = Changed.Find(Square);
	if (!Mine) { return false; }
	constexpr double Slope = 0.2; // the sides take up 40 cm
	const double Over[2] = {X / SquareSize - Square.X + 0.5, Y / SquareSize - Square.Y + 0.5};
	int32 Side[2];
	double In[2]; // 0 on the edge, 1 where the flat part starts
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		Side[Axis] = Over[Axis] < 0.5 ? -1 : 1;
		In[Axis] = FMath::Clamp(FMath::Min(Over[Axis], 1.0 - Over[Axis]) / Slope, 0.0, 1.0);
	}
	// How high the edge or corner shared by these squares is, and how rough. Where one of them was never touched, it stays as it was.
	const auto Shared = [&](std::initializer_list<FIntPoint> Others)
	{
		FVector2D Sum(StepHeight * *Mine, 1.0);
		for (const FIntPoint& Other : Others)
		{
			const int32* Next = Changed.Find(Other);
			if (!Next) { return FVector2D::ZeroVector; }
			Sum.X += StepHeight * *Next;
		}
		Sum.X /= static_cast<double>(Others.size() + 1);
		return Sum;
	};
	const FIntPoint East(Square.X + Side[0], Square.Y), South(Square.X, Square.Y + Side[1]), Across(Square.X + Side[0], Square.Y + Side[1]);
	const FVector2D Rise = FMath::Lerp(FMath::Lerp(Shared({East, South, Across}), Shared({South}), In[0]), FMath::Lerp(Shared({East}), FVector2D(StepHeight * *Mine, 1.0), In[0]), In[1]);
	bool bFound = false;
	Height = Undisturbed(X, Y, bFound) + Rise.X + Rise.Y * Bump(FMath::RoundToInt32(X / 20.0), FMath::RoundToInt32(Y / 20.0));
	return true;
}

void ATownLand::ShowEarth(TSet<int32>& Drawn)
{
	Under.Reset();
	Changed.Reset();
	const int32 Count = FMath::Min(Squares.Num(), Steps.Num());
	if (Count > 0 && Tiles.IsEmpty())
	{
		for (TActorIterator<ATownTestBlock> Block(GetWorld()); Block; ++Block)
		{
			TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Batches(*Block);
			for (UHierarchicalInstancedStaticMeshComponent* Batch : Batches)
			{
				if (Batch->GetStaticMesh() && Batch->GetStaticMesh()->GetName().StartsWith(TEXT("SM_Ground")) && Batch->GetInstanceCount() == 1) { Tiles.AddDefaulted_GetRef().Art = Batch; }
			}
		}
	}
	for (int32 Index = 0; Index < Tiles.Num(); ++Index)
	{
		FGroundTile& Tile = Tiles[Index];
		if (!Tile.Art.IsValid()) { continue; }
		const FBox Room = Tile.Art->Bounds.GetBox();
		TArray<int32> Near;
		for (int32 Next = 0; Next < Count; ++Next)
		{
			const FVector At = SpotOf(Squares[Next]);
			if (At.X + 100.0 > Room.Min.X && At.X - 100.0 < Room.Max.X && At.Y + 100.0 > Room.Min.Y && At.Y - 100.0 < Room.Max.Y) { Near.Add(Squares[Next]); }
		}
		if (Near.IsEmpty() && Tile.Cut.IsEmpty()) { continue; }
		if (!Tile.bRead)
		{
			Tile.bRead = true;
			const UStaticMesh* Mesh = Tile.Art->GetStaticMesh();
			const FStaticMeshRenderData* Data = Mesh->GetRenderData();
			FTransform Place;
			if (Data && Data->LODResources.Num() > 0 && Tile.Art->GetInstanceTransform(0, Place, true))
			{
				const FStaticMeshLODResources& Whole = Data->LODResources[0];
				const FPositionVertexBuffer& Points = Whole.VertexBuffers.PositionVertexBuffer;
				const FStaticMeshVertexBuffer& Looks = Whole.VertexBuffers.StaticMeshVertexBuffer;
				const FIndexArrayView Order = Whole.IndexBuffer.GetArrayView();
				if (Points.GetVertexData() && Looks.GetTangentData() && Order.Num() > 0)
				{
					for (const FStaticMeshSection& Section : Whole.Sections)
					{
						FGroundPart& Part = Tile.Parts.AddDefaulted_GetRef();
						Part.Look = Tile.Art->GetMaterial(Section.MaterialIndex);
						Part.Corners.Reserve(static_cast<int32>(Section.NumTriangles) * 3);
						for (uint32 Corner = 0; Corner < Section.NumTriangles * 3; ++Corner)
						{
							const uint32 Vertex = Order[static_cast<int32>(Section.FirstIndex + Corner)];
							FCorner& Fresh = Part.Corners.AddDefaulted_GetRef();
							Fresh.At = Place.TransformPosition(FVector(Points.VertexPosition(Vertex)));
							Fresh.Up = Place.TransformVectorNoScale(FVector(FVector3f(Looks.VertexTangentZ(Vertex))));
							Fresh.Along = Place.TransformVectorNoScale(FVector(FVector3f(Looks.VertexTangentX(Vertex))));
							Fresh.Picture = FVector2D(Looks.GetVertexUV(Vertex, 0));
						}
					}
				}
				else { UE_LOG(LogCrimeTown, Warning, TEXT("%s can't be read while playing, so holes there are only painted on. Import the city kit again."), *Mesh->GetName()); }
			}
		}
		// The country lies around the whole town, so being inside its box doesn't mean being on it.
		TSet<int32> Holes;
		for (const FGroundPart& Part : Tile.Parts)
		{
			for (int32 First = 0; First + 2 < Part.Corners.Num(); First += 3)
			{
				const FVector &A = Part.Corners[First].At, &B = Part.Corners[First + 1].At, &C = Part.Corners[First + 2].At;
				const FVector2D Low(FMath::Min3(A.X, B.X, C.X), FMath::Min3(A.Y, B.Y, C.Y)), High(FMath::Max3(A.X, B.X, C.X), FMath::Max3(A.Y, B.Y, C.Y));
				bool bNear = false;
				for (const int32 Number : Near)
				{
					const FVector At = SpotOf(Number);
					if (At.X + 100.0 <= Low.X || At.X - 100.0 >= High.X || At.Y + 100.0 <= Low.Y || At.Y - 100.0 >= High.Y) { continue; }
					bNear = true;
					Holes.Add(Number);
				}
				if (bNear) { Under.Append(&Part.Corners[First], 3); }
			}
		}
		if (Holes.Num() != Tile.Cut.Num() || !Holes.Includes(Tile.Cut)) { CutTile(Index, Holes); }
	}
	TArray<int32> Filled;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector At = SpotOf(Squares[Index]);
		bool bFound = false;
		Undisturbed(At.X, At.Y, bFound);
		if (!bFound) { continue; }
		Changed.Add(SquareOf(At.X, At.Y), Steps[Index]);
		Drawn.Add(Squares[Index]);
		Filled.Add(Squares[Index]);
	}
	if (Filled.IsEmpty() && !Shapes.Contains(TEXT("Earth"))) { return; }

	constexpr int32 Cells = 10; // 20 cm each
	TArray<FVector> Points, Ups;
	TArray<FVector2D> Pictures;
	TArray<FProcMeshTangent> Alongs;
	TArray<int32> Order;
	for (const int32 Number : Filled)
	{
		const FVector At = SpotOf(Number);
		const int32 Base = Points.Num();
		const FIntPoint Square = SquareOf(At.X, At.Y);
		for (int32 X = 0; X <= Cells; ++X)
		{
			for (int32 Y = 0; Y <= Cells; ++Y)
			{
				// A hair inside, so the edge counts as this square and not the next.
				const FVector2D Spot(At.X + FMath::Clamp(X * 20.0 - 100.0, -99.99, 99.99), At.Y + FMath::Clamp(Y * 20.0 - 100.0, -99.99, 99.99));
				const auto High = [&](double Px, double Py) { double Z = 0.0; Surface(FMath::Clamp(Px, At.X - 99.99, At.X + 99.99), FMath::Clamp(Py, At.Y - 99.99, At.Y + 99.99), Z); return Z; };
				Points.Add(FVector(At.X + X * 20.0 - 100.0, At.Y + Y * 20.0 - 100.0, High(Spot.X, Spot.Y)));
				const double RiseX = (High(Spot.X + 20.0, Spot.Y) - High(Spot.X - 20.0, Spot.Y)) / 40.0, RiseY = (High(Spot.X, Spot.Y + 20.0) - High(Spot.X, Spot.Y - 20.0)) / 40.0;
				Ups.Add(FVector(-RiseX, -RiseY, 1.0).GetSafeNormal());
				Alongs.Add(FProcMeshTangent(FVector(1.0, 0.0, RiseX).GetSafeNormal(), false));
				Pictures.Add(FVector2D(Points.Last().X + Points.Last().Z * 0.7, Points.Last().Y + Points.Last().Z * 0.7) / 400.0); // earth is drawn four meters to the picture
			}
		}
		for (int32 X = 0; X < Cells; ++X)
		{
			for (int32 Y = 0; Y < Cells; ++Y)
			{
				const int32 A = Base + X * (Cells + 1) + Y, B = A + Cells + 1; // B is one step along X, A + 1 one step along Y
				Order.Append({A, A + 1, B, B, A + 1, B + 1});
			}
		}
	}
	UProceduralMeshComponent* Earth = Shape(TEXT("Earth"));
	Earth->ClearAllMeshSections();
	if (Points.IsEmpty()) { return; }
	Earth->CreateMeshSection(0, Points, Order, Ups, Pictures, TArray<FColor>(), Alongs, true);
	if (UMaterialInterface* Look = FindKitMaterial(TEXT("M_Dirt"))) { Earth->SetMaterial(0, Look); }
}

// Puts a copy with holes in place of one piece of ground, or the piece itself back once every hole in it is filled.
void ATownLand::CutTile(int32 Index, const TSet<int32>& Holes)
{
	FGroundTile& Tile = Tiles[Index];
	Tile.Cut = Holes;
	UProceduralMeshComponent* Copy = Shape(TEXT("Cut") + Tile.Art->GetStaticMesh()->GetName());
	Copy->ClearAllMeshSections();
	int32 Made = 0;
	for (const FGroundPart& Part : Tile.Parts)
	{
		if (Holes.IsEmpty()) { break; }
		TArray<FVector> Points, Ups;
		TArray<FVector2D> Pictures;
		TArray<FProcMeshTangent> Alongs;
		TArray<int32> Order;
		for (int32 First = 0; First + 2 < Part.Corners.Num(); First += 3)
		{
			TArray<TArray<FCorner>> Pieces;
			Pieces.Add(TArray<FCorner>(&Part.Corners[First], 3));
			for (const int32 Number : Holes)
			{
				const FVector At = SpotOf(Number);
				const double Edges[4] = {At.X - 100.0, At.X + 100.0, At.Y - 100.0, At.Y + 100.0};
				TArray<TArray<FCorner>> Left;
				for (TArray<FCorner>& Piece : Pieces)
				{
					FVector2D Low(1.0e12, 1.0e12), High(-1.0e12, -1.0e12);
					for (const FCorner& Corner : Piece) { Low = FVector2D::Min(Low, FVector2D(Corner.At)); High = FVector2D::Max(High, FVector2D(Corner.At)); }
					if (Low.X >= Edges[1] || High.X <= Edges[0] || Low.Y >= Edges[3] || High.Y <= Edges[2]) { Left.Add(MoveTemp(Piece)); continue; }
					// Slice along each side of the square in turn. What is outside stays, and what is left at the end is the hole.
					for (int32 Edge = 0; Edge < 4 && Piece.Num() >= 3; ++Edge)
					{
						const auto Past = [&](const FCorner& Corner) { const double Where = Edge < 2 ? Corner.At.X : Corner.At.Y; return Edge % 2 == 0 ? Edges[Edge] - Where : Where - Edges[Edge]; };
						TArray<FCorner> Outside, Inside;
						for (int32 Next = 0; Next < Piece.Num(); ++Next)
						{
							const FCorner &A = Piece[Next], &B = Piece[(Next + 1) % Piece.Num()];
							const double FarA = Past(A), FarB = Past(B);
							if (FarA >= 0.0) { Outside.Add(A); }
							if (FarA <= 0.0) { Inside.Add(A); }
							if ((FarA < 0.0 && FarB > 0.0) || (FarA > 0.0 && FarB < 0.0))
							{
								const double Share = FarA / (FarA - FarB);
								const FCorner Between{FMath::Lerp(A.At, B.At, Share), FMath::Lerp(A.Up, B.Up, Share), FMath::Lerp(A.Along, B.Along, Share), FMath::Lerp(A.Picture, B.Picture, Share)};
								Outside.Add(Between);
								Inside.Add(Between);
							}
						}
						if (Outside.Num() >= 3) { Left.Add(MoveTemp(Outside)); }
						Piece = MoveTemp(Inside);
					}
				}
				Pieces = MoveTemp(Left);
			}
			for (const TArray<FCorner>& Piece : Pieces)
			{
				const int32 Base = Points.Num();
				for (const FCorner& Corner : Piece)
				{
					Points.Add(Corner.At);
					Ups.Add(Corner.Up.GetSafeNormal());
					Alongs.Add(FProcMeshTangent(Corner.Along.GetSafeNormal(), false));
					Pictures.Add(Corner.Picture);
				}
				for (int32 Next = 2; Next < Piece.Num(); ++Next) { Order.Append({Base, Base + Next - 1, Base + Next}); }
			}
		}
		if (Order.IsEmpty()) { continue; }
		Copy->CreateMeshSection(Made, Points, Order, Ups, Pictures, TArray<FColor>(), Alongs, true);
		Copy->SetMaterial(Made++, Part.Look.Get());
	}
	Tile.Art->SetVisibility(Made == 0);
	Tile.Art->SetCollisionEnabled(Made == 0 ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

// Earth dumped under somebody's feet would leave them stuck inside it.
void ATownLand::LiftPeople() const
{
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (!It->HasAuthority() && !It->IsLocallyControlled()) { continue; }
		const FVector At = It->GetActorLocation();
		const double Half = It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Feet = At.Z - Half;
		double High = 0.0;
		if (Surface(At.X, At.Y, High) && Feet < High && Feet > High - 100.0) { It->SetActorLocation(FVector(At.X, At.Y, High + Half + 3.0), false, nullptr, ETeleportType::TeleportPhysics); }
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
