#include "NPC/TownFigure.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TownPool.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

FTownLooks FTownLooks::Of(const Town::Npc& Person)
{
	const Town::Physique& From = Person.Looks;
	FTownLooks Out;
	Out.Height = static_cast<uint8>(FMath::Clamp(From.Height, 120, 230));
	Out.Muscle = static_cast<uint8>(FMath::Clamp(From.Muscle, 0, 100));
	Out.Fat = static_cast<uint8>(FMath::Clamp(From.Fat, 0, 100));
	Out.Skin = static_cast<uint8>(FMath::Max(0, From.Skin));
	Out.Hair = static_cast<uint8>(FMath::Max(0, From.Hair));
	Out.Cut = static_cast<uint8>(FMath::Max(0, From.Cut));
	Out.Shirt = static_cast<uint8>(FMath::Max(0, From.Shirt));
	Out.Job = static_cast<uint8>(Person.Job);
	Out.Mark = static_cast<int8>(From.Mark);
	Out.bWoman = Person.Woman;
	return Out;
}

bool FTownLooks::operator==(const FTownLooks& Other) const
{
	return Height == Other.Height && Muscle == Other.Muscle && Fat == Other.Fat && Skin == Other.Skin && Hair == Other.Hair && Cut == Other.Cut && Shirt == Other.Shirt && Job == Other.Job && Mark == Other.Mark && bWoman == Other.bWoman;
}

UTownFigure::UTownFigure()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RodShape(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BallShape(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Rod = RodShape.Object;
	Ball = BallShape.Object;
	Paint = Plain.Object;
	for (FVector& Rest : Rests) { Rest = FVector::ZeroVector; }
}

void UTownFigure::Put(EPart Part, const FVector& Middle, const FVector& Size, const FLinearColor& Color)
{
	if (Parts.Num() < PartCount) { Parts.SetNum(PartCount); }
	const bool bHidden = Size.IsNearlyZero();
	UStaticMeshComponent* Piece = Parts[Part];
	if (!Piece && bHidden) { return; }
	if (!Piece)
	{
		Piece = NewObject<UStaticMeshComponent>(GetOwner());
		Piece->SetupAttachment(this);
		Piece->SetStaticMesh(Part == LeftLeg || Part == RightLeg || Part == Chest || Part == LeftArm || Part == RightArm || Part == Neck ? Rod : Ball);
		Piece->SetMaterial(0, Paint);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		if (Part >= Neck && Part != Head) { Piece->SetCullDistance(Part >= LeftEye ? 2500.f : 9000.f); }
		if (Part != Chest && Part != LeftLeg && Part != RightLeg && Part != Head) { Piece->SetCastShadow(false); }
		Piece->RegisterComponent();
		Parts[Part] = Piece;
	}
	Piece->SetVisibility(!bHidden);
	if (bHidden) { return; }
	Rests[Part] = Middle;
	Lengths[Part] = static_cast<float>(Size.Z);
	Piece->SetRelativeLocationAndRotation(Middle, FRotator::ZeroRotator);
	Piece->SetRelativeScale3D(Size / 100.0); // the engine's shapes are a meter across
	UMaterialInstanceDynamic* Coat = Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0));
	if (!Coat) { Coat = Piece->CreateDynamicMaterialInstance(0); }
	if (Coat) { Coat->SetVectorParameterValue(TEXT("Color"), Color); }
}

void UTownFigure::Show(const FTownLooks& InLooks)
{
	const auto Tint = [](int32 Red, int32 Green, int32 Blue) { return FLinearColor(FColor(static_cast<uint8>(Red), static_cast<uint8>(Green), static_cast<uint8>(Blue))); };
	const FLinearColor Skins[] = {Tint(236, 196, 170), Tint(222, 176, 145), Tint(196, 145, 108), Tint(158, 108, 75), Tint(114, 75, 51), Tint(77, 51, 37)};
	const FLinearColor Hairs[] = {Tint(26, 22, 20), Tint(56, 38, 27), Tint(98, 66, 42), Tint(150, 68, 32), Tint(208, 172, 112), Tint(138, 138, 140), Tint(226, 226, 222)};
	const FLinearColor Shirts[] = {Tint(88, 110, 140), Tint(140, 48, 42), Tint(58, 92, 62), Tint(192, 152, 60), Tint(214, 208, 194), Tint(62, 64, 68), Tint(100, 60, 90), Tint(170, 92, 46), Tint(130, 168, 196), Tint(112, 110, 66), Tint(42, 62, 70), Tint(106, 78, 56)};
	const FLinearColor Pants[] = {Tint(52, 68, 96), Tint(36, 44, 62), Tint(150, 132, 98), Tint(38, 38, 42), Tint(84, 66, 48)};
	const auto In = [](const auto& List, int32 Index) { return List[Index % static_cast<int32>(UE_ARRAY_COUNT(List))]; };
	const FLinearColor Skin = In(Skins, InLooks.Skin), Mane = In(Hairs, InLooks.Hair);
	FLinearColor Top = In(Shirts, InLooks.Shirt), Bottom = In(Pants, InLooks.Shirt * 3 + InLooks.Height), Hat = FLinearColor::Black;
	bool bHat = false, bSleeves = InLooks.Shirt % 3 != 0;
	const auto Marked = [&InLooks](const char* Text) { return InLooks.Mark >= 0 && InLooks.Mark == Town::MarkCalled(Text); };
	if (Marked("a green flannel shirt")) { Top = Shirts[2]; bSleeves = true; }
	if (Marked("a very good suit")) { Top = Tint(34, 36, 44); Bottom = Tint(30, 32, 40); bSleeves = true; }
	if (Marked("a blaze orange cap")) { bHat = true; Hat = Tint(255, 98, 10); }
	switch (static_cast<Town::Role>(InLooks.Job))
	{
	case Town::Role::Clerk: Top = Tint(52, 138, 72); bSleeves = false; break;
	case Town::Role::Cop: Top = Tint(26, 44, 104); Bottom = Tint(22, 26, 42); Hat = Bottom; bHat = bSleeves = true; break;
	case Town::Role::Soldier: Top = Tint(92, 96, 66); Bottom = Tint(78, 80, 56); Hat = Bottom; bHat = bSleeves = true; break;
	case Town::Role::Gangster: Top = Tint(120, 22, 26); Bottom = Tint(28, 28, 32); bSleeves = true; break;
	case Town::Role::Inmate: Top = Bottom = Tint(232, 112, 24); bSleeves = false; break;
	case Town::Role::Guard: Top = Tint(96, 104, 112); Bottom = Tint(40, 44, 52); Hat = Bottom; bHat = bSleeves = true; break;
	default: break;
	}

	// Everything hangs from the height, with the feet at the bottom of the capsule.
	const double High = InLooks.Height, Floor = -High / 2.0, Scale = High / 177.0, Muscle = InLooks.Muscle, Fat = InLooks.Fat;
	const double Wide = (InLooks.bWoman ? 0.92 : 1.0) * Scale * (35.0 + 0.15 * Muscle + 0.07 * Fat);
	const double Deep = Scale * (17.0 + 0.05 * Muscle + 0.17 * Fat);
	const double Waist = Scale * (27.0 + 0.05 * Muscle + 0.2 * Fat) * (InLooks.bWoman ? 0.97 : 1.0);
	const double Leg = Scale * (11.5 + 0.04 * Muscle + 0.07 * Fat), Limb = Scale * (7.0 + 0.06 * Muscle + 0.03 * Fat);
	const auto At = [Floor, High](double Part) { return Floor + High * Part; };
	const auto Rise = [High](double From, double To) { return High * (To - From); };
	for (const int32 Side : {-1, 1})
	{
		Put(Side < 0 ? LeftLeg : RightLeg, FVector(0.0, Side * (Waist * 0.27), At(0.24)), FVector(Leg, Leg, Rise(0.0, 0.48)), Bottom);
		Put(Side < 0 ? LeftArm : RightArm, FVector(0.0, Side * (Wide / 2.0 + Limb * 0.32), At(0.625)), FVector(Limb, Limb, Rise(0.435, 0.815)), bSleeves ? Top : Skin);
	}
	Put(Hips, FVector(0.0, 0.0, At(0.485)), FVector(Deep * 1.02, Waist * (InLooks.bWoman ? 1.16 : 1.06), Rise(0.41, 0.56)), Bottom);
	Put(Chest, FVector(0.0, 0.0, At(0.645)), FVector(Deep, (Wide + Waist) / 2.0, Rise(0.5, 0.79)), Top);
	Put(Shoulders, FVector(0.0, 0.0, At(0.775)), FVector(Deep * 1.04, Wide * 1.08, Rise(0.71, 0.84)), Top);
	Put(Belly, FVector(Deep * 0.22, 0.0, At(0.585)), Fat >= 48.0 ? FVector(Deep * 1.12, Waist * 1.12, Rise(0.48, 0.7)) : FVector::ZeroVector, Top);

	const double Skull = 23.0 * FMath::Sqrt(Scale), Middle = High / 2.0 - Skull / 2.0; // short people don't have small heads
	Put(Neck, FVector(-1.0, 0.0, At(0.85)), FVector(Limb * 1.15, Limb * 1.15, Rise(0.8, 0.9)), Skin);
	Put(Head, FVector(1.0, 0.0, Middle), FVector(Skull * 0.86, Skull * (0.7 + 0.0012 * Fat), Skull), Skin);
	for (const int32 Side : {-1, 1}) { Put(Side < 0 ? LeftEye : RightEye, FVector(1.0 + Skull * 0.39, Side * Skull * 0.15, Middle + Skull * 0.05), FVector(Skull * 0.09, Skull * 0.1, Skull * 0.1), Tint(24, 22, 22)); }
	const FVector Bald = FVector::ZeroVector;
	FVector Size(Skull * 0.93, Skull * 0.82, Skull * 0.86), Shift(-2.6, 0.0, 2.6), Tail = Bald, Hang = Bald;
	const auto Falls = [&](double Width, double Length) { Tail = FVector(Skull * 0.42, Skull * Width, Length); Hang = FVector(-Skull * 0.36, 0.0, -Length * 0.42); };
	switch (InLooks.Cut) // the same order as the cuts in TownPool.cpp
	{
	case 1: Falls(0.86, 40.0); break;
	case 2: Size *= 1.16; break;
	case 3: if (InLooks.bWoman) { Falls(0.28, 30.0); } else { Size = FVector(Skull * 0.8, Skull * 0.78, Skull * 0.6); Shift = FVector(-4.2, 0.0, -0.6); } break;
	case 4: if (InLooks.bWoman) { Falls(0.24, 44.0); } else { Size *= 0.95; Shift = FVector(-1.5, 0.0, 1.6); } break;
	case 5: if (InLooks.bWoman) { Falls(0.92, 26.0); } else { Size *= 1.08; Shift.X = -1.8; } break;
	default: break;
	}
	Put(Hair, FVector(1.0, 0.0, Middle) + Shift, Size, Mane);
	Put(Locks, FVector(1.0, 0.0, Middle) + Hang, Tail, Mane);
	const bool bBeard = Marked("a full beard"), bLip = Marked("a mustache");
	Put(Face, FVector(1.0 + Skull * (bBeard ? 0.2 : 0.37), 0.0, Middle - Skull * (bBeard ? 0.3 : 0.17)), bBeard ? FVector(Skull * 0.56, Skull * 0.6, Skull * 0.44) : bLip ? FVector(Skull * 0.16, Skull * 0.36, Skull * 0.1) : Bald, Mane);
	Put(Cap, FVector(1.6, 0.0, Middle + Skull * 0.29), bHat ? FVector(Skull * 1.08, Skull * 0.92, Skull * 0.5) : Bald, Hat);
}

// Arms and legs hang from their top end.
void UTownFigure::Swing(EPart Part, float Angle)
{
	if (!Parts.IsValidIndex(Part) || !Parts[Part]) { return; }
	const FRotator Turn(Angle, 0.0, 0.0);
	const FVector Half(0.0, 0.0, Lengths[Part] / 2.f);
	Parts[Part]->SetRelativeLocationAndRotation(Rests[Part] + Half - Turn.RotateVector(Half), Turn);
}

void UTownFigure::Walk(float Speed, float DeltaSeconds)
{
	const float Wanted = Speed < 10.f ? 0.f : FMath::Clamp(Speed / 9.f, 12.f, 42.f);
	if (Wanted == 0.f && Swung == 0.f) { return; }
	Swung = FMath::FInterpTo(Swung, Wanted, DeltaSeconds, 8.f);
	if (Wanted == 0.f && Swung < 0.5f) { Swung = 0.f; }
	Stride = FMath::Fmod(Stride + DeltaSeconds * (2.5f + Speed / 45.f), UE_TWO_PI);
	const float Angle = Swung * FMath::Sin(Stride);
	Swing(LeftLeg, Angle); Swing(RightLeg, -Angle);
	Swing(LeftArm, -Angle * 0.8f); Swing(RightArm, Angle * 0.8f);
}
