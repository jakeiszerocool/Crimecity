// The skill tree, and what the menus and the focus view show about the player and the person in front of them.
// Levels come from practice. Every second level, in any mix of skills, gives a point to spend on a perk. So does a dream come true.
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
std::string Small(std::string Text)
{
	if (!Text.empty() && Text[0] >= 'A' && Text[0] <= 'Z') { Text[0] = static_cast<char>(Text[0] - 'A' + 'a'); }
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
	return std::max(0, Levels / LevelsPerPoint + Who.Feats[static_cast<int>(Feat::DreamsDone)] - static_cast<int>(Who.Perks.size()));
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
	case Act::PickPocket: case Act::SellThings: case Act::DemandMoney: case Act::CollectMoney: case Act::FollowTarget: case Act::StrikeTarget: case Act::HelpHurt: case Act::GrantWish: case Act::WinOver: case Act::Inform:
		return ChoiceGroup::Person;
	case Act::DropWant: return ChoiceGroup::Wants;
	case Act::Bandage: case Act::CleanWound: case Act::StitchWound: case Act::TakeOutBullet: case Act::SplintBone: case Act::TakePills: return ChoiceGroup::Body;
	case Act::FamilyTime: case Act::SleepRough: case Act::DemandRansom: case Act::Release:
	case Act::Ride: case Act::UseThing: case Act::LetSkillDecide: case Act::StopGame: case Act::LeaveSide: return ChoiceGroup::Anytime;
	default: return ChoiceGroup::Place;
	}
}

bool IsCrime(Act What)
{
	switch (What)
	{
	case Act::Pressure: case Act::BuySome: case Act::BuyBulk: case Act::OfferGoods: case Act::Kidnap: case Act::DemandRansom: case Act::AskGuard:
	case Act::Burgle: case Act::RobHouse: case Act::TakeItem: case Act::BagUp: case Act::DemandMoney: case Act::CollectMoney: case Act::FollowTarget: case Act::StrikeTarget: case Act::LoseEvidence:
	case Act::StealStash: case Act::PickPocket: case Act::SellThings: case Act::ShutAlarm: case Act::HoldLine: case Act::Sabotage: return true;
	default: return false;
	}
}

std::string Sim::PlaceName(PersonId PlayerId, const Nearby& Here) const
{
	const Player* Human = FindPlayer(PlayerId);
	if (!Human) { return std::string(); }
	if (Human->Asleep > 0) { return "Asleep"; }
	if (InCustody(PlayerId)) { return FindNpc(Human->Visitor) ? "Your cell door" : LockupOf(*Human) == Place::Prison ? "The prison" : "The county jail"; }
	if (Human->Inside >= 0) { return EstateOf(PlayerId, Human->Inside) ? "Your house" : "Inside the house"; }
	std::string Out;
	if (Here.Court) { Out = "The courthouse"; }
	else if (Here.Spot >= 0 && Here.Spot < static_cast<int>(Spots().size())) { Out = Capital(Spots()[static_cast<size_t>(Here.Spot)].Name); }
	else if (Here.Work >= 0 && Here.Work < static_cast<int>(Workplaces().size())) { Out = Capital(Workplaces()[static_cast<size_t>(Here.Work)].Name); }
	else if (Here.House >= 0)
	{
		const Estate* Mine = EstateOf(PlayerId, Here.House);
		const bool bLot = Here.House >= FirstLot;
		Out = Mine ? (Mine->Stage < BuildStages ? "Your building site" : "Your house") : IsForSale(Here.House) ? (bLot ? "An empty lot, for sale" : "A house for sale") : IsVacant(Here.House) ? "An empty house" : "Somebody's house";
	}
	else if (Here.Tree >= 0) { Out = TreeState(Here.Tree) == 1 ? "A stump" : TreeState(Here.Tree) == 2 ? "A young tree" : "A tree"; }
	const int Post = PostAt(Here), Built = PostState(Post);
	if (Built >= 0)
	{
		if (Here.Post >= 0 && !Here.Court && Here.Spot < 0 && Here.Work < 0) { Out = Capital(PostPlaces()[static_cast<size_t>(Post)].Name); }
		Out += Built == HeldPost ? ", held by the troops" : ", barricaded";
	}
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
	Out.Looks = LooksText(*Person);
	if (Person->Alive && HasMet(PlayerId, NpcId))
	{
		const std::vector<Quirk> Noticed = NoticedIn(PlayerId, NpcId);
		for (const Quirk Next : Noticed) { Out.Traits += (Out.Traits.empty() ? "" : ", ") + std::string(Out.Traits.empty() ? FactsOf(Next).Name : Small(FactsOf(Next).Name)); }
		if (!Noticed.empty() && Noticed.size() < Person->Quirks.size()) { Out.Traits += ". There's more to them"; }
		const std::string Wanted = WishText(*Person);
		if (!Wanted.empty()) { Out.Wants = "Wants " + Wanted; }
		if (!Person->Goal.empty() && Noticed.size() >= 2) { Out.Dream = "Hopes to " + Person->Goal + (Person->GoalProgress >= 0.75f ? ", and is nearly there" : Person->GoalProgress >= 0.4f ? ", and is about halfway" : ""); }
	}
	static const char* const Roles[] = {"Townsperson", "Store clerk", "Police officer", "Gangster", "Inmate", "Guard", "Federal soldier"};
	Out.Name = Person->Name;
	const std::string Job = Person->Job == Role::Civilian || Person->Job == Role::Clerk ? JobText(NpcId) : std::string();
	Out.About = !Job.empty() ? Capital(Job) : Person->Job == Role::Civilian && Person->Trade >= 0 && HasMet(PlayerId, NpcId) ? TradeText(*Person) : Roles[static_cast<int>(Person->Job)];
	if (Person->Where == Place::Away) { Out.About += ", moved away"; }
	else if (IsDetained(NpcId)) { Out.About += ", taken by the troops"; }
	else if (PlanOf(NpcId).What == Doing::Working && !IsSleeping(NpcId) && !IsOut(NpcId)) { Out.About += ", on the clock"; }
	if (Person->HeldBy == PlayerId) { Out.About += ", held by you"; }
	else if (IsOut(NpcId)) { Out.About += ", out cold"; }
	else if (IsSleeping(NpcId)) { Out.About += ", asleep"; }
	else if (Person->CrewOf == PlayerId) { Out.About += ", works for you"; }
	if (Person->Alive && BleedingOf(Person->Flesh) > 0) { Out.About += ", bleeding"; }
	else if (Person->Alive && HealthOf(NpcId) <= 60) { Out.About += ", badly hurt"; }
	if (Human->Rackets.count(NpcId)) { Out.About += ", pays you"; }
	if (ContractOn(PlayerId, NpcId)) { Out.About += ", somebody wants them dead"; }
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
		Join(Jobs, (Open.Kind == GigKind::Rob ? std::string("Rob the store") : (Open.Kind == GigKind::Scare ? "Scare " : Open.Kind == GigKind::Kill ? (Open.Studied ? "Kill " : "Follow, then kill ") : "Deliver to ") + NameOf(Open.Target))
			+ " for " + NameOf(Open.Giver) + ", " + std::to_string(std::max(0, Open.Due - Clock)) + " hours left");
	}
	Note("Jobs", Jobs);
	std::string Law = LawText(*Human);
	Note("The law", Law.empty() ? Law : Law.substr(1));

	Note("The unrest", UnrestText(PlayerId));

	std::string Wanted;
	for (const WantCard& Next : WantsOf(PlayerId)) { Join(Wanted, (Next.bDream ? "Dream: " : "") + Next.Text + (Next.Done > 0.f ? " (" + std::to_string(static_cast<int>(100.f * Next.Done)) + "%)" : "")); }
	Note("What you want", Wanted);

	static const char* const Homes[] = {"No place to live", "Living with your parents", "Living at the motel", "Living in an apartment", "Living in your own house"};
	std::string Living = Homes[Human->Lives];
	if (Human->Lives == static_cast<int>(Home::Parents) && Human->Strikes > 0) { Living += ", and they found your drugs once"; }
	if (Human->Lives == static_cast<int>(Home::Apartment) || Human->Lives == static_cast<int>(Home::House)) { Living += ", " + std::to_string(ComfortOf(PlayerId)) + " out of 100 cozy, " + std::to_string(Human->Groceries) + " meals in the kitchen"; }
	if (Human->RentLate > 0) { Join(Living, "The rent is " + std::to_string(Human->RentLate) + (Human->RentLate == 1 ? " day late" : " days late")); }
	if (Human->Bills > 0) { Join(Living, "Bills: " + Dollar(Human->Bills) + (Human->PowerOff ? ", and the power is off" : ", due in " + std::to_string(std::max(0, Human->BillsDue - Clock)) + " hours")); }
	Note("Home", Living);
	if (Human->Employer >= 0)
	{
		const Workplace& At = Workplaces()[static_cast<size_t>(Human->Employer)];
		Note("Work", Capital(At.Title) + " at " + At.Name + ", " + Dollar(Wage(PlayerId)) + " an hour, " + std::to_string(At.Opens) + ":00 to " + std::to_string(At.Closes) + ":00"
			+ (Human->OnShift ? " (on shift)" : "") + "\nNext: " + FactsOf(At.Steps[Human->Step]).Title + ", step " + std::to_string(Human->Step + 1) + " of 3. Whole jobs this week: " + std::to_string(Human->WeekBatches)
			+ "\nThe boss is " + (Human->Standing >= 80 ? "impressed" : Human->Standing >= 45 ? "satisfied" : Human->Standing >= 20 ? "losing patience" : "about to fire you"));
	}
	std::string School;
	if (Human->Studying)
	{
		const CourseFacts& Facts = FactsOf(static_cast<Course>(Human->Studying));
		School = Capital(Facts.Name) + ", term " + std::to_string(Human->TermsDone + 1) + " of " + std::to_string(Facts.Terms) + ", " + (Human->ClassesDone >= Facts.Classes ? "exam next" : std::to_string(Facts.Classes - Human->ClassesDone) + " classes before the exam");
	}
	for (int Index = 1; Index < static_cast<int>(Course::Count); ++Index) { if (HasDegree(*Human, static_cast<Course>(Index))) { Join(School, "Finished " + std::string(FactsOf(static_cast<Course>(Index)).Name)); } }
	if (Human->Loan > 0) { Join(School, "Student loan: " + Dollar(Human->Loan)); }
	Note("College", School);

	std::string Land;
	for (const Farm& Of : Human->Farms)
	{
		const FarmFacts& Facts = FactsOf(static_cast<FarmKind>(Of.Kind));
		Join(Land, Capital(Facts.Name) + ": " + std::to_string(Of.Stock) + " " + Facts.Many + (Of.Stock == 0 ? "" : Of.Kind == static_cast<int>(FarmKind::Beef) ? ", " + std::to_string(Of.Weight) + " pounds each" : Of.Kind == static_cast<int>(FarmKind::Potatoes) ? ", " + std::to_string(Of.Weight) + "% grown" : "")
			+ ", care " + std::to_string(Of.Care) + "%");
	}
	for (const Estate& Of : Human->Estates)
	{
		std::string Text = Of.Stage < 0 ? "An empty lot" : Of.Stage < BuildStages ? "A house going up, job " + std::to_string(Of.Stage + 1) + " of " + std::to_string(BuildStages) + (Clock < Of.Ready ? ", ready in " + std::to_string(Of.Ready - Clock) + " hours" : "") : "A house worth about " + Dollar(WorthOf(Of));
		if (Of.Owed > 0) { Text += ", " + Dollar(Of.Owed) + " owed to the bank"; }
		if (Of.Rented) { Text += ", rented out"; }
		if (Of.Asking > 0) { Text += ", for sale at " + Dollar(Of.Asking); }
		if (Of.Offer > 0) { Text += ", with an offer of " + Dollar(Of.Offer); }
		Join(Land, Text);
	}
	Note("Land and houses", Land);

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

	std::string Hurt;
	for (const InjuryCard& Next : InjuriesOf(PlayerId)) { if (!Next.Text.empty()) { Join(Hurt, Next.Name + ": " + Next.Text); } }
	if (Human->HospitalBill > 0) { Join(Hurt, "You owe the hospital " + Dollar(Human->HospitalBill) + ", $20 a day"); }
	Note("Injuries", Hurt);

	std::string Crew, Held, Known, Pockets, Dues;
	for (const auto& Next : Human->Rackets) { Join(Dues, NameOf(Next.first) + ": " + Dollar(Next.second.Dues) + (Clock >= Next.second.Next ? ", due now" : " in " + std::to_string(Next.second.Next - Clock) + " hours")); }
	Note("Pays you to be left alone", Dues);
	for (const Npc& Person : People)
	{
		if (Person.HeldBy == PlayerId) { Join(Held, Person.Name); }
		if (Person.Alive && Person.CrewOf == PlayerId) { Crew += (Crew.empty() ? "" : ", ") + Person.Name; }
		if (Person.Alive && Person.Sells >= 0 && Human->Leads.count(Person.Id)) { Join(Known, Person.Name + " sells " + ToText(static_cast<Drug>(Person.Sells))); }
	}
	Note("Crew", Crew);
	Note("Holding", Held);
	if (LevelOf(*Human, Skill::Streetwise) >= 1) { Join(Known, std::string("Word is, buyers pay double for ") + Things()[static_cast<size_t>(WantedThing())].Name + " this week"); }
	Note("Hookups", Known);
	static const char* const Units[] = {" oz of weed", " g of cocaine", " pills"};
	for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { if (Human->Goods[Index] > 0) { Pockets += (Pockets.empty() ? "" : ", ") + std::to_string(Human->Goods[Index]) + Units[Index]; } }
	int Bags = 0;
	for (int Count : Human->Bagged) { Bags += Count; }
	const auto Carry = [&Pockets](int Count, const char* One, const char* Many) { if (Count > 0) { Pockets += (Pockets.empty() ? "" : ", ") + std::to_string(Count) + (Count == 1 ? One : Many); } };
	Carry(Bags, " bag ready to sell", " bags ready to sell");
	Carry(Human->SmallBags, " empty bag", " empty bags");
	Carry(Human->Logs, " log", " logs");
	Carry(Human->Boards, " board", " boards");
	Carry(Human->Earth, " load of dirt", " loads of dirt");
	Note("On you", Pockets);
	Note("In your bag", BagText(PlayerId));
	return Out;
}
}
