// Dealings between a player and the town: skills, wanted level, jobs, secrets, bribes and crew.
#include "TownSim.h"
#include "TownDice.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int MaxGigs = 3;
constexpr int OfferHours = 6;
constexpr int GigHours = 48;
constexpr int DailyWage = 40;
constexpr float SmallTrust = 15.f;  // enough for a favor or an old story
constexpr float SecretTrust = 40.f;
constexpr float QuitTrust = 30.f;
constexpr float ContractTrust = 40.f; // before a gangster asks for a killing
constexpr int ContractSkill = 3;
constexpr int ContractHours = 96;

std::string Money(int Amount) { return "$" + std::to_string(Amount); }
float Limit(float Value) { return std::max(-100.f, std::min(100.f, Value)); }
}

// Growing

int Sim::SkillLevel(PersonId PlayerId, Skill What) const
{
	const Player* Human = FindPlayer(PlayerId);
	return Human ? LevelOf(*Human, What) : 0;
}

void Sim::Practise(PersonId PlayerId, Skill What, int Amount)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human) { return; }
	static const int ByMood[] = {70, 85, 100, 110, 125}; // percent, for each MoodBand. It's hard to care about anything when you're miserable
	Amount = (Amount * ByMood[Human->LastMood] + 50) / 100;
	Amount = static_cast<int>(static_cast<float>(Amount) * Clearness(Human->Flesh) + 0.5f); // a concussion
	if (Has(PlayerId, Perk::QuickStudy)) { Amount += (Amount + 4) / 5; }
	const int Before = SkillLevel(PlayerId, What), Points = PerkPointsOf(*Human);
	Human->Practice[static_cast<int>(What)] += (Amount * (9 + Human->Traits[static_cast<int>(Base::Smarts)]) + 9) / 10; // smart people learn faster
	const int After = SkillLevel(PlayerId, What);
	if (After > Before) { Tell(PlayerId, std::string("Your ") + ToText(What) + " is now level " + std::to_string(After) + "."); }
	if (PerkPointsOf(*Human) > Points) { Tell(PlayerId, "You have a point to spend in the skill tree."); }
}

int Sim::BaseOf(PersonId PlayerId, Base What) const
{
	const Player* Human = FindPlayer(PlayerId);
	return Human ? Human->Traits[static_cast<int>(What)] : 1;
}
int Sim::PunchDamage(PersonId PlayerId) const
{
	const Body* Flesh = BodyOf(PlayerId);
	const int Fit = 21 + 4 * BaseOf(PlayerId, Base::Strength) + 3 * SkillLevel(PlayerId, Skill::Fighting) + (Has(PlayerId, Perk::HeavyHands) ? 6 : 0);
	return static_cast<int>(static_cast<float>(Fit) * (Flesh ? Handiness(*Flesh) : 1.f) + 0.5f);
}
int Sim::MaxHealth(PersonId PlayerId) const { return 85 + 15 * BaseOf(PlayerId, Base::Toughness) + (Has(PlayerId, Perk::ThickSkin) ? 25 : 0); }
float Sim::SpeedFactor(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	const bool bWornOut = Human && (Human->Hunger >= 80 || Human->Tired >= 80 || Human->Cold >= 85 || Clock < Human->SickUntil);
	return (0.97f + 0.03f * static_cast<float>(BaseOf(PlayerId, Base::Quickness))) * (bWornOut ? 0.85f : 1.f) * (Has(PlayerId, Perk::Runner) ? 1.08f : 1.f) * (Human ? Walking(Human->Flesh) : 1.f);
}
float Sim::SprintSeconds(PersonId PlayerId) const
{
	const Body* Flesh = BodyOf(PlayerId);
	if (Flesh && Walking(*Flesh) < 0.7f) { return 0.f; } // nobody runs on a leg like that
	return (6.f + 1.5f * static_cast<float>(SkillLevel(PlayerId, Skill::Endurance)) + (Has(PlayerId, Perk::DeepBreath) ? 4.f : 0.f)) * (Flesh ? Breathing(*Flesh) : 1.f);
}
float Sim::TrustToJoin(const Npc& Person) const { return 50.f / LeanOf(Person, Bent::Daring); }
float Sim::SightFactor(PersonId PlayerId) const { return (1.f - 0.05f * static_cast<float>(SkillLevel(PlayerId, Skill::Sneaking))) * (Has(PlayerId, Perk::Shadow) ? 0.85f : 1.f); }

void Sim::Ran(PersonId PlayerId, int Meters) { if (Meters > 0) { Practise(PlayerId, Skill::Endurance, Meters / 50); } }

void Sim::HadTalk(PersonId PlayerId, PersonId NpcId)
{
	Player* Human = FindPlayer(PlayerId);
	Npc* Person = FindNpc(NpcId);
	if (!Human || !Person || !WillDeal(NpcId, PlayerId)) { return; }
	const auto Before = Human->LastTalks.find(NpcId);
	const int Since = Before == Human->LastTalks.end() ? 1000 : Clock - Before->second;
	if (Since == 0) { return; } // one good chat an hour with each person
	Human->LastTalks[NpcId] = Clock;
	const bool bLooksDown = HasQuirk(*Person, Quirk::Snob) && (Human->Outfit == 0 || Human->Grime >= 50);
	Shift(*Person, PlayerId, (Has(PlayerId, Perk::GoodListener) ? 2.f : 1.f) * LeanOf(*Person, Bent::Warms) * (bLooksDown ? 0.3f : 1.f), 0.f, 0.f);
	Person->Needs[static_cast<int>(Need::Company)] *= 0.5f;
	Practise(PlayerId, Skill::Charisma, 4);
	Human->Lonely = std::max(0, Human->Lonely - 5);
	Human->Bored = std::max(0, Human->Bored - 2);
	Did(*Human, WantKind::Talk);
	Did(*Human, WantKind::SeePeople);
	const float Cheers = LeanOf(*Person, Bent::Cheers);
	if (Cheers != 1.f) { Strain(*Human, static_cast<int>(3.f * (1.f - Cheers))); } // a cheerful person lifts you up, and a gloomy one doesn't
	if (Person->Wants.Kind == static_cast<int>(WishKind::Talk)) { Person->Wants = Wish(); Helped(*Human, *Person, 4.f); Tell(PlayerId, Person->Name + " needed somebody to talk to. You made their day."); }
	const bool bFeeds = HasQuirk(*Person, Quirk::SoftHeart) || HasQuirk(*Person, Quirk::Generous);
	if (bFeeds && Human->Hunger >= 60 && Since >= 12 && !InCustody(PlayerId)) { Human->Hunger -= 30; Tell(PlayerId, Person->Name + " can see you're hungry, and won't let you leave without a sandwich."); }
	const bool bSteals = HasQuirk(*Person, Quirk::StickyFingers) && Human->Carried >= 20 && Person->CrewOf != PlayerId && OpinionOf(NpcId, PlayerId).Trust < 40.f;
	if (bSteals && Luck::Scramble(NpcId, Clock, 79u) % 6u == 0)
	{
		const int Lifted = 4 + static_cast<int>(Luck::Scramble(NpcId, Clock, 80u) % 12u);
		Human->Carried -= Lifted;
		Tell(PlayerId, "You're " + Money(Lifted) + " short. You had it before you talked to " + Person->Name + ".");
	}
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
		if (!IsAround(Person) || View == Person.Opinions.end()) { continue; }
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
			if (IsAround(Person) && Person.Id != Giver.Id && !Giver.Ties.count(Person.Id) && Person.CrewOf != PlayerId
				&& (Person.Job == Role::Civilian || Person.Job == Role::Clerk)) { Marks.push_back(Person.Id); }
		}
		const float Pick = Roll();
		Offer = Gig();
		const bool bTrusted = OpinionOf(Giver.Id, PlayerId).Trust >= ContractTrust && std::max(SkillLevel(PlayerId, Skill::Fighting), std::max(SkillLevel(PlayerId, Skill::Sneaking), SkillLevel(PlayerId, Skill::Streetwise))) >= ContractSkill;
		if (!Marks.empty() && bTrusted && Roll() < 0.4f)
		{
			Offer.Kind = GigKind::Kill;
			Offer.Target = Marks[static_cast<size_t>(std::min(static_cast<int>(Marks.size()) - 1, static_cast<int>(Roll() * static_cast<float>(Marks.size()))))];
			Offer.Pay = 1500 + 100 * static_cast<int>(Roll() * 26.f);
			Offer.Text = NameOf(Offer.Target) + " knows things they shouldn't. I need that to stop being a problem. Learn when they're alone first.";
		}
		else if (Marks.empty() || Pick < 0.34f)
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
		const int Total = Open.Pay + Open.Pay * (15 * CrewSize(PlayerId) + (Has(PlayerId, Perk::TopDollar) ? 20 : 0)) / 100;
		Earn(*Human, Total, false);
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
		const int Hours = Open.Kind == GigKind::Kill ? ContractHours : GigHours;
		Open.Due = Clock + Hours;
		return "You took the job. You have " + std::to_string(Hours) + " hours.";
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
		const bool bKilled = Open.Kind == GigKind::Kill && Open.Target == Target && What == Deed::Kill;
		if (!bRobbed && !bScared && !bKilled) { continue; }
		Open.State = GigState::Done;
		if (Player* Hired = bKilled ? FindPlayer(Actor) : nullptr) { ++Hired->Feats[static_cast<int>(Feat::Contracts)]; }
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
		if (!Giver || !IsAround(*Giver))
		{
			if (Open.State != GigState::Offered) { Tell(Open.Taker, NameOf(Open.Giver) + (Giver && Giver->Alive ? " left town" : " is dead") + ". Nobody is paying for that job now."); }
			continue;
		}
		if (Open.State == GigState::Done) { Kept.push_back(Open); continue; }
		const bool bTargetGone = Open.Kind != GigKind::Rob && (!Target || !IsAround(*Target));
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
	const float Trust = (OpinionOf(NpcId, PlayerId).Trust + (Has(PlayerId, Perk::TrustedFace) ? 10.f : 0.f)) * LeanOf(*Person, Bent::Opens); // some people tell you everything, and some never do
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
	const int Price = WantedLevel(PlayerId) * (100 - 5 * SkillLevel(PlayerId, Skill::Streetwise)) / (Has(PlayerId, Perk::FriendsInBlue) ? 2 : 1);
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
int Sim::CrewLimit(PersonId PlayerId) const { return 1 + SkillLevel(PlayerId, Skill::Charisma) / 3 + (Has(PlayerId, Perk::Leader) ? 1 : 0); }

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
	if (Person->Job == Role::Soldier) { return Person->Name + " already takes orders from somebody."; }
	if (!WillDeal(NpcId, PlayerId) || OpinionOf(NpcId, PlayerId).Trust < TrustToJoin(*Person)) { return Person->Name + " doesn't trust you enough to work for you."; }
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
}
