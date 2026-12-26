#include "TownSim.h"
#include "TownDice.h"
#include "TownPool.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace Town
{
namespace
{
constexpr size_t MaxMemories = 60;
constexpr float RetellCertainty = 0.8f;
constexpr float NameLostBelow = 0.45f;

const char* const PlaceNames[] = {"home", "motel", "city", "sales center", "county jail", "state prison", "another town"};
const char* const DeedNames[] = {"was kind to", "insulted", "threatened", "dealt drugs to", "extorted", "burglarized", "robbed", "hurt", "kidnapped", "killed"};
const char* const RoleNames[] = {"civilian", "store clerk", "cop", "gangster", "inmate", "guard", "federal soldier"};
const char* const NeedNames[] = {"money", "safety", "food", "company"};
const char* const ReactionNames[] = {"normal", "friendly", "refuses to deal", "flees", "fights", "tries to arrest"};
const char* const SkillNames[] = {"fighting", "sneaking", "charisma", "endurance", "work", "streetwise"};
const char* const DrugNames[] = {"weed", "cocaine", "pills"};
const char* const BaseNames[] = {"strength", "toughness", "quickness", "smarts", "looks"};

// How a deed feels to the person it was done to: trust, fear, respect.
const Opinion DeedImpact[] = {
	{12.f, -4.f, 4.f}, {-15.f, 0.f, -8.f}, {-25.f, 25.f, -5.f},
	{-8.f, 4.f, -4.f}, {-30.f, 35.f, -8.f}, {-40.f, 25.f, -12.f}, {-45.f, 35.f, -10.f}, {-60.f, 45.f, -15.f}, {-75.f, 60.f, -20.f}, {-90.f, 70.f, -20.f}};

float Clamp(float Value, float Low, float High) { return std::max(Low, std::min(High, Value)); }

std::string Clean(std::string Text)
{
	for (char& Letter : Text)
	{
		if (Letter == '\t' || Letter == '\n' || Letter == '\r') { Letter = ' '; }
	}
	return Text;
}

std::string Num(float Value)
{
	char Buffer[32];
	std::snprintf(Buffer, sizeof(Buffer), "%.4f", Value);
	return Buffer;
}
std::string Num(int Value) { return std::to_string(Value); }

std::vector<std::string> Split(const std::string& Text, char Mark)
{
	std::vector<std::string> Parts(1);
	for (char Letter : Text)
	{
		if (Letter == Mark) { Parts.emplace_back(); }
		else { Parts.back() += Letter; }
	}
	return Parts;
}
int Int(const std::string& Text) { return std::atoi(Text.c_str()); }
float Real(const std::string& Text) { return static_cast<float>(std::atof(Text.c_str())); }
bool InRange(int Value, int Count) { return Value >= 0 && Value < Count; }

// Every plain number a player has, in save order. Saving and loading both use this list, so they can't drift apart.
std::vector<int*> PlayerNumbers(Player& P)
{
	std::vector<int*> Out = {&P.Carried, &P.Stashed, &P.JailHours, &P.Points, &P.Ready, &P.Woman, &P.Employer, &P.OnShift, &P.LastWorked,
		&P.Stage, &P.NextCourt, &P.Bail, &P.OutOnBail, &P.BailPaid, &P.Lawyer, &P.Mistrials, &P.HeldHours, &P.OfferMonths, &P.OfferCrime,
		&P.Warrant, &P.MissedCourt, &P.Convictions, &P.Felonies, &P.InPrison, &P.SupervisionWaiting, &P.SupervisedUntil, &P.Revoked, &P.LastFamilyTime,
		&P.Hunger, &P.Tired, &P.Lonely, &P.Lives, &P.RentLate, &P.Asleep, &P.Rescued, &P.Skipping, &P.LastDetail, &P.LastWorkOut, &P.Visitor,
		&P.Inside, &P.Invited, &P.BreakIn, &P.AlarmHour, &P.Taken, &P.Panel, &P.Dry, &P.LastTask,
		&P.Rank, &P.Standing, &P.Step, &P.StepSum, &P.WeekBatches, &P.JobBatches,
		&P.Bored, &P.Grime, &P.Stress, &P.Cold, &P.SickUntil, &P.Coat, &P.Outfit, &P.WarmUntil, &P.Sheltered, &P.WantDay, &P.Dropped, &P.EarnedToday, &P.LastMood,
		&P.HomeHouse, &P.Furniture, &P.Groceries, &P.Bills, &P.BillsDue, &P.PowerOff, &P.Strikes, &P.LastFun,
		&P.Degrees, &P.Studying, &P.TermsDone, &P.ClassesDone, &P.Grades, &P.LastClass, &P.Loan, &P.Logs, &P.Boards, &P.Earth, &P.SmallBags,
		&P.HospitalBill, &P.InHospital, &P.LastTherapy};
	for (int& Value : P.Traits) { Out.push_back(&Value); }
	for (int& Value : P.Practice) { Out.push_back(&Value); }
	for (int& Value : P.Goods) { Out.push_back(&Value); }
	for (int& Value : P.Hidden) { Out.push_back(&Value); }
	for (int& Value : P.Bagged) { Out.push_back(&Value); }
	for (int& Value : P.BagsHidden) { Out.push_back(&Value); }
	for (int& Value : P.BagGrade) { Out.push_back(&Value); }
	for (int& Value : P.HiddenGrade) { Out.push_back(&Value); }
	for (int& Value : P.Feats) { Out.push_back(&Value); }
	for (Want& Next : P.Wants) { for (int* Value : {&Next.Kind, &Next.Count, &Next.Goal, &Next.Until}) { Out.push_back(Value); } }
	return Out;
}
// The same for what the pool gave a townsperson.
std::vector<int*> FolkNumbers(Npc& N)
{
	return {&N.Trade, &N.Aim, &N.Looks.Height, &N.Looks.Muscle, &N.Looks.Fat, &N.Looks.Skin, &N.Looks.Hair, &N.Looks.Cut, &N.Looks.Shirt, &N.Looks.Mark,
		&N.Wants.Kind, &N.Wants.What, &N.Wants.Pay, &N.Wants.Until, &N.OwesTo, &N.Owes, &N.OwesDue};
}
std::vector<int*> FarmNumbers(Farm& Of) { return {&Of.Kind, &Of.Stock, &Of.Weight, &Of.Care, &Of.Days, &Of.Fed, &Of.Milked, &Of.Cleaned, &Of.Late}; }
std::vector<int*> EstateNumbers(Estate& Of) { return {&Of.House, &Of.Paid, &Of.Owed, &Of.Late, &Of.Fixed, &Of.Quality, &Of.Asking, &Of.Offer, &Of.Rented, &Of.Stage, &Of.Ready, &Of.Payment}; }
std::vector<int*> CauseNumbers(Cause& Of) { return {&Of.Side, &Of.LastSide, &Of.Files, &Of.LastFile, &Of.LastMarch, &Of.LastAct, &Of.LastTruce, &Of.Marked, &Of.Stood, &Of.LastStood}; }
std::vector<int*> UnrestNumbers(Unrest& Of)
{
	std::vector<int*> Out = {&Of.Stage, &Of.Since, &Of.Anger, &Of.Leaked, &Of.Strength, &Of.NextPush, &Of.PushAt, &Of.Defense, &Of.Taken, &Of.Held, &Of.Told};
	for (int& Value : Of.Works) { Out.push_back(&Value); }
	return Out;
}
std::string PackAll(const char* Kind, const std::vector<int*>& Numbers) { std::string Out = Kind; for (const int* Value : Numbers) { Out += "\t" + Num(*Value); } return Out + "\n"; }

std::string PackGig(const Gig& J)
{
	return Num(J.Studied) + "\t" + Num(J.Id) + "\t" + Num(static_cast<int>(J.Kind)) + "\t" + Num(static_cast<int>(J.State)) + "\t" + Num(J.Giver) + "\t" + Num(J.Target)
		+ "\t" + Num(J.Taker) + "\t" + Num(J.Pay) + "\t" + Num(J.Due) + "\t" + Clean(J.Text);
}
bool UnpackGig(const std::vector<std::string>& F, Gig& J)
{
	if (F.size() != 11 || !InRange(Int(F[3]), static_cast<int>(GigKind::Count)) || !InRange(Int(F[4]), static_cast<int>(GigState::Count))) { return false; }
	J.Studied = Int(F[1]); J.Id = Int(F[2]); J.Kind = static_cast<GigKind>(Int(F[3])); J.State = static_cast<GigState>(Int(F[4])); J.Giver = Int(F[5]); J.Target = Int(F[6]);
	J.Taker = Int(F[7]); J.Pay = Int(F[8]); J.Due = Int(F[9]); J.Text = F[10];
	return true;
}
}

const char* ToText(Place Value) { return PlaceNames[static_cast<int>(Value)]; }
const char* ToText(Deed Value) { return DeedNames[static_cast<int>(Value)]; }
const char* ToText(Role Value) { return RoleNames[static_cast<int>(Value)]; }
const char* ToText(Need Value) { return NeedNames[static_cast<int>(Value)]; }
const char* ToText(Reaction Value) { return ReactionNames[static_cast<int>(Value)]; }
const char* ToText(Skill Value) { return SkillNames[static_cast<int>(Value)]; }
const char* ToText(Drug Value) { return DrugNames[static_cast<int>(Value)]; }
const char* ToText(Base Value) { return BaseNames[static_cast<int>(Value)]; }

Sim::Sim(unsigned Seed) : RandomState(Seed * 2654435761ULL + 1ULL) {}

float Sim::Roll()
{
	RandomState = RandomState * 6364136223846793005ULL + 1442695040888963407ULL;
	return static_cast<float>((RandomState >> 40) & 0xFFFFFF) / 16777216.f;
}

PersonId Sim::AddNpc(const Npc& Template)
{
	People.push_back(Template);
	People.back().Id = NextId++;
	return People.back().Id;
}

PersonId Sim::AddPlayer(const std::string& Name)
{
	Player Fresh;
	Fresh.Id = NextId++;
	Fresh.Name = Name;
	Humans.push_back(Fresh);
	return Fresh.Id;
}

void Sim::SetTie(PersonId A, PersonId B, const std::string& AIsBs, const std::string& BIsAs)
{
	Npc* First = FindNpc(A);
	Npc* Second = FindNpc(B);
	if (!First || !Second) { return; }
	First->Ties[B] = BIsAs;
	Second->Ties[A] = AIsBs;
	First->Opinions[B].Trust = 60.f;
	Second->Opinions[A].Trust = 60.f;
}

const Npc* Sim::FindNpc(PersonId Id) const
{
	for (const Npc& Person : People) { if (Person.Id == Id) { return &Person; } }
	return nullptr;
}
Npc* Sim::FindNpc(PersonId Id) { return const_cast<Npc*>(static_cast<const Sim*>(this)->FindNpc(Id)); }

const Player* Sim::FindPlayer(PersonId Id) const
{
	for (const Player& Person : Humans) { if (Person.Id == Id) { return &Person; } }
	return nullptr;
}
Player* Sim::FindPlayer(PersonId Id) { return const_cast<Player*>(static_cast<const Sim*>(this)->FindPlayer(Id)); }

std::string Sim::NameOf(PersonId Id) const
{
	if (const Npc* Person = FindNpc(Id)) { return Person->Name; }
	if (const Player* Person = FindPlayer(Id)) { return Person->Name; }
	return "someone";
}

int Sim::Commit(Deed What, PersonId Actor, PersonId Target, Place Where, const std::vector<PersonId>& Witnesses, bool bPetty)
{
	TruthEvent Fact;
	Fact.Id = static_cast<int>(Log.size()) + 1;
	Fact.What = What;
	Fact.Actor = Actor;
	Fact.Target = Target;
	Fact.Where = Where;
	Fact.Hour = Clock;

	Memory Seen;
	Seen.EventId = Fact.Id;
	Seen.What = What;
	Seen.Actor = Actor;
	Seen.Target = Target;
	Seen.Where = Where;
	Seen.Hour = Clock;

	Npc* Victim = FindNpc(Target);
	if (Victim && Victim->Alive)
	{
		if (What == Deed::Kill) { Victim->Alive = false; }
		else
		{
			Seen.How = Source::DoneToMe;
			Learn(*Victim, Seen);
		}
	}
	Seen.How = Source::Saw;
	for (PersonId Id : Witnesses)
	{
		Npc* Witness = FindNpc(Id);
		if (!Witness || !Witness->Alive || Id == Actor || Id == Target || IsOut(Id)) { continue; }
		const size_t Before = Witness->Memories.size();
		Learn(*Witness, Seen);
		if (Witness->Memories.size() != Before || Before == MaxMemories) { ++Fact.Witnesses; }
	}
	Log.push_back(Fact);
	if (Player* Doer = FindPlayer(Actor))
	{
		static const int Nerves[] = {0, 1, 2, 2, 5, 5, 5, 6, 10, 16}; // what it costs you, for each Deed
		if (What >= Deed::Insult) { Strain(*Doer, bPetty ? 2 : Nerves[static_cast<int>(What)]); }
	}
	if (bPetty) { return Fact.Id; }

	switch (What)
	{
	case Deed::Kindness: Practise(Actor, Skill::Charisma, 8); break;
	case Deed::Threat: Practise(Actor, Skill::Streetwise, 4); break;
	case Deed::Robbery: Practise(Actor, Skill::Sneaking, Fact.Witnesses == 0 && Target == Nobody ? 25 : 8); break;
	case Deed::Dealing: Practise(Actor, Skill::Streetwise, 10); break;
	case Deed::Burglary: Practise(Actor, Skill::Sneaking, Fact.Witnesses == 0 && Target == Nobody ? 25 : 8); break;
	case Deed::Kidnap: Practise(Actor, Skill::Streetwise, 15); break;
	case Deed::Hurt: Practise(Actor, Skill::Fighting, 10); break;
	default: break;
	}
	CheckGigs(What, Actor, Target);
	return Fact.Id;
}

void Sim::Learn(Npc& Who, const Memory& What)
{
	for (const Memory& Known : Who.Memories) { if (Known.EventId == What.EventId) { return; } }
	if (Who.Memories.size() >= MaxMemories)
	{
		// Forget the mildest, oldest thing first.
		auto Weakest = std::min_element(Who.Memories.begin(), Who.Memories.end(), [](const Memory& A, const Memory& B)
		{
			if (A.What != B.What) { return A.What < B.What; }
			return A.Hour < B.Hour;
		});
		Who.Memories.erase(Weakest);
	}
	Who.Memories.push_back(What);
	Feel(Who, What);
}

void Sim::Feel(Npc& Who, const Memory& What)
{
	if (What.Actor == Nobody || What.Actor == Who.Id) { return; }
	const Opinion& Impact = DeedImpact[static_cast<int>(What.What)];
	float Weight = 1.f;
	if (What.How != Source::DoneToMe)
	{
		Weight = 0.45f;
		const auto Tie = Who.Ties.find(What.Target);
		const auto Liked = Who.Opinions.find(What.Target);
		if (Tie != Who.Ties.end()) { Weight = 0.7f + 0.5f * Who.Personality.Loyalty; }
		else if (Liked != Who.Opinions.end() && Liked->second.Trust < -40.f) { Weight = 0.1f; } // had it coming
		Weight *= What.Certainty;
		if (Who.CrewOf == What.Actor) { Weight *= 0.4f; } // crew knew what they signed up for
	}
	Opinion& View = Who.Opinions[What.Actor];
	const float Skittish = (1.4f - 0.9f * Who.Personality.Bravery) * LeanOf(Who, Bent::Scares);
	const float Touchy = (What.What == Deed::Insult ? 0.6f + 1.2f * Who.Personality.Temper : 1.f) * (What.What == Deed::Insult || What.What == Deed::Threat ? LeanOf(Who, Bent::Insulted) : 1.f);
	const float Charming = What.What == Deed::Kindness ? 1.f + 0.05f * static_cast<float>(SkillLevel(What.Actor, Skill::Charisma)) : 1.f;
	const float Warmth = What.What == Deed::Kindness ? LeanOf(Who, Bent::Warms) : 1.f;
	const float Scary = What.What >= Deed::Threat && Has(What.Actor, Perk::Menacing) ? 1.3f : 1.f;
	View.Trust = Clamp(View.Trust + Impact.Trust * Weight * Touchy * Charming * Warmth, -100.f, 100.f);
	View.Fear = Clamp(View.Fear + Impact.Fear * Weight * (Impact.Fear > 0.f ? Skittish * Scary : 1.f), -100.f, 100.f);
	View.Respect = Clamp(View.Respect + Impact.Respect * Weight, -100.f, 100.f);
	if (What.What >= Deed::Threat)
	{
		float& Safety = Who.Needs[static_cast<int>(Need::Safety)];
		Safety = Clamp(Safety + 0.4f * Weight, 0.f, 1.f);
	}
}

bool Sim::Gossip(PersonId Teller, PersonId Listener)
{
	const Npc* From = FindNpc(Teller);
	Npc* To = FindNpc(Listener);
	if (!From || !To || Teller == Listener || !From->Alive || !To->Alive || From->Where != To->Where || IsOut(Teller) || IsOut(Listener)) { return false; }

	const Memory* Best = nullptr;
	for (const Memory& Story : From->Memories)
	{
		const bool Known = std::any_of(To->Memories.begin(), To->Memories.end(),
			[&Story](const Memory& Theirs) { return Theirs.EventId == Story.EventId; });
		if (Known || Story.Actor == Listener) { continue; }
		if (Story.Actor != Nobody && Story.Actor == From->CrewOf) { continue; } // crew do not talk about the boss
		if (Story.What == Deed::Extortion && Story.How == Source::DoneToMe && OpinionOf(Teller, Story.Actor).Fear >= 15.f) { continue; } // too scared to say who
		if (Story.Certainty * RetellCertainty < 0.2f) { continue; } // too worn out to repeat
		if (!Best || Story.What > Best->What || (Story.What == Best->What && Story.Hour > Best->Hour)) { Best = &Story; }
	}
	if (!Best) { return false; }

	Memory Told = *Best;
	Told.How = Source::Heard;
	Told.ToldBy = Teller;
	Told.Certainty *= RetellCertainty;
	if (Told.Certainty < NameLostBelow && Roll() < 0.5f) { Told.Actor = Nobody; }
	Learn(*To, Told);
	return true;
}

Opinion Sim::OpinionOf(PersonId NpcId, PersonId About) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person) { return Opinion(); }
	const auto Found = Person->Opinions.find(About);
	return Found == Person->Opinions.end() ? Opinion() : Found->second;
}

bool Sim::IsHotLead(const Memory& Known, PersonId About) const
{
	// Cops need a fresh, solid lead, not a third-hand story.
	if (Known.Actor != About || Known.What < Deed::Dealing || Known.Certainty < 0.6f) { return false; }
	if (Known.What < Deed::Kidnap && Clock - Known.Hour >= 48) { return false; } // the worst crimes never go cold
	const Player* Human = FindPlayer(About);
	return !Human || !Human->Settled.count(Known.EventId); // nobody is chased twice for the same crime
}

Reaction Sim::ReactTo(PersonId NpcId, PersonId About) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person || !Person->Alive) { return Reaction::Normal; }
	if (IsLaw(*Person))
	{
		const Player* Human = FindPlayer(About);
		if (Human && Person->Job == Role::Soldier && Clock < Human->Part.Marked) { return Reaction::Arrest; }
		if (Human && Human->Warrant) { return Reaction::Arrest; }
		for (const Memory& Known : Person->Memories)
		{
			if (IsHotLead(Known, About)) { return Reaction::Arrest; }
		}
	}
	const Opinion View = OpinionOf(NpcId, About);
	if (View.Trust <= -50.f && Person->Personality.Bravery > 0.6f && Person->Personality.Temper > 0.5f) { return HealthOf(NpcId) > 40 ? Reaction::Fight : Reaction::Flee; } // nobody keeps swinging when they're that badly hurt
	const Player* Collector = FindPlayer(About);
	if (Collector && Collector->Rackets.count(NpcId)) { return Reaction::Refuse; } // running wouldn't help
	if (View.Fear >= 30.f) { return Reaction::Flee; }
	if (View.Trust <= -20.f) { return Reaction::Refuse; }
	if (View.Trust >= 25.f) { return Reaction::Friendly; }
	return Reaction::Normal;
}

bool Sim::Travel(PersonId NpcId, Place To)
{
	Npc* Person = FindNpc(NpcId);
	if (!Person || !Person->Alive || Person->Where == To) { return false; }
	Person->Where = To;
	return true;
}

void Sim::AdvanceHour()
{
	++Clock;
	const int HourOfDay = Clock % 24;
	for (Npc& Person : People)
	{
		if (!IsAround(Person) || Person.HeldBy != Nobody || Person.Flesh.OutUntil > 0) { continue; } // UpdatePatients says when they come to
		float* Needs = Person.Needs;
		const int MoneyNeed = static_cast<int>(Need::Money), SafetyNeed = static_cast<int>(Need::Safety);
		const int FoodNeed = static_cast<int>(Need::Food), CompanyNeed = static_cast<int>(Need::Company);
		Needs[MoneyNeed] = Clamp(Needs[MoneyNeed] + 0.02f * LeanOf(Person, Bent::Spends), 0.f, 1.f);
		Needs[FoodNeed] = Clamp(Needs[FoodNeed] + 0.08f * LeanOf(Person, Bent::Hungry), 0.f, 1.f);
		Needs[CompanyNeed] = Clamp(Needs[CompanyNeed] + 0.04f * LeanOf(Person, Bent::Lonely), 0.f, 1.f);
		Needs[SafetyNeed] = Clamp(Needs[SafetyNeed] - 0.03f, 0.f, 1.f);

		const int Worst = static_cast<int>(std::max_element(Needs, Needs + static_cast<int>(Need::Count)) - Needs);
		if (Needs[Worst] < 0.5f)
		{
			// Life is fine: chase the dream. Bigger ones take longer, and some people never sit still.
			const float Size = Person.Aim >= 0 ? static_cast<float>(Aims()[static_cast<size_t>(Person.Aim)].Size) : 1.f;
			Person.GoalProgress = Clamp(Person.GoalProgress + 0.01f * LeanOf(Person, Bent::Strives) / Size, 0.f, 1.f);
		}
		else if (Worst == FoodNeed) { Needs[FoodNeed] = 0.f; Needs[MoneyNeed] = Clamp(Needs[MoneyNeed] + 0.05f, 0.f, 1.f); }
		else if (Worst == MoneyNeed) { Needs[MoneyNeed] -= 0.2f; }
		else if (Worst == CompanyNeed)
		{
			// Lonely off-duty people head to the motel bar in the evening. That is how news leaves the city.
			// Most of the ones with a home have somebody to talk to there.
			const bool bGoesOut = Person.House < 0 || static_cast<float>(Luck::Scramble(Person.Id, Clock / 24, 77u) % 100u) < 15.f * LeanOf(Person, Bent::Roams);
			if (bGoesOut && !IsLaw(Person) && Person.Where == Place::City && HourOfDay >= 18) { Person.Where = Place::Motel; }
			Needs[CompanyNeed] -= 0.4f;
		}
		else if (!IsLaw(Person) && Person.Where == Place::City && Needs[SafetyNeed] > 0.7f && Roll() < 0.3f)
		{
			Person.Where = Place::Motel; // laying low
		}
		if (HourOfDay == 7 && Person.Where == Place::Motel && Needs[SafetyNeed] < 0.6f) { Person.Where = Place::City; }
	}

	// A few chats per map each hour, so news spreads over days rather than instantly.
	for (int Map = 0; Map < static_cast<int>(Place::Away); ++Map)
	{
		std::vector<PersonId> Here;
		for (const Npc& Person : People) { if (Person.Alive && static_cast<int>(Person.Where) == Map) { Here.push_back(Person.Id); } }
		if (Here.size() < 2) { continue; }
		const int Count = static_cast<int>(Here.size());
		for (int Chat = 0; Chat < 1 + Count / 5; ++Chat)
		{
			const int A = std::min(Count - 1, static_cast<int>(Roll() * Count));
			const int B = std::min(Count - 1, static_cast<int>(Roll() * Count));
			// Some people never tell. Others can't stop.
			const float Talkative = LeanOf(*FindNpc(Here[static_cast<size_t>(A)]), Bent::Gossips);
			if (Talkative <= 0.f) { continue; }
			Gossip(Here[A], Here[B]);
			if (Talkative > 1.f) { for (int More = 1; More < static_cast<int>(Talkative + 0.5f); ++More) { Gossip(Here[A], Here[static_cast<size_t>((B + More) % Count)]); } }
		}
	}
	UpdateLoot();
	UpdatePatients();
	UpdateReports(); // before the players, so a call brings the police this hour
	for (Player& Human : Humans)
	{
		UpdateHouse(Human);
		UpdateNeeds(Human);
		UpdateCourt(Human);
		UpdateWork(Human);
		UpdateFamily(Human);
		UpdateInside(Human);
		UpdateSchool(Human);
		UpdateFarms(Human);
		UpdateRackets(Human);
		UpdateEstates(Human);
		UpdateCurfew(Human);
		UpdateBody(Human);
		UpdateMood(Human); // last, so it sees everything that happened this hour
	}
	UpdateLand();
	UpdateSupplies();
	UpdateGigs();
	UpdateCrew();
	UpdateHostages();
	UpdatePeople();
	UpdateUnrest();
	Investigate();
}

bool Sim::Direct(WorldEvent& Out)
{
	// A dream come true changes that person, whatever else is going on.
	for (size_t Index = 0; Index < People.size(); ++Index)
	{
		if (!IsAround(People[Index]) || People[Index].Aim < 0 || People[Index].GoalProgress < 1.f) { continue; }
		const PersonId Id = People[Index].Id;
		// News about people nobody has talked to rarely makes it around town.
		const bool bKnown = People[Index].House < 0 || std::any_of(Humans.begin(), Humans.end(), [&](const Player& Human) { return HasMet(Human.Id, Id); });
		std::string Text;
		if (!GoalComesTrue(Id, Text) || !(bKnown || Luck::Scramble(Id, Clock, 78u) % 6u == 0)) { continue; }
		Out = WorldEvent();
		Out.What = WorldEvent::Kind::GoalReached;
		Out.Who = Id;
		Out.Where = FindNpc(Id)->Where;
		Out.Text = Text;
		return true;
	}
	for (Npc& Person : People)
	{
		if (!Person.Alive || Person.Aim >= 0 || Person.GoalDone || Person.GoalNews.empty() || Person.GoalProgress < 1.f) { continue; }
		Person.GoalDone = true;
		Person.GoalProgress = 0.f;
		Person.Goal = Person.NextGoal;
		Person.Job = Person.NextJob;
		Out = WorldEvent();
		Out.What = WorldEvent::Kind::GoalReached;
		Out.Who = Person.Id;
		Out.Where = Person.Where;
		Out.Text = Person.GoalNews;
		return true;
	}
	int Unsolved = 0;
	for (const TruthEvent& Fact : Log)
	{
		if (Fact.What == Deed::Kill && Fact.Witnesses == 0 && FindPlayer(Fact.Actor) && !FindPlayer(Fact.Actor)->Settled.count(Fact.Id)) { ++Unsolved; }
	}
	if (Unsolved >= 3 && Unsolved > LastScare)
	{
		LastScare = Unsolved;
		Out = WorldEvent();
		Out.What = WorldEvent::Kind::KillerScare;
		Out.Text = "The paper says one person is behind " + std::to_string(Unsolved) + " killings. Doors are locked early tonight.";
		for (Npc& Person : People) { if (Person.Alive) { Person.Needs[static_cast<int>(Need::Safety)] = std::max(0.6f, Person.Needs[static_cast<int>(Need::Safety)]); } }
		return true;
	}

	if (Clock - LastDirectedHour < 6) { return false; }

	// Revenge: someone close to a victim, who really knows who did it, and has the nerve.
	for (const TruthEvent& Fact : Log)
	{
		if (Fact.Id <= LastDirectedEvent || Fact.What < Deed::Hurt) { continue; }
		for (const Npc& Person : People)
		{
			if (!IsAround(Person) || !Person.Ties.count(Fact.Target) || Person.Id == Fact.Actor || (Person.Personality.Bravery < 0.5f && !HasQuirk(Person, Quirk::HoldsGrudges))) { continue; }
			for (const Memory& Known : Person.Memories)
			{
				if (Known.EventId != Fact.Id || Known.Actor == Nobody) { continue; }
				LastDirectedEvent = Fact.Id;
				LastDirectedHour = Clock;
				Out.What = WorldEvent::Kind::Revenge;
				Out.Who = Person.Id;
				Out.Against = Known.Actor;
				Out.Where = Person.Where;
				Out.Text = Person.Name + " wants payback for what happened to " + NameOf(Fact.Target) + ".";
				return true;
			}
		}
	}

	int Heat = 0;
	for (const TruthEvent& Fact : Log)
	{
		if (Fact.What >= Deed::Burglary && Fact.Where == Place::City && Clock - Fact.Hour <= 24) { Heat += Fact.What == Deed::Kill ? 3 : 1; }
	}
	if (Heat >= 3)
	{
		LastDirectedHour = Clock;
		Out = WorldEvent();
		Out.What = WorldEvent::Kind::Crackdown;
		Out.Where = Place::City;
		Out.Text = "Extra cops are on the streets.";
		return true;
	}
	if (Heat == 0 && Clock - LastDirectedHour >= 72)
	{
		for (const Npc& Person : People)
		{
			if (!IsAround(Person) || Person.Job != Role::Gangster) { continue; }
			LastDirectedHour = Clock;
			Out = WorldEvent();
			Out.What = WorldEvent::Kind::JobOffer;
			Out.Who = Person.Id;
			Out.Where = Person.Where;
			Out.Text = Person.Name + " has a job for someone who can keep quiet.";
			return true;
		}
	}
	return false;
}

int Sim::PickUpLoot(PersonId PlayerId, int Value)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human || Value <= 0) { return 0; }
	int Helpers = 0;
	for (const Npc& Person : People) { if (Person.Alive && Person.CrewOf == PlayerId && Person.Where == Place::City) { ++Helpers; } }
	const int Amount = Value + Value * Helpers / 5;
	Human->Carried += Amount;
	return Amount;
}
int Sim::Extract(PersonId PlayerId)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human) { return 0; }
	const int Amount = Human->Carried;
	Human->Stashed += Amount;
	Human->Carried = 0;
	return Amount;
}
int Sim::EmptyPockets(Player& Who)
{
	const int Amount = Who.Carried;
	Who.Carried = 0;
	Who.Bag.clear();
	Who.Game.Active = false;
	return Amount;
}
int Sim::LoseCarried(PersonId PlayerId)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human) { return 0; }
	Felt(*Human, Moment::CloseCall);
	Scare(*Human, Dread::Violence);
	return EmptyPockets(*Human);
}

std::string Sim::Save() const
{
	std::string Out = "TOWN\t5\t" + Num(NextId) + "\t" + Num(Clock) + "\t" + Num(LastDirectedEvent) + "\t" + Num(LastDirectedHour) + "\t" + std::to_string(RandomState) + "\t" + Num(NextGigId) + "\t" + Num(LastScare) + "\n";
	for (Player P : Humans) // a copy, because PlayerNumbers hands out writable pointers
	{
		Out += "PLAYER\t" + Num(P.Id) + "\t" + Clean(P.Name);
		for (const int* Value : PlayerNumbers(P)) { Out += "\t" + Num(*Value); }
		Out += "\n";
		for (const auto& Known : P.Secrets) { Out += "SECRET\t" + Num(Known.first) + "\t" + Num(Known.second ? 1 : 0) + "\n"; }
		for (const Charge& C : P.Charges) { Out += "CHARGE\t" + Num(C.EventId) + "\t" + Num(static_cast<int>(C.What)) + "\n"; }
		if (IsHurt(P.Flesh)) { Out += PackAll("BODY", BodyNumbers(P.Flesh)); }
		if (Trouble.Stage) { Out += PackAll("CAUSE", CauseNumbers(P.Part)); }
		for (int Learned : P.Perks) { Out += "PERK\t" + Num(Learned) + "\n"; }
		for (const auto& Held : P.Bag) { Out += "BAG\t" + Num(Held.first) + "\t" + Num(Held.second.Count) + "\t" + Num(Held.second.Value) + "\n"; }
		for (const auto& Held : P.Locker) { Out += "LOCKER\t" + Num(Held.first) + "\t" + Num(Held.second.Count) + "\t" + Num(Held.second.Value) + "\n"; }
		for (const auto& Next : P.Moments) { Out += "MOMENT\t" + Num(Next.first) + "\t" + Num(Next.second) + "\n"; }
		for (const auto& Next : P.Dreads) { Out += "DREAD\t" + Num(Next.first) + "\t" + Num(Next.second) + "\n"; }
		for (Farm& Of : P.Farms) { Out += PackAll("FARM", FarmNumbers(Of)); }
		for (Estate& Of : P.Estates) { Out += PackAll("ESTATE", EstateNumbers(Of)); }
		for (const auto& Next : P.Rackets) { Out += "RACKET\t" + Num(Next.first) + "\t" + Num(Next.second.Dues) + "\t" + Num(Next.second.Next) + "\n"; }
		for (PersonId Id : P.Leads) { Out += "LEAD\t" + Num(Id) + "\n"; }
		for (const auto& Seen : P.Cased) { Out += "CASED\t" + Num(Seen.first) + "\t" + Num(Seen.second) + "\n"; }
		for (int Id : P.Settled) { Out += "SETTLED\t" + Num(Id) + "\n"; }
		for (const auto& Tie : P.Bonds)
		{
			const Bond& B = Tie.second;
			Out += "BOND\t" + Num(Tie.first) + "\t" + Num(B.Love) + "\t" + Num(B.Stage) + "\t" + Num(B.LastFlirt) + "\t" + Num(B.LastDate) + "\t" + Num(B.LastNight) + "\n";
		}
		for (const auto& Talk : P.LastTalks) { Out += "TALK\t" + Num(Talk.first) + "\t" + Num(Talk.second) + "\n"; }
		for (const auto& Known : P.Met)
		{
			Out += "MET\t" + Num(Known.first) + "\t" + Num(Known.second.Talks) + "\t" + Num(Known.second.LastHour) + "\n";
			for (const ToldFact& Fact : Known.second.Told) { Out += "TOLD\t" + Num(Known.first) + "\t" + Num(Fact.Hour) + "\t" + Clean(Fact.About) + "\t" + Clean(Fact.Text) + "\n"; }
		}
		for (const Expecting& E : P.Babies) { Out += "EXPECTING\t" + Num(E.With) + "\t" + Num(E.Due) + "\t" + Num(E.PlayerCarries ? 1 : 0) + "\n"; }
		for (const Child& C : P.Children) { Out += "CHILD\t" + Clean(C.Name) + "\t" + Num(C.OtherParent) + "\t" + Num(C.Born) + "\t" + Num(C.Care) + "\n"; }
	}
	for (const Npc& N : People)
	{
		Out += "NPC\t" + Num(N.Id) + "\t" + Clean(N.Name) + "\t" + Num(static_cast<int>(N.Job)) + "\t" + Num(static_cast<int>(N.Where)) + "\t" + Num(N.Alive ? 1 : 0)
			+ "\t" + Num(N.Personality.Bravery) + "\t" + Num(N.Personality.Temper) + "\t" + Num(N.Personality.Loyalty) + "\t" + Num(N.Personality.Honesty)
			+ "\t" + Clean(N.Likes) + "\t" + Clean(N.Dislikes) + "\t" + Clean(N.Goal) + "\t" + Num(N.GoalProgress);
		for (float Level : N.Needs) { Out += "\t" + Num(Level); }
		Out += "\n";
		Out += "STORY\t" + Clean(N.Backstory) + "\t" + Clean(N.Secret) + "\t" + Num(N.SecretWorth) + "\t" + Clean(N.Voice) + "\t" + Clean(N.GoalNews) + "\t" + Clean(N.NextGoal)
			+ "\t" + Num(static_cast<int>(N.NextJob)) + "\t" + Num(N.GoalDone ? 1 : 0) + "\t" + Num(N.CrewOf) + "\t" + Num(N.Age) + "\t" + Num(N.Woman ? 1 : 0) + "\n";
		Out += "STREET\t" + Num(N.House) + "\t" + Num(N.Sells) + "\t" + Num(N.Uses) + "\t" + Num(N.LastBought) + "\t" + Num(N.HeldBy) + "\t" + Num(N.HeldSince) + "\t" + Num(N.RansomDue) + "\t" + Num(N.AwakeUntil) + "\t" + Num(N.Reporting) + "\n";
		Npc Folk = N; // a copy, because FolkNumbers hands out writable pointers
		Out += PackAll("FOLK", FolkNumbers(Folk));
		for (int Has : N.Quirks) { Out += "QUIRK\t" + Num(Has) + "\n"; }
		for (int Has : N.Interests) { Out += "INTEREST\t" + Num(Has) + "\n"; }
		if (IsHurt(N.Flesh))
		{
			Body Hurt = N.Flesh; // a copy, because BodyNumbers hands out writable pointers
			Out += PackAll("PATIENT", BodyNumbers(Hurt)) + "HURTBY\t" + Num(N.HurtBy) + "\t" + Num(N.HurtHour) + "\t" + Num(N.DownSince) + "\n";
		}
		for (PersonId Id : N.Tips) { Out += "TIP\t" + Num(Id) + "\n"; }
		for (const auto& Line : N.Lines) { Out += "LINE\t" + Num(static_cast<int>(Line.first)) + "\t" + Clean(Line.second) + "\n"; }
		for (const Gig& J : N.Work) { Out += "WORK\t" + PackGig(J) + "\n"; }
		for (const auto& Tie : N.Ties) { Out += "TIE\t" + Num(Tie.first) + "\t" + Clean(Tie.second) + "\n"; }
		for (const auto& View : N.Opinions)
		{
			Out += "OPINION\t" + Num(View.first) + "\t" + Num(View.second.Trust) + "\t" + Num(View.second.Fear) + "\t" + Num(View.second.Respect) + "\n";
		}
		for (const Memory& M : N.Memories)
		{
			Out += "MEMORY\t" + Num(M.EventId) + "\t" + Num(static_cast<int>(M.What)) + "\t" + Num(M.Actor) + "\t" + Num(M.Target) + "\t" + Num(static_cast<int>(M.Where))
				+ "\t" + Num(M.Hour) + "\t" + Num(static_cast<int>(M.How)) + "\t" + Num(M.ToldBy) + "\t" + Num(M.Certainty) + "\n";
		}
	}
	for (const TruthEvent& T : Log)
	{
		Out += "TRUTH\t" + Num(T.Id) + "\t" + Num(static_cast<int>(T.What)) + "\t" + Num(T.Actor) + "\t" + Num(T.Target) + "\t" + Num(static_cast<int>(T.Where)) + "\t" + Num(T.Hour) + "\t" + Num(T.Witnesses) + "\n";
	}
	for (const auto& Hit : Burgled) { Out += "BURGLED\t" + Num(Hit.first) + "\t" + Num(Hit.second) + "\n"; }
	for (const auto& Hit : Searched) { Out += "SEARCHED\t" + Num(Hit.first.first) + "\t" + Num(Hit.first.second) + "\t" + Num(Hit.second) + "\n"; }
	for (const auto& Hit : Emptied) { Out += "EMPTIED\t" + Num(Hit.first) + "\t" + Num(Hit.second) + "\n"; }
	for (const Gig& J : OpenGigs) { Out += "JOB\t" + PackGig(J) + "\n"; }
	if (Trouble.Stage) { Unrest Now = Trouble; Out += PackAll("UNREST", UnrestNumbers(Now)); }
	for (const auto& Next : Sway) { Out += "SWAY\t" + Num(Next.first) + "\t" + Num(Next.second) + "\n"; }
	for (const auto& Next : Detained) { Out += "DETAINED\t" + Num(Next.first) + "\t" + Num(Next.second) + "\n"; }
	for (const auto& Next : Supply) { Out += "SUPPLY\t" + Num(Next.first) + "\t" + Num(Next.second) + "\n"; }
	for (const auto& Next : Trees) { Out += "TREE\t" + Num(Next.first) + "\t" + Num(Next.second) + "\n"; }
	for (const auto& Next : Ground) { Out += "GROUND\t" + Num(Next.first) + "\t" + Num(Next.second) + "\n"; }
	for (int House : MovedIn) { Out += "MOVEDIN\t" + Num(House) + "\n"; }
	for (const auto& Next : Gone) { Out += "GONE\t" + Num(Next.first) + "\t" + Num(Next.second) + "\n"; }
	for (const auto& Next : Turnover) { Out += "TURNOVER\t" + Num(Next.first) + "\t" + Num(Next.second) + "\n"; }
	for (const auto& Next : Buried)
	{
		Out += "BURIED\t" + Num(Next.first) + "\t" + Num(Next.second.Cash);
		for (int Held : Next.second.Goods) { Out += "\t" + Num(Held); }
		for (int Held : Next.second.Bagged) { Out += "\t" + Num(Held); }
		for (int Held : Next.second.Grade) { Out += "\t" + Num(Held); }
		Out += "\n";
		for (const auto& Held : Next.second.Things) { Out += "UNDER\t" + Num(Next.first) + "\t" + Num(Held.first) + "\t" + Num(Held.second.Count) + "\t" + Num(Held.second.Value) + "\n"; }
	}
	return Out + "END\n";
}

bool Sim::Load(const std::string& Text)
{
	Sim Fresh;
	bool Started = false, Finished = false;
	for (const std::string& Line : Split(Text, '\n'))
	{
		if (Line.empty()) { continue; }
		const std::vector<std::string> F = Split(Line, '\t');
		const std::string& Kind = F[0];
		if (Kind == "TOWN" && F.size() == 9 && F[1] == "5")
		{
			Started = true;
			Fresh.NextId = Int(F[2]); Fresh.Clock = Int(F[3]); Fresh.LastDirectedEvent = Int(F[4]); Fresh.LastDirectedHour = Int(F[5]);
			Fresh.RandomState = std::strtoull(F[6].c_str(), nullptr, 10);
			Fresh.NextGigId = Int(F[7]); Fresh.LastScare = Int(F[8]);
		}
		else if (!Started) { return false; }
		else if (Kind == "PLAYER")
		{
			Player P;
			const std::vector<int*> Numbers = PlayerNumbers(P);
			if (F.size() != 3 + Numbers.size()) { return false; }
			P.Id = Int(F[1]); P.Name = F[2];
			for (size_t Index = 0; Index < Numbers.size(); ++Index) { *Numbers[Index] = Int(F[3 + Index]); }
			if (!InRange(P.Stage, static_cast<int>(CourtStage::Count)) || !InRange(P.Lives, static_cast<int>(Home::Count)) || !InRange(P.OfferCrime, static_cast<int>(Crime::Count))
				|| !InRange(P.Employer + 1, static_cast<int>(Workplaces().size()) + 1) || !InRange(P.Step, StepsPerBatch) || !InRange(P.Rank, MaxRank + 1)
				|| !InRange(P.Studying, static_cast<int>(Course::Count)) || !InRange(P.LastMood, static_cast<int>(MoodBand::Count))
				|| (P.Lives == static_cast<int>(Home::House) && P.HomeHouse < 0)) { return false; }
			for (const Want& Next : P.Wants) { if (!InRange(Next.Kind + 1, static_cast<int>(WantKind::Count) + 1) || Next.Goal < 1) { return false; } }
			Fresh.Humans.push_back(P);
		}
		else if (Kind == "CHARGE" && F.size() == 3 && !Fresh.Humans.empty())
		{
			if (!InRange(Int(F[2]), static_cast<int>(Crime::Count))) { return false; }
			Charge C;
			C.EventId = Int(F[1]); C.What = static_cast<Crime>(Int(F[2]));
			Fresh.Humans.back().Charges.push_back(C);
		}
		else if ((Kind == "BODY" && !Fresh.Humans.empty()) || (Kind == "PATIENT" && !Fresh.People.empty()))
		{
			Body Read;
			const std::vector<int*> Numbers = BodyNumbers(Read);
			if (F.size() != 1 + Numbers.size()) { return false; }
			for (size_t Index = 0; Index < Numbers.size(); ++Index) { *Numbers[Index] = Int(F[1 + Index]); if (*Numbers[Index] < 0) { return false; } }
			for (const PartState& Next : Read.Parts) { if (!InRange(Next.Last, static_cast<int>(HitKind::Count))) { return false; } }
			(Kind == "BODY" ? Fresh.Humans.back().Flesh : Fresh.People.back().Flesh) = Read;
		}
		else if (Kind == "HURTBY" && F.size() == 4 && !Fresh.People.empty()) { Npc& Person = Fresh.People.back(); Person.HurtBy = Int(F[1]); Person.HurtHour = Int(F[2]); Person.DownSince = std::max(0, Int(F[3])); }
		else if (Kind == "PERK" && F.size() == 2 && !Fresh.Humans.empty())
		{
			if (!InRange(Int(F[1]), static_cast<int>(Perk::Count))) { return false; }
			Fresh.Humans.back().Perks.insert(Int(F[1]));
		}
		else if ((Kind == "BAG" || Kind == "LOCKER") && F.size() == 4 && !Fresh.Humans.empty())
		{
			if (!InRange(Int(F[1]), static_cast<int>(Things().size())) || Int(F[2]) <= 0 || Int(F[3]) < 0) { return false; }
			HeldThings& Held = (Kind == "BAG" ? Fresh.Humans.back().Bag : Fresh.Humans.back().Locker)[Int(F[1])];
			Held.Count = Int(F[2]); Held.Value = Int(F[3]);
		}
		else if (Kind == "MOMENT" && F.size() == 3 && !Fresh.Humans.empty())
		{
			if (!InRange(Int(F[1]), static_cast<int>(Moment::Count))) { return false; }
			Fresh.Humans.back().Moments[Int(F[1])] = Int(F[2]);
		}
		else if (Kind == "DREAD" && F.size() == 3 && !Fresh.Humans.empty())
		{
			if (!InRange(Int(F[1]), static_cast<int>(Dread::Count))) { return false; }
			Fresh.Humans.back().Dreads[Int(F[1])] = Int(F[2]);
		}
		else if ((Kind == "FARM" || Kind == "ESTATE") && !Fresh.Humans.empty())
		{
			Farm Land;
			Estate Owned;
			const std::vector<int*> Numbers = Kind == "FARM" ? FarmNumbers(Land) : EstateNumbers(Owned);
			if (F.size() != 1 + Numbers.size()) { return false; }
			for (size_t Index = 0; Index < Numbers.size(); ++Index) { *Numbers[Index] = Int(F[1 + Index]); }
			if (!InRange(Land.Kind, static_cast<int>(FarmKind::Count)) || !InRange(Owned.Stage + 1, BuildStages + 2)) { return false; }
			if (Kind == "FARM") { Fresh.Humans.back().Farms.push_back(Land); }
			else if (Owned.House < 0) { return false; }
			else { Fresh.Humans.back().Estates.push_back(Owned); }
		}
		else if (Kind == "RACKET" && F.size() == 4 && !Fresh.Humans.empty())
		{
			Racket& Of = Fresh.Humans.back().Rackets[Int(F[1])];
			Of.Dues = Int(F[2]); Of.Next = Int(F[3]);
		}
		else if ((Kind == "CAUSE" && !Fresh.Humans.empty()) || Kind == "UNREST")
		{
			Cause Part;
			Unrest Now;
			const std::vector<int*> Numbers = Kind == "CAUSE" ? CauseNumbers(Part) : UnrestNumbers(Now);
			if (F.size() != 1 + Numbers.size()) { return false; }
			for (size_t Index = 0; Index < Numbers.size(); ++Index) { *Numbers[Index] = Int(F[1 + Index]); }
			if (!InRange(Part.Side, static_cast<int>(Side::Count)) || !InRange(Part.Files, 4) || !InRange(Now.Stage, static_cast<int>(UnrestStage::Count)) || !InRange(Now.PushAt + 1, PostCount + 1) || !InRange(Now.Anger, 101) || !InRange(Now.Strength, 101) || !InRange(Now.Leaked, 3) || !InRange(Now.Taken, 1 << PostCount)) { return false; }
			for (int Level : Now.Works) { if (!InRange(Level, 101)) { return false; } }
			if (Kind == "CAUSE") { Fresh.Humans.back().Part = Part; } else { Fresh.Trouble = Now; }
		}
		else if (Kind == "SWAY" && F.size() == 3) { Fresh.Sway[Int(F[1])] = Int(F[2]); }
		else if (Kind == "DETAINED" && F.size() == 3) { Fresh.Detained[Int(F[1])] = Int(F[2]); }
		else if (Kind == "SUPPLY" && F.size() == 3) { Fresh.Supply[Int(F[1])] = Int(F[2]); }
		else if (Kind == "TREE" && F.size() == 3) { Fresh.Trees[Int(F[1])] = Int(F[2]); }
		else if (Kind == "GROUND" && F.size() == 3) { Fresh.Ground[Int(F[1])] = Int(F[2]); }
		else if (Kind == "MOVEDIN" && F.size() == 2) { Fresh.MovedIn.insert(Int(F[1])); }
		else if (Kind == "GONE" && F.size() == 3) { Fresh.Gone[Int(F[1])] = Int(F[2]); }
		else if (Kind == "TURNOVER" && F.size() == 3) { Fresh.Turnover[Int(F[1])] = Int(F[2]); }
		else if (Kind == "FOLK" && !Fresh.People.empty())
		{
			Npc& N = Fresh.People.back();
			const std::vector<int*> Numbers = FolkNumbers(N);
			if (F.size() != 1 + Numbers.size()) { return false; }
			for (size_t Index = 0; Index < Numbers.size(); ++Index) { *Numbers[Index] = Int(F[1 + Index]); }
			const int Goals = static_cast<int>(Aims().size()), Asked = N.Wants.Kind;
			if (!InRange(N.Trade + 1, static_cast<int>(Trades().size()) + 1) || !InRange(N.Aim + 1, Goals + 1) || !InRange(Asked, static_cast<int>(WishKind::Count))
				|| (Asked == static_cast<int>(WishKind::Thing) && !InRange(N.Wants.What, static_cast<int>(Things().size()))) || (Asked == static_cast<int>(WishKind::Help) && !InRange(N.Wants.What, static_cast<int>(Chores().size())))
				|| N.Looks.Skin < 0 || N.Looks.Hair < 0 || N.Looks.Cut < 0 || N.Looks.Shirt < 0) { return false; }
		}
		else if (Kind == "QUIRK" && F.size() == 2 && !Fresh.People.empty())
		{
			if (!InRange(Int(F[1]), static_cast<int>(Quirk::Count))) { return false; }
			Fresh.People.back().Quirks.push_back(Int(F[1]));
		}
		else if (Kind == "INTEREST" && F.size() == 2 && !Fresh.People.empty())
		{
			if (!InRange(Int(F[1]), static_cast<int>(Interests().size()))) { return false; }
			Fresh.People.back().Interests.push_back(Int(F[1]));
		}
		else if (Kind == "BURIED" && F.size() == 12)
		{
			Cache& Hole = Fresh.Buried[Int(F[1])];
			Hole.Cash = Int(F[2]);
			for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Hole.Goods[Index] = Int(F[static_cast<size_t>(3 + Index)]); Hole.Bagged[Index] = Int(F[static_cast<size_t>(6 + Index)]); Hole.Grade[Index] = Int(F[static_cast<size_t>(9 + Index)]); }
		}
		else if (Kind == "UNDER" && F.size() == 5)
		{
			if (!InRange(Int(F[2]), static_cast<int>(Things().size())) || Int(F[3]) <= 0) { return false; }
			HeldThings& Held = Fresh.Buried[Int(F[1])].Things[Int(F[2])];
			Held.Count = Int(F[3]); Held.Value = Int(F[4]);
		}
		else if (Kind == "SEARCHED" && F.size() == 4)
		{
			if (!InRange(Int(F[1]), static_cast<int>(StashKind::Count))) { return false; }
			Fresh.Searched[{Int(F[1]), Int(F[2])}] = Int(F[3]);
		}
		else if (Kind == "SETTLED" && F.size() == 2 && !Fresh.Humans.empty()) { Fresh.Humans.back().Settled.insert(Int(F[1])); }
		else if (Kind == "BOND" && F.size() == 7 && !Fresh.Humans.empty())
		{
			if (!InRange(Int(F[3]), static_cast<int>(Romance::Count))) { return false; }
			Bond& B = Fresh.Humans.back().Bonds[Int(F[1])];
			B.Love = Int(F[2]); B.Stage = Int(F[3]); B.LastFlirt = Int(F[4]); B.LastDate = Int(F[5]); B.LastNight = Int(F[6]);
		}
		else if (Kind == "TALK" && F.size() == 3 && !Fresh.Humans.empty()) { Fresh.Humans.back().LastTalks[Int(F[1])] = Int(F[2]); }
		else if (Kind == "MET" && F.size() == 4 && !Fresh.Humans.empty())
		{
			Acquaintance& Known = Fresh.Humans.back().Met[Int(F[1])];
			Known.Talks = Int(F[2]); Known.LastHour = Int(F[3]);
		}
		else if (Kind == "TOLD" && F.size() == 5 && !Fresh.Humans.empty())
		{
			ToldFact Fact;
			Fact.Hour = Int(F[2]); Fact.About = F[3]; Fact.Text = F[4];
			Fresh.Humans.back().Met[Int(F[1])].Told.push_back(Fact);
		}
		else if (Kind == "EXPECTING" && F.size() == 4 && !Fresh.Humans.empty())
		{
			Expecting E;
			E.With = Int(F[1]); E.Due = Int(F[2]); E.PlayerCarries = F[3] == "1";
			Fresh.Humans.back().Babies.push_back(E);
		}
		else if (Kind == "CHILD" && F.size() == 5 && !Fresh.Humans.empty())
		{
			Child C;
			C.Name = F[1]; C.OtherParent = Int(F[2]); C.Born = Int(F[3]); C.Care = Int(F[4]);
			Fresh.Humans.back().Children.push_back(C);
		}
		else if (Kind == "SECRET" && F.size() == 3 && !Fresh.Humans.empty()) { Fresh.Humans.back().Secrets[Int(F[1])] = F[2] == "1"; }
		else if (Kind == "STORY" && F.size() == 12 && !Fresh.People.empty())
		{
			if (!InRange(Int(F[7]), static_cast<int>(Role::Count))) { return false; }
			Npc& N = Fresh.People.back();
			N.Backstory = F[1]; N.Secret = F[2]; N.SecretWorth = Int(F[3]); N.Voice = F[4]; N.GoalNews = F[5]; N.NextGoal = F[6];
			N.NextJob = static_cast<Role>(Int(F[7])); N.GoalDone = F[8] == "1"; N.CrewOf = Int(F[9]); N.Age = Int(F[10]); N.Woman = F[11] == "1";
		}
		else if (Kind == "STREET" && F.size() == 10 && !Fresh.People.empty())
		{
			const int Drugs = static_cast<int>(Drug::Count);
			if (!InRange(Int(F[2]) + 1, Drugs + 1) || !InRange(Int(F[3]) + 1, Drugs + 1)) { return false; }
			Npc& N = Fresh.People.back();
			N.House = Int(F[1]); N.Sells = Int(F[2]); N.Uses = Int(F[3]); N.LastBought = Int(F[4]); N.HeldBy = Int(F[5]); N.HeldSince = Int(F[6]); N.RansomDue = Int(F[7]); N.AwakeUntil = Int(F[8]); N.Reporting = Int(F[9]);
		}
		else if (Kind == "TIP" && F.size() == 2 && !Fresh.People.empty()) { Fresh.People.back().Tips.push_back(Int(F[1])); }
		else if (Kind == "LEAD" && F.size() == 2 && !Fresh.Humans.empty()) { Fresh.Humans.back().Leads.insert(Int(F[1])); }
		else if (Kind == "CASED" && F.size() == 3 && !Fresh.Humans.empty()) { Fresh.Humans.back().Cased[Int(F[1])] = Int(F[2]); }
		else if (Kind == "BURGLED" && F.size() == 3) { Fresh.Burgled[Int(F[1])] = Int(F[2]); }
		else if (Kind == "EMPTIED" && F.size() == 3) { Fresh.Emptied[Int(F[1])] = Int(F[2]); }
		else if (Kind == "LINE" && F.size() == 3 && !Fresh.People.empty())
		{
			if (!InRange(Int(F[1]), static_cast<int>(Reaction::Count))) { return false; }
			Fresh.People.back().Lines[static_cast<Reaction>(Int(F[1]))] = F[2];
		}
		else if (Kind == "WORK" || Kind == "JOB")
		{
			Gig Read;
			if (!UnpackGig(F, Read) || (Kind == "WORK" && Fresh.People.empty())) { return false; }
			(Kind == "WORK" ? Fresh.People.back().Work : Fresh.OpenGigs).push_back(Read);
		}
		else if (Kind == "NPC" && F.size() == 18)
		{
			if (!InRange(Int(F[3]), static_cast<int>(Role::Count)) || !InRange(Int(F[4]), static_cast<int>(Place::Count))) { return false; }
			Npc N;
			N.Id = Int(F[1]); N.Name = F[2]; N.Job = static_cast<Role>(Int(F[3])); N.Where = static_cast<Place>(Int(F[4])); N.Alive = F[5] == "1";
			N.Personality.Bravery = Real(F[6]); N.Personality.Temper = Real(F[7]); N.Personality.Loyalty = Real(F[8]); N.Personality.Honesty = Real(F[9]);
			N.Likes = F[10]; N.Dislikes = F[11]; N.Goal = F[12]; N.GoalProgress = Real(F[13]);
			for (int Index = 0; Index < static_cast<int>(Need::Count); ++Index) { N.Needs[Index] = Real(F[14 + Index]); }
			Fresh.People.push_back(N);
		}
		else if (Kind == "TIE" && F.size() == 3 && !Fresh.People.empty()) { Fresh.People.back().Ties[Int(F[1])] = F[2]; }
		else if (Kind == "OPINION" && F.size() == 5 && !Fresh.People.empty())
		{
			Opinion& View = Fresh.People.back().Opinions[Int(F[1])];
			View.Trust = Real(F[2]); View.Fear = Real(F[3]); View.Respect = Real(F[4]);
		}
		else if (Kind == "MEMORY" && F.size() == 10 && !Fresh.People.empty())
		{
			if (!InRange(Int(F[2]), static_cast<int>(Deed::Count)) || !InRange(Int(F[5]), static_cast<int>(Place::Count)) || !InRange(Int(F[7]), 3)) { return false; }
			Memory M;
			M.EventId = Int(F[1]); M.What = static_cast<Deed>(Int(F[2])); M.Actor = Int(F[3]); M.Target = Int(F[4]); M.Where = static_cast<Place>(Int(F[5]));
			M.Hour = Int(F[6]); M.How = static_cast<Source>(Int(F[7])); M.ToldBy = Int(F[8]); M.Certainty = Real(F[9]);
			Fresh.People.back().Memories.push_back(M);
		}
		else if (Kind == "TRUTH" && F.size() == 8)
		{
			if (!InRange(Int(F[2]), static_cast<int>(Deed::Count)) || !InRange(Int(F[5]), static_cast<int>(Place::Count))) { return false; }
			TruthEvent T;
			T.Id = Int(F[1]); T.What = static_cast<Deed>(Int(F[2])); T.Actor = Int(F[3]); T.Target = Int(F[4]); T.Where = static_cast<Place>(Int(F[5])); T.Hour = Int(F[6]); T.Witnesses = Int(F[7]);
			Fresh.Log.push_back(T);
		}
		else if (Kind == "END") { Finished = true; }
		else { return false; }
	}
	if (!Started || !Finished) { return false; }
	*this = Fresh;
	return true;
}
}
