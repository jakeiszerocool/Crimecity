#include "World/TownBench.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CrimeTown.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/TownPlayer.h"
#include "ProceduralMeshComponent.h"
#include "World/TownProps.h"

namespace
{
#define BENCH_KINDS
#include "World/BenchStages.inl"
#undef BENCH_KINDS

struct FBenchMotion
{
	EBenchDrive Drive;
	EBenchMove Move;
	float From, To;
};
struct FBenchPiece
{
	const TCHAR* Mesh;
	FVector At;
	FQuat Spin;
	float Size;
	int32 On; // the piece it is fixed to
	int32 First, Count;
};
struct FBenchStage
{
	FVector Eye, Look;
	float Angle, Focus;
	FVector AreaFrom, AreaTo, ScreenFrom, ScreenTo;
	int32 First, Count;
};
const FBenchMotion BenchMotions[] = {
#define BENCH_MOTIONS
#include "World/BenchStages.inl"
#undef BENCH_MOTIONS
};
const FBenchPiece BenchPieces[] = {
#define BENCH_PIECES
#include "World/BenchStages.inl"
#undef BENCH_PIECES
};
const FBenchStage BenchStages[] = {
#define BENCH_STAGES
#include "World/BenchStages.inl"
#undef BENCH_STAGES
};

int32 BenchStageOf(Town::Task What)
{
	switch (What)
	{
#define BENCH_TASKS
#include "World/BenchStages.inl"
#undef BENCH_TASKS
	default: return INDEX_NONE;
	}
}

constexpr float TileSize = 12.f; // floors() in Art/Source/bench_sets.py
constexpr float LampLux = 7.f;   // the town's sun is 8
FVector TileSpot(int32 Tile) { return FVector((static_cast<float>(Tile % Town::MopWide) + 0.5f - Town::MopWide * 0.5f) * TileSize, (static_cast<float>(Tile / Town::MopWide) + 0.5f - Town::MopTall * 0.5f) * TileSize, 0.0); }

// How far somebody can see this way before something is in it.
double ClearWay(const ATownPlayer* Mine, const FVector& From, const FVector& Way, double Far, float Wide)
{
	FCollisionQueryParams Skip(FName(TEXT("TownBench")), false, Mine);
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	Solid.AddObjectTypesToQuery(ECC_Pawn);
	FHitResult Hit;
	return Mine->GetWorld()->SweepSingleByObjectType(Hit, From, From + Way * Far, FQuat::Identity, Solid, FCollisionShape::MakeSphere(Wide), Skip) ? static_cast<double>(Hit.Distance) : Far;
}
}

ATownBench::ATownBench()
{
	PrimaryActorTick.bCanEverTick = false; // the screen moves it
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->bConstrainAspectRatio = false;
	Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	Camera->PostProcessSettings.MotionBlurAmount = 0.f;
	Lamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(RootComponent);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetInnerConeAngle(30.f);
	Lamp->SetOuterConeAngle(62.f);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetLightColor(FLinearColor(0.62f, 0.78f, 1.f));
	Glow->SetCastShadows(false);
}

void ATownBench::LookFrom(const FVector& From, const FVector& To, float Angle, float Focus)
{
	const FVector Away = (To - From).GetSafeNormal();
	Camera->SetRelativeLocationAndRotation(From, Away.Rotation());
	Camera->SetFieldOfView(Angle);
	FPostProcessSettings& Lens = Camera->PostProcessSettings;
	Lens.bOverride_DepthOfFieldFocalDistance = true;
	Lens.DepthOfFieldFocalDistance = Focus;
	Lens.bOverride_DepthOfFieldFstop = true;
	// The same softness behind a lock and behind a wall. What is near can't be allowed to blur away.
	Lens.DepthOfFieldFstop = FMath::Clamp(520.f / FMath::Max(20.f, Focus), 1.8f, 9.f);
	// One lamp over the left shoulder and a little cool light from the right, both about as strong as daylight wherever they end up.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Away).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(Away, Right);
	const auto Set = [&](ULocalLightComponent* Light, const FVector& Spot, float Lux)
	{
		const float Far = static_cast<float>(FVector::Dist(Spot, To));
		Light->SetRelativeLocationAndRotation(Spot, (To - Spot).Rotation());
		Light->SetIntensity(Lux * FMath::Square(Far / 100.f));
		Light->SetAttenuationRadius(Far * 3.5f);
	};
	Set(Lamp, To - Away * (Focus * 0.55f) - Right * (Focus * 0.5f) + Up * (Focus * 0.55f), LampLux);
	Set(Glow, To - Away * (Focus * 0.35f) + Right * (Focus * 0.7f) + Up * (Focus * 0.15f), LampLux * 0.3f);
	Lamp->SetSourceRadius(Focus * 0.07f);
	Glow->SetSourceRadius(Focus * 0.1f);
}

UStaticMeshComponent* ATownBench::AddPiece(UStaticMesh* Mesh, USceneComponent* On, const FVector& At)
{
	UStaticMeshComponent* Fresh = NewObject<UStaticMeshComponent>(this);
	Fresh->SetMobility(EComponentMobility::Movable);
	Fresh->SetStaticMesh(Mesh);
	Fresh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fresh->SetupAttachment(On);
	Fresh->SetRelativeLocation(At);
	Fresh->RegisterComponent();
	return Fresh;
}

ATownBench* ATownBench::Open(ATownPlayer* Mine, Town::Task What)
{
	const int32 Which = BenchStageOf(What);
	if (!Mine || Which == INDEX_NONE) { return nullptr; }
	const FBenchStage& Set = BenchStages[Which];
	TArray<UStaticMesh*> Meshes;
	for (int32 Index = 0; Index < Set.Count; ++Index)
	{
		UStaticMesh* Mesh = FindKitMesh(BenchPieces[Set.First + Index].Mesh);
		if (!Mesh)
		{
			UE_LOG(LogCrimeTown, Warning, TEXT("Mini-game scene: no %s yet, so it is drawn flat. Import the city kit again."), BenchPieces[Set.First + Index].Mesh);
			return nullptr;
		}
		Meshes.Add(Mesh);
	}

	// The last one may still be fading out, in the same spot.
	for (TActorIterator<ATownBench> It(Mine->GetWorld()); It; ++It) { It->SetActorHiddenInGame(true); }

	// In front of you if there's room, or else to the side with the most. A scene looks along its own -Y.
	const FVector Eyes = Mine->GetActorLocation() + FVector(0.0, 0.0, 62.0);
	const double Facing = Mine->GetControlRotation().Yaw;
	const double Needed = static_cast<double>(Set.Focus) + 40.0;
	double Yaw = Facing, Best = -1.0e9;
	for (int32 Step = 0; Step < 12; ++Step)
	{
		const double Turn = 30.0 * ((Step + 1) / 2) * (Step % 2 ? 1.0 : -1.0);
		const double Worth = FMath::Min(ClearWay(Mine, Eyes, FRotator(0.0, Facing + Turn, 0.0).Vector(), Needed, 26.f), Needed) - FMath::Abs(Turn) * 0.1;
		if (Worth > Best) { Best = Worth; Yaw = Facing + Turn; }
	}
	const FRotator Turned(0.0, Yaw + 90.0, 0.0);
	FActorSpawnParameters How;
	How.ObjectFlags |= RF_Transient;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATownBench* Out = Mine->GetWorld()->SpawnActor<ATownBench>(Eyes - Turned.RotateVector(Set.Eye), Turned, How);
	if (!Out) { return nullptr; }
	Out->Stage = Which;
	for (int32 Index = 0; Index < Set.Count; ++Index)
	{
		const FBenchPiece& Piece = BenchPieces[Set.First + Index];
		Out->Pieces.Add(Out->AddPiece(Meshes[Index], Out->Pieces.IsValidIndex(Piece.On) ? Out->Pieces[Piece.On].Get() : Out->GetRootComponent(), Piece.At));
		if (FCString::Strcmp(Piece.Mesh, TEXT("SM_BenchSteak")) == 0) { Out->Meat = Out->Pieces.Last()->CreateAndSetMaterialInstanceDynamic(0); }
	}
	Out->PrestreamTextures(20.f, true); // you see it from up close at once, before Unreal would think to load the sharp ones
	Out->LookFrom(Set.Eye, Set.Look, Set.Angle, Set.Focus);
	Out->TakeOver(Mine, 0.35f, true);
	return Out;
}

ATownBench* ATownBench::OpenPortrait(ATownPlayer* Mine)
{
	if (!Mine) { return nullptr; }
	// From wherever there's room, starting at the front and a little to the side.
	const FVector Chest = Mine->GetActorLocation() + FVector(0.0, 0.0, 42.0);
	const double Facing = Mine->GetActorRotation().Yaw;
	for (const double Turn : {-18.0, 18.0, -45.0, 45.0, -70.0, 70.0})
	{
		const FVector Way = FRotator(0.0, Facing + Turn, 0.0).Vector();
		const double Room = ClearWay(Mine, Chest, Way, 260.0, 18.f);
		if (Room < 170.0) { continue; }
		FActorSpawnParameters How;
		How.ObjectFlags |= RF_Transient;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATownBench* Out = Mine->GetWorld()->SpawnActor<ATownBench>(Chest, FRotator::ZeroRotator, How);
		if (!Out) { return nullptr; }
		const double Far = FMath::Min(Room - 10.0, 230.0);
		Out->LookFrom(Way * Far + FVector(0.0, 0.0, 30.0), FVector(0.0, 0.0, 20.0), 46.f, static_cast<float>(Far));
		Out->TakeOver(Mine, 0.f, false);
		return Out;
	}
	return nullptr;
}

void ATownBench::TakeOver(ATownPlayer* Mine, float Blend, bool bHideThem)
{
	Watcher = Mine;
	APlayerController* Eyes = Cast<APlayerController>(Mine->GetController());
	if (!Eyes) { return; }
	if (bHideThem)
	{
		bHidThem = true;
		Eyes->HiddenActors.AddUnique(Mine); // your own back would be in the way
	}
	Eyes->SetViewTargetWithBlend(this, Blend, VTBlend_Cubic);
	// The menu stops the town, and a stopped town doesn't move the camera by itself.
	if (Blend <= 0.f && Eyes->PlayerCameraManager) { Eyes->PlayerCameraManager->UpdateCamera(0.f); }
}

void ATownBench::Shut(float Blend)
{
	APlayerController* Eyes = Watcher.IsValid() ? Cast<APlayerController>(Watcher->GetController()) : nullptr;
	if (Eyes && Eyes->GetViewTarget() == this)
	{
		Eyes->SetViewTargetWithBlend(Watcher.Get(), Blend, VTBlend_Cubic);
		if (Blend <= 0.f && Eyes->PlayerCameraManager) { Eyes->PlayerCameraManager->UpdateCamera(0.f); }
	}
	if (Blend > 0.f) { SetLifeSpan(Blend + 0.05f); }
	else { Destroy(); }
}

void ATownBench::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	APlayerController* Eyes = Watcher.IsValid() ? Cast<APlayerController>(Watcher->GetController()) : nullptr;
	// The next scene may have taken over already, and then you stay out of sight.
	const ATownBench* Next = Eyes ? Cast<ATownBench>(Eyes->GetViewTarget()) : nullptr;
	if (Eyes && bHidThem && (!Next || Next == this || !Next->bHidThem)) { Eyes->HiddenActors.Remove(Watcher.Get()); }
	Super::EndPlay(EndPlayReason);
}

bool ATownBench::GetArea(FVector& From, FVector& To) const
{
	if (Stage == INDEX_NONE || BenchStages[Stage].AreaFrom.Equals(BenchStages[Stage].AreaTo)) { return false; }
	From = GetActorTransform().TransformPosition(BenchStages[Stage].AreaFrom);
	To = GetActorTransform().TransformPosition(BenchStages[Stage].AreaTo);
	return true;
}

bool ATownBench::GetScreen(FVector& From, FVector& To) const
{
	if (Stage == INDEX_NONE || BenchStages[Stage].ScreenFrom.Equals(BenchStages[Stage].ScreenTo)) { return false; }
	From = GetActorTransform().TransformPosition(BenchStages[Stage].ScreenFrom);
	To = GetActorTransform().TransformPosition(BenchStages[Stage].ScreenTo);
	return true;
}

FVector ATownBench::WireSpot(int32 Index, int32 Count, bool bEnd) const
{
	if (Stage == INDEX_NONE) { return GetActorLocation(); }
	const FBenchStage& Set = BenchStages[Stage];
	const double Down = (static_cast<double>(Index) + 0.5) / static_cast<double>(FMath::Max(1, Count));
	return GetActorTransform().TransformPosition(FVector(bEnd ? Set.AreaTo.X : Set.AreaFrom.X, Set.AreaFrom.Y, FMath::Lerp(Set.AreaFrom.Z, Set.AreaTo.Z, Down)));
}

void ATownBench::Follow(const FTownBenchState& Now, float DeltaSeconds)
{
	if (Stage == INDEX_NONE) { return; }
	const FBenchStage& Set = BenchStages[Stage];
	const Town::GameKind Kind = Town::FactsOf(Now.Game.What).Kind;
	const bool bFill = Kind == Town::GameKind::Fill, bMeter = bFill || Kind == Town::GameKind::Swing;
	const float Meter = bMeter ? Town::MeterAt(Now.Game, Now.Time) : 0.f, Middle = (Now.Board.Low + Now.Board.High) * 0.5f;

	float Drives[static_cast<int32>(EBenchDrive::Count)] = {};
	const auto Drive = [&Drives](EBenchDrive What) -> float& { return Drives[static_cast<int32>(What)]; };
	Drive(EBenchDrive::Dial) = Now.Dial;
	Drive(EBenchDrive::Give) = Now.Give;
	Drive(EBenchDrive::Click) = Kind == Town::GameKind::Safe ? Town::DialFeel(Now.Game, Now.Dial) : 0.f;
	Drive(EBenchDrive::Level) = Meter;
	Drive(EBenchDrive::Swing) = Meter;
	Drive(EBenchDrive::Target) = Middle;
	Drive(EBenchDrive::Off) = 0.5f + (Meter - Middle);
	Drive(EBenchDrive::Act) = Now.Act;
	Drive(EBenchDrive::Good) = Now.Glad;
	Drive(EBenchDrive::Round) = static_cast<float>(Now.Game.Round) / static_cast<float>(FMath::Max(1, Now.Game.Rounds));
	Drive(EBenchDrive::Wave) = 0.5f + 0.5f * FMath::Sin(Now.Time * 9.f);
	Drive(EBenchDrive::Pour) = bFill && Now.Time > 0.6f && Meter < 1.f && Now.Act <= 0.01f ? 1.f : 0.f;

	// pose() in Art/Source/bench.py does the same.
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		const FBenchPiece& Piece = BenchPieces[Set.First + Index];
		FVector At = Piece.At, Size(Piece.Size);
		FQuat Turned = FQuat::Identity;
		bool bShown = true;
		for (int32 Step = 0; Step < Piece.Count; ++Step)
		{
			const FBenchMotion& Motion = BenchMotions[Piece.First + Step];
			const float Value = FMath::Clamp(Drive(Motion.Drive), 0.f, 1.f), Amount = FMath::Lerp(Motion.From, Motion.To, Value);
			switch (Motion.Move)
			{
			case EBenchMove::TurnX: Turned = Turned * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Amount)); break;
			case EBenchMove::TurnY: Turned = Turned * FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Amount)); break;
			case EBenchMove::TurnZ: Turned = Turned * FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Amount)); break;
			case EBenchMove::MoveX: At.X += Amount; break;
			case EBenchMove::MoveY: At.Y += Amount; break;
			case EBenchMove::MoveZ: At.Z += Amount; break;
			case EBenchMove::GrowX: Size.X *= Amount; break;
			case EBenchMove::GrowY: Size.Y *= Amount; break;
			case EBenchMove::GrowZ: Size.Z *= Amount; break;
			case EBenchMove::GrowAll: Size *= Amount; break;
			default: bShown = bShown && Value >= Motion.From && Value <= Motion.To; break;
			}
		}
		if (Now.Shake > 0.01f && Piece.Count > 0 && !bMeter) { At.X += 0.35 * Now.Shake * FMath::Sin(Now.Time * 60.f); }
		Pieces[Index]->SetRelativeTransform(FTransform(Piece.Spin * Turned, At, Size.ComponentMax(FVector(0.0001))));
		Pieces[Index]->SetVisibility(bShown);
	}
	if (Meat)
	{
		const FLinearColor Raw(0.42f, 0.09f, 0.07f), Done(0.24f, 0.10f, 0.045f), Burnt(0.025f, 0.02f, 0.018f);
		Meat->SetVectorParameterValue(TEXT("BaseColorFactor"), Meter < Middle ? FMath::Lerp(Raw, Done, Meter / FMath::Max(0.01f, Middle)) : FMath::Lerp(Done, Burnt, FMath::Clamp((Meter - Now.Board.High) / FMath::Max(0.01f, 1.f - Now.Board.High), 0.f, 1.f)));
	}
	if (Kind == Town::GameKind::Floor) { LayFloor(Now, DeltaSeconds); }
	if (Kind == Town::GameKind::Wires) { LayWires(Now); }
}

// Six by four squares. The stage brings one square, one patch of dirt and the tool.
void ATownBench::LayFloor(const FTownBenchState& Now, float DeltaSeconds)
{
	if (Pieces.Num() < 4) { return; }
	const FVector Wanted = TileSpot(Now.Game.At);
	if (Tiles.Num() == 0)
	{
		for (int32 Tile = 0; Tile < Town::MopWide * Town::MopTall; ++Tile)
		{
			Tiles.Add(AddPiece(Pieces[1]->GetStaticMesh(), GetRootComponent(), TileSpot(Tile)));
			Dirt.Add(AddPiece(Pieces[2]->GetStaticMesh(), GetRootComponent(), TileSpot(Tile)));
			Dirt.Last()->SetRelativeRotation(FRotator(0.0, 90.0 * ((Tile * 7) % 4), 0.0)); // so no two next to each other look the same
		}
		Tool = Wanted;
	}
	Pieces[1]->SetVisibility(false);
	Pieces[2]->SetVisibility(false);
	for (int32 Tile = 0; Tile < Dirt.Num(); ++Tile)
	{
		// What you clean shrinks away instead of blinking out.
		const float Left = FMath::FInterpTo(static_cast<float>(Dirt[Tile]->GetRelativeScale3D().X), (Now.Game.Dirty >> Tile) & 1u ? 1.f : 0.001f, DeltaSeconds, 9.f);
		Dirt[Tile]->SetRelativeScale3D(FVector(FMath::Max(0.001f, Left)));
		Dirt[Tile]->SetVisibility(Left > 0.03f);
	}
	Tool = FMath::VInterpTo(Tool, Wanted, DeltaSeconds, 13.f);
	const double Going = FMath::Clamp((Wanted.X - Tool.X) * 1.6, -14.0, 14.0);
	Pieces[3]->SetRelativeTransform(FTransform(FRotator(0.0, 0.0, 0.0).Quaternion() * FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Going)), Tool + FVector(0.0, 0.0, 0.3)));
}

// The wires run across the board and over each other, the way the brain mixed them.
void ATownBench::LayWires(const FTownBenchState& Now)
{
	if (WiredRound == Now.Game.Round && WiredFor == Now.Game.Seed) { return; }
	WiredRound = Now.Game.Round;
	WiredFor = Now.Game.Seed;
	const int32 Count = static_cast<int32>(Now.Board.Ends.size());
	UStaticMesh* const End = FindKitMesh(TEXT("SM_BenchWireEnd"));
	UStaticMesh* const Off = FindKitMesh(TEXT("SM_BenchWireLamp"));
	UStaticMesh* const Lit = FindKitMesh(Town::IsCrimeTask(Now.Game.What) ? TEXT("SM_BenchWireOnRed") : TEXT("SM_BenchWireOnAmber"));
	for (UStaticMeshComponent* Old : Ends) { if (Old) { Old->DestroyComponent(); } }
	Ends.Reset();
	if (!Wires)
	{
		Wires = NewObject<UProceduralMeshComponent>(this);
		Wires->SetMobility(EComponentMobility::Movable);
		Wires->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wires->SetupAttachment(GetRootComponent());
		Wires->RegisterComponent();
	}
	Wires->ClearAllMeshSections();
	// Two colors only, or there would be nothing to follow.
	UMaterialInterface* const Coats[] = {FindKitMaterial(TEXT("M_BenchRedPlastic")), FindKitMaterial(TEXT("M_BenchBlack"))};
	const FTransform Back = GetActorTransform().Inverse();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const int32 To = Now.Board.Ends[static_cast<size_t>(Index)];
		const FVector A = Back.TransformPosition(WireSpot(Index, Count, false)), B = Back.TransformPosition(WireSpot(To, Count, true));
		if (End) { Ends.Add(AddPiece(End, GetRootComponent(), A)); }
		if (Off) { Ends.Add(AddPiece(Off, GetRootComponent(), B)); Ends.Last()->SetRelativeRotation(FRotator::ZeroRotator); }
		if (Lit && To == Now.Board.Goal) { Ends.Add(AddPiece(Lit, GetRootComponent(), B)); }

		constexpr int32 Steps = 72, Sides = 10;
		constexpr double Thick = 0.42;
		TArray<FVector> Line;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const double Along = static_cast<double>(Step) / Steps, Loose = FMath::Sin(Along * UE_DOUBLE_PI);
			FVector Spot = FMath::Lerp(A + FVector(1.4, 0.0, 0.0), B - FVector(1.4, 0.0, 0.0), Along);
			Spot.Z = FMath::Lerp(A.Z, B.Z, FMath::SmoothStep(0.0, 1.0, Along)) + 1.9 * Loose * FMath::Sin(Along * 7.0 + Index * 2.1);
			Spot.Y += Loose * (1.6 + 1.1 * Index); // each lies over the one before it, so you can see which is which where they cross
			Line.Add(Spot);
		}
		TArray<FVector> Spots, Normals;
		TArray<FVector2D> Flat;
		TArray<int32> Corners;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const FVector Way = (Line[FMath::Min(Step + 1, Steps)] - Line[FMath::Max(Step - 1, 0)]).GetSafeNormal();
			const FVector Side = FVector::CrossProduct(Way, FVector::YAxisVector).GetSafeNormal(), Out = FVector::CrossProduct(Side, Way);
			for (int32 Corner = 0; Corner <= Sides; ++Corner)
			{
				const double Angle = UE_DOUBLE_TWO_PI * Corner / Sides;
				const FVector Normal = Side * FMath::Cos(Angle) + Out * FMath::Sin(Angle);
				Spots.Add(Line[Step] + Normal * Thick);
				Normals.Add(Normal);
				Flat.Add(FVector2D(static_cast<double>(Step) * 0.1, static_cast<double>(Corner) / Sides));
				if (Step < Steps && Corner < Sides)
				{
					const int32 This = Step * (Sides + 1) + Corner, Next = This + Sides + 1;
					Corners.Append({This, This + 1, Next, Next, This + 1, Next + 1});
				}
			}
		}
		Wires->CreateMeshSection_LinearColor(Index, Spots, Corners, Normals, Flat, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		if (UMaterialInterface* Coat = Coats[(Index + Now.Game.Seed) % 2]) { Wires->SetMaterial(Index, Coat); }
	}
}
