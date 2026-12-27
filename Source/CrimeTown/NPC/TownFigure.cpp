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

void UTownFigure::Put(EPart Part, const FVector& Middle, const FVector& Size, const FLinearColor& Color, float Lean)
{
	if (Parts.Num() < PartCount) { Parts.SetNum(PartCount); }
	const bool bHidden = Size.IsNearlyZero();
	UStaticMeshComponent* Piece = Parts[Part];
	if (!Piece && bHidden) { return; }
	if (!Piece)
	{
		Piece = NewObject<UStaticMeshComponent>(GetOwner());
		Piece->SetupAttachment(this);
		Piece->SetStaticMesh(Part == Waist || Part == Neck ? Rod : Ball);
		Piece->SetMaterial(0, Paint);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		// Small parts aren't worth drawing from far away.
		if (Part >= LeftEye || Part == Nose) { Piece->SetCullDistance(2500.f); }
		else if (Part >= LeftHand && Part != Head && Part != Hair) { Piece->SetCullDistance(9000.f); }
		if (Part >= Nose || Part == Collar) { Piece->SetCastShadow(false); }
		Piece->RegisterComponent();
		Parts[Part] = Piece;
	}
	Piece->SetVisibility(!bHidden);
	if (bHidden) { return; }
	Rests[Part] = Middle;
	Leans[Part] = Lean;
	Piece->SetRelativeLocationAndRotation(Middle, FRotator(0.0, 0.0, Lean));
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
	const double Wide = (InLooks.bWoman ? 0.88 : 1.0) * Scale * (33.0 + 0.1 * Muscle + 0.05 * Fat); // across the chest
	const double Deep = Scale * (18.0 + 0.06 * Muscle + 0.13 * Fat);
	const double Middling = Scale * (24.0 + 0.04 * Muscle + 0.2 * Fat) * (InLooks.bWoman ? 0.93 : 1.0); // the waist
	const double Seat = Scale * ((InLooks.bWoman ? 32.5 : 29.0) + 0.16 * Fat);
	const double Leg = Scale * (13.2 + 0.035 * Muscle + 0.1 * Fat), Limb = Scale * (7.2 + 0.055 * Muscle + 0.045 * Fat) * (InLooks.bWoman ? 0.9 : 1.0);
	const auto At = [Floor, High](double Part) { return Floor + High * Part; };
	const auto Rise = [High](double From, double To) { return High * (To - From); };
	const auto Over = [](const FVector& Spot, int32 Side) { return FVector(Spot.X, Spot.Y * Side, Spot.Z); };
	const FLinearColor Sleeve = bSleeves ? Top : Skin, Leather = Tint(34, 28, 26);
	Hip = FVector(0.0, Seat * 0.25, At(0.5));
	Knee = FVector(0.5, Seat * 0.24, At(0.275));
	Shoulder = FVector(-0.5, Wide / 2.0 + Limb * 0.28, At(0.785));
	Elbow = FVector(-0.5, Shoulder.Y + Limb * 0.42, At(0.615));
	const FVector Wrist(1.5, Elbow.Y + 0.6, At(0.475));
	for (const int32 Side : {-1, 1})
	{
		const bool bLeft = Side < 0;
		Put(bLeft ? LeftThigh : RightThigh, Over((Hip + Knee) / 2.0, Side), FVector(Leg * 1.08, Leg, Rise(0.235, 0.555)), Bottom);
		Put(bLeft ? LeftShin : RightShin, Over(FVector(-0.4, Knee.Y, At(0.165)), Side), FVector(Leg * 0.84, Leg * 0.78, Rise(0.0, 0.33)), Bottom);
		Put(bLeft ? LeftShoe : RightShoe, Over(FVector(4.0 * Scale, Knee.Y + 0.6, Floor + 3.6 * Scale), Side), FVector(26.0, 9.6, 8.6) * Scale, Leather);
		Put(bLeft ? LeftShoulder : RightShoulder, Over(FVector(Shoulder.X, Shoulder.Y - Limb * 0.1, Shoulder.Z - Limb * 0.1), Side), FVector(Limb * 1.36, Limb * 1.3, Limb * 1.7), Top);
		Put(bLeft ? LeftUpper : RightUpper, Over((Shoulder + Elbow) / 2.0, Side), FVector(Limb * 1.16, Limb * 1.08, Rise(0.59, 0.83)), Top, Side * -5.f);
		Put(bLeft ? LeftFore : RightFore, Over((Elbow + Wrist) / 2.0, Side), FVector(Limb * 0.94, Limb * 0.9, Rise(0.45, 0.65)), Sleeve, Side * -2.f);
		Put(bLeft ? LeftHand : RightHand, Over(Wrist + FVector(0.8, 0.0, -5.4 * Scale), Side), FVector(8.2, 4.8, 15.5) * Scale, Skin);
	}
	Put(Hips, FVector(-0.6, 0.0, At(0.515)), FVector(Deep * 1.06, Seat, Rise(0.44, 0.6)), Bottom);
	Put(Waist, FVector(0.0, 0.0, At(0.61)), FVector(Deep * 0.84, Middling, Rise(0.545, 0.675)), Top);
	Put(Chest, FVector(0.0, 0.0, At(0.705)), FVector(Deep * 1.04, Wide * 1.04, Rise(0.555, 0.855)), Top);
	Put(Collar, FVector(-1.0, 0.0, At(0.8)), FVector(Deep * 0.72, Wide * 1.06, Rise(0.755, 0.855)), Top);
	Put(Belly, FVector(Deep * (0.0025 * Fat - 0.03), 0.0, At(0.6)), FVector(Deep * (0.82 + 0.004 * Fat), Middling * (0.98 + 0.0018 * Fat), Rise(0.49, 0.72)), Top);

	const double Skull = 23.0 * FMath::Sqrt(Scale), Middle = High / 2.0 - Skull / 2.0; // short people don't have small heads
	Put(Neck, FVector(-1.0, 0.0, At(0.855)), FVector(Scale * (9.6 + 0.03 * Muscle + 0.02 * Fat), Scale * (9.2 + 0.03 * Muscle + 0.02 * Fat), Rise(0.81, 0.9)), Skin);
	Put(Nose, FVector(1.0 + Skull * 0.42, 0.0, Middle - Skull * 0.05), FVector(Skull * 0.13, Skull * 0.1, Skull * 0.17), Skin);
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
	Put(Brim, FVector(1.0 + Skull * 0.5, 0.0, Middle + Skull * 0.24), bHat ? FVector(Skull * 0.52, Skull * 0.68, Skull * 0.08) : Bald, Hat);
}

void UTownFigure::Swing(EPart Part, const FVector& Joint, float Angle, const FVector& Bend, float Bent)
{
	if (!Parts.IsValidIndex(Part) || !Parts[Part]) { return; }
	FVector Spot = Rests[Part];
	if (Bent != 0.f) { Spot = Bend + FRotator(Bent, 0.0, 0.0).RotateVector(Spot - Bend); }
	Spot = Joint + FRotator(Angle, 0.0, 0.0).RotateVector(Spot - Joint);
	Parts[Part]->SetRelativeLocationAndRotation(Spot, FRotator(Angle + Bent, 0.0, Leans[Part]));
}

void UTownFigure::Walk(float Speed, float DeltaSeconds)
{
	const float Wanted = Speed < 10.f ? 0.f : FMath::Clamp(Speed / 9.f, 12.f, 38.f);
	if (Wanted == 0.f && Swung == 0.f) { return; }
	Swung = FMath::FInterpTo(Swung, Wanted, DeltaSeconds, 8.f);
	if (Wanted == 0.f && Swung < 0.5f) { Swung = 0.f; }
	Stride = FMath::Fmod(Stride + DeltaSeconds * (2.5f + Speed / 45.f), UE_TWO_PI);
	for (const int32 Side : {-1, 1})
	{
		const bool bLeft = Side < 0;
		const FVector Mirror(1.0, Side, 1.0);
		const float Phase = Stride + (bLeft ? 0.f : UE_PI), Angle = Swung * FMath::Sin(Phase), Reach = -Angle * 0.7f;
		const float Kick = -Swung * 1.3f * FMath::Max(0.f, FMath::Cos(Phase)); // the knee folds while the leg comes forward
		Swing(bLeft ? LeftThigh : RightThigh, Hip * Mirror, Angle);
		Swing(bLeft ? LeftShin : RightShin, Hip * Mirror, Angle, Knee * Mirror, Kick);
		Swing(bLeft ? LeftShoe : RightShoe, Hip * Mirror, Angle, Knee * Mirror, Kick);
		Swing(bLeft ? LeftShoulder : RightShoulder, Shoulder * Mirror, Reach);
		Swing(bLeft ? LeftUpper : RightUpper, Shoulder * Mirror, Reach);
		Swing(bLeft ? LeftFore : RightFore, Shoulder * Mirror, Reach, Elbow * Mirror, Swung * 0.7f);
		Swing(bLeft ? LeftHand : RightHand, Shoulder * Mirror, Reach, Elbow * Mirror, Swung * 0.7f);
	}
}
