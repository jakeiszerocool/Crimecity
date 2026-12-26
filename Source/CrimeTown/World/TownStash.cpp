#include "World/TownStash.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TownSim.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"
#include "World/TownProps.h"
#include "World/TownSubsystem.h"

namespace
{
constexpr double CellSize = 1000.0;
constexpr double ArmReach = 190.0;
constexpr double CarReach = 290.0; // from the middle of the car

struct FStashPlace
{
	Town::StashKind Kind;
	int32 Number;
	FVector2D At;
};

FIntPoint CellOf(const FVector2D& At) { return FIntPoint(FMath::FloorToInt32(At.X / CellSize), FMath::FloorToInt32(At.Y / CellSize)); }

TOptional<Town::StashKind> KindOf(const FString& Mesh)
{
	if (Mesh == TEXT("SM_TrashCart") || Mesh == TEXT("SM_Bins") || Mesh == TEXT("SM_TrashBags")) { return Town::StashKind::Trash; }
	if (Mesh == TEXT("SM_Dumpster")) { return Town::StashKind::Dumpster; }
	if (Mesh == TEXT("SM_Mailbox")) { return Town::StashKind::Mailbox; }
	if (Mesh.StartsWith(TEXT("SM_Car"), ESearchCase::CaseSensitive)) { return Town::StashKind::Car; }
	return TOptional<Town::StashKind>();
}

const TMap<FIntPoint, TArray<FStashPlace>>& AllStashes()
{
	static const TMap<FIntPoint, TArray<FStashPlace>> Places = []()
	{
		TMap<FIntPoint, TArray<FStashPlace>> Out;
		TMap<const void*, TOptional<Town::StashKind>> Known; // by where the name is stored, since the layout repeats the same few hundred
		ForEachKitPiece([&](const TCHAR* Mesh, const FVector& Where)
		{
			const TOptional<Town::StashKind>* Kind = Known.Find(Mesh);
			if (!Kind) { Kind = &Known.Add(Mesh, KindOf(FString(Mesh))); }
			if (!Kind->IsSet()) { return; }
			FStashPlace Next;
			Next.Kind = Kind->GetValue();
			Next.At = FVector2D(Where.X, Where.Y);
			// Half a meter is close enough to survive small changes to the map.
			Next.Number = static_cast<int32>(HashCombineFast(static_cast<uint32>(FMath::RoundToInt32(Where.X / 50.0)) * 2654435761u, static_cast<uint32>(FMath::RoundToInt32(Where.Y / 50.0))) & 0x3fffffffu);
			Out.FindOrAdd(CellOf(Next.At)).Add(Next);
		});
		return Out;
	}();
	return Places;
}
}

void FindStash(const UWorld* World, const FVector& Near, Town::Nearby& Here)
{
	const Town::Sim& Sim = World->GetGameInstance()->GetSubsystem<UTownSubsystem>()->GetSim();
	double Closest = 1.0; // as a share of each one's reach, so a car doesn't always win
	const auto Consider = [&](Town::StashKind Kind, int32 Number, const FVector2D& At)
	{
		const double Reach = Kind == Town::StashKind::Car ? CarReach : ArmReach;
		const double Share = FVector2D::Distance(At, FVector2D(Near.X, Near.Y)) / Reach;
		if (Share >= Closest || Sim.IsSearched(Kind, Number)) { return; }
		Closest = Share;
		Here.Stash = Number;
		Here.StashOf = Kind;
	};
	const FIntPoint Middle = CellOf(FVector2D(Near.X, Near.Y));
	for (int32 X = -1; X <= 1; ++X)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			if (const TArray<FStashPlace>* Cell = AllStashes().Find(Middle + FIntPoint(X, Y))) { for (const FStashPlace& Next : *Cell) { Consider(Next.Kind, Next.Number, Next.At); } }
		}
	}
	for (TActorIterator<ATownDrop> It(World); It; ++It) { Consider(Town::StashKind::Wallet, It->House, FVector2D(It->GetActorLocation().X, It->GetActorLocation().Y)); }
}

ATownDrop::ATownDrop()
{
	bReplicates = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Wallet = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wallet"));
	Wallet->SetupAttachment(RootComponent);
	Wallet->SetMobility(EComponentMobility::Movable);
	Wallet->SetStaticMesh(Cube.Object);
	Wallet->SetRelativeScale3D(FVector(0.13f, 0.1f, 0.03f));
	Wallet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// Small and dark, so a faint light gives it away.
	Glint = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glint"));
	Glint->SetupAttachment(RootComponent);
	Glint->SetRelativeLocation(FVector(0.f, 0.f, 27.f));
	Glint->SetMobility(EComponentMobility::Movable);
	Glint->SetIntensityUnits(ELightUnits::Lumens);
	Glint->SetIntensity(40.f);
	Glint->SetLightColor(FLinearColor(1.f, 0.85f, 0.55f));
	Glint->SetAttenuationRadius(140.f);
	Glint->SetCastShadows(false);
}
