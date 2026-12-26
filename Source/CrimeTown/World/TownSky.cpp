#include "World/TownSky.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "CrimeTown.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/TownGameMode.h"
#include "World/TownGameState.h"
#include "World/TownProps.h"

namespace
{
TAutoConsoleVariable<float> CVarHour(TEXT("town.Hour"), -1.f, TEXT("Holds the sky at this hour (0 to 24). Below 0 it follows the town's clock."));
TAutoConsoleVariable<float> CVarSkyStep(TEXT("town.SkyStep"), 0.f, TEXT("Hours between moves of the sun. 0 moves it every frame. Try 0.05 if moving shadows cost too much."));
TAutoConsoleVariable<int32> CVarClouds(TEXT("town.Clouds"), 1, TEXT("0 turns the clouds off."));

constexpr double Latitude = 45.14;     // Antigo
constexpr double SummerTilt = 21.0;    // how far north the sun stands in early June and late July
constexpr double MoonTilt = -5.0;
constexpr double SolarNoon = 13.0;     // daylight saving time
constexpr int32 PoolSize = 36;
constexpr double LampReach = 16000.0;
constexpr int32 RoomPoolSize = 12;
constexpr double RoomReach = 4500.0; // far enough to see into the shop across the street

// The places closest to an eye, nearest first: how far (squared), and which one.
TArray<TPair<double, int32>> ClosestTo(const TArray<FVector>& Places, const FVector& Eye, double Reach)
{
	TArray<TPair<double, int32>> Near;
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		const double Far = FVector::DistSquared2D(Places[Index], Eye);
		if (Far < Reach * Reach) { Near.Add({Far, Index}); }
	}
	Near.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	return Near;
}

// Where something in the sky stands, as a direction from the ground. X is east and Y is south.
FVector InSky(double Hour, double Tilt)
{
	const double Turn = FMath::DegreesToRadians((Hour - SolarNoon) * 15.0);
	const double Lat = FMath::DegreesToRadians(Latitude), Dec = FMath::DegreesToRadians(Tilt);
	const double East = -FMath::Cos(Dec) * FMath::Sin(Turn);
	const double North = FMath::Cos(Lat) * FMath::Sin(Dec) - FMath::Sin(Lat) * FMath::Cos(Dec) * FMath::Cos(Turn);
	const double Up = FMath::Sin(Lat) * FMath::Sin(Dec) + FMath::Cos(Lat) * FMath::Cos(Dec) * FMath::Cos(Turn);
	return FVector(East, -North, Up);
}
}

ATownSky::ATownSky()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(8.f);
	Sun->bAtmosphereSunLight = true;
	Sun->AtmosphereSunLightIndex = 0;

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(RootComponent);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetLightColor(FLinearColor(0.72f, 0.82f, 1.f));
	Moon->SetIntensity(0.f);
	Moon->bAtmosphereSunLight = true;
	Moon->AtmosphereSunLightIndex = 1;
	Moon->SetVisibility(false);

	Air = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Air"));
	Air->SetupAttachment(RootComponent);
	Fill = CreateDefaultSubobject<USkyLightComponent>(TEXT("Fill"));
	Fill->SetupAttachment(RootComponent);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->bRealTimeCapture = true;
	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds")); // comes with Unreal's own cloud material
	Clouds->SetupAttachment(RootComponent);

	// Eyes get used to the dark, but not so much that midnight looks like noon.
	Eyes = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Eyes"));
	Eyes->SetupAttachment(RootComponent);
	Eyes->bUnbound = true;
	Eyes->Settings.bOverride_AutoExposureMinBrightness = true;
	Eyes->Settings.AutoExposureMinBrightness = -2.5f;
	Eyes->Settings.bOverride_ColorSaturation = true;

	Stars = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stars"));
	Stars->SetupAttachment(RootComponent);
	Stars->SetMobility(EComponentMobility::Movable);
	Stars->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Stars->SetCastShadow(false);
	Stars->SetRelativeScale3D(FVector(40.0));
	Stars->SetVisibility(false);

	for (int32 Index = 0; Index < PoolSize; ++Index)
	{
		USpotLightComponent* Light = CreateDefaultSubobject<USpotLightComponent>(*FString::Printf(TEXT("Street%d"), Index));
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(0.f);
		Light->SetLightColor(FLinearColor(1.f, 0.80f, 0.52f));
		Light->SetInnerConeAngle(35.f);
		Light->SetOuterConeAngle(72.f);
		Light->SetAttenuationRadius(2800.f);
		Light->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		Light->SetCastShadows(false);
		Light->SetVisibility(false);
		Pool.Add(Light);
	}
	for (int32 Index = 0; Index < RoomPoolSize; ++Index)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Room%d"), Index));
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetIntensity(0.f);
		Light->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
		Light->SetAttenuationRadius(1000.f);
		Light->SetSourceRadius(12.f);
		Light->SetVisibility(false); // these do cast shadows, or they would shine through the walls into the shop next door
		RoomPool.Add(Light);
	}
}

void ATownSky::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Mesh = FindKitMesh(TEXT("SM_Stars")))
	{
		Stars->SetStaticMesh(Mesh);
		LightUp(Stars);
	}
	if (!Clouds->Material) { UE_LOG(LogCrimeTown, Warning, TEXT("Unreal's own cloud material is missing, so the sky has no clouds.")); }

	// Where the bulb is on each kind of lamp, as seen from the bottom of its pole.
	const TPair<const TCHAR*, FVector> Kinds[] = {
		{TEXT("SM_PowerPoleLight"), FVector(202.0, 0.0, 775.0)},
		{TEXT("SM_HighwayLight"), FVector(260.0, 0.0, 955.0)},
		{TEXT("SM_LotLight"), FVector(0.0, 0.0, 880.0)},
		{TEXT("SM_BellLamp"), FVector(0.0, -140.0, 640.0)},
	};
	for (const TPair<const TCHAR*, FVector>& Kind : Kinds)
	{
		for (const FTransform& Pole : KitSpots(Kind.Key)) { Lamps.Add(Pole.TransformPosition(Kind.Value)); }
	}
	for (const FTransform& Tube : KitSpots(TEXT("SM_ShopTube"))) { Fixtures.Add(Tube.TransformPosition(FVector(0.0, 0.0, -25.0))); }
	for (const FTransform& Pendant : KitSpots(TEXT("SM_ShopPendant"))) { Fixtures.Add(Pendant.TransformPosition(FVector(0.0, 0.0, -95.0))); }
}

void ATownSky::LightUp(UMeshComponent* Art)
{
	for (int32 Slot = 0; Slot < Art->GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* Plain = Art->GetMaterial(Slot);
		if (!Plain) { continue; }
		const FString Name = Plain->GetName();
		if (!Name.StartsWith(TEXT("M_Night")) && !Name.StartsWith(TEXT("M_Neon")) && Name != TEXT("M_LampGlow") && Name != TEXT("M_Tube")) { continue; }
		TObjectPtr<UMaterialInstanceDynamic>& Glow = Glows.FindOrAdd(Plain->GetFName());
		if (!Glow)
		{
			Glow = UMaterialInstanceDynamic::Create(Plain, this);
			float Found = 0.f;
			if (!Glow->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("EmissiveStrength")), Found))
			{
				UE_LOG(LogCrimeTown, Warning, TEXT("%s has no brightness setting, so it won't change at night."), *Name);
			}
		}
		Art->SetMaterial(Slot, Glow);
	}
	Drawn = -100.0;
}

void ATownSky::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Held = CVarHour.GetValueOnGameThread();
	if (Held >= 0.f) { Shown = Held; }
	else
	{
		const ATownGameState* State = GetWorld()->GetGameState<ATownGameState>();
		if (!State) { return; }
		// The town's clock ticks once an hour. Slide through that hour, and hurry when hours fly by.
		const double Now = State->TownHour, Behind = Now - Shown;
		if (Shown < 0.0 || Behind > 8.0 || Behind < -1.5) { Shown = Now; }
		else { Shown = FMath::Min(Shown + DeltaSeconds * FMath::Max(1.0 / GetDefault<ATownGameMode>()->SecondsPerHour, Behind), Now + 1.0); }
	}
	const double Hour = FMath::Fmod(Shown, 24.0);
	if (FMath::Abs(Hour - Drawn) > CVarSkyStep.GetValueOnGameThread()) { MoveSky(Hour); }
	if (Clouds->IsVisible() != (CVarClouds.GetValueOnGameThread() != 0)) { Clouds->SetVisibility(CVarClouds.GetValueOnGameThread() != 0); }

	SinceStreets += DeltaSeconds;
	if (SinceStreets > 0.2f)
	{
		SinceStreets = 0.f;
		LightStreets(FMath::SmoothStep(-0.06, 0.03, -InSky(Hour, SummerTilt).Z)); // on from shortly before sunset
		LightRooms();
	}
	if (Stars->IsVisible())
	{
		const APlayerController* Player = GetWorld()->GetFirstPlayerController();
		if (Player && Player->PlayerCameraManager) { Stars->SetWorldLocation(Player->PlayerCameraManager->GetCameraLocation()); }
	}
}

void ATownSky::MoveSky(double Hour)
{
	Drawn = Hour;
	const FVector ToSun = InSky(Hour, SummerTilt), ToMoon = InSky(Hour + 12.0, MoonTilt); // full moon: up all night, opposite the sun
	const bool bNight = ToSun.Z < -0.105; // 6 degrees down, when the last sunlight is gone from the sky
	Sun->SetWorldRotation((-ToSun).Rotation());
	Moon->SetWorldRotation((-ToMoon).Rotation());
	Moon->SetIntensity(static_cast<float>(0.15 * FMath::SmoothStep(0.105, 0.2, -ToSun.Z)));
	const double Late = FMath::SmoothStep(0.105, 0.2, -ToSun.Z);
	// Between sunset and moonlight the sky alone lights the town, and Unreal's gives too little: dusk came out darker than midnight.
	// Under the moon some of it stays, so that shadows aren't pitch black.
	Fill->SetIntensity(static_cast<float>(1.0 + FMath::SmoothStep(0.0, 0.06, -ToSun.Z) * (4.0 - 3.0 * Late)));
	// Eyes that got used to moonlight all the way would make it look like day. They also see less color in it.
	Eyes->Settings.AutoExposureMinBrightness = static_cast<float>(FMath::Lerp(-2.5, -1.4, Late));
	const double Color = FMath::Lerp(1.0, 0.75, Late);
	Eyes->Settings.ColorSaturation = FVector4(Color, Color, Color, 1.0);
	if (Sun->IsVisible() == bNight) { Sun->SetVisibility(!bNight); }     // one of the two at a time, because each draws every shadow in town
	if (Moon->IsVisible() != bNight) { Moon->SetVisibility(bNight); }
	if (Stars->IsVisible() != bNight) { Stars->SetVisibility(bNight); }
	const double North = FMath::DegreesToRadians(Latitude);
	Stars->SetWorldRotation(FQuat(FVector(0.0, -FMath::Cos(North), FMath::Sin(North)), FMath::DegreesToRadians(Hour * 15.0)));

	const double Dark = FMath::SmoothStep(-0.12, 0.06, -ToSun.Z);
	const double Awake = Hour > 12.0 ? 1.0 - FMath::SmoothStep(22.0, 24.0, Hour) : FMath::SmoothStep(4.8, 5.6, Hour); // people go to bed, and get up again
	for (const TPair<FName, TObjectPtr<UMaterialInstanceDynamic>>& Glow : Glows)
	{
		const FString Name = Glow.Key.ToString();
		double Strength;
		if (Name == TEXT("M_NightEarly")) { Strength = 0.55 * Dark * Awake; }
		else if (Name == TEXT("M_NightLate")) { Strength = 0.45 * Dark; }
		else if (Name == TEXT("M_NightLamp")) { Strength = 3.0 * Dark; }
		else if (Name == TEXT("M_NightStar")) { Strength = 1.2 * FMath::SmoothStep(0.105, 0.25, -ToSun.Z); }
		else { Strength = FMath::Lerp(3.0, 1.2, Dark); } // signs and lamps that burn day and night would blind you at night
		if (Name.StartsWith(TEXT("M_Night"))) { Strength *= 100.0; } // build_kit.py saves their color at a hundredth, so they're dark until now
		Glow.Value->SetScalarParameterValue(TEXT("EmissiveStrength"), static_cast<float>(Strength));
	}
}

void ATownSky::LightStreets(double Dark)
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	TArray<TPair<double, int32>> Near;
	if (Dark > 0.0 && Player && Player->PlayerCameraManager)
	{
		Near = ClosestTo(Lamps, Player->PlayerCameraManager->GetCameraLocation(), LampReach);
	}
	// Lamps fade out towards the first one that has no light left for it, so none pops on or off.
	const double Edge = Near.Num() > PoolSize ? Near[PoolSize].Key : LampReach * LampReach;
	for (int32 Index = 0; Index < Pool.Num(); ++Index)
	{
		const bool bLit = Near.IsValidIndex(Index);
		if (bLit)
		{
			Pool[Index]->SetWorldLocation(Lamps[Near[Index].Value]);
			Pool[Index]->SetIntensity(static_cast<float>(30.0 * Dark * FMath::Clamp(3.0 * (1.0 - Near[Index].Key / Edge), 0.0, 1.0)));
		}
		if (Pool[Index]->IsVisible() != bLit) { Pool[Index]->SetVisibility(bLit); }
	}
}

void ATownSky::LightRooms()
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !Player->PlayerCameraManager) { return; }
	const TArray<TPair<double, int32>> Near = ClosestTo(Fixtures, Player->PlayerCameraManager->GetCameraLocation(), RoomReach);
	const double Edge = Near.Num() > RoomPoolSize ? Near[RoomPoolSize].Key : RoomReach * RoomReach;
	// A light that is still wanted stays with the fixture it has, so its shadows don't have to be drawn again.
	TArray<int32> Free;
	TMap<int32, double> Wanted;
	for (int32 Index = 0; Index < FMath::Min(Near.Num(), RoomPoolSize); ++Index) { Wanted.Add(Near[Index].Value, Near[Index].Key); }
	// The sun here is 8 lux. Lamps much brighter than that would turn shop windows white from outside, more so at night.
	const double Lumens = FMath::Lerp(700.0, 250.0, FMath::SmoothStep(-0.12, 0.06, -InSky(FMath::Fmod(Shown, 24.0), SummerTilt).Z));
	const auto Shine = [&](UPointLightComponent* Light, double Far) { Light->SetIntensity(static_cast<float>(Lumens * FMath::Clamp(4.0 * (1.0 - Far / Edge), 0.0, 1.0))); };
	for (int32 Index = 0; Index < RoomPool.Num(); ++Index)
	{
		UPointLightComponent* Light = RoomPool[Index];
		bool bKept = false;
		if (Light->IsVisible())
		{
			for (auto It = Wanted.CreateIterator(); It; ++It)
			{
				if (!Fixtures[It->Key].Equals(Light->GetComponentLocation(), 1.0)) { continue; }
				Shine(Light, It->Value);
				It.RemoveCurrent();
				bKept = true;
				break;
			}
		}
		if (!bKept) { Free.Add(Index); }
	}
	for (const TPair<int32, double>& Next : Wanted)
	{
		UPointLightComponent* Light = RoomPool[Free.Pop()];
		Light->SetWorldLocation(Fixtures[Next.Key]);
		Shine(Light, Next.Value);
		Light->SetVisibility(true);
	}
	for (const int32 Index : Free) { if (RoomPool[Index]->IsVisible()) { RoomPool[Index]->SetVisibility(false); } }
}
