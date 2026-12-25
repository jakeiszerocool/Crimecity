#include "UI/TownHud.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "NPC/TownNpc.h"
#include "Player/TownPlayer.h"
#include "World/TownGameState.h"
#include "World/TownProps.h"

void ATownHud::DrawHUD()
{
	Super::DrawHUD();
	const ATownPlayer* Me = Cast<ATownPlayer>(GetOwningPawn());
	const ATownGameState* State = GetWorld()->GetGameState<ATownGameState>();
	if (!Me || !State || !Canvas) { return; }

	const float Scale = 1.2f;
	float Y = 30.f;
	const auto Line = [&](const FString& Text, const FLinearColor& Color) { DrawText(Text, Color, 30.f, Y, nullptr, Scale); Y += 22.f; };
	const auto Lines = [&](const FString& Text, const FLinearColor& Color)
	{
		TArray<FString> Parts;
		Text.ParseIntoArrayLines(Parts);
		for (const FString& Part : Parts) { Line(Part, Color); }
	};
	Line(FString::Printf(TEXT("Day %d, %02d:00"), State->TownHour / 24 + 1, State->TownHour % 24), FLinearColor::White);
	Line(FString::Printf(TEXT("Carrying $%d   Bank $%d   Health %d of %d"), Me->GetCarried(), Me->GetStashed(), Me->GetHealth(), Me->GetMaxHealth()), FLinearColor::White);
	Lines(Me->GetStatus(), FLinearColor(0.8f, 0.85f, 0.9f));
	if (!State->News.IsEmpty()) { Line(TEXT("Word on the street: ") + State->News, FLinearColor(1.f, 0.8f, 0.3f)); }
	if (Me->IsAsleep()) { Line(TEXT("Asleep..."), FLinearColor(0.6f, 0.7f, 1.f)); }
	Y += 10.f;
	Lines(Me->GetNotice(), FLinearColor(0.5f, 1.f, 0.6f));

	// The number keys, eight choices at a time.
	const TArray<FString>& Menu = Me->GetMenu();
	const int32 First = Me->GetMenuPage() * 8 < Menu.Num() ? Me->GetMenuPage() * 8 : 0;
	const int32 Last = FMath::Min(First + 8, Menu.Num());
	const float Left = FMath::Max(30.f, static_cast<float>(Canvas->SizeX) - 560.f);
	float Down = static_cast<float>(Canvas->SizeY) - 90.f - 24.f * static_cast<float>(Last - First + (Menu.Num() > 8 ? 1 : 0));
	for (int32 Index = First; Index < Last; ++Index)
	{
		DrawText(FString::Printf(TEXT("[%d] %s"), Index - First + 1, *Menu[Index]), FLinearColor::White, Left, Down, nullptr, Scale);
		Down += 24.f;
	}
	if (Menu.Num() > 8) { DrawText(TEXT("[9] More"), FLinearColor(0.7f, 0.7f, 0.7f), Left, Down, nullptr, Scale); }

	// Names over the places that matter, so you can find work, a bed and the courthouse.
	const auto Mark = [&](const FString& Name, float X, float PlaceY)
	{
		const FVector Where(X, PlaceY, 900.0);
		const double Distance = FVector::Dist2D(Where, Me->GetActorLocation());
		if (Distance < 1500.0 || Distance > 60000.0) { return; }
		const FVector OnScreen = Project(Where);
		if (OnScreen.Z > 0.0) { DrawText(FString::Printf(TEXT("%s, %d m"), *Name, static_cast<int32>(Distance / 100.0)), FLinearColor(1.f, 1.f, 1.f, 0.6f), static_cast<float>(OnScreen.X), static_cast<float>(OnScreen.Y)); }
	};
	if (!Me->IsJailed())
	{
		for (const Town::Workplace& Work : Town::Workplaces()) { Mark(FString(UTF8_TO_TCHAR(Work.Name)), Work.X, Work.Y); }
		for (const Town::Spot& Known : Town::Spots()) { if (Known.What == Town::Spot::Kind::Bed) { Mark(FString(UTF8_TO_TCHAR(Known.Name)), Known.X, Known.Y); } }
	}

	FString Hint = TEXT("[Shift] Run");
	if (const ATownNpc* Near = Me->FindNpc()) { Hint = TEXT("[E] Talk to ") + Near->GetPersonName() + TEXT("   [Left click] Punch"); }
	if (Me->FindLoot()) { Hint += TEXT("   [F] Grab the cash"); }
	DrawText(Hint, FLinearColor::White, 30.f, Canvas->SizeY - 60.f, nullptr, Scale);
}
