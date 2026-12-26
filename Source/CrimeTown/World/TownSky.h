#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownSky.generated.h"

class UDirectionalLightComponent;
class UMaterialInstanceDynamic;
class UMeshComponent;
class UPointLightComponent;
class UPostProcessComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class UVolumetricCloudComponent;

// Sun, moon, stars, clouds, streetlights and the lights inside shops and cells. Every player's machine makes its own and reads the time from ATownGameState,
// so nothing here is sent over the network. For testing, the console command "town.Hour 22.5" holds the sky at one time.
UCLASS()
class ATownSky : public AActor
{
	GENERATED_BODY()
public:
	ATownSky();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void LightUp(UMeshComponent* Art); // makes the mesh's windows, lamps and signs follow the time of day

private:
	void MoveSky(double Hour);
	void LightStreets(double Dark);
	void LightRooms();

	double Shown = -1.0;    // the time in the sky, which slides while the town's clock jumps an hour at a time
	double Drawn = -100.0;  // the time the sky was last drawn for
	float SinceStreets = 0.f;
	TArray<FVector> Lamps;
	TArray<FVector> Fixtures; // ceiling lights indoors
	UPROPERTY() TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Glows;
	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Pool; // only the closest lamps really give light
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> RoomPool;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyAtmosphereComponent> Air;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyLightComponent> Fill;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPostProcessComponent> Eyes;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Stars;
};
