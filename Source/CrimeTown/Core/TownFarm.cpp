// A farm of your own: rent the land, buy animals or seed, keep up with the chores, and sell what it makes.
// Working one for wages is a normal job; see TownWork.cpp. Prices start from Wisconsin's, bent so that a small herd is worth keeping.
#include "TownSim.h"
#include "TownDice.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int FirstFarmWork = 10;     // index into Workplaces(), in the order of FarmKind
constexpr int DownPayment = 600;
constexpr int MilkMoney = 22;         // for one cow, each milking
constexpr int ReadyWeight = 1100;     // pounds
constexpr int CalfWeight = 600;
constexpr float PlotMoney = 42.f * 15.5f; // a tenth of an acre: 42 hundredweight at $15.50
constexpr int HoursBetween[static_cast<int>(FarmKind::Count)][3] = {{10, 18, 18}, {18, 60, 0}, {0, 18, 0}};

std::string Funds(int Amount) { return "$" + std::to_string(Amount); }
int BeefCents(int Hour) { return 165 + static_cast<int>(Luck::Scramble(Hour / (7 * 24), 0, 700) % 51u); } // a pound, new every week
int& LastOf(Farm& Of, int Chore) { return Chore == 0 ? (Of.Kind == static_cast<int>(FarmKind::Dairy) ? Of.Milked : Of.Fed) : Chore == 1 ? (Of.Kind == static_cast<int>(FarmKind::Dairy) ? Of.Fed : Of.Cleaned) : Of.Cleaned; }
}

const FarmFacts& FactsOf(FarmKind What)
{
	static const FarmFacts List[] = {
		{"dairy farm", "a milk cow", "cows", 900, 12, 12, 30, -165000.f, -133000.f, 7000.f, {Task::MilkCows, Task::MixFeed, Task::MuckOut}},
		{"cattle farm", "a feeder calf", "steers", 1300, 10, 22, 25, -49500.f, -213000.f, 8000.f, {Task::CountHerd, Task::MendFence, Task::LoadTrailer}},
		{"potato farm", "seed for a tenth of an acre", "plots", 240, 10, 0, 20, -188500.f, -97500.f, 8000.f, {Task::PlantRows, Task::PlantRows, Task::GradePotatoes}}};
	return List[static_cast<int>(What)];
}

void Sim::FarmChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	const int Kind = Here.Work - FirstFarmWork;
	if (Who.Inside != -1 || Kind < 0 || Kind >= static_cast<int>(FarmKind::Count)) { return; }
	const auto Offer = [&Out](Act What, int Extra, const std::string& Label) { Choice Next; Next.What = What; Next.Extra = Extra; Next.Label = Label; Out.push_back(Next); };
	const FarmFacts& Facts = FactsOf(static_cast<FarmKind>(Kind));
	const auto Mine = std::find_if(Who.Farms.begin(), Who.Farms.end(), [Kind](const Farm& Of) { return Of.Kind == Kind; });
	if (Mine == Who.Farms.end())
	{
		Offer(Act::LeaseFarm, Kind, "Rent part of this farm for yourself (" + Funds(DownPayment) + " now, " + Funds(Facts.Lease) + " a day)");
		return;
	}
	const bool bPotatoes = Kind == static_cast<int>(FarmKind::Potatoes), bBeef = Kind == static_cast<int>(FarmKind::Beef);
	Farm Of = *Mine;
	const auto Ready = [&](int Chore) { return Clock - LastOf(Of, Chore) >= HoursBetween[Kind][Chore]; };
	const auto Chore = [&](int Number, const std::string& Label) { Offer(Act::FarmChore, Kind * 10 + Number, Label); };
	if (bPotatoes)
	{
		if (Of.Stock > 0 && Of.Weight == 0) { Chore(0, "Plant your " + std::to_string(Of.Stock) + (Of.Stock == 1 ? " plot" : " plots")); }
		if (Of.Weight > 0 && Of.Weight < 100 && Ready(1)) { Chore(1, "Hill and water the rows"); }
		if (Of.Weight >= 100) { Chore(2, "Dig up and sort your potatoes"); }
	}
	else if (Of.Stock > 0)
	{
		const std::string Feed = " (feed costs " + Funds(Facts.Feed * Of.Stock) + ")";
		if (Ready(0)) { Chore(0, bBeef ? "Count and feed the herd" + Feed : "Milk your " + std::to_string(Of.Stock) + (Of.Stock == 1 ? " cow" : " cows")); }
		if (Ready(1)) { Chore(1, bBeef ? std::string("Mend the fence") : "Feed the cows" + Feed); }
		if (!bBeef && Ready(2)) { Chore(2, "Clean the barn"); }
		if (bBeef && Of.Weight >= ReadyWeight) { Chore(2, "Load your steers for market (about " + Funds(Of.Stock * Of.Weight * BeefCents(Clock) / 100) + ")"); }
		if (!bBeef) { Offer(Act::SellStock, Kind, "Sell a cow (" + Funds(Facts.Price * 6 / 10) + ")"); }
	}
	const Season Now = SeasonAt(Clock);
	const bool bBuys = Of.Stock < Facts.Most && (!bPotatoes || (Of.Weight == 0 && (Now == Season::Spring || Now == Season::Summer)));
	if (bBuys)
	{
		Offer(Act::BuyStock, Kind + 10, std::string("Buy ") + Facts.One + " (" + Funds(Facts.Price) + ")");
		const int Many = std::min(Facts.Most - Of.Stock, (Who.Carried + Who.Stashed) / Facts.Price);
		if (Many > 1) { Offer(Act::BuyStock, Kind + 10 * Many, "Buy " + std::to_string(Many) + " more " + Facts.Many + " (" + Funds(Facts.Price * Many) + ")"); }
	}
	Offer(Act::EndLease, Kind, "Give the farm back");
}

std::string Sim::DoFarm(Player& Who, const Nearby& Here, Act What, int Extra)
{
	const int Kind = What == Act::FarmChore ? Extra / 10 : Extra % 10;
	const FarmFacts& Facts = FactsOf(static_cast<FarmKind>(Kind));
	const auto Mine = std::find_if(Who.Farms.begin(), Who.Farms.end(), [Kind](const Farm& Of) { return Of.Kind == Kind; });
	switch (What)
	{
	case Act::LeaseFarm:
	{
		if (!Pay(Who, DownPayment)) { return "The owner wants " + Funds(DownPayment) + " up front."; }
		Farm Fresh;
		Fresh.Kind = Kind;
		Fresh.Care = 70;
		Fresh.Fed = Fresh.Milked = Fresh.Cleaned = Clock - 24;
		Who.Farms.push_back(Fresh);
		return std::string("You have a corner of the ") + Facts.Name + " to yourself. It's " + Funds(Facts.Lease) + " a day, whether it earns or not.";
	}
	case Act::EndLease:
	{
		const bool bAnimals = Kind != static_cast<int>(FarmKind::Potatoes);
		const int Back = bAnimals ? Mine->Stock * Facts.Price / 2 : 0;
		Earn(Who, Back, true);
		Who.Farms.erase(Mine);
		return Back > 0 ? "The owner takes the place back, and the animals for " + Funds(Back) + "." : "The owner takes the place back.";
	}
	case Act::BuyStock:
	{
		const int Count = Extra / 10;
		if (!Pay(Who, Count * Facts.Price)) { return "You need " + Funds(Count * Facts.Price) + "."; }
		if (Mine->Stock == 0) { Mine->Fed = Mine->Cleaned = Mine->Milked = Clock - 18; }
		if (Kind == static_cast<int>(FarmKind::Beef)) { Mine->Weight = (Mine->Weight * Mine->Stock + CalfWeight * Count) / (Mine->Stock + Count); }
		Mine->Stock += Count;
		return Kind == static_cast<int>(FarmKind::Potatoes) ? "The seed is in the shed. Get it in the ground." : "They come down the ramp and look around. They'll need feeding every day.";
	}
	case Act::SellStock:
		--Mine->Stock;
		Earn(Who, Facts.Price * 6 / 10, true);
		return "The trailer takes one away. " + Funds(Facts.Price * 6 / 10) + ".";
	default:
	{
		const int Chore = Extra % 10;
		const bool bFeeds = Chore == (Kind == static_cast<int>(FarmKind::Dairy) ? 1 : 0) && Kind != static_cast<int>(FarmKind::Potatoes);
		if (bFeeds && !Pay(Who, Facts.Feed * Mine->Stock)) { return "You can't pay for the feed."; }
		BeginGame(Who, Facts.Chores[Chore], Here, FarmSubject + Extra);
		return std::string();
	}
	}
}

std::string Sim::FarmWorked(Player& Who, int Chore, float Quality)
{
	const int Kind = Chore / 10, Number = Chore % 10;
	const auto Mine = std::find_if(Who.Farms.begin(), Who.Farms.end(), [Kind](const Farm& Of) { return Of.Kind == Kind; });
	if (Mine == Who.Farms.end()) { return std::string(); }
	const float Skilled = (0.6f + 0.004f * static_cast<float>(Mine->Care)) * (HasDegree(Who, Course::FarmCourse) ? 1.15f : 1.f);
	const auto Sell = [&](float Amount)
	{
		const int Money = static_cast<int>(Amount);
		Earn(Who, Money, true);
		Who.Feats[static_cast<int>(Feat::FarmMoney)] += Money;
		Supply[FirstFarmWork + Kind] = std::min(100, SupplyOf(FirstFarmWork + Kind) + 3);
		return Funds(Money);
	};
	Practise(Who.Id, Skill::Work, 3 + static_cast<int>(5.f * Quality));
	Tire(Who, 6, 14);
	Who.Bored = std::max(0, Who.Bored - 5);
	Did(Who, WantKind::FarmChores);
	Mine->Care = std::max(0, std::min(100, Mine->Care + static_cast<int>(10.f * (Quality - 0.5f))));
	LastOf(*Mine, Number) = Clock;
	switch (static_cast<FarmKind>(Kind))
	{
	case FarmKind::Dairy:
		if (Number == 0) { return "The tank fills up. The milk truck pays you " + Sell(static_cast<float>(MilkMoney * Mine->Stock) * (0.4f + 0.6f * Quality) * Skilled) + "."; }
		return Number == 1 ? "Twelve hours of chewing, sorted." : "Fresh bedding. They like you a little more.";
	case FarmKind::Beef:
		if (Number == 0) { return "All there, and all eating. They're at about " + std::to_string(Mine->Weight) + " pounds."; }
		if (Number == 1) { return "That will hold for a few days."; }
		{
			const std::string Money = Sell(static_cast<float>(Mine->Stock * Mine->Weight * BeefCents(Clock)) / 100.f * (0.9f + 0.1f * Quality));
			++Who.Feats[static_cast<int>(Feat::HerdSold)];
			Mine->Stock = Mine->Weight = 0;
			Felt(Who, Moment::Harvest);
			return "The trailer pulls out. The sale barn pays you " + Money + ".";
		}
	default:
		if (Number == 0) { Mine->Weight = 1; Mine->Cleaned = Clock; return "They're in. Hill and water them every day, and dig before winter."; }
		if (Number == 1) { return "The rows look good. They're about " + std::to_string(std::min(100, Mine->Weight)) + "% grown."; }
		{
			const std::string Money = Sell(PlotMoney * static_cast<float>(Mine->Stock) * (0.5f + 0.5f * Quality) * Skilled);
			++Who.Feats[static_cast<int>(Feat::Harvests)];
			Mine->Stock = Mine->Weight = 0;
			Felt(Who, Moment::Harvest);
			return "The last box is full. The packing shed pays you " + Money + ".";
		}
	}
}

void Sim::UpdateFarms(Player& Who)
{
	if (Clock % 24 != 5) { return; }
	for (size_t Index = 0; Index < Who.Farms.size();)
	{
		Farm& Of = Who.Farms[Index];
		const FarmKind Kind = static_cast<FarmKind>(Of.Kind);
		const FarmFacts& Facts = FactsOf(Kind);
		if (Pay(Who, Facts.Lease)) { Of.Late = 0; }
		else if (++Of.Late >= 4)
		{
			Tell(Who.Id, std::string("You're four days behind on the ") + Facts.Name + ". The owner takes it back, and what's on it.");
			Felt(Who, Moment::BadNews);
			Who.Farms.erase(Who.Farms.begin() + static_cast<std::ptrdiff_t>(Index));
			continue;
		}
		else { Tell(Who.Id, std::string("You couldn't pay the rent on the ") + Facts.Name + "."); Strain(Who, 6); }
		const bool bGrowing = Of.Stock > 0 && (Kind != FarmKind::Potatoes || Of.Weight > 0);
		if (bGrowing)
		{
			const auto Since = [&](int Last, int Hours) { return Clock - Last <= Hours; };
			const int Today = Kind == FarmKind::Dairy ? (Since(Of.Fed, 28) ? 60 : 0) + (Since(Of.Cleaned, 48) ? 40 : 0) : Kind == FarmKind::Beef ? (Since(Of.Fed, 28) ? 70 : 0) + (Since(Of.Cleaned, 80) ? 30 : 0) : Since(Of.Cleaned, 28) ? 100 : 20;
			Of.Care = (Of.Care * 2 + Today) / 3;
			++Of.Days;
			if (Kind == FarmKind::Beef) { Of.Weight = std::min(1500, Of.Weight + 60 * Of.Care / 100); }
			if (Kind == FarmKind::Beef && Of.Weight >= ReadyWeight && Of.Weight - 60 * Of.Care / 100 < ReadyWeight) { Tell(Who.Id, "Your steers are big enough for market."); }
			if (Kind == FarmKind::Potatoes)
			{
				const int Before = Of.Weight;
				Of.Weight = std::min(100, Of.Weight + 6 + 6 * Of.Care / 100);
				if (Before < 100 && Of.Weight >= 100) { Tell(Who.Id, "Your potatoes are ready to dig."); }
				if (SeasonAt(Clock) == Season::Winter) { Of.Stock = Of.Weight = 0; Tell(Who.Id, "The ground froze with your potatoes still in it. They're gone."); Felt(Who, Moment::BadNews); }
			}
			else if (Clock - Of.Fed > 54)
			{
				--Of.Stock;
				Tell(Who.Id, Kind == FarmKind::Dairy ? "One of your cows died. Nobody has fed them for days." : "One of your steers died. Nobody has fed them for days.");
				Felt(Who, Moment::LostHerd);
			}
			else if (Kind == FarmKind::Beef && Clock - Of.Cleaned > 100 && Roll() < 0.3f) { --Of.Stock; Tell(Who.Id, "A steer walked out through the broken fence. It's gone."); Felt(Who, Moment::LostHerd); }
			if (Of.Stock == 0) { Of.Weight = 0; }
		}
		++Index;
	}
}
}
