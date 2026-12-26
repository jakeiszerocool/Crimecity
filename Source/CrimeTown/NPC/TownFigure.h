#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Core/TownTypes.h"
#include "TownFigure.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

// How somebody looks, small enough to send to every player.
USTRUCT()
struct FTownLooks
{
	GENERATED_BODY()

	UPROPERTY() uint8 Height = 172; // centimeters
	UPROPERTY() uint8 Muscle = 40;  // 0..100
	UPROPERTY() uint8 Fat = 35;     // 0..100
	UPROPERTY() uint8 Skin = 1;
	UPROPERTY() uint8 Hair = 1;
	UPROPERTY() uint8 Cut = 0;
	UPROPERTY() uint8 Shirt = 0;
	UPROPERTY() uint8 Job = 0;      // a Town::Role, for the uniform
	UPROPERTY() int8 Mark = -1;
	UPROPERTY() bool bWoman = false;

	static FTownLooks Of(const Town::Npc& Person);
	bool operator==(const FTownLooks& Other) const;
	bool operator!=(const FTownLooks& Other) const { return !(*this == Other); }
};

// A person put together from simple shapes, sized and dressed to match. It stands in until there are real character models.
UCLASS()
class UTownFigure : public USceneComponent
{
	GENERATED_BODY()

public:
	UTownFigure();
	void Show(const FTownLooks& InLooks); // builds the body, or changes it
	bool IsBuilt() const { return Parts.Num() > 0; }
	void Walk(float Speed, float DeltaSeconds); // swings the arms and legs

private:
	enum EPart { LeftLeg, RightLeg, Hips, Chest, Shoulders, Belly, LeftArm, RightArm, Neck, Head, Hair, Locks, Face, Cap, LeftEye, RightEye, PartCount };
	void Put(EPart Part, const FVector& Middle, const FVector& Size, const FLinearColor& Color); // Size in centimeters; zero hides it
	void Swing(EPart Part, float Angle);

	UPROPERTY() TObjectPtr<UStaticMesh> Rod;
	UPROPERTY() TObjectPtr<UStaticMesh> Ball;
	UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	FVector Rests[PartCount]; // where each part is when standing still
	float Lengths[PartCount] = {};
	float Stride = 0.f;
	float Swung = 0.f;
};
