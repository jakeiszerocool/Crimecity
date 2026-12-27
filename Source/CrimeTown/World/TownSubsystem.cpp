#include "World/TownSubsystem.h"
#include "Core/StarterTown.h"
#include "CrimeTown.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace { FString TownFile() { return FPaths::ProjectSavedDir() / TEXT("Town/town.txt"); } }

void UTownSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *TownFile()))
	{
		if (Sim.Load(FromUnreal(Text))) { Town::AddTownsfolk(Sim); return; } // people who weren't in the game yet when this town was saved
		UE_LOG(LogCrimeTown, Warning, TEXT("The saved town could not be read. Keeping a copy as town.broken.txt and starting fresh."));
		IFileManager::Get().Copy(*(FPaths::ProjectSavedDir() / TEXT("Town/town.broken.txt")), *TownFile());
	}
	Sim = Town::Sim(static_cast<unsigned>(FDateTime::Now().GetTicks() & 0x7FFFFFFF));
	Town::BuildStarterTown(Sim);
}

int32 UTownSubsystem::FindOrAddPlayer(const FString& Name)
{
	const std::string Wanted = FromUnreal(Name);
	for (const Town::Player& Human : Sim.Players()) { if (Human.Name == Wanted) { return Human.Id; } }
	return Sim.AddPlayer(Wanted);
}

void UTownSubsystem::SaveTown() const
{
	// Write to a second file first, so a crash mid-save cannot ruin the town.
	const FString Fresh = TownFile() + TEXT(".new");
	if (FFileHelper::SaveStringToFile(ToUnreal(Sim.Save()), *Fresh, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		IFileManager::Get().Move(*TownFile(), *Fresh, true);
	}
}
