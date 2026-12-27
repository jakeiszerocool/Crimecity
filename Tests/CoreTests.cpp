// Tests for the NPC brain. No Unreal needed: see README.
#include "StarterTown.h"
#include "TownDice.h"
#include "TownTalk.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <set>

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
static std::string Reads(const Sim& World, PersonId Who)
{
	std::string Out;
	for (const JournalEntry& Entry : World.Journal(Who)) { Out += Entry.Heading + ": " + Entry.Text + "\n"; }
	return Out;
}
struct Setup
{
	Sim World;
	PersonId Jake, Marcus, Dee, Ruiz, Hanley, Tomas, Joy, Walt, Sal, Nix, Priya;
	explicit Setup(unsigned Seed = 7) : World(Seed)
	{
		BuildStarterTown(World);
		Jake = World.AddPlayer("Player One");
		Marcus = Id(World, "Marcus Bell"); Dee = Id(World, "Dee Bell"); Ruiz = Id(World, "Officer Ruiz");
		Tomas = Id(World, "Tomas Vega"); Joy = Id(World, "Joy Okafor"); Walt = Id(World, "Walt Emmerich"); Sal = Id(World, "Sal Greco");
		Hanley = Id(World, "Officer Hanley"); Nix = Id(World, "Nix"); Priya = Id(World, "Priya Nair");
	}
	void Begin() { World.FindPlayer(Jake)->Ready = 1; } // skip handing out points
	// Plays whatever mini-game is open, perfectly or as badly as possible.
	std::string Play(const Nearby& Here, bool bWell = true)
	{
		std::string Text;
		for (int Move = 0; Move < 200 && World.GameOf(Jake); ++Move)
		{
			GameMove Next = BestMove(*World.GameOf(Jake));
			if (!bWell) { Next.Choice = StyleOf(World.GameOf(Jake)->What) == GameStyle::Grid ? (Move % 2 ? 0 : 2) : Next.Choice == 0 ? 1 : 0; Next.Value = StyleOf(World.GameOf(Jake)->What) == GameStyle::Dial ? (Next.Value > 0.5f ? 0.f : 1.f) : 0.f; }
			Text = World.PlayMove(Jake, Here, Next);
		}
		return Text;
	}
	std::string Go(const Nearby& Here, Act What, int Extra = 0) { return World.Do(Jake, Here, What, Extra); }
	// Starts something with a mini-game and plays it to the end.
	std::string DoAndPlay(const Nearby& Here, Act What, int Extra = 0, bool bWell = true) { const std::string Text = Go(Here, What, Extra); return World.GameOf(Jake) ? Play(Here, bWell) : Text; }
	Player& Me() { return *World.FindPlayer(Jake); }
	// Lets time pass for somebody who looks after themselves, so a test can be about one thing.
	void Wait(int Hours, bool bHeal = true)
	{
		for (int Hour = 0; Hour < Hours; ++Hour)
		{
			World.AdvanceHour();
			Player& P = Me();
			P.Hunger = P.Tired = P.Lonely = P.Bored = P.Grime = P.Cold = P.Stress = P.Asleep = P.SickUntil = 0;
			if (bHeal) { P.Flesh = Body(); }
		}
	}
	bool Can(const Nearby& Here, Act What) const
	{
		for (const Choice& Next : World.Choices(Jake, Here)) { if (Next.What == What) { return true; } }
		return false;
	}
};

// One line to one person, in a conversation of its own.
static TalkResult Ask(Sim& World, PersonId Who, PersonId Me, const std::string& Line)
{
	TalkState State;
	return HearLine(World, Who, Me, State, Line);
}
// The walls and counters of 5th Avenue, as the game builds them.
struct SolidBox { float X, Y, Z, SizeX, SizeY, SizeZ; bool bSeeThrough; };
static const SolidBox Walls[] = {
#include "../Source/CrimeTown/World/CityKitSolid.inl"
};
static bool IsBlocked(GroundPoint A, GroundPoint B)
{
	const float Long = std::hypot(B.X - A.X, B.Y - A.Y);
	for (const SolidBox& Wall : Walls)
	{
		if (Wall.Z - Wall.SizeZ / 2.f > 170.f || Wall.Z + Wall.SizeZ / 2.f < 45.f) { continue; } // overhead, or low enough to step over
		for (float At = 0.f; At <= Long; At += 10.f)
		{
			const float Part = Long > 0.f ? At / Long : 0.f;
			if (std::fabs(A.X + (B.X - A.X) * Part - Wall.X) < Wall.SizeX / 2.f + 30.f && std::fabs(A.Y + (B.Y - A.Y) * Part - Wall.Y) < Wall.SizeY / 2.f + 30.f) { return true; }
		}
	}
	return false;
}
static bool Has(const std::string& Text, const std::string& Part) { return Text.find(Part) != std::string::npos; }
// Walks up, says hello and has a chat.
static void Chat(Sim& World, PersonId Who, PersonId Me) { TalkState State; OpenTalk(World, Who, Me, State); World.HadTalk(Me, Who); }

int main()
{
	{ // The design's success test: hurting one person changes how the others treat you.
		Setup T;
		CHECK(T.World.Npcs().size() >= 40);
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
		CHECK(T.World.Arrest(T.Jake) == 500);
		CHECK(T.World.FindPlayer(T.Jake)->Carried == 0);
		CHECK(T.World.InCustody(T.Jake));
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
		std::printf("news reach: %d of %d after 1 hour, %d after 4 days\n", Early, static_cast<int>(T.World.Npcs().size()), Late);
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
		CHECK(Ask(T.World, T.Marcus, T.Jake, "Give me the money!").PlayerTone == "threat");
		CHECK(Ask(T.World, T.Marcus, T.Jake, "you IDIOT").PlayerTone == "insult");
		CHECK(Ask(T.World, T.Marcus, T.Jake, "What's your skill?").PlayerTone == "neutral");
		CHECK(!Ask(T.World, T.Marcus, T.Jake, "").Say.empty());
		CHECK(!ApplyTone(T.World, T.Marcus, T.Jake, "give player 9999", {}));
		CHECK(ApplyTone(T.World, T.Marcus, T.Jake, "kind", {}));
		CHECK(!ApplyTone(T.World, T.Marcus, T.Jake, "kind", {}));
		CHECK(ApplyTone(T.World, T.Marcus, T.Jake, "threat", {T.Dee}));
		CHECK(T.World.OpinionOf(T.Dee, T.Jake).Trust < 0.f);
		CHECK(TrimForPrompt(std::string(299, 'a') + "\xC3\xA9").size() == 299);
		CHECK(TrimForPrompt("a\nb") == "a b");
	}
	{ // People answer the question that was asked, from their own memories.
		Setup T;
		CHECK(Has(Ask(T.World, T.Joy, T.Jake, "Heard any news?").Say, "Nix") == false);
		T.World.Commit(Deed::Robbery, T.Nix, T.Marcus, Place::City, {T.Dee});
		TalkState State;
		CHECK(!OpenTalk(T.World, T.Dee, T.Jake, State).empty());
		const std::string Story = HearLine(T.World, T.Dee, T.Jake, State, "who robbed your brother?").Say;
		CHECK(Has(Story, "Nix robbed my brother Marcus"));
		CHECK(Has(HearLine(T.World, T.Dee, T.Jake, State, "How do you know?").Say, "my own eyes"));
		CHECK(Has(HearLine(T.World, T.Dee, T.Jake, State, "when was that?").Say, "ust now"));
		CHECK(!Has(HearLine(T.World, T.Dee, T.Jake, State, "what else have you heard?").Say, "robbed")); // moves on
		CHECK(Has(Ask(T.World, T.Marcus, T.Jake, "Did Nix rob you?").Say, "Nix robbed me"));
		CHECK(!Has(Ask(T.World, T.Walt, T.Jake, "who robbed Marcus?").Say, "Nix"));        // was not there
		CHECK(!Has(Ask(T.World, T.Walt, T.Jake, "Is Marcus alright?").Say, "robbed"));
		T.World.Travel(T.Dee, Place::Motel);
		CHECK(T.World.Gossip(T.Dee, T.Joy));
		State = TalkState();
		CHECK(Has(HearLine(T.World, T.Joy, T.Jake, State, "Heard any news?").Say, "Nix robbed Marcus"));
		CHECK(Has(HearLine(T.World, T.Joy, T.Jake, State, "who told you that").Say, "Dee told me"));
		CHECK(Has(Ask(T.World, T.Marcus, T.Jake, "Tell me about Dee").Say, "sister"));
		CHECK(Has(Ask(T.World, T.Walt, T.Jake, "Teach me to fish?").Say, "ish"));
		CHECK(Has(Ask(T.World, T.Ruiz, T.Jake, "Do you trust Hanley?").Say, "What have you heard"));
	}
	{ // Some won't tell a stranger, and a death nobody saw stays unknown.
		Setup T;
		T.World.Commit(Deed::Hurt, T.Nix, T.Walt, Place::City, {T.Tomas, T.Hanley, T.Joy});
		CHECK(!Has(Ask(T.World, T.Tomas, T.Jake, "who beat up Walt?").Say, "Nix"));  // scared
		CHECK(!Has(Ask(T.World, T.Hanley, T.Jake, "who beat up Walt?").Say, "Nix")); // police business
		T.World.FindNpc(T.Tomas)->Opinions[T.Jake].Trust = 20.f;
		CHECK(Has(Ask(T.World, T.Tomas, T.Jake, "who beat up Walt?").Say, "Nix beat up Walt"));
		T.World.Commit(Deed::Kill, T.Jake, T.Marcus, Place::City, {});
		CHECK(!Has(Ask(T.World, T.Dee, T.Jake, "Where's Marcus?").Say, "dead"));
		CHECK(!Has(Ask(T.World, T.Priya, T.Jake, "How is Marcus?").Say, "dead"));
	}
	{ // They know what you did and say so. Talk about a killer is not a threat, and "I'm sorry" is not a name.
		Setup T;
		T.World.Commit(Deed::Threat, T.Jake, T.Marcus, Place::City, {});
		CHECK(Has(Ask(T.World, T.Marcus, T.Jake, "What did I do to you?").Say, "ou threatened me"));
		CHECK(Ask(T.World, T.Joy, T.Jake, "who killed that man?").PlayerTone == "neutral");
		CHECK(Ask(T.World, T.Joy, T.Jake, "Nix is an idiot").PlayerTone == "neutral");
		CHECK(Ask(T.World, T.Joy, T.Jake, "I'll kill you").PlayerTone == "threat");
		CHECK(Ask(T.World, T.Joy, T.Jake, "I'm sorry").PlayerTone == "kind");
		CHECK(CallName(T.World, T.Joy, T.Jake) != "Sorry");
	}
	{ // They remember your name and what you told them, days later and after loading, and nobody else does.
		Setup T;
		TalkState State;
		OpenTalk(T.World, T.Walt, T.Jake, State);
		HearLine(T.World, T.Walt, T.Jake, State, "I'm Jake");
		HearLine(T.World, T.Walt, T.Jake, State, "I just got a job at the library.");
		CHECK(CallName(T.World, T.Walt, T.Jake) == "Jake");
		CHECK(!Has(CallName(T.World, T.Nix, T.Jake), "Jake"));
		CHECK(!Has(BuildNpcPrompt(T.World, T.Nix, T.Jake), "Player One"));
		for (int Hour = 0; Hour < 30; ++Hour) { T.World.AdvanceHour(); }
		Sim Loaded;
		CHECK(Loaded.Load(T.World.Save()));
		CHECK(Loaded.Save() == T.World.Save());
		const std::string Hello = OpenTalk(Loaded, T.Walt, T.Jake, State);
		CHECK(Has(Hello, "Jake") && Has(Hello, "you just got a job at the library"));
		CHECK(Has(BuildNpcPrompt(Loaded, T.Walt, T.Jake), "I just got a job at the library"));
		// A question they ask is remembered with its answer.
		State = TalkState();
		State.Asked = "plans";
		HearLine(Loaded, T.Nix, T.Jake, State, "open a garage");
		CHECK(Has(BuildNpcPrompt(Loaded, T.Nix, T.Jake), "Asked about their plans after school, they told you 0 hours ago: \"open a garage\""));
	}
	{ // The AI is told what the game decided, a secret never slips out in talk, and every suggested line gets a real answer.
		Setup T;
		for (const Npc& Person : T.World.Npcs())
		{
			TalkState State;
			CHECK(!OpenTalk(T.World, Person.Id, T.Jake, State).empty());
			for (int Turn = 0; Turn < 25; ++Turn)
			{
				const std::vector<std::string> Ideas = SuggestLines(T.World, Person.Id, T.Jake, State);
				if (Ideas.empty()) { break; }
				const TalkResult Answer = HearLine(T.World, Person.Id, T.Jake, State, Ideas.front());
				CHECK(!Answer.Say.empty() && Answer.bSure);
				CHECK(!Has(Answer.Say, Person.Secret) && !Has(Answer.Say, "Player One"));
				CHECK(Has(BuildNpcPrompt(T.World, Person.Id, T.Jake, &Answer), Answer.Say));
			}
			for (const char* Line : {"What's your secret?", "Tell me a secret", "are you hiding something", "", "???", "asdf", "you", "I'm", "my name is", "call me "}) { CHECK(!Has(Ask(T.World, Person.Id, T.Jake, Line).Say, Person.Secret)); }
		}
	}
	{ // An AI's wording is only used when it keeps the facts, names nobody new, and leaves the tone alone.
		Setup T;
		TalkResult Answer;
		Answer.Say = "Nix robbed Marcus, 2 days ago.";
		const auto Reword = [&](const char* Say, const char* Tone, const char* Line = "Heard any news?") { return UseWording(T.World, T.Joy, Answer, Line, Say, Tone); };
		CHECK(Reword("Honey, Nix held up poor Marcus 2 days back.", "threat").Say == "Honey, Nix held up poor Marcus 2 days back.");
		CHECK(Reword("Honey, Nix held up poor Marcus 2 days back.", "threat").PlayerTone == "neutral");
		CHECK(Reword("I heard some rumors about a robbery.", "neutral").Say == Answer.Say);
		CHECK(Reword("Nix robbed Marcus the other day.", "neutral").Say == Answer.Say);
		CHECK(Reword("Walt says Nix robbed Marcus 2 days ago.", "neutral").Say == Answer.Say);
		CHECK(Reword("Yes, Walt, Nix robbed Marcus 2 days ago.", "neutral", "Did Walt tell you?").Say != Answer.Say);
		CHECK(Reword("  ", "neutral").Say == Answer.Say);
		CHECK(Reword("*sighs* Nix robbed Marcus 2 days ago.", "neutral").Say == Answer.Say);
		for (const char* Slip : {"As an AI, I heard ", "As an AI: ", "I'm speaking as an AI. ", "As a Language Model, I heard ", "[sighs] ", "(sighs) "}) { CHECK(Reword((std::string(Slip) + "Nix robbed Marcus 2 days ago.").c_str(), "neutral").Say == Answer.Say); }
		CHECK(Reword("As an aide told me, Nix robbed Marcus 2 days ago.", "neutral").Say != Answer.Say);
		{ // How they feel about you is put in words, and nobody thinks they're in a game.
			const std::string Stranger = BuildNpcPrompt(T.World, T.Joy, T.Jake);
			CHECK(Has(Stranger, "any stranger") && !Has(Stranger, "crime game") && Has(Stranger, "bartender"));
			T.World.FindNpc(T.Joy)->Opinions[T.Jake].Trust = 60.f;
			CHECK(Has(BuildNpcPrompt(T.World, T.Joy, T.Jake), "like with a good friend"));
			T.World.FindNpc(T.Joy)->Opinions[T.Jake].Trust = -30.f;
			CHECK(Has(BuildNpcPrompt(T.World, T.Joy, T.Jake), "nothing to do with them"));
		}
		Answer.Say = "I couldn't tell you.";
		Answer.bSure = false;
		CHECK(Reword("Ghosts? In this town, honey, the living are worse.", "kind").PlayerTone == "kind");
		CHECK(Reword("Ghosts? Sure.", "explode").PlayerTone == "neutral");
		CHECK(Reword("Ask Officer Ruiz about ghosts.", "neutral").Say == Answer.Say);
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
		CHECK(Ask(T.World, T.Walt, T.Jake, "how are you?").Say != Ask(T.World, T.Nix, T.Jake, "how are you?").Say);
	}
	{ // Trust opens people up, and a secret stays out of the AI prompt until it is shared.
		Setup T;
		const std::string Secret = T.World.FindNpc(T.Walt)->Secret, Past = T.World.FindNpc(T.Walt)->Backstory;
		CHECK(T.World.GetToKnow(T.Jake, T.Walt).find(Past) == std::string::npos);
		T.World.FindNpc(T.Walt)->Opinions[T.Jake].Trust = 20.f;
		CHECK(T.World.GetToKnow(T.Jake, T.Walt).find(Past) == std::string::npos); // enough for most people, but Walt keeps things to himself
		T.World.FindNpc(T.Walt)->Opinions[T.Jake].Trust = 28.f;
		CHECK(T.World.GetToKnow(T.Jake, T.Walt).find(Past) != std::string::npos);
		T.World.FindNpc(T.Walt)->Opinions[T.Jake].Trust = 70.f;
		CHECK(BuildNpcPrompt(T.World, T.Walt, T.Jake).find(Secret) == std::string::npos);
		CHECK(T.World.GetToKnow(T.Jake, T.Walt).find(Secret) != std::string::npos);
		CHECK(BuildNpcPrompt(T.World, T.Walt, T.Jake).find(Secret) != std::string::npos);
		CHECK(BuildNpcPrompt(T.World, T.Joy, T.Jake).find(Secret) == std::string::npos);
		const PersonId Guest = T.World.AddPlayer("Player 2");
		CHECK(BuildNpcPrompt(T.World, T.Walt, Guest).find(Secret) == std::string::npos);
		// Blackmail pays once and costs the friendship.
		T.World.Pressure(T.Jake, T.Walt);
		CHECK(T.World.FindPlayer(T.Jake)->Carried == T.World.FindNpc(T.Walt)->SecretWorth);
		CHECK(T.World.OpinionOf(T.Walt, T.Jake).Trust < 50.f);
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
		CHECK(T.World.PunchDamage(T.Jake) == 25 && T.World.MaxHealth(T.Jake) == 100 && T.World.SightFactor(T.Jake) == 1.f);
		for (int Time = 0; Time < 4; ++Time) { T.World.Commit(Deed::Robbery, T.Jake, Nobody, Place::City, {}); }
		CHECK(T.World.SkillLevel(T.Jake, Skill::Sneaking) == 2);
		CHECK(T.World.SightFactor(T.Jake) < 1.f);
		for (int Time = 0; Time < 60; ++Time) { T.World.Commit(Deed::Hurt, T.Jake, T.Marcus, Place::City, {}); }
		CHECK(T.World.SkillLevel(T.Jake, Skill::Fighting) == 5);
		CHECK(T.World.PunchDamage(T.Jake) == 40);
		T.World.Ran(T.Jake, 1500);
		CHECK(T.World.SkillLevel(T.Jake, Skill::Endurance) == 1);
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
		CHECK(Reads(T.World, T.Jake).find("Crew: Dee Bell") != std::string::npos);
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
		std::printf("goals reached in 30 quiet days: %d of %d\n", Reached, static_cast<int>(T.World.Npcs().size()) - 1);
		CHECK(Reached >= 1);
	}
	{ // Starting out: points are handed out once, never past the limit, and they matter.
		Setup T;
		Nearby Here;
		CHECK(!T.Can(Here, Act::FinishSetup));
		for (int Time = 0; Time < 5; ++Time) { T.World.Do(T.Jake, Here, Act::AddPoint, 0); }
		CHECK(T.World.BaseOf(T.Jake, Base::Strength) == 6);
		T.World.Do(T.Jake, Here, Act::AddPoint, 0);
		CHECK(T.World.BaseOf(T.Jake, Base::Strength) == 6);
		T.World.Do(T.Jake, Here, Act::StartOver, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Points == 10 && T.World.BaseOf(T.Jake, Base::Strength) == 1);
		for (int Time = 0; Time < 5; ++Time) { T.World.Do(T.Jake, Here, Act::AddPoint, 0); T.World.Do(T.Jake, Here, Act::AddPoint, 1); }
		CHECK(T.World.PunchDamage(T.Jake) == 45 && T.World.MaxHealth(T.Jake) == 175);
		T.World.Do(T.Jake, Here, Act::AddPoint, 2);
		CHECK(T.World.BaseOf(T.Jake, Base::Quickness) == 1); // no points left
		T.World.Do(T.Jake, Here, Act::FinishSetup, 0);
		CHECK(!T.Can(Here, Act::AddPoint) && !T.Can(Here, Act::FinishSetup));
		CHECK(T.World.WantsOf(T.Jake).size() >= 3); // a dream and two things for today, right from the start
	}
	{ // Honest work pays into the bank by the hour, and showing up matters.
		Setup T;
		T.Begin();
		Nearby Store; Store.Work = 0;
		Nearby Hospital; Hospital.Work = 3;
		T.World.Do(T.Jake, Hospital, Act::Apply, 3);
		CHECK(T.World.FindPlayer(T.Jake)->Employer == -1); // not qualified
		CHECK(!T.Can(Store, Act::StartShift));
		T.World.Do(T.Jake, Store, Act::Apply, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Employer == 0);
		T.World.Do(T.Jake, Store, Act::StartShift, 0);
		for (int Hour = 0; Hour < 10; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.World.FindPlayer(T.Jake)->Stashed >= 72 && T.World.FindPlayer(T.Jake)->Stashed <= 90); // eight hours, not ten
		CHECK(T.World.FindPlayer(T.Jake)->OnShift == 0 && T.World.SkillLevel(T.Jake, Skill::Work) >= 1);
		for (int Hour = 0; Hour < 80; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.World.FindPlayer(T.Jake)->Employer == -1);
		T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {});
		T.World.Do(T.Jake, Store, Act::Apply, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Employer == -1); // Marcus remembers
	}
	{ // Quiet theft is a misdemeanor. A threat turns it into robbery. No willing witness, no charges.
		Setup T;
		T.Begin();
		T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {T.Ruiz});
		T.World.Arrest(T.Jake);
		CHECK(T.World.FindPlayer(T.Jake)->Charges.size() == 1 && T.World.FindPlayer(T.Jake)->Charges[0].What == Crime::Theft);
		Setup U;
		U.Begin();
		U.World.Commit(Deed::Threat, U.Jake, U.Marcus, Place::City, {});
		U.World.Commit(Deed::Robbery, U.Jake, U.Marcus, Place::City, {U.Ruiz});
		U.World.Arrest(U.Jake);
		CHECK(U.World.FindPlayer(U.Jake)->Charges[0].What == Crime::Robbery);
		Charge Robbery = U.World.FindPlayer(U.Jake)->Charges[0];
		const float Before = U.World.CaseStrength(U.Jake, Robbery);
		U.World.FindNpc(U.Marcus)->Opinions[U.Jake].Fear = 100.f; // too scared to testify
		CHECK(U.World.CaseStrength(U.Jake, Robbery) < Before);
		U.World.FindNpc(U.Ruiz)->Alive = false;
		U.World.AdvanceHour();
		CHECK(!U.World.InCustody(U.Jake)); // the D.A. declined
		Setup V;
		V.Begin();
		V.World.Commit(Deed::Robbery, V.Jake, V.Marcus, Place::City, {});
		V.World.Gossip(V.Marcus, V.Ruiz);
		Charge Heard; Heard.EventId = 1; Heard.What = Crime::Theft;
		const float WithMarcus = V.World.CaseStrength(V.Jake, Heard);
		V.World.FindNpc(V.Marcus)->Alive = false;
		CHECK(WithMarcus > 0.f && V.World.CaseStrength(V.Jake, Heard) == 0.f); // hearsay is not evidence
	}
	{ // Bail, a hearing you have to show up for, a plea, and a first offense that ends in probation.
		Setup T;
		T.Begin();
		Nearby Court; Court.Court = true;
		Nearby Away;
		T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {T.Ruiz});
		T.World.Arrest(T.Jake);
		T.World.AdvanceHour();
		CHECK(T.Can(Away, Act::PostBail) && !T.Can(Away, Act::GoOnDate));
		T.World.Do(T.Jake, Away, Act::PostBail, 0);
		CHECK(!T.World.InCustody(T.Jake));
		CHECK(!T.Can(Court, Act::Appear)); // too early
		for (int Hour = 0; Hour < 35; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.Can(Court, Act::Appear) && !T.Can(Away, Act::Appear));
		T.World.Do(T.Jake, Court, Act::Appear, 0);
		CHECK(T.Can(Away, Act::TakePlea));
		T.World.Do(T.Jake, Away, Act::TakePlea, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Convictions == 1 && T.World.FindPlayer(T.Jake)->Felonies == 0);
		CHECK(!T.World.InCustody(T.Jake) && T.World.FindPlayer(T.Jake)->SupervisedUntil > T.World.Hour());
		CHECK(T.World.ReactTo(T.Ruiz, T.Jake) != Reaction::Arrest);
	}
	{ // Skipping court costs the bail and brings a warrant and another charge.
		Setup T;
		T.Begin();
		Nearby Away;
		T.World.FindPlayer(T.Jake)->Stashed = 5000;
		T.World.Commit(Deed::Threat, T.Jake, T.Marcus, Place::City, {});
		T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {T.Ruiz});
		T.World.Arrest(T.Jake);
		T.World.AdvanceHour();
		T.World.Do(T.Jake, Away, Act::PostBail, 0);
		CHECK(T.World.FindPlayer(T.Jake)->BailPaid > 0);
		for (int Hour = 0; Hour < 45; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.World.FindPlayer(T.Jake)->Warrant == 1 && T.World.FindPlayer(T.Jake)->BailPaid == 0);
		CHECK(T.World.ReactTo(T.Hanley, T.Jake) == Reaction::Arrest);
		T.World.Arrest(T.Jake);
		CHECK(T.World.FindPlayer(T.Jake)->Charges.size() == 2 && T.World.FindPlayer(T.Jake)->Charges.back().What == Crime::FelonyBailJumping);
	}
	{ // Killing a witnessed victim: prison for a long time, with people to meet and a guard who can fall for you.
		Setup T;
		T.Begin();
		Nearby Cell;
		T.World.Commit(Deed::Kill, T.Jake, T.Marcus, Place::City, {T.Ruiz, T.Hanley, T.Dee, T.Tomas});
		CHECK(T.World.Arrest(T.Jake) == 0 && T.World.InCustody(T.Jake));
		CHECK(T.World.FindPlayer(T.Jake)->Charges[0].What == Crime::Homicide);
		for (int Hour = 0; Hour < 200 && T.World.FindPlayer(T.Jake)->JailHours == 0; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.World.FindPlayer(T.Jake)->InPrison == 1 && T.World.FindPlayer(T.Jake)->JailHours > 400);
		const PersonId Guard = Id(T.World, "Officer Tessa Rourke"), Crowe = Id(T.World, "Silas Crowe");
		CHECK(Guard != Nobody && Crowe != Nobody && Id(T.World, "Sylvia Crowe") == Nobody);
		CHECK(!T.World.CanSkipTime(T.Jake)); // you choose when to let time pass
		T.World.Do(T.Jake, Cell, Act::DoTime, 0);
		CHECK(T.World.CanSkipTime(T.Jake));
		Cell.Who = Guard;
		CHECK(T.Can(Cell, Act::GetToKnow) && T.Can(Cell, Act::Flirt) && !T.Can(Cell, Act::SpendNight) && !T.Can(Cell, Act::Kidnap));
		Nearby Outside; Outside.Who = T.Dee;
		CHECK(!T.Can(Outside, Act::GetToKnow));
		CHECK(T.World.GetToKnow(T.Jake, T.Dee).empty());
		for (int Hour = 0; Hour < 24 * 20; ++Hour)
		{
			T.World.AdvanceHour();
			T.World.Do(T.Jake, Cell, Act::WorkDetail, 0);
			T.World.Do(T.Jake, Cell, Act::Flirt, 0);
			T.World.Do(T.Jake, Cell, Act::AskOut, 0);
			if (T.World.FindPlayer(T.Jake)->Visitor != Nobody) { break; }
		}
		CHECK(T.World.FindPlayer(T.Jake)->Visitor == Guard);
		CHECK(!T.World.CanSkipTime(T.Jake) && T.Can(Cell, Act::LetIn) && T.Can(Cell, Act::SendAway));
		T.World.Do(T.Jake, Cell, Act::LetIn, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Visitor == Nobody);
		int Smuggled = 0;
		for (int Hour = 0; Hour < 100 && Smuggled == 0 && T.World.FindNpc(Guard)->Job == Role::Guard; ++Hour)
		{
			T.World.Do(T.Jake, Cell, Act::AskGuard, 0);
			Smuggled = T.World.FindPlayer(T.Jake)->Goods[0];
			T.World.AdvanceHour();
		}
		CHECK(Smuggled > 0 || T.World.FindNpc(Guard)->Job == Role::Civilian);
	}
	{ // Needs: food, sleep, and two weeks at your parents' house.
		Setup T;
		T.Begin();
		Nearby Bed; Bed.Spot = 1;
		Nearby Store; Store.Spot = 0;
		for (int Hour = 0; Hour < 14; ++Hour) { T.World.AdvanceHour(); }
		const int Hungry = T.World.FindPlayer(T.Jake)->Hunger;
		T.World.Do(T.Jake, Store, Act::Eat, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Hunger == Hungry); // no money
		CHECK(!T.Can(Bed, Act::Sleep));
		T.World.Do(T.Jake, Bed, Act::GoIn, 0);
		T.World.Do(T.Jake, Bed, Act::Eat, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Hunger < Hungry);
		T.World.Do(T.Jake, Bed, Act::Sleep, 0);
		CHECK(T.World.IsAsleep(T.Jake) && T.World.CanSkipTime(T.Jake) && T.Can(Bed, Act::WakeUp) && !T.Can(Bed, Act::Eat));
		for (int Hour = 0; Hour < 8; ++Hour) { T.World.AdvanceHour(); }
		CHECK(!T.World.IsAsleep(T.Jake) && T.World.FindPlayer(T.Jake)->Tired < 20);
		for (int Hour = 0; Hour < 24 * 3; ++Hour) { T.World.AdvanceHour(); }
		T.World.StepOutside(T.Jake);
		CHECK(T.Me().Flesh.Weak > 0 || T.Me().HospitalBill > 0); // starving
		for (int Hour = 0; Hour < 24 * 30; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.World.FindPlayer(T.Jake)->Lives == static_cast<int>(Home::Street));
		Nearby Flat; Flat.Spot = 2;
		T.World.FindPlayer(T.Jake)->Stashed = 1000;
		T.World.Do(T.Jake, Flat, Act::Rent, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Lives == static_cast<int>(Home::Street)); // no job
		T.World.FindPlayer(T.Jake)->Asleep = 0; // passed out by now
		T.World.FindPlayer(T.Jake)->Employer = 0;
		T.World.FindPlayer(T.Jake)->LastWorked = T.World.Hour();
		T.World.Do(T.Jake, Flat, Act::Rent, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Lives == static_cast<int>(Home::Apartment) && T.World.FindPlayer(T.Jake)->Stashed == 600);
	}
	{ // Finding a hookup takes trust and the right question. Bulk takes more trust. Getting caught holding it is a felony by weight.
		Setup T;
		T.Begin();
		CHECK(T.World.AskAround(T.Jake, T.Tomas, "know anyone with weed?").empty());
		T.World.FindNpc(T.Tomas)->Opinions[T.Jake].Trust = 30.f;
		CHECK(T.World.AskAround(T.Jake, T.Tomas, "nice weather").empty());
		CHECK(BuildNpcPrompt(T.World, T.Tomas, T.Jake).find("Walt Emmerich sells") == std::string::npos);
		CHECK(T.World.AskAround(T.Jake, T.Tomas, "know anyone with weed?").find("Walt") != std::string::npos);
		CHECK(BuildNpcPrompt(T.World, T.Tomas, T.Jake).find("Walt Emmerich sells weed") != std::string::npos);
		Nearby Walt; Walt.Who = T.Walt;
		Nearby Sal; Sal.Who = T.Sal;
		CHECK(T.Can(Walt, Act::BuySome) && !T.Can(Walt, Act::BuyBulk) && !T.Can(Sal, Act::BuySome));
		T.World.FindPlayer(T.Jake)->Stashed = 5000;
		T.World.Do(T.Jake, Walt, Act::BuySome, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Goods[0] == 1);
		T.World.FindNpc(T.Walt)->Opinions[T.Jake].Trust = 50.f;
		T.World.Do(T.Jake, Walt, Act::BuyBulk, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Goods[0] == 17 && T.World.FindPlayer(T.Jake)->Stashed == 5000 - 120 - 1280);
		Nearby Tomas; Tomas.Who = T.Tomas;
		CHECK(!T.Can(Tomas, Act::OfferGoods)); // nobody buys it loose
		Nearby Table; Table.At = Corner::Kitchen;
		T.World.FindPlayer(T.Jake)->Inside = T.World.HomeNumber(T.Jake);
		CHECK(!T.Can(Table, Act::BagUp)); // no bags
		T.World.FindPlayer(T.Jake)->SmallBags = 20;
		T.World.Do(T.Jake, Table, Act::BagUp, 0);
		T.Play(Table);
		CHECK(T.World.FindPlayer(T.Jake)->Bagged[0] == 5 && T.World.FindPlayer(T.Jake)->Goods[0] == 12 && T.World.FindPlayer(T.Jake)->SmallBags == 15 && T.World.FindPlayer(T.Jake)->BagGrade[0] == 100);
		T.World.StepOutside(T.Jake);
		T.World.Do(T.Jake, Tomas, Act::OfferGoods, 0);
		T.World.Do(T.Jake, Tomas, Act::OfferGoods, 0); // once a day
		CHECK(T.World.FindPlayer(T.Jake)->Carried == 218 && T.World.FindPlayer(T.Jake)->Bagged[0] == 4); // weighed right, so it sells for more
		Nearby Ruiz; Ruiz.Who = T.Ruiz;
		T.World.Do(T.Jake, Ruiz, Act::OfferGoods, 0);
		CHECK(T.World.ReactTo(T.Ruiz, T.Jake) == Reaction::Arrest);
		T.World.Arrest(T.Jake);
		bool bWeight = false;
		for (const Charge& Of : T.World.FindPlayer(T.Jake)->Charges) { bWeight = bWeight || Of.What == Crime::DrugsH; } // 448 grams
		CHECK(bWeight && T.World.FindPlayer(T.Jake)->Goods[0] == 0);
	}
	{ // Any house: the same people every time, a look inside, a burglary, and a ransom.
		int Paid = 0, Caught = 0, Taken = 0, Couples = 0, Alarms = 0, Awake = 0, Vacant = 0;
		for (int House = 0; House < 300; ++House)
		{
			Setup T(static_cast<unsigned>(House) + 1);
			T.Begin();
			Nearby Here; Here.House = House;
			const std::vector<PersonId> Family = T.World.MeetHousehold(House);
			if (T.World.IsVacant(House))
			{
				++Vacant;
				CHECK(Family.empty() && T.World.IsForSale(House) && !T.Can(Here, Act::Burgle) && !T.Can(Here, Act::Knock) && T.Can(Here, Act::BuyHouse));
				continue;
			}
			CHECK(!Family.empty() && Family.size() <= 2 && T.World.MeetHousehold(House) == Family);
			for (PersonId Who : Family) { CHECK(T.World.FindNpc(Who)->Age >= 21 && !T.World.FindNpc(Who)->Name.empty()); Awake += T.World.IsHome(Who); }
			Couples += Family.size() == 2;
			Alarms += Sim::LookUpHouse(House).Alarm;
			CHECK(!T.World.Do(T.Jake, Here, Act::LookInside, 0).empty());
			T.World.Do(T.Jake, Here, Act::Burgle, 0);
			CHECK(T.World.FindPlayer(T.Jake)->Inside == -1 && T.World.GameOf(T.Jake)); // the lock comes first
			T.Play(Here);
			CHECK(T.World.FindPlayer(T.Jake)->Inside == House);
			Nearby Room;
			const std::vector<HouseItem> Items = T.World.ItemsIn(House);
			for (int Item = 0; Item < static_cast<int>(Items.size()); ++Item) { Room.Item = Item; T.World.Do(T.Jake, Room, Act::TakeItem, 0); T.Play(Room); }
			CHECK(T.World.FindPlayer(T.Jake)->Taken <= 3); // strength 1 carries three things
			CHECK(T.World.FindPlayer(T.Jake)->Carried > 0 || !T.World.FindPlayer(T.Jake)->Bag.empty());
			CHECK(T.World.BagRoom(T.Jake) >= 0);
			for (int Item = 0; Item < static_cast<int>(Items.size()); ++Item) { if (T.World.IsTaken(House, Item)) { Room.Item = Item; CHECK(!T.Can(Room, Act::TakeItem)); } }
			CHECK(!T.Can(Room, Act::Leave));
			Room.AtDoor = true;
			T.World.Do(T.Jake, Room, Act::Leave, 0);
			CHECK(T.World.FindPlayer(T.Jake)->Inside == -1);
			T.World.Do(T.Jake, Here, Act::Burgle, 0);
			CHECK(T.World.FindPlayer(T.Jake)->Inside == -1); // not twice in a week
			if (Family.size() < 2) { continue; }
			Nearby Victim; Victim.Who = Family[0];
			T.World.Do(T.Jake, Victim, Act::Kidnap, 0);
			CHECK(T.World.FindNpc(Family[0])->HeldBy == Nobody); // not at your parents' house
			T.World.FindPlayer(T.Jake)->Lives = static_cast<int>(Home::Motel);
			T.World.FindPlayer(T.Jake)->Stashed = 500;
			T.World.Do(T.Jake, Victim, Act::Kidnap, 0);
			if (T.World.FindNpc(Family[0])->HeldBy != T.Jake) { continue; }
			++Taken;
			Nearby Alone;
			CHECK(!T.World.Gossip(Family[0], Family[1]));
			T.World.Do(T.Jake, Alone, Act::DemandRansom, Family[0]);
			for (int Hour = 0; Hour < 12; ++Hour) { T.World.AdvanceHour(); }
			CHECK(T.World.FindNpc(Family[0])->HeldBy == Nobody);
			if (T.World.ReactTo(T.Ruiz, T.Jake) == Reaction::Arrest) { ++Caught; } else { ++Paid; }
			CHECK(T.World.FindNpc(Family[0])->Memories.size() > 0);
		}
		std::printf("300 houses: %d couples, %d alarms, %d people home at 8:00, %d taken, %d paid, %d called the police, %d for sale\n", Couples, Alarms, Awake, Taken, Paid, Caught, Vacant);
		CHECK(Vacant >= 3 && Vacant <= 25);
		CHECK(Paid > 0 && Caught > 0);
	}
	{ // Inside a house: asleep people see nothing, seen means called in, and staying too long means caught.
		int House = 0;
		Setup T;
		T.Begin();
		std::vector<PersonId> Family;
		for (;; ++House)
		{
			Family = T.World.MeetHousehold(House);
			if (!Sim::LookUpHouse(House).Alarm && !Sim::LookUpHouse(House).Dog && !Family.empty()) { break; }
		}
		while (T.World.Hour() % 24 != 1) { T.World.AdvanceHour(); }
		T.World.FindNpc(Family[0])->Where = Place::City;
		CHECK(T.World.IsSleeping(Family[0]));
		Nearby Door; Door.House = House;
		T.World.Do(T.Jake, Door, Act::Knock, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Inside == -1); // it's one in the morning
		T.World.Do(T.Jake, Door, Act::Burgle, 0);
		T.Play(Door);
		T.World.FindNpc(Family[0])->AwakeUntil = 0;
		Nearby Bedside; Bedside.Who = Family[0];
		T.World.FindPlayer(T.Jake)->Bonds[Family[0]].Love = 100;
		T.World.FindPlayer(T.Jake)->Bonds[Family[0]].Stage = static_cast<int>(Romance::Married);
		for (const bool bAwake : {false, true})
		{
			if (bAwake) { T.World.WakeUp(Family[0]); }
			for (const Choice& Next : T.World.Choices(T.Jake, Bedside)) { CHECK(Next.What < Act::Flirt || Next.What > Act::BreakUp); }
		}
		CHECK(!T.World.IsSleeping(Family[0]));
		T.World.FindPlayer(T.Jake)->Bonds.clear();
		T.World.FindNpc(Family[0])->AwakeUntil = 0;
		T.World.Spotted(T.Jake, Family[0]);
		CHECK(T.World.FindNpc(Family[0])->Memories.empty());
		T.World.FindNpc(Family[0])->AwakeUntil = T.World.Hour() + 3;
		T.World.Spotted(T.Jake, Family[0]);
		T.World.Spotted(T.Jake, Family[0]);
		CHECK(T.World.FindNpc(Family[0])->Memories.size() == 1);
		T.World.AdvanceHour();
		CHECK(T.World.WantedLevel(T.Jake) == 1 && !T.World.InCustody(T.Jake));
		T.World.AdvanceHour();
		CHECK(T.World.InCustody(T.Jake) && T.World.FindPlayer(T.Jake)->Inside == -1);
		CHECK(T.World.FindPlayer(T.Jake)->Charges[0].What == Crime::HomeBurglary);
	}
	{ // A friend lets you in. Stealing from them is theft, and only counts if you do it.
		Setup T;
		T.Begin();
		int House = 0;
		std::vector<PersonId> Family = T.World.MeetHousehold(House);
		while (!T.World.IsHome(Family[0]) || T.World.IsSleeping(Family[0])) { T.World.AdvanceHour(); T.World.FindNpc(Family[0])->Where = Place::City; }
		Nearby Door; Door.House = House;
		for (PersonId Who : Family) { T.World.FindNpc(Who)->Opinions[T.Jake].Trust = 30.f; }
		T.World.Do(T.Jake, Door, Act::Knock, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Inside == House && T.World.FindPlayer(T.Jake)->Invited == 1);
		T.World.Spotted(T.Jake, Family[0]);
		CHECK(T.World.FindNpc(Family[0])->Memories.empty());
		Nearby Room; Room.Item = 0;
		T.World.Do(T.Jake, Room, Act::TakeItem, 0);
		T.World.Spotted(T.Jake, Family[0]);
		CHECK(T.World.FindNpc(Family[0])->Memories.size() == 1 && T.World.Truth().back().What == Deed::Robbery);
	}
	{ // Letting a victim go is what separates the two kidnapping charges, and being caught with one is enough.
		Setup T;
		T.Begin();
		T.World.FindPlayer(T.Jake)->Lives = static_cast<int>(Home::Motel);
		T.World.FindPlayer(T.Jake)->Stashed = 9000;
		Nearby Tomas; Tomas.Who = T.Tomas;
		for (int Time = 0; Time < 50 && T.World.FindNpc(T.Tomas)->HeldBy == Nobody; ++Time) { T.World.FindNpc(T.Tomas)->Where = Place::City; T.World.Do(T.Jake, Tomas, Act::Kidnap, 0); }
		CHECK(T.World.FindNpc(T.Tomas)->HeldBy == T.Jake);
		CHECK(T.World.GetToKnow(T.Jake, T.Tomas) != "" && !T.Can(Tomas, Act::Kidnap));
		T.World.Arrest(T.Jake);
		CHECK(T.World.FindNpc(T.Tomas)->HeldBy == Nobody);
		CHECK(T.World.FindPlayer(T.Jake)->Charges.size() == 1 && T.World.FindPlayer(T.Jake)->Charges[0].What == Crime::Kidnapping);
	}
	{ // Nobody saw it, but a string of killings gets solved. One alone usually does not.
		int OneSolved = 0, ManySolved = 0, Scares = 0;
		for (unsigned Seed = 1; Seed <= 40; ++Seed)
		{
			for (int Victims : {1, 6})
			{
				Sim World(Seed);
				BuildStarterTown(World);
				const PersonId Me = World.AddPlayer("Player One");
				for (int House = 0; House < Victims; ++House) { World.Commit(Deed::Kill, Me, World.MeetHousehold(House * 7)[0], Place::City, {}); }
				WorldEvent Event;
				for (int Hour = 0; Hour < 24 * 14; ++Hour)
				{
					World.AdvanceHour();
					if (World.Direct(Event) && Event.What == WorldEvent::Kind::KillerScare) { ++Scares; CHECK(Victims == 6); }
				}
				if (World.WantedLevel(Me) > 0) { ++(Victims == 1 ? OneSolved : ManySolved); }
			}
		}
		std::printf("killings solved within 2 weeks: %d of 40 single, %d of 40 with six victims\n", OneSolved, ManySolved);
		CHECK(OneSolved < 20 && ManySolved > 30 && Scares >= 40);
	}
	{ // Love: it takes time and trust, both people have to want it, and a family needs looking after.
		Setup T;
		T.Begin();
		Nearby Dee; Dee.Who = T.Dee;
		T.World.FindPlayer(T.Jake)->Stashed = 20000;
		CHECK(T.Can(Dee, Act::Flirt) && !T.Can(Dee, Act::AskOut) && !T.Can(Dee, Act::SpendNight));
		T.World.FindNpc(T.Dee)->Opinions[T.Jake].Trust = 60.f;
		for (int Hour = 0; Hour < 24 * 30 && T.World.FindPlayer(T.Jake)->Bonds[T.Dee].Stage != static_cast<int>(Romance::Married); ++Hour)
		{
			T.World.AdvanceHour();
			for (Act What : {Act::Flirt, Act::AskOut, Act::GoOnDate, Act::Propose}) { T.World.Do(T.Jake, Dee, What, 0); }
		}
		CHECK(T.World.FindPlayer(T.Jake)->Bonds[T.Dee].Stage == static_cast<int>(Romance::Married));
		CHECK(BuildNpcPrompt(T.World, T.Dee, T.Jake).find("married") != std::string::npos);
		for (int Hour = 0; Hour < 24 * 30 && T.World.FindPlayer(T.Jake)->Babies.empty(); ++Hour) { T.World.AdvanceHour(); T.World.Do(T.Jake, Dee, Act::TryForBaby, 0); }
		CHECK(T.World.FindPlayer(T.Jake)->Babies.size() == 1);
		T.Wait(9 * 24);
		CHECK(T.World.FindPlayer(T.Jake)->Children.size() == 1 && T.World.FindPlayer(T.Jake)->Babies.empty());
		Nearby House;
		CHECK(T.Can(House, Act::FamilyTime));
		const int Money = T.World.FindPlayer(T.Jake)->Stashed;
		T.World.Do(T.Jake, Dee, Act::BreakUp, 0);
		CHECK(T.World.FindPlayer(T.Jake)->Stashed == Money - Money / 2);
		T.World.FindPlayer(T.Jake)->Stashed = 0;
		T.World.FindPlayer(T.Jake)->Carried = 0;
		for (int Hour = 0; Hour < 24 * 14; ++Hour) { T.World.AdvanceHour(); }
		CHECK(T.World.FindPlayer(T.Jake)->Children.empty()); // nobody looked after them
	}
	{ // Every mini-game can be won, lost and left to skill, and shows a proper question each round.
		for (int Kind = 0; Kind < static_cast<int>(Task::Count); ++Kind)
		{
			for (unsigned Seed = 1; Seed <= 150; ++Seed)
			{
				MiniGame Game(static_cast<Task>(Kind), Seed);
				if (Game.What == Task::Lesson || Game.What == Task::Exam) { Game.Subject = 1 + static_cast<int>(Seed) % (static_cast<int>(Course::Count) - 1); }
				for (Game.Round = 0; Game.Round < 4; ++Game.Round)
				{
					const GameBoard Board = BoardOf(Game);
					CHECK(!Board.Title.empty() && !Board.Prompt.empty() && Board.Style == StyleOf(Game.What));
					if (Board.Style == GameStyle::Pick)
					{
						CHECK(Board.Options.size() >= 3 && Board.Options.size() <= 6 && Board.Answer >= 0 && Board.Answer < static_cast<int>(Board.Options.size()));
						for (size_t A = 0; A < Board.Options.size(); ++A) { for (size_t B = A + 1; B < Board.Options.size(); ++B) { CHECK(Board.Options[A] != Board.Options[B]); } }
					}
					if (Board.Style == GameStyle::Meter)
					{
						CHECK(Board.Low > 0.f && Board.High < 1.f && Board.Low < Board.High);
						const float At = MeterAt(Game, BestMove(Game).Value);
						CHECK(At > Board.Low && At < Board.High);
					}
				}
			}
		}
	}
	{ // Each job has its own task, once an hour, only on shift. Doing it well pays more than doing it badly.
		int Paid[2] = {0, 0};
		for (int Work = 0; Work < static_cast<int>(Workplaces().size()); ++Work)
		{
			for (const bool bWell : {true, false})
			{
				Setup T;
				T.Begin();
				while (T.World.Hour() % 24 != 16) { T.World.AdvanceHour(); }
				Nearby Here; Here.Work = Work;
				Player& Me = *T.World.FindPlayer(T.Jake);
				Me.Employer = Work;
				Me.Stashed = 0;
				CHECK(!T.Can(Here, Act::WorkTask));
				T.World.Do(T.Jake, Here, Act::StartShift, 0);
				CHECK(T.Can(Here, Act::WorkTask));
				T.World.Do(T.Jake, Here, Act::WorkTask, 0);
				CHECK(T.World.GameOf(T.Jake) && !IsCrimeTask(T.World.GameOf(T.Jake)->What) && !T.Can(Here, Act::EndShift));
				CHECK(!T.Play(Here, bWell).empty());
				CHECK(!T.World.GameOf(T.Jake) && !T.Can(Here, Act::WorkTask));
				Paid[bWell ? 0 : 1] += Me.Stashed;
				CHECK(!bWell || Me.Stashed * 10 >= T.World.Wage(T.Jake) * 4);
				T.World.AdvanceHour();
				CHECK(T.Can(Here, Act::WorkTask));
				T.World.Do(T.Jake, Here, Act::WorkTask, 0);
				T.World.Do(T.Jake, Here, Act::LetSkillDecide, 0);
				CHECK(!T.World.GameOf(T.Jake));
			}
		}
		CHECK(Paid[1] * 3 < Paid[0]);
	}
	{ // Loot: each place pays about what it should, never the same thing twice in a day, and never empty forever.
		const char* const Names[] = {"trash", "dumpster", "mailbox", "car", "wallet"};
		int Seen[static_cast<int>(Rarity::Count)] = {}, Kinds[static_cast<int>(Rarity::Count)] = {};
		for (const ThingFacts& Next : Things()) { ++Kinds[static_cast<int>(Next.Tier)]; }
		for (int Kind = 0; Kind < 5; ++Kind)
		{
			int Worth = 0, Empty = 0, Kits = 0;
			for (int Number = 0; Number < 4000; ++Number)
			{
				const Haul Found = Sim::HaulOf(static_cast<StashKind>(Kind), Number * 7919, 3);
				const Haul Again = Sim::HaulOf(static_cast<StashKind>(Kind), Number * 7919, 3);
				CHECK(Found.Cash == Again.Cash && Found.Things == Again.Things);
				Worth += Found.Cash;
				Empty += Found.Cash == 0 && Found.Things.empty();
				Kits += std::count(Found.Things.begin(), Found.Things.end(), ThingCalled("a bandage")) > 0;
				for (int Thing : Found.Things) { Worth += Things()[static_cast<size_t>(Thing)].Value; ++Seen[static_cast<int>(Things()[static_cast<size_t>(Thing)].Tier)]; }
			}
			std::printf("%s: worth $%d on average, empty %d%% of the time\n", Names[Kind], Worth / 4000, Empty / 40);
			CHECK(Worth / 4000 < 100 && Empty < 3400);
			CHECK(static_cast<StashKind>(Kind) == StashKind::Car ? Kits > 380 && Kits < 580 : Kits == 0); // some cars have a first-aid kit
		}
		std::printf("street finds: %d common, %d uncommon, %d rare, %d very rare\n", Seen[0], Seen[1], Seen[2], Seen[3]);
		for (int Tier = 1; Tier < static_cast<int>(Rarity::Count); ++Tier) { CHECK(Seen[Tier] > 0 && Seen[Tier] * Kinds[Tier - 1] < Seen[Tier - 1] * Kinds[Tier]); } // the rarer a kind is, the less of it turns up
		Setup T;
		T.Begin();
		int Dry = 0, Longest = 0;
		for (int Number = 0; Number < 200; ++Number)
		{
			Nearby Here; Here.Stash = Number; Here.StashOf = StashKind::Trash;
			CHECK(T.Can(Here, Act::SearchStash));
			const std::string Text = T.World.Do(T.Jake, Here, Act::SearchStash, Number);
			CHECK(!T.Can(Here, Act::SearchStash));
			Dry = Text == "Nothing worth keeping." ? Dry + 1 : 0;
			Longest = std::max(Longest, Dry);
			CHECK(T.World.BagRoom(T.Jake) >= 0);
		}
		CHECK(Longest == 3);
		CHECK(T.World.Truth().empty()); // trash is nobody's
		for (int Hour = 0; Hour < 72; ++Hour) { T.World.AdvanceHour(); }
T.World.FindPlayer(T.Jake)->Asleep = 0; // three days without a bed
		Nearby First; First.Stash = 0; First.StashOf = StashKind::Trash;
		CHECK(T.Can(First, Act::SearchStash));
	}
	{ // Breaking into a car is a crime people can see. It is theft, and doesn't count as robbing the store.
		Setup T;
		T.Begin();
		T.World.DoBusiness(T.Jake, T.Nix);
		T.World.DoBusiness(T.Jake, T.Nix);
		CHECK(T.World.Gigs().size() == 1 && T.World.Gigs()[0].Kind == GigKind::Rob);
		for (int Number = 0; Number < 12; ++Number)
		{
			Nearby Here; Here.Stash = Number; Here.StashOf = StashKind::Car; Here.Witnesses = {T.Ruiz};
			T.World.Do(T.Jake, Here, Act::StealStash, Number);
			T.Play(Here, Number % 2 == 0);
			CHECK(!T.Can(Here, Act::StealStash));
		}
		CHECK(T.World.Truth().size() == 12 && T.World.Gigs()[0].State == GigState::Taken);
		CHECK(T.World.ReactTo(T.Ruiz, T.Jake) == Reaction::Arrest);
		CHECK(!T.World.FindPlayer(T.Jake)->Bag.empty());
		T.World.Arrest(T.Jake);
		CHECK(T.World.FindPlayer(T.Jake)->Bag.empty() && T.World.FindPlayer(T.Jake)->Charges[0].What == Crime::Theft);
	}
	{ // A lost wallet: keep it, or make a friend.
		Setup T;
		T.Begin();
		Nearby Here; Here.Stash = 5; Here.StashOf = StashKind::Wallet;
		CHECK(T.Can(Here, Act::StealStash) && T.Can(Here, Act::ReturnWallet));
		T.World.Do(T.Jake, Here, Act::ReturnWallet, 5);
		CHECK(T.World.OpinionOf(T.World.MeetHousehold(5)[0], T.Jake).Trust > 0.f && !T.Can(Here, Act::StealStash));
		Here.Stash = 6;
		T.World.FindPlayer(T.Jake)->Carried = 0;
		T.World.Do(T.Jake, Here, Act::StealStash, 6);
		CHECK(T.World.FindPlayer(T.Jake)->Carried >= 15 && !T.Can(Here, Act::ReturnWallet));
	}
	{ // Pockets: done well nobody knows. Done badly the victim does. Then the goods need a buyer who doesn't ask.
		Setup T;
		T.Begin();
		Nearby Tomas; Tomas.Who = T.Tomas; Tomas.Witnesses = {T.Tomas};
		T.World.Do(T.Jake, Tomas, Act::PickPocket, 0);
		T.Play(Tomas);
		CHECK(T.World.FindPlayer(T.Jake)->Carried >= 6 && T.World.FindNpc(T.Tomas)->Memories.empty() && !T.Can(Tomas, Act::PickPocket));
		Nearby Dee; Dee.Who = T.Dee;
		T.World.Do(T.Jake, Dee, Act::PickPocket, 0);
		T.Play(Dee, false);
		CHECK(T.World.FindNpc(T.Dee)->Memories.size() == 1 && T.World.OpinionOf(T.Dee, T.Jake).Trust < 0.f);
		Player& Me = *T.World.FindPlayer(T.Jake);
		Me.Carried = 0;
		Me.Bag.clear();
		Me.Bag[ThingCalled("a laptop")] = {1, 180};
		Me.Bag[ThingCalled("a wrapped sandwich")] = {1, 0};
		Me.Hunger = 50;
		Nearby Sal; Sal.Who = T.Sal;
		Nearby Marcus; Marcus.Who = T.Marcus;
		CHECK(T.Can(Sal, Act::SellThings) && !T.Can(Marcus, Act::SellThings));
		T.World.Do(T.Jake, Sal, Act::SellThings, 0);
		CHECK(Me.Carried >= 90 && Me.Carried < 180 && Me.Bag.size() == 1 && !T.Can(Sal, Act::SellThings));
		T.World.Do(T.Jake, Sal, Act::UseThing, ThingCalled("a wrapped sandwich"));
		CHECK(Me.Hunger == 20 && Me.Bag.empty());
	}
	{ // The alarm can be shut off at the panel, until somebody has called it in. A botched lock is heard.
		int House = 0;
		while (!Sim::LookUpHouse(House).Alarm) { ++House; }
		for (const bool bWell : {true, false})
		{
			Setup T;
			T.Begin();
			for (PersonId Who : T.World.MeetHousehold(House)) { T.World.FindNpc(Who)->Where = Place::Motel; } // nobody home
			Nearby Door; Door.House = House;
			T.World.Do(T.Jake, Door, Act::Burgle, 0);
			T.Play(Door);
			CHECK(T.World.FindPlayer(T.Jake)->AlarmHour > 0);
			Nearby Hall; Hall.AtDoor = true;
			T.World.Do(T.Jake, Hall, Act::ShutAlarm, 0);
			T.Play(Hall, bWell);
			CHECK((T.World.FindPlayer(T.Jake)->AlarmHour == 0) == bWell && !T.Can(Hall, Act::ShutAlarm));
		}
		Setup T;
		T.Begin();
		std::vector<PersonId> Family = T.World.MeetHousehold(House);
		while (!T.World.IsHome(Family[0]) || T.World.IsSleeping(Family[0])) { T.World.AdvanceHour(); T.World.FindNpc(Family[0])->Where = Place::City; }
		Nearby Door; Door.House = House;
		T.World.Do(T.Jake, Door, Act::Burgle, 0);
		T.Play(Door, false);
		CHECK(T.World.FindPlayer(T.Jake)->Inside == -1 && T.World.FindNpc(Family[0])->Memories.size() == 1);
		T.World.Do(T.Jake, Door, Act::Burgle, 0);
		CHECK(!T.World.GameOf(T.Jake)); // jammed for now
	}
	{ // Feelings add up to a mood, the reasons are listed, and a good mood teaches you faster than a bad one.
		Setup T;
		T.Begin();
		CHECK(T.World.BandOf(T.Jake) == MoodBand::Fine);
		int Sum = 50;
		T.Me().Hunger = 90; T.Me().Bored = 75;
		for (const MoodPart& Part : T.World.MoodParts(T.Jake)) { CHECK(!Part.Text.empty() && Part.Change != 0); Sum += Part.Change; }
		CHECK(Sum == T.World.MoodOf(T.Jake) && T.World.MoodParts(T.Jake)[0].Text == "Very hungry");
		T.World.AdvanceHour();
		CHECK(T.World.BandOf(T.Jake) < MoodBand::Fine);
		int Learned[2] = {0, 0};
		for (int Mood : {0, 4})
		{
			Setup U;
			U.Begin();
			U.Me().LastMood = Mood;
			for (int Time = 0; Time < 20; ++Time) { U.World.Commit(Deed::Hurt, U.Jake, U.Marcus, Place::City, {}); }
			Learned[Mood ? 1 : 0] = U.Me().Practice[static_cast<int>(Skill::Fighting)];
		}
		CHECK(Learned[1] > Learned[0] * 3 / 2);
	}
	{ // Wants: a dream, two for the day and one for the worst feeling. Doing one feels good, and the next day brings new ones.
		Setup T;
		T.Begin();
		T.World.AdvanceHour();
		CHECK(T.World.WantsOf(T.Jake).size() == 3);
		const Want Before = T.Me().Wants[1];
		T.Me().Hunger = 80;
		T.World.AdvanceHour();
		CHECK(T.World.WantsOf(T.Jake).size() == 4 && T.World.WantsOf(T.Jake)[0].Text == "Get something to eat");
		Nearby Diner; Diner.Spot = 4;
		T.Me().Carried = 20;
		T.Go(Diner, Act::Eat);
		CHECK(T.Me().Wants[3].Kind == -1 && T.Me().Feats[static_cast<int>(Feat::WantsDone)] == 1 && T.Me().Carried == 6);
		Nearby Nowhere;
		T.Go(Nowhere, Act::DropWant, 1);
		CHECK(T.Me().Wants[1].Kind == -1);
		std::set<int> Seen;
		for (int Day = 0; Day < 20; ++Day) { T.Wait(24); Seen.insert(T.Me().Wants[1].Kind); }
		CHECK(Seen.size() >= 4 && Before.Kind >= 0);
		// Every dream can come true, and pays a point for the skill tree.
		T.Me().Wants[0].Kind = static_cast<int>(WantKind::SaveUp);
		T.Me().Stashed = 1000000;
		const int Points = PerkPointsOf(T.Me());
		T.World.AdvanceHour();
		CHECK(T.Me().Feats[static_cast<int>(Feat::DreamsDone)] == 1 && PerkPointsOf(T.Me()) == Points + 1 && T.Me().Wants[0].Kind >= FirstDream);
	}
	{ // Rides: one to every place that is a long walk, never to where you already are.
		Setup T;
		T.Begin();
		Nearby Downtown;
		std::map<std::string, int> Rides;
		const auto Look = [&](const Nearby& From) { Rides.clear(); for (const Choice& Next : T.World.Choices(T.Jake, From)) { if (Next.What == Act::Ride) { CHECK(Rides.emplace(Next.Label, Next.Extra).second); } } };
		Look(Downtown);
		CHECK(Rides.count("Get a ride to the lumber mill ($6)") && Rides.count("Get a ride to the hospital ($6)") && Rides.count("Get a ride to the technical college ($6)") && !Rides.count("Get a ride to the diner ($6)"));
		for (const auto& Next : Rides)
		{
			float X = 1.f, Y = 1.f;
			int House = -1;
			CHECK(T.World.RideTo(T.Jake, Next.second, X, Y, House) && House == -1 && X != 1.f);
		}
		Nearby Mill; Mill.Work = 13;
		Look(Mill);
		CHECK(!Rides.count("Get a ride to the lumber mill ($6)"));
		T.Me().Employer = 7;
		Look(Downtown);
		CHECK(Rides.count("Get a ride to work ($6)") && !Rides.count("Get a ride to the hospital ($6)"));
	}
	{ // Weather: winter is dangerous without a coat, a roof stops it, and it all comes from the clock.
		int Coldest = 200, Hottest = -200;
		for (int Hour = 0; Hour < 24 * DaysPerSeason * 4; ++Hour) { Coldest = std::min(Coldest, TemperatureAt(Hour)); Hottest = std::max(Hottest, TemperatureAt(Hour)); CHECK(!WeatherText(Hour).empty()); }
		CHECK(Coldest < 5 && Coldest > -25 && Hottest > 78 && Hottest < 95 && SeasonAt(0) == Season::Summer);
		int Froze[3] = {0, 0, 0};
		for (int Way = 0; Way < 3; ++Way)
		{
			Setup T;
			T.Begin();
			while (SeasonAt(T.World.Hour()) != Season::Winter) { T.World.AdvanceHour(); }
			T.Me().Coat = Way == 1;
			T.Me().Cold = 0;
			T.World.NoteRoof(T.Jake, Way == 2);
			while (T.Me().Cold < 100 && Froze[Way] < 60) { T.World.AdvanceHour(); T.Me().Asleep = T.Me().Tired = T.Me().Hunger = 0; ++Froze[Way]; }
		}
		std::printf("winter: freezing after %d hours outside, %d with a coat\n", Froze[0], Froze[1]);
		CHECK(Froze[0] >= 5 && Froze[0] < 20 && Froze[1] > Froze[0] + 6 && Froze[2] == 60);
	}
	{ // A place of your own: groceries, cooking, bills that cut the power, furniture, a closet, and being robbed.
		Setup T;
		T.Begin();
		Player& P = T.Me();
		P.Stashed = 5000; P.Employer = 0; P.LastWorked = 100000;
		Nearby Flat; Flat.Spot = 2;
		Nearby Store; Store.Spot = 0;
		Nearby Furniture; Furniture.Spot = 8;
		T.Go(Flat, Act::Rent);
		CHECK(P.Stashed == 4600 && P.Lives == static_cast<int>(Home::Apartment));
		T.Go(Store, Act::Buy, static_cast<int>(Ware::Groceries));
		CHECK(P.Groceries == 6 && P.Stashed == 4576);
		const int Bare = T.World.ComfortOf(T.Jake);
		for (int Index = 0; Index < static_cast<int>(Fixture::Count); ++Index) { CHECK(!T.Go(Furniture, Act::Buy, FirstFixture + Index).empty()); CHECK(Owns(P, static_cast<Fixture>(Index))); }
		CHECK(T.World.ComfortOf(T.Jake) > Bare + 50 && !T.Can(Furniture, Act::Buy));
		T.Go(Flat, Act::GoIn);
		Nearby Kitchen; Kitchen.At = Corner::Kitchen;
		Nearby Bed; Bed.At = Corner::Bed;
		Nearby Bath; Bath.At = Corner::Bath;
		CHECK(T.Can(Kitchen, Act::Cook) && !T.Can(Kitchen, Act::Sleep) && T.Can(Bed, Act::Sleep) && T.Can(Bath, Act::Wash));
		P.Hunger = 80;
		T.DoAndPlay(Kitchen, Act::Cook);
		CHECK(P.Hunger < 10 && P.Groceries == 5);
		P.Grime = 80;
		T.Go(Bath, Act::Wash);
		CHECK(P.Grime == 0);
		P.Bag[ThingCalled("a laptop")] = {1, 180};
		T.Go(Bed, Act::StoreThings);
		CHECK(P.Bag.empty() && P.Locker.size() == 1);
		T.Go(Bed, Act::FetchThings);
		CHECK(P.Bag.size() == 1 && P.Locker.empty() && P.Bag.begin()->second.Value == 180);
		T.Wait(24 * 8);
		CHECK(P.Bills == 28 && !P.PowerOff);
		T.Wait(72);
		CHECK(P.PowerOff && !T.Can(Kitchen, Act::Cook) && T.Can(Kitchen, Act::Eat));
		T.Go(Kitchen, Act::PayBills);
		CHECK(!P.PowerOff && P.Bills == 0);
		T.World.StepOutside(T.Jake);
		T.Go(Bed, Act::StoreThings);
		P.Stashed = 100000;
		int Days = 0;
		while (Owns(P, Fixture::Television) && Days < 400) { T.Wait(24); if (P.Bills) { P.Bills = 0; } ++Days; }
		CHECK(Days > 3 && Days < 400); // it takes a while, but it happens
	}
	{ // Whole jobs: three steps make something, that fills the town's shelves, and good work gets you promoted.
		Setup T;
		T.Begin();
		Player& P = T.Me();
		Nearby Plant; Plant.Work = 4;
		P.Practice[static_cast<int>(Skill::Work)] = 80;
		CHECK(T.Go(Plant, Act::Apply, 4).find("furnace hand") != std::string::npos);
		CHECK(T.World.SupplyOf(4) == 45 && T.World.PriceAt(4, 100) == 100);
		for (int Hour = 0; Hour < 24 * 14; ++Hour)
		{
			if (P.OnShift == 0) { T.Go(Plant, Act::StartShift); }
			if (P.OnShift) { T.DoAndPlay(Plant, Act::WorkTask); }
			T.Wait(1);
		}
		CHECK(P.Rank >= 1 && P.Feats[static_cast<int>(Feat::Batches)] >= 20 && P.Standing > 50);
		CHECK(T.World.SupplyOf(4) > 70 && T.World.PriceAt(4, 100) == 90);
		// Bad work costs you the job in the end.
		Setup U;
		U.Begin();
		Nearby Store; Store.Work = 0;
		U.Go(Store, Act::Apply, 0);
		int Hours = 0;
		for (; Hours < 24 * 20 && U.Me().Employer == 0; ++Hours) { if (U.Me().OnShift == 0) { U.Go(Store, Act::StartShift); } if (U.Me().OnShift) { U.DoAndPlay(Store, Act::WorkTask, 0, false); } U.Wait(1); }
		CHECK(U.Me().Employer == -1 && Hours > 24);
	}
	{ // College: tuition, classes, an exam you can fail, and a job at the end of it.
		for (int Index = 1; Index < static_cast<int>(Course::Count); ++Index)
		{
			Setup T;
			T.Begin();
			Player& P = T.Me();
			P.Traits[static_cast<int>(Base::Smarts)] = 5;
			P.Stashed = 6000;
			P.Practice[static_cast<int>(Skill::Work)] = 100;
			const CourseFacts& Facts = FactsOf(static_cast<Course>(Index));
			int Leads = -1;
			for (int Work = 0; Work < static_cast<int>(Workplaces().size()); ++Work) { if (Workplaces()[static_cast<size_t>(Work)].Needs == static_cast<Course>(Index)) { Leads = Work; } }
			Nearby Job; Job.Work = Leads;
			if (Leads >= 0) { T.Go(Job, Act::Apply, Leads); CHECK(P.Employer == -1); }
			Nearby College; College.Spot = static_cast<int>(Spots().size()) - 1;
			T.Go(College, Act::Enroll, Index);
			CHECK(P.Studying == Index && P.Stashed == 6000 - Facts.Tuition);
			int Days = 0;
			for (int Hour = 0; Hour < 24 * 40 && P.Studying; ++Hour)
			{
				if (T.Can(College, Act::GoToClass)) { T.DoAndPlay(College, Act::GoToClass); }
				else if (T.Can(College, Act::SitExam)) { T.DoAndPlay(College, Act::SitExam); }
				T.Wait(1);
				Days = Hour / 24;
			}
			CHECK(HasDegree(P, static_cast<Course>(Index)) && P.Stashed == 6000 - Facts.Terms * Facts.Tuition && P.Loan == 0);
			std::printf("%s: %d days and $%d\n", Facts.Name, Days + 1, Facts.Terms * Facts.Tuition);
			if (Leads >= 0) { T.Go(Job, Act::Apply, Leads); CHECK(P.Employer == Leads); }
		}
		Setup T; // on a loan, badly, with a record
		T.Begin();
		T.Me().Felonies = 1;
		T.Me().Traits[static_cast<int>(Base::Smarts)] = 3;
		Nearby College; College.Spot = static_cast<int>(Spots().size()) - 1;
		T.Go(College, Act::Enroll, 100 + static_cast<int>(Course::PoliceAcademy));
		CHECK(T.Me().Studying == 0);
		T.Go(College, Act::Enroll, 100 + static_cast<int>(Course::FireSchool));
		CHECK(T.Me().Studying == static_cast<int>(Course::FireSchool) && T.Me().Loan == 400);
		for (int Time = 0; Time < 3; ++Time) { T.DoAndPlay(College, Act::GoToClass, 0, false); T.Wait(24); }
		T.DoAndPlay(College, Act::SitExam, 0, false);
		CHECK(T.Me().Degrees == 0 && T.Can(College, Act::GoToClass)); // one more class, then again
		T.Go(College, Act::DropOut);
		T.Me().Stashed = 500;
		T.Wait(24 * 20);
		CHECK(T.Me().Loan == 0 && T.Me().Stashed == 100);
	}
	{ // Farms: milk twice a day, steers to market, potatoes before winter. Leave them alone and you lose it all.
		Setup T;
		T.Begin();
		Player& P = T.Me();
		P.Stashed = 20000;
		Nearby Dairy; Dairy.Work = 10;
		T.Go(Dairy, Act::LeaseFarm, 0);
		CHECK(P.Farms.size() == 1 && P.Stashed == 19400 && !T.Can(Dairy, Act::FarmChore));
		T.Go(Dairy, Act::BuyStock, 0 + 10 * 6);
		CHECK(T.Me().Farms[0].Stock == 0); // only what's on offer
		for (int Cow = 0; Cow < 4; ++Cow) { T.Go(Dairy, Act::BuyStock, 10); }
		CHECK(P.Farms[0].Stock == 4);
		const int Before = P.Stashed;
		for (int Hour = 0; Hour < 24 * 7; ++Hour) { for (int Chore = 0; Chore < 3; ++Chore) { T.DoAndPlay(Dairy, Act::FarmChore, Chore); } T.Wait(1); }
		const int Week = P.Stashed - Before;
		std::printf("dairy farm: 4 cows clear $%d a week\n", Week);
		CHECK(Week > 300 && Week < 1200 && P.Farms[0].Stock == 4 && P.Farms[0].Care > 85);
		T.Wait(24 * 8);
		CHECK(P.Farms[0].Stock < 4 && P.Farms[0].Care < 20);

		Nearby Beef; Beef.Work = 11;
		T.Go(Beef, Act::LeaseFarm, 1);
		for (int Head = 0; Head < 4; ++Head) { T.Go(Beef, Act::BuyStock, 11); }
		CHECK(P.Farms[1].Stock == 4 && P.Farms[1].Weight == 600);
		int Days = 0;
		for (; Days < 30 && P.Farms[1].Weight < 1100; ++Days) { for (int Hour = 0; Hour < 24; ++Hour) { for (int Chore : {10, 11}) { T.DoAndPlay(Beef, Act::FarmChore, Chore); } T.Wait(1); } }
		CHECK(Days >= 8 && Days < 14);
		const int Poor = P.Stashed;
		T.DoAndPlay(Beef, Act::FarmChore, 12);
		std::printf("cattle farm: 4 steers sell for $%d after %d days, bought for $5200\n", P.Stashed - Poor, Days);
		CHECK(P.Stashed - Poor > 7000 && P.Farms[1].Stock == 0 && P.Feats[static_cast<int>(Feat::HerdSold)] == 1);

		Setup U;
		U.Begin();
		U.Me().Stashed = 5000;
		Nearby Field; Field.Work = 12;
		U.Go(Field, Act::LeaseFarm, 2);
		for (int Plot = 0; Plot < 5; ++Plot) { U.Go(Field, Act::BuyStock, 12); }
		U.DoAndPlay(Field, Act::FarmChore, 20);
		CHECK(U.Me().Farms[0].Stock == 5 && U.Me().Farms[0].Weight == 1 && !U.Can(Field, Act::BuyStock));
		int Grown = 0;
		for (; Grown < 20 && U.Me().Farms[0].Weight < 100; ++Grown) { U.DoAndPlay(Field, Act::FarmChore, 21); U.Wait(24); }
		CHECK(Grown >= 8 && Grown <= 11);
		const int Seeded = U.Me().Stashed;
		U.DoAndPlay(Field, Act::FarmChore, 22);
		std::printf("potato farm: 5 plots sell for $%d after %d days, seeded for $1200\n", U.Me().Stashed - Seeded, Grown);
		CHECK(U.Me().Stashed - Seeded > 2500);
		U.Me().Farms[0].Stock = 5; U.Me().Farms[0].Weight = 50;
		while (SeasonAt(U.World.Hour()) != Season::Winter) { U.Wait(1); U.Me().Farms[0].Weight = std::min(60, U.Me().Farms[0].Weight); }
		U.Wait(24);
		CHECK(U.Me().Farms[0].Stock == 0 && !U.Can(Field, Act::BuyStock));
		U.Me().Stashed = U.Me().Carried = 0;
		U.Wait(24 * 5);
		CHECK(U.Me().Farms.empty()); // four days behind on the rent
	}
	{ // Trees fall once, become logs, boards or money, and grow back only if you plant them.
		Setup T;
		T.Begin();
		Player& P = T.Me();
		CHECK(Sim::LandNumber(0.f, 0.f) >= 0 && Sim::LandNumber(0.f, 0.f) != Sim::LandNumber(100.f, 0.f) && Sim::LandNumber(0.f, 100.f) != Sim::LandNumber(100.f, 0.f));
		float BackX = 0.f, BackY = 0.f;
		Sim::LandSpot(Sim::LandNumber(-188500.f, 97400.f), BackX, BackY);
		CHECK(BackX == -188500.f && BackY == 97400.f);
		CHECK(Sim::LandNumber(500000.f, 0.f) == -1 && Sim::LandNumber(0.f, 260000.f) == -1 && Sim::LandNumber(-188500.f, -97500.f) >= 0 && Sim::LandNumber(148600.f, 135600.f) >= 0);
		CHECK(Sim::LandNumber(1234.f, -4321.f) == Sim::LandNumber(1230.f, -4290.f));
		Nearby Tree; Tree.Tree = Sim::LandNumber(5000.f, 9000.f);
		CHECK(!T.Can(Tree, Act::ChopTree));
		P.Bag[ThingCalled("an axe")] = {1, 0};
		P.Bag[ThingCalled("a sapling")] = {1, 0};
		T.DoAndPlay(Tree, Act::ChopTree);
		CHECK(P.Logs == 4 && T.World.TreeState(Tree.Tree) == 1 && !T.Can(Tree, Act::ChopTree) && T.World.Truth().empty());
		T.Go(Tree, Act::PlantTree);
		CHECK(T.World.TreeState(Tree.Tree) == 2 && P.Bag.size() == 1);
		Nearby Yard = Tree; Yard.Tree = Sim::LandNumber(5000.f, 8000.f); Yard.Yard = true; Yard.Witnesses = {T.Ruiz};
		T.DoAndPlay(Yard, Act::ChopTree);
		CHECK(P.Logs == 8 && T.World.ReactTo(T.Ruiz, T.Jake) == Reaction::Arrest);
		Nearby Mill; Mill.Work = 13;
		P.Carried = 100;
		T.Go(Mill, Act::SawLogs);
		CHECK(P.Boards == 48 && P.Logs == 0 && P.Carried == 84);
		T.Go(Mill, Act::SellBoards);
		CHECK(P.Boards == 0 && P.Carried == 228);
		T.Wait(24 * 15);
		CHECK(T.World.TreeState(Tree.Tree) == 0 && T.World.TreeState(Yard.Tree) == 1);
	}
	{ // Digging: what comes out has to go somewhere, holes have a bottom, and a hole keeps a secret even after loading.
		Setup T;
		T.Begin();
		Player& P = T.Me();
		Nearby Here; Here.Ground = Sim::LandNumber(4000.f, 4000.f);
		Nearby There; There.Ground = Sim::LandNumber(4200.f, 4000.f);
		CHECK(!T.Can(Here, Act::DigGround));
		P.Bag[ThingCalled("a shovel")] = {1, 0};
		for (int Time = 0; Time < 8; ++Time) { T.Go(Here, Act::DigGround); }
		CHECK(T.World.GroundAt(Here.Ground) == -8 && P.Earth == 8 && !T.Can(Here, Act::DigGround));
		for (int Time = 0; Time < 8; ++Time) { T.Go(There, Act::RaiseGround); P.Tired = 0; }
		CHECK(T.World.GroundAt(There.Ground) == 8 && P.Earth == 0);
		for (int Time = 0; Time < 8; ++Time) { T.Go(Here, Act::DigGround); }
		CHECK(T.World.GroundAt(Here.Ground) == -12);
		P.Bag.erase(ThingCalled("an old coin"));
		P.Bag[ThingCalled("a gold watch")] = {1, 380};
		P.Carried = 900; P.Goods[1] = 30; P.Bagged[0] = 4; P.BagGrade[0] = 100;
		T.Go(Here, Act::BuryBag);
		CHECK(P.Carried == 0 && P.Goods[1] == 0 && P.Bagged[0] == 0 && P.Bag.size() == 1 && T.Can(Here, Act::DigUpBag) && !T.Can(There, Act::DigUpBag));
		Sim Loaded;
		CHECK(Loaded.Load(T.World.Save()) && Loaded.Save() == T.World.Save());
		T.Go(Here, Act::DigUpBag);
		CHECK(P.Carried == 900 && P.Goods[1] == 30 && P.Bagged[0] == 4 && P.BagGrade[0] == 100 && P.Bag.size() == 2 && !T.Can(Here, Act::DigUpBag));
		// Good bags stay good underground and in the closet, whatever you weigh out in the meantime.
		T.Go(Here, Act::BuryBag);
		P.Bagged[0] = 4; P.BagGrade[0] = 0;
		CHECK(Loaded.Load(T.World.Save()) && Loaded.Save() == T.World.Save());
		T.Go(Here, Act::DigUpBag);
		CHECK(P.Bagged[0] == 8 && P.BagGrade[0] == 50);
		Nearby Home;
		P.Inside = Sim::HomeInside(P.Lives);
		P.BagGrade[0] = 90;
		T.Go(Home, Act::HideGoods);
		P.Bagged[0] = 8; P.BagGrade[0] = 10;
		T.Go(Home, Act::HideGoods);
		P.Bagged[0] = 16; P.BagGrade[0] = 100;
		T.Go(Home, Act::TakeGoods);
		CHECK(P.Bagged[0] == 32 && P.BagGrade[0] == 75 && P.BagsHidden[0] == 0);
	}
	{ // Extortion: it pays while they're scared, it wears off, and the ones who aren't scared call it in.
		Setup T;
		T.Begin();
		Player& P = T.Me();
		Nearby Tomas; Tomas.Who = T.Tomas;
		T.DoAndPlay(Tomas, Act::DemandMoney);
		CHECK(P.Rackets.count(T.Tomas) == 1 && P.Carried > 20 && !T.Can(Tomas, Act::DemandMoney) && !T.Can(Tomas, Act::CollectMoney));
		CHECK(T.World.ReactTo(T.Tomas, T.Jake) == Reaction::Refuse); // no point in running
		CHECK(T.World.CardOf(T.Jake, T.Tomas).About.find("pays you") != std::string::npos);
		int Paid = 0;
		for (int Day = 0; Day < 60 && P.Rackets.count(T.Tomas); ++Day) { T.Wait(24); if (T.Can(Tomas, Act::CollectMoney)) { const int Had = P.Carried; T.Go(Tomas, Act::CollectMoney); Paid += P.Carried > Had; } }
		CHECK(Paid >= 2 && Paid < 12 && P.Rackets.empty());
		Setup U;
		U.Begin();
		Nearby Dee; Dee.Who = U.Dee;
		U.DoAndPlay(Dee, Act::DemandMoney, 0, false);
		CHECK(U.Me().Rackets.empty());
		U.World.AdvanceHour();
		CHECK(U.World.WantedLevel(U.Jake) == 1);
		U.World.Arrest(U.Jake);
		CHECK(U.Me().Charges.size() == 1 && U.Me().Charges[0].What == Crime::Extortion);
	}
	{ // Contracts: trusted people only. Follow first, then do it with nobody around, then get paid.
		Setup T;
		T.Begin();
		Player& P = T.Me();
		P.Practice[static_cast<int>(Skill::Sneaking)] = 200;
		T.World.FindNpc(T.Sal)->Work.clear();
		T.World.FindNpc(T.Sal)->Opinions[T.Jake].Trust = 60.f;
		Nearby Sal; Sal.Who = T.Sal;
		for (int Time = 0; Time < 200 && (T.World.Gigs().empty() || T.World.Gigs()[0].Kind != GigKind::Kill); ++Time) { T.Go(Sal, Act::Business); if (!T.World.Gigs().empty() && T.World.Gigs()[0].Kind != GigKind::Kill) { T.Wait(6); T.World.FindNpc(T.Sal)->Work.clear(); } }
		CHECK(T.World.Gigs().size() == 1 && T.World.Gigs()[0].Kind == GigKind::Kill);
		T.Go(Sal, Act::Business);
		Nearby Mark; Mark.Who = T.World.Gigs()[0].Target;
		CHECK(T.World.Gigs()[0].State == GigState::Taken && T.Can(Mark, Act::FollowTarget) && !T.Can(Mark, Act::StrikeTarget));
		T.DoAndPlay(Mark, Act::FollowTarget);
		CHECK(T.Can(Mark, Act::StrikeTarget));
		Sim Loaded;
		CHECK(Loaded.Load(T.World.Save()) && Loaded.Gigs()[0].Studied == 1);
		T.DoAndPlay(Mark, Act::StrikeTarget);
		CHECK(!T.World.FindNpc(Mark.Who)->Alive && T.World.Gigs()[0].State == GigState::Done && T.World.WantedLevel(T.Jake) == 0);
		T.Go(Sal, Act::Business);
		CHECK(P.Carried >= 1500 && P.Feats[static_cast<int>(Feat::Contracts)] == 1);
	}
	{ // Flipping: buy a wreck, fix it, sell it to somebody who moves in.
		int House = 0;
		Setup T;
		T.Begin();
		while (!T.World.IsForSale(House) || !Sim::IsRunDown(House)) { ++House; }
		Player& P = T.Me();
		P.Stashed = 60000;
		Nearby Here; Here.House = House;
		T.Go(Here, Act::BuyHouse, 1);
		CHECK(P.Estates.size() == 1 && !T.World.IsForSale(House) && T.World.IsVacant(House) && !T.Can(Here, Act::BuyHouse) && !T.Can(Here, Act::Burgle));
		const int Rough = T.World.WorthOf(P.Estates[0]);
		T.Go(Here, Act::GoIn);
		CHECK(P.Inside == House && T.World.IsTaken(House, 0));
		T.World.StepOutside(T.Jake);
		P.Boards = 200;
		for (int Part = 0; Part < FixJobs; ++Part) { T.DoAndPlay(Here, Act::FixHouse, Part); P.Tired = 0; }
		CHECK(!T.Can(Here, Act::FixHouse) && P.Boards < 200);
		const int Fixed = T.World.WorthOf(P.Estates[0]), Cost = P.Estates[0].Paid;
		std::printf("flipping: bought and fixed for $%d, worth $%d before and $%d after\n", Cost, Rough, Fixed);
		CHECK(Fixed > Cost * 11 / 10 && Fixed <= Sim::ValueOf(House) * 105 / 100);
		T.Go(Here, Act::ListHouse, 100);
		int Days = 0;
		while (P.Estates[0].Offer == 0 && Days < 60) { T.Wait(24); ++Days; }
		CHECK(Days < 60);
		const int Bank = P.Stashed;
		T.Go(Here, Act::AcceptOffer);
		CHECK(P.Estates.empty() && P.Stashed > Bank + Cost && P.Feats[static_cast<int>(Feat::HousesSold)] == 1);
		CHECK(!T.World.IsVacant(House) && !T.World.MeetHousehold(House).empty() && T.Can(Here, Act::Knock));
	}
	{ // Building: a lot, a plan and seven jobs. Then live in it. Miss five payments on a mortgage and the bank takes a house back.
		Setup T;
		T.Begin();
		Player& P = T.Me();
		P.Stashed = 60000;
		Nearby Lot; Lot.House = FirstLot + 30;
		CHECK(T.World.IsForSale(Lot.House) && T.World.HouseOnLot(3) == -1 && !T.Can(Lot, Act::LookInside));
		T.Go(Lot, Act::BuyLot, Lot.House);
		T.Go(Lot, Act::PlanHouse, 3);
		Lot.House = T.World.HouseOnLot(3);
		CHECK(T.World.HouseOnLot(3) == FirstLot + 33 && Sim::LookUpHouse(FirstLot + 33).Wealth == 3);
		CHECK(T.World.EstateOn(3) && T.World.EstateOn(3)->Stage == 0 && !T.World.EstateOn(4));
		int Hours = 0;
		for (; Hours < 200 && P.Estates[0].Stage < BuildStages; ++Hours) { if (T.Can(Lot, Act::BuildStage)) { T.DoAndPlay(Lot, Act::BuildStage, P.Estates[0].Stage); } T.Wait(1); }
		const int Worth = T.World.WorthOf(P.Estates[0]), Cost = P.Estates[0].Paid;
		std::printf("building: a family house costs $%d, is worth $%d and takes at least %d hours\n", Cost, Worth, Hours);
		CHECK(Worth > Cost * 6 / 5 && P.Feats[static_cast<int>(Feat::HousesBuilt)] == 1 && Hours > 20 && Hours < 60);
		T.Go(Lot, Act::MoveIn);
		CHECK(P.Lives == static_cast<int>(Home::House) && T.World.HomeNumber(T.Jake) == FirstLot + 33 && T.Can(Lot, Act::GoIn) && !T.Can(Lot, Act::ListHouse));
		T.Go(Lot, Act::GoIn);
		Nearby Bed; Bed.At = Corner::Bed;
		CHECK(P.Inside == FirstLot + 33 && T.Can(Bed, Act::Sleep));
		Sim Loaded;
		CHECK(Loaded.Load(T.World.Save()) && Loaded.Save() == T.World.Save() && Loaded.HomeNumber(T.Jake) == FirstLot + 33);
		T.World.StepOutside(T.Jake);
		int House = 0;
		while (!T.World.IsForSale(House)) { ++House; }
		Nearby Other; Other.House = House;
		T.Go(Other, Act::BuyHouse, 0);
		CHECK(P.Estates.size() == 2 && P.Estates[1].Owed > 0);
		T.Go(Other, Act::RentOut);
		const int Before = P.Stashed;
		T.Wait(24);
		CHECK(P.Estates[1].Owed < Before && P.Stashed != Before);
		T.Go(Other, Act::RentOut);
		P.Stashed = 0;
		T.Wait(24 * 6);
		CHECK(P.Estates.size() == 1 && T.World.IsForSale(House));
	}
	{ // Two sides of the law in one job: an officer can lose the evidence, and an attorney needs no lawyer.
		int Lost = 0, Caught = 0;
		for (unsigned Seed = 1; Seed <= 40; ++Seed)
		{
			Setup T(Seed);
			T.Begin();
			T.Me().Employer = 6; T.Me().OnShift = 1;
			T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {T.Hanley});
			Nearby Station; Station.Work = 6;
			CHECK(T.Can(Station, Act::LoseEvidence));
			T.Go(Station, Act::LoseEvidence);
			++(T.World.WantedLevel(T.Jake) == 0 ? Lost : Caught);
			CHECK((T.World.WantedLevel(T.Jake) == 0) == (T.Me().Employer == 6));
		}
		CHECK(Lost > 20 && Caught > 4);
		Setup T;
		T.Begin();
		T.Me().Degrees = 1 << static_cast<int>(Course::LawSchool);
		T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {T.Ruiz});
		T.World.Arrest(T.Jake);
		T.World.AdvanceHour();
		Nearby Cell;
		CHECK(!T.Can(Cell, Act::HireLawyer) && T.Can(Cell, Act::PostBail));
	}
	{ // A hit goes in from the outside: skin, muscle, bone, and then whatever is behind it.
		const auto HitOn = [](BodyPart Where, HitKind Kind, float Force, unsigned Dice = 1) { Hit Out; Out.Where = Where; Out.Kind = Kind; Out.Force = Force; Body Fresh; return HurtBody(Fresh, Out, 1.f, 0, Dice); };
		const HitReport Tap = HitOn(BodyPart::Belly, HitKind::Blunt, 15.f), Arm = HitOn(BodyPart::LeftArm, HitKind::Blunt, 70.f), Rib = HitOn(BodyPart::Chest, HitKind::Blunt, 70.f);
		CHECK(Tap.Muscle > 0 && Tap.Skin == 0 && Tap.Bone == 0 && Tap.Inner == 0 && Tap.Text.empty()); // muscle takes all of a weak one
		CHECK(Arm.bBroke && Arm.Bone >= Broken && Arm.Inner == 0 && Has(Arm.Text, "left arm"));
		CHECK(Rib.bBroke && Rib.Inner > 0 && Has(Rib.Text, "ribs")); // and it doesn't stop at the ribs
		CHECK(HitOn(BodyPart::Belly, HitKind::Blunt, 60.f).Inner > HitOn(BodyPart::Chest, HitKind::Blunt, 40.f).Inner); // nothing in front of the liver
		CHECK(HitOn(BodyPart::LeftLeg, HitKind::Blunt, 40.f).Bone < HitOn(BodyPart::LeftHand, HitKind::Blunt, 40.f).Bone); // thick bone, thin bone
		CHECK(HitOn(BodyPart::Head, HitKind::Blunt, 70.f).Reached == Organ::Brain);
		int Lungs = 0, Exits = 0, Bones = 0, Organs = 0;
		for (unsigned Dice = 0; Dice < 400; ++Dice)
		{
			const HitReport Ribs = HitOn(BodyPart::Chest, HitKind::Blunt, 62.f, Dice), Shot = HitOn(BodyPart::LeftLeg, HitKind::Bullet, 110.f, Dice), Knife = HitOn(BodyPart::Belly, HitKind::Stab, 45.f, Dice);
			Lungs += Ribs.bBroke && Ribs.Inner >= 1500; Exits += !Shot.bLodged; Bones += Shot.bBroke; Organs += Knife.Inner >= 1000;
			CHECK(!Shot.bDead && Shot.Inner == 0 && Shot.Skin > 0 && (Shot.bLodged || !Shot.bBroke));
		}
		CHECK(Lungs > 120 && Lungs < 280 && Exits > 180 && Exits < 340 && Bones > 80 && Bones < 220 && Organs > 380);

		// Which part it is comes from where you aim. Every part can be aimed at.
		CHECK(PartAt(0.95f, 0.f) == BodyPart::Head && PartAt(0.85f, 0.f) == BodyPart::Neck && PartAt(0.75f, 0.1f) == BodyPart::Chest && PartAt(0.55f, 0.f) == BodyPart::Belly && PartAt(0.7f, -0.9f) == BodyPart::LeftArm && PartAt(0.45f, 0.9f) == BodyPart::RightHand);
		CHECK(PartAt(0.3f, -0.2f) == BodyPart::LeftLeg && PartAt(0.02f, 0.2f) == BodyPart::RightFoot);
		std::set<BodyPart> Seen;
		for (int Roll = 0; Roll < 1000; ++Roll) { Seen.insert(PartByChance(static_cast<float>(Roll) / 1000.f)); }
		CHECK(Seen.size() == static_cast<size_t>(PartCount) && PartByChance(1.f) == BodyPart::Chest);

		// Tougher people take more of the same. A few good hits put an ordinary one down, but killing takes a lot more.
		const auto Fight = [](float Force, float Grit, int Aim, int& Dead)
		{
			int Total = 0;
			Dead = 0;
			for (int Round = 0; Round < 100; ++Round)
			{
				Body Of;
				int Down = 0;
				for (int Blow = 1; Blow <= 300 && !IsDead(Of); ++Blow)
				{
					Hit Next;
					Next.Where = Aim >= 0 ? static_cast<BodyPart>(Aim) : PartByChance(static_cast<float>(Luck::Scramble(Blow, Round, 5) % 1000u) / 1000.f);
					Next.Force = Force;
					const HitReport Out = HurtBody(Of, Next, Grit, 0, Luck::Scramble(Blow, Round, 7));
					if (Down == 0 && (Out.bOut || Out.bDead)) { Down = Blow; }
					Dead = std::max(Dead, IsDead(Of) ? 0 : Blow);
				}
				Total += Down;
			}
			return static_cast<float>(Total) / 100.f;
		};
		int Kills = 0, Ignored = 0;
		const float Anywhere = Fight(25.f, 1.f, -1, Kills), Head = Fight(25.f, 1.f, 0, Ignored), Leg = Fight(25.f, 1.f, static_cast<int>(BodyPart::LeftLeg), Ignored), Tough = Fight(25.f, 2.f, -1, Ignored), Strong = Fight(45.f, 1.f, -1, Ignored);
		std::printf("punches to knock somebody out: %.1f anywhere, %.1f to the head, %.1f to one leg, %.1f if they're tough, %.1f if you're strong. To kill: over %d\n", Anywhere, Head, Leg, Tough, Strong, Kills / 2);
		CHECK(Anywhere > 5.f && Anywhere < 12.f && Head < 5.5f && Leg > 12.f && Tough > 1.2f * Anywhere && Strong < 0.7f * Anywhere && Kills > 40);
	}
	{ // Healing takes the time the injury needs, and treatment is what decides how it ends.
		const auto Days = [](Body Of, float Rate, bool& bDied, Body* After = nullptr)
		{
			std::vector<std::string> News;
			int Hour = 0;
			const auto Done = [&Of]() { for (const PartState& Next : Of.Parts) { if (Next.Skin || Next.Bone || Next.Burn || Next.Germs) { return false; } } return Of.Inside == 0; };
			for (; Hour < 24 * 60 && !Done() && !IsDead(Of); ++Hour) { Upkeep How; How.Rate = Rate; How.Hour = Hour; HealBody(Of, How, News); }
			bDied = IsDead(Of);
			if (After) { *After = Of; }
			return static_cast<float>(Hour) / 24.f;
		};
		bool bDied = false;
		Body Arm, After;
		Arm.At(BodyPart::LeftArm).Bone = 5500;
		CHECK(Handiness(Arm) < 0.7f && Walking(Arm) == 1.f && NeedsSplint(Arm.At(BodyPart::LeftArm), BodyPart::LeftArm));
		const float Alone = Days(Arm, 1.f, bDied, &After);
		CHECK(!bDied && StiffnessOf(After) > 500 && Handiness(After) < 0.99f); // it grew back crooked
		Body Splinted = Arm, Cast = Arm;
		SplintBone(Splinted.At(BodyPart::LeftArm), 0.9f);
		TreatAll(Cast, 0);
		const float Held = Days(Splinted, 1.f, bDied, &After), Set = Days(Cast, 1.f, bDied), InBed = Days(Cast, 3.f, bDied);
		CHECK(StiffnessOf(After) == 0 && Handiness(After) == 1.f && Held < Alone && Set < Held && InBed < 0.4f * Set);
		CHECK(PainOf(Cast, 100) < PainOf(Arm, 100) && Handiness(Cast) > Handiness(Arm));
		CHECK(PartStage(Arm, BodyPart::LeftArm) == 3 && PartStage(Cast, BodyPart::LeftArm) == 2); // the screens point at what still needs doing
		std::printf("broken arm: %.1f days left alone, %.1f splinted, %.1f in a cast, %.1f in a hospital bed\n", Alone, Held, Set, InBed);

		Body Cut;
		PartState& Wound = Cut.At(BodyPart::RightLeg);
		Wound.Skin = 4000; Wound.Bleeding = 400; Wound.Dirt = 45; Wound.Last = static_cast<int>(HitKind::Cut);
		CHECK(NeedsBandage(Wound) && NeedsCleaning(Wound) && NeedsStitches(Wound) && Has(PartText(Cut, BodyPart::RightLeg), "Bleeding badly"));
		Days(Cut, 1.f, bDied);
		CHECK(bDied); // left alone it goes bad
		PutBandage(Wound, true);
		CleanWound(Wound, true);
		const float Bandaged = Days(Cut, 1.f, bDied);
		CHECK(!bDied);
		CHECK(Has(PartText(Cut, BodyPart::RightLeg), "A deep cut, bandaged") && PartStage(Cut, BodyPart::RightLeg) == 3);
		SewWound(Wound, 1.f);
		CHECK(PartStage(Cut, BodyPart::RightLeg) == 2);
		const float Sewn = Days(Cut, 1.f, bDied, &After);
		CHECK(!bDied && Sewn < 0.5f * Bandaged && StiffnessOf(After) == 0);
		Body Bad;
		Bad.At(BodyPart::LeftHand).Skin = 1500; Bad.At(BodyPart::LeftHand).Dirt = 60; Bad.At(BodyPart::LeftHand).Germs = 6000;
		TreatAll(Bad, 0);
		CHECK(Bad.CureUntil > 0);
		Days(Bad, 1.f, bDied);
		CHECK(!bDied); // pills

		Body Inside; // you can't bandage a liver
		Inside.At(Organ::Liver) = 5000; Inside.Inside = 300;
		CHECK(NeedsSurgery(Inside) && !NeedsBandage(Inside.At(BodyPart::Belly)));
		TreatAll(Inside, 0);
		Days(Inside, 1.f, bDied);
		CHECK(bDied);
		Operate(Inside);
		CHECK(!NeedsSurgery(Inside) && Inside.At(Organ::Liver) < 4000);
		Body Wreck; // whatever the ambulance brings in wakes up
		for (int Index = 0; Index < PartCount; ++Index) { Wreck.Parts[Index].Muscle = Wreck.Parts[Index].Bone = Wreck.Parts[Index].Skin = Wreck.Parts[Index].Burn = 9500; }
		for (int& Harm : Wreck.Organs) { Harm = Ruined; }
		Wreck.Blood = 1000;
		CHECK(IsDead(Wreck));
		TreatAll(Wreck, 0); Operate(Wreck); Stabilize(Wreck, 1.f);
		CHECK(!IsDead(Wreck) && LifeLeft(Wreck, 1.f, 50) > 0.f && !NeedsSurgery(Wreck));
	}
	{ // Fights in the town: you see what you did, they go down before they die, and somebody comes for them.
		Setup T;
		T.Begin();
		CHECK(T.World.HealthOf(T.Jake) == 100 && T.World.HealthOf(T.Marcus) == 100 && T.World.AlarmsOf(T.Jake).empty() && T.World.HealthOf(12345) == 0);
		const size_t Before = T.World.Truth().size();
		int Blows = 0;
		while (!T.World.IsOut(T.Marcus) && Blows < 40) { ++Blows; T.World.Punch(T.Jake, T.Marcus, BodyPart::Head, {T.Tomas}); }
		CHECK(Blows > 2 && Blows < 8 && T.World.FindNpc(T.Marcus)->Alive && T.World.HealthOf(T.Marcus) == 0 && T.World.IsSleeping(T.Marcus));
		CHECK(T.World.Truth().size() == Before + 1 && T.World.Truth().back().What == Deed::Hurt); // one beating, one memory
		CHECK(T.World.ReactTo(T.Marcus, T.Jake) == Reaction::Flee);
		Nearby Him; Him.Who = T.Marcus;
		CHECK(!T.Can(Him, Act::GetToKnow) && T.World.Attacked(T.Jake, T.Marcus).Muscle == 0); // out cold is out cold
		const int Hurt = T.World.FindNpc(T.Marcus)->Flesh.At(Organ::Brain);
		T.Wait(3);
		CHECK(!T.World.IsOut(T.Marcus) && T.World.HealthOf(T.Marcus) > 0 && T.World.FindNpc(T.Marcus)->Flesh.At(Organ::Brain) < Hurt);
		T.Wait(24 * 4);
		CHECK(T.World.HealthOf(T.Marcus) == 100 && !IsHurt(T.World.FindNpc(T.Marcus)->Flesh));
		for (Blows = 0; Blows < 80 && T.World.FindNpc(T.Marcus)->Alive; ++Blows) { T.World.Punch(T.Jake, T.Marcus, BodyPart::Head, {}); }
		CHECK(Blows > 8 && Blows < 60 && T.World.Truth().back().What == Deed::Kill && T.World.Truth().back().Target == T.Marcus); // unless you don't stop

		// Nobody finds them at night. Bleeding to death an hour after the fight is still a killing.
		Setup N;
		N.Begin();
		Hit Knife;
		Knife.Where = BodyPart::LeftLeg; Knife.Kind = HitKind::Stab; Knife.Force = 50.f;
		N.World.Punch(N.Jake, N.Walt, BodyPart::LeftArm, {});
		N.World.Injure(N.Walt, Knife);
		N.World.FindNpc(N.Walt)->Flesh.At(BodyPart::LeftLeg).Bleeding = 1500;
		for (int Hour = 0; Hour < 5; ++Hour) { N.World.AdvanceHour(); }
		CHECK(!N.World.FindNpc(N.Walt)->Alive && N.World.Truth().back().What == Deed::Kill && N.World.Truth().back().Actor == N.Jake);
		N.World.Injure(N.Joy, Knife); // first aid is the difference
		N.World.FindNpc(N.Joy)->Flesh.At(BodyPart::LeftLeg).Bleeding = 1500;
		Nearby Her; Her.Who = N.Joy;
		N.Me().Bag[ThingCalled("a bandage")].Count = 2;
		N.Me().Asleep = 0;
		CHECK(N.Can(Her, Act::HelpHurt));
		const float Trust = N.World.OpinionOf(N.Joy, N.Jake).Trust;
		N.DoAndPlay(Her, Act::HelpHurt);
		CHECK(N.World.FindNpc(N.Joy)->Flesh.At(BodyPart::LeftLeg).Bleeding < 250 && N.World.OpinionOf(N.Joy, N.Jake).Trust > Trust && N.Me().Bag[ThingCalled("a bandage")].Count == 1);
		N.Wait(24);
		CHECK(N.World.FindNpc(N.Joy)->Alive);
	}
	{ // Getting hurt yourself, looking after it, and what it costs.
		Setup T;
		T.Begin();
		Nearby Street, Clinic, Shop;
		Clinic.Work = HospitalWork; Shop.Spot = 0;
		CHECK(!T.Can(Street, Act::Bandage) && !T.Can(Clinic, Act::SeeDoctor) && !T.Can(Clinic, Act::HospitalBed));
		const float Sprint = T.World.SprintSeconds(T.Jake), Speed = T.World.SpeedFactor(T.Jake);
		const int Fist = T.World.PunchDamage(T.Jake);
		Body& Flesh = T.Me().Flesh;
		PartState& Arm = Flesh.At(BodyPart::RightArm);
		Arm.Skin = 3600; Arm.Bleeding = 500; Arm.Dirt = 45;
		CHECK(T.Can(Street, Act::Bandage) && !T.Can(Street, Act::StitchWound) && T.World.AlarmsOf(T.Jake).front().Text == "Bleeding badly");
		T.Go(Street, Act::Bandage, static_cast<int>(BodyPart::RightArm)); // your shirt
		CHECK(Arm.Bleeding == 125 && Arm.Dressed > 1 && Arm.Dirt > 45 && T.Can(Street, Act::Bandage));
		T.Me().Carried = 200;
		for (Ware Next : {Ware::Bandages, Ware::Disinfectant, Ware::Painkillers}) { CHECK(!T.Go(Shop, Act::Buy, static_cast<int>(Next)).empty()); }
		CHECK(T.Me().Bag[ThingCalled("a bandage")].Count == 5 && T.World.BagRoom(T.Jake) > 0 && !T.Can(Shop, Act::StitchWound));
		CHECK(!T.Go(Clinic, Act::Buy, static_cast<int>(Ware::SutureKit)).empty() && T.Can(Street, Act::StitchWound));
		T.Go(Street, Act::Bandage, static_cast<int>(BodyPart::RightArm));
		T.Go(Street, Act::CleanWound, static_cast<int>(BodyPart::RightArm));
		CHECK(Arm.Bleeding == 0 && Arm.Dirt <= 10 && T.Me().Bag[ThingCalled("a bandage")].Count == 4);
		const int Aches = PainOf(Flesh, T.World.Hour());
		T.Go(Street, Act::TakePills);
		CHECK(PainOf(Flesh, T.World.Hour()) < Aches && !T.Can(Street, Act::TakePills));
		T.DoAndPlay(Street, Act::StitchWound, static_cast<int>(BodyPart::RightArm));
		CHECK(Arm.Stitched == 100 && !T.Can(Street, Act::StitchWound) && T.Me().Feats[static_cast<int>(Feat::Patched)] == 3);
		T.Wait(40, false);
		CHECK(Arm.Skin == 0 && Arm.Scar == 0 && T.World.HealthOf(T.Jake) == 100);

		// A broken leg ends the running, and a splint gets some of the walking back.
		PartState& Leg = Flesh.At(BodyPart::LeftLeg);
		Leg.Bone = 6000;
		const float Limp = T.World.SpeedFactor(T.Jake);
		CHECK(T.World.SprintSeconds(T.Jake) == 0.f && Sprint > 0.f && Limp < 0.6f * Speed && !T.Can(Street, Act::SplintBone));
		T.Me().Boards = 1;
		T.DoAndPlay(Street, Act::SplintBone, static_cast<int>(BodyPart::LeftLeg));
		CHECK(T.Me().Boards == 0 && Leg.Splint == 80 && T.World.SpeedFactor(T.Jake) > Limp);
		Flesh.At(BodyPart::RightHand).Bone = 6000;
		CHECK(T.World.PunchDamage(T.Jake) < Fist);
		T.Me().Carried = T.Me().Stashed = 0;
		CHECK(T.World.CareCost(Flesh) > 300 && T.Can(Clinic, Act::SeeDoctor));
		T.Go(Clinic, Act::SeeDoctor); // they treat you anyway
		const int Owed = T.Me().HospitalBill;
		CHECK(Owed > 300 && Leg.Cast && !T.Can(Clinic, Act::SeeDoctor) && Has(Reads(T.World, T.Jake), "You owe the hospital"));
		T.Me().Stashed = 100;
		T.Wait(24, false);
		CHECK(T.Me().HospitalBill == Owed - 20 && T.Me().Stashed == 80);
		T.Go(Clinic, Act::PayHospital);
		CHECK(T.Me().HospitalBill == Owed - 100 && T.Me().Stashed == 0);
		const int Bone = Leg.Bone;
		T.Go(Clinic, Act::HospitalBed);
		CHECK(T.World.IsAsleep(T.Jake));
		for (int Hour = 0; Hour < 8; ++Hour) { T.World.AdvanceHour(); T.Me().Hunger = 0; }
		CHECK(!T.World.IsAsleep(T.Jake) && Bone - Leg.Bone > 2 * 8 * 5000 / (11 * 12));

		// Old damage goes away with work, and a hurt organ needs a surgeon.
		Flesh = Body();
		Leg.Scar = 1500;
		CHECK(T.World.SpeedFactor(T.Jake) < Speed && T.Can(Clinic, Act::Therapy));
		T.Go(Clinic, Act::Therapy);
		CHECK(Leg.Scar == 700 && !T.Can(Clinic, Act::Therapy));
		Flesh.At(Organ::Spleen) = 5000; Flesh.Inside = 200;
		CHECK(T.Can(Clinic, Act::Surgery));
		T.Go(Clinic, Act::Surgery);
		CHECK(Flesh.Inside == 0 && !NeedsSurgery(Flesh) && T.World.IsAsleep(T.Jake));
		Sim Loaded;
		CHECK(Loaded.Load(T.World.Save()) && Loaded.Save() == T.World.Save() && Loaded.HealthOf(T.Jake) == T.World.HealthOf(T.Jake));
	}
	{ // Going down isn't the end: an ambulance, a bill, empty pockets and a bed.
		Setup T;
		T.Begin();
		T.Me().Carried = 80; T.Me().Stashed = 500; T.Me().Bag[ThingCalled("a phone")].Count = 1;
		T.World.TakeMessages(T.Jake);
		int Blows = 0;
		while (!T.Me().Rescued && Blows < 60) { ++Blows; T.World.Attacked(T.Jake, T.Dee); }
		CHECK(Blows > 3 && Blows < 25 && T.World.TakeRescue(T.Jake) && !T.World.TakeRescue(T.Jake));
		CHECK(T.World.HealthOf(T.Jake) > 0 || T.World.IsAsleep(T.Jake));
		CHECK(T.Me().Carried == 0 && T.Me().Bag.empty() && T.Me().Stashed == 500 && T.Me().HospitalBill >= 350 && T.World.IsAsleep(T.Jake) && !T.World.IsOut(T.Jake));
		for (int Hour = 0; Hour < 9; ++Hour) { T.World.AdvanceHour(); }
		CHECK(!T.Me().Rescued && T.World.HealthOf(T.Jake) > 20 && !T.World.IsAsleep(T.Jake));
		// How far you fall decides what breaks.
		int Limping = 0, Rides = 0;
		for (unsigned Seed = 1; Seed <= 40; ++Seed)
		{
			Setup F(Seed);
			F.Begin();
			F.World.Fell(F.Jake, 2.f);
			CHECK(!IsHurt(F.Me().Flesh));
			F.World.Fell(F.Jake, 3.f);
			CHECK(F.World.HealthOf(F.Jake) > 60 && F.World.SprintSeconds(F.Jake) > 0.f);
			F.Me().Flesh = Body();
			F.World.Fell(F.Jake, 6.f);
			Limping += F.World.SprintSeconds(F.Jake) <= 0.f; Rides += F.Me().Rescued;
			F.Me().Flesh = Body();
			F.World.Fell(F.Jake, 12.f);
			CHECK(F.Me().Rescued);
		}
		CHECK(Limping > 15 && Rides < 10);
	}
	{ // Work can hurt you when it's done badly, never when it's done well.
		const auto Accidents = [](Act What, const Nearby& Here, bool bWell, int Extra)
		{
			int Count = 0;
			for (unsigned Seed = 1; Seed <= 60; ++Seed)
			{
				Setup T(Seed);
				T.Begin();
				T.Me().Bag[ThingCalled("an axe")].Count = 1;
				T.Me().Groceries = 6; T.Me().Hunger = 60;
				T.World.StepOutside(T.Jake);
				if (What == Act::Cook) { Nearby Bed; Bed.Spot = 1; T.Go(Bed, Act::GoIn); T.Me().Hunger = 60; }
				T.DoAndPlay(Here, What, Extra, bWell);
				Count += IsHurt(T.Me().Flesh);
			}
			return Count;
		};
		Nearby Woods; Woods.Tree = Sim::LandNumber(400.f, 0.f);
		Nearby Kitchen;
		CHECK(Accidents(Act::ChopTree, Woods, true, 0) == 0 && Accidents(Act::Cook, Kitchen, true, 0) == 0);
		CHECK(Accidents(Act::ChopTree, Woods, false, 0) > 5 && Accidents(Act::Cook, Kitchen, false, 0) > 5);
	}
	{ // Somebody else gets to them first, or there was never anybody there. Neither may break the game.
		for (Task What : {Task::LiftWallet, Task::ShakeDown, Task::FollowThem, Task::Strike, Task::FirstAid})
		{
			for (const bool bNobody : {false, true})
			{
				Setup T;
				T.Begin();
				Nearby Here; Here.Who = bNobody ? Nobody : T.Marcus;
				T.Me().Game = MiniGame(What, 7u);
				T.Me().Game.Active = true;
				T.Me().Game.Who = Here.Who;
				if (!bNobody) { T.World.FindNpc(T.Marcus)->Alive = false; }
				T.World.Do(T.Jake, Here, Act::LetSkillDecide, 0);
				CHECK(!T.World.GameOf(T.Jake) && !T.Me().Game.Won);
			}
		}
	}
	{ // Whatever you started, you have to still be there when it's done.
		const auto Finish = [](Act What, const Nearby& Start, const Nearby& End, const std::function<void(Setup&)>& Ready)
		{
			Setup T;
			T.Begin();
			T.Me().Stashed = 90000;
			Ready(T);
			T.Go(Start, What);
			CHECK(T.World.GameOf(T.Jake));
			const std::string Text = T.Go(End, Act::LetSkillDecide);
			CHECK(!T.World.GameOf(T.Jake) && !Text.empty());
			return std::make_pair(T.Me().Game.Won, T.Me().Logs + T.Me().StepSum + T.Me().Feats[static_cast<int>(Feat::Patched)]);
		};
		Nearby Away, Woods, OtherTree, Beside, Job;
		Woods.Tree = Sim::LandNumber(400.f, 0.f);
		OtherTree.Tree = Sim::LandNumber(800.f, 0.f);
		Beside.Who = Setup().Marcus;
		Job.Work = 0;
		const auto Axe = [](Setup& T) { T.Me().Bag[ThingCalled("an axe")] = {1, 0}; };
		const auto Hurt = [](Setup& T) { Hit Cut; Cut.Kind = HitKind::Cut; Cut.Force = 60.f; T.World.Injure(T.Marcus, Cut); T.Me().Bag[ThingCalled("a bandage")] = {1, 0}; };
		const auto Hired = [](Setup& T) { T.Me().Employer = 0; T.Me().OnShift = 1; T.Me().LastTask = -1; };
		CHECK(Finish(Act::ChopTree, Woods, Woods, Axe).second > 0);
		CHECK(Finish(Act::ChopTree, Woods, Away, Axe) == std::make_pair(false, 0) && Finish(Act::ChopTree, Woods, OtherTree, Axe) == std::make_pair(false, 0));
		CHECK(Finish(Act::HelpHurt, Beside, Beside, Hurt).second > 0);
		CHECK(Finish(Act::HelpHurt, Beside, Away, Hurt) == std::make_pair(false, 0));
		CHECK(Finish(Act::WorkTask, Job, Job, Hired).second > 0);
		CHECK(Finish(Act::WorkTask, Job, Away, Hired) == std::make_pair(false, 0));
	}
	{ // Knocked out people lie where they fell, whatever the hour. Then they go on with their day.
		for (const bool bHome : {false, true})
		{
			Setup T;
			T.Begin();
			const PersonId Them = T.World.MeetHousehold(3)[0];
			for (int Hour = 0; Hour < 48 && !(T.World.IsHome(Them) == bHome && T.World.Hour() % 24 > 5); ++Hour) { T.World.AdvanceHour(); }
			CHECK(T.World.IsHome(Them) == bHome);
			T.World.FindNpc(Them)->Flesh.Blood = FaintBlood - 100; // enough to stay down all day
			Hit Knock; Knock.Force = 30.f;
			T.World.Injure(Them, Knock);
			CHECK(T.World.IsOut(Them));
			int Down = 0;
			while (T.World.IsOut(Them) && T.World.FindNpc(Them)->Alive && Down < 40)
			{
				CHECK(T.World.IsHome(Them) == bHome);
				T.World.FindNpc(Them)->Flesh.Blood = FaintBlood - 100;
				T.World.FindNpc(Them)->HurtHour = T.World.Hour(); // nobody finds them
				T.World.AdvanceHour();
				++Down;
			}
			CHECK(Down >= 24);
			Sim Loaded;
			CHECK(Loaded.Load(T.World.Save()) && Loaded.IsHome(Them) == T.World.IsHome(Them) && Loaded.Save() == T.World.Save());
		}
	}
	{ // A long random life must never break a rule, and must save and load exactly.
		for (unsigned Seed = 1; Seed <= 6; ++Seed)
		{
			Sim World(Seed);
			BuildStarterTown(World);
			const PersonId Me = World.AddPlayer("Player One");
			unsigned Dice = Seed * 7919u;
			const auto Next = [&Dice](unsigned Count) { Dice = Dice * 1103515245u + 12345u; return (Dice >> 16) % Count; };
			for (int Step = 0; Step < 3000; ++Step)
			{
				Nearby Here;
				if (Next(3)) { Here.Who = World.Npcs()[Next(static_cast<unsigned>(World.Npcs().size()))].Id; }
				if (!Next(3)) { Here.Work = static_cast<int>(Next(static_cast<unsigned>(Workplaces().size()))); }
				if (!Next(3)) { Here.Spot = static_cast<int>(Next(static_cast<unsigned>(Spots().size()))); }
				if (!Next(4)) { Here.House = Next(3) ? static_cast<int>(Next(120)) : FirstLot + 10 * static_cast<int>(Next(static_cast<unsigned>(Lots().size()))); }
				if (!Next(4)) { Here.Tree = Sim::LandNumber(static_cast<float>(Next(4)) * 400.f, 0.f); }
				if (!Next(4)) { Here.Ground = Sim::LandNumber(static_cast<float>(Next(4)) * 200.f, 200.f); }
				Here.Yard = !Next(3);
				Here.At = static_cast<Corner>(Next(7));
				if (!Next(60)) { World.FindPlayer(Me)->Stashed += 3000; } // enough to try the expensive things
				World.NoteRoof(Me, Next(2) == 0);
				if (!Next(3)) { Here.Stash = static_cast<int>(Next(60)); Here.StashOf = static_cast<StashKind>(Next(5)); }
				if (!Next(2)) { Here.Item = static_cast<int>(Next(8)); }
				Here.AtDoor = Next(4) == 0;
				if (World.FindPlayer(Me)->Inside != -1) { Here.House = -1; if (!Next(3)) { World.Spotted(Me, World.Npcs()[Next(static_cast<unsigned>(World.Npcs().size()))].Id); } }
				Here.Court = !Next(3);
				if (!Next(3)) { Here.Witnesses.push_back(World.Npcs()[Next(10)].Id); }
				const std::vector<Choice> Offered = World.Choices(Me, Here);
				if (!Offered.empty()) { const Choice Pick = Offered[Next(static_cast<unsigned>(Offered.size()))]; CHECK(!Pick.Label.empty()); World.Do(Me, Here, Pick.What, Pick.Extra); }
				for (int Move = 0; Move < 60 && World.GameOf(Me) && Next(20); ++Move)
				{
					GameMove Try;
					Try.Choice = static_cast<int>(Next(7)) - 1;
					Try.Value = static_cast<float>(Next(1000)) / 500.f;
					World.PlayMove(Me, Here, Next(2) ? BestMove(*World.GameOf(Me)) : Try);
				}
				CHECK(World.BagRoom(Me) >= -4);
				const PersonId Other = World.Npcs()[Next(static_cast<unsigned>(World.Npcs().size()))].Id;
				if (!Next(3)) { World.HadTalk(Me, Other); World.AskAround(Me, Other, "drugs"); }
				if (!Next(4))
				{
					TalkState Talk;
					CHECK(!OpenTalk(World, Other, Me, Talk).empty() || !World.FindNpc(Other)->Alive);
					for (int Turn = 0; Turn < 3; ++Turn)
					{
						const std::vector<std::string> Ideas = SuggestLines(World, Other, Me, Talk);
						if (!Ideas.empty()) { HearLine(World, Other, Me, Talk, Ideas[Next(static_cast<unsigned>(Ideas.size()))]); }
					}
				}
				if (!Next(40) && !World.InCustody(Me)) { World.Commit(Next(3) ? Deed::Hurt : Deed::Kill, Me, Other, Place::City, Here.Witnesses); }
				for (const Npc& Officer : World.Npcs())
				{
					if (Officer.Job == Role::Cop && !World.InCustody(Me) && World.ReactTo(Officer.Id, Me) == Reaction::Arrest && !Next(30)) { World.Arrest(Me); break; }
				}
				World.LearnPerk(Me, static_cast<Perk>(Next(static_cast<unsigned>(Perk::Count))));
				std::vector<int> Street; // a slow walk across town, with strangers coming and going
				for (int Door = 0; Door < 20; ++Door) { Street.push_back(World.Hour() / 100 * 7 + Door); }
				if (Seed <= 3) { World.FillStreets(Street, 40); }
				World.AdvanceHour();
				WorldEvent Event;
				World.Direct(Event);
				World.TakeMessages(Me);
				if (!Next(8)) { Hit Any; Any.Where = static_cast<BodyPart>(Next(PartCount)); Any.Kind = static_cast<HitKind>(Next(static_cast<unsigned>(HitKind::Count))); Any.Force = static_cast<float>(Next(120)); Any.Dirt = static_cast<int>(Next(100)); World.Injure(Next(3) ? Me : Other, Any); }
				if (!Next(30)) { World.Punch(Me, Other, PartByChance(static_cast<float>(Next(100)) / 100.f), Here.Witnesses); }
				if (!Next(30)) { World.Attacked(Me, Other); }
				World.TakeRescue(Me);
				for (const Npc& Person : World.Npcs()) { Body Copy = Person.Flesh; for (const int* Value : BodyNumbers(Copy)) { CHECK(*Value >= 0); } }
				{ Body Copy = World.FindPlayer(Me)->Flesh; for (const int* Value : BodyNumbers(Copy)) { CHECK(*Value >= 0); } }
				CHECK(World.HealthOf(Me) >= 0 && World.HealthOf(Me) <= World.MaxHealth(Me) && World.InjuriesOf(Me).size() == static_cast<size_t>(PartCount) && !World.ConditionOf(Me).empty());
				CHECK(World.PunchDamage(Me) > 0 && World.SpeedFactor(Me) > 0.f && World.SprintSeconds(Me) >= 0.f && World.FindPlayer(Me)->HospitalBill >= 0);
				World.AlarmsOf(Me);
				const Player& P = *World.FindPlayer(Me);
				CHECK(P.Carried >= 0 && P.Stashed >= 0 && P.JailHours >= 0 && P.Goods[0] >= 0 && P.Goods[1] >= 0 && P.Goods[2] >= 0);
				CHECK(P.Hunger >= 0 && P.Hunger <= 100 && P.Points >= 0);
				for (int Index = 0; Index < static_cast<int>(Feeling::Count); ++Index) { CHECK(LevelOf(P, static_cast<Feeling>(Index)) >= 0 && LevelOf(P, static_cast<Feeling>(Index)) <= 100); }
				for (int Index = 0; Index < 3; ++Index) { CHECK(P.Bagged[Index] >= 0 && P.Hidden[Index] >= 0 && P.BagsHidden[Index] >= 0 && P.BagGrade[Index] >= 0 && P.BagGrade[Index] <= 100); }
				CHECK(P.SmallBags >= 0 && P.Logs >= 0 && P.Boards >= 0 && P.Earth >= 0 && P.Groceries >= 0 && P.Bills >= 0 && P.Loan >= 0 && P.Step >= 0 && P.Step < StepsPerBatch);
				for (const Farm& Of : P.Farms) { CHECK(Of.Stock >= 0 && Of.Stock <= FactsOf(static_cast<FarmKind>(Of.Kind)).Most && Of.Care >= 0 && Of.Care <= 100); }
				for (const Estate& Of : P.Estates) { CHECK(Of.Owed >= 0 && Of.Quality >= 0 && Of.Stage <= BuildStages && World.WorthOf(Of) > 0); }
				for (const auto& Square : World.Dug()) { CHECK(Square.second >= -12 && Square.second <= 12 && Square.second != 0); }
				for (const JournalEntry& Entry : World.Journal(Me)) { CHECK(!Entry.Text.empty()); }
				World.PlaceName(Me, Here);
				World.MoodParts(Me);
				if (Step % 500 == 499)
				{
					const std::string Text = World.Save();
					Sim Loaded;
					CHECK(Loaded.Load(Text));
					CHECK(Loaded.Save() == Text);
					CHECK(Reads(Loaded, Me) == Reads(World, Me));
					World = Loaded;
				}
			}
			const Player& P = *World.FindPlayer(Me);
			std::printf("random life %u: %d days, %d people, %d convictions, %d children, $%d\n", Seed, World.Hour() / 24, static_cast<int>(World.Npcs().size()), P.Convictions, static_cast<int>(P.Children.size()), P.Stashed);
		}
	}
	{ // The skill tree: levels give points, points buy perks in order, and perks change the numbers.
		CHECK(Perks().size() == static_cast<size_t>(Perk::Count) && Perks().size() == static_cast<size_t>(Skill::Count) * PerksPerSkill);
		for (size_t Index = 0; Index < Perks().size(); ++Index)
		{
			CHECK(static_cast<size_t>(Perks()[Index].Of) == Index / PerksPerSkill);
			CHECK(Perks()[Index].Row == (Index % PerksPerSkill == 0 ? 0 : Index % PerksPerSkill == 3 ? 2 : 1));
		}
		Setup T;
		T.Begin();
		Player& P = *T.World.FindPlayer(T.Jake);
		int& Fights = P.Practice[static_cast<int>(Skill::Fighting)];
		CHECK(LevelOf(P, Skill::Fighting) == 0 && ProgressOf(P, Skill::Fighting) == 0.f);
		Fights = 15;
		CHECK(ProgressOf(P, Skill::Fighting) == 0.5f);
		Fights = 30; // level 1, which isn't a whole point yet
		CHECK(PerkPointsOf(P) == 0 && StateOf(P, Perk::HeavyHands) == PerkState::NeedsPoint);
		CHECK(T.World.LearnPerk(T.Jake, Perk::HeavyHands).empty() && P.Perks.empty());
		Fights = 280; // level 4
		CHECK(PerkPointsOf(P) == 2 && StateOf(P, Perk::HeavyHands) == PerkState::Open);
		CHECK(StateOf(P, Perk::ThickSkin) == PerkState::Locked); // the first one comes first
		CHECK(T.World.LearnPerk(T.Jake, Perk::ThickSkin).empty());
		const int Damage = T.World.PunchDamage(T.Jake), Life = T.World.MaxHealth(T.Jake);
		CHECK(!T.World.LearnPerk(T.Jake, Perk::HeavyHands).empty());
		CHECK(T.World.PunchDamage(T.Jake) == Damage + 6);
		CHECK(T.World.LearnPerk(T.Jake, Perk::HeavyHands).empty()); // once is enough
		CHECK(!T.World.LearnPerk(T.Jake, Perk::ThickSkin).empty());
		CHECK(T.World.MaxHealth(T.Jake) == Life + 25);
		CHECK(PerkPointsOf(P) == 0 && StateOf(P, Perk::Menacing) == PerkState::NeedsPoint && StateOf(P, Perk::DontTryIt) == PerkState::Locked);
		Fights = 2400;
		CHECK(ProgressOf(P, Skill::Fighting) == 1.f && StateOf(P, Perk::DontTryIt) == PerkState::Open); // either of the two in the middle will do
		CHECK(T.World.LearnPerk(T.Jake, Perk::Count).empty());
		Sim Loaded;
		CHECK(Loaded.Load(T.World.Save()) && Loaded.Has(T.Jake, Perk::ThickSkin) && Loaded.Save() == T.World.Save());

		P.Employer = 0; // perks that change prices change the label and the charge together
		P.Perks.insert(static_cast<int>(Perk::Thrifty));
		P.Carried = 100; P.Hunger = 80;
		Nearby Shop;
		Shop.Spot = 0;
		bool bLabel = false;
		for (const Choice& Next : T.World.Choices(T.Jake, Shop)) { bLabel = bLabel || Next.Label == "Buy a meal ($6)"; }
		CHECK(bLabel);
		T.World.Do(T.Jake, Shop, Act::Eat, 0);
		CHECK(P.Carried == 94);
	}
	{ // What the focus view shows, and where each choice belongs.
		Setup T;
		Nearby Here;
		for (const Choice& Next : T.World.Choices(T.Jake, Here)) { CHECK(GroupOf(Next.What) == ChoiceGroup::Setup); }
		T.Begin();
		Here.Who = T.Nix;
		for (const Choice& Next : T.World.Choices(T.Jake, Here)) { CHECK(GroupOf(Next.What) == ChoiceGroup::Person || Next.What == Act::Ride); }
		CHECK(IsCrime(Act::Kidnap) && !IsCrime(Act::GetToKnow));
		T.World.FindPlayer(T.Jake)->Bonds[T.Nix].Stage = static_cast<int>(Romance::Dating);
		T.World.FindNpc(T.Nix)->Opinions[T.Jake].Trust = 33.f;
		const PersonCard Card = T.World.CardOf(T.Jake, T.Nix);
		CHECK(Card.Name == "Nix" && Card.Trust == 33 && Card.About.find("dating you") != std::string::npos);
		CHECK(T.World.CardOf(T.Jake, Nobody).Name.empty());
		CHECK(T.World.PlaceName(T.Jake, Here).empty());
		Here.Work = 1;
		CHECK(T.World.PlaceName(T.Jake, Here) == "The library");
		Here.Stash = 77;
		Here.StashOf = StashKind::Car;
		CHECK(T.World.PlaceName(T.Jake, Here) == "The library, a parked car");
		Here.Stash = -1;
		CHECK(Reads(T.World, T.Jake).find("Home: Living with your parents") != std::string::npos);
	}
	{ // Everybody has somewhere to be. Shops are staffed while they're open, streets fill up by day and empty at night.
		Setup T;
		const std::vector<int> Near = HousesNearby();
		for (int Index = 0; Index < 14; ++Index) { T.World.MeetHousehold(Near[static_cast<size_t>(Index)]); }
		std::set<std::string> Names;
		int Jobs = 0, Roofless = 0;
		for (const Npc& Person : T.World.Npcs())
		{
			CHECK(Names.insert(Person.Name).second);
			CHECK(Person.Duty != NoDuty && Person.Age >= 21);
			CHECK(Person.House < 0 || !T.World.IsVacant(Person.House));
			Jobs += Person.Duty >= 0 || WorkplaceOf(Person.Trade) != Site::Home;
			Roofless += Person.House < 0 && !Person.Lodger;
		}
		CHECK(Jobs >= 50 && Roofless == 1);
		for (const Duty& Job : Duties()) { if (Job.Must) { CHECK(std::any_of(T.World.Npcs().begin(), T.World.Npcs().end(), [&](const Npc& Person) { return Person.Duty >= 0 && &Duties()[static_cast<size_t>(Person.Duty)] == &Job; })); } }
		std::map<Site, int> Hours, Staffed;
		int Noon = 0, Night = 0, Asleep = 0, Meals = 0;
		for (int Hour = 0; Hour < 24 * 7; ++Hour)
		{
			T.World.AdvanceHour();
			const int HourOfDay = T.World.Hour() % 24;
			std::set<int> Used;
			for (const Npc& Person : T.World.Npcs())
			{
				const Plan Now = T.World.PlanOf(Person.Id);
				if (Now.Stand >= 0) { CHECK(Used.insert(Now.Stand).second && Stands()[static_cast<size_t>(Now.Stand)].At == Now.At); } // nobody shares a spot
				const bool bOut = HasBody(Now) && !FactsOf(Now.At).Far;
				Noon += HourOfDay == 12 && bOut;
				Night += HourOfDay == 3 && bOut;
				Asleep += HourOfDay == 3 && T.World.IsSleeping(Person.Id);
				Meals += Now.What == Doing::Eating;
				CHECK(!(T.World.IsHome(Person.Id) && bOut));
				CHECK(!T.World.PlanText(Person.Id).empty());
			}
			for (int Index = static_cast<int>(Site::Store); Index < static_cast<int>(Site::Library); ++Index)
			{
				const SiteFacts& Facts = FactsOf(static_cast<Site>(Index));
				if (!((Facts.Days >> DayOfWeek(T.World.Hour())) & 1u) || HourOfDay < Facts.Opens || HourOfDay >= Facts.Closes) { continue; }
				++Hours[static_cast<Site>(Index)];
				Staffed[static_cast<Site>(Index)] += T.World.IsOpen(static_cast<Site>(Index));
			}
		}
		for (const auto& Shop : Hours) { CHECK(Staffed[Shop.first] * 10 >= Shop.second * 9); }
		std::printf("%d people, %d with jobs. Out downtown: %d at noon, %d at 3 in the morning. %d meals out a day\n", static_cast<int>(T.World.Npcs().size()), Jobs, Noon / 7, Night / 7, Meals / 7);
		CHECK(Noon / 7 >= 25 && Night / 7 >= 1 && Night / 7 <= 6 && Asleep / 7 >= 45);
	}
	{ // Everybody can walk to wherever they are going without passing through a wall, even when they change their mind halfway.
		Setup T;
		const std::vector<int> Near = HousesNearby();
		for (int Index = 0; Index < 14; ++Index) { T.World.MeetHousehold(Near[static_cast<size_t>(Index)]); }
		std::map<PersonId, Walker> Feet;
		std::map<PersonId, GroundPoint> At;
		int Trips = 0, Blocked = 0, Turned = 0;
		unsigned Dice = 5;
		for (int Hour = 0; Hour < 24 * 4; ++Hour)
		{
			T.World.AdvanceHour();
			for (const Npc& Person : T.World.Npcs())
			{
				const Plan Now = T.World.PlanOf(Person.Id);
				if (FactsOf(Now.At).Name == std::string("the burger place") && Now.What == Doing::Working) { continue; } // they climb over the counter
				const std::vector<GroundPoint> Way = WayTo(Now, Person);
				CHECK(!Way.empty());
				if (!Feet.count(Person.Id)) { Feet[Person.Id].PutAt(Way); At[Person.Id] = Way.back(); continue; }
				Walker& Legs = Feet[Person.Id];
				GroundPoint& Spot = At[Person.Id];
				Legs.Go(Spot, Way, Person.Id);
				++Trips;
				while (!Legs.IsDone())
				{
					const GroundPoint Next = Legs.Target();
					Blocked += IsBlocked(Spot, Next);
					Legs.Reached();
					Spot = Next;
					Dice = Dice * 1103515245u + 12345u;
					if ((Dice >> 16) % 25 == 0) { ++Turned; break; } // the hour is up and they are still walking
				}
				if (Legs.IsDone()) { CHECK(std::hypot(Spot.X - Way.back().X, Spot.Y - Way.back().Y) < 1.f); }
			}
		}
		std::printf("%d trips on foot, %d cut short, %d steps through something solid\n", Trips, Turned, Blocked);
		CHECK(Trips > 3000 && Turned > 300 && Blocked == 0);
	}
	{ // Fear keeps people in, losing somebody shuts their shop, and a town saved before all this gets the new people.
		Setup T;
		const PersonId Amos = Id(T.World, "Amos Freeman"), Paige = Id(T.World, "Paige Holloway");
		while (!(DayOfWeek(T.World.Hour()) == 1 && T.World.Hour() % 24 == 11)) { T.World.AdvanceHour(); }
		CHECK(T.World.IsOpen(Site::Barber) && T.World.PlanOf(Amos).What == Doing::Working);
		CHECK(Has(T.World.JobText(Amos), "barber") && Has(T.World.PlanText(Amos), "working at the barbershop"));
		T.World.Commit(Deed::Kill, T.Jake, Amos, Place::City, {});
		T.World.AdvanceHour();
		CHECK(!T.World.IsOpen(Site::Barber));
		while (T.World.Hour() % 24 != 18) { T.World.AdvanceHour(); }
		T.World.FindNpc(Paige)->Needs[static_cast<int>(Need::Safety)] = 0.68f;
		T.World.AdvanceHour();
		CHECK(T.World.IsHome(Paige));

		std::string Old, Line;
		int Skipping = 0;
		for (const char Letter : T.World.Save())
		{
			if (Letter != '\n') { Line += Letter; continue; }
			if (Line.rfind("NPC\t", 0) == 0) { Skipping = Line.find("Paige Holloway") != std::string::npos; }
			else if (Line.rfind("TRUTH", 0) == 0) { Skipping = 0; }
			if (!Skipping && Line.rfind("ROUTINE", 0) != 0) { Old += Line + "\n"; }
			Line.clear();
		}
		Sim Loaded;
		CHECK(Loaded.Load(Old) && Id(Loaded, "Paige Holloway") == Nobody);
		AddTownsfolk(Loaded);
		const size_t People = Loaded.Npcs().size();
		CHECK(People == T.World.Npcs().size() && Id(Loaded, "Paige Holloway") != Nobody && !Loaded.FindNpc(Id(Loaded, "Amos Freeman"))->Alive);
		AddTownsfolk(Loaded);
		CHECK(Loaded.Npcs().size() == People);
	}
	{ // People from the pool go to work and come home, wherever in town they live. The written ones are there for good.
		Setup T;
		CHECK(Trades().size() == 42 && WorkplaceOf(TradeCalled("bartender")) == Site::Bar && WorkplaceOf(TradeCalled("retired")) == Site::Home && WorkplaceOf(TradeCalled("owner of a little shop")) == Site::Elsewhere
			&& WorkplaceOf(TradeCalled("student at the technical college")) == Site::College && WorkplaceOf(TradeCalled("hairdresser")) == Site::Salon && WorkplaceOf(TradeCalled("janitor at the school")) == Site::School);
		std::vector<int> Far;
		for (int House = 2000; House < 2040; ++House) { Far.push_back(House); }
		while (T.World.FillStreets(Far, 140) > 0) {}
		const size_t People = T.World.Npcs().size();
		std::map<PersonId, int> Worked, Slept, Stranded;
		int Out[24] = {}, Weekday[24] = {};
		for (int Hour = 0; Hour < 24 * 14; ++Hour)
		{
			T.World.AdvanceHour();
			for (const Npc& Person : T.World.Npcs())
			{
				if (Person.Trade < 0) { continue; }
				CHECK(!WalksDowntown(Person) && Person.Duty == Jobless);
				const Plan Now = T.World.PlanOf(Person.Id);
				Worked[Person.Id] += Now.What == Doing::Working || Now.What == Doing::Studying;
				Slept[Person.Id] += T.World.IsSleeping(Person.Id);
				Stranded[Person.Id] = T.World.IsHome(Person.Id) ? 0 : Stranded[Person.Id] + 1;
				CHECK(Stranded[Person.Id] <= 30);
				const bool bSeen = Now.At == Site::Block || (HasBody(Now) && !FactsOf(Now.At).Far);
				Out[T.World.Hour() % 24] += bSeen;
				Weekday[T.World.Hour() % 24] += bSeen && DayOfWeek(T.World.Hour()) < 5;
				CHECK(!HasBody(Now) || !T.World.IsHome(Person.Id));
			}
		}
		CHECK(T.World.Npcs().size() == People);
		int Workers = 0;
		for (const Npc& Person : T.World.Npcs())
		{
			if (Person.Trade < 0) { continue; }
			const Site Work = WorkplaceOf(Person.Trade);
			Workers += Work != Site::Home;
			CHECK(Work == Site::Home ? Worked[Person.Id] == 0 : Worked[Person.Id] >= 14);
			CHECK(Slept[Person.Id] >= 14 * 4);
		}
		for (int HourOfDay = 9; HourOfDay < 18; ++HourOfDay) { CHECK(Weekday[HourOfDay] / 10 >= 15); } // jobs must not empty the streets
		CHECK(Weekday[20] / 10 >= 8 && Weekday[3] / 10 <= 3);
		std::printf("weekdays, by the hour:");
		for (int HourOfDay = 6; HourOfDay < 23; ++HourOfDay) { std::printf(" %d", Weekday[HourOfDay] / 10); }
		std::printf("\n");
		std::printf("40 houses across town: %d people, %d with work. Out and about: %d at 8:00, %d at noon, %d at 17:00, %d at 20:00, %d at 3 in the morning\n", static_cast<int>(Slept.size()), Workers, Out[8] / 14, Out[12] / 14, Out[17] / 14, Out[20] / 14, Out[3] / 14);
		const PersonId Bernadette = Id(T.World, "Bernadette Kowalczyk");
		for (int Street = 0; Street < 20; ++Street) { std::vector<int> Next; for (int Door = 0; Door < 30; ++Door) { Next.push_back(2200 + Street * 40 + Door); } while (T.World.FillStreets(Next, 60) > 0) {} }
		CHECK(T.World.FindNpc(Bernadette) && T.World.FindNpc(Bernadette)->House >= 0 && !T.World.FindNpc(Bernadette)->Quirks.empty());
		const PersonId Rookie = T.World.Arrive(Role::Cop); // somebody new takes over a post only when it's free
		CHECK(T.World.FindNpc(Rookie)->Lodger && T.World.FindNpc(Rookie)->Duty != NoDuty);
	}
	{ // Whoever has a body has somewhere to put it, even when the motel bar is full or somebody just turned up.
		Setup T;
		std::vector<int> Streets;
		for (int House = 500; House < 620; ++House) { Streets.push_back(House); }
		while (T.World.FillStreets(Streets, 400) > 0) {}
		int AtBar = 0, Crowded = 0, Seated = 0;
		for (int Hour = 0; Hour < 24 * 14; ++Hour)
		{
			T.World.AdvanceHour();
			if (Hour % 24 == 12) { T.World.Arrive(Role::Cop); }
			int Now = 0;
			for (const Npc& Person : T.World.Npcs())
			{
				const Plan Next = T.World.PlanOf(Person.Id);
				CHECK(!HasBody(Next) || Next.At == Site::Street || (Next.Stand >= 0 && Next.Stand < static_cast<int>(Stands().size()) && !Stands()[static_cast<size_t>(Next.Stand)].Way.empty()));
				CHECK(!WayTo(Next, Person).empty());
				Now += Next.At == Site::Motel && (Next.What == Doing::Drinking || Next.What == Doing::Working);
				Seated += Next.At == Site::Motel && Next.What == Doing::Drinking && HasBody(Next);
				Crowded += Next.At == Site::Motel && Next.What == Doing::Drinking && Next.Stand < 0;
			}
			AtBar = std::max(AtBar, Now);
		}
		CHECK(AtBar > 6 && Crowded > 0 && Seated > 100); // or this proves nothing
	}
	{ // The pool. Every trait does something, and the lists only name things that exist.
		std::set<std::string> Names;
		for (int Index = 0; Index < static_cast<int>(Quirk::Count); ++Index)
		{
			const QuirkFacts& Facts = FactsOf(static_cast<Quirk>(Index));
			const bool bPushes = Facts.Push.Bravery != 0.f || Facts.Push.Temper != 0.f || Facts.Push.Loyalty != 0.f || Facts.Push.Honesty != 0.f;
			CHECK((bPushes || !Facts.Bends.empty()) && Facts.Common > 0 && Names.insert(Facts.Name).second);
			CHECK(!std::string(Facts.Text).empty() && !std::string(Facts.Hello).empty() && !std::string(Facts.Feeling).empty());
			for (const auto& Bend : Facts.Bends) { CHECK(Bend.second != 1.f); }
		}
		CHECK(Names.size() >= 40 && Interests().size() >= 60 && Trades().size() >= 35 && Aims().size() >= 25);
		CHECK(Clash(Quirk::Hothead, Quirk::Easygoing) && Clash(Quirk::Fearless, Quirk::Timid) && !Clash(Quirk::Hothead, Quirk::BigEater));
		for (const InterestFacts& Next : Interests()) { CHECK(!Next.Wants || ThingCalled(Next.Wants) >= 0); }
		for (const TradeFacts& Next : Trades()) { CHECK(Next.Youngest >= 21 && Next.Youngest < Next.Oldest && Next.Poorest >= 1 && Next.Poorest <= Next.Richest && Next.Richest <= 5); }
	}
	{ // Rolling people: the same dice give the same person, and nobody comes out impossible.
		std::set<std::string> Looks, Kinds;
		int Women = 0, Tall = 0;
		for (int Index = 0; Index < 3000; ++Index)
		{
			Mold From;
			From.Seed = static_cast<unsigned>(Index) * 2654435761u + 11u;
			From.Wealth = 1 + Index % 5;
			From.bCouple = Index % 3 == 0;
			From.Job = Index % 40 == 7 ? Role::Cop : Index % 40 == 8 ? Role::Gangster : Role::Civilian;
			const Npc One = RollPerson(From), Two = RollPerson(From);
			CHECK(One.Name == Two.Name && One.Quirks == Two.Quirks && One.Interests == Two.Interests && One.Aim == Two.Aim && One.Trade == Two.Trade && LooksText(One) == LooksText(Two));
			CHECK(One.Age >= 21 && One.Quirks.size() >= 2 && One.Quirks.size() <= 4 && One.Interests.size() >= 2 && One.Interests.size() <= 3);
			for (size_t A = 0; A < One.Quirks.size(); ++A) { for (size_t B = A + 1; B < One.Quirks.size(); ++B) { CHECK(!Clash(static_cast<Quirk>(One.Quirks[A]), static_cast<Quirk>(One.Quirks[B]))); } }
			CHECK(!One.Name.empty() && !One.Likes.empty() && !One.Dislikes.empty() && !One.Goal.empty() && !One.Backstory.empty() && !One.Secret.empty() && !One.Voice.empty());
			CHECK(One.Looks.Height >= 145 && One.Looks.Height <= 210 && One.Looks.Muscle >= 0 && One.Looks.Muscle <= 100 && One.Looks.Fat >= 0 && One.Looks.Fat <= 100);
			for (float Part : {One.Personality.Bravery, One.Personality.Temper, One.Personality.Loyalty, One.Personality.Honesty}) { CHECK(Part >= 0.f && Part <= 1.f); }
			if (One.Job == Role::Civilian)
			{
				const TradeFacts& Works = Trades()[static_cast<size_t>(One.Trade)];
				CHECK(One.Age >= Works.Youngest && One.Age <= Works.Oldest && From.Wealth >= Works.Poorest && From.Wealth <= Works.Richest && Works.Common > 0);
			}
			else { CHECK(One.Trade == -1); }
			if (One.Aim >= 0)
			{
				const AimFacts& Hopes = Aims()[static_cast<size_t>(One.Aim)];
				CHECK(One.Goal == Hopes.Text && One.GoalProgress < 1.f && One.Age >= Hopes.Youngest && One.Age <= Hopes.Oldest);
				CHECK(!(Hopes.For == GoalFor::Singles && From.bCouple) && !(Hopes.For == GoalFor::Couples && !From.bCouple) && !(Hopes.For == GoalFor::Users && One.Uses < 0));
			}
			Women += One.Woman; Tall += One.Looks.Height >= 185;
			Looks.insert(LooksText(One)); Kinds.insert(std::to_string(One.Quirks[0]) + "," + std::to_string(One.Quirks[1]) + "," + std::to_string(One.Interests[0]) + "," + std::to_string(One.Interests[1]));
		}
		Npc Quick, Slow;
		Quick.Age = 25; Quick.Looks.Muscle = 70; Quick.Looks.Fat = 15; Slow.Age = 80; Slow.Looks.Muscle = 20; Slow.Looks.Fat = 80;
		CHECK(PaceOf(Quick) > 1.05f && PaceOf(Slow) < 0.8f && PaceOf(Npc()) > 0.98f && PaceOf(Npc()) < 1.08f);
		CHECK(Women > 1300 && Women < 1700 && Tall > 50 && Tall < 900);
		CHECK(Looks.size() > 1500 && Kinds.size() > 2900); // hardly ever the same person twice
	}
	{ // A quirk shows in what they do. Take two people who differ in only one thing.
		const auto With = [](Quirk What, const std::function<float(Setup&, PersonId)>& Measure)
		{
			Setup T;
			T.World.FindNpc(T.Priya)->Quirks = {static_cast<int>(What)};
			return Measure(T, T.Priya);
		};
		const auto Trusts = [](Setup& T, PersonId Who) { for (int Day = 0; Day < 3; ++Day) { T.World.HadTalk(T.Jake, Who); T.Wait(24); } return T.World.OpinionOf(Who, T.Jake).Trust; };
		CHECK(With(Quirk::Outgoing, Trusts) > With(Quirk::Shy, Trusts) + 0.5f);
		const auto Hurts = [](Setup& T, PersonId Who) { ApplyTone(T.World, Who, T.Jake, "insult", {}); return T.World.OpinionOf(Who, T.Jake).Trust; };
		CHECK(With(Quirk::Hothead, Hurts) < With(Quirk::Easygoing, Hurts));
		const auto Fears = [](Setup& T, PersonId Who) { ApplyTone(T.World, Who, T.Jake, "threat", {}); return T.World.OpinionOf(Who, T.Jake).Fear; };
		CHECK(With(Quirk::Timid, Fears) > With(Quirk::Fearless, Fears));
		const auto Spreads = [](Setup& T, PersonId Who)
		{
			T.World.Commit(Deed::Robbery, T.Jake, T.Marcus, Place::City, {Who});
			T.Wait(48);
			int Heard = 0;
			for (const Npc& Person : T.World.Npcs()) { for (const Memory& Known : Person.Memories) { Heard += Known.ToldBy == Who; } }
			return static_cast<float>(Heard);
		};
		CHECK(With(Quirk::TightLipped, Spreads) == 0.f);
	}
	{ // What they say follows from who they are.
		Setup T;
		const PersonId Who = T.World.MeetHousehold(40)[0];
		Npc& Person = *T.World.FindNpc(Who);
		Person.Quirks = {static_cast<int>(Quirk::Gloomy)};
		Person.Personality.Bravery = Person.Personality.Honesty = 0.8f; // neither scared to talk nor hiding it
		TalkState State;
		CHECK(OpenTalk(T.World, Who, T.Jake, State) == FactsOf(Quirk::Gloomy).Hello);
		CHECK(Has(HearLine(T.World, Who, T.Jake, State, "How are you?").Say, FactsOf(Quirk::Gloomy).Feeling));
		CHECK(Has(Ask(T.World, Who, T.Jake, "What do you do for a living?").Say, Trades()[static_cast<size_t>(Person.Trade)].Line));
		CHECK(Has(Ask(T.World, Who, T.Jake, "What do you want out of life?").Say, Person.Goal));
		bool bLikes = false;
		const std::string Fun = Ask(T.World, Who, T.Jake, "What do you do for fun?").Say;
		for (int Love : Person.Interests) { bLikes |= Has(Fun, Interests()[static_cast<size_t>(Love)].Line); }
		CHECK(bLikes);
		T.World.Commit(Deed::Robbery, T.Sal, T.Marcus, Place::City, {Who});
		CHECK(Has(Ask(T.World, Who, T.Jake, "Heard any news?").Say, "Marcus"));
		Person.Quirks = {static_cast<int>(Quirk::TightLipped)};
		CHECK(!Has(Ask(T.World, Who, T.Jake, "Heard any news?").Say, "Marcus"));
		Person.Wants = Wish();
		CHECK(Has(Ask(T.World, Who, T.Jake, "Can I help you with anything?").Say, "ask") || Has(Ask(T.World, Who, T.Jake, "Can I help you with anything?").Say, "Ask me tomorrow"));
		Person.Wants.Kind = static_cast<int>(WishKind::Thing); Person.Wants.What = ThingCalled("a fishing rod"); Person.Wants.Pay = 55; Person.Wants.Until = T.World.Hour() + 40;
		CHECK(Has(Ask(T.World, Who, T.Jake, "Do you need anything?").Say, "a fishing rod") && Has(Ask(T.World, Who, T.Jake, "Do you need anything?").Say, "55"));
		const std::string Prompt = BuildNpcPrompt(T.World, Who, T.Jake);
		CHECK(Has(Prompt, FactsOf(Quirk::TightLipped).Text) && Has(Prompt, "a fishing rod") && Has(Prompt, Interests()[static_cast<size_t>(Person.Interests[0])].Name));
	}
	{ // What the card shows grows with how well you know them.
		Setup T;
		const PersonId Who = T.World.MeetHousehold(40)[0];
		Npc& Person = *T.World.FindNpc(Who);
		Person.Quirks = {static_cast<int>(Quirk::Hothead), static_cast<int>(Quirk::HardWorker), static_cast<int>(Quirk::Romantic)};
		CHECK(T.World.CardOf(T.Jake, Who).Traits.empty() && !T.World.CardOf(T.Jake, Who).Looks.empty()); // you can see how they're built, not what they're like
		Chat(T.World, Who, T.Jake);
		CHECK(T.World.NoticedIn(T.Jake, Who).size() == 1);
		Person.Opinions[T.Jake].Trust = 10.f;
		CHECK(T.World.NoticedIn(T.Jake, Who).size() == 2);
		Person.Opinions[T.Jake].Trust = 50.f;
		const PersonCard Card = T.World.CardOf(T.Jake, Who);
		CHECK(Has(Card.Traits, "Hothead") && Has(Card.Traits, "hard worker") && Has(Card.Traits, "romantic") && Has(Card.Dream, Person.Goal));
	}
	{ // Doing people a favor.
		Setup T;
		T.Begin();
		Nearby Here;
		Here.Who = T.World.MeetHousehold(40)[0];
		const auto Person = [&]() -> Npc& { return *T.World.FindNpc(Here.Who); };
		const auto Wants = [&](WishKind Kind, int What, int Pay) { Person().Wants.Kind = static_cast<int>(Kind); Person().Wants.What = What; Person().Wants.Pay = Pay; Person().Wants.Until = T.World.Hour() + 48; };
		Person().Quirks = {static_cast<int>(Quirk::Loyal)};
		Wants(WishKind::Lunch, 0, 0);
		CHECK(!T.Can(Here, Act::GrantWish)); // you don't know they're hungry until you talk
		Chat(T.World, Here.Who, T.Jake);
		CHECK(T.Can(Here, Act::GrantWish));
		T.Me().Carried = 5;
		T.Go(Here, Act::GrantWish);
		CHECK(T.Me().Carried == 5 && Person().Wants.Kind == static_cast<int>(WishKind::Lunch));
		T.Me().Carried = 100; T.Me().Hunger = 60;
		const float Before = Person().Opinions[T.Jake].Trust;
		CHECK(Has(T.Go(Here, Act::GrantWish), "sandwiches") && T.Me().Carried == 88 && T.Me().Hunger < 60 && Person().Opinions[T.Jake].Trust > Before + 4.f);
		CHECK(!T.Can(Here, Act::GrantWish));

		const int Rod = ThingCalled("a fishing rod");
		Wants(WishKind::Thing, Rod, 55);
		CHECK(!T.Can(Here, Act::GrantWish)); // you don't have one
		T.Me().Bag[Rod].Count = 2; T.Me().Bag[Rod].Value = 100;
		T.Go(Here, Act::GrantWish);
		CHECK(T.Me().Carried == 143 && T.Me().Bag[Rod].Count == 1 && T.Me().Bag[Rod].Value == 50 && Person().Wants.Kind == 0);

		Wants(WishKind::Loan, 0, 100);
		Person().Personality.Honesty = 1.f;
		T.Go(Here, Act::GrantWish);
		CHECK(T.Me().Carried == 43 && Person().Owes == 115 && Person().OwesTo == T.Jake);
		{ Sim Loaded; CHECK(Loaded.Load(T.World.Save()) && Loaded.FindNpc(Here.Who)->Owes == 115 && Loaded.Save() == T.World.Save()); }
		const int Broke = T.Me().Carried + T.Me().Stashed;
		for (int Day = 0; Day < 14 && Person().Owes > 0; ++Day) { T.Wait(24); }
		CHECK(Person().Owes == 0 && Person().OwesTo == Nobody && T.Me().Carried + T.Me().Stashed > Broke);

		for (int Chore = 0; Chore < static_cast<int>(Chores().size()); ++Chore)
		{
			Person().Where = Place::City;
			Wants(WishKind::Help, Chore, 40);
			const int Had = T.Me().Carried;
			const std::string Text = T.DoAndPlay(Here, Act::GrantWish);
			CHECK(!T.World.GameOf(T.Jake) && T.Me().Carried == Had + 40 && Has(Text, "$40") && Person().Wants.Kind == 0);
		}
		Wants(WishKind::Help, 0, 40);
		CHECK(Has(Ask(T.World, Here.Who, T.Jake, "Got any work for me?").Say, Chores()[0].Doing));
	}
	{ // Goals come true, and change somebody's life.
		Setup T;
		T.Begin();
		const auto AimAt = [&](PersonId Who, GoalEnd End)
		{
			Npc& Person = *T.World.FindNpc(Who);
			for (int Index = 0; Index < static_cast<int>(Aims().size()); ++Index) { if (Aims()[static_cast<size_t>(Index)].End == End) { Person.Aim = Index; Person.Goal = Aims()[static_cast<size_t>(Index)].Text; } }
			Person.GoalProgress = 1.f;
			Chat(T.World, Who, T.Jake); // so it's news
		};
		const auto Single = [&](int From) { for (int House = From;; ++House) { const std::vector<PersonId> Family = T.World.MeetHousehold(House); if (Family.size() == 1) { return Family[0]; } } };
		WorldEvent News;

		const PersonId Bride = Single(200);
		T.World.FindNpc(Bride)->Quirks = {static_cast<int>(Quirk::Romantic)};
		AimAt(Bride, GoalEnd::Marries);
		CHECK(T.World.Direct(News) && Has(News.Text, "got married"));
		const Npc* Wed = T.World.FindNpc(Bride);
		int Spouses = 0;
		for (const auto& Tie : Wed->Ties) { if (Tie.second == "wife" || Tie.second == "husband") { ++Spouses; CHECK(T.World.FindNpc(Tie.first)->House == Wed->House && T.World.FindNpc(Tie.first)->Age >= 21); } }
		CHECK(Spouses == 1 && Wed->GoalDone && Wed->GoalProgress == 0.f && Wed->Goal != "find somebody to marry");

		const PersonId Recruit = Single(300);
		AimAt(Recruit, GoalEnd::JoinsPolice);
		CHECK(T.World.Direct(News) && T.World.FindNpc(Recruit)->Job == Role::Cop && Has(T.World.NameOf(Recruit), "Officer "));

		const PersonId Quits = Single(400);
		T.World.FindNpc(Quits)->Uses = 0;
		AimAt(Quits, GoalEnd::GetsClean);
		CHECK(T.World.Direct(News) && T.World.FindNpc(Quits)->Uses == -1);

		const PersonId Leaves = Single(500);
		const int House = T.World.FindNpc(Leaves)->House;
		AimAt(Leaves, GoalEnd::Leaves);
		T.World.FindNpc(Leaves)->CrewOf = T.Jake;
		CHECK(T.World.Direct(News) && T.World.FindNpc(Leaves)->Where == Place::City); // not while they work for you
		T.World.FindNpc(Leaves)->CrewOf = Nobody;
		AimAt(Leaves, GoalEnd::Leaves);
		const std::string Mover = T.World.NameOf(Leaves);
		CHECK(T.World.Direct(News) && T.World.FindNpc(Leaves)->Where == Place::Away && !IsAround(*T.World.FindNpc(Leaves)));
		CHECK(T.World.IsVacant(House) && T.World.MeetHousehold(House).empty()); // for sale
		Nearby Here;
		Here.Who = Leaves;
		CHECK(!T.Can(Here, Act::Kidnap) && !T.Can(Here, Act::GetToKnow));
		{ Sim Loaded; CHECK(Loaded.Load(T.World.Save()) && Loaded.IsVacant(House) && Loaded.Save() == T.World.Save()); }
		T.Wait(9 * 24);
		CHECK(!T.World.IsVacant(House));
		const std::vector<PersonId> Next = T.World.MeetHousehold(House);
		CHECK(!Next.empty() && T.World.NameOf(Next[0]) != Mover); // somebody else lives there now
	}
	{ // Filling the streets. The town never holds too many people, and the ones you know are always there.
		Sim World(3);
		BuildStarterTown(World);
		const PersonId Me = World.AddPlayer("Player One");
		const size_t Start = World.Npcs().size(); // written by hand, and never forgotten
		std::vector<int> East, West;
		for (int Index = 0; Index < 60; ++Index) { East.push_back(100 + Index); West.push_back(2000 + Index); }
		for (int Turn = 0; Turn < 200; ++Turn) { World.FillStreets(East, 60); }
		const size_t Full = World.Npcs().size();
		CHECK(Full > Start + 40 && Full < Start + 75);
		const PersonId Friend = World.MeetHousehold(100)[0];
		const std::string FriendName = World.NameOf(Friend);
		Chat(World, Friend, Me);
		std::map<int, std::string> Before;
		std::set<std::string> Names;
		for (const Npc& Person : World.Npcs()) { CHECK(Names.insert(Person.Name).second); if (Person.House >= 100 && Person.House < 160) { Before[Person.House] += Person.Name + ", " + LooksText(Person) + ". "; } }
		for (int Turn = 0; Turn < 200; ++Turn) { World.FillStreets(West, 60); }
		CHECK(World.Npcs().size() < Start + 85);
		CHECK(World.FindNpc(Friend) && World.NameOf(Friend) == FriendName);
		for (const Npc& Person : World.Npcs()) { for (const auto& Tie : Person.Ties) { CHECK(World.FindNpc(Tie.first)); } }
		int There = 0, Stayed = 0;
		for (const Npc& Person : World.Npcs()) { There += Person.House >= 2000 && Person.House < 2060; Stayed += Person.House >= 100 && Person.House < 160; }
		CHECK(There >= 40 && Stayed > 0 && Stayed < 20);
		for (int Turn = 0; Turn < 200; ++Turn) { World.FillStreets(East, 60); }
		std::map<int, std::string> After;
		for (const Npc& Person : World.Npcs()) { if (Before.count(Person.House)) { After[Person.House] += Person.Name + ", " + LooksText(Person) + ". "; } }
		int Same = 0;
		for (const auto& Home : After) { Same += Home.second == Before[Home.first]; }
		CHECK(After.size() >= 30 && Same >= static_cast<int>(After.size()) - 1); // they were there all along. One may have a new first name, if somebody took theirs
		std::set<std::string> Owners; // but a new game has other people in the same house
		for (unsigned Seed = 1; Seed <= 20; ++Seed) { Sim Other(Seed); Owners.insert(Other.NameOf(Other.MeetHousehold(100)[0])); Owners.insert(Other.NameOf(Other.Arrive(Role::Civilian))); }
		CHECK(Owners.size() >= 36);
		{ Sim Later; CHECK(Later.Load(World.Save()) && Later.NameOf(Later.MeetHousehold(3999)[0]) == World.NameOf(World.MeetHousehold(3999)[0])); } // and a saved one keeps its own
		{ // Towns saved before towns were different still load, with the people they had.
			Sim Old(1);
			BuildStarterTown(Old);
			const std::string Neighbor = Old.NameOf(Old.MeetHousehold(100)[0]), Saved = Old.Save();
			const size_t Line = Saved.find('\n'), Tab = Saved.rfind('\t', Line);
			Sim Later;
			CHECK(Later.Load(Saved.substr(0, Tab) + Saved.substr(Line)) && Later.NameOf(Later.MeetHousehold(100)[0]) == Neighbor && Later.Save() == Saved);
		}
		Sim Loaded;
		CHECK(Loaded.Load(World.Save()) && Loaded.Save() == World.Save());
		for (int Hour = 0; Hour < 24 * 20; ++Hour) { World.AdvanceHour(); WorldEvent News; World.Direct(News); World.FillStreets(East, 60); }
		CHECK(Loaded.Load(World.Save()) && Loaded.Save() == World.Save());
		for (const Npc& Person : World.Npcs()) { CHECK(Person.Age >= 21); }
		size_t Biggest = 0; // three months of walking from one end of town to the other, talking to nobody
		for (int Hour = 0; Hour < 24 * 90; ++Hour)
		{
			std::vector<int> Street;
			for (int Door = 0; Door < 20; ++Door) { Street.push_back(3000 + Hour / 12 * 7 + Door); }
			for (int Door = 0; Door < 4; ++Door) { World.FillStreets(Street, 60); }
			World.AdvanceHour();
			WorldEvent News;
			World.Direct(News);
			Biggest = std::max(Biggest, World.Npcs().size());
		}
		CHECK(Biggest < Start + 130);
		std::printf("three months of strangers: never more than %d people in memory\n", static_cast<int>(Biggest));
		const PersonId Fresh = World.Arrive(Role::Civilian), Officer = World.Arrive(Role::Cop);
		CHECK(World.FindNpc(Fresh)->House == -1 && World.FindNpc(Fresh)->Trade >= 0 && World.NameOf(Fresh) != World.NameOf(World.Arrive(Role::Civilian)) && World.FindNpc(Officer)->Job == Role::Cop);
	}
	{ // The unrest moves on by itself, takes its tax, and lets go again. Every stage survives a save.
		Setup T;
		T.Begin();
		T.World.FindPlayer(T.Jake)->Employer = 4;
		const int Pay = T.World.Wage(T.Jake);
		T.Wait(24 * 9);
		CHECK(T.World.Uprising().Stage == 0 && T.World.WarTax() == 0 && T.World.StandOf(T.Dee) == 0 && T.World.Save().find("UNREST") == std::string::npos);
		std::set<int> Stages;
		int Before = 0, Arrivals = 0;
		for (int Hour = 0; Hour < 24 * 110; ++Hour)
		{
			T.World.AdvanceHour();
			const Unrest& Now = T.World.Uprising();
			if (Now.Stage == Before) { continue; }
			CHECK(Now.Stage == Before + 1 || Now.Stage == static_cast<int>(UnrestStage::Lost) || Before == static_cast<int>(UnrestStage::Lost));
			Before = Now.Stage;
			Stages.insert(Now.Stage);
			CHECK(!T.World.UnrestText(T.Jake).empty());
			Sim Loaded;
			CHECK(Loaded.Load(T.World.Save()) && Loaded.Save() == T.World.Save());
			for (int Later = 0; Later < 60; ++Later) { Loaded.AdvanceHour(); }
			Sim Again;
			CHECK(Again.Load(T.World.Save()));
			for (int Later = 0; Later < 60; ++Later) { Again.AdvanceHour(); }
			CHECK(Again.Save() == Loaded.Save());
			T.World.FindPlayer(T.Jake)->Employer = 4;
			if (Now.Stage == static_cast<int>(UnrestStage::Occupied))
			{
				CHECK(T.World.Hour() / 24 > 35 && T.World.Wage(T.Jake) < Pay); // a long time coming
				int Soldiers = 0;
				for (const Npc& Person : T.World.Npcs()) { if (Person.Job == Role::Soldier && Person.Alive) { ++Soldiers; CHECK(Person.Where == Place::City && Person.Age >= 21 && T.World.StandOf(Person.Id) < 0); } }
				CHECK(Soldiers == 7); // the same ones come back
				++Arrivals;
			}
		}
		CHECK(Arrivals == 2 && Stages.count(static_cast<int>(UnrestStage::Lost)) && !Stages.count(static_cast<int>(UnrestStage::Won))); // nobody lifted a finger
		if (T.World.Uprising().Stage != static_cast<int>(UnrestStage::Occupied)) { for (const Npc& Person : T.World.Npcs()) { CHECK(Person.Job != Role::Soldier || Person.Where == Place::Away || !Person.Alive); } }
	}
	{ // Standing with the town: march, read the files, print them, build, hold the line, and the troops go home.
		Setup T;
		T.Begin();
		Nearby Court, Library, Avenue, Police;
		Court.Work = 9; Library.Work = 1; Avenue.Work = 0; Police.Work = 6; // the attorney's office is in the courthouse too
		CHECK(Sim::PostAt(Court) == 1 && Sim::PostAt(Avenue) == 0 && Sim::PostAt(Library) == -1);
		Nearby Road;
		Road.Post = 3;
		CHECK(Sim::PostAt(Road) == 3 && T.World.PostState(3) == -1 && PostPlaces().size() == static_cast<size_t>(PostCount));
		CHECK(!T.Can(Court, Act::March) && !T.Can(Library, Act::DigRecords));
		for (int Day = 0; Day < 90 && T.World.Uprising().Stage < static_cast<int>(UnrestStage::Won); ++Day)
		{
			for (int Hour = 0; Hour < 24; ++Hour)
			{
				T.World.AdvanceHour();
				Player& P = *T.World.FindPlayer(T.Jake);
				P.Sheltered = 1; P.Hunger = P.Tired = P.Stress = 0;
				P.Flesh = Body();
				const Unrest Now = T.World.Uprising();
				if (Now.Stage < static_cast<int>(UnrestStage::Protests) || T.World.InCustody(T.Jake)) { continue; }
				const auto Try = [&](const Nearby& Where, Act What) { return T.Can(Where, What) && !T.DoAndPlay(Where, What).empty(); };
				Try(Court, Act::March);
				Try(Library, Act::DigRecords);
				Try(Avenue, Act::PublishFiles);
				if (Try(Avenue, Act::JoinTown)) { CHECK(!T.Can(Avenue, Act::JoinTown) && !T.Can(Police, Act::JoinTroops)); }
				if (Now.PushAt < 0) { continue; }
				Nearby Post;
				Post.Work = Sim::PostWork(Now.PushAt);
				P.Boards = 4;
				if (Try(Post, Act::Barricade)) { CHECK(T.World.PostState(Now.PushAt) == T.World.Uprising().Works[Now.PushAt] && T.World.PlaceName(T.Jake, Post).find("barricaded") != std::string::npos && P.Boards == 0 && T.World.Uprising().Works[Now.PushAt] > Now.Works[Now.PushAt]); }
				if (Try(Post, Act::HoldLine)) { CHECK(!T.Can(Post, Act::HoldLine)); }
			}
		}
		CHECK(T.World.Uprising().Stage == static_cast<int>(UnrestStage::Won) && T.World.Uprising().Leaked == 1 && T.World.WarTax() == 0 && !T.World.IsCurfew());
		CHECK(T.World.FindPlayer(T.Jake)->Part.Stood >= 2 && T.World.FindPlayer(T.Jake)->Part.Side == static_cast<int>(Side::None));
		for (const Npc& Person : T.World.Npcs()) { CHECK(Person.Job != Role::Soldier || Person.Where == Place::Away || !Person.Alive); CHECK(!T.World.IsDetained(Person.Id)); }
		CHECK(!T.Can(Court, Act::March));
		const int Day = T.World.Hour() / 24;
		T.Wait(24 * 30);
		CHECK(T.World.Uprising().Stage == static_cast<int>(UnrestStage::Won) && T.World.Hour() / 24 == Day + 30); // and that's the end of it
	}
	{ // Working for the troops, being caught at it from the other side, and what a truce forgives.
		Setup T;
		T.Begin();
		for (int Hour = 0; Hour < 24 * 70 && T.World.Uprising().Stage != static_cast<int>(UnrestStage::Occupied); ++Hour) { T.Wait(1); }
		Player& P = *T.World.FindPlayer(T.Jake);
		P.Stashed = 5000;
		P.Flesh = Body();
		Nearby Avenue, Police, Court;
		Avenue.Work = 0; Police.Work = 6; Court.Work = 2;
		CHECK(T.Can(Police, Act::JoinTroops) && !T.Can(Avenue, Act::ManCheckpoint));
		T.World.Do(T.Jake, Police, Act::JoinTroops, 0);
		const int Pocket = P.Carried;
		T.DoAndPlay(Avenue, Act::ManCheckpoint);
		CHECK(P.Carried > Pocket);
		T.Wait(1);
		// Give up somebody who stands with the town.
		PersonId Rebel = Nobody;
		for (const Npc& Person : T.World.Npcs()) { Nearby Close; Close.Who = Person.Id; if (Rebel == Nobody && T.Can(Close, Act::Inform)) { Rebel = Person.Id; } }
		CHECK(Rebel != Nobody && T.World.StandOf(Rebel) >= 25);
		Nearby Close;
		Close.Who = Rebel;
		T.World.Do(T.Jake, Close, Act::Inform, 0);
		CHECK(T.World.IsDetained(Rebel) && T.World.FindNpc(Rebel)->Where == Place::Jail && T.World.CardOf(T.Jake, Rebel).About.find("taken by the troops") != std::string::npos);
		T.Wait(73);
		CHECK(!T.World.IsDetained(Rebel) && T.World.FindNpc(Rebel)->Where != Place::Jail);
		// Change sides, and get caught.
		P.Part.LastSide = T.World.Hour() - 24;
		CHECK(T.Can(Avenue, Act::JoinTown) == !(T.World.Uprising().Taken & 1));
		P.Part.Side = static_cast<int>(Side::Town);
		P.Part.Marked = T.World.Hour() + 30;
		PersonId Trooper = Nobody;
		for (const Npc& Person : T.World.Npcs()) { if (Person.Job == Role::Soldier && Person.Name != "Captain Stroud") { Trooper = Person.Id; } }
		CHECK(T.World.ReactTo(Trooper, T.Jake) == Reaction::Arrest && T.World.ReactTo(T.Dee, T.Jake) != Reaction::Arrest);
		Nearby Soldier;
		Soldier.Who = Trooper;
		for (Act What : {Act::Kidnap, Act::Recruit, Act::PickPocket, Act::DemandMoney, Act::Pressure}) { CHECK(!T.Can(Soldier, What)); }
		T.World.Arrest(T.Jake);
		CHECK(P.Charges.size() == 1 && P.Charges[0].What == Crime::CivilDisorder && P.Part.Marked == 0);
		for (int Hour = 0; Hour < 24 * 3 && P.Stage != static_cast<int>(CourtStage::Bond); ++Hour) { T.Wait(1); }
		T.World.Do(T.Jake, Court, Act::PostBail, 0);
		CHECK(!T.World.InCustody(T.Jake));
		P.Practice[static_cast<int>(Skill::Charisma)] = 5000;
		CHECK(T.World.GetToKnow(T.Jake, Trooper) != "");
		bool bTruce = false;
		for (int Hour = 0; Hour < 24 * 12 && T.World.Uprising().Stage == static_cast<int>(UnrestStage::Occupied) && !bTruce; ++Hour)
		{
			P.Practice[static_cast<int>(Skill::Fighting)] = 5000;
			Nearby Post;
			Post.Work = Sim::PostWork(T.World.Uprising().PushAt);
			P.Boards = 4;
			P.Part.Marked = 0;
			P.Flesh = Body();
			P.Sheltered = 1;
			if (T.Can(Post, Act::Barricade)) { T.DoAndPlay(Post, Act::Barricade); }
			if (T.Can(Post, Act::HoldLine)) { T.DoAndPlay(Post, Act::HoldLine); }
			if (T.Can(Court, Act::Broker) && !P.Charges.empty()) { T.DoAndPlay(Court, Act::Broker); bTruce = true; continue; }
			T.Wait(1);
		}
		CHECK(bTruce && T.World.Uprising().Stage == static_cast<int>(UnrestStage::Truce) && P.Charges.empty() && P.Stage == static_cast<int>(CourtStage::None) && T.World.WarTax() == 3);
	}
	{ // Talk enough people down and the troops never come. And curfew is curfew.
		Setup T;
		T.Begin();
		Nearby Police;
		Police.Work = 6;
		int Fines = 0;
		for (int Hour = 0; Hour < 24 * 80 && T.World.Uprising().Stage <= static_cast<int>(UnrestStage::RevoltTalk); ++Hour)
		{
			T.Wait(1);
			if (T.Can(Police, Act::JoinTroops)) { T.World.Do(T.Jake, Police, Act::JoinTroops, 0); }
			for (const PersonId Who : {T.Dee, T.Tomas, T.Marcus, T.Nix, T.Joy}) { Nearby Close; Close.Who = Who; if (T.Can(Close, Act::WinOver)) { T.DoAndPlay(Close, Act::WinOver); break; } }
		}
		CHECK(T.World.Uprising().Stage == static_cast<int>(UnrestStage::Truce));
		for (const Npc& Person : T.World.Npcs()) { CHECK(Person.Job != Role::Soldier); }
		Setup Late;
		Late.Begin();
		int Guards = 0, Marchers = 0, Indoors = 0;
		for (int Hour = 0; Hour < 24 * 70 && Late.World.Uprising().Stage != static_cast<int>(UnrestStage::Occupied); ++Hour) { Late.Wait(1); }
		Player& P = *Late.World.FindPlayer(Late.Jake);
		P.Lives = static_cast<int>(Home::Apartment);
		for (int Hour = 0; Hour < 24 * 4 && Late.World.Uprising().Stage == static_cast<int>(UnrestStage::Occupied); ++Hour)
		{
			P.Carried = 500; P.Asleep = 0; P.InHospital = 0; P.Flesh = Body(); P.Hunger = P.Tired = P.Cold = 0; P.Goods[0] = 5;
			const bool bDark = Late.World.Hour() % 24 >= 21 || Late.World.Hour() % 24 < 4; // what the next hour will be
			Late.World.TakeMessages(Late.Jake);
			Late.World.AdvanceHour();
			for (const std::string& Line : Late.World.TakeMessages(Late.Jake)) { if (Line.find("after curfew") != std::string::npos) { ++Fines; CHECK(bDark && Late.World.IsCurfew() && P.Goods[0] == 0); } }
			if (Late.World.Uprising().Stage != static_cast<int>(UnrestStage::Occupied)) { break; }
			// It shows in everybody's day: soldiers stand their posts around the clock, the angry march after work, and at curfew the street empties.
			for (const Npc& Person : Late.World.Npcs())
			{
				if (!Person.Alive || Person.HeldBy != Nobody || Person.Where != Place::City || Late.World.IsOut(Person.Id)) { continue; }
				const Plan Now = Late.World.PlanOf(Person.Id);
				CHECK((Person.Job == Role::Soldier) == (Now.What == Doing::Guarding));
				if (Person.Job == Role::Soldier) { ++Guards; CHECK(!Late.World.IsSleeping(Person.Id) && Late.World.PlanText(Person.Id).find("on guard at ") == 0); }
				if (Now.What == Doing::Marching) { ++Marchers; CHECK(HasBody(Now) && Late.World.StandOf(Person.Id) > 0 && Late.World.PlanText(Person.Id) == "marching on 5th Avenue"); }
				if (Late.World.IsCurfew() && Person.House >= 0 && Now.What != Doing::Working && Now.What != Doing::Commuting && Now.What != Doing::Studying) { ++Indoors; CHECK(Now.At == Site::Home); }
			}
		}
		CHECK(Fines > 0 && Guards > 0 && Marchers > 0 && Indoors > 0);
	}
	{ // Everybody has an opinion, and not the same one. Nobody blames a people for what a government did, and they stop you if you do.
		std::set<std::string> Said;
		int For = 0, Against = 0, Torn = 0;
		for (unsigned Seed = 1; Seed <= 3; ++Seed)
		{
			Setup T(Seed);
			T.Begin();
			for (int House = 0; House < 12; ++House) { T.World.MeetHousehold(House * 5 + static_cast<int>(Seed)); }
			for (int Hour = 0; Hour < 24 * 60; ++Hour)
			{
				T.World.AdvanceHour();
				if (Hour % 60) { continue; }
				for (const Npc& Person : T.World.Npcs())
				{
					if (!Person.Alive) { continue; }
					const int Stand = T.World.StandOf(Person.Id);
					if (T.World.Uprising().Stage) { ++(Stand >= 25 ? For : Stand <= -25 ? Against : Torn); }
					for (const std::string& Line : T.World.PoliticsOf(Person.Id)) { Said.insert(Line); }
				}
			}
			CHECK(BuildNpcPrompt(T.World, T.Dee, T.Jake).find("Never blame a people or a religion") != std::string::npos);
			const std::string Answer = Ask(T.World, T.Dee, T.Jake, "What do you think about the war?").Say;
			CHECK(Said.count(Answer) || Answer.size() > 10);
			TalkState Talk;
			OpenTalk(T.World, T.Joy, T.Jake, Talk);
			const TalkResult Stopped = HearLine(T.World, T.Joy, T.Jake, Talk, "It's the Jews who started this war.");
			CHECK(Stopped.PlayerTone == "insult");
			const TalkResult Plain = HearLine(T.World, T.Joy, T.Jake, Talk, "Are you Jewish?");
			CHECK(Plain.PlayerTone == "neutral");
		}
		std::printf("where people stand on the unrest: %d for it, %d against, %d torn\n", For, Against, Torn);
		CHECK(For > 0 && Against > 0 && Torn > 0 && Said.size() > 30);
		for (const std::string& Line : Said) { for (const char* Word : {"Jew", "Zionis", "Muslim", "Arab"}) { CHECK(Line.find(Word) == std::string::npos); } }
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
		CHECK(Reads(Loaded, T.Jake) == Reads(T.World, T.Jake));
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
