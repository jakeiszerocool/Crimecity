// The skill tree, and what the menus and the focus view show about the player and the person in front of them.
// Levels come from practice. Every second level, in any mix of skills, gives a point to spend on a perk.
#include "TownSim.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int LevelNeeds[] = {30, 80, 160, 280, 450, 680, 980, 1360, 1830, 2400}; // practice needed for levels 1 to 10
constexpr int LevelsPerPoint = 2;

std::string Dollar(int Amount) { return "$" + std::to_string(Amount); }
std::string Capital(std::string Text)
{
	if (!Text.empty() && Text[0] >= 'a' && Text[0] <= 'z') { Text[0] = static_cast<char>(Text[0] - 'a' + 'A'); }
	return Text;
}
void Join(std::string& List, const std::string& Next) { List += (List.empty() ? "" : "\n") + Next; }
}

// In the order of the Perk enum. Each skill has a first perk, two that build on it, and a last one that needs either of those.
const std::vector<PerkFacts>& Perks()
{
	static const std::vector<PerkFacts> List = {
		{"Heavy hands", "Your punches do 6 more damage.", Skill::Fighting, 1, 0},
		{"Thick skin", "You have 25 more health.", Skill::Fighting, 3, 1},
		{"Menacing", "Threats and violence scare people 30% more.", Skill::Fighting, 4, 1},
		{"Don't try it", "Nobody fights back when you force your way into a house.", Skill::Fighting, 7, 2},
		{"Light feet", "Half the chance of waking people in a house.", Skill::Sneaking, 1, 0},
		{"Shadow", "People have to be 15% closer to notice you.", Skill::Sneaking, 3, 1},
		{"Big bag", "Carry two more things out of a house.", Skill::Sneaking, 4, 1},
		{"Ghost", "Dogs ignore you, and nobody spots you at their window.", Skill::Sneaking, 7, 2},
		{"Good listener", "Friendly talks build twice the trust.", Skill::Charisma, 1, 0},
		{"Charmer", "Flirting works more often, and dates go better.", Skill::Charisma, 3, 1},
		{"Leader", "One more person can join your crew.", Skill::Charisma, 4, 1},
		{"Trusted face", "People open up to you 10 trust sooner.", Skill::Charisma, 7, 2},
		{"Deep breath", "Sprint for 4 more seconds.", Skill::Endurance, 1, 0},
		{"Light eater", "You get hungry 25% slower.", Skill::Endurance, 3, 1},
		{"Night owl", "You get tired slower.", Skill::Endurance, 4, 1},
		{"Runner", "You move 8% faster.", Skill::Endurance, 7, 2},
		{"Good references", "Jobs ask for one less level of work experience.", Skill::Work, 1, 0},
		{"Raise", "Your job pays 15% more.", Skill::Work, 3, 1},
		{"Thrifty", "Meals and rent cost 20% less.", Skill::Work, 4, 1},
		{"Quick study", "Every skill improves 20% faster.", Skill::Work, 7, 2},
		{"Haggler", "Dealers charge you 10% less.", Skill::Streetwise, 1, 0},
		{"Locks and wires", "Open any safe, shut off alarms, and pick locks more easily.", Skill::Streetwise, 3, 1},
		{"Friends in blue", "Bribes cost half as much.", Skill::Streetwise, 4, 1},
		{"Top dollar", "Jobs for townspeople pay 20% more.", Skill::Streetwise, 7, 2}};
	return List;
}

int LevelOf(const Player& Who, Skill What)
{
	int Level = 0;
	for (int Needed : LevelNeeds) { if (Who.Practice[static_cast<int>(What)] >= Needed) { ++Level; } }
	return Level;
}

float ProgressOf(const Player& Who, Skill What)
{
	const int Level = LevelOf(Who, What);
	if (Level >= MaxLevel) { return 1.f; }
	const int From = Level == 0 ? 0 : LevelNeeds[Level - 1];
	return static_cast<float>(Who.Practice[static_cast<int>(What)] - From) / static_cast<float>(LevelNeeds[Level] - From);
}

int PerkPointsOf(const Player& Who)
{
	int Levels = 0;
	for (int Index = 0; Index < static_cast<int>(Skill::Count); ++Index) { Levels += LevelOf(Who, static_cast<Skill>(Index)); }
	return std::max(0, Levels / LevelsPerPoint - static_cast<int>(Who.Perks.size()));
}

PerkState StateOf(const Player& Who, Perk What)
{
	const int Index = static_cast<int>(What);
	if (Index < 0 || Index >= static_cast<int>(Perks().size())) { return PerkState::Locked; }
	if (Who.Perks.count(Index)) { return PerkState::Learned; }
	const PerkFacts& Facts = Perks()[static_cast<size_t>(Index)];
	const int First = Index - Index % PerksPerSkill;
	const bool bPath = Facts.Row == 0 || (Facts.Row == 1 ? Who.Perks.count(First) > 0 : Who.Perks.count(First + 1) + Who.Perks.count(First + 2) > 0);
	if (!bPath || LevelOf(Who, Facts.Of) < Facts.Level) { return PerkState::Locked; }
	return PerkPointsOf(Who) > 0 ? PerkState::Open : PerkState::NeedsPoint;
}

bool Sim::Has(PersonId PlayerId, Perk What) const
{
	const Player* Human = FindPlayer(PlayerId);
	return Human && Human->Perks.count(static_cast<int>(What)) > 0;
}

std::string Sim::LearnPerk(PersonId PlayerId, Perk What)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human || StateOf(*Human, What) != PerkState::Open) { return std::string(); }
	Human->Perks.insert(static_cast<int>(What));
	return std::string("You learned ") + Perks()[static_cast<size_t>(What)].Name + ".";
}

// What the screen shows

ChoiceGroup GroupOf(Act What)
{
	switch (What)
	{
	case Act::ChooseBody: case Act::AddPoint: case Act::StartOver: case Act::FinishSetup: return ChoiceGroup::Setup;
	case Act::Business: case Act::GetToKnow: case Act::Pressure: case Act::Recruit: case Act::Flirt: case Act::AskOut: case Act::GoOnDate: case Act::SpendNight:
	case Act::TryForBaby: case Act::Propose: case Act::BreakUp: case Act::BuySome: case Act::BuyBulk: case Act::OfferGoods: case Act::Kidnap: case Act::WakeThem: case Act::AskGuard:
	case Act::PickPocket: case Act::SellThings:
		return ChoiceGroup::Person;
	case Act::FamilyTime: case Act::SleepRough: case Act::DemandRansom: case Act::Release:
	case Act::UseThing: case Act::LetSkillDecide: case Act::StopGame: return ChoiceGroup::Anytime;
	default: return ChoiceGroup::Place;
	}
}

bool IsCrime(Act What)
{
	switch (What)
	{
	case Act::Pressure: case Act::BuySome: case Act::BuyBulk: case Act::OfferGoods: case Act::Kidnap: case Act::DemandRansom: case Act::AskGuard:
	case Act::Burgle: case Act::RobHouse: case Act::TakeItem:
	case Act::StealStash: case Act::PickPocket: case Act::SellThings: case Act::ShutAlarm: return true;
	default: return false;
	}
}

std::string Sim::PlaceName(PersonId PlayerId, const Nearby& Here) const
{
	const Player* Human = FindPlayer(PlayerId);
	if (!Human) { return std::string(); }
	if (Human->Asleep > 0) { return "Asleep"; }
	if (InCustody(PlayerId)) { return FindNpc(Human->Visitor) ? "Your cell door" : LockupOf(*Human) == Place::Prison ? "The prison" : "The county jail"; }
	if (Human->Inside >= 0) { return "Inside the house"; }
	std::string Out;
	if (Here.Court) { Out = "The courthouse"; }
	else if (Here.Spot >= 0 && Here.Spot < static_cast<int>(Spots().size())) { Out = Capital(Spots()[static_cast<size_t>(Here.Spot)].Name); }
	else if (Here.Work >= 0 && Here.Work < static_cast<int>(Workplaces().size())) { Out = Capital(Workplaces()[static_cast<size_t>(Here.Work)].Name); }
	else if (Here.House >= 0) { Out = "Somebody's house"; }
	if (Here.Stash >= 0 && Here.StashOf <= StashKind::Wallet && !IsSearched(Here.StashOf, Here.Stash))
	{
		static const char* const Names[] = {"a trash can", "a dumpster", "a mailbox", "a parked car", "a lost wallet"};
		const std::string Name = Names[static_cast<int>(Here.StashOf)];
		return Out.empty() ? Capital(Name) : Out + ", " + Name;
	}
	return Out;
}

PersonCard Sim::CardOf(PersonId PlayerId, PersonId NpcId) const
{
	PersonCard Out;
	const Npc* Person = FindNpc(NpcId);
	const Player* Human = FindPlayer(PlayerId);
	if (!Person || !Human) { return Out; }
	static const char* const Roles[] = {"Townsperson", "Store clerk", "Police officer", "Gangster", "Inmate", "Guard"};
	Out.Name = Person->Name;
	Out.About = Roles[static_cast<int>(Person->Job)];
	if (Person->HeldBy == PlayerId) { Out.About += ", held by you"; }
	else if (IsSleeping(NpcId)) { Out.About += ", asleep"; }
	else if (Person->CrewOf == PlayerId) { Out.About += ", works for you"; }
	if (Human->Leads.count(NpcId) && Person->Sells >= 0) { Out.About += std::string(", sells ") + ToText(static_cast<Drug>(Person->Sells)); }
	const Opinion View = OpinionOf(NpcId, PlayerId);
	Out.Trust = static_cast<int>(View.Trust);
	Out.Fear = static_cast<int>(View.Fear);
	Out.Respect = static_cast<int>(View.Respect);
	const auto Tie = Human->Bonds.find(NpcId);
	if (Tie != Human->Bonds.end())
	{
		Out.Love = Tie->second.Love;
		if (Tie->second.Stage == static_cast<int>(Romance::Dating)) { Out.About += ", dating you"; }
		if (Tie->second.Stage == static_cast<int>(Romance::Married)) { Out.About += ", married to you"; }
	}
	return Out;
}

std::vector<JournalEntry> Sim::Journal(PersonId PlayerId) const
{
	std::vector<JournalEntry> Out;
	const Player* Human = FindPlayer(PlayerId);
	if (!Human) { return Out; }
	const auto Note = [&Out](const char* Heading, const std::string& Text) { if (!Text.empty()) { Out.push_back({Heading, Text}); } };

	std::string Jobs;
	for (const Gig& Open : OpenGigs)
	{
		if (Open.Taker != PlayerId || Open.State == GigState::Offered) { continue; }
		if (Open.State == GigState::Done) { Join(Jobs, "Collect " + Dollar(Open.Pay) + " from " + NameOf(Open.Giver)); continue; }
		Join(Jobs, (Open.Kind == GigKind::Rob ? std::string("Rob the store") : (Open.Kind == GigKind::Scare ? "Scare " : "Deliver to ") + NameOf(Open.Target))
			+ " for " + NameOf(Open.Giver) + ", " + std::to_string(std::max(0, Open.Due - Clock)) + " hours left");
	}
	Note("Jobs", Jobs);
	std::string Law = LawText(*Human);
	Note("The law", Law.empty() ? Law : Law.substr(1));

	static const char* const Homes[] = {"No place to live", "Living with your parents", "Living at the motel", "Living in an apartment"};
	Note("Home", Homes[Human->Lives]);
	if (Human->Employer >= 0)
	{
		const Workplace& At = Workplaces()[static_cast<size_t>(Human->Employer)];
		Note("Work", Capital(At.Title) + " at " + At.Name + ", " + Dollar(Wage(PlayerId)) + " an hour, " + std::to_string(At.Opens) + ":00 to " + std::to_string(At.Closes) + ":00"
			+ (Human->OnShift ? " (on shift)" : ""));
	}

	std::string Family;
	for (const auto& Tie : Human->Bonds)
	{
		if (Tie.second.Stage != static_cast<int>(Romance::None)) { Join(Family, (Tie.second.Stage == static_cast<int>(Romance::Married) ? "Married to " : "Dating ") + NameOf(Tie.first)); }
	}
	for (const Expecting& Baby : Human->Babies)
	{
		Join(Family, (Baby.With == Nobody ? std::string("Adopting a child") : "Expecting a baby with " + NameOf(Baby.With)) + ", " + std::to_string(std::max(1, (Baby.Due - Clock + 23) / 24)) + " days to go");
	}
	for (const Child& Kid : Human->Children) { Join(Family, "Child: " + Kid.Name + ", age " + std::to_string((Clock - Kid.Born) / HoursPerChildYear) + (Kid.Care < 40 ? " (needs you)" : "")); }
	Note("Family", Family);

	std::string Crew, Held, Known, Pockets;
	for (const Npc& Person : People)
	{
		if (Person.HeldBy == PlayerId) { Join(Held, Person.Name); }
		if (Person.Alive && Person.CrewOf == PlayerId) { Crew += (Crew.empty() ? "" : ", ") + Person.Name; }
		if (Person.Alive && Person.Sells >= 0 && Human->Leads.count(Person.Id)) { Join(Known, Person.Name + " sells " + ToText(static_cast<Drug>(Person.Sells))); }
	}
	Note("Crew", Crew);
	Note("Holding", Held);
	Note("Hookups", Known);
	static const char* const Units[] = {" oz of weed", " g of cocaine", " pills"};
	for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { if (Human->Goods[Index] > 0) { Pockets += (Pockets.empty() ? "" : ", ") + std::to_string(Human->Goods[Index]) + Units[Index]; } }
	Note("On you", Pockets);
	Note("In your bag", BagText(PlayerId));
	return Out;
}
}
