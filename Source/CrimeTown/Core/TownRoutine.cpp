// Everybody's day: where they work, when they sleep, where they eat and what they do with an evening off.
// To give somebody a job, add a row to Duties(). To give one person a habit of their own, add a row to Habits.
#include "TownRoutine.h"
#include "TownSim.h"
#include "TownDice.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace Town
{
namespace
{
constexpr unsigned Mon = 1, Tue = 2, Wed = 4, Thu = 8, Fri = 16, Sat = 32, Sun = 64;
constexpr unsigned Weekdays = Mon | Tue | Wed | Thu | Fri;
constexpr unsigned MostDays = Weekdays | Sat;
constexpr unsigned EveryDay = MostDays | Sun;
constexpr int SleepHours = 8;
constexpr int Retired = 67;
constexpr float SouthWalk = 610.f, NorthWalk = -1560.f; // the middle of each sidewalk
constexpr float WestEnd = -20000.f, EastEnd = 13200.f;
constexpr float LaneWidth = 28.f;
constexpr float LongestStep = 1500.f;

// What one person does every week, whatever their job says. The first row that fits counts.
struct Habit
{
	const char* Who;
	unsigned Days;
	int From, To;
	Site At;
	Doing What;
};
const Habit Habits[] = {
	{"Marcus Bell", Mon | Tue, 15, 21, Site::Store, Doing::Working},
	{"Marcus Bell", Thu, 17, 19, Site::Records, Doing::Shopping},
	{"Marcus Bell", Sun, 12, 14, Site::Diner, Doing::Eating},
	{"Colton Reyes", Sun, 7, 21, Site::Store, Doing::Working},
	{"Colton Reyes", Tue | Wed, 13, 15, Site::Arcade, Doing::HavingFun},
	{"Dee Bell", Sun, 12, 14, Site::Diner, Doing::Eating},
	{"Dee Bell", MostDays, 13, 14, Site::Diner, Doing::Eating},
	{"Officer Ruiz", Weekdays, 7, 8, Site::Diner, Doing::Eating},
	{"Officer Hanley", EveryDay, 14, 16, Site::Burgers, Doing::Eating},
	{"Priya Nair", Mon | Tue | Wed | Thu, 17, 20, Site::College, Doing::Studying},
	{"Priya Nair", Sat, 13, 16, Site::Library, Doing::Reading},
	{"Tomas Vega", Mon | Wed | Fri, 16, 18, Site::Bench, Doing::Sitting},
	{"Tomas Vega", Fri | Sat, 19, 22, Site::Motel, Doing::Drinking},
	{"Joy Okafor", Tue, 13, 15, Site::Salon, Doing::Errand},
	{"Joy Okafor", Sat, 12, 14, Site::Thrift, Doing::Shopping},
	{"Sal Greco", EveryDay, 12, 14, Site::Diner, Doing::Eating},
	{"Sal Greco", Tue | Thu, 14, 15, Site::Barber, Doing::Errand},
	{"Sal Greco", EveryDay, 15, 18, Site::PoolHall, Doing::HavingFun},
	{"Sal Greco", EveryDay, 19, 23, Site::Motel, Doing::Drinking},
	{"Nix", EveryDay, 11, 13, Site::Burgers, Doing::Eating},
	{"Nix", EveryDay, 17, 20, Site::Arcade, Doing::HavingFun},
	{"Nix", EveryDay, 20, 24, Site::PoolHall, Doing::HavingFun},
	{"Walt Emmerich", EveryDay, 8, 10, Site::Diner, Doing::Eating},
	{"Walt Emmerich", EveryDay, 11, 15, Site::Bench, Doing::Sitting},
	{"Walt Emmerich", EveryDay, 17, 22, Site::Motel, Doing::Drinking},
	{"Norm Stadler", MostDays, 9, 11, Site::Diner, Doing::Eating},
	{"Norm Stadler", EveryDay, 15, 18, Site::DairyFarm, Doing::Working},
	{"Norm Stadler", Fri, 18, 20, Site::Bar, Doing::Drinking},
	{"Gus Pelletier", Weekdays, 16, 19, Site::Bar, Doing::Drinking},
	{"Paige Holloway", Weekdays, 8, 9, Site::Diner, Doing::Eating},
	{"Paige Holloway", Fri | Sat, 20, 23, Site::Bar, Doing::Drinking},
	{"Judith Falk", Weekdays, 12, 13, Site::Diner, Doing::Eating},
	{"Raymond Tull", Weekdays, 12, 14, Site::Diner, Doing::Eating},
	{"Raymond Tull", Weekdays, 15, 17, Site::Bench, Doing::Sitting},
	{"Earl Gentry", EveryDay, 7, 9, Site::Bench, Doing::Sitting},
	{"Earl Gentry", MostDays, 10, 16, Site::Library, Doing::Reading},
	{"Earl Gentry", Sun, 9, 11, Site::Church, Doing::Praying},
	{"Earl Gentry", EveryDay, 16, 18, Site::Diner, Doing::Eating},
	{"Dominic Varga", EveryDay, 13, 15, Site::Diner, Doing::Eating},
	{"Dominic Varga", EveryDay, 16, 18, Site::Gym, Doing::HavingFun},
	{"Dominic Varga", EveryDay, 18, 25, Site::PoolHall, Doing::HavingFun},
	{"Reggie Stroud", Fri | Sat, 19, 23, Site::Bar, Doing::Drinking},
	{"Tasha Beaumont", Fri, 18, 21, Site::Bar, Doing::Drinking},
	{"Gordon Pruss", Sat, 12, 14, Site::Jewelry, Doing::Shopping},
	{"Vivian Thorne", Mon, 11, 13, Site::Thrift, Doing::Shopping},
	{"Felix Aumann", Tue | Wed | Thu | Fri, 13, 15, Site::Records, Doing::Shopping},
};

int DayOf(int Hour) { return Hour >= 0 ? Hour / 24 : (Hour - 23) / 24; }
bool Falls(unsigned Days, int Day) { return (Days >> (((Day % 7) + 7) % 7)) & 1u; }
unsigned Whim(int Who, int When, unsigned Salt) { return Luck::Scramble(Who, When, 9000 + Salt); }

const Duty* DutyOf(const Npc& Who) { return Who.Duty >= 0 && Who.Duty < static_cast<int>(Duties().size()) ? &Duties()[static_cast<size_t>(Who.Duty)] : nullptr; }
// The shift this hour falls in: how many hours it still has to go, or 0.
int ShiftLeft(const Duty& Job, int Hour)
{
	for (int Day = DayOf(Hour) - 1; Day <= DayOf(Hour); ++Day)
	{
		if (Falls(Job.Days, Day) && Hour >= Day * 24 + Job.Starts && Hour < Day * 24 + Job.Ends) { return Day * 24 + Job.Ends - Hour; }
	}
	return 0;
}
bool IsLate(const Duty& Job) { return Job.Ends > 22 || Job.Starts < 3; } // these sleep in the daytime, or most of the morning

int WakesAt(const Npc& Who, const Duty* Job, int Day)
{
	const int Usual = 7 + static_cast<int>(Whim(Who.Id, 0, 1) % 3);
	return Job && !IsLate(*Job) && Falls(Job->Days, Day) ? std::max(3, std::min(Usual, Job->Starts - 1)) : Usual;
}
bool SleepsNow(const Npc& Who, int Hour)
{
	const Duty* Job = DutyOf(Who);
	const int Day = DayOf(Hour), HourOfDay = Hour - Day * 24;
	if (Job && IsLate(*Job))
	{
		for (int Back = 1; Back <= SleepHours; ++Back) { if (ShiftLeft(*Job, Hour - Back) == 1) { return Back > 1; } } // home, and then to bed
		for (int Ahead = 1; Ahead <= 4; ++Ahead) { if (ShiftLeft(*Job, Hour + Ahead) > 0) { return false; } }
	}
	const int Up = WakesAt(Who, Job, Day), Bed = std::max(20, std::min(24, WakesAt(Who, Job, Day + 1) + 24 - SleepHours));
	return HourOfDay < Up || HourOfDay >= Bed;
}

bool IsGuestHour(const SiteFacts& Facts, int Hour)
{
	for (int Day = DayOf(Hour) - 1; Day <= DayOf(Hour); ++Day) { if (Falls(Facts.Days, Day) && Hour >= Day * 24 + Facts.Opens && Hour < Day * 24 + Facts.Closes) { return true; } }
	return false;
}
Doing DoingAt(SiteKind What)
{
	switch (What)
	{
	case SiteKind::Eat: return Doing::Eating;
	case SiteKind::Drink: return Doing::Drinking;
	case SiteKind::Fun: return Doing::HavingFun;
	case SiteKind::Shop: return Doing::Shopping;
	case SiteKind::Quiet: return Doing::Reading;
	case SiteKind::Errand: return Doing::Errand;
	default: return Doing::Strolling;
	}
}
// Somewhere of this kind that is open. Most people have a place they like and keep going back to.
Site PlaceFor(const Npc& Who, SiteKind Kind, int Hour)
{
	std::vector<Site> Fit;
	for (int Index = 0; Index < static_cast<int>(Site::Count); ++Index)
	{
		const SiteFacts& Facts = FactsOf(static_cast<Site>(Index));
		if (Facts.Kind == Kind && IsGuestHour(Facts, Hour)) { Fit.push_back(static_cast<Site>(Index)); }
	}
	if (Fit.empty()) { return Site::Street; }
	const int Block = Hour / 2;
	const unsigned Pick = Whim(Who.Id, Block, 2) % 100 < 55 ? Whim(Who.Id, static_cast<int>(Kind), 3) : Whim(Who.Id, Block, 4);
	return Fit[Pick % Fit.size()];
}

float Between(GroundPoint A, GroundPoint B) { return std::hypot(A.X - B.X, A.Y - B.Y); }
struct DoorWay { int House; std::vector<GroundPoint> Way; };
const std::vector<DoorWay>& DoorWays()
{
	static const std::vector<DoorWay> List = {
#define TOWN_DOORS
#include "TownPaths.inl"
#undef TOWN_DOORS
	};
	return List;
}
const std::vector<GroundPoint>* WayHome(int House)
{
	for (const DoorWay& Next : DoorWays()) { if (Next.House == House) { return &Next.Way; } }
	return nullptr;
}
}

const SiteFacts& FactsOf(Site What)
{
	using K = SiteKind;
	static const SiteFacts List[] = {
		{"home", K::Work, 0, 24, 0, false, true}, {"5th Avenue", K::Street, 0, 24, EveryDay, false, false}, {"a bench on 5th Avenue", K::Street, 0, 24, EveryDay, false, false},
		{"the corner store", K::Shop, 7, 21, EveryDay, false, false}, {"the diner", K::Eat, 6, 21, EveryDay, false, false}, {"the burger place", K::Eat, 11, 21, EveryDay, false, false},
		{"the ice cream shop", K::Eat, 12, 21, EveryDay, false, false}, {"the bank", K::Errand, 9, 17, Weekdays, false, false}, {"the furniture store", K::Shop, 10, 18, MostDays, false, false},
		{"the thrift store", K::Shop, 10, 17, MostDays, false, false}, {"the clothing store", K::Shop, 10, 18, MostDays, false, false}, {"the gym", K::Fun, 8, 19, MostDays, false, false},
		{"the barbershop", K::Errand, 9, 17, Tue | Wed | Thu | Fri | Sat, false, false}, {"the pool hall", K::Fun, 14, 25, EveryDay, false, false}, {"the bar", K::Drink, 15, 26, EveryDay, false, false},
		{"the movie theater", K::Fun, 16, 24, EveryDay, false, false}, {"the arcade", K::Fun, 12, 21, EveryDay, false, false}, {"the antique shop", K::Shop, 10, 17, Tue | Wed | Thu | Fri | Sat, false, false},
		{"the jewelry store", K::Shop, 10, 17, Tue | Wed | Thu | Fri | Sat, false, false}, {"the flower shop", K::Shop, 9, 17, MostDays, false, false}, {"the record store", K::Shop, 11, 19, Tue | Wed | Thu | Fri | Sat, false, false},
		{"the bridal shop", K::Shop, 10, 17, Tue | Wed | Thu | Fri | Sat, false, false}, {"the hair salon", K::Errand, 9, 18, Tue | Wed | Thu | Fri | Sat, false, false}, {"the candy store", K::Shop, 11, 19, MostDays, false, false},
		{"the dentist's office", K::Errand, 8, 16, Weekdays, false, false}, {"the library", K::Quiet, 9, 18, MostDays, false, true}, {"the post office", K::Errand, 9, 17, MostDays, false, true},
		{"the courthouse", K::Work, 8, 17, Weekdays, true, false}, {"the hospital", K::Work, 0, 24, EveryDay, true, false}, {"the castings plant", K::Work, 6, 22, MostDays, true, false},
		{"the bowling alley", K::Fun, 12, 24, EveryDay, true, false}, {"the police station", K::Work, 0, 24, EveryDay, true, false}, {"the fire station", K::Work, 0, 24, EveryDay, true, false},
		{"the dairy farm", K::Work, 4, 20, EveryDay, true, false}, {"the cattle farm", K::Work, 6, 19, EveryDay, true, false}, {"the potato farm", K::Work, 6, 20, EveryDay, true, false},
		{"the lumber mill", K::Work, 6, 20, MostDays, true, false}, {"the logging camp", K::Work, 6, 19, MostDays, true, false}, {"the farm supply store", K::Shop, 8, 20, EveryDay, true, false},
		{"the technical college", K::Work, 8, 21, Weekdays, true, false}, {"the care home", K::Work, 0, 24, EveryDay, true, false}, {"church", K::Work, 9, 11, Sun, true, false},
		{"the high school", K::Work, 7, 16, Weekdays, true, false}, {"the motel bar", K::Drink, 16, 24, EveryDay, true, false},
		{"their own block", K::Work, 0, 24, EveryDay, true, true}, {"work", K::Work, 0, 24, EveryDay, true, true}};
	static_assert(sizeof(List) / sizeof(List[0]) == static_cast<size_t>(Site::Count), "one row for each Site");
	return List[static_cast<size_t>(What)];
}

const std::vector<Duty>& Duties()
{
	// Written by hand first. Then the jobs downtown needs somebody for, which go to people from the houses around it.
	// Everybody else has a Trade from the pool. See WorkplaceOf().
	static const std::vector<Duty> List = {
		{"store clerk", Site::Store, 7, 15, MostDays, 0, false}, {"store clerk", Site::Store, 15, 21, Wed | Thu | Fri | Sat, 0, false}, {"trainer", Site::Gym, 8, 19, MostDays, 0, false},
		{"patrol officer", Site::Street, 8, 18, EveryDay, 0, false}, {"patrol officer", Site::Street, 16, 26, EveryDay, 0, false}, {"night patrol officer", Site::Street, 0, 10, EveryDay, 0, false},
		{"nurse's aide", Site::CareHome, 6, 14, Weekdays, 0, false}, {"odd-job man", Site::Street, 10, 15, MostDays, 0, false}, {"bartender", Site::Motel, 16, 24, EveryDay, 0, false},
		{"errand runner", Site::Street, 13, 17, EveryDay, 0, false}, {"cook", Site::Diner, 5, 14, EveryDay, 0, false}, {"waitress", Site::Diner, 13, 21, EveryDay, 0, false},
		{"fry cook", Site::Burgers, 11, 21, MostDays, 0, false}, {"bank manager", Site::Bank, 9, 17, Weekdays, 0, false}, {"teller", Site::Bank, 9, 17, Weekdays, 0, false},
		{"furniture salesman", Site::Furniture, 10, 18, MostDays, 0, false}, {"thrift store manager", Site::Thrift, 10, 17, MostDays, 0, false}, {"shop owner", Site::Clothing, 10, 18, MostDays, 0, false},
		{"barber", Site::Barber, 9, 17, Tue | Wed | Thu | Fri | Sat, 0, false}, {"bartender", Site::PoolHall, 14, 25, EveryDay, 0, false}, {"bar owner", Site::Bar, 15, 26, EveryDay, 0, false},
		{"projectionist", Site::Movies, 16, 24, EveryDay, 0, false}, {"arcade attendant", Site::Arcade, 12, 21, EveryDay, 0, false}, {"antiques dealer", Site::Antiques, 10, 17, Tue | Wed | Thu | Fri | Sat, 0, false},
		{"jeweler", Site::Jewelry, 10, 17, Tue | Wed | Thu | Fri | Sat, 0, false}, {"florist", Site::Flowers, 9, 17, MostDays, 0, false}, {"record store owner", Site::Records, 11, 19, Tue | Wed | Thu | Fri | Sat, 0, false},
		{"seamstress", Site::Bridal, 10, 17, Tue | Wed | Thu | Fri | Sat, 0, false}, {"hairdresser", Site::Salon, 9, 18, Tue | Wed | Thu | Fri | Sat, 0, false}, {"dentist", Site::Dentist, 8, 16, Weekdays, 0, false},
		{"librarian", Site::Library, 9, 18, MostDays, 0, false}, {"mail carrier", Site::Street, 9, 16, MostDays, 0, false}, {"public defender", Site::Courthouse, 8, 17, Weekdays, 0, false},
		{"reporter", Site::Street, 10, 17, Weekdays, 0, false}, {"pastor", Site::Church, 8, 12, EveryDay, 0, false}, {"dairy farmer", Site::DairyFarm, 4, 8, EveryDay, 0, false},
		{"plant foreman", Site::Plant, 7, 16, Weekdays, 0, false}, {"bowling alley manager", Site::Lanes, 12, 21, MostDays, 0, false}, {"charge nurse", Site::Hospital, 7, 17, Mon | Tue | Thu | Fri, 0, false},
		{"paramedic", Site::Hospital, 18, 30, Mon | Wed | Fri | Sun, 0, false},

		{"candy store clerk", Site::Candy, 11, 19, MostDays, 1, true}, {"ice cream server", Site::IceCream, 12, 21, Wed | Thu | Fri | Sat | Sun, 1, true}, {"weekend cook", Site::Burgers, 11, 21, Sun, 1, true},
		{"ice cream server", Site::IceCream, 12, 21, Mon | Tue, 1, false}, {"cashier", Site::Burgers, 11, 19, Weekdays, 1, false}, {"usher", Site::Movies, 17, 23, Thu | Fri | Sat | Sun, 1, false},
		{"stock clerk", Site::Store, 9, 17, Weekdays, 1, false}, {"lane attendant", Site::Lanes, 14, 22, Wed | Thu | Fri | Sat | Sun, 1, false}};
	return List;
}

const std::vector<Stand>& Stands()
{
	static const std::vector<Stand> List = {
#define TOWN_STANDS
#include "TownPaths.inl"
#undef TOWN_STANDS
	};
	return List;
}

int DayOfWeek(int Hour) { return ((DayOf(Hour) % 7) + 7) % 7; }
const char* DayName(int Hour)
{
	static const char* const Names[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
	return Names[DayOfWeek(Hour)];
}
std::string HourWord(int HourOfDay)
{
	const int Plain = ((HourOfDay % 24) + 24) % 24;
	if (Plain == 0) { return "midnight"; }
	if (Plain == 12) { return "noon"; }
	return std::to_string(Plain % 12) + (Plain < 12 ? " in the morning" : Plain < 18 ? " in the afternoon" : Plain < 22 ? " in the evening" : " at night");
}

// The day of one person, from the clock alone. Asking twice about the same hour gives the same answer.
namespace
{
// Somewhere to go when the time is their own. Site::Street when there is nothing better.
Plan FreeTime(const Npc& Person, int Hour)
{
	const int HourOfDay = Hour - DayOf(Hour) * 24;
	const unsigned Pull = Whim(Person.Id, Hour / 2, 6) % 100;
	SiteKind Want = SiteKind::Street;
	if (HourOfDay < 9) { Want = Pull < 75 ? SiteKind::Eat : SiteKind::Street; }
	else if (HourOfDay < 12) { Want = Pull < 35 ? SiteKind::Shop : Pull < 60 ? SiteKind::Errand : Pull < 72 ? SiteKind::Eat : Pull < 82 ? SiteKind::Quiet : SiteKind::Street; }
	else if (HourOfDay < 14) { Want = Pull < 55 ? SiteKind::Eat : Pull < 75 ? SiteKind::Shop : Pull < 85 ? SiteKind::Errand : SiteKind::Street; }
	else if (HourOfDay < 17) { Want = Pull < 40 ? SiteKind::Shop : Pull < 55 ? SiteKind::Fun : Pull < 65 ? SiteKind::Quiet : Pull < 75 ? SiteKind::Errand : SiteKind::Street; }
	else if (HourOfDay < 19) { Want = Pull < 55 ? SiteKind::Eat : Pull < 70 ? SiteKind::Fun : Pull < 85 ? SiteKind::Drink : SiteKind::Street; }
	else { Want = Pull < 45 ? SiteKind::Drink : Pull < 85 ? SiteKind::Fun : SiteKind::Street; }
	Plan Out;
	Out.At = Want == SiteKind::Street ? Site::Street : PlaceFor(Person, Want, Hour);
	if (Out.At == Site::Street && Pull % 3 == 0 && HourOfDay >= 9 && HourOfDay < 20) { Out.At = Site::Bench; }
	Out.What = Out.At == Site::Bench ? Doing::Sitting : Out.At == Site::Street ? Doing::Strolling : DoingAt(FactsOf(Out.At).Kind);
	return Out;
}

// Somebody rolled from the pool keeps the hours of their trade. Two days a week are their own, and some evenings they go out, some more than others.
Plan PoolPlan(const Npc& Person, int Hour, bool bCold)
{
	const TradeFacts& Trade = Trades()[static_cast<size_t>(Person.Trade)];
	const Site Work = WorkplaceOf(Person.Trade);
	const unsigned Days = FactsOf(Work).Days;
	const int Today = DayOf(Hour), HourOfDay = Hour - Today * 24, Day = DayOf(Hour + 18), Awake = Hour + 18 - Day * 24; // a day runs from six to six
	const bool bNights = Trade.Leaves > Trade.Returns;
	const bool bDayOff = !bNights && Work != Site::Home && (!Falls(Days, Today) || (static_cast<unsigned>(Today + 7) + Whim(Person.Id, 0, 20)) % 7 < (Days == Weekdays ? 1u : 2u));
	const int Leaves = bDayOff ? 9 : Trade.Leaves, Returns = bDayOff ? 18 : Trade.Returns;
	const bool bErrands = Work == Site::Home && HourOfDay >= 14 && HourOfDay < 18 && Whim(Person.Id, Hour / 2, 23) % 100 < 60; // nobody is waiting for them, so they get out in the afternoon too
	const bool bShift = bErrands || (bNights ? HourOfDay >= Leaves || HourOfDay < Returns : HourOfDay >= Leaves && HourOfDay < Returns);
	const float Roams = LeanOf(Person, Bent::Roams);
	const int GoesOut = 11 + static_cast<int>(Whim(Person.Id, Day, 26) % 4u); // somewhere between five and eight
	const bool bEvening = !bNights && static_cast<float>(Whim(Person.Id, Day, 21) % 1000u) < 450.f * Roams && Awake >= GoesOut && Awake < GoesOut + (Roams > 1.f ? 5 : 3); // a walk after supper, or a night out
	Plan Out;
	if (Person.House < 0) { Out.What = Doing::Strolling; Out.At = Site::Block; return Out; } // new here, and living out of a suitcase
	if (!bShift && !bEvening)
	{
		const bool bOwl = HasQuirk(Person, Quirk::NightOwl) && Trade.Leaves >= 9;
		const int Bed = std::max(20, std::min(23, Trade.Leaves + 24 - SleepHours)); // farmers turn in early
		const bool bAsleep = bNights ? HourOfDay >= Returns + 1 && HourOfDay < 15 : bOwl ? HourOfDay >= 2 && HourOfDay < 8 : HourOfDay >= Bed || HourOfDay < 6;
		Out.What = bAsleep ? Doing::Sleeping : Doing::AtHome;
		return Out;
	}
	const bool bLocal = WalksDowntown(Person);
	if (bShift && !bDayOff && Work != Site::Home)
	{
		// The first hour they are on their way there, and the last hour on their way home.
		const bool bOnTheWay = HourOfDay == Leaves || HourOfDay == (Returns + 23) % 24;
		// Plumbers and mail carriers work where people live. Everybody else gets out for lunch, some at twelve and some at one.
		if (!bOnTheWay && Work == Site::Block) { Out.What = Doing::Working; Out.At = bLocal ? Site::Street : Site::Block; Out.Until = Returns; return Out; }
		if (!bNights && HourOfDay == 12 + static_cast<int>(Whim(Person.Id, 0, 24) % 2) && Whim(Person.Id, Today, 25) % 100 < 70)
		{
			Out.What = Doing::Strolling;
			Out.At = bLocal ? Site::Street : Site::Block;
			return Out;
		}
		Out.What = bOnTheWay ? Doing::Commuting : Work == Site::College ? Doing::Studying : Doing::Working;
		Out.At = !bOnTheWay ? Work : bLocal ? Site::Street : Site::Block;
		Out.Until = Returns;
		return Out;
	}
	// People from further away mostly stay around their own block.
	const bool bInTown = bLocal || Whim(Person.Id, Hour / 3, 22) % 100 < 30;
	if (bInTown) { Out = FreeTime(Person, Hour); if (!(bCold && Out.At == Site::Bench)) { return Out; } }
	Out = Plan();
	Out.What = Doing::Strolling;
	Out.At = bInTown ? Site::Street : Site::Block;
	return Out;
}
}

Site WorkplaceOf(int Trade)
{
	// In the order of Trades() in TownPool.cpp.
	static const Site List[] = {Site::Plant, Site::Plant, Site::Hospital, Site::Hospital, Site::Block, Site::School, Site::Elsewhere, Site::Diner, Site::Elsewhere, Site::Bank, Site::Bank, Site::Courthouse, Site::Elsewhere, Site::LoggingCamp,
		Site::LumberMill, Site::DairyFarm, Site::PotatoFarm, Site::Block, Site::Block, Site::Block, Site::Elsewhere, Site::Salon, Site::Block, Site::Elsewhere, Site::Dentist, Site::Hospital, Site::Elsewhere, Site::Block,
		Site::Block, Site::Home, Site::Block, Site::School, Site::Bar, Site::Elsewhere, Site::College, Site::Home, Site::Home, Site::Home, Site::Home, Site::Home, Site::Home, Site::Elsewhere};
	if (Trade < 0) { return Site::Home; }
	return static_cast<size_t>(Trade) < sizeof(List) / sizeof(List[0]) ? List[Trade] : Site::Elsewhere; // a new trade works out of sight until it gets a place here
}
bool IsWritten(const Npc& Person) { return Person.Trade < 0 && Person.Aim < 0 && !Person.Lines.empty() && Person.Job != Role::Soldier; }
bool WalksDowntown(const Npc& Person) { return Person.Lodger || Person.Duty >= 0 || IsWritten(Person) || WayHome(Person.House) != nullptr; }

Plan Sim::UsualPlan(const Npc& Person, int Hour) const
{
	Plan Out = OrdinaryPlan(Person, Hour);
	UnrestPlan(Person, Hour, Out);
	return Out;
}

Plan Sim::OrdinaryPlan(const Npc& Person, int Hour) const
{
	Plan Out;
	const bool bAway = Person.Where == Place::Jail || Person.Where == Place::Prison || Person.HeldBy != Nobody || !IsAround(Person);
	if (bAway) { Out.What = Doing::Held; return Out; }
	const bool bRoofless = Person.House < 0 && !Person.Lodger;
	const bool bCold = TemperatureAt(Hour) < 20;
	const Site Bed = Person.Lodger ? Site::Motel : !bRoofless ? Site::Home : bCold ? Site::Church : Site::Bench; // the church opens its basement on cold nights
	const auto Set = [&Out](Doing What, Site At) { Out.What = What; Out.At = At; };
	const auto GoHome = [&]() { if (bRoofless) { Set(Doing::Sitting, Bed); } else { Set(Doing::AtHome, Bed); } };
	if (Hour < Person.StayIn)
	{
		if (Person.Where == Place::Motel && !Person.Lodger) { Set(Doing::Hiding, Site::Motel); } else { GoHome(); }
		return Out;
	}

	const Duty* Job = DutyOf(Person);
	if (Person.Trade >= 0 && !Job) { return PoolPlan(Person, Hour, bCold); }
	const int Day = DayOf(Hour), HourOfDay = Hour - Day * 24;
	for (const Habit& Own : Habits)
	{
		const bool bToday = Falls(Own.Days, Day) && HourOfDay >= Own.From && HourOfDay < Own.To;
		const bool bPastMidnight = Falls(Own.Days, Day - 1) && HourOfDay + 24 < Own.To;
		if ((!bToday && !bPastMidnight) || Person.Name != Own.Who || (Own.What == Doing::Working && !Job)) { continue; }
		if (bCold && Own.At == Site::Bench) { GoHome(); return Out; }
		Set(Own.What, Own.At);
		Out.Until = Own.To % 24;
		return Out;
	}
	if (Job)
	{
		if (const int Left = ShiftLeft(*Job, Hour))
		{
			Set(Doing::Working, Job->At);
			Out.Until = (HourOfDay + Left) % 24;
			return Out;
		}
	}
	if (SleepsNow(Person, Hour)) { Set(Doing::Sleeping, Bed); return Out; }

	// Time of their own. Every two hours they feel like something else.
	const unsigned Mood = Whim(Person.Id, Hour / 2, 5) % 100;
	if (Falls(Sun, Day) && HourOfDay >= 9 && HourOfDay < 11 && Whim(Person.Id, 0, 7) % 100 < 40) { Set(Doing::Praying, Site::Church); return Out; }
	const unsigned Outgoing = static_cast<unsigned>((HourOfDay < 9 ? 25.f : HourOfDay < 17 ? 62.f : HourOfDay < 22 ? 50.f : 15.f) * std::min(1.5f, LeanOf(Person, Bent::Roams)));
	if (Mood >= (bCold ? Outgoing * 2 / 3 : Outgoing)) { GoHome(); return Out; }
	Out = FreeTime(Person, Hour);
	if (bCold && (Out.At == Site::Street || Out.At == Site::Bench)) { GoHome(); }
	return Out;
}

// Who stands where this hour. Staff first, because a shop with nobody in it is shut.
void Sim::SettlePlans(bool bNewOnly)
{
	std::set<int> Taken;
	std::set<Site> Staffed;
	std::vector<const Npc*> Visitors;
	const auto StandFor = [&Taken](Site At, bool bStaff)
	{
		for (size_t Index = 0; Index < Stands().size(); ++Index) { const Stand& Next = Stands()[Index]; if (Next.At == At && Next.Staff == bStaff && Taken.insert(static_cast<int>(Index)).second) { return static_cast<int>(Index); } }
		return -1;
	};
	if (!bNewOnly) { HourPlans.clear(); }
	for (const auto& Next : HourPlans)
	{
		if (Next.second.Stand >= 0) { Taken.insert(Next.second.Stand); }
		if (Next.second.What == Doing::Working) { Staffed.insert(Next.second.At); }
	}
	for (const Npc& Person : People)
	{
		if (!IsAround(Person) || HourPlans.count(Person.Id)) { continue; }
		const bool bOut = IsOut(Person.Id);
		Plan Now = UsualPlan(Person, bOut ? Person.DownSince : Clock);
		if (Now.What == Doing::Working && !bOut) { Now.Stand = StandFor(Now.At, true); Staffed.insert(Now.At); }
		HourPlans[Person.Id] = Now;
		const bool bNowhere = Now.At == Site::Home || Now.At == Site::Street || Now.At == Site::Block || (Now.At == Site::Motel && Now.What != Doing::Drinking);
		if (Now.What != Doing::Working && Now.What != Doing::Studying && Now.What != Doing::Held && !bNowhere) { Visitors.push_back(&Person); }
	}
	for (const Npc* Person : Visitors)
	{
		Plan& Now = HourPlans[Person->Id];
		const SiteFacts& Facts = FactsOf(Now.At);
		const bool bShut = !Facts.Far && !Facts.Inside && Now.At != Site::Bench && !Staffed.count(Now.At);
		if (!bShut) { Now.Stand = StandFor(Now.At, false); }
		if (Now.Stand >= 0 || (Facts.Inside && !bShut) || Facts.Far) { continue; }
		Now = Plan(); // shut, or full: they go for a walk instead
		Now.What = Doing::Strolling;
		Now.At = Site::Street;
	}
}

Plan Sim::PlanOf(PersonId NpcId) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person) { return Plan(); }
	const Plan Usual = UsualPlan(*Person, IsOut(NpcId) ? Person->DownSince : Clock);
	const auto Settled = HourPlans.find(NpcId);
	// Being taken, freed or arrested changes things between two hours.
	if (Settled == HourPlans.end() || (Settled->second.What == Doing::Held) != (Usual.What == Doing::Held)) { return Usual; }
	return Settled->second;
}

bool Sim::IsOpen(Site What) const
{
	const SiteFacts& Facts = FactsOf(What);
	if (!IsGuestHour(Facts, Clock)) { return false; }
	if (Facts.Far || Facts.Inside || Facts.Kind == SiteKind::Street) { return true; }
	return std::any_of(HourPlans.begin(), HourPlans.end(), [What](const std::pair<const PersonId, Plan>& Next) { return Next.second.At == What && Next.second.What == Doing::Working; });
}

bool Sim::IsHome(PersonId NpcId) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person || !Person->Alive || Person->House < 0 || Person->HeldBy != Nobody || Person->Where != Place::City) { return false; }
	const Plan Now = UsualPlan(*Person, IsOut(NpcId) ? Person->DownSince : Clock); // knocked out, they stay wherever they fell
	return Now.What == Doing::AtHome || Now.What == Doing::Sleeping;
}
bool Sim::IsSleeping(PersonId NpcId) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person || !Person->Alive) { return false; }
	if (IsOut(NpcId)) { return true; } // knocked out is asleep, as far as anybody else can tell
	return Clock >= Person->AwakeUntil && UsualPlan(*Person, Clock).What == Doing::Sleeping && (Person->House < 0 || Person->Where == Place::City);
}

std::string Sim::JobText(PersonId NpcId) const
{
	const Npc* Person = FindNpc(NpcId);
	const Duty* Job = Person ? DutyOf(*Person) : nullptr;
	if (!Job) { return std::string(); }
	if (Job->At == Site::Street || std::strstr(Job->Title, "store") || std::strstr(Job->Title, "bank") || std::strstr(Job->Title, "bar owner") || std::strstr(Job->Title, "bowling")) { return Job->Title; }
	return std::string(Job->Title) + " at " + FactsOf(Job->At).Name;
}
std::string Sim::PlanText(PersonId NpcId) const
{
	static const char* const Verbs[] = {"asleep", "at home", "keeping out of sight at", "working at", "eating at", "shopping at", "having a drink at", "having some fun at", "reading at", "running an errand at", "at", "in class at", "out for a walk on", "sitting on", "locked up", "on the way to or from work", "on guard at", "marching on"};
	static_assert(sizeof(Verbs) / sizeof(Verbs[0]) == static_cast<size_t>(Doing::Count), "one for everything people do");
	const Plan Now = PlanOf(NpcId);
	const std::string Verb = Verbs[static_cast<int>(Now.What)];
	if (Now.What == Doing::Sleeping || Now.What == Doing::AtHome || Now.What == Doing::Held || Now.What == Doing::Commuting) { return Verb; }
	if (Now.What == Doing::Guarding) { const int Post = GuardPost(NpcId); return Verb + " " + (Post < 0 ? "the police station" : PostPlaces()[static_cast<size_t>(Post)].Name); }
	if (Now.What == Doing::Working && Now.At == Site::Street) { return "working, out on 5th Avenue"; }
	if (Now.At == Site::Elsewhere) { return "at work"; }
	if (Now.What == Doing::Working && Now.At == Site::Block) { return "working, a few doors from home"; }
	if (Now.At == Site::Block) { return "out for a walk around the block"; }
	return Verb + " " + FactsOf(Now.At).Name;
}

// People from the houses around downtown take the jobs it needs somebody for. The rest keep the trade they were rolled with.
void Sim::GiveDuty(PersonId NpcId)
{
	Npc* Person = FindNpc(NpcId);
	if (!Person || Person->Duty != NoDuty) { return; }
	Person->Duty = Jobless;
	const auto Holders = [this](size_t Index) { return static_cast<int>(std::count_if(People.begin(), People.end(), [Index](const Npc& Other) { return IsAround(Other) && Other.Duty == static_cast<int>(Index); })); };
	const auto Take = [Person](size_t Index) { Person->Duty = static_cast<int>(Index); Person->Trade = -1; };
	if (Person->Job != Role::Civilian) // somebody new in town, taking over from whoever is gone
	{
		const char* const Wanted = Person->Job == Role::Cop ? "patrol officer" : Person->Job == Role::Clerk ? "store clerk" : "";
		for (size_t Index = 0; Index < Duties().size(); ++Index) { if (std::strstr(Duties()[Index].Title, Wanted) && *Wanted && Holders(Index) == 0) { Take(Index); return; } }
		return;
	}
	if (Person->Trade < 0 || Person->Age >= Retired || !WayHome(Person->House)) { return; }
	std::vector<size_t> Open;
	for (size_t Index = 0; Index < Duties().size(); ++Index)
	{
		if (Duties()[Index].Room <= Holders(Index)) { continue; }
		if (Duties()[Index].Must) { Take(Index); return; }
		Open.push_back(Index);
	}
	if (!Open.empty() && Whim(Person->House, NpcId, 8) % 100 < 40) { Take(Open[Whim(Person->House, NpcId, 9) % Open.size()]); }
}

// What an hour does to somebody depends on how they spend it.
void Sim::LiveAnHour(Npc& Person)
{
	float* Needs = Person.Needs;
	const auto Change = [Needs](Need What, float By) { float& Level = Needs[static_cast<int>(What)]; Level = std::max(0.f, std::min(1.f, Level + By)); };
	const auto Level = [Needs](Need What) { return Needs[static_cast<int>(What)]; };
	const Plan Now = UsualPlan(Person, Clock);
	const bool bAsleep = Now.What == Doing::Sleeping;
	Change(Need::Money, 0.02f * LeanOf(Person, Bent::Spends));
	Change(Need::Food, (bAsleep ? 0.03f : 0.08f) * LeanOf(Person, Bent::Hungry));
	Change(Need::Company, (bAsleep ? 0.01f : 0.04f) * LeanOf(Person, Bent::Lonely));
	Change(Need::Safety, -0.03f);
	switch (Now.What)
	{
	case Doing::Working: Change(Need::Money, -0.07f); Change(Need::Company, -0.03f); break;
	case Doing::Eating: Change(Need::Food, -1.f); Change(Need::Money, 0.03f); Change(Need::Company, -0.1f); break;
	case Doing::Shopping: case Doing::Errand: Change(Need::Money, 0.04f); break;
	case Doing::Drinking: case Doing::HavingFun: Change(Need::Company, -0.3f); Change(Need::Money, 0.03f); break;
	case Doing::Marching: Change(Need::Company, -0.3f); break;
	case Doing::Praying: Change(Need::Company, -0.4f); Change(Need::Safety, -0.05f); break;
	default: break;
	}

	const int Worst = static_cast<int>(std::max_element(Needs, Needs + static_cast<int>(Need::Count)) - Needs);
	if (Needs[Worst] < 0.5f) // life is fine: chase the dream. Bigger ones take longer, and some people never sit still
	{
		// The ones written by hand take a week or take months, so there is always news.
		static const float Paces[] = {0.010f, 0.007f, 0.004f, 0.002f, 0.001f};
		const float Pace = Person.Aim >= 0 ? 0.01f / static_cast<float>(Aims()[static_cast<size_t>(Person.Aim)].Size) : Paces[Whim(Person.Id, 0, 12) % 5];
		Person.GoalProgress = std::min(1.f, Person.GoalProgress + Pace * LeanOf(Person, Bent::Strives));
	}
	else if (Worst == static_cast<int>(Need::Food)) { if (!bAsleep) { Change(Need::Food, -1.f); Change(Need::Money, 0.05f); } } // whatever is at hand
	else if (Worst == static_cast<int>(Need::Money)) { Change(Need::Money, -0.2f); }
	else if (Worst == static_cast<int>(Need::Company)) { Change(Need::Company, -0.2f); }

	// Saved with four decimals, so keep to three. Then a loaded town goes on exactly as it would have.
	const auto Tidy = [](float& Value) { Value = std::round(Value * 1000.f) / 1000.f; };
	for (int Index = 0; Index < static_cast<int>(Need::Count); ++Index) { Tidy(Needs[Index]); }
	Tidy(Person.GoalProgress);

	// Scared people stay behind a locked door in the evening. The most frightened get out of town for the night.
	const bool bFree = Now.What != Doing::Held && !IsLaw(Person) && Now.What != Doing::Working;
	const int Morning = (DayOf(Clock) + (Clock % 24 >= 7 ? 1 : 0)) * 24 + 7;
	if (bFree && Clock >= Person.StayIn && Level(Need::Safety) > 0.7f && Roll() < 0.3f)
	{
		Person.StayIn = Morning;
		if (Person.Where == Place::City) { Person.Where = Place::Motel; }
	}
	else if (bFree && Clock >= Person.StayIn && Level(Need::Safety) > 0.5f && (Clock % 24 >= 17 || Clock % 24 < 5)) { Person.StayIn = Morning; }

	// The motel is on the edge of town, so it counts as a place of its own.
	if (Person.Where != Place::City && Person.Where != Place::Motel) { return; }
	Person.Where = UsualPlan(Person, Clock).At == Site::Motel ? Place::Motel : Place::City;
}

// News travels when two people are in the same room, so a story reaches the bartender long before it reaches the night nurse.
void Sim::Mingle()
{
	std::map<std::pair<int, int>, std::vector<PersonId>> Rooms;
	for (const Npc& Person : People)
	{
		if (!IsAround(Person) || Person.HeldBy != Nobody) { continue; }
		const Plan Now = PlanOf(Person.Id);
		if (Now.What == Doing::Sleeping || Now.What == Doing::Hiding) { continue; }
		const int Room = Now.What == Doing::Held ? 0 : Now.At == Site::Home ? 1000 + Person.House : Now.At == Site::Motel && Now.What == Doing::AtHome ? -Person.Id : Now.At == Site::Elsewhere ? -Person.Id : static_cast<int>(Now.At == Site::Bench || Now.At == Site::Block ? Site::Street : Now.At);
		Rooms[{static_cast<int>(Person.Where), Room}].push_back(Person.Id);
	}
	for (const auto& Room : Rooms)
	{
		const int Count = static_cast<int>(Room.second.size());
		if (Count < 2) { continue; }
		for (int Chat = 0; Chat < 1 + Count / 5; ++Chat)
		{
			if (Roll() < 0.4f) { continue; } // they talked about the weather
			const int A = std::min(Count - 1, static_cast<int>(Roll() * static_cast<float>(Count)));
			const int B = std::min(Count - 1, static_cast<int>(Roll() * static_cast<float>(Count)));
			// Some people never tell. Others can't stop.
			const float Talkative = LeanOf(*FindNpc(Room.second[static_cast<size_t>(A)]), Bent::Gossips);
			for (int More = 0; More < static_cast<int>(std::ceil(Talkative - 0.5f)); ++More) { Gossip(Room.second[static_cast<size_t>(A)], Room.second[static_cast<size_t>((B + More) % Count)]); }
		}
	}
}

// Walking

std::vector<int> HousesNearby()
{
	std::vector<int> Out;
	for (const DoorWay& Next : DoorWays()) { Out.push_back(Next.House); }
	return Out;
}
bool HasBody(const Plan& Of)
{
	if (Of.What == Doing::Held || Of.At == Site::Home || (Of.What == Doing::Sleeping && Of.At != Site::Bench)) { return false; }
	if (Of.At == Site::Motel) { return Of.Stand >= 0 && (Of.What == Doing::Working || Of.What == Doing::Drinking); } // the rest are in their rooms, or at a table in the back
	return !FactsOf(Of.At).Inside && (Of.At == Site::Street || Of.Stand >= 0);
}

std::vector<GroundPoint> WayTo(const Plan& Of, const Npc& Who)
{
	const auto Edge = [](bool bWest) { return std::vector<GroundPoint>{{bWest ? WestEnd : EastEnd, SouthWalk}}; };
	if (Of.At == Site::Home || Of.What == Doing::Held)
	{
		const std::vector<GroundPoint>* Way = WayHome(Who.House);
		return Way ? *Way : Edge(Who.Id % 2 == 0);
	}
	if (Of.At == Site::Street) { return {BeatSpot(Who.Id, 0)}; }
	const Stand* Place = nullptr;
	if (Of.Stand >= 0 && Of.Stand < static_cast<int>(Stands().size())) { Place = &Stands()[static_cast<size_t>(Of.Stand)]; }
	else { for (const Stand& Next : Stands()) { if (Next.At == Of.At) { Place = &Next; break; } } }
	if (!Place) { return Edge(false); }
	return FactsOf(Of.At).Far ? Edge(Place->Way.front().X < 0.f) : Place->Way;
}

GroundPoint BeatSpot(PersonId Who, int Leg)
{
	// Up one side of the street and down the other, with a pause every so often.
	const unsigned Turn = Whim(Who, Leg, 10);
	GroundPoint Out;
	Out.X = -17500.f + static_cast<float>(Turn % 1000u) * 29.f;
	Out.Y = (Whim(Who, Leg / 3, 11) & 1u) ? SouthWalk : NorthWalk;
	return Out;
}

void Walker::PutAt(const std::vector<GroundPoint>& InWay)
{
	Trail = InWay;
	Street = Door = 0;
	Next = Trail.size();
	if (!Trail.empty()) { Last = Trail.back(); }
}
void Walker::Reached()
{
	if (IsDone()) { return; }
	Last = Trail[Next++];
}
void Walker::Go(GroundPoint At, const std::vector<GroundPoint>& InWay, int Lane)
{
	std::vector<GroundPoint> Fresh;
	if (Next < Street) { Fresh.assign(Trail.begin() + static_cast<std::ptrdiff_t>(Next), Trail.begin() + static_cast<std::ptrdiff_t>(Street)); } // still on the way out of somewhere
	else if (Next > Door) { Fresh.assign(Trail.rend() - static_cast<std::ptrdiff_t>(Next), Trail.rend() - static_cast<std::ptrdiff_t>(Door)); } // back out the way they came
	const size_t Outside = Fresh.size();
	if (InWay.empty()) { Trail = Fresh; Next = 0; Street = Door = Outside; return; }

	static const float Crossings[] = {
#define TOWN_CROSSINGS
#include "TownPaths.inl"
#undef TOWN_CROSSINGS
	};
	const float Shift = static_cast<float>(((Lane % 7) + 7) % 7 - 3) * LaneWidth;
	const GroundPoint From = Fresh.empty() ? At : Fresh.back(), To = InWay.front();
	const float Middle = (SouthWalk + NorthWalk) / 2.f;
	const bool bSouth = From.Y > Middle, bToSouth = To.Y > Middle;
	const float Side = (bSouth ? SouthWalk : NorthWalk) + Shift, ToSide = (bToSouth ? SouthWalk : NorthWalk) + Shift;
	const auto Along = [&Fresh](GroundPoint Goal) // in short steps, so somebody nobody is watching can skip ahead
	{
		if (Fresh.empty()) { Fresh.push_back(Goal); return; }
		const GroundPoint Start = Fresh.back();
		const int Steps = std::max(1, static_cast<int>(std::ceil(Between(Start, Goal) / LongestStep)));
		for (int Step = 1; Step <= Steps; ++Step) { const float Part = static_cast<float>(Step) / static_cast<float>(Steps); Fresh.push_back({Start.X + (Goal.X - Start.X) * Part, Start.Y + (Goal.Y - Start.Y) * Part}); }
	};
	Along({From.X, Side});
	if (bSouth != bToSouth)
	{
		float Best = Crossings[0];
		for (const float Next2 : Crossings) { if (std::fabs(From.X - Next2) + std::fabs(To.X - Next2) < std::fabs(From.X - Best) + std::fabs(To.X - Best)) { Best = Next2; } }
		Along({Best, Side});
		Along({Best, ToSide});
	}
	Along({To.X, ToSide});
	const size_t Arrive = Fresh.size();
	Fresh.insert(Fresh.end(), InWay.begin(), InWay.end());
	Trail = Fresh;
	Next = 0;
	Street = Outside;
	Door = Arrive;
}
}
