// Dealings between a player and the town: skills, wanted level, jobs, secrets, bribes and crew.
#include "TownSim.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int LevelNeeds[] = {30, 80, 160, 280, 450, 680, 980, 1360, 1830, 2400}; // practice needed for levels 1 to 10
constexpr int MaxGigs = 3;
constexpr int OfferHours = 6;
constexpr int GigHours = 48;
constexpr int DailyWage = 40;
constexpr float SmallTrust = 15.f;  // enough for a favor or an old story
constexpr float SecretTrust = 40.f;
constexpr float CrewTrust = 50.f;
constexpr float QuitTrust = 30.f;

std::string Money(int Amount) { return "$" + std::to_string(Amount); }
float Limit(float Value) { return std::max(-100.f, std::min(100.f, Value)); }
}

// Growing

int Sim::SkillLevel(PersonId PlayerId, Skill What) const
{
	const Player* Human = FindPlayer(PlayerId);
	if (!Human) { return 0; }
	int Level = 0;
	for (int Needed : LevelNeeds) { if (Human->Practice[static_cast<int>(What)] >= Needed) { ++Level; } }
	return Level;
}

void Sim::Practise(PersonId PlayerId, Skill What, int Amount)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human) { return; }
	if (Human->Lonely >= 80) { Amount = (Amount + 1) / 2; } // hard to care about anything alone
	const int Before = SkillLevel(PlayerId, What);
	Human->Practice[static_cast<int>(What)] += (Amount * (9 + Human->Traits[static_cast<int>(Base::Smarts)]) + 9) / 10; // smart people learn faster
	const int After = SkillLevel(PlayerId, What);
	if (After > Before) { Tell(PlayerId, std::string("Your ") + ToText(What) + " is now level " + std::to_string(After) + "."); }
}

int Sim::BaseOf(PersonId PlayerId, Base What) const
{
	const Player* Human = FindPlayer(PlayerId);
	return Human ? Human->Traits[static_cast<int>(What)] : 1;
}
int Sim::PunchDamage(PersonId PlayerId) const { return 21 + 4 * BaseOf(PlayerId, Base::Strength) + 3 * SkillLevel(PlayerId, Skill::Fighting); }
int Sim::MaxHealth(PersonId PlayerId) const { return 85 + 15 * BaseOf(PlayerId, Base::Toughness); }
float Sim::SpeedFactor(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	const bool bWornOut = Human && (Human->Hunger >= 80 || Human->Tired >= 80);
	return (0.97f + 0.03f * static_cast<float>(BaseOf(PlayerId, Base::Quickness))) * (bWornOut ? 0.85f : 1.f);
}
float Sim::SprintSeconds(PersonId PlayerId) const { return 6.f + 1.5f * static_cast<float>(SkillLevel(PlayerId, Skill::Endurance)); }
float Sim::SightFactor(PersonId PlayerId) const { return 1.f - 0.05f * static_cast<float>(SkillLevel(PlayerId, Skill::Sneaking)); }

void Sim::Ran(PersonId PlayerId, int Meters) { if (Meters > 0) { Practise(PlayerId, Skill::Endurance, Meters / 50); } }

void Sim::HadTalk(PersonId PlayerId, PersonId NpcId)
{
	Player* Human = FindPlayer(PlayerId);
	Npc* Person = FindNpc(NpcId);
	if (!Human || !Person || !WillDeal(NpcId, PlayerId)) { return; }
	int& Last = Human->LastTalks[NpcId];
	if (Last == Clock) { return; } // one good chat an hour with each person
	Last = Clock;
	Shift(*Person, PlayerId, 1.f, 0.f, 0.f);
	Practise(PlayerId, Skill::Charisma, 4);
	Human->Lonely = std::max(0, Human->Lonely - 5);
}

int Sim::WantedLevel(PersonId PlayerId) const
{
	std::map<int, int> Cases; // event -> weight, so two cops who know the same crime count it once
	for (const Npc& Person : People)
	{
		if (!Person.Alive || Person.Job != Role::Cop) { continue; }
		for (const Memory& Known : Person.Memories)
		{
			if (IsHotLead(Known, PlayerId)) { Cases[Known.EventId] = Known.What == Deed::Kill ? 3 : 1; }
		}
	}
	int Total = 0;
	for (const auto& Case : Cases) { Total += Case.second; }
	return Total >= 5 ? 3 : Total >= 2 ? 2 : Total;
}

std::string Sim::Reputation(PersonId PlayerId) const
{
	Opinion Sum;
	int Heard = 0;
	for (const Npc& Person : People)
	{
		const auto View = Person.Opinions.find(PlayerId);
		if (!Person.Alive || View == Person.Opinions.end()) { continue; }
		++Heard;
		Sum.Trust += View->second.Trust;
		Sum.Fear += View->second.Fear;
		Sum.Respect += View->second.Respect;
	}
	if (Heard < 2) { return "unknown"; }
	const float Count = static_cast<float>(Heard);
	if (Sum.Fear / Count >= 20.f) { return "feared"; }
	if (Sum.Trust / Count <= -15.f) { return "hated"; }
	if (Sum.Trust / Count >= 15.f) { return "well liked"; }
	if (Sum.Respect / Count >= 5.f) { return "respected"; }
	return "nobody special";
}

void Sim::Shift(Npc& Who, PersonId About, float Trust, float Fear, float Respect)
{
	Opinion& View = Who.Opinions[About];
	View.Trust = Limit(View.Trust + Trust);
	View.Fear = Limit(View.Fear + Fear);
	View.Respect = Limit(View.Respect + Respect);
}

void Sim::Tell(PersonId PlayerId, const std::string& Text) { Messages[PlayerId].push_back(Text); }

std::vector<std::string> Sim::TakeMessages(PersonId PlayerId)
{
	std::vector<std::string> Out;
	Out.swap(Messages[PlayerId]);
	return Out;
}

bool Sim::Pay(Player& Who, int Amount)
{
	if (Amount < 0 || Who.Carried + Who.Stashed < Amount) { return false; }
	const int FromPocket = std::min(Who.Carried, Amount);
	Who.Carried -= FromPocket;
	Who.Stashed -= Amount - FromPocket;
	return true;
}

bool Sim::WillDeal(PersonId NpcId, PersonId PlayerId) const
{
	const Npc* Person = FindNpc(NpcId);
	const Player* Human = FindPlayer(PlayerId);
	if (!Person || !Person->Alive || Person->HeldBy != Nobody || !Human || !CanMeet(*Human, *Person)) { return false; }
	const Reaction Mood = ReactTo(NpcId, PlayerId);
	return Mood == Reaction::Normal || Mood == Reaction::Friendly;
}

// Jobs

bool Sim::MakeOffer(PersonId PlayerId, Npc& Giver)
{
	Gig Offer;
	bool Found = false;
	while (!Found && !Giver.Work.empty())
	{
		Offer = Giver.Work.front();
		Giver.Work.erase(Giver.Work.begin());
		const Npc* Target = FindNpc(Offer.Target);
		Found = Offer.Kind == GigKind::Rob || (Target && Target->Alive);
	}
	if (!Found && Giver.Job == Role::Gangster)
	{
		// Gangsters always need something done.
		std::vector<PersonId> Marks;
		for (const Npc& Person : People)
		{
			if (Person.Alive && Person.Id != Giver.Id && !Giver.Ties.count(Person.Id) && Person.CrewOf != PlayerId
				&& (Person.Job == Role::Civilian || Person.Job == Role::Clerk)) { Marks.push_back(Person.Id); }
		}
		const float Pick = Roll();
		Offer = Gig();
		if (Marks.empty() || Pick < 0.34f)
		{
			Offer.Kind = GigKind::Rob;
			Offer.Pay = 150;
			Offer.Text = "The store's been sitting on too much cash. Go fix that.";
		}
		else
		{
			const int Count = static_cast<int>(Marks.size());
			Offer.Target = Marks[static_cast<size_t>(std::min(Count - 1, static_cast<int>(Roll() * static_cast<float>(Count))))];
			const bool bScare = Pick < 0.67f;
			Offer.Kind = bScare ? GigKind::Scare : GigKind::Deliver;
			Offer.Pay = bScare ? 120 : 80;
			Offer.Text = bScare ? NameOf(Offer.Target) + " is behind on what they owe. Put a scare in them."
				: "Take this envelope to " + NameOf(Offer.Target) + ". Don't open it.";
		}
		Found = true;
	}
	if (!Found) { return false; }
	Offer.Id = NextGigId++;
	Offer.Giver = Giver.Id;
	Offer.Taker = PlayerId;
	Offer.State = GigState::Offered;
	Offer.Due = Clock + OfferHours;
	OpenGigs.push_back(Offer);
	return true;
}

std::string Sim::DoBusiness(PersonId PlayerId, PersonId NpcId)
{
	Npc* Person = FindNpc(NpcId);
	Player* Human = FindPlayer(PlayerId);
	if (!Person || !Person->Alive || !Human || !CanMeet(*Human, *Person)) { return std::string(); }

	// Deliveries come first: people take a package even from someone they dislike.
	for (Gig& Open : OpenGigs)
	{
		if (Open.Taker != PlayerId || Open.State != GigState::Taken || Open.Kind != GigKind::Deliver || Open.Target != NpcId) { continue; }
		Open.State = GigState::Done;
		Shift(*Person, PlayerId, 5.f, 0.f, 0.f);
		return Person->Name + " takes the delivery. Go see " + NameOf(Open.Giver) + " for your " + Money(Open.Pay) + ".";
	}
	for (size_t Index = 0; Index < OpenGigs.size(); ++Index)
	{
		const Gig Open = OpenGigs[Index];
		if (Open.Taker != PlayerId || Open.Giver != NpcId || Open.State != GigState::Done) { continue; }
		OpenGigs.erase(OpenGigs.begin() + static_cast<std::ptrdiff_t>(Index));
		const int Total = Open.Pay + Open.Pay * 15 * CrewSize(PlayerId) / 100;
		Human->Carried += Total;
		Shift(*Person, PlayerId, 15.f, 0.f, 10.f);
		Person->GoalProgress = std::min(1.f, Person->GoalProgress + 0.25f);
		Practise(PlayerId, Skill::Streetwise, 12);
		return Person->Name + " pays you " + Money(Total) + ". Get it out of town to keep it safe.";
	}

	if (!WillDeal(NpcId, PlayerId)) { return Person->Name + " won't do business with you."; }

	int Busy = 0;
	for (const Gig& Open : OpenGigs) { if (Open.Taker == PlayerId && Open.State != GigState::Offered) { ++Busy; } }
	for (Gig& Open : OpenGigs)
	{
		if (Open.Taker != PlayerId || Open.Giver != NpcId) { continue; }
		if (Open.State == GigState::Taken) { return Person->Name + " is still waiting: \"" + Open.Text + "\""; }
		if (Busy >= MaxGigs) { return "You already have " + std::to_string(MaxGigs) + " jobs. Finish one first."; }
		Open.State = GigState::Taken;
		Open.Due = Clock + GigHours;
		return "You took the job. You have " + std::to_string(GigHours) + " hours.";
	}

	if (Person->Job != Role::Gangster && OpinionOf(NpcId, PlayerId).Trust < SmallTrust)
	{
		return Person->Name + " doesn't know you well enough to ask for help.";
	}
	if (!MakeOffer(PlayerId, *Person)) { return Person->Name + " has no work right now."; }
	const Gig& Offer = OpenGigs.back();
	return Person->Name + ": \"" + Offer.Text + "\" Pays " + Money(Offer.Pay) + ". Ask again to accept.";
}

void Sim::CheckGigs(Deed What, PersonId Actor, PersonId Target)
{
	for (Gig& Open : OpenGigs)
	{
		if (Open.Taker != Actor || Open.State != GigState::Taken) { continue; }
		const bool bRobbed = Open.Kind == GigKind::Rob && What == Deed::Robbery;
		const bool bScared = Open.Kind == GigKind::Scare && Open.Target == Target && (What == Deed::Threat || What == Deed::Hurt);
		if (!bRobbed && !bScared) { continue; }
		Open.State = GigState::Done;
		Tell(Actor, "Job done. Go see " + NameOf(Open.Giver) + " for your " + Money(Open.Pay) + ".");
	}
}

void Sim::UpdateGigs()
{
	std::vector<Gig> Kept;
	for (Gig& Open : OpenGigs)
	{
		Npc* Giver = FindNpc(Open.Giver);
		const Npc* Target = FindNpc(Open.Target);
		if (!Giver || !Giver->Alive)
		{
			if (Open.State != GigState::Offered) { Tell(Open.Taker, NameOf(Open.Giver) + " is dead. Nobody is paying for that job now."); }
			continue;
		}
		if (Open.State == GigState::Done) { Kept.push_back(Open); continue; }
		const bool bTargetGone = Open.Kind != GigKind::Rob && (!Target || !Target->Alive);
		if (!bTargetGone && Clock < Open.Due) { Kept.push_back(Open); continue; }
		if (Open.State == GigState::Offered)
		{
			if (!bTargetGone) { Giver->Work.insert(Giver->Work.begin(), Open); } // they will ask again
			continue;
		}
		Shift(*Giver, Open.Taker, -15.f, 0.f, -10.f);
		Tell(Open.Taker, "You failed the job for " + Giver->Name + ".");
	}
	OpenGigs.swap(Kept);
}

// Secrets and pressure

std::string Sim::GetToKnow(PersonId PlayerId, PersonId NpcId)
{
	const Npc* Person = FindNpc(NpcId);
	Player* Human = FindPlayer(PlayerId);
	if (!Person || !Person->Alive || !Human || !CanMeet(*Human, *Person)) { return std::string(); }
	if (!WillDeal(NpcId, PlayerId)) { return Person->Name + " doesn't want to talk about it."; }
	if (Human->Secrets.count(NpcId)) { return "You know " + Person->Name + "'s secret: " + Person->Secret; }
	const float Trust = OpinionOf(NpcId, PlayerId).Trust;
	if (Trust >= SecretTrust && !Person->Secret.empty())
	{
		Human->Secrets[NpcId] = false;
		return Person->Name + " trusts you with a secret: " + Person->Secret;
	}
	if (Trust >= SmallTrust && !Person->Backstory.empty()) { return Person->Name + "'s past: " + Person->Backstory; }
	return Person->Name + " likes " + Person->Likes + " and can't stand " + Person->Dislikes + ". Be good to them to hear more.";
}

std::string Sim::Pressure(PersonId PlayerId, PersonId NpcId)
{
	Npc* Person = FindNpc(NpcId);
	Player* Human = FindPlayer(PlayerId);
	if (!Person || !Person->Alive || !Human || !CanMeet(*Human, *Person)) { return std::string(); }

	const auto DropCase = [&]()
	{
		for (Memory& Known : Person->Memories) { if (IsHotLead(Known, PlayerId)) { Known.Certainty = 0.5f; } }
	};
	const bool bWanted = ReactTo(NpcId, PlayerId) == Reaction::Arrest;
	const auto Known = Human->Secrets.find(NpcId);
	if (Known != Human->Secrets.end() && !Known->second)
	{
		Known->second = true;
		const int Amount = Person->SecretWorth;
		const std::string Name = Person->Name;
		Human->Carried += Amount;
		if (Person->Job == Role::Cop) { DropCase(); }
		Commit(Deed::Threat, PlayerId, NpcId, Person->Where, {});
		return Name + " pays you " + Money(Amount) + (bWanted ? " and drops the case" : "") + " to keep quiet. They won't forget this.";
	}
	if (Person->Job != Role::Cop) { return "You have nothing to use against " + Person->Name + "."; }
	if (!bWanted) { return Person->Name + " has nothing on you."; }
	if (Person->Personality.Honesty >= 0.4f)
	{
		Commit(Deed::Insult, PlayerId, NpcId, Person->Where, {});
		return Person->Name + " can't be bought.";
	}
	const int Price = WantedLevel(PlayerId) * (100 - 5 * SkillLevel(PlayerId, Skill::Streetwise));
	if (!Pay(*Human, Price)) { return Person->Name + " wants " + Money(Price) + " to look away. You don't have it."; }
	DropCase();
	Person->GoalProgress = std::min(1.f, Person->GoalProgress + 0.1f);
	return Person->Name + " takes " + Money(Price) + " and never saw you.";
}

// Crew

int Sim::CrewSize(PersonId PlayerId) const
{
	return static_cast<int>(std::count_if(People.begin(), People.end(), [PlayerId](const Npc& Person) { return Person.Alive && Person.CrewOf == PlayerId; }));
}
int Sim::CrewLimit(PersonId PlayerId) const { return 1 + SkillLevel(PlayerId, Skill::Charisma) / 3; }

std::string Sim::Recruit(PersonId PlayerId, PersonId NpcId)
{
	Npc* Person = FindNpc(NpcId);
	const Player* Human = FindPlayer(PlayerId);
	if (!Person || !Person->Alive || !Human || !CanMeet(*Human, *Person)) { return std::string(); }
	if (Person->CrewOf == PlayerId)
	{
		Person->CrewOf = Nobody;
		return Person->Name + " no longer works for you.";
	}
	if (Person->CrewOf != Nobody) { return Person->Name + " already works for " + NameOf(Person->CrewOf) + "."; }
	if (Person->Job == Role::Cop) { return "Cops don't join crews."; }
	if (!WillDeal(NpcId, PlayerId) || OpinionOf(NpcId, PlayerId).Trust < CrewTrust) { return Person->Name + " doesn't trust you enough to work for you."; }
	if (CrewSize(PlayerId) >= CrewLimit(PlayerId)) { return "You can't lead more people yet. More charisma lets you."; }
	Person->CrewOf = PlayerId;
	return Person->Name + " joins your crew for " + Money(DailyWage) + " a day.";
}

void Sim::UpdateCrew()
{
	for (Npc& Person : People)
	{
		if (!Person.Alive || Person.CrewOf == Nobody) { continue; }
		Player* Boss = FindPlayer(Person.CrewOf);
		if (!Boss) { Person.CrewOf = Nobody; continue; }
		if (Clock % 24 == 8)
		{
			if (Boss->Stashed >= DailyWage)
			{
				Boss->Stashed -= DailyWage;
				float& MoneyNeed = Person.Needs[static_cast<int>(Need::Money)];
				MoneyNeed = std::max(0.f, MoneyNeed - 0.5f);
			}
			else
			{
				Shift(Person, Boss->Id, -20.f, 0.f, -10.f);
				Tell(Boss->Id, "You couldn't pay " + Person.Name + " today.");
			}
		}
		if (OpinionOf(Person.Id, Boss->Id).Trust < QuitTrust)
		{
			Tell(Boss->Id, Person.Name + " quit your crew.");
			Person.CrewOf = Nobody;
		}
	}
}

std::string Sim::StatusText(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	if (!Human) { return std::string(); }
	std::string Out;
	for (int Index = 0; Index < static_cast<int>(Base::Count); ++Index) { Out += std::string(Index ? "   " : "") + ToText(static_cast<Base>(Index)) + " " + std::to_string(Human->Traits[Index]); }
	Out += "\n";
	for (int Index = 0; Index < static_cast<int>(Skill::Count); ++Index)
	{
		Out += std::string(Index ? "   " : "") + ToText(static_cast<Skill>(Index)) + " " + std::to_string(SkillLevel(PlayerId, static_cast<Skill>(Index)));
	}
	Out += "\nReputation: " + Reputation(PlayerId);
	if (const int Wanted = WantedLevel(PlayerId)) { Out += "   Wanted: level " + std::to_string(Wanted) + " of 3"; }
	Out += "\nHunger " + std::to_string(Human->Hunger) + "   Tired " + std::to_string(Human->Tired) + "   Lonely " + std::to_string(Human->Lonely);
	Out += Human->Lives == static_cast<int>(Home::Street) ? "   No place to live" : Human->Lives == static_cast<int>(Home::Parents) ? "   Living with your parents"
		: Human->Lives == static_cast<int>(Home::Motel) ? "   Living at the motel" : "   Living in an apartment";
	std::string Pockets;
	for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index)
	{
		if (Human->Goods[Index] > 0) { Pockets += (Pockets.empty() ? "\nOn you: " : ", ") + std::to_string(Human->Goods[Index]) + (Index == 0 ? " oz of weed" : Index == 1 ? " g of cocaine" : " pills"); }
	}
	Out += Pockets;
	for (const Npc& Person : People) { if (Person.HeldBy == PlayerId) { Out += "\nHolding " + Person.Name; } }
	Out += LawText(*Human);
	if (Human->Employer >= 0)
	{
		const Workplace& Work = Workplaces()[static_cast<size_t>(Human->Employer)];
		Out += std::string("\nWork: ") + Work.Title + " at " + Work.Name + ", " + Money(Wage(PlayerId)) + " an hour, " + std::to_string(Work.Opens) + ":00 to "
			+ std::to_string(Work.Closes) + ":00" + (Human->OnShift ? " (on shift)" : "");
	}
	for (const auto& Tie : Human->Bonds)
	{
		if (Tie.second.Stage != static_cast<int>(Romance::None)) { Out += std::string("\n") + (Tie.second.Stage == static_cast<int>(Romance::Married) ? "Married to " : "Dating ") + NameOf(Tie.first); }
	}
	for (const Expecting& Baby : Human->Babies)
	{
		Out += (Baby.With == Nobody ? std::string("\nAdopting a child") : "\nExpecting a baby with " + NameOf(Baby.With)) + ", " + std::to_string(std::max(1, (Baby.Due - Clock + 23) / 24)) + " days to go";
	}
	for (const Child& Kid : Human->Children) { Out += "\nChild: " + Kid.Name + ", age " + std::to_string((Clock - Kid.Born) / HoursPerChildYear) + (Kid.Care < 40 ? " (needs you)" : ""); }
	std::string Crew;
	for (const Npc& Person : People) { if (Person.Alive && Person.CrewOf == PlayerId) { Crew += (Crew.empty() ? "" : ", ") + Person.Name; } }
	if (!Crew.empty()) { Out += "\nCrew: " + Crew; }
	for (const Gig& Open : OpenGigs)
	{
		if (Open.Taker != PlayerId || Open.State == GigState::Offered) { continue; }
		Out += "\nJob: ";
		if (Open.State == GigState::Done) { Out += "collect " + Money(Open.Pay) + " from " + NameOf(Open.Giver); continue; }
		Out += Open.Kind == GigKind::Rob ? std::string("rob the store") : (Open.Kind == GigKind::Scare ? "scare " : "deliver to ") + NameOf(Open.Target);
		Out += " for " + NameOf(Open.Giver) + ", " + std::to_string(std::max(0, Open.Due - Clock)) + " hours left";
	}
	return Out;
}
}
