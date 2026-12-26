// Talk to the townspeople in a terminal, without Unreal and without an AI. Try: talk "Joy Okafor"
// talk --people 12 makes up the people of twelve houses and says who they are. talk --people 12 500 starts from house 500.
#include "StarterTown.h"
#include "TownTalk.h"
#include <cstdio>
#include <cstdlib>
#include <iostream>

namespace
{
using namespace Town;

void Introduce(Sim& World, PersonId Id, PersonId Me)
{
	const Npc& Person = *World.FindNpc(Id);
	std::string Traits, Ties;
	for (int Has : Person.Quirks) { Traits += (Traits.empty() ? "" : ", ") + std::string(FactsOf(static_cast<Quirk>(Has)).Name); }
	for (const auto& Tie : Person.Ties) { Ties += (Ties.empty() ? "" : ", ") + World.NameOf(Tie.first) + " (" + Tie.second + ")"; }
	std::printf("%s, %d. %s.\n", Person.Name.c_str(), Person.Age, Person.Job == Role::Civilian ? TradeText(Person).c_str() : ToText(Person.Job));
	std::printf("  Looks:  %s. %d cm.\n", LooksText(Person).c_str(), Person.Looks.Height);
	std::printf("  Traits: %s\n  Likes:  %s. Can't stand %s.\n  Hopes to %s.%s%s\n", Traits.c_str(), Person.Likes.c_str(), Person.Dislikes.c_str(), Person.Goal.c_str(),
		Person.Wants.Kind ? " Wants " : "", Person.Wants.Kind ? (WishText(Person) + ".").c_str() : "");
	std::printf("  %s\n  Secret: %s\n", Person.Backstory.c_str(), Person.Secret.c_str());
	if (!Ties.empty()) { std::printf("  Knows:  %s\n", Ties.c_str()); }
	TalkState State;
	std::printf("  \"%s\"", OpenTalk(World, Id, Me, State).c_str());
	for (const char* Line : {"How are you?", "What do you do for a living?", "What do you want out of life?"}) { std::printf(" \"%s\"", HearLine(World, Id, Me, State, Line).Say.c_str()); }
	std::printf("\n\n");
}
}

int main(int Count, char** Words)
{
	Sim World(7);
	BuildStarterTown(World);
	const PersonId Me = World.AddPlayer("Player One");
	if (Count > 1 && std::string(Words[1]) == "--people")
	{
		const int Houses = Count > 2 ? std::atoi(Words[2]) : 8, From = Count > 3 ? std::atoi(Words[3]) : 1;
		for (int House = From; House < From + Houses; ++House) { for (PersonId Id : World.MeetHousehold(House)) { Introduce(World, Id, Me); } }
		return 0;
	}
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
