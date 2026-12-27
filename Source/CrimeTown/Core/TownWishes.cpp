// What townspeople want from day to day, what becomes of their goals, and who moves in, moves away and makes friends.
// Who they are to begin with is rolled in TownPool.cpp.
#include "TownSim.h"
#include "TownDice.h"
#include <algorithm>
#include <cmath>

namespace Town
{
namespace
{
constexpr int LunchCost = 12;
constexpr int WishHours = 48;
constexpr int LoanHours = 72;
constexpr int EmptyHours = 7 * 24; // before somebody new buys an empty house
constexpr int MostFriends = 2;

std::string OfMoney(int Amount) { return "$" + std::to_string(Amount); }
bool IsMarriage(const std::string& Tie) { return Tie == "wife" || Tie == "husband"; }
bool IsFree(const Npc& Person) { return IsAround(Person) && Person.HeldBy == Nobody && (Person.Where == Place::City || Person.Where == Place::Motel); }
}

bool Sim::HasMet(PersonId PlayerId, PersonId NpcId) const
{
	const Player* Human = FindPlayer(PlayerId);
	if (!Human) { return false; }
	const auto Known = Human->Met.find(NpcId);
	return Known != Human->Met.end() && Known->second.Talks > 0;
}

// One trait shows the first time you talk. The rest take trust, or living with them.
std::vector<Quirk> Sim::NoticedIn(PersonId PlayerId, PersonId NpcId) const
{
	std::vector<Quirk> Out;
	const Npc* Person = FindNpc(NpcId);
	const Player* Human = FindPlayer(PlayerId);
	if (!Person || !Human || !HasMet(PlayerId, NpcId)) { return Out; }
	const float Trust = OpinionOf(NpcId, PlayerId).Trust * LeanOf(*Person, Bent::Opens);
	const auto Tie = Human->Bonds.find(NpcId);
	const bool bClose = Person->CrewOf == PlayerId || Trust >= 30.f || (Tie != Human->Bonds.end() && Tie->second.Stage != static_cast<int>(Romance::None));
	const size_t Shown = bClose ? 99 : Trust >= 18.f ? 3 : Trust >= 6.f || Human->Met.at(NpcId).Talks >= 4 ? 2 : 1;
	for (int Has : Person->Quirks) { if (Out.size() < Shown) { Out.push_back(static_cast<Quirk>(Has)); } }
	return Out;
}

// Wants

void Sim::MakeWish(Npc& Person, int Salt) const
{
	Person.Wants = Wish();
	if (!IsFree(Person) || Person.Job == Role::Inmate || Person.Job == Role::Guard || Person.Job == Role::Soldier) { return; }
	const auto Dice = [&](unsigned More) { return static_cast<int>(Luck::Scramble(Person.Id * 31 + Salt, Clock / 24, 600u + More) % 1000u); };
	if (Dice(0) >= 450) { return; } // most days people get by on their own

	std::vector<int> Things;
	for (int Has : Person.Interests) { if (const char* Name = Interests()[static_cast<size_t>(Has)].Wants) { Things.push_back(ThingCalled(Name)); } }
	const int Wealth = Person.House >= 0 ? LookUpHouse(Person.House).Wealth : 2;
	const int Lunch = HasQuirk(Person, Quirk::BigEater) ? 5 : 2;
	const int Talk = HasQuirk(Person, Quirk::Loner) ? 0 : HasQuirk(Person, Quirk::Outgoing) ? 4 : 2;
	const int Thing = Things.empty() ? 0 : 4;
	const int Loan = Person.OwesTo != Nobody || Person.Job == Role::Gangster || HasQuirk(Person, Quirk::PennyPincher) ? 0 : HasQuirk(Person, Quirk::BigSpender) ? 4 : Wealth <= 2 ? 2 : 0;
	const int Help = Person.House < 0 ? 0 : HasQuirk(Person, Quirk::TakesItEasy) ? 5 : HasQuirk(Person, Quirk::HardWorker) ? 1 : 3;
	int Left = Dice(1) % (Lunch + Talk + Thing + Loan + Help);
	Person.Wants.Until = Clock + WishHours;
	const auto Is = [&](WishKind Kind, int Weight) { const bool bThis = Left >= 0 && Left < Weight; Left -= Weight; if (bThis) { Person.Wants.Kind = static_cast<int>(Kind); } return bThis; };
	if (Is(WishKind::Lunch, Lunch) || Is(WishKind::Talk, Talk)) { return; }
	const float Gives = LeanOf(Person, Bent::Gives);
	if (Is(WishKind::Thing, Thing))
	{
		Person.Wants.What = Things[static_cast<size_t>(Dice(2)) % Things.size()];
		const int Worth = std::max(40, Town::Things()[static_cast<size_t>(Person.Wants.What)].Value);
		Person.Wants.Pay = static_cast<int>(static_cast<float>(Worth) * std::min(1.f, 0.75f * Gives) + 0.5f); // more than a fence pays
		return;
	}
	if (Is(WishKind::Loan, Loan)) { Person.Wants.Pay = 20 + 10 * (Dice(3) % 9); return; }
	if (!Is(WishKind::Help, Help)) { return; }
	Person.Wants.What = Dice(4) % static_cast<int>(Chores().size());
	Person.Wants.Pay = static_cast<int>(static_cast<float>(Chores()[static_cast<size_t>(Person.Wants.What)].Pay) * Gives + 0.5f);
}

void Sim::Helped(Player& Who, Npc& Person, float Trust)
{
	Shift(Person, Who.Id, Trust * LeanOf(Person, Bent::Warms), -3.f, 3.f);
	const float Size = Person.Aim >= 0 ? static_cast<float>(Aims()[static_cast<size_t>(Person.Aim)].Size) : 1.f;
	Person.GoalProgress = std::min(1.f, Person.GoalProgress + 0.15f / Size); // one thing less on their mind
	Practise(Who.Id, Skill::Charisma, 6);
}

void Sim::WishChoices(const Player& Who, const Npc& With, std::vector<Choice>& Out) const
{
	if (InCustody(Who.Id) || !HasMet(Who.Id, With.Id) || !WillDeal(With.Id, Who.Id)) { return; }
	Choice Next;
	Next.What = Act::GrantWish;
	const Wish& Asked = With.Wants;
	switch (static_cast<WishKind>(Asked.Kind))
	{
	case WishKind::Lunch: Next.Label = "Buy them lunch (" + OfMoney(LunchCost) + ")"; break;
	case WishKind::Thing:
		if (!Who.Bag.count(Asked.What)) { return; }
		Next.Label = std::string("Sell them ") + Things()[static_cast<size_t>(Asked.What)].Name + " (" + OfMoney(Asked.Pay) + ")";
		break;
	case WishKind::Loan: Next.Label = "Lend them " + OfMoney(Asked.Pay) + " (you get " + OfMoney(Asked.Pay * 115 / 100) + " back)"; break;
	case WishKind::Help: Next.Label = std::string("Help them ") + Chores()[static_cast<size_t>(Asked.What)].Doing + " (" + OfMoney(Asked.Pay) + ")"; break;
	default: return; // somebody to talk to is somebody to talk to
	}
	Out.push_back(Next);
}

std::string Sim::DoWish(Player& Who, const Nearby& Here)
{
	Npc& Person = *FindNpc(Here.Who);
	const Wish Asked = Person.Wants;
	switch (static_cast<WishKind>(Asked.Kind))
	{
	case WishKind::Lunch:
		if (!Pay(Who, LunchCost)) { return "You can't even buy your own lunch."; }
		Person.Wants = Wish();
		Person.Needs[static_cast<int>(Need::Food)] = Person.Needs[static_cast<int>(Need::Company)] = 0.f;
		Who.Hunger = std::max(0, Who.Hunger - 45);
		Who.Lonely = std::max(0, Who.Lonely - 20);
		Did(Who, WantKind::Eat);
		Did(Who, WantKind::SeePeople);
		Helped(Who, Person, 7.f);
		return "You get sandwiches and sit on the curb with " + Person.Name + ". " + (HasQuirk(Person, Quirk::BigEater) ? "They finish theirs, and look at yours." : HasQuirk(Person, Quirk::TightLipped) || HasQuirk(Person, Quirk::Shy) ? "Neither of you says much, and it's nice." : "They talk the whole time.");
	case WishKind::Thing:
	{
		HeldThings& Held = Who.Bag[Asked.What];
		Held.Value -= Held.Value / std::max(1, Held.Count);
		if (--Held.Count <= 0) { Who.Bag.erase(Asked.What); }
		Person.Wants = Wish();
		Earn(Who, Asked.Pay, false);
		Did(Who, WantKind::SellLoot);
		Helped(Who, Person, 6.f);
		return Person.Name + " has wanted " + Things()[static_cast<size_t>(Asked.What)].Name + " for ages, and pays you " + OfMoney(Asked.Pay) + "." + (Person.Personality.Honesty > 0.7f ? " They don't ask where it's from, but you can see them wonder." : "");
	}
	case WishKind::Loan:
		if (!Pay(Who, Asked.Pay)) { return "You don't have " + OfMoney(Asked.Pay) + " to lend."; }
		Person.Wants = Wish();
		Person.OwesTo = Who.Id;
		Person.Owes = Asked.Pay * 115 / 100;
		Person.OwesDue = Clock + LoanHours;
		Person.Needs[static_cast<int>(Need::Money)] = 0.f;
		Helped(Who, Person, 8.f);
		return Person.Name + " owes you " + OfMoney(Person.Owes) + ", and says you'll have it in three days.";
	case WishKind::Help:
		BeginGame(Who, Chores()[static_cast<size_t>(Asked.What)].What, Here, FavorSubject + Asked.What);
		return std::string();
	default: return std::string();
	}
}

std::string Sim::Favored(Player& Who, PersonId NpcId, int Chore, float Quality)
{
	Npc& Person = *FindNpc(NpcId);
	if (Person.Wants.Kind != static_cast<int>(WishKind::Help) || Person.Wants.What != Chore) { return "They already found somebody else."; }
	const int Money = static_cast<int>(static_cast<float>(Person.Wants.Pay) * (Quality >= 0.75f ? 1.f : 0.5f + 0.5f * Quality));
	Person.Wants = Wish();
	Tire(Who, 6, 12);
	Practise(Who.Id, Skill::Work, 4 + static_cast<int>(6.f * Quality));
	Did(Who, WantKind::SeePeople);
	Earn(Who, Money, false);
	if (Quality < 0.4f) { Shift(Person, Who.Id, -2.f, 0.f, -3.f); return Person.Name + " looks at it for a long time, and gives you " + OfMoney(Money) + " to go home."; }
	Helped(Who, Person, 4.f + 5.f * Quality);
	Felt(Who, Moment::HelpedSomebody);
	return Person.Name + (Quality >= 0.75f ? " can't believe how good it looks. You get " : " says it'll do, and thank you. You get ") + OfMoney(Money) + ".";
}

// Goals

bool Sim::IsPartnered(const Npc& Person) const
{
	for (const Player& Human : Humans) { const auto Tie = Human.Bonds.find(Person.Id); if (Tie != Human.Bonds.end() && Tie->second.Stage != static_cast<int>(Romance::None)) { return true; } }
	return std::any_of(Person.Ties.begin(), Person.Ties.end(), [&](const std::pair<const PersonId, std::string>& Tie) { const Npc* Other = FindNpc(Tie.first); return IsMarriage(Tie.second) && Other && IsAround(*Other); });
}

// Somebody in town who is also on their own, or somebody new who moves here for them. Returns who it is.
PersonId Sim::WeddingFor(PersonId Id)
{
	const Npc Groom = *FindNpc(Id); // or bride. A copy, because meeting somebody new moves everybody around in memory
	const bool bWoman = Luck::Scramble(Id, 0, 610u) % 12u == 0 ? Groom.Woman : !Groom.Woman;
	PersonId With = Nobody;
	unsigned Best = 0;
	for (const Npc& Other : People)
	{
		const bool bSuits = IsFree(Other) && Other.Id != Id && Other.Job == Role::Civilian && !IsWritten(Other) && Other.House >= 0 && Other.House != Groom.House && Other.Woman == bWoman && Other.Age >= Groom.Age - 10 && Other.Age <= Groom.Age + 10;
		const auto Tie = Groom.Ties.find(Other.Id);
		const bool bFamily = Tie != Groom.Ties.end() && (Tie->second == "mother" || Tie->second == "father" || Tie->second == "son" || Tie->second == "daughter");
		if (!bSuits || bFamily || Other.CrewOf != Nobody || HasQuirk(Other, Quirk::NotLooking) || IsPartnered(Other)) { continue; }
		const unsigned Score = 1u + Luck::Scramble(Id, Other.Id, 611u) % 1000u + (Tie != Groom.Ties.end() ? 5000u : 0u); // friends first
		if (Score > Best) { Best = Score; With = Other.Id; }
	}
	if (With == Nobody)
	{
		Mold From;
		From.Seed = Luck::Scramble(Id, Clock, 612u);
		From.House = Groom.House;
		From.Wealth = Groom.House >= 0 ? LookUpHouse(Groom.House).Wealth : 2;
		From.Woman = bWoman ? 1 : 0;
		From.Youngest = Groom.Age - 6;
		From.Oldest = Groom.Age + 6;
		From.bCouple = true;
		With = AddNpc(RollNew(From));
	}
	Npc& Spouse = *FindNpc(With);
	const int OldHouse = Spouse.House;
	if (Groom.House >= 0) { Spouse.House = Groom.House; }
	SetTie(Id, With, Groom.Woman ? "wife" : "husband", bWoman ? "wife" : "husband");
	if (Spouse.Aim >= 0 && Aims()[static_cast<size_t>(Spouse.Aim)].For == GoalFor::Singles)
	{
		Spouse.Aim = RollAim(Spouse, Luck::Scramble(With, Clock, 613u), Groom.House >= 0 ? LookUpHouse(Groom.House).Wealth : 2, true, Spouse.Aim);
		if (Spouse.Aim >= 0) { Spouse.Goal = Aims()[static_cast<size_t>(Spouse.Aim)].Text; Spouse.GoalProgress = 0.f; }
	}
	if (OldHouse != Groom.House) { CheckEmpty(OldHouse); }
	return With;
}

bool Sim::GoalComesTrue(PersonId Id, std::string& News)
{
	Npc* Person = FindNpc(Id);
	const int Reached = Person->Aim;
	const AimFacts& Facts = Aims()[static_cast<size_t>(Reached)];
	int Stage = 0; // with a player
	for (const Player& Human : Humans) { const auto Tie = Human.Bonds.find(Id); if (Tie != Human.Bonds.end()) { Stage = std::max(Stage, Tie->second.Stage); } }
	const std::string Name = Person->Name;
	News = Name + Facts.News;
	switch (Facts.End)
	{
	case GoalEnd::Leaves:
		if (Stage != static_cast<int>(Romance::None) || Person->CrewOf != Nobody) { News = Name + " had the car packed to leave town, and stayed because of somebody."; break; }
		if (Person->HeldBy != Nobody) { return false; }
		MoveAway(Id);
		return true;
	case GoalEnd::Marries:
		if (Stage == static_cast<int>(Romance::Dating)) { Person->GoalProgress = 0.95f; return false; } // they're waiting for you to ask
		if (Stage == static_cast<int>(Romance::None) && !IsPartnered(*Person))
		{
			const PersonId With = WeddingFor(Id);
			Person = FindNpc(Id);
			News = Name + " and " + NameOf(With) + " got married.";
		}
		break;
	case GoalEnd::GetsClean: Person->Uses = -1; break;
	case GoalEnd::JoinsPolice:
		Person->Job = Person->NextJob = Role::Cop;
		Person->Trade = -1;
		Person->Duty = NoDuty;
		GiveDuty(Id);
		Person->CrewOf = Nobody;
		Person->Sells = Person->Uses = -1;
		Person->Name = "Officer " + Name.substr(Name.rfind(' ') + 1);
		break;
	case GoalEnd::Slims: Person->Looks.Fat = std::max(15, Person->Looks.Fat - 35); break;
	case GoalEnd::Retires: Person->Trade = TradeCalled("retired"); Person->Duty = Jobless; break;
	case GoalEnd::OpensShop: Person->Trade = TradeCalled("owner of a little shop"); Person->Duty = Jobless; Person->SecretWorth += 100; break;
	case GoalEnd::Richer: Person->SecretWorth += 80; Person->Needs[static_cast<int>(Need::Money)] = 0.f; break;
	default: break;
	}
	Person->GoalDone = true;
	Person->GoalNews = News;
	// There's always something else to want.
	Person->Aim = RollAim(*Person, Luck::Scramble(Id, Clock, 614u), Person->House >= 0 ? LookUpHouse(Person->House).Wealth : 2, IsPartnered(*Person), Reached);
	Person->Goal = Person->Aim >= 0 ? Aims()[static_cast<size_t>(Person->Aim)].Text : "keep things just the way they are";
	Person->GoalProgress = 0.f;
	return true;
}

// Coming and going

void Sim::MoveAway(PersonId Id)
{
	std::vector<PersonId> Leaving = {Id};
	const int House = FindNpc(Id)->House;
	for (const auto& Tie : FindNpc(Id)->Ties) { const Npc* Other = FindNpc(Tie.first); if (IsMarriage(Tie.second) && Other && IsFree(*Other) && Other->House == House && Other->CrewOf == Nobody) { Leaving.push_back(Tie.first); } }
	for (PersonId Each : Leaving)
	{
		Npc& Person = *FindNpc(Each);
		if (Player* Lender = FindPlayer(Person.OwesTo)) { Earn(*Lender, Person.Owes, true); Tell(Lender->Id, Person.Name + " is moving away, and pays back the " + OfMoney(Person.Owes) + " first."); }
		for (Player& Human : Humans) { Human.Rackets.erase(Each); }
		Person.OwesTo = Nobody;
		Person.Owes = Person.OwesDue = Person.Reporting = 0;
		Person.Wants = Wish();
		Person.GoalDone = true;
		Person.GoalProgress = 0.f;
		Person.Where = Place::Away;
		Person.House = -1;
	}
	CheckEmpty(House);
}

void Sim::CheckEmpty(int House)
{
	if (House < 0 || Gone.count(House)) { return; }
	for (const Npc& Person : People) { if (Person.House == House && IsAround(Person)) { return; } }
	for (const Player& Human : Humans) { if (Human.Inside == House) { return; } }
	for (Npc& Person : People) { if (Person.House == House) { Person.House = -1; } }
	Emptied.erase(House);
	Burgled.erase(House);
	if (House >= FirstLot) { ++Turnover[House]; return; } // somebody was waiting for it
	Gone[House] = Clock;
}

// People who love the same things find each other.
void Sim::FindFriends(PersonId Id)
{
	Npc* Person = FindNpc(Id);
	const auto IsPal = [](const Npc& One, PersonId Other) { const auto Tie = One.Ties.find(Other); return Tie != One.Ties.end(); };
	if (Luck::Scramble(Id, 0, 620u) % 100u < 55u || HasQuirk(*Person, Quirk::Loner)) { Person = nullptr; }
	PersonId Best = Nobody;
	unsigned Least = ~0u;
	const char* Pal = nullptr;
	for (const Npc& Other : People)
	{
		if (!Person || Other.Id == Id || !IsFree(Other) || IsPal(Other, Id) || (Other.House >= 0 && Other.House == Person->House) || (Other.Job != Role::Civilian && Other.Job != Role::Clerk) || static_cast<int>(Other.Ties.size()) > MostFriends) { continue; }
		for (int Has : Person->Interests)
		{
			if (std::find(Other.Interests.begin(), Other.Interests.end(), Has) == Other.Interests.end()) { continue; }
			const unsigned Score = Luck::Scramble(Id, Other.Id, 621u);
			if (Score < Least) { Least = Score; Best = Other.Id; Pal = Interests()[static_cast<size_t>(Has)].Pal; }
		}
	}
	if (Best != Nobody)
	{
		SetTie(Id, Best, Pal, Pal);
		if (FindNpc(Best)->Sells >= 0) { FindNpc(Id)->Tips.push_back(Best); }
		if (FindNpc(Id)->Sells >= 0) { FindNpc(Best)->Tips.push_back(Id); }
	}
	// Whoever takes something gets it from somebody.
	Person = FindNpc(Id);
	for (const Npc& Other : People) { if (Person->Uses >= 0 && Person->Tips.empty() && Other.Id != Id && IsFree(Other) && Other.Sells == Person->Uses) { Person->Tips.push_back(Other.Id); break; } }
}

Npc Sim::RollNew(Mold From) const
{
	Npc Out = RollPerson(From);
	const auto IsTaken = [&](const Npc& Person)
	{
		const std::string First = Person.Name.substr(0, Person.Name.find(' '));
		return std::any_of(People.begin(), People.end(), [&](const Npc& Other) { return Other.Name == Person.Name || (Person.House >= 0 && Other.House == Person.House && Other.Name.rfind(First + " ", 0) == 0); });
	};
	for (int Try = 1; Try < 40 && IsTaken(Out); ++Try)
	{
		if (From.Job == Role::Cop) { From.Family = RollFamilyName(Luck::Scramble(static_cast<int>(From.Seed), Try, 630u)); }
		else { From.First = RollFirstName(Luck::Scramble(static_cast<int>(From.Seed), Try, 631u), Out.Woman); }
		Out = RollPerson(From);
	}
	return Out;
}

// Somebody new, with nowhere to live yet.
PersonId Sim::Arrive(Role Job)
{
	Mold From;
	From.Seed = Luck::Scramble(NextId, Clock, 640u);
	From.Job = Job;
	if (Job != Role::Civilian) { From.Oldest = 45; }
	const PersonId Id = AddNpc(RollNew(From));
	if (Job != Role::Civilian) { FindNpc(Id)->Lodger = true; GiveDuty(Id); } // a room at the motel, to begin with
	MakeWish(*FindNpc(Id), 0);
	SettlePlans(true);
	return Id;
}

void Sim::Newcomers()
{
	const auto Count = [&](Role Job, bool bAlive) { return std::count_if(People.begin(), People.end(), [&](const Npc& Person) { return Person.Job == Job && Person.Where != Place::Jail && Person.Where != Place::Prison && Person.Alive == bAlive; }); };
	const auto Arrives = [this](Role Job) { return NameOf(Arrive(Job)); };
	const bool bToday = Luck::Scramble(Clock, 0, 641u) % 4u == 0;
	std::string News;
	if (bToday && Count(Role::Cop, false) > 0 && Count(Role::Cop, true) < 2) { News = Arrives(Role::Cop) + " is new on the police force."; }
	else if (Count(Role::Clerk, false) > 0 && Count(Role::Clerk, true) == 0) { News = Arrives(Role::Clerk) + " runs the corner store now."; }
	else if (bToday && Count(Role::Gangster, false) > 0 && Count(Role::Gangster, true) == 0) { Arrives(Role::Gangster); } // nobody announces that
	if (!News.empty()) { for (const Player& Human : Humans) { Tell(Human.Id, News); } }
}

void Sim::UpdatePeople()
{
	const int HourOfDay = Clock % 24;
	std::set<int> Homes;
	for (Npc& Person : People)
	{
		if (Person.House >= 0) { Homes.insert(Person.House); }
		if (!IsAround(Person)) { continue; }
		if (Person.Wants.Kind != 0 && Clock >= Person.Wants.Until) { Person.Wants = Wish(); }
		if (HourOfDay == 9 && Person.Wants.Kind == 0) { MakeWish(Person, 0); }
		const float Forgives = LeanOf(Person, Bent::Forgives) - 1.f;
		if (HourOfDay == 6 && Forgives > 0.f) { for (auto& View : Person.Opinions) { if (View.second.Trust < 0.f) { View.second.Trust = std::min(0.f, View.second.Trust + Forgives); } } }
		if (Person.OwesTo == Nobody || Clock < Person.OwesDue || !IsFree(Person)) { continue; }
		Player* Lender = FindPlayer(Person.OwesTo);
		if (Lender && Roll() > 0.3f + 0.65f * Person.Personality.Honesty) { Person.OwesDue = Clock + WishHours; Tell(Lender->Id, Person.Name + " doesn't have your " + OfMoney(Person.Owes) + " yet, and asks for two more days."); continue; }
		if (Lender) { Earn(*Lender, Person.Owes, true); Shift(Person, Lender->Id, 3.f, 0.f, 2.f); Tell(Lender->Id, Person.Name + " pays back the " + OfMoney(Person.Owes) + " they owed you."); }
		Person.OwesTo = Nobody;
		Person.Owes = Person.OwesDue = 0;
	}
	if (HourOfDay != 9) { return; }
	for (int House : Homes) { CheckEmpty(House); }
	for (auto Next = Gone.begin(); Next != Gone.end();)
	{
		const int House = Next->first;
		const bool bKept = std::any_of(Humans.begin(), Humans.end(), [&](const Player& Human) { return Human.Inside == House || EstateOf(Human.Id, House); });
		if (bKept || Clock - Next->second < EmptyHours) { ++Next; continue; }
		++Turnover[House];
		Next = Gone.erase(Next);
	}
	Newcomers();
}

// Filling the streets

std::set<PersonId> Sim::Remembered() const
{
	std::set<PersonId> Out;
	for (const Player& Human : Humans)
	{
		for (const auto& Next : Human.Met) { Out.insert(Next.first); }
		for (const auto& Next : Human.LastTalks) { Out.insert(Next.first); }
		for (const auto& Next : Human.Bonds) { Out.insert(Next.first); }
		for (const auto& Next : Human.Secrets) { Out.insert(Next.first); }
		for (const auto& Next : Human.Rackets) { Out.insert(Next.first); }
		for (const Expecting& Next : Human.Babies) { Out.insert(Next.With); }
		for (const Child& Next : Human.Children) { Out.insert(Next.OtherParent); }
		Out.insert(Human.Leads.begin(), Human.Leads.end());
		Out.insert(Human.Visitor);
		Out.insert(Human.Game.Who);
	}
	for (const TruthEvent& Fact : Log) { Out.insert(Fact.Actor); Out.insert(Fact.Target); }
	for (const auto& Next : Detained) { Out.insert(Next.first); }
	for (const Gig& Open : OpenGigs) { Out.insert(Open.Giver); Out.insert(Open.Target); }
	std::vector<PersonId> Friends;
	for (const Npc& Person : People)
	{
		const bool bFeels = std::any_of(Person.Opinions.begin(), Person.Opinions.end(), [&](const std::pair<const PersonId, Opinion>& View) { return FindPlayer(View.first) && (std::fabs(View.second.Trust) >= 5.f || View.second.Fear >= 5.f); });
		const bool bSaw = std::any_of(Person.Memories.begin(), Person.Memories.end(), [](const Memory& Known) { return Known.How != Source::Heard; });
		if (bFeels || bSaw || Person.Job != Role::Civilian || !Person.Alive || Person.OwesTo != Nobody || Person.HeldBy != Nobody || Person.CrewOf != Nobody || Person.Reporting != 0
			|| IsHurt(Person.Flesh) || Burgled.count(Person.House) || std::any_of(Humans.begin(), Humans.end(), [&](const Player& Human) { return Human.Inside == Person.House; })) { Out.insert(Person.Id); }
	}
	for (const Npc& Person : People) { if (Out.count(Person.Id)) { for (const auto& Tie : Person.Ties) { Friends.push_back(Tie.first); } Friends.insert(Friends.end(), Person.Tips.begin(), Person.Tips.end()); } }
	Out.insert(Friends.begin(), Friends.end());
	// The town can't do without these, but that doesn't mean anybody knows their friends.
	for (const Npc& Person : People) { if (Person.House < 0 || !Person.Lines.empty() || Person.Duty >= 0) { Out.insert(Person.Id); } }
	return Out;
}

void Sim::ForgetHousehold(int House)
{
	std::set<PersonId> Lost;
	for (const Npc& Person : People) { if (Person.House == House) { Lost.insert(Person.Id); } }
	for (PersonId Id : Lost) { HourPlans.erase(Id); }
	People.erase(std::remove_if(People.begin(), People.end(), [&](const Npc& Person) { return Lost.count(Person.Id) > 0; }), People.end());
	for (PersonId Id : Lost) { Sway.erase(Id); }
	for (Npc& Person : People)
	{
		for (PersonId Id : Lost) { Person.Ties.erase(Id); Person.Opinions.erase(Id); }
		Person.Tips.erase(std::remove_if(Person.Tips.begin(), Person.Tips.end(), [&](PersonId Id) { return Lost.count(Id) > 0; }), Person.Tips.end());
	}
}

// The same house always rolls the same people, so strangers you walked past on the far side of town can wait there as a number until you come back.
int Sim::FillStreets(const std::vector<int>& Near, int Most)
{
	std::set<int> Known;
	for (const Npc& Person : People) { if (Person.House >= 0) { Known.insert(Person.House); } }
	const auto Next = std::find_if(Near.begin(), Near.end(), [&](int House) { return House >= 0 && !Known.count(House) && !IsVacant(House); });
	if (Next == Near.end()) { return 0; }
	const std::set<PersonId> Kept = Remembered();
	std::set<int> Fixed(Near.begin(), Near.end()); // these stay
	int Strangers = 0;
	for (const Npc& Person : People) { if (Kept.count(Person.Id)) { Fixed.insert(Person.House); } else { ++Strangers; } }
	while (Strangers + 2 > Most)
	{
		const auto Far = std::find_if(People.begin(), People.end(), [&](const Npc& Person) { return Person.House >= 0 && !Fixed.count(Person.House); });
		if (Far == People.end()) { return 0; }
		const size_t Before = People.size();
		ForgetHousehold(Far->House);
		Strangers -= static_cast<int>(Before - People.size());
	}
	return static_cast<int>(MeetHousehold(*Next).size());
}
}
