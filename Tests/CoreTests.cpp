// Tests for the NPC brain. No Unreal needed: see README.
#include "StarterTown.h"
#include "TownTalk.h"
#include <cstdio>

using namespace Town;
static int Failures = 0;
#define CHECK(Test) do { if (!(Test)) { ++Failures; std::printf("FAIL line %d: %s\n", __LINE__, #Test); } } while (0)

static PersonId Id(const Sim& World, const std::string& Name)
{
	for (const Npc& Person : World.Npcs()) { if (Person.Name == Name) { return Person.Id; } }
	return Nobody;
}
static bool Knows(const Sim& World, PersonId Who, int Event)
{
	for (const Memory& Known : World.FindNpc(Who)->Memories) { if (Known.EventId == Event) { return true; } }
	return false;
}
struct Setup
{
	Sim World{7};
	PersonId Jake, Marcus, Dee, Ruiz, Tomas, Joy, Walt, Sal;
	Setup()
	{
		BuildStarterTown(World);
		Jake = World.AddPlayer("Player One");
		Marcus = Id(World, "Marcus Bell"); Dee = Id(World, "Dee Bell"); Ruiz = Id(World, "Officer Ruiz");
		Tomas = Id(World, "Tomas Vega"); Joy = Id(World, "Joy Okafor"); Walt = Id(World, "Walt Emmerich"); Sal = Id(World, "Sal Greco");
	}
};

int main()
{
	{ // The design's success test: hurting one person changes how the others treat you.
		Setup T;
		CHECK(T.World.Npcs().size() == 10);
		CHECK(T.World.ReactTo(T.Dee, T.Jake) == Reaction::Normal);
		T.World.Commit(Deed::Hurt, T.Jake, T.Marcus, Place::City, {T.Dee, T.Tomas});
		CHECK(T.World.ReactTo(T.Marcus, T.Jake) == Reaction::Flee);
		CHECK(T.World.ReactTo(T.Dee, T.Jake) == Reaction::Fight);   // brave sister
		CHECK(T.World.ReactTo(T.Tomas, T.Jake) != Reaction::Normal); // timid bystander
		CHECK(T.World.ReactTo(T.Walt, T.Jake) == Reaction::Normal);  // was not there
		CHECK(T.World.OpinionOf(T.Dee, T.Jake).Trust < T.World.OpinionOf(T.Tomas, T.Jake).Trust);
	}
	{ // News needs someone to carry it between maps, and wears out as it goes.
		Setup T;
		const int Event = T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {T.Tomas});
		CHECK(!T.World.Gossip(T.Tomas, T.Joy)); // different maps
		CHECK(!Knows(T.World, T.Joy, Event));
		T.World.Travel(T.Tomas, Place::Motel);
		CHECK(T.World.Gossip(T.Tomas, T.Joy));
		CHECK(Knows(T.World, T.Joy, Event));
		CHECK(!T.World.Gossip(T.Tomas, T.Joy)); // nothing new to say
		CHECK(T.World.Gossip(T.Joy, T.Walt));
		CHECK(T.World.FindNpc(T.Walt)->Memories.back().Certainty < T.World.FindNpc(T.Joy)->Memories.back().Certainty);
		CHECK(T.World.OpinionOf(T.Joy, T.Jake).Trust < 0.f);
	}
	{ // The game master's secrets never reach an NPC's prompt.
		Setup T;
		T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {});
		CHECK(T.World.Truth().size() == 1);
		CHECK(BuildNpcPrompt(T.World, T.Marcus, T.Jake).find("robbed you") != std::string::npos);
		CHECK(BuildNpcPrompt(T.World, T.Walt, T.Jake).find("robbed") == std::string::npos);
		CHECK(BuildNpcPrompt(T.World, T.Ruiz, T.Jake).find("robbed") == std::string::npos);
	}
	{ // Cops only chase when they have a solid lead, and an arrest settles it.
		Setup T;
		T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {});
		CHECK(T.World.ReactTo(T.Ruiz, T.Jake) == Reaction::Normal);
		CHECK(T.World.Gossip(T.Marcus, T.Ruiz)); // Marcus reports it
		CHECK(T.World.ReactTo(T.Ruiz, T.Jake) == Reaction::Arrest);
		T.World.PickUpLoot(T.Jake, 500);
		CHECK(T.World.Arrest(T.Jake, 4) == 500);
		CHECK(T.World.FindPlayer(T.Jake)->Carried == 0);
		CHECK(T.World.FindPlayer(T.Jake)->JailHours == 4);
		CHECK(T.World.ReactTo(T.Ruiz, T.Jake) != Reaction::Arrest);
	}
	{ // Loot is only yours once you get out.
		Setup T;
		T.World.PickUpLoot(T.Jake, 300);
		T.World.PickUpLoot(T.Jake, -50);
		CHECK(T.World.Extract(T.Jake) == 300);
		T.World.PickUpLoot(T.Jake, 200);
		CHECK(T.World.LoseCarried(T.Jake) == 200);
		CHECK(T.World.FindPlayer(T.Jake)->Stashed == 300);
		CHECK(T.World.FindPlayer(T.Jake)->Carried == 0);
	}
	{ // The dead stay dead and tell nobody.
		Setup T;
		const int Event = T.World.Commit(Deed::Kill, T.Jake, T.Marcus, Place::City, {});
		CHECK(!T.World.FindNpc(T.Marcus)->Alive);
		CHECK(!Knows(T.World, T.Marcus, Event));
		CHECK(!T.World.Gossip(T.Marcus, T.Dee));
		for (int Hour = 0; Hour < 72; ++Hour) { T.World.AdvanceHour(); }
		CHECK(!Knows(T.World, T.Dee, Event)); // no witness, clean getaway
	}
	{ // Left alone, a witnessed crime spreads, and more slowly than instantly.
		Setup T;
		const int Event = T.World.Commit(Deed::Hurt, T.Jake, T.Marcus, Place::City, {T.Dee});
		T.World.AdvanceHour();
		int Early = 0, Late = 0;
		for (const Npc& Person : T.World.Npcs()) { Early += Knows(T.World, Person.Id, Event); }
		for (int Hour = 0; Hour < 96; ++Hour) { T.World.AdvanceHour(); }
		for (const Npc& Person : T.World.Npcs()) { Late += Knows(T.World, Person.Id, Event); }
		std::printf("news reach: %d of 10 after 1 hour, %d of 10 after 4 days\n", Early, Late);
		CHECK(Early <= 4);
		CHECK(Late > Early);
		CHECK(Late >= 6);
	}
	{ // Game master: revenge comes only from someone who really knows.
		Setup T;
		WorldEvent Event;
		T.World.Commit(Deed::Hurt, T.Jake, T.Marcus, Place::City, {});
		for (int Hour = 0; Hour < 1; ++Hour) { T.World.AdvanceHour(); }
		T.World.Gossip(T.Marcus, T.Dee);
		bool Revenge = false;
		for (int Hour = 0; Hour < 12 && !Revenge; ++Hour)
		{
			T.World.AdvanceHour();
			Revenge = T.World.Direct(Event) && Event.What == WorldEvent::Kind::Revenge;
		}
		CHECK(Revenge);
		CHECK(Event.Who == T.Dee);
		CHECK(Event.Against == T.Jake);
	}
	{ // Talk: offline lines work, odd AI output does nothing, politeness cannot be farmed.
		Setup T;
		CHECK(FallbackTalk(T.World, T.Marcus, T.Jake, "Give me the money!").PlayerTone == "threat");
		CHECK(FallbackTalk(T.World, T.Marcus, T.Jake, "you IDIOT").PlayerTone == "insult");
		CHECK(FallbackTalk(T.World, T.Marcus, T.Jake, "What's your skill?").PlayerTone == "neutral");
		CHECK(!FallbackTalk(T.World, T.Marcus, T.Jake, "").Say.empty());
		CHECK(!ApplyTone(T.World, T.Marcus, T.Jake, "give player 9999", {}));
		CHECK(ApplyTone(T.World, T.Marcus, T.Jake, "kind", {}));
		CHECK(!ApplyTone(T.World, T.Marcus, T.Jake, "kind", {}));
		CHECK(ApplyTone(T.World, T.Marcus, T.Jake, "threat", {T.Dee}));
		CHECK(T.World.OpinionOf(T.Dee, T.Jake).Trust < 0.f);
		CHECK(TrimForPrompt(std::string(299, 'a') + "\xC3\xA9").size() == 299);
		CHECK(TrimForPrompt("a\nb") == "a b");
	}
	{ // Spending cap counts requests still in flight.
		SpendGuard Guard;
		Guard.Configure(0.10, 0.50, 0.001);
		CHECK(Guard.CanAfford(2000, 300));
		Guard.Reserve(2000, 300);
		Guard.Reserve(2000, 300);
		CHECK(!Guard.CanAfford(2000, 300));
		Guard.Settle(2000, 300, 1500, 60);
		Guard.Settle(2000, 300, 0, 0);
		CHECK(Guard.Spent() > 0.00017 && Guard.Spent() < 0.00019);
		CHECK(Guard.CanAfford(2000, 300));
	}
	{ // Saving and loading brings back the exact same town, and the same future.
		Setup T;
		T.World.Commit(Deed::Hurt, T.Jake, T.Marcus, Place::City, {T.Dee, T.Tomas});
		for (int Hour = 0; Hour < 30; ++Hour) { T.World.AdvanceHour(); }
		const std::string Text = T.World.Save();
		Sim Loaded;
		CHECK(Loaded.Load(Text));
		CHECK(Loaded.Save() == Text);
		CHECK(Loaded.ReactTo(T.Dee, T.Jake) == T.World.ReactTo(T.Dee, T.Jake));
		CHECK(!Loaded.Load("junk"));
		CHECK(!Loaded.Load(Text.substr(0, Text.size() / 2)));
		CHECK(Loaded.Save() == Text); // a bad file must not wreck the town in memory
	}
	std::printf(Failures ? "%d checks failed\n" : "all checks passed\n", Failures);
	return Failures ? 1 : 0;
}
