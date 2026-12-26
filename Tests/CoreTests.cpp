// Tests for the NPC brain. No Unreal needed: see README.
#include "StarterTown.h"
#include "TownTalk.h"
#include <algorithm>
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
			if (!bWell) { Next.Choice = StyleOf(World.GameOf(Jake)->Kind) == GameStyle::Grid ? (Move % 2 ? 0 : 2) : Next.Choice == 0 ? 1 : 0; Next.Value = StyleOf(World.GameOf(Jake)->Kind) == GameStyle::Dial ? (Next.Value > 0.5f ? 0.f : 1.f) : 0.f; }
			Text = World.PlayMove(Jake, Here, Next);
		}
		return Text;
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
static bool Has(const std::string& Text, const std::string& Part) { return Text.find(Part) != std::string::npos; }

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
		std::printf("goals reached in 30 quiet days: %d of 9\n", Reached);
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
	}
	{ // Honest work pays into the bank by the hour, and showing up matters.
		Setup T;
		T.Begin();
		Nearby Store; Store.Work = 0;
		Nearby Hospital; Hospital.Work = 3;
		T.World.Do(T.Jake, Hospital, Act::Apply, 0);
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
	{ // Needs: food, sleep, and a month at your parents' house.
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
		CHECK(T.World.TakeHarm(T.Jake) > 0 && T.World.TakeHarm(T.Jake) == 0); // starving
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
		T.World.Do(T.Jake, Tomas, Act::OfferGoods, 0);
		T.World.Do(T.Jake, Tomas, Act::OfferGoods, 0); // once a day
		CHECK(T.World.FindPlayer(T.Jake)->Carried == 170 && T.World.FindPlayer(T.Jake)->Goods[0] == 16);
		Nearby Ruiz; Ruiz.Who = T.Ruiz;
		T.World.Do(T.Jake, Ruiz, Act::OfferGoods, 0);
		CHECK(T.World.ReactTo(T.Ruiz, T.Jake) == Reaction::Arrest);
		T.World.Arrest(T.Jake);
		bool bWeight = false;
		for (const Charge& Of : T.World.FindPlayer(T.Jake)->Charges) { bWeight = bWeight || Of.What == Crime::DrugsH; } // 448 grams
		CHECK(bWeight && T.World.FindPlayer(T.Jake)->Goods[0] == 0);
	}
	{ // Any house: the same people every time, a look inside, a burglary, and a ransom.
		int Paid = 0, Caught = 0, Taken = 0, Couples = 0, Alarms = 0, Awake = 0;
		for (int House = 0; House < 300; ++House)
		{
			Setup T(static_cast<unsigned>(House) + 1);
			T.Begin();
			Nearby Here; Here.House = House;
			const std::vector<PersonId> Family = T.World.MeetHousehold(House);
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
		std::printf("300 houses: %d couples, %d alarms, %d people home at 8:00, %d taken, %d paid, %d called the police\n", Couples, Alarms, Awake, Taken, Paid, Caught);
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
			if (!Sim::LookUpHouse(House).Alarm && !Sim::LookUpHouse(House).Dog) { break; }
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
		for (int Hour = 0; Hour < 9 * 24; ++Hour) { T.World.AdvanceHour(); }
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
		for (int Kind = 0; Kind < static_cast<int>(GameKind::Count); ++Kind)
		{
			for (unsigned Seed = 1; Seed <= 400; ++Seed)
			{
				MiniGame Game(static_cast<GameKind>(Kind), Seed);
				for (Game.Round = 0; Game.Round < 4; ++Game.Round)
				{
					const GameBoard Board = BoardOf(Game);
					CHECK(!Board.Title.empty() && !Board.Prompt.empty() && Board.Style == StyleOf(Game.Kind));
					if (Board.Style == GameStyle::Pick)
					{
						CHECK(Board.Options.size() >= 4 && Board.Answer >= 0 && Board.Answer < static_cast<int>(Board.Options.size()));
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
				CHECK(T.World.GameOf(T.Jake) && IsWork(T.World.GameOf(T.Jake)->Kind) && !T.Can(Here, Act::EndShift));
				CHECK(!T.Play(Here, bWell).empty());
				CHECK(!T.World.GameOf(T.Jake) && !T.Can(Here, Act::WorkTask));
				Paid[bWell ? 0 : 1] += Me.Stashed;
				CHECK(!bWell || Me.Stashed * 10 >= T.World.Wage(T.Jake) * 7);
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
		for (int Kind = 0; Kind < 5; ++Kind)
		{
			int Worth = 0, Empty = 0;
			for (int Number = 0; Number < 4000; ++Number)
			{
				const Haul Found = Sim::HaulOf(static_cast<StashKind>(Kind), Number * 7919, 3);
				const Haul Again = Sim::HaulOf(static_cast<StashKind>(Kind), Number * 7919, 3);
				CHECK(Found.Cash == Again.Cash && Found.Things == Again.Things);
				Worth += Found.Cash;
				Empty += Found.Cash == 0 && Found.Things.empty();
				for (int Thing : Found.Things) { Worth += Things()[static_cast<size_t>(Thing)].Value; }
			}
			std::printf("%s: worth $%d on average, empty %d%% of the time\n", Names[Kind], Worth / 4000, Empty / 40);
			CHECK(Worth / 4000 < 100 && Empty < 3400);
		}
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
				if (!Next(4)) { Here.Work = static_cast<int>(Next(6)); }
				if (!Next(4)) { Here.Spot = static_cast<int>(Next(4)); }
				if (!Next(6)) { Here.House = static_cast<int>(Next(40)); }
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
				World.AdvanceHour();
				WorldEvent Event;
				World.Direct(Event);
				World.TakeMessages(Me);
				World.TakeHarm(Me);
				const Player& P = *World.FindPlayer(Me);
				CHECK(P.Carried >= 0 && P.Stashed >= 0 && P.JailHours >= 0 && P.Goods[0] >= 0 && P.Goods[1] >= 0 && P.Goods[2] >= 0);
				CHECK(P.Hunger >= 0 && P.Hunger <= 100 && P.Points >= 0);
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
		for (const Choice& Next : T.World.Choices(T.Jake, Here)) { CHECK(GroupOf(Next.What) == ChoiceGroup::Person); }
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
