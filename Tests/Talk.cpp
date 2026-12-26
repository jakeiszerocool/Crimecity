// Talk to the townspeople in a terminal, without Unreal and without an AI. Try: talk "Joy Okafor"
#include "StarterTown.h"
#include "TownTalk.h"
#include <cstdio>
#include <iostream>

int main(int Count, char** Words)
{
	using namespace Town;
	Sim World(7);
	BuildStarterTown(World);
	const PersonId Me = World.AddPlayer("Player One");
	PersonId Who = World.Npcs().front().Id;
	for (const Npc& Person : World.Npcs()) { if (Count > 1 && Person.Name == Words[1]) { Who = Person.Id; } }
	// Something to gossip about.
	World.Commit(Deed::Robbery, World.Npcs()[8].Id, World.Npcs()[0].Id, Place::City, {World.Npcs()[5].Id});
	for (int Hour = 0; Hour < 30; ++Hour) { World.AdvanceHour(); }

	TalkState State;
	const std::string Name = World.NameOf(Who);
	std::printf("%s: %s\n", Name.c_str(), OpenTalk(World, Who, Me, State).c_str());
	std::string Line;
	while (true)
	{
		std::printf("   (%s)", MoodText(World, Who, Me).c_str());
		for (const std::string& Idea : SuggestLines(World, Who, Me, State)) { std::printf("  [%s]", Idea.c_str()); }
		std::printf("\n> ");
		if (!std::getline(std::cin, Line) || Line.empty()) { break; }
		const TalkResult Answer = HearLine(World, Who, Me, State, TrimForPrompt(Line));
		ApplyTone(World, Who, Me, Answer.PlayerTone, {});
		if (Answer.PlayerTone == "neutral" || Answer.PlayerTone == "kind") { World.HadTalk(Me, Who); }
		std::printf("%s\n%s: %s\n", Line.c_str(), Name.c_str(), Answer.Say.c_str());
	}
	return 0;
}
