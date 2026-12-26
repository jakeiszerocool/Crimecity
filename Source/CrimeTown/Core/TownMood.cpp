// How you feel and what you want: feelings, mood, things you look forward to, dreams, fears, and the weather.
// Nothing here is a hard stop. A good mood makes you learn faster, a bad one slower, and the reasons are always listed.
#include "TownSim.h"
#include "TownDice.h"
#include <algorithm>
#include <cstdlib>

namespace Town
{
namespace
{
constexpr int DreadHours = 7 * 24;
constexpr int FeelingCount = static_cast<int>(Feeling::Count);

struct MomentFacts { const char* Text; int Change; int Hours; };
const MomentFacts& FactsOfMoment(int What)
{
	static const MomentFacts List[] = {
		{"A good meal", 6, 8}, {"That awful meal", -5, 6}, {"A good night's sleep", 8, 14}, {"Slept badly", -8, 12}, {"Good work today", 5, 10}, {"Sloppy work", -4, 8}, {"A promotion", 15, 48}, {"Lost your job", -15, 48},
		{"A full week of work", 8, 24}, {"A great date", 12, 24}, {"Turned down", -5, 8}, {"The breakup", -20, 96}, {"Newly married", 25, 120}, {"A new baby", 25, 120}, {"Grief", -25, 168},
		{"A place of your own", 15, 96}, {"Lost your home", -18, 72}, {"The power is off", -10, 24}, {"Your home was broken into", -14, 48}, {"Feeling sick", -10, 24}, {"Clean and fresh", 4, 10}, {"Worked out", 5, 12}, {"Had some fun", 7, 12},
		{"Got what you wanted", 7, 16}, {"A dream come true", 25, 120}, {"Faced a fear", 10, 48}, {"Bad news", -8, 24}, {"Passed the exam", 12, 48}, {"Failed the exam", -10, 48}, {"Closed a sale", 10, 36}, {"Found a bargain", 4, 12},
		{"Brought in the harvest", 12, 48}, {"Lost some of the herd", -12, 72}, {"A close call", -6, 24}, {"On the mend", 10, 48}, {"Helped somebody who was hurt", 9, 24},
		{"Marched with half the town", 8, 24}, {"The town stood up for itself", 25, 168}, {"Soldiers on every corner", -12, 120}};
	static_assert(sizeof(List) / sizeof(List[0]) == static_cast<size_t>(Moment::Count), "one row for every moment");
	return List[What];
}

struct DreadFacts { const char* Text; Feeling Near; int Level; };
const DreadFacts Dreads[] = {{"Afraid of going hungry again", Feeling::Hunger, 50}, {"Afraid of ending up on the street again", Feeling::Count, 0}, {"Afraid of losing somebody else", Feeling::Lonely, 50},
	{"Jumpy after getting hurt", Feeling::Count, 0}, {"Afraid of going back inside", Feeling::Count, 0}};

struct WantFacts { const char* Text; int Goal; }; // %d in the text becomes the goal
const WantFacts& FactsOfWant(WantKind What)
{
	static const WantFacts List[] = {
		{"Get something to eat", 1}, {"Get some sleep", 1}, {"Talk to somebody", 1}, {"Do something fun", 1}, {"Get cleaned up", 1}, {"Unwind", 1}, {"Get warm", 1},
		{"Cook a good meal", 1}, {"Sleep in your own bed", 1}, {"Talk to % people", 3}, {"Get % things done at work", 4}, {"Finish a whole job at work", 1}, {"Go out for some fun", 1}, {"Flirt with somebody", 1}, {"Spend time with your family", 1},
		{"Search % cans or dumpsters", 4}, {"Make $% today", 120}, {"Work out", 1}, {"Sell % bags", 3}, {"Collect what somebody owes you", 1}, {"Fix something in one of your houses", 1}, {"Do % chores on the farm", 2}, {"Go to class", 1},
		{"Buy something for your place", 1}, {"Sell what you've found", 1}, {"Cut down a tree", 1},
		{"Have $% in the bank", 5000}, {"Own a house", 1}, {"Make it to the top at work", MaxRank}, {"Get married", 1}, {"Have a child", 1}, {"Finish college", 1}, {"Have % people paying you", 3}, {"Sell % bags", 60}, {"Finish % contracts", 3},
		{"Fix up and sell % houses", 2}, {"Build a house", 1}, {"Make your home % out of 100 cozy", 70}, {"Make $% from your own farm", 3000}, {"Master a skill", 8}};
	static_assert(sizeof(List) / sizeof(List[0]) == static_cast<size_t>(WantKind::Count), "one row for every want");
	return List[static_cast<int>(What)];
}
std::string Fill(const char* Text, int Number)
{
	std::string Out = Text;
	const size_t At = Out.find('%');
	return At == std::string::npos ? Out : Out.replace(At, 1, std::to_string(Number));
}
int FeatOf(const Player& Who, Feat What) { return Who.Feats[static_cast<int>(What)]; }
int Percent(int Value) { return std::max(0, std::min(100, Value)); }
}

// Weather

Season SeasonAt(int Hour) { return static_cast<Season>(Hour / 24 / DaysPerSeason % static_cast<int>(Season::Count)); }
int DayOfSeason(int Hour) { return Hour / 24 % DaysPerSeason; }

int TemperatureAt(int Hour)
{
	// Average highs and lows for Antigo in July, October, January and April, with some days warmer and some colder. The source is in docs/DESIGN.md.
	static const int Highs[] = {79, 55, 20, 52}, Lows[] = {55, 34, -1, 30};
	const int Now = static_cast<int>(SeasonAt(Hour));
	const int FromWarmest = std::abs((Hour % 24 + 21) % 24 - 12); // 0 at 3 in the afternoon, 12 at 3 at night
	return Highs[Now] - (Highs[Now] - Lows[Now]) * FromWarmest / 12 + static_cast<int>(Luck::Scramble(Hour / 24, 0, 900) % 17u) - 8;
}

const char* ToText(Season Value)
{
	static const char* const Names[] = {"Summer", "Fall", "Winter", "Spring"};
	return Names[static_cast<int>(Value)];
}
const char* ToText(MoodBand Value)
{
	static const char* const Names[] = {"Miserable", "Down", "Fine", "Good", "Great"};
	return Names[static_cast<int>(Value)];
}
std::string WeatherText(int Hour) { return std::string(ToText(SeasonAt(Hour))) + ", " + std::to_string(TemperatureAt(Hour)) + " degrees"; }

// Feelings

int LevelOf(const Player& Who, Feeling What)
{
	switch (What)
	{
	case Feeling::Hunger: return Who.Hunger;
	case Feeling::Tired: return Who.Tired;
	case Feeling::Lonely: return Who.Lonely;
	case Feeling::Bored: return Who.Bored;
	case Feeling::Grime: return Who.Grime;
	case Feeling::Stress: return Who.Stress;
	default: return Who.Cold;
	}
}
int FeelingStage(int Level) { return Level >= 100 ? 4 : Level >= 85 ? 3 : Level >= 70 ? 2 : Level >= 50 ? 1 : 0; }
const char* FeelingText(Feeling What, int Stage)
{
	static const char* const Names[FeelingCount][4] = {{"Peckish", "Hungry", "Very hungry", "Starving"}, {"A little tired", "Tired", "Worn out", "Can't stay awake"}, {"Could use company", "Lonely", "Very lonely", "Completely alone"},
		{"Restless", "Bored", "Very bored", "Nothing feels worth doing"}, {"Sweaty", "Dirty", "You smell", "Filthy"}, {"On edge", "Stressed", "Overwhelmed", "Ready to snap"}, {"Chilly", "Cold", "Freezing", "Frostbitten"}};
	return Stage <= 0 ? "" : Names[static_cast<int>(What)][std::min(4, Stage) - 1];
}

// Mood

std::vector<MoodPart> Sim::MoodParts(PersonId PlayerId) const
{
	std::vector<MoodPart> Out;
	const Player* Who = FindPlayer(PlayerId);
	if (!Who) { return Out; }
	const auto Part = [&Out](const std::string& Text, int Change) { MoodPart Next; Next.Text = Text; Next.Change = Change; Out.push_back(Next); };
	bool bAllWell = true;
	for (int Index = 0; Index < FeelingCount; ++Index)
	{
		static const int Weight[] = {0, 0, 8, 16, 26};
		const Feeling What = static_cast<Feeling>(Index);
		const int Stage = FeelingStage(LevelOf(*Who, What));
		bAllWell = bAllWell && Stage == 0;
		if (Weight[Stage] > 0) { Part(FeelingText(What, Stage), -(What == Feeling::Lonely ? Weight[Stage] * 5 / 4 : Weight[Stage])); }
	}
	if (bAllWell) { Part("Looked after", 5); }
	for (const auto& Felt : Who->Moments) { if (Felt.second > Clock) { Part(FactsOfMoment(Felt.first).Text, FactsOfMoment(Felt.first).Change); } }
	if (Clock < Who->SickUntil) { Part("Sick", -10); }
	if (const int Ache = PainOf(Who->Flesh, Clock) / 4) { Part(Ache >= 15 ? "In agony" : "In pain", -Ache); }
	if (Who->Lives == static_cast<int>(Home::Street)) { Part("No place to live", -12); }
	else if (const int Cozy = (ComfortOf(PlayerId) - 20) / 8) { Part(Cozy > 0 ? "A comfortable home" : "An uncomfortable home", Cozy); }
	std::stable_sort(Out.begin(), Out.end(), [](const MoodPart& A, const MoodPart& B) { return std::abs(A.Change) > std::abs(B.Change); });
	return Out;
}

int Sim::MoodOf(PersonId PlayerId) const
{
	int Total = 50;
	for (const MoodPart& Part : MoodParts(PlayerId)) { Total += Part.Change; }
	return Percent(Total);
}
MoodBand Sim::BandOf(PersonId PlayerId) const
{
	const int Mood = MoodOf(PlayerId);
	return Mood < 20 ? MoodBand::Miserable : Mood < 40 ? MoodBand::Low : Mood < 62 ? MoodBand::Fine : Mood < 80 ? MoodBand::Good : MoodBand::Great;
}

void Sim::Felt(Player& Who, Moment What) { if (Who.Ready) { Who.Moments[static_cast<int>(What)] = Clock + FactsOfMoment(static_cast<int>(What)).Hours; } }

void Sim::Strain(Player& Who, int Amount)
{
	if (!Who.Ready) { return; }
	if (Amount > 0) { Amount = std::max(1, Amount * (14 - SkillLevel(Who.Id, Skill::Streetwise)) / 14); }
	Who.Stress = Percent(Who.Stress + Amount);
}

void Sim::Scare(Player& Who, Dread What)
{
	if (!Who.Ready) { return; }
	const bool bNew = Who.Dreads.count(static_cast<int>(What)) == 0;
	Who.Dreads[static_cast<int>(What)] = Clock + DreadHours;
	if (bNew) { Tell(Who.Id, std::string(Dreads[static_cast<int>(What)].Text) + ". It will pass if it doesn't happen again for a week."); }
}

void Sim::Earn(Player& Who, int Amount, bool bBank)
{
	if (Amount <= 0) { return; }
	(bBank ? Who.Stashed : Who.Carried) += Amount;
	Who.EarnedToday += Amount;
	Did(Who, WantKind::EarnToday, Amount);
}

void Sim::FallSick(Player& Who, int Hours)
{
	if (Who.SickUntil <= Clock) { Tell(Who.Id, "You feel awful. Rest, stay warm, or see a doctor at the hospital."); }
	Who.SickUntil = std::max(Who.SickUntil, Clock + Hours);
}

// Wants

int Sim::DreamCount(const Player& Who, WantKind What, int& Goal) const
{
	Goal = FactsOfWant(What).Goal;
	switch (What)
	{
	case WantKind::SaveUp: Goal *= 1 + FeatOf(Who, Feat::DreamsDone); return Who.Stashed;
	case WantKind::OwnHouse: return static_cast<int>(std::count_if(Who.Estates.begin(), Who.Estates.end(), [](const Estate& Of) { return Of.Stage >= BuildStages; }));
	case WantKind::GetPromoted: return Who.Employer >= 0 ? Who.Rank : 0;
	case WantKind::GetMarried: return static_cast<int>(std::count_if(Who.Bonds.begin(), Who.Bonds.end(), [](const std::pair<const PersonId, Bond>& Tie) { return Tie.second.Stage == static_cast<int>(Romance::Married); }));
	case WantKind::HaveKids: return static_cast<int>(Who.Children.size());
	case WantKind::EarnDegree: return Who.Degrees ? 1 : 0;
	case WantKind::RunRackets: return static_cast<int>(Who.Rackets.size());
	case WantKind::MoveWeight: return FeatOf(Who, Feat::BagsSold);
	case WantKind::FillContracts: return FeatOf(Who, Feat::Contracts);
	case WantKind::FlipHouses: return FeatOf(Who, Feat::HousesSold);
	case WantKind::BuildHouse: return FeatOf(Who, Feat::HousesBuilt);
	case WantKind::CozyHome: return ComfortOf(Who.Id);
	case WantKind::RunFarm: return FeatOf(Who, Feat::FarmMoney);
	default:
	{
		int Best = 0;
		for (int Index = 0; Index < static_cast<int>(Skill::Count); ++Index) { Best = std::max(Best, LevelOf(Who, static_cast<Skill>(Index))); }
		return Best;
	}
	}
}

void Sim::PickDream(Player& Who)
{
	// Dreams about crime are for people who have tried it. Everyone can dream of a house.
	std::vector<WantKind> Open;
	for (int Index = FirstDream; Index < static_cast<int>(WantKind::Count); ++Index)
	{
		const WantKind What = static_cast<WantKind>(Index);
		const bool bTried = What == WantKind::MoveWeight ? FeatOf(Who, Feat::BagsSold) > 0 : What == WantKind::FillContracts ? FeatOf(Who, Feat::Contracts) > 0 : What == WantKind::RunRackets ? !Who.Rackets.empty()
			: What == WantKind::RunFarm ? !Who.Farms.empty() || HasDegree(Who, Course::FarmCourse) : What == WantKind::GetPromoted ? Who.Employer >= 0 : What == WantKind::FlipHouses || What == WantKind::BuildHouse ? !Who.Estates.empty() : true;
		int Goal = 1;
		if (bTried && What != static_cast<WantKind>(Who.Wants[0].Kind) && DreamCount(Who, What, Goal) < Goal) { Open.push_back(What); }
	}
	Who.Wants[0] = Want();
	if (Open.empty()) { return; }
	const WantKind Pick = Open[Luck::Scramble(Who.Id * 131 + Who.Dropped, FeatOf(Who, Feat::DreamsDone), 910) % Open.size()];
	Who.Wants[0].Kind = static_cast<int>(Pick);
	Who.Wants[0].Count = DreamCount(Who, Pick, Who.Wants[0].Goal);
}

void Sim::PickWants(Player& Who)
{
	Who.WantDay = Clock / 24;
	Who.EarnedToday = 0;
	const Home Lives = static_cast<Home>(Who.Lives);
	const bool bKitchen = Lives == Home::Parents || Lives == Home::Apartment || Lives == Home::House;
	const bool bLover = std::any_of(Who.Bonds.begin(), Who.Bonds.end(), [](const std::pair<const PersonId, Bond>& Tie) { return Tie.second.Stage != static_cast<int>(Romance::None); });
	const bool bToFix = std::any_of(Who.Estates.begin(), Who.Estates.end(), [](const Estate& Of) { return Of.Stage < BuildStages || Of.Fixed != (1 << FixJobs) - 1; });
	const bool bLoot = std::any_of(Who.Bag.begin(), Who.Bag.end(), [](const std::pair<const int, HeldThings>& Held) { return Held.second.Value > 0; });
	std::vector<WantKind> Open = {WantKind::SeePeople, WantKind::GoOut};
	const auto Maybe = [&Open](bool bFits, WantKind What) { if (bFits) { Open.push_back(What); } };
	Maybe(bKitchen, WantKind::CookMeal);
	Maybe(Lives != Home::Street, WantKind::SleepHome);
	Maybe(Who.Employer >= 0, WantKind::DoTasks);
	Maybe(Who.Employer >= 0, WantKind::FinishBatch);
	Maybe(!bLover, WantKind::Flirt);
	Maybe(!Who.Children.empty(), WantKind::Family);
	Maybe(Who.Employer < 0, WantKind::Scavenge);
	Maybe(true, WantKind::EarnToday);
	Maybe(LevelOf(Who, Skill::Endurance) > 0 || Owns(Who, Fixture::WeightBench), WantKind::Exercise);
	Maybe(Who.Bagged[0] + Who.Bagged[1] + Who.Bagged[2] > 0 || FeatOf(Who, Feat::BagsSold) > 0, WantKind::SellBags);
	Maybe(!Who.Rackets.empty(), WantKind::CollectDues);
	Maybe(bToFix, WantKind::FixHouse);
	Maybe(!Who.Farms.empty(), WantKind::FarmChores);
	Maybe(Who.Studying != 0, WantKind::Study);
	Maybe((Lives == Home::Apartment || Lives == Home::House) && Who.Carried + Who.Stashed >= 300, WantKind::BuyForHome);
	Maybe(bLoot, WantKind::SellLoot);
	Maybe(Who.Bag.count(ThingCalled("an axe")) + Who.Bag.count(ThingCalled("a chainsaw")) > 0, WantKind::CutTree);
	for (int Slot = 1; Slot <= 2; ++Slot)
	{
		const size_t Pick = Luck::Scramble(Who.Id * 131 + Slot, Who.WantDay * 17 + Who.Dropped, 920) % Open.size();
		Want Fresh;
		Fresh.Kind = static_cast<int>(Open[Pick]);
		Fresh.Goal = FactsOfWant(Open[Pick]).Goal;
		Fresh.Until = (Who.WantDay + 1) * 24 + 8;
		Who.Wants[Slot] = Fresh;
		Open.erase(Open.begin() + static_cast<std::ptrdiff_t>(Pick));
	}
}

void Sim::Did(Player& Who, WantKind What, int Amount)
{
	if (!Who.Ready) { return; }
	for (int Slot = 1; Slot < WantSlots; ++Slot)
	{
		Want& Next = Who.Wants[Slot];
		if (Next.Kind != static_cast<int>(What)) { continue; }
		Next.Count += Amount;
		if (Next.Count < Next.Goal) { continue; }
		Next = Want();
		++Who.Feats[static_cast<int>(Feat::WantsDone)];
		Felt(Who, Moment::WantDone);
		Who.Stress = Percent(Who.Stress - 10);
		Tell(Who.Id, "Just what you wanted. You feel better.");
	}
}

std::vector<WantCard> Sim::WantsOf(PersonId PlayerId) const
{
	std::vector<WantCard> Out;
	const Player* Who = FindPlayer(PlayerId);
	if (!Who || !Who->Ready) { return Out; }
	for (int Slot : {3, 1, 2, 0}) // what you feel right now comes first, the dream last
	{
		const Want& Next = Who->Wants[Slot];
		if (Next.Kind < 0) { continue; }
		WantCard Card;
		Card.Text = Fill(FactsOfWant(static_cast<WantKind>(Next.Kind)).Text, Next.Goal);
		Card.Done = std::max(0.f, std::min(1.f, static_cast<float>(Next.Count) / static_cast<float>(std::max(1, Next.Goal))));
		Card.bDream = Slot == 0;
		Card.Slot = Slot;
		Out.push_back(Card);
	}
	return Out;
}

// Every hour

void Sim::UpdateMood(Player& Who)
{
	if (!Who.Ready) { return; }
	for (auto Next = Who.Moments.begin(); Next != Who.Moments.end();) { if (Next->second <= Clock) { Next = Who.Moments.erase(Next); } else { ++Next; } }

	const bool bInside = InCustody(Who.Id), bAwake = Who.Asleep == 0;
	const bool bHome = Who.Inside != -1 && Who.Inside == HomeNumber(Who.Id);
	const Workplace* Work = Who.Employer >= 0 ? &Workplaces()[static_cast<size_t>(Who.Employer)] : nullptr;
	if (bAwake)
	{
		Who.Bored = Percent(Who.Bored + (bInside ? 1 : 2));
		Who.Grime = Percent(Who.Grime + (Who.OnShift && Work && Work->Outside ? 5 : 2));
		Strain(Who, Who.Stress > 0 && bHome ? -4 : -1);
	}
	else { Who.Stress = Percent(Who.Stress - 5); }
	if (bInside) { Who.Grime = std::min(Who.Grime, 40); Who.Cold = 0; }

	// The cold. A coat is worth about 25 degrees, and a job with a roof keeps you out of it.
	const bool bOut = !bInside && Who.Inside == -1 && !Who.Sheltered && !(Who.OnShift && Work && !Work->Outside);
	const int Outside = TemperatureAt(Clock);
	const bool bUnheated = bHome && Who.PowerOff && Clock >= Who.WarmUntil;
	const int Feels = (bOut ? Outside : bUnheated ? Outside + 15 : 68) + (Who.Coat && bAwake ? 25 : 0);
	if (Feels < 45) { Who.Cold = Percent(Who.Cold + 2 + (45 - Feels) / 5); }
	else { Who.Cold = Percent(Who.Cold - 25); }
	if (Who.Cold >= 100) { Tell(Who.Id, "You're freezing. Get inside."); }

	// Sickness
	const float Risk = (Who.Cold >= 85 ? 0.06f : 0.f) + (Who.Grime >= 85 ? 0.01f : 0.f) + (Who.Hunger >= 85 ? 0.01f : 0.f) + (Who.Tired >= 85 ? 0.01f : 0.f);
	if (Clock < Who.SickUntil)
	{
		if (!bAwake) { Who.SickUntil -= 2; } // rest is the cure
		if (bAwake) { Who.Tired = Percent(Who.Tired + 2); }
		if (Clock >= Who.SickUntil) { Tell(Who.Id, "You feel like yourself again."); }
	}
	else if (Risk > 0.f && Roll() < Risk) { FallSick(Who, 48); }

	// Fears
	if (Who.Hunger >= 100) { Scare(Who, Dread::Hunger); }
	if (bInside && Who.JailHours > 0) { Scare(Who, Dread::Lockup); }
	for (auto Next = Who.Dreads.begin(); Next != Who.Dreads.end();)
	{
		if (Next->second <= Clock) { Next = Who.Dreads.erase(Next); Felt(Who, Moment::FacedFear); Tell(Who.Id, "Something that used to scare you doesn't anymore."); continue; }
		const DreadFacts& Facts = Dreads[Next->first];
		const Dread What = static_cast<Dread>(Next->first);
		const bool bNear = Facts.Near != Feeling::Count ? LevelOf(Who, Facts.Near) >= Facts.Level : What == Dread::Street ? Who.RentLate > 0 || Who.Lives == static_cast<int>(Home::Street)
			: What == Dread::Violence ? bOut && (Clock % 24 >= 22 || Clock % 24 < 5) : WantedLevel(Who.Id) > 0;
		if (bNear && bAwake) { Strain(Who, 3); }
		++Next;
	}

	// What you want
	if (Clock / 24 != Who.WantDay && Clock % 24 >= 6) { PickWants(Who); }
	for (int Slot = 1; Slot < WantSlots; ++Slot) { if (Who.Wants[Slot].Kind >= 0 && Who.Wants[Slot].Until > 0 && Clock >= Who.Wants[Slot].Until) { Who.Wants[Slot] = Want(); } }
	if (Who.Wants[0].Kind < 0) { PickDream(Who); }
	else
	{
		Want& Dreamt = Who.Wants[0];
		Dreamt.Count = DreamCount(Who, static_cast<WantKind>(Dreamt.Kind), Dreamt.Goal);
		if (Dreamt.Count >= Dreamt.Goal)
		{
			const int Points = PerkPointsOf(Who);
			Tell(Who.Id, "A dream come true: " + Fill(FactsOfWant(static_cast<WantKind>(Dreamt.Kind)).Text, Dreamt.Goal) + ".");
			++Who.Feats[static_cast<int>(Feat::DreamsDone)];
			Felt(Who, Moment::DreamDone);
			if (PerkPointsOf(Who) > Points) { Tell(Who.Id, "You have a point to spend in the skill tree."); }
			PickDream(Who);
		}
	}
	Want& Now = Who.Wants[3];
	if (Now.Kind >= 0 && FeelingStage(LevelOf(Who, static_cast<Feeling>(Now.Kind))) == 0) { Now = Want(); }
	if (Now.Kind < 0 && !bInside)
	{
		int Worst = 0;
		for (int Index = 1; Index < FeelingCount; ++Index) { if (LevelOf(Who, static_cast<Feeling>(Index)) > LevelOf(Who, static_cast<Feeling>(Worst))) { Worst = Index; } }
		if (FeelingStage(LevelOf(Who, static_cast<Feeling>(Worst))) >= 2) { Now.Kind = Worst; Now.Goal = 1; Now.Count = 0; Now.Until = 0; }
	}

	const int Band = static_cast<int>(BandOf(Who.Id));
	if (Band != Who.LastMood && (Band <= 1 || Band >= 3))
	{
		static const char* const News[] = {"You feel miserable. It's hard to learn anything like this.", "You're feeling down. Check what's behind it.", "", "You're in a good mood. Everything sinks in a little faster.", "You feel great. Now is the time to learn something."};
		Tell(Who.Id, News[Band]);
	}
	Who.LastMood = Band;
}
}
