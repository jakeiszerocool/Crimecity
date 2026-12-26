// The straight side of life: who you are, honest work, love and family. Also the list that ties all the choices together.
#include "TownSim.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int MaxBase = 6;
constexpr int StartPoints = 10;
constexpr int ShiftHours = 8;
constexpr int DateCost = 30;
constexpr int RingCost = 300;
constexpr int AdoptionCost = 500;
constexpr int ChildCost = 10;       // a day
constexpr int PregnancyHours = 9 * 24; // a day for each month
constexpr int AdoptionHours = 3 * 24;
constexpr int OldestMother = 45;
constexpr int MealCost = 8;
constexpr int MotelRent = 35;
constexpr int ApartmentRent = 22;
constexpr int Deposit = 400;
constexpr int ParentDays = 30;

int Capped(int Value) { return std::max(0, std::min(100, Value)); }
std::string Cash(int Amount) { return "$" + std::to_string(Amount); }
void Add(std::vector<Choice>& Out, Act What, const std::string& Label, int Extra = 0)
{
	Choice Next;
	Next.What = What;
	Next.Extra = Extra;
	Next.Label = Label;
	Out.push_back(Next);
}
bool IsLover(const Bond& Tie) { return Tie.Stage != static_cast<int>(Romance::None); }
bool IsSpouse(const Bond& Tie) { return Tie.Stage == static_cast<int>(Romance::Married); }
bool HasSpouse(const Player& Who) { return std::any_of(Who.Bonds.begin(), Who.Bonds.end(), [](const std::pair<const PersonId, Bond>& Tie) { return IsSpouse(Tie.second); }); }
Bond BondWith(const Player& Who, PersonId Id)
{
	const auto Found = Who.Bonds.find(Id);
	return Found == Who.Bonds.end() ? Bond() : Found->second;
}
}

const std::vector<Workplace>& Workplaces()
{
	// Places that exist in the art kit. The last three numbers are where, from CityKitLayout.inl, and how close counts.
	static const std::vector<Workplace> List = {
		{"the corner store", "stock clerk", 9, 7, 21, 1, 0, false, "Marcus Bell", 0.f, 1100.f, 1200.f},
		{"the library", "library assistant", 11, 9, 18, 3, 0, false, nullptr, 1500.f, -9400.f, 3500.f},
		{"the courthouse", "night janitor", 12, 16, 24, 1, 1, true, nullptr, -9830.f, -38920.f, 4500.f},
		{"the hospital", "orderly", 15, 0, 24, 3, 2, true, nullptr, 114500.f, -18000.f, 8000.f},
		{"the castings plant", "furnace hand", 17, 6, 22, 1, 2, false, nullptr, -38600.f, -155700.f, 9000.f},
		{"the bowling alley", "lane attendant", 10, 12, 24, 1, 0, false, nullptr, 53500.f, -128300.f, 5000.f}};
	return List;
}

// Setting up

void Sim::SetupChoices(const Player& Who, std::vector<Choice>& Out) const
{
	for (int Index = 0; Index < static_cast<int>(Base::Count); ++Index)
	{
		if (Who.Points > 0 && Who.Traits[Index] < MaxBase) { Add(Out, Act::AddPoint, std::string("Add to ") + ToText(static_cast<Base>(Index)) + " (" + std::to_string(Who.Traits[Index]) + ")", Index); }
	}
	Add(Out, Act::ChooseBody, Who.Woman ? "Woman" : "Man");
	if (Who.Points < StartPoints) { Add(Out, Act::StartOver, "Start over"); }
	if (Who.Points == 0) { Add(Out, Act::FinishSetup, "Done, start living"); }
}

std::string Sim::DoSetup(Player& Who, Act What, int Extra)
{
	switch (What)
	{
	case Act::ChooseBody: Who.Woman = Who.Woman ? 0 : 1; return std::string();
	case Act::AddPoint: ++Who.Traits[Extra]; --Who.Points; return Who.Points ? std::to_string(Who.Points) + (Who.Points == 1 ? " point left." : " points left.") : "No points left. Pick Done when you're happy with it.";
	case Act::StartOver:
		for (int& Value : Who.Traits) { Value = 1; }
		Who.Points = StartPoints;
		return "All points are back.";
	default: Who.Ready = 1; return "You're 18, high school is over, and you have a bed at your parents' house for a month. After that it's up to you.";
	}
}

// Staying alive

const std::vector<Spot>& Spots()
{
	static const std::vector<Spot> List = {
		{Spot::Kind::Food, Home::Street, "the corner store", 0.f, 1100.f, 1200.f},
		{Spot::Kind::Bed, Home::Parents, "your parents' house", 470.f, -14040.f, 1500.f},
		{Spot::Kind::Bed, Home::Apartment, "the apartment on 5th Avenue", -2600.f, 1000.f, 1200.f},
		{Spot::Kind::Bed, Home::Motel, "the motel", 112100.f, -221400.f, 6000.f},
		{Spot::Kind::Food, Home::Street, "the diner", 6250.f, -2650.f, 700.f},
		{Spot::Kind::Food, Home::Street, "the burger place", -13330.f, 1750.f, 700.f},
		{Spot::Kind::Food, Home::Street, "the ice cream shop", -3775.f, -2450.f, 600.f}};
	return List;
}

bool Sim::IsAsleep(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	return Human && Human->Asleep > 0;
}

int Sim::TakeHarm(PersonId PlayerId)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human) { return 0; }
	const int Amount = Human->Harm;
	Human->Harm = 0;
	return Amount;
}

int Sim::Thrift(const Player& Who, int Cost) const { return Has(Who.Id, Perk::Thrifty) ? Cost * 4 / 5 : Cost; }

void Sim::NeedChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	if (Here.Spot >= 0 && Here.Spot < static_cast<int>(Spots().size()))
	{
		const Spot& Around = Spots()[static_cast<size_t>(Here.Spot)];
		if (Around.What == Spot::Kind::Food) { Add(Out, Act::Eat, "Buy a meal (" + Cash(Thrift(Who, MealCost)) + ")"); }
		else if (static_cast<int>(Around.Bed) == Who.Lives && Who.Inside == -1) { Add(Out, Act::GoIn, "Go inside"); }
		else if (static_cast<int>(Around.Bed) == Who.Lives)
		{
			Add(Out, Act::Sleep, "Go to bed");
			Add(Out, Act::Eat, Around.Bed == Home::Parents ? "Eat what's in the fridge" : "Cook something (" + Cash(Thrift(Who, MealCost / 2)) + ")");
			if (Who.Goods[0] + Who.Goods[1] + Who.Goods[2] > 0) { Add(Out, Act::HideGoods, "Hide your drugs here"); }
			if (Who.Hidden[0] + Who.Hidden[1] + Who.Hidden[2] > 0) { Add(Out, Act::TakeGoods, "Take your drugs with you"); }
		}
		else if (Around.Bed == Home::Motel) { Add(Out, Act::Rent, "Take a room (" + Cash(Thrift(Who, MotelRent)) + " a day)"); }
		else if (Around.Bed == Home::Apartment) { Add(Out, Act::Rent, "Rent the apartment (" + Cash(Thrift(Who, ApartmentRent)) + " a day, " + Cash(Deposit) + " deposit)"); }
	}
	else if (Who.Tired >= 50 && Who.Inside == -1) { Add(Out, Act::SleepRough, "Sleep rough"); }
}

std::string Sim::DoNeed(Player& Who, const Nearby& Here, Act What)
{
	switch (What)
	{
	case Act::WakeUp: Who.Asleep = 0; return "You get up.";
	case Act::Sleep: Who.Asleep = 8; return "You go to bed.";
	case Act::SleepRough: Who.Asleep = 6; return "You find a dry corner and try to sleep.";
	case Act::HideGoods: for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Who.Hidden[Index] += Who.Goods[Index]; Who.Goods[Index] = 0; } return "Out of sight. Now it can't be found on you.";
	case Act::TakeGoods: for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Who.Goods[Index] += Who.Hidden[Index]; Who.Hidden[Index] = 0; } return "It's on you now. So is the risk.";
	case Act::Eat:
	{
		const Spot& Table = Spots()[static_cast<size_t>(Here.Spot)];
		const int Cost = Table.What == Spot::Kind::Food ? Thrift(Who, MealCost) : Table.Bed == Home::Parents ? 0 : Thrift(Who, MealCost / 2);
		if (Who.Hunger < 10) { return "You're full."; }
		if (!Pay(Who, Cost)) { return "You can't afford it."; }
		Who.Hunger = std::max(0, Who.Hunger - 60);
		return "That hits the spot.";
	}
	default: break;
	}
	const Home Bed = Spots()[static_cast<size_t>(Here.Spot)].Bed;
	if (Bed == Home::Apartment)
	{
		if (Who.Employer < 0) { return "The landlord wants to see a pay stub."; }
		if (Who.Felonies > 0) { return "The landlord ran a background check. No."; }
		if (!Pay(Who, Deposit)) { return "You need " + Cash(Deposit) + " for the deposit."; }
	}
	else if (!Pay(Who, Thrift(Who, MotelRent))) { return "You can't afford a room."; }
	Who.Lives = static_cast<int>(Bed);
	Who.RentLate = 0;
	for (int& Amount : Who.Hidden) { Amount = 0; } // whatever was hidden at the old place stays there
	return Bed == Home::Apartment ? "You have your own place." : "You have a room.";
}

void Sim::UpdateNeeds(Player& Who)
{
	if (!Who.Ready) { return; }
	if (InCustody(Who.Id)) { Who.Hunger = std::min(Who.Hunger, 30); Who.Tired = std::min(Who.Tired, 30); Who.Asleep = 0; }
	else if (Who.Asleep > 0)
	{
		const bool bRough = Who.Lives == static_cast<int>(Home::Street);
		Who.Tired = Capped(Who.Tired - (bRough ? 8 : 13));
		Who.Hunger = Capped(Who.Hunger + 2);
		if (bRough && Who.Carried > 0 && Roll() < 0.08f)
		{
			const int Taken = Who.Carried / 2;
			Who.Carried -= Taken;
			Who.Asleep = 1;
			Tell(Who.Id, "Somebody went through your pockets while you slept. " + Cash(Taken) + " is gone.");
		}
		if (--Who.Asleep == 0) { Tell(Who.Id, "You wake up."); }
	}
	else
	{
		const int Before = Who.Hunger, Awake = Who.Tired, Alone = Who.Lonely;
		Who.Hunger = Capped(Who.Hunger + (Has(Who.Id, Perk::LightEater) ? 3 : 4));
		Who.Tired = Capped(Who.Tired + (Who.OnShift ? 6 : 4) - (Has(Who.Id, Perk::NightOwl) ? 1 : 0));
		Who.Lonely = Capped(Who.Lonely + 1);
		if (Before < 70 && Who.Hunger >= 70) { Tell(Who.Id, "You're hungry. Find something to eat."); }
		if (Awake < 70 && Who.Tired >= 70) { Tell(Who.Id, "You're worn out. You need a bed."); }
		if (Alone < 80 && Who.Lonely >= 80) { Tell(Who.Id, "You feel alone. Talk to someone."); }
		if (Who.Hunger >= 100) { Who.Harm += 8; Tell(Who.Id, "You're starving."); }
		if (Who.Tired >= 100) { Who.Asleep = 6; Who.OnShift = 0; Tell(Who.Id, "You can't stay awake any longer."); }
	}

	if (Clock % 24 != 8) { return; }
	const Home Bed = static_cast<Home>(Who.Lives);
	if (Bed == Home::Parents)
	{
		const int Day = Clock / 24;
		if (Day == ParentDays - 7) { Tell(Who.Id, "Your parents want you out of the house in a week. Time to find your own place."); }
		if (Day < ParentDays && Who.Felonies == 0) { return; }
		Tell(Who.Id, Who.Felonies > 0 ? "Your parents heard about the felony. Your things are on the porch." : "Your parents hand you a box of your things. You're on your own now.");
	}
	else if (Bed == Home::Motel || Bed == Home::Apartment)
	{
		const int Rent = Thrift(Who, Bed == Home::Motel ? MotelRent : ApartmentRent);
		const int Owed = Rent * (Who.RentLate + 1);
		if (Pay(Who, Owed)) { Who.RentLate = 0; return; }
		++Who.RentLate;
		if (Bed == Home::Apartment && Who.RentLate <= 5)
		{
			if (Who.RentLate == 1) { Tell(Who.Id, "You missed the rent. The landlord gives you a five-day notice."); }
			return;
		}
		Tell(Who.Id, Bed == Home::Motel ? "You couldn't pay for the room. The motel locks you out." : "You've been evicted.");
	}
	else { return; }
	if (Who.Inside == HomeInside(Who.Lives)) { StepOutside(Who.Id); }
	Who.Lives = static_cast<int>(Home::Street);
	Who.RentLate = 0;
	for (int& Amount : Who.Hidden) { Amount = 0; }
}

// Honest work

int Sim::Wage(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	if (!Human || Human->Employer < 0) { return 0; }
	const int Full = Workplaces()[static_cast<size_t>(Human->Employer)].Pay;
	return Full + Full * (2 * SkillLevel(PlayerId, Skill::Work) + (Has(PlayerId, Perk::Raise) ? 3 : 0)) / 20;
}

void Sim::WorkChoices(const Player& Who, int Where, std::vector<Choice>& Out) const
{
	if (Where < 0 || Where >= static_cast<int>(Workplaces().size())) { return; }
	const Workplace& Work = Workplaces()[static_cast<size_t>(Where)];
	if (Who.Employer != Where) { Add(Out, Act::Apply, std::string("Apply to be a ") + Work.Title + " (" + Cash(Work.Pay) + " an hour)"); return; }
	if (Who.OnShift && Who.LastTask < Clock) { Add(Out, Act::WorkTask, "Get some work done"); }
	if (Who.OnShift) { Add(Out, Act::EndShift, "Clock out"); return; }
	Add(Out, Act::StartShift, "Start your shift");
	Add(Out, Act::Quit, "Quit this job");
}

std::string Sim::DoWork(Player& Who, int Where, Act What)
{
	const Workplace& Work = Workplaces()[static_cast<size_t>(Where)];
	const Npc* Boss = nullptr;
	for (const Npc& Person : People) { if (Work.Boss && Person.Name == Work.Boss) { Boss = &Person; } }
	const bool bBossHatesYou = Boss && Boss->Alive && OpinionOf(Boss->Id, Who.Id).Trust <= -10.f;
	const int HourOfDay = Clock % 24;
	switch (What)
	{
	case Act::Apply:
		if (bBossHatesYou) { return Boss->Name + " remembers what you did. No."; }
		if (Work.NoFelons && Who.Felonies > 0) { return "They ran a background check. No felony records."; }
		if (Who.Traits[static_cast<int>(Base::Smarts)] < Work.Smarts) { return "You aren't smart enough for this one. It takes " + std::to_string(Work.Smarts) + "."; }
		if (SkillLevel(Who.Id, Skill::Work) + (Has(Who.Id, Perk::GoodReferences) ? 1 : 0) < Work.Skill) { return "They want more experience: work level " + std::to_string(Work.Skill) + "."; }
		Who.Employer = Where;
		Who.LastWorked = Clock;
		return std::string("You're hired as a ") + Work.Title + ". Miss three days and you're out.";
	case Act::StartShift:
		if (bBossHatesYou) { Who.Employer = -1; return Boss->Name + " fires you. You know why."; }
		if (HourOfDay < Work.Opens || HourOfDay >= Work.Closes) { return "Work runs from " + std::to_string(Work.Opens) + ":00 to " + std::to_string(Work.Closes) + ":00."; }
		if (Clock / 24 == Who.LastWorked / 24 && Who.LastWorked % 24 > Work.Opens && SkillLevel(Who.Id, Skill::Work) == 0 && Who.Practice[static_cast<int>(Skill::Work)] >= 10 * ShiftHours) { return "You already worked today."; }
		Who.OnShift = 1;
		return "You're on the clock. Stay close until you're done.";
	case Act::Quit: Who.Employer = -1; return "You quit.";
	default: EndShift(Who.Id); return "You clock out.";
	}
}

void Sim::EndShift(PersonId PlayerId) { if (Player* Human = FindPlayer(PlayerId)) { Human->OnShift = 0; } }

void Sim::UpdateWork(Player& Who)
{
	if (Who.Employer < 0) { return; }
	const Workplace& Work = Workplaces()[static_cast<size_t>(Who.Employer)];
	if (Who.OnShift)
	{
		const int Earned = Wage(Who.Id);
		Who.Stashed += Earned; // paid into the bank, so nobody can take it off you
		Who.LastWorked = Clock;
		Practise(Who.Id, Skill::Work, 10);
		if (Who.OnShift++ >= ShiftHours || Clock % 24 == Work.Closes % 24)
		{
			Who.OnShift = 0;
			Tell(Who.Id, "Your shift is over.");
		}
	}
	else if (Clock - Who.LastWorked > 72)
	{
		Who.Employer = -1;
		Tell(Who.Id, std::string("You lost your job at ") + Work.Name + ". You stopped showing up.");
	}
}

// Love. Everyone in town is an adult, everyone can say no, and what happens at night stays off screen.

void Sim::RomanceChoices(const Player& Who, const Npc& With, std::vector<Choice>& Out) const
{
	if (!WillDeal(With.Id, Who.Id)) { return; }
	const Bond Tie = BondWith(Who, With.Id);
	const bool bInside = InCustody(Who.Id);
	if (!IsLover(Tie))
	{
		if (Tie.Love >= 30) { Add(Out, Act::AskOut, "Ask " + With.Name + " out"); }
		Add(Out, Act::Flirt, "Flirt with " + With.Name);
		return;
	}
	if (bInside) { Add(Out, Act::Flirt, "Flirt with " + With.Name); Add(Out, Act::BreakUp, "Break up"); return; }
	Add(Out, Act::GoOnDate, "Take " + With.Name + " out (" + Cash(DateCost) + ")");
	Add(Out, Act::SpendNight, "Spend the night together");
	if (Who.Woman != (With.Woman ? 1 : 0)) { Add(Out, Act::TryForBaby, "Try for a baby"); }
	if (!IsSpouse(Tie) && !HasSpouse(Who)) { Add(Out, Act::Propose, "Propose (" + Cash(RingCost) + " ring)"); }
	Add(Out, Act::BreakUp, IsSpouse(Tie) ? "Get divorced" : "Break up");
}

std::string Sim::DoRomance(Player& Who, Npc& With, Act What)
{
	Bond& Tie = Who.Bonds[With.Id];
	const float Trust = OpinionOf(With.Id, Who.Id).Trust;
	const int Appeal = Who.Traits[static_cast<int>(Base::Looks)] + SkillLevel(Who.Id, Skill::Charisma) / 2 + (Has(Who.Id, Perk::Charmer) ? 2 : 0);
	switch (What)
	{
	case Act::Flirt:
		if (Clock - Tie.LastFlirt < 3) { return With.Name + " laughs. Give it a little time."; }
		Tie.LastFlirt = Clock;
		if (Trust < 0.f || Roll() > 0.45f + 0.05f * static_cast<float>(Appeal) + Trust / 200.f)
		{
			Tie.Love = Capped(Tie.Love - 2);
			return With.Name + " isn't feeling it.";
		}
		Tie.Love = Capped(Tie.Love + 5 + Appeal);
		Practise(Who.Id, Skill::Charisma, 5);
		return With.Name + (Tie.Love >= 30 ? " can't stop smiling at you." : " smiles.");
	case Act::AskOut:
		if (With.Personality.Honesty >= 0.8f && Who.Felonies > 0) { return With.Name + " won't date somebody with your record."; }
		if (Trust < 10.f) { return With.Name + " likes you, but doesn't trust you yet."; }
		Tie.Stage = static_cast<int>(Romance::Dating);
		Tie.LastDate = Clock - 12;
		return "You and " + With.Name + " are dating.";
	case Act::GoOnDate:
		if (Clock - Tie.LastDate < 12) { return "You just went out. Let " + With.Name + " miss you."; }
		if (!Pay(Who, DateCost)) { return "You can't afford a night out."; }
		Tie.LastDate = Clock;
		Tie.Love = Capped(Tie.Love + 10 + Appeal);
		Shift(With, Who.Id, 4.f, -5.f, 2.f);
		With.Needs[static_cast<int>(Need::Company)] = 0.f;
		Who.Lonely = Capped(Who.Lonely - 50);
		return "You and " + With.Name + " have a great time.";
	case Act::SpendNight:
	case Act::TryForBaby:
	{
		if (Clock - Tie.LastNight < 12) { return With.Name + " needs some sleep."; }
		if (Tie.Love < 50 || Trust < 10.f) { return With.Name + " wants to take it slower."; }
		const bool bTrying = What == Act::TryForBaby;
		if (bTrying && !IsSpouse(Tie) && Tie.Love < 80) { return With.Name + " isn't ready for a baby."; }
		if (Roll() > 0.6f + static_cast<float>(Tie.Love) / 250.f) { return With.Name + " isn't in the mood tonight."; }
		Tie.LastNight = Clock;
		Tie.Love = Capped(Tie.Love + 5);
		Who.Lonely = Capped(Who.Lonely - 60);
		With.Needs[static_cast<int>(Need::Company)] = 0.f;
		const bool bPlayerCarries = Who.Woman != 0;
		const bool bPossible = Who.Woman != (With.Woman ? 1 : 0) && (bPlayerCarries || With.Age <= OldestMother);
		const bool bAlready = std::any_of(Who.Babies.begin(), Who.Babies.end(), [&](const Expecting& Baby) { return Baby.PlayerCarries ? bPlayerCarries : Baby.With == With.Id; });
		if (bPossible && !bAlready && Roll() < (bTrying ? 0.3f : 0.02f))
		{
			Expecting Baby;
			Baby.With = With.Id;
			Baby.Due = Clock + PregnancyHours;
			Baby.PlayerCarries = bPlayerCarries;
			Who.Babies.push_back(Baby);
			return "The lights go out. Weeks later there's news: " + (bPlayerCarries ? std::string("you're") : With.Name + " is") + " pregnant.";
		}
		return "The lights go out. You wake up next to " + With.Name + ".";
	}
	case Act::Propose:
		if (Tie.Love < 80 || Trust < 40.f) { return With.Name + " isn't ready to get married."; }
		if (!Pay(Who, RingCost)) { return "You can't afford a ring."; }
		Tie.Stage = static_cast<int>(Romance::Married);
		Tie.Love = 100;
		return With.Name + " says yes! You get married at the courthouse.";
	default:
		EndRomance(Who, With, false);
		return "It's over between you and " + With.Name + ".";
	}
}

void Sim::EndRomance(Player& Who, Npc& With, bool bAngry)
{
	Bond& Tie = Who.Bonds[With.Id];
	if (IsSpouse(Tie))
	{
		// Wisconsin is a community property state, so a divorce starts from an even split.
		const int Half = Who.Stashed / 2;
		Who.Stashed -= Half;
		Tell(Who.Id, "The divorce splits your savings. " + With.Name + " gets " + Cash(Half) + ".");
	}
	Tie.Stage = static_cast<int>(Romance::None);
	Tie.Love = 0;
	Shift(With, Who.Id, bAngry ? -40.f : -15.f, 0.f, -5.f);
}

std::string Sim::DoFamily(Player& Who, Act What)
{
	if (What == Act::Adopt)
	{
		if (Who.Felonies > 0 || Who.SupervisedUntil > Clock) { return "The agency turned you down after a background check."; }
		if (Who.Employer < 0 && !HasSpouse(Who)) { return "The agency wants to see a steady job or a spouse first."; }
		if (!Pay(Who, AdoptionCost)) { return "Adoption costs " + Cash(AdoptionCost) + "."; }
		Expecting Soon;
		Soon.Due = Clock + AdoptionHours;
		Who.Babies.push_back(Soon);
		return "You're approved. Your child comes home in three days.";
	}
	if (Clock - Who.LastFamilyTime < 6) { return "You just spent time together."; }
	Who.LastFamilyTime = Clock;
	for (Child& Kid : Who.Children) { Kid.Care = Capped(Kid.Care + 25); }
	Practise(Who.Id, Skill::Charisma, 6);
	Who.Lonely = Capped(Who.Lonely - 30);
	return "You spend time with your family.";
}

void Sim::UpdateFamily(Player& Who)
{
	static const char* const Names[] = {"Rosie", "Eli", "June", "Theo", "Maya", "Owen", "Ruby", "Leo", "Nora", "Sam", "Ivy", "Max"};
	const bool bMorning = Clock % 24 == 8;

	std::vector<PersonId> Lovers;
	for (auto& Tie : Who.Bonds)
	{
		if (!IsLover(Tie.second)) { continue; }
		const Npc* Person = FindNpc(Tie.first);
		if (!Person || !Person->Alive)
		{
			Tell(Who.Id, "You lost " + NameOf(Tie.first) + ".");
			Tie.second.Stage = static_cast<int>(Romance::None);
			continue;
		}
		Lovers.push_back(Tie.first);
	}
	for (PersonId Id : Lovers)
	{
		Npc& Person = *FindNpc(Id);
		Bond& Tie = Who.Bonds[Id];
		if (Lovers.size() > 1 && Roll() < 0.02f)
		{
			Tell(Who.Id, Person.Name + " found out you're seeing somebody else.");
			EndRomance(Who, Person, true);
			continue;
		}
		if (!bMorning) { continue; }
		if (Clock - std::max(Tie.LastFlirt, std::max(Tie.LastDate, Tie.LastNight)) > 24) { Tie.Love = Capped(Tie.Love - 3); }
		if (IsSpouse(Tie)) { Who.Stashed += 25; } // a second income
		if (Tie.Love < 15 || OpinionOf(Id, Who.Id).Trust < -15.f)
		{
			Tell(Who.Id, Person.Name + " left you.");
			EndRomance(Who, Person, true);
		}
	}

	for (size_t Index = 0; Index < Who.Babies.size();)
	{
		const Expecting Baby = Who.Babies[Index];
		const Npc* Parent = FindNpc(Baby.With);
		const bool bLost = !Baby.PlayerCarries && Baby.With != Nobody && (!Parent || !Parent->Alive);
		if (!bLost && Clock < Baby.Due) { ++Index; continue; }
		Who.Babies.erase(Who.Babies.begin() + static_cast<std::ptrdiff_t>(Index));
		if (bLost) { continue; }
		Child Kid;
		Kid.Name = Names[static_cast<size_t>(std::min(11, static_cast<int>(Roll() * 12.f)))];
		Kid.OtherParent = Baby.With;
		Kid.Born = Clock;
		Who.Children.push_back(Kid);
		Tell(Who.Id, Baby.With == Nobody ? Kid.Name + " comes home with you. You're a parent now." : "You and " + NameOf(Baby.With) + " have a baby: " + Kid.Name + "!");
	}

	if (!bMorning) { return; }
	const bool bHelp = std::any_of(Lovers.begin(), Lovers.end(), [&](PersonId Id) { return IsSpouse(Who.Bonds[Id]); });
	for (size_t Index = 0; Index < Who.Children.size();)
	{
		Child& Kid = Who.Children[Index];
		if ((Clock - Kid.Born) / HoursPerChildYear >= 18)
		{
			Tell(Who.Id, Kid.Name + " is all grown up and moves out on their own.");
			Who.Children.erase(Who.Children.begin() + static_cast<std::ptrdiff_t>(Index));
			continue;
		}
		Kid.Care -= bHelp ? 3 : 8;
		if (Who.Stashed >= ChildCost) { Who.Stashed -= ChildCost; }
		else { Kid.Care -= 15; }
		if (InCustody(Who.Id) && !bHelp) { Kid.Care -= 10; }
		if (Who.Lives == static_cast<int>(Home::Street)) { Kid.Care -= 10; }
		Kid.Care = Capped(Kid.Care);
		if (Kid.Care == 0)
		{
			Tell(Who.Id, "The county placed " + Kid.Name + " with relatives. They weren't being looked after.");
			Who.Children.erase(Who.Children.begin() + static_cast<std::ptrdiff_t>(Index));
			continue;
		}
		++Index;
	}
}

// What you can do

std::vector<Choice> Sim::Choices(PersonId PlayerId, const Nearby& Here) const
{
	std::vector<Choice> Out;
	const Player* Human = FindPlayer(PlayerId);
	if (!Human) { return Out; }
	if (!Human->Ready) { SetupChoices(*Human, Out); return Out; }
	CourtChoices(*Human, Here.Court, Out);
	if (InCustody(PlayerId)) { InsideChoices(*Human, Here, Out); return Out; }
	if (Human->Asleep > 0) { Out.clear(); Add(Out, Act::WakeUp, "Wake up"); return Out; }
	if (Human->Game.Active) { Out.clear(); Add(Out, Act::LetSkillDecide, "Let your skill decide"); Add(Out, Act::StopGame, "Stop"); return Out; }
	// Court first, then the person in front of you, then the place you're in.
	const Npc* Person = FindNpc(Here.Who);
	// Nobody deals, talks or dates while asleep or held captive.
	if (Person && Person->Alive && Person->HeldBy == Nobody && !IsSleeping(Here.Who))
	{
		Add(Out, Act::Business, "Ask about work");
		Add(Out, Act::GetToKnow, "Get to know them");
		const auto Known = Human->Secrets.find(Here.Who);
		if (Known != Human->Secrets.end() && !Known->second) { Add(Out, Act::Pressure, "Use their secret against them"); }
		else if (ReactTo(Here.Who, PlayerId) == Reaction::Arrest) { Add(Out, Act::Pressure, "Offer a bribe"); }
		if (Person->CrewOf == PlayerId) { Add(Out, Act::Recruit, "Let them go from your crew"); }
		else if (Person->Job != Role::Cop && OpinionOf(Here.Who, PlayerId).Trust >= 50.f) { Add(Out, Act::Recruit, "Hire them for your crew"); }
		if (Human->BreakIn == 0) { RomanceChoices(*Human, *Person, Out); } // nor with somebody who broke in
	}
	LootChoices(*Human, Here, Out);
	InsideHouseChoices(*Human, Here, Out);
	StreetChoices(*Human, Here, Out);
	NeedChoices(*Human, Here, Out);
	WorkChoices(*Human, Here.Work, Out);
	if (!Person)
	{
		if (!Human->Children.empty()) { Add(Out, Act::FamilyTime, "Spend time with your family"); }
		const bool bAdopting = std::any_of(Human->Babies.begin(), Human->Babies.end(), [](const Expecting& Baby) { return Baby.With == Nobody; });
		if (Here.Court && !bAdopting) { Add(Out, Act::Adopt, "Apply to adopt a child (" + Cash(AdoptionCost) + ")"); }
	}
	return Out;
}

std::string Sim::Do(PersonId PlayerId, const Nearby& Here, Act What, int Extra)
{
	const std::vector<Choice> Offered = Choices(PlayerId, Here);
	const bool bOffered = std::any_of(Offered.begin(), Offered.end(), [&](const Choice& Next) { return Next.What == What && Next.Extra == Extra; });
	if (!bOffered) { return std::string(); }
	Player& Human = *FindPlayer(PlayerId);
	switch (What)
	{
	case Act::ChooseBody: case Act::AddPoint: case Act::StartOver: case Act::FinishSetup: return DoSetup(Human, What, Extra);
	case Act::Business: return DoBusiness(PlayerId, Here.Who);
	case Act::GetToKnow: return GetToKnow(PlayerId, Here.Who);
	case Act::Pressure: return Pressure(PlayerId, Here.Who);
	case Act::Recruit: return Recruit(PlayerId, Here.Who);
	case Act::Flirt: case Act::AskOut: case Act::GoOnDate: case Act::SpendNight: case Act::TryForBaby: case Act::Propose: case Act::BreakUp:
		return DoRomance(Human, *FindNpc(Here.Who), What);
	case Act::FamilyTime: case Act::Adopt: return DoFamily(Human, What);
	case Act::Apply: case Act::StartShift: case Act::EndShift: case Act::Quit: return DoWork(Human, Here.Work, What);
	case Act::Eat: case Act::Sleep: case Act::SleepRough: case Act::WakeUp: case Act::Rent: case Act::HideGoods: case Act::TakeGoods: return DoNeed(Human, Here, What);
	case Act::BuySome: case Act::BuyBulk: case Act::OfferGoods: case Act::Kidnap: case Act::DemandRansom: case Act::Release:
	case Act::LookInside:
		return DoStreet(PlayerId, Here, What, Extra);
	case Act::DoTime: case Act::WorkDetail: case Act::WorkOut: case Act::AskGuard: case Act::LetIn: case Act::SendAway: return DoInside(Human, Here, What);
	case Act::Burgle: case Act::RobHouse: case Act::Knock: case Act::GoIn: case Act::TakeItem: case Act::Leave: case Act::WakeThem: case Act::ShutAlarm: return DoHouse(Human, Here, What);
	case Act::SearchStash: case Act::StealStash: case Act::ReturnWallet: case Act::PickPocket: case Act::SellThings: case Act::UseThing: return DoLoot(Human, Here, What, Extra);
	case Act::WorkTask: StartTask(Human, Here); return std::string();
	case Act::LetSkillDecide: return SkillDecides(Human, Here);
	case Act::StopGame: Human.Game.Active = false; Human.Game.Won = false; return std::string();
	default: return DoCourt(Human, What);
	}
}
}
