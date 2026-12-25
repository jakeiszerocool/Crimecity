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
	PersonId Jake, Marcus, Dee, Ruiz, Hanley, Tomas, Joy, Walt, Sal, Nix;
	Setup()
	{
		BuildStarterTown(World);
		Jake = World.AddPlayer("Player One");
		Marcus = Id(World, "Marcus Bell"); Dee = Id(World, "Dee Bell"); Ruiz = Id(World, "Officer Ruiz");
		Tomas = Id(World, "Tomas Vega"); Joy = Id(World, "Joy Okafor"); Walt = Id(World, "Walt Emmerich"); Sal = Id(World, "Sal Greco");
		Hanley = Id(World, "Officer Hanley"); Nix = Id(World, "Nix");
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
	{ // Everyone has a past, a secret, a voice, a next step and work, and the jobs point at real people.
		Setup T;
		for (const Npc& Person : T.World.Npcs())
		{
			CHECK(!Person.Backstory.empty() && !Person.Secret.empty() && Person.SecretWorth > 0 && !Person.Voice.empty());
			CHECK(!Person.GoalNews.empty() && !Person.NextGoal.empty() && !Person.Work.empty() && Person.Lines.size() >= 4);
			CHECK((Person.Job == Role::Cop) == (Person.Lines.count(Reaction::Arrest) == 1));
			for (const Gig& Wanted : Person.Work) { CHECK(Wanted.Target != Person.Id && (Wanted.Kind == GigKind::Rob || T.World.FindNpc(Wanted.Target))); }
		}
		CHECK(FallbackTalk(T.World, T.Walt, T.Jake, "hello").Say != FallbackTalk(T.World, T.Nix, T.Jake, "hello").Say);
	}
	{ // Trust opens people up, and a secret stays out of the AI prompt until it is shared.
		Setup T;
		const std::string Secret = T.World.FindNpc(T.Walt)->Secret, Past = T.World.FindNpc(T.Walt)->Backstory;
		CHECK(T.World.GetToKnow(T.Jake, T.Walt).find(Past) == std::string::npos);
		T.World.FindNpc(T.Walt)->Opinions[T.Jake].Trust = 20.f;
		CHECK(T.World.GetToKnow(T.Jake, T.Walt).find(Past) != std::string::npos);
		T.World.FindNpc(T.Walt)->Opinions[T.Jake].Trust = 45.f;
		CHECK(BuildNpcPrompt(T.World, T.Walt, T.Jake).find(Secret) == std::string::npos);
		CHECK(T.World.GetToKnow(T.Jake, T.Walt).find(Secret) != std::string::npos);
		CHECK(BuildNpcPrompt(T.World, T.Walt, T.Jake).find(Secret) != std::string::npos);
		CHECK(BuildNpcPrompt(T.World, T.Joy, T.Jake).find(Secret) == std::string::npos);
		const PersonId Guest = T.World.AddPlayer("Player 2");
		CHECK(BuildNpcPrompt(T.World, T.Walt, Guest).find(Secret) == std::string::npos);
		// Blackmail pays once and costs the friendship.
		T.World.Pressure(T.Jake, T.Walt);
		CHECK(T.World.FindPlayer(T.Jake)->Carried == T.World.FindNpc(T.Walt)->SecretWorth);
		CHECK(T.World.OpinionOf(T.Walt, T.Jake).Trust < 25.f);
		T.World.Pressure(T.Jake, T.Walt);
		CHECK(T.World.FindPlayer(T.Jake)->Carried == T.World.FindNpc(T.Walt)->SecretWorth);
	}
	{ // A job: offered, accepted, done, paid once.
		Setup T;
		CHECK(T.World.DoBusiness(T.Jake, T.Marcus).find("know you") != std::string::npos); // strangers get no favors
		CHECK(T.World.Gigs().empty());
		T.World.DoBusiness(T.Jake, T.Sal);
		CHECK(T.World.Gigs().size() == 1 && T.World.Gigs()[0].State == GigState::Offered);
		T.World.Commit(Deed::Threat, T.Jake, T.Tomas, Place::City, {});
		CHECK(T.World.Gigs()[0].State == GigState::Offered); // does not count before you accept
		T.World.DoBusiness(T.Jake, T.Sal);
		CHECK(T.World.Gigs()[0].State == GigState::Taken);
		T.World.Commit(Deed::Threat, T.Jake, T.Walt, Place::City, {});
		CHECK(T.World.Gigs()[0].State == GigState::Taken); // wrong person
		T.World.Commit(Deed::Threat, T.Jake, T.Tomas, Place::City, {});
		CHECK(T.World.Gigs()[0].State == GigState::Done);
		CHECK(T.World.TakeMessages(T.Jake).size() == 1);
		CHECK(T.World.TakeMessages(T.Jake).empty());
		const float Before = T.World.FindNpc(T.Sal)->GoalProgress;
		T.World.DoBusiness(T.Jake, T.Sal);
		CHECK(T.World.FindPlayer(T.Jake)->Carried == 130);
		CHECK(T.World.Gigs().empty());
		CHECK(T.World.FindNpc(T.Sal)->GoalProgress > Before);
		CHECK(T.World.OpinionOf(T.Sal, T.Jake).Trust > 0.f);
		T.World.DoBusiness(T.Jake, T.Sal); // the next one: rob the store
		T.World.DoBusiness(T.Jake, T.Sal);
		T.World.Commit(Deed::Robbery, T.Jake, Nobody, Place::City, {});
		CHECK(T.World.Gigs()[0].State == GigState::Done);
		T.World.DoBusiness(T.Jake, T.Sal);
		CHECK(T.World.FindPlayer(T.Jake)->Carried == 310);
		T.World.DoBusiness(T.Jake, T.Sal); // out of personal jobs, but a gangster always has work
		CHECK(T.World.Gigs().size() == 1);
	}
	{ // Deliveries, offers that lapse, jobs that run out, and givers who die.
		Setup T;
		T.World.FindNpc(T.Marcus)->Opinions[T.Jake].Trust = 20.f;
		T.World.DoBusiness(T.Jake, T.Marcus);
		const size_t Left = T.World.FindNpc(T.Marcus)->Work.size();
		for (int Hour = 0; Hour < 6; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.World.Gigs().empty());
		CHECK(T.World.FindNpc(T.Marcus)->Work.size() == Left + 1);
		T.World.DoBusiness(T.Jake, T.Marcus);
		T.World.DoBusiness(T.Jake, T.Marcus);
		T.World.DoBusiness(T.Jake, T.Dee);
		CHECK(T.World.Gigs()[0].State == GigState::Done);
		T.World.DoBusiness(T.Jake, T.Marcus);
		CHECK(T.World.FindPlayer(T.Jake)->Carried == 40);
		T.World.DoBusiness(T.Jake, T.Marcus);
		T.World.DoBusiness(T.Jake, T.Marcus);
		const float Before = T.World.OpinionOf(T.Marcus, T.Jake).Trust;
		for (int Hour = 0; Hour < 48; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.World.Gigs().empty());
		CHECK(T.World.OpinionOf(T.Marcus, T.Jake).Trust < Before);
		CHECK(!T.World.TakeMessages(T.Jake).empty());
		T.World.DoBusiness(T.Jake, T.Nix);
		T.World.DoBusiness(T.Jake, T.Nix);
		T.World.Commit(Deed::Kill, T.Jake, T.Nix, Place::City, {});
		T.World.AdvanceHour();
		CHECK(T.World.Gigs().empty());
		CHECK(T.World.DoBusiness(T.Jake, T.Nix).empty());
	}
	{ // Wanted level comes only from what cops know. One cop can be bought, the other can't.
		Setup T;
		T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {T.Dee});
		CHECK(T.World.WantedLevel(T.Jake) == 0);
		T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {T.Ruiz, T.Hanley});
		CHECK(T.World.WantedLevel(T.Jake) == 1); // two cops, one crime
		T.World.Pressure(T.Jake, T.Hanley);
		CHECK(T.World.ReactTo(T.Hanley, T.Jake) == Reaction::Arrest); // no money, no deal
		T.World.PickUpLoot(T.Jake, 60);
		T.World.Extract(T.Jake);
		T.World.PickUpLoot(T.Jake, 60);
		T.World.Pressure(T.Jake, T.Hanley);
		CHECK(T.World.ReactTo(T.Hanley, T.Jake) != Reaction::Arrest);
		CHECK(T.World.FindPlayer(T.Jake)->Carried == 0 && T.World.FindPlayer(T.Jake)->Stashed == 20);
		CHECK(T.World.WantedLevel(T.Jake) == 1); // the honest one still knows
		T.World.Pressure(T.Jake, T.Ruiz);
		CHECK(T.World.ReactTo(T.Ruiz, T.Jake) == Reaction::Arrest);
		CHECK(T.World.FindPlayer(T.Jake)->Stashed == 20);
	}
	{ // Skills grow with use and do something.
		Setup T;
		CHECK(T.World.PunchDamage(T.Jake) == 25 && T.World.SightFactor(T.Jake) == 1.f);
		for (int Time = 0; Time < 4; ++Time) { T.World.Commit(Deed::Robbery, T.Jake, Nobody, Place::City, {}); }
		CHECK(T.World.SkillLevel(T.Jake, Skill::Sneaking) == 2);
		CHECK(T.World.SightFactor(T.Jake) < 1.f);
		for (int Time = 0; Time < 60; ++Time) { T.World.Commit(Deed::Hurt, T.Jake, T.Marcus, Place::City, {}); }
		CHECK(T.World.SkillLevel(T.Jake, Skill::Muscle) == 5);
		CHECK(T.World.PunchDamage(T.Jake) == 50);
		CHECK(!T.World.TakeMessages(T.Jake).empty());
		CHECK(T.World.Reputation(T.Jake) == "unknown"); // only Marcus knows
		T.World.Commit(Deed::Hurt, T.Jake, T.Tomas, Place::City, {T.Dee, T.Joy});
		CHECK(T.World.Reputation(T.Jake) == "feared");
	}
	{ // Crew need trust and wages, keep quiet, and help carry.
		Setup T;
		T.World.Recruit(T.Jake, T.Dee);
		CHECK(T.World.CrewSize(T.Jake) == 0);
		T.World.FindNpc(T.Dee)->Opinions[T.Jake].Trust = 60.f;
		T.World.FindNpc(T.Tomas)->Opinions[T.Jake].Trust = 60.f;
		T.World.FindNpc(T.Ruiz)->Opinions[T.Jake].Trust = 90.f;
		T.World.Recruit(T.Jake, T.Ruiz);
		T.World.Recruit(T.Jake, T.Dee);
		T.World.Recruit(T.Jake, T.Tomas); // one at a time until you have more charm
		CHECK(T.World.CrewSize(T.Jake) == 1);
		CHECK(T.World.PickUpLoot(T.Jake, 100) == 120);
		T.World.Commit(Deed::Robbery, T.Jake, Nobody, Place::City, {T.Dee});
		CHECK(!T.World.Gossip(T.Dee, T.Ruiz));
		T.World.Extract(T.Jake);
		for (int Hour = 0; Hour < 24; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.World.FindPlayer(T.Jake)->Stashed == 80);
		CHECK(T.World.StatusText(T.Jake).find("Crew: Dee Bell") != std::string::npos);
		for (int Hour = 0; Hour < 24 * 5; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.World.FindPlayer(T.Jake)->Stashed == 0);
		CHECK(T.World.CrewSize(T.Jake) == 0); // unpaid, so gone
	}
	{ // Goals come true, and that changes the person once.
		Setup T;
		WorldEvent Event;
		T.World.FindNpc(T.Hanley)->GoalProgress = 1.f;
		CHECK(T.World.Direct(Event) && Event.What == WorldEvent::Kind::GoalReached && Event.Who == T.Hanley);
		CHECK(T.World.FindNpc(T.Hanley)->Job == Role::Civilian);
		T.World.FindNpc(T.Hanley)->GoalProgress = 1.f;
		CHECK(!T.World.Direct(Event));
		int Hours = 0, Reached = 0;
		for (; Hours < 24 * 30; ++Hours) { T.World.AdvanceHour(); if (T.World.Direct(Event) && Event.What == WorldEvent::Kind::GoalReached) { ++Reached; } }
		std::printf("goals reached in 30 quiet days: %d of 9\n", Reached);
		CHECK(Reached >= 1);
	}
	{ // Saving and loading brings back the exact same town, and the same future.
		Setup T;
		T.World.FindNpc(T.Joy)->Opinions[T.Jake].Trust = 90.f;
		T.World.GetToKnow(T.Jake, T.Joy);
		T.World.Recruit(T.Jake, T.Joy);
		T.World.DoBusiness(T.Jake, T.Nix);
		T.World.DoBusiness(T.Jake, T.Nix);
		T.World.Commit(Deed::Hurt, T.Jake, T.Marcus, Place::City, {T.Dee, T.Tomas});
		for (int Hour = 0; Hour < 30; ++Hour) { T.World.AdvanceHour(); }
		const std::string Text = T.World.Save();
		Sim Loaded;
		CHECK(Loaded.Load(Text));
		CHECK(Loaded.Save() == Text);
		CHECK(Loaded.ReactTo(T.Dee, T.Jake) == T.World.ReactTo(T.Dee, T.Jake));
		CHECK(Loaded.StatusText(T.Jake) == T.World.StatusText(T.Jake));
		CHECK(Loaded.Gigs().size() == 1 && Loaded.CrewSize(T.Jake) == 1 && Loaded.FindPlayer(T.Jake)->Secrets.count(T.Joy) == 1);
		CHECK(BuildNpcPrompt(Loaded, T.Joy, T.Jake) == BuildNpcPrompt(T.World, T.Joy, T.Jake));
		for (int Hour = 0; Hour < 30; ++Hour) { Loaded.AdvanceHour(); T.World.AdvanceHour(); }
		CHECK(Loaded.Save() == T.World.Save());
		CHECK(Loaded.Load(Text));
		CHECK(!Loaded.Load("junk"));
		CHECK(!Loaded.Load(Text.substr(0, Text.size() / 2)));
		CHECK(Loaded.Save() == Text); // a bad file must not wreck the town in memory
	}
	std::printf(Failures ? "%d checks failed\n" : "all checks passed\n", Failures);
	return Failures ? 1 : 0;
}
