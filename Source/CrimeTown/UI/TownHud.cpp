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

	const float Scale = 1.4f;
	float Y = 30.f;
	const auto Line = [&](const FString& Text, const FLinearColor& Color) { DrawText(Text, Color, 30.f, Y, nullptr, Scale); Y += 26.f; };
	Line(FString::Printf(TEXT("Day %d, %02d:00"), State->TownHour / 24 + 1, State->TownHour % 24), FLinearColor::White);
	Line(FString::Printf(TEXT("Carrying $%d   Safe $%d   Health %d"), Me->GetCarried(), Me->GetStashed(), Me->GetHealth()), FLinearColor::White);
	if (!State->News.IsEmpty()) { Line(TEXT("Word on the street: ") + State->News, FLinearColor(1.f, 0.8f, 0.3f)); }
	if (Me->IsJailed()) { Line(FString::Printf(TEXT("In jail for %d more hour(s)"), Me->GetJailHours()), FLinearColor(1.f, 0.4f, 0.4f)); }
	if (!Me->GetNotice().IsEmpty()) { Line(Me->GetNotice(), FLinearColor(0.5f, 1.f, 0.6f)); }

	FString Hint;
	if (const ATownNpc* Near = Me->FindNpc()) { Hint = TEXT("[E] Talk to ") + Near->GetPersonName() + TEXT("   [Left click] Punch"); }
	if (Me->FindLoot()) { Hint += TEXT("   [F] Grab the cash"); }
	if (!Hint.IsEmpty()) { DrawText(Hint, FLinearColor::White, 30.f, Canvas->SizeY - 60.f, nullptr, Scale); }
}
