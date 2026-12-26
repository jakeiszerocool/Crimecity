// Life inside: the people in the county jail and the state prison, the guards, and how killings get solved.
#include "TownSim.h"
#include <algorithm>

namespace Town
{
namespace
{
struct Prisoner
{
	const char* Man;
	const char* Woman;
	int Age;
	Traits Personality;
	const char* Likes;
	const char* Dislikes;
	const char* Goal;
	const char* Backstory;
	const char* Secret;
	const char* Voice;
	int Sells, Uses;
	std::vector<Quirk> Quirks;
	Physique Body;
};
const Prisoner JailPeople[] = {
	{"Boone Tackett", "Bonnie Tackett", 44, {0.5f, 0.4f, 0.6f, 0.7f}, "card games", "early lights-out", "get home in time for deer season", "Boone is in on a third drunk driving charge and knows every deputy by first name.",
		"The truck in that crash belonged to a county board member, who asked for it to stay out of the report.", "cheerful, talks in card terms, never stops", -1, 0, {Quirk::Outgoing, Quirk::BigEater}, {181, 40, 74, 0, 2, 0, 0, MarkCalled("a full beard")}},
	{"Curtis Vane", "Corinne Vane", 37, {0.5f, 0.3f, 0.5f, 0.3f}, "quiet neighborhoods", "dogs", "do one last job and stop", "Vane has been in over two hundred houses and says the trick is always patience.",
		"A coffee can full of rings is still buried behind the old ball field.", "soft-spoken, notices everything, gives advice about windows", -1, -1, {Quirk::TightLipped, Quirk::Sharp}, {172, 34, 20, 1, 1, 3, 0, -1}},
	{"Theo Marsh", "Thea Marsh", 22, {0.2f, 0.4f, 0.8f, 0.8f}, "drawing", "loud voices", "keep a scholarship", "Marsh got into one fight outside a bar and can't make a four hundred dollar bail.",
		"Somebody else threw that punch. Marsh is covering for a friend.", "scared, polite, asks a lot of questions", -1, -1, {Quirk::Loyal, Quirk::Timid}, {179, 28, 14, 0, 4, 5, 0, MarkCalled("freckles all over")}}};
const Prisoner PrisonPeople[] = {
	{"Big Ray Dawkins", "Rae Dawkins", 52, {0.9f, 0.4f, 0.9f, 0.6f}, "respect", "people who beg", "see a grandchild outside these walls", "Dawkins has done nineteen years and nobody sits down at that table without asking.",
		"Dawkins is sick, and only the nurse knows.", "slow, heavy, few words", -1, -1, {Quirk::Fearless, Quirk::Loyal, Quirk::Tough}, {193, 90, 60, 5, 5, 4, 0, MarkCalled("hands like shovels")}},
	{"Silas Crowe", "Sylvia Crowe", 41, {0.6f, 0.3f, 0.3f, 0.2f}, "a fair trade", "owing favors", "run the whole block's supply", "Crowe ran a pharmacy counter until the pill counts stopped matching.",
		"Crowe reports to the warden once a month, and trades names for privileges.", "smooth, like a salesman, always counting", 2, -1, {Quirk::Liar, Quirk::SelfFirst, Quirk::Sharp}, {176, 30, 26, 1, 0, 0, 0, MarkCalled("a gold tooth")}},
	{"Jesse Pardo", "Jessie Pardo", 26, {0.8f, 0.9f, 0.5f, 0.4f}, "lifting weights", "being stared at", "get through one month without a write-up", "Pardo drove for a stickup crew at nineteen and was the only one who got caught.",
		"Pardo can't read well and has been hiding letters from home.", "restless, jokes that turn sharp", -1, 0, {Quirk::Hothead, Quirk::Joker}, {177, 74, 16, 2, 0, 4, 0, MarkCalled("a prison tattoo on one hand")}},
	{"Otis Lamb", "Odessa Lamb", 63, {0.3f, 0.1f, 0.7f, 0.9f}, "library books", "shouting", "finish law school by mail", "Lamb has written eleven appeals for other people and won four.",
		"Lamb really did it, and has never told a single client.", "gentle, precise, quotes case law", -1, -1, {Quirk::Honest, Quirk::SoftHeart}, {174, 22, 30, 4, 5, 0, 0, MarkCalled("reading glasses on a cord")}}};

int Within(int Value) { return std::max(0, std::min(100, Value)); }
constexpr int VisitLove = 60;
}

Place Sim::LockupOf(const Player& Who) const { return Who.JailHours > 0 && Who.InPrison ? Place::Prison : Place::Jail; }

bool Sim::CanMeet(const Player& Who, const Npc& Person) const
{
	const bool bNpcInside = Person.Where == Place::Jail || Person.Where == Place::Prison;
	return InCustody(Who.Id) ? Person.Where == LockupOf(Who) : !bNpcInside && Person.Where != Place::Away;
}

// Men and women are held apart, as they are in Wisconsin. The people inside are made up the first time you get there, and then they stay.
void Sim::MeetInmates(const Player& Who)
{
	const Place Where = LockupOf(Who);
	const bool bWoman = Who.Woman != 0;
	const bool bPrison = Where == Place::Prison;
	bool bGuards = false;
	for (const Npc& Person : People)
	{
		if (Person.Job == Role::Inmate && Person.Woman == bWoman && Person.Where == Where) { return; }
		if (Person.Job == Role::Guard && Person.Where == Where) { bGuards = true; }
	}
	const Prisoner* List = bPrison ? PrisonPeople : JailPeople;
	const size_t Count = bPrison ? sizeof(PrisonPeople) / sizeof(PrisonPeople[0]) : sizeof(JailPeople) / sizeof(JailPeople[0]);
	for (size_t Index = 0; Index < Count; ++Index)
	{
		const Prisoner& One = List[Index];
		Npc Person;
		Person.Name = bWoman ? One.Woman : One.Man;
		Person.Job = Person.NextJob = Role::Inmate;
		Person.Where = Where;
		Person.Age = One.Age;
		Person.Woman = bWoman;
		Person.Personality = One.Personality;
		Person.Likes = One.Likes; Person.Dislikes = One.Dislikes; Person.Goal = One.Goal;
		Person.Backstory = One.Backstory; Person.Secret = One.Secret; Person.SecretWorth = 80; Person.Voice = One.Voice;
		Person.Sells = One.Sells; Person.Uses = One.Uses;
		for (const Quirk Next : One.Quirks) { Person.Quirks.push_back(static_cast<int>(Next)); }
		Person.Looks = One.Body;
		if (bWoman) { Person.Looks.Height -= 12; if (One.Body.Mark == MarkCalled("a full beard")) { Person.Looks.Mark = -1; } }
		// The people you meet inside know people outside.
		for (const Npc& Other : People) { if (Other.Sells >= 0 && Other.Where != Where) { Person.Tips.push_back(Other.Id); } }
		AddNpc(Person);
	}
	if (bGuards) { return; }
	for (const bool bFemale : {true, false})
	{
		Npc Guard;
		Guard.Job = Guard.NextJob = Role::Guard;
		Guard.Where = Where;
		Guard.Woman = bFemale;
		if (bFemale)
		{
			Guard.Name = bPrison ? "Officer Tessa Rourke" : "Deputy Kim Aldous";
			Guard.Age = bPrison ? 33 : 39;
			Guard.Personality = {0.6f, 0.4f, 0.6f, bPrison ? 0.35f : 0.7f};
			Guard.Likes = bPrison ? "people who make the night shift go faster" : "a calm shift";
			Guard.Dislikes = "being lied to";
			Guard.Goal = bPrison ? "get out of this town" : "make sergeant";
			Guard.Backstory = bPrison ? "Rourke took the night shift after a divorce, because the house was too quiet anyway." : "Aldous played college softball and came home when the money ran out.";
			Guard.Secret = bPrison ? "Rourke has carried things in for an inmate once before, and nobody ever found out." : "Aldous lost a set of cell keys last spring and never reported it.";
			Guard.Voice = bPrison ? "low and dry, warmer when nobody else is around" : "brisk and fair";
		}
		else
		{
			Guard.Name = bPrison ? "Officer Dale Hutchins" : "Deputy Mark Ostrom";
			Guard.Age = bPrison ? 47 : 28;
			Guard.Personality = {0.7f, 0.6f, 0.5f, bPrison ? 0.8f : 0.4f};
			Guard.Likes = bPrison ? "order" : "comic books";
			Guard.Dislikes = "back talk";
			Guard.Goal = bPrison ? "retire without a scar" : "pay off a truck";
			Guard.Backstory = bPrison ? "Hutchins has worked every block in this prison for twenty-two years." : "Ostrom took the job because the hours fit around night classes.";
			Guard.Secret = bPrison ? "Hutchins blames himself for an inmate who died on his watch." : "Ostrom bets on games with an inmate, and owes him.";
			Guard.Voice = bPrison ? "clipped, all rules" : "friendly, a bit too casual";
		}
		Guard.SecretWorth = 150;
		Guard.Quirks = {static_cast<int>(bFemale ? (bPrison ? Quirk::SelfFirst : Quirk::Easygoing) : bPrison ? Quirk::ByTheBook : Quirk::ThrillSeeker), static_cast<int>(bFemale == bPrison ? Quirk::NightOwl : Quirk::Tough)};
		Guard.Looks = bFemale ? Physique{170, 48, 30, 1, 2, 3, 0, -1} : Physique{186, 62, 48, 0, bPrison ? 5 : 2, 0, 0, bPrison ? MarkCalled("a mustache") : -1};
		AddNpc(Guard);
	}
}

void Sim::InsideChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	const auto Offer = [&Out](Act What, const std::string& Label) { Choice Next; Next.What = What; Next.Label = Label; Out.push_back(Next); };
	if (const Npc* Guest = FindNpc(Who.Visitor))
	{
		Offer(Act::LetIn, "Let " + Guest->Name + " in");
		Offer(Act::SendAway, "Not tonight");
		return;
	}
	const Npc* Person = FindNpc(Here.Who);
	if (Person && Person->Alive && CanMeet(Who, *Person))
	{
		Offer(Act::GetToKnow, "Get to know " + Person->Name);
		const auto Known = Who.Secrets.find(Person->Id);
		if (Known != Who.Secrets.end() && !Known->second) { Offer(Act::Pressure, "Use their secret against them"); }
		if (Person->Job == Role::Guard)
		{
			const auto Tie = Who.Bonds.find(Person->Id);
			if (Tie != Who.Bonds.end() && Tie->second.Love >= 30) { Offer(Act::AskGuard, "Ask " + Person->Name + " to bring something in"); }
		}
		else { StreetChoices(Who, Here, Out); }
		RomanceChoices(Who, *Person, Out);
	}
	Offer(Act::WorkDetail, "Work in the laundry");
	Offer(Act::WorkOut, "Work out in the yard");
	const CourtStage Stage = static_cast<CourtStage>(Who.Stage);
	if (Stage != CourtStage::Bond && Stage != CourtStage::Offer) { Offer(Act::DoTime, Who.Skipping ? "Stop letting time pass" : "Keep your head down and let time pass"); }
}

std::string Sim::DoInside(Player& Who, const Nearby& Here, Act What)
{
	switch (What)
	{
	case Act::DoTime: Who.Skipping = Who.Skipping ? 0 : 1; return Who.Skipping ? "One day at a time." : "You look up. There are people here.";
	case Act::WorkDetail:
		if (Clock - Who.LastDetail < 8) { return "You already worked today."; }
		Who.LastDetail = Clock;
		Who.Stashed += 4; // prison wages
		Practise(Who.Id, Skill::Work, 12);
		for (Npc& Person : People) { if (Person.Alive && Person.Job == Role::Guard && Person.Where == LockupOf(Who)) { Shift(Person, Who.Id, 4.f, -2.f, 3.f); } }
		return "You put in a shift. The guards notice who makes things easy.";
	case Act::WorkOut:
		if (Clock - Who.LastWorkOut < 8) { return "Your arms are done for today."; }
		Who.LastWorkOut = Clock;
		Practise(Who.Id, Skill::Endurance, 12);
		Practise(Who.Id, Skill::Fighting, 6);
		for (Npc& Person : People) { if (Person.Alive && Person.Job == Role::Inmate && Person.Where == LockupOf(Who)) { Shift(Person, Who.Id, 1.f, 0.f, 3.f); } }
		return "You work out until the whistle.";
	case Act::AskGuard:
	{
		Npc& Guard = *FindNpc(Here.Who);
		Bond& Tie = Who.Bonds[Guard.Id];
		if (!WillDeal(Guard.Id, Who.Id) || Tie.Love < 40 || OpinionOf(Guard.Id, Who.Id).Trust < 30.f || Guard.Personality.Honesty > 0.75f) { return Guard.Name + " looks at the camera and shakes their head."; }
		if (Clock - Guard.LastBought < 72) { return Guard.Name + " says it's too soon to risk it again."; }
		Guard.LastBought = Clock;
		if (Roll() < 0.1f)
		{
			// Found out: the guard loses the job, and you lose good behavior.
			Guard.Job = Role::Civilian;
			Guard.Where = Place::City;
			Who.JailHours += Who.JailHours > 0 ? 12 : 0;
			const std::string Name = Guard.Name;
			Tell(Who.Id, Name + " was searched at the gate and fired. You get extra time.");
			return std::string();
		}
		Who.Goods[static_cast<int>(Drug::Weed)] += 1;
		Who.Goods[static_cast<int>(Drug::Pills)] += 10;
		Practise(Who.Id, Skill::Streetwise, 12);
		return Guard.Name + " slips you a package: weed and pills. In here it's worth more than money.";
	}
	case Act::LetIn:
	{
		// Both of them want this, and the scene stays off screen.
		Npc& Guard = *FindNpc(Who.Visitor);
		Bond& Tie = Who.Bonds[Guard.Id];
		Who.Visitor = Nobody;
		Tie.LastNight = Clock;
		Tie.Love = Within(Tie.Love + 6);
		Who.Lonely = Within(Who.Lonely - 60);
		Shift(Guard, Who.Id, 4.f, 0.f, 0.f);
		return "The door closes quietly and the lights go out. " + Guard.Name + " is gone before the morning count.";
	}
	default:
		Who.Visitor = Nobody;
		return "Footsteps fade down the block.";
	}
}

void Sim::UpdateInside(Player& Who)
{
	Who.Visitor = Nobody; // nobody waits at a cell door for an hour
	if (!InCustody(Who.Id) || Clock % 24 >= 5) { return; }
	for (const auto& Tie : Who.Bonds)
	{
		const Npc* Guard = FindNpc(Tie.first);
		if (!Guard || !Guard->Alive || Guard->Job != Role::Guard || !CanMeet(Who, *Guard) || Tie.second.Love < VisitLove
			|| Tie.second.Stage == static_cast<int>(Romance::None) || Clock - Tie.second.LastNight < 24 || !WillDeal(Guard->Id, Who.Id)) { continue; }
		if (Roll() > 0.15f) { continue; }
		Who.Visitor = Guard->Id;
		Tell(Who.Id, "You wake up to a quiet knock. " + Guard->Name + " is at your cell door.");
		return;
	}
}

// Killings nobody saw still leave evidence. One may stay unsolved. A string of them draws a pattern, and the police follow it.
void Sim::Investigate()
{
	if (Clock % 24 != 9) { return; }
	std::map<PersonId, int> Killings;
	for (const TruthEvent& Fact : Log) { if (Fact.What == Deed::Kill && FindPlayer(Fact.Actor)) { ++Killings[Fact.Actor]; } }
	for (const auto& Killer : Killings)
	{
		const float Chance = 0.02f + 0.03f * static_cast<float>(Killer.second - 1) - 0.004f * static_cast<float>(SkillLevel(Killer.first, Skill::Sneaking));
		for (size_t Index = 0; Index < Log.size(); ++Index)
		{
			const TruthEvent Fact = Log[Index];
			if (Fact.What != Deed::Kill || Fact.Actor != Killer.first || FindPlayer(Fact.Actor)->Settled.count(Fact.Id) || Roll() > std::max(0.01f, Chance)) { continue; }
			Memory Found;
			Found.EventId = Fact.Id; Found.What = Fact.What; Found.Actor = Fact.Actor; Found.Target = Fact.Target; Found.Where = Fact.Where; Found.Hour = Clock;
			bool bNew = false;
			for (Npc& Officer : People)
			{
				if (!Officer.Alive || Officer.Job != Role::Cop) { continue; }
				const bool bKnown = std::any_of(Officer.Memories.begin(), Officer.Memories.end(), [&Fact](const Memory& Known) { return Known.EventId == Fact.Id; });
				if (!bKnown) { Learn(Officer, Found); bNew = true; }
			}
			if (bNew) { Tell(Fact.Actor, "The police matched evidence from " + NameOf(Fact.Target) + "'s killing. They're looking for you."); }
		}
	}
}
}
