// Looking after yourself: food, sleep, washing, fun, shopping, bills, and the place you live in.
#include "TownSim.h"
#include "TownDice.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int MealCost = 8;
constexpr int MotelRent = 35;
constexpr int ApartmentRent = 22;
constexpr int DepositCost = 400;
constexpr int ParentDays = 14;
constexpr int GroceryCost = 24;
constexpr int GroceryMeals = 6;
constexpr int BillGrace = 72;    // to pay the bills
constexpr int LockerRoom = 60;
constexpr float LongWalk = 40000.f; // from downtown. Nobody drives you two blocks
constexpr int PoliceWork = 6;
constexpr int StoreWork = 0;
constexpr int PlantWork = 4;

std::string Bill(int Amount) { return "$" + std::to_string(Amount); }
int Level100(int Value) { return std::max(0, std::min(100, Value)); }
void Put(std::vector<Choice>& Out, Act What, const std::string& Label, int Extra = 0)
{
	Choice Next;
	Next.What = What;
	Next.Extra = Extra;
	Next.Label = Label;
	Out.push_back(Next);
}
bool IsFarOut(float X, float Y) { return X * X + Y * Y > LongWalk * LongWalk; }
bool HasRooms(const Player& Who) { return Who.Lives == static_cast<int>(Home::Apartment) || Who.Lives == static_cast<int>(Home::House); }
struct WareFacts { const char* Name; int Cost; const char* Thing; const char* Used; };
const WareFacts& FactsOf(Ware What)
{
	static const WareFacts List[] = {{"Buy groceries for 6 meals", GroceryCost, nullptr, nullptr}, {"Buy 20 small bags", 6, nullptr, nullptr}, {"Buy a winter coat", 120, nullptr, "Buy a used winter coat"}, {"Buy good clothes", 90, nullptr, "Buy some decent used clothes"},
		{"Buy an axe", 38, "an axe", "Buy a used axe"}, {"Buy a chainsaw", 240, "a chainsaw", nullptr}, {"Buy a shovel", 26, "a shovel", "Buy a used shovel"}, {"Buy a sapling to plant", 4, "a sapling", nullptr}, {"Get a haircut", 18, nullptr, nullptr},
		{"Buy 5 bandages", 6, "a bandage", nullptr}, {"Buy a bottle of disinfectant", 5, "a bottle of disinfectant", nullptr}, {"Buy a suture kit", 18, "a suture kit", nullptr}, {"Buy a splint", 14, "a splint", nullptr}, {"Buy 6 painkillers", 8, "a painkiller", nullptr}};
	static_assert(sizeof(List) / sizeof(List[0]) == static_cast<size_t>(Ware::Count), "one row for every ware");
	return List[static_cast<int>(What)];
}
constexpr int UsedPercent = 40; // of the new price, at the thrift store
constexpr int MostMedicine = 10;
bool IsMedicine(Ware What) { return What >= Ware::Bandages && What <= Ware::Painkillers; }
}

const std::vector<Spot>& Spots()
{
	// The first four are used by number. Shops stand where their doors are on 5th Avenue; see Art/README.md.
	using Kind = Spot::Kind;
	static const std::vector<Spot> List = {
		{Kind::Food, Home::Street, "the corner store", 0.f, 1100.f, 1200.f, "Buy a meal", MealCost},
		{Kind::Bed, Home::Parents, "your parents' house", 470.f, -14040.f, 1500.f},
		{Kind::Bed, Home::Apartment, "the apartment on 5th Avenue", -2600.f, 1000.f, 1200.f},
		{Kind::Bed, Home::Motel, "the motel", 112100.f, -221400.f, 6000.f},
		{Kind::Food, Home::Street, "the diner", 6250.f, -2650.f, 700.f, "Sit down for a hot meal", 14},
		{Kind::Food, Home::Street, "the burger place", -13330.f, 1750.f, 700.f, "Get a burger and fries", 10},
		{Kind::Food, Home::Street, "the ice cream shop", -3775.f, -2450.f, 600.f, "Get an ice cream", 4},
		{Kind::Bank, Home::Street, "the bank", 3600.f, -2776.f, 900.f},
		{Kind::Furniture, Home::Street, "the furniture store", 7500.f, -2650.f, 800.f},
		{Kind::Thrift, Home::Street, "the thrift store", -10480.f, -2740.f, 700.f},
		{Kind::Clothes, Home::Street, "the clothing store", -11985.f, -2600.f, 700.f},
		{Kind::Gym, Home::Street, "the gym", -14282.f, -1980.f, 700.f, "Work out", 7},
		{Kind::Barber, Home::Street, "the barbershop", -16315.f, 1520.f, 700.f},
		{Kind::Fun, Home::Street, "the pool hall", -9582.f, -3020.f, 700.f, "Shoot some pool", 6},
		{Kind::Fun, Home::Street, "the bar", -12378.f, 1820.f, 500.f, "Have a drink with whoever's here", 9},
		{Kind::Fun, Home::Street, "the movie theater", -11832.f, 1380.f, 500.f, "Watch a movie", 11},
		{Kind::Fun, Home::Street, "the arcade", 7942.f, 1220.f, 700.f, "Play some games", 5},
		{Kind::Fun, Home::Street, "the bowling alley", 53500.f, -128300.f, 5000.f, "Bowl a few games", 8},
		{Kind::Fun, Home::Street, "the library", 1500.f, -9400.f, 3500.f, "Read for a while", 0},
		{Kind::Tools, Home::Street, "the farm supply store", 61980.f, -303040.f, 5000.f},
		{Kind::College, Home::Street, "the technical college", 148600.f, 135600.f, 6500.f}};
	return List;
}

const std::vector<FixtureFacts>& Fixtures()
{
	static const std::vector<FixtureFacts> List = {
		{"a good bed", 280, 14, "You sleep better, and it takes less time."}, {"a couch", 180, 10, "Evenings at home are better."}, {"a television", 240, 9, "Something to do without going out."},
		{"a freezer", 160, 3, "Holds 12 more meals."}, {"a wood stove", 320, 10, "Burns logs, even when the power is off. Smaller heating bills."}, {"a bookshelf", 90, 5, "Read to unwind. Classes get easier."},
		{"a weight bench", 150, 2, "Work out at home."}, {"a strongbox", 110, 0, "Burglars can't get at what you've hidden."}, {"a workbench", 130, 0, "Fix up what you find and sell it for more."},
		{"a kitchen scale", 25, 0, "Weigh things more exactly."}, {"a better lock", 85, 2, "Half the chance of a break-in."}, {"a rug", 60, 6, "It ties the room together."}};
	return List;
}

// Where you live

int Sim::HomeNumber(PersonId PlayerId) const
{
	const Player* Who = FindPlayer(PlayerId);
	if (!Who) { return HomeInside(0); }
	return Who->Lives == static_cast<int>(Home::House) && Who->HomeHouse >= 0 ? Who->HomeHouse : HomeInside(Who->Lives);
}

bool Owns(const Player& Who, Fixture What)
{
	if (((Who.Furniture >> static_cast<int>(What)) & 1) == 0) { return false; }
	return HasRooms(Who) || What == Fixture::Strongbox || What == Fixture::Scale; // the rest waits in storage until you have a place for it
}

int Sim::ComfortOf(PersonId PlayerId) const
{
	const Player* Who = FindPlayer(PlayerId);
	if (!Who || Who->Lives == static_cast<int>(Home::Street)) { return 0; }
	int Total = Who->Lives == static_cast<int>(Home::Parents) ? 24 : Who->Lives == static_cast<int>(Home::Motel) ? 8 : 16;
	if (const Estate* Mine = Who->Lives == static_cast<int>(Home::House) ? EstateOf(PlayerId, Who->HomeHouse) : nullptr)
	{
		Total = 6 + 4 * LookUpHouse(Mine->House).Wealth;
		for (int Part = 0; Part < FixJobs; ++Part) { Total += ((Mine->Fixed >> Part) & 1) * 3; }
	}
	for (size_t Index = 0; Index < Fixtures().size(); ++Index) { if (Owns(*Who, static_cast<Fixture>(Index))) { Total += Fixtures()[Index].Comfort; } }
	return Level100(Who->PowerOff ? Total / 2 : Total);
}

void Sim::NoteRoof(PersonId PlayerId, bool bUnder) { if (Player* Who = FindPlayer(PlayerId)) { Who->Sheltered = bUnder ? 1 : 0; } }

bool Sim::IsAsleep(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	return Human && Human->Asleep > 0;
}

int Sim::Thrift(const Player& Who, int Cost) const { return Has(Who.Id, Perk::Thrifty) ? Cost * 4 / 5 : Cost; }

void Sim::Tire(Player& Who, int Tired, int Grime)
{
	Who.Tired = Level100(Who.Tired + Tired);
	Who.Hunger = Level100(Who.Hunger + Tired / 2);
	Who.Grime = Level100(Who.Grime + Grime);
}

// What you can do about it

void Sim::ShopChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	if (Who.Inside != -1) { return; }
	const auto Sell = [&](Ware What, int Percent)
	{
		const WareFacts& Facts = FactsOf(What);
		const auto Held = Facts.Thing ? Who.Bag.find(ThingCalled(Facts.Thing)) : Who.Bag.end();
		if (What != Ware::Sapling && Held != Who.Bag.end() && Held->second.Count >= (IsMedicine(What) ? MostMedicine : 1)) { return; } // that's enough
		Put(Out, Act::Buy, std::string(Percent < 100 ? Facts.Used : Facts.Name) + " (" + Bill(Thrift(Who, (What == Ware::Groceries ? PriceAt(StoreWork, Facts.Cost) : Facts.Cost) * Percent / 100)) + ")", static_cast<int>(What));
	};
	if (Here.Work == HospitalWork) { for (Ware Next : {Ware::Bandages, Ware::Disinfectant, Ware::SutureKit, Ware::Splint, Ware::Painkillers}) { Sell(Next, 100); } } // the pharmacy window
	if (Here.Spot < 0 || Here.Spot >= static_cast<int>(Spots().size())) { return; }
	const Spot& Around = Spots()[static_cast<size_t>(Here.Spot)];
	switch (Around.What)
	{
	case Spot::Kind::Food:
		Put(Out, Act::Eat, std::string(Around.Offer) + " (" + Bill(Thrift(Who, PriceAt(StoreWork, Around.Cost))) + ")");
		if (Here.Spot == 0)
		{
			if (Who.Lives != static_cast<int>(Home::Street)) { Sell(Ware::Groceries, 100); }
			Sell(Ware::SmallBags, 100);
			if (Here.Work != HospitalWork) { for (Ware Next : {Ware::Bandages, Ware::Disinfectant, Ware::Painkillers}) { Sell(Next, 100); } }
		}
		break;
	case Spot::Kind::Furniture:
		for (size_t Index = 0; Index < Fixtures().size(); ++Index)
		{
			const Fixture What = static_cast<Fixture>(Index);
			const bool bFits = HasRooms(Who) || What == Fixture::Strongbox || What == Fixture::Scale;
			if (bFits && ((Who.Furniture >> Index) & 1) == 0) { Put(Out, Act::Buy, std::string("Buy ") + Fixtures()[Index].Name + " (" + Bill(PriceAt(PlantWork, Fixtures()[Index].Price)) + "). " + Fixtures()[Index].Text, FirstFixture + static_cast<int>(Index)); }
		}
		break;
	case Spot::Kind::Thrift:
		if (!Who.Coat) { Sell(Ware::WinterCoat, UsedPercent); }
		if (!Who.Outfit) { Sell(Ware::GoodClothes, UsedPercent); }
		Sell(Ware::Axe, UsedPercent);
		Sell(Ware::Shovel, UsedPercent);
		break;
	case Spot::Kind::Clothes:
		if (Who.Coat < 1) { Sell(Ware::WinterCoat, 100); }
		if (Who.Outfit < 2) { Sell(Ware::GoodClothes, 100); }
		break;
	case Spot::Kind::Tools: Sell(Ware::Axe, 100); Sell(Ware::Chainsaw, 100); Sell(Ware::Shovel, 100); Sell(Ware::Sapling, 100); if (Here.Work != HospitalWork) { Sell(Ware::SutureKit, 100); Sell(Ware::Splint, 100); } break; // farmers sew up their own cows
	case Spot::Kind::Barber: Sell(Ware::Haircut, 100); break;
	case Spot::Kind::Bank:
		if (Who.Carried > 0) { Put(Out, Act::Deposit, "Put your " + Bill(Who.Carried) + " in the bank"); }
		if (Who.Bills > 0) { Put(Out, Act::PayBills, "Pay your bills (" + Bill(Who.Bills) + ")"); }
		break;
	case Spot::Kind::Fun: Put(Out, Act::HaveFun, std::string(Around.Offer) + (Around.Cost ? " (" + Bill(Around.Cost) + ")" : "")); break;
	case Spot::Kind::Gym: Put(Out, Act::LiftWeights, std::string(Around.Offer) + " (" + Bill(Around.Cost) + ")"); break;
	default: break;
	}
}

void Sim::NeedChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	ShopChoices(Who, Here, Out);
	const bool bSpot = Here.Spot >= 0 && Here.Spot < static_cast<int>(Spots().size()) && Spots()[static_cast<size_t>(Here.Spot)].What == Spot::Kind::Bed;
	const Home Bed = bSpot ? Spots()[static_cast<size_t>(Here.Spot)].Bed : Home::Street;
	const bool bHomeDoor = (bSpot && static_cast<int>(Bed) == Who.Lives) || (Who.Lives == static_cast<int>(Home::House) && Here.House == Who.HomeHouse);
	if (Who.Inside == -1)
	{
		if (bHomeDoor) { Put(Out, Act::GoIn, "Go inside"); }
		else if (Bed == Home::Motel) { Put(Out, Act::Rent, "Take a room (" + Bill(Thrift(Who, MotelRent)) + " a day)"); }
		else if (Bed == Home::Apartment) { Put(Out, Act::Rent, "Rent the apartment (" + Bill(Thrift(Who, ApartmentRent)) + " a day, " + Bill(DepositCost) + " deposit)"); }
		else if (Here.Spot < 0 && Who.Tired >= 50) { Put(Out, Act::SleepRough, "Sleep rough"); }
		const auto Ride = [&](int Extra, const char* To) { Put(Out, Act::Ride, std::string("Get a ride ") + To + " (" + Bill(RideCost) + ")", Extra); };
		if (!bHomeDoor && Who.Lives != static_cast<int>(Home::Street)) { Ride(0, "home"); }
		if (Who.Employer >= 0 && !IsAtWork(Who.Id, Here)) { Ride(1, "to work"); }
		// Everywhere that is a long walk from downtown. Two jobs in one building, or a job and a shop, are one stop.
		std::vector<std::pair<float, float>> Stops;
		if (Who.Employer >= 0) { Stops.push_back({Workplaces()[static_cast<size_t>(Who.Employer)].X, Workplaces()[static_cast<size_t>(Who.Employer)].Y}); }
		const auto Far = [&](const char* Name, float X, float Y, int Extra, bool bHere)
		{
			if (!IsFarOut(X, Y) || std::find(Stops.begin(), Stops.end(), std::make_pair(X, Y)) != Stops.end()) { return; }
			Stops.push_back({X, Y});
			if (!bHere) { Ride(Extra, ("to " + std::string(Name)).c_str()); }
		};
		for (int Index = 0; Index < static_cast<int>(Workplaces().size()); ++Index)
		{
			const Workplace& Known = Workplaces()[static_cast<size_t>(Index)];
			const bool bHere = Here.Work >= 0 && Here.Work < static_cast<int>(Workplaces().size()) && Workplaces()[static_cast<size_t>(Here.Work)].X == Known.X && Workplaces()[static_cast<size_t>(Here.Work)].Y == Known.Y;
			Far(Known.Name, Known.X, Known.Y, RideToWork + Index, bHere);
		}
		for (int Index = 0; Index < static_cast<int>(Spots().size()); ++Index)
		{
			const Spot& Known = Spots()[static_cast<size_t>(Index)];
			if (Known.What != Spot::Kind::Bed || static_cast<int>(Known.Bed) != Who.Lives) { Far(Known.Name, Known.X, Known.Y, RideToSpot + Index, Here.Spot == Index); }
		}
		return;
	}
	if (Who.Inside != HomeNumber(Who.Id)) { return; }

	// At home. The game world says which part of the place you're standing in.
	const auto In = [&Here](Corner What) { return Here.At == Corner::Any || Here.At == What; };
	const bool bParents = Who.Lives == static_cast<int>(Home::Parents), bRooms = HasRooms(Who);
	const bool bGoods = Who.Goods[0] + Who.Goods[1] + Who.Goods[2] + Who.Bagged[0] + Who.Bagged[1] + Who.Bagged[2] > 0;
	const bool bHidden = Who.Hidden[0] + Who.Hidden[1] + Who.Hidden[2] + Who.BagsHidden[0] + Who.BagsHidden[1] + Who.BagsHidden[2] > 0;
	if (In(Corner::Bed))
	{
		Put(Out, Act::Sleep, "Go to bed");
		if (bGoods) { Put(Out, Act::HideGoods, "Hide your drugs here"); }
		if (bHidden) { Put(Out, Act::TakeGoods, "Take your drugs with you"); }
		if (!Who.Bag.empty()) { Put(Out, Act::StoreThings, "Put your things away"); }
		if (!Who.Locker.empty()) { Put(Out, Act::FetchThings, "Take your things with you"); }
	}
	if (In(Corner::Kitchen))
	{
		if (bParents || Who.Groceries > 0)
		{
			if (bParents || (bRooms && !Who.PowerOff)) { Put(Out, Act::Cook, bParents ? "Cook something" : "Cook something (" + std::to_string(Who.Groceries) + " meals left)"); }
			Put(Out, Act::Eat, bParents ? "Eat what's in the fridge" : "Eat something cold");
		}
		if (Who.Bills > 0) { Put(Out, Act::PayBills, "Pay the bills on the table (" + Bill(Who.Bills) + ")"); }
	}
	if (In(Corner::Bath)) { Put(Out, Act::Wash, Who.PowerOff ? "Take a cold shower" : "Take a shower"); }
	if (In(Corner::Lounge))
	{
		if ((bParents || Owns(Who, Fixture::Television)) && !Who.PowerOff) { Put(Out, Act::WatchTv, "Watch some TV"); }
		if (bParents || Owns(Who, Fixture::Bookshelf)) { Put(Out, Act::ReadBook, "Read a book"); }
		if (Owns(Who, Fixture::WoodStove) && Who.Logs > 0) { Put(Out, Act::BurnLogs, "Light the stove (" + std::to_string(Who.Logs) + (Who.Logs == 1 ? " log)" : " logs)")); }
	}
	if (In(Corner::Bench))
	{
		if (Owns(Who, Fixture::WeightBench)) { Put(Out, Act::LiftWeights, "Lift weights"); }
		if (Owns(Who, Fixture::Workbench) && Who.Bag.count(ThingCalled("a coil of copper wire"))) { Put(Out, Act::FixJunk, "Fix an old radio with your copper wire"); }
	}
}

std::string Sim::BuyWare(Player& Who, const Nearby& Here, int Number)
{
	if (Number >= FirstFixture)
	{
		const FixtureFacts& Facts = Fixtures()[static_cast<size_t>(Number - FirstFixture)];
		if (!Pay(Who, PriceAt(PlantWork, Facts.Price))) { return "You can't afford it."; }
		Who.Furniture |= 1 << (Number - FirstFixture);
		Did(Who, WantKind::BuyForHome);
		return "They bring over " + std::string(Facts.Name) + " and carry it in. " + Facts.Text;
	}
	const Ware What = static_cast<Ware>(Number);
	const WareFacts& Facts = FactsOf(What);
	const bool bUsed = Here.Spot >= 0 && Spots()[static_cast<size_t>(Here.Spot)].What == Spot::Kind::Thrift; // the hospital sells things too, and isn't a shop
	const int Cost = Thrift(Who, (What == Ware::Groceries ? PriceAt(StoreWork, Facts.Cost) : Facts.Cost) * (bUsed ? UsedPercent : 100) / 100);
	const int Most = Owns(Who, Fixture::Freezer) ? 24 : 12;
	if (What == Ware::Groceries && Who.Groceries >= Most) { return "There's no room left in the fridge."; }
	if (Facts.Thing && BagRoom(Who.Id) < Things()[static_cast<size_t>(ThingCalled(Facts.Thing))].Size) { return "Your bag is too full for that."; }
	if (!Pay(Who, Cost)) { return "You can't afford it."; }
	if (bUsed) { Felt(Who, Moment::Bargain); }
	switch (What)
	{
	case Ware::Groceries: Who.Groceries = std::min(Most, Who.Groceries + GroceryMeals); return "The bags are waiting in your kitchen.";
	case Ware::SmallBags: Who.SmallBags += 20; return "The clerk doesn't ask what they're for.";
	case Ware::WinterCoat: Who.Coat = 1; return "Warm, and it nearly fits. Winter is less of a problem now.";
	case Ware::GoodClothes: Who.Outfit = bUsed ? 1 : 2; return "You look like somebody with plans.";
	case Ware::Haircut: Who.Grime = Level100(Who.Grime - 20); Felt(Who, Moment::Fresh); Did(Who, WantKind::Wash); return "A little off the sides, and all the news in town.";
	case Ware::Bandages: for (int Count = 0; Count < 5; ++Count) { PutInBag(Who, ThingCalled(Facts.Thing), 0); } return "Five clean bandages, in case.";
	case Ware::Painkillers: for (int Count = 0; Count < 6; ++Count) { PutInBag(Who, ThingCalled(Facts.Thing), 0); } return "One takes the edge off for eight hours. It doesn't fix anything.";
	default: PutInBag(Who, ThingCalled(Facts.Thing), 0); return std::string("You have ") + Facts.Thing + ".";
	}
}

void Sim::LoseHome(Player& Who)
{
	if (Who.Inside != -1 && Who.Inside == HomeNumber(Who.Id)) { StepOutside(Who.Id); }
	Who.Lives = static_cast<int>(Home::Street);
	Who.HomeHouse = -1;
	Who.RentLate = Who.PowerOff = Who.Groceries = Who.Strikes = 0;
	for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Who.Hidden[Index] = Who.BagsHidden[Index] = 0; }
	Who.Furniture = 0;
	Who.Locker.clear();
	Felt(Who, Moment::Evicted);
	Scare(Who, Dread::Street);
}

std::string Sim::MoveOut(Player& Who, const Nearby& Here)
{
	const Home Bed = Spots()[static_cast<size_t>(Here.Spot)].Bed;
	if (Bed == Home::Apartment)
	{
		if (Who.Employer < 0) { return "The landlord wants to see a pay stub."; }
		if (Who.Felonies > 0) { return "The landlord ran a background check. No."; }
		if (!Pay(Who, DepositCost)) { return "You need " + Bill(DepositCost) + " for the deposit."; }
		Felt(Who, Moment::OwnPlace);
	}
	else if (!Pay(Who, Thrift(Who, MotelRent))) { return "You can't afford a room."; }
	Who.Lives = static_cast<int>(Bed);
	Who.HomeHouse = -1;
	Who.RentLate = Who.PowerOff = Who.Groceries = 0;
	for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Who.Hidden[Index] = Who.BagsHidden[Index] = 0; } // whatever was hidden at the old place stays there
	return Bed == Home::Apartment ? "You have your own place. It could use some furniture." : "You have a room.";
}

bool Sim::RideTo(PersonId PlayerId, int Extra, float& X, float& Y, int& House) const
{
	const Player* Who = FindPlayer(PlayerId);
	House = -1;
	if (!Who) { return false; }
	if (Extra == 0)
	{
		if (Who->Lives == static_cast<int>(Home::House)) { House = Who->HomeHouse; return true; }
		for (const Spot& Known : Spots()) { if (Known.What == Spot::Kind::Bed && static_cast<int>(Known.Bed) == Who->Lives) { X = Known.X; Y = Known.Y; return true; } }
		return false;
	}
	if (Extra == 1 && Who->Employer >= 0) { X = Workplaces()[static_cast<size_t>(Who->Employer)].X; Y = Workplaces()[static_cast<size_t>(Who->Employer)].Y; return true; }
	if (Extra >= RideToWork && Extra < RideToWork + static_cast<int>(Workplaces().size())) { X = Workplaces()[static_cast<size_t>(Extra - RideToWork)].X; Y = Workplaces()[static_cast<size_t>(Extra - RideToWork)].Y; return true; }
	if (Extra >= RideToSpot && Extra < RideToSpot + static_cast<int>(Spots().size())) { X = Spots()[static_cast<size_t>(Extra - RideToSpot)].X; Y = Spots()[static_cast<size_t>(Extra - RideToSpot)].Y; return true; }
	return false;
}

std::string Sim::DoNeed(Player& Who, const Nearby& Here, Act What, int Extra)
{
	switch (What)
	{
	case Act::WakeUp: Who.Asleep = 0; if (Who.Tired >= 50) { Felt(Who, Moment::SleptBadly); } return "You get up.";
	case Act::Sleep: Who.Asleep = Owns(Who, Fixture::GoodBed) ? 6 : 8; return "You go to bed.";
	case Act::SleepRough: Who.Asleep = 6; return "You find a dry corner and try to sleep.";
	case Act::HideGoods:
		for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Who.Hidden[Index] += Who.Goods[Index]; Who.Goods[Index] = 0; MoveBags(Who.Bagged[Index], Who.BagGrade[Index], Who.BagsHidden[Index], Who.HiddenGrade[Index]); }
		return "Out of sight. Now it can't be found on you.";
	case Act::TakeGoods:
		for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Who.Goods[Index] += Who.Hidden[Index]; Who.Hidden[Index] = 0; MoveBags(Who.BagsHidden[Index], Who.HiddenGrade[Index], Who.Bagged[Index], Who.BagGrade[Index]); }
		return "It's on you now. So is the risk.";
	case Act::StoreThings:
	{
		int Used = 0;
		for (const auto& Held : Who.Locker) { Used += Held.second.Count * Things()[static_cast<size_t>(Held.first)].Size; }
		bool bAll = true;
		for (auto Next = Who.Bag.begin(); Next != Who.Bag.end();)
		{
			const int Size = Next->second.Count * Things()[static_cast<size_t>(Next->first)].Size;
			if (Used + Size > LockerRoom) { bAll = false; ++Next; continue; }
			Used += Size;
			HeldThings& Kept = Who.Locker[Next->first];
			Kept.Count += Next->second.Count;
			Kept.Value += Next->second.Value;
			Next = Who.Bag.erase(Next);
		}
		return bAll ? "Your hands are free." : "Your closet is full.";
	}
	case Act::FetchThings:
	{
		bool bAll = true;
		for (auto Next = Who.Locker.begin(); Next != Who.Locker.end();)
		{
			while (Next->second.Count > 0 && PutInBag(Who, Next->first, Next->second.Value / Next->second.Count)) { Next->second.Value -= Next->second.Value / Next->second.Count; --Next->second.Count; }
			if (Next->second.Count > 0) { bAll = false; ++Next; } else { Next = Who.Locker.erase(Next); }
		}
		return bAll ? "You take it all with you." : "That's all you can carry.";
	}
	case Act::Eat:
	{
		if (Who.Hunger < 10) { return "You're full."; }
		if (Who.Inside != -1)
		{
			const bool bParents = Who.Lives == static_cast<int>(Home::Parents);
			if (!bParents) { --Who.Groceries; }
			Who.Hunger = std::max(0, Who.Hunger - (bParents ? 60 : 45));
			Did(Who, WantKind::Eat);
			return "It isn't fancy, but it's food.";
		}
		const Spot& Table = Spots()[static_cast<size_t>(Here.Spot)];
		if (!Pay(Who, Thrift(Who, PriceAt(StoreWork, Table.Cost)))) { return "You can't afford it."; }
		++Who.Feats[static_cast<int>(Feat::Meals)];
		Did(Who, WantKind::Eat);
		if (Table.Cost < 6) { Who.Hunger = std::max(0, Who.Hunger - 15); Who.Bored = Level100(Who.Bored - 12); Strain(Who, -5); return "Two scoops. Small things help."; }
		Who.Hunger = std::max(0, Who.Hunger - 60);
		if (Table.Cost >= 12) { Felt(Who, Moment::GoodMeal); Who.Lonely = Level100(Who.Lonely - 5); }
		return "That hits the spot.";
	}
	case Act::Cook:
		if (Who.Hunger < 10) { return "You're full."; }
		if (Who.Lives != static_cast<int>(Home::Parents)) { --Who.Groceries; }
		BeginGame(Who, Task::Cook, Here);
		return std::string();
	case Act::Wash:
		if (Who.Grime < 10) { return "You're clean already."; }
		Who.Grime = Who.PowerOff ? 30 : 0;
		Strain(Who, Who.PowerOff ? 2 : -10);
		if (!Who.PowerOff) { Felt(Who, Moment::Fresh); Who.Cold = Level100(Who.Cold - 30); }
		Did(Who, WantKind::Wash);
		return Who.PowerOff ? "That was awful. You're cleaner, though." : "The hot water does its job.";
	case Act::WatchTv: case Act::ReadBook: case Act::HaveFun:
	{
		if (Clock - Who.LastFun < 2) { return "You just did that. Give it an hour or two."; }
		const bool bOut = What == Act::HaveFun;
		if (bOut && !Pay(Who, Spots()[static_cast<size_t>(Here.Spot)].Cost)) { return "You can't afford it."; }
		Who.LastFun = Clock;
		const int Fun = bOut ? 30 + 2 * Spots()[static_cast<size_t>(Here.Spot)].Cost : Owns(Who, Fixture::Couch) ? 30 : 22;
		Who.Bored = Level100(Who.Bored - Fun);
		Strain(Who, What == Act::ReadBook ? -18 : -12);
		if (bOut) { Who.Lonely = Level100(Who.Lonely - 8); Felt(Who, Moment::HadFun); Did(Who, WantKind::GoOut); }
		Did(Who, WantKind::Play);
		Did(Who, WantKind::Unwind);
		return bOut ? "For an hour you don't think about anything else." : What == Act::WatchTv ? "It's a rerun, but it's a good one." : "You read until the light changes.";
	}
	case Act::LiftWeights:
		if (Clock - Who.LastWorkOut < 8) { return "Your arms are done for today."; }
		if (Who.Inside == -1 && !Pay(Who, Spots()[static_cast<size_t>(Here.Spot)].Cost)) { return "You can't afford it."; }
		Who.LastWorkOut = Clock;
		BeginGame(Who, Task::Exercise, Here);
		return std::string();
	case Act::FixJunk:
	{
		const auto Wire = Who.Bag.find(ThingCalled("a coil of copper wire"));
		Wire->second.Value -= Wire->second.Value / Wire->second.Count;
		if (--Wire->second.Count <= 0) { Who.Bag.erase(Wire); }
		BeginGame(Who, Task::FixJunk, Here);
		return std::string();
	}
	case Act::BurnLogs:
		--Who.Logs;
		Who.WarmUntil = std::max(Clock, Who.WarmUntil) + 8;
		Who.Cold = 0;
		Strain(Who, -6);
		Did(Who, WantKind::WarmUp);
		return "The stove ticks as it heats up. That's good for the night.";
	case Act::PayBills:
		if (!Pay(Who, Who.Bills)) { return "You don't have " + Bill(Who.Bills) + "."; }
		Who.Bills = 0;
		if (Who.PowerOff) { Who.PowerOff = 0; return "Paid. The lights come back on."; }
		return "Paid, and that's that for another week.";
	case Act::Deposit:
	{
		const int Amount = Extract(Who.Id);
		return Bill(Amount) + " in the bank. Nobody can take that off you.";
	}
	case Act::Buy: return BuyWare(Who, Here, Extra);
	case Act::Ride:
		if (WantedLevel(Who.Id) > 0) { return "Nobody wants you in their car while the police are looking for you."; }
		return Pay(Who, RideCost) ? "Somebody from town drops you off." : "You can't even cover gas.";
	default: return MoveOut(Who, Here);
	}
}

// How mini-games at home turn out

void Sim::Cooked(Player& Who, float Quality)
{
	Who.Hunger = Level100(Who.Hunger - 50 - static_cast<int>(25.f * Quality));
	++Who.Feats[static_cast<int>(Feat::Meals)];
	Did(Who, WantKind::Eat);
	if (Quality >= 0.75f) { Felt(Who, Moment::GoodMeal); Did(Who, WantKind::CookMeal); }
	else if (Quality < 0.4f) { Felt(Who, Moment::BadMeal); if (Roll() < 0.15f) { FallSick(Who, 24); } }
}

void Sim::Trained(Player& Who, float Quality)
{
	Practise(Who.Id, Skill::Endurance, 4 + static_cast<int>(12.f * Quality));
	Practise(Who.Id, Skill::Fighting, 2 + static_cast<int>(5.f * Quality));
	Tire(Who, 10, 15);
	Strain(Who, -12);
	Felt(Who, Moment::WorkedOut);
	Did(Who, WantKind::Exercise);
	Did(Who, WantKind::Unwind);
}

std::string Sim::FixedJunk(Player& Who, float Quality)
{
	Practise(Who.Id, Skill::Work, 3 + static_cast<int>(6.f * Quality));
	if (Quality < 0.5f) { return "It hums once and dies. So much for the wire."; }
	return PutInBag(Who, ThingCalled("a rebuilt radio"), 60 + static_cast<int>(50.f * Quality)) ? "It plays. Somebody will pay for that." : "It plays, but your bag is too full to take it along.";
}

// Every hour

void Sim::UpdateNeeds(Player& Who)
{
	if (!Who.Ready) { return; }
	if (InCustody(Who.Id)) { Who.Hunger = std::min(Who.Hunger, 30); Who.Tired = std::min(Who.Tired, 30); Who.Asleep = 0; }
	else if (Who.Asleep > 0)
	{
		const bool bHome = Who.Inside != -1 && Who.Inside == HomeNumber(Who.Id), bWard = Clock <= Who.InHospital, bRough = !bHome && !bWard;
		Who.Tired = Level100(Who.Tired - (bRough ? 8 : Owns(Who, Fixture::GoodBed) ? 17 : 13));
		Who.Hunger = Level100(Who.Hunger + 2);
		if (bRough && Who.Carried > 0 && Roll() < 0.08f)
		{
			const int Taken = Who.Carried / 2;
			Who.Carried -= Taken;
			Who.Asleep = 1;
			Tell(Who.Id, "Somebody went through your pockets while you slept. " + Bill(Taken) + " is gone.");
		}
		if (--Who.Asleep == 0)
		{
			Tell(Who.Id, "You wake up.");
			Felt(Who, bRough || PainOf(Who.Flesh, Clock) >= 40 ? Moment::SleptBadly : Moment::SleptWell);
			Did(Who, WantKind::Rest);
			if (bHome) { Did(Who, WantKind::SleepHome); }
		}
	}
	else
	{
		const int Before = Who.Hunger, Awake = Who.Tired, Alone = Who.Lonely;
		Who.Hunger = Level100(Who.Hunger + (Has(Who.Id, Perk::LightEater) ? 3 : 4));
		Who.Tired = Level100(Who.Tired + (Who.OnShift ? 6 : 4) - (Has(Who.Id, Perk::NightOwl) ? 1 : 0));
		Who.Lonely = Level100(Who.Lonely + 1);
		if (Before < 70 && Who.Hunger >= 70) { Tell(Who.Id, "You're hungry. Find something to eat."); }
		if (Awake < 70 && Who.Tired >= 70) { Tell(Who.Id, "You're worn out. You need a bed."); }
		if (Alone < 80 && Who.Lonely >= 80) { Tell(Who.Id, "You feel alone. Talk to someone."); }
		if (Who.Hunger >= 100) { Tell(Who.Id, "You're starving."); }
		if (Who.Tired >= 100) { Who.Asleep = 6; Who.OnShift = 0; Tell(Who.Id, "You can't stay awake any longer."); }
	}
	UpdateHome(Who);
}

void Sim::UpdateHome(Player& Who)
{
	const Home Lives = static_cast<Home>(Who.Lives);
	const bool bRooms = HasRooms(Who);
	if (Who.Bills > 0 && Clock >= Who.BillsDue && !Who.PowerOff)
	{
		Who.PowerOff = 1;
		Tell(Who.Id, "You didn't pay the bills, so the power is off. No stove, no TV, no hot water, no heat.");
	}
	if (Who.PowerOff && bRooms && Clock % 24 == 18) { Felt(Who, Moment::PowerOut); }
	if (bRooms && Clock % (7 * 24) == 8)
	{
		const bool bWinter = SeasonAt(Clock) == Season::Winter;
		const int Week = (Lives == Home::House ? 45 : 28) + (bWinter ? (Owns(Who, Fixture::WoodStove) ? 15 : 35) : 0);
		if (Who.Bills == 0) { Who.BillsDue = Clock + BillGrace; }
		Who.Bills += Week;
		Tell(Who.Id, "The bills came: " + Bill(Week) + " for power, heat and water. Pay them at home or at the bank within three days.");
	}
	// Somebody else's idea of easy money.
	if (Clock % 24 == 13 && (bRooms || Lives == Home::Motel) && Who.Inside != HomeNumber(Who.Id) && !InCustody(Who.Id))
	{
		const int Patrols = SupplyOf(PoliceWork);
		const float Chance = 0.025f * (Owns(Who, Fixture::GoodLock) ? 0.5f : 1.f) * (Patrols > 70 ? 0.5f : Patrols < 25 ? 1.6f : 1.f);
		const bool bHidden = Who.Hidden[0] + Who.Hidden[1] + Who.Hidden[2] + Who.BagsHidden[0] + Who.BagsHidden[1] + Who.BagsHidden[2] > 0;
		const bool bWorth = !Who.Locker.empty() || bHidden || Owns(Who, Fixture::Television);
		if (bWorth && Roll() < Chance)
		{
			std::string Text = "Your place was broken into.";
			if (Owns(Who, Fixture::Television)) { Who.Furniture &= ~(1 << static_cast<int>(Fixture::Television)); Text += " The television is gone."; }
			else if (!Who.Locker.empty()) { Text += " They took " + std::string(Things()[static_cast<size_t>(Who.Locker.begin()->first)].Name) + "."; Who.Locker.erase(Who.Locker.begin()); }
			if (bHidden && !Owns(Who, Fixture::Strongbox)) { for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Who.Hidden[Index] = Who.BagsHidden[Index] = 0; } Text += " So is what you'd hidden."; }
			Tell(Who.Id, Text);
			Felt(Who, Moment::HomeRobbed);
			Strain(Who, 12);
		}
	}

	if (Clock % 24 != 8) { return; }
	if (Lives == Home::Parents)
	{
		const int Day = Clock / 24;
		if (Day == ParentDays - 5) { Tell(Who.Id, "Your parents want you out of the house in five days. Time to find your own place."); }
		if (Day < ParentDays && Who.Felonies == 0 && Who.Strikes < 2) { return; }
		Tell(Who.Id, Who.Felonies > 0 ? "Your parents heard about the felony. Your things are on the porch." : Who.Strikes >= 2 ? "Your parents found your stash again. Your things are on the porch." : "Your parents hand you a box of your things. You're on your own now.");
	}
	else if (Lives == Home::Motel || Lives == Home::Apartment)
	{
		const int Rent = Thrift(Who, Lives == Home::Motel ? MotelRent : ApartmentRent);
		const int Owed = Rent * (Who.RentLate + 1);
		if (Pay(Who, Owed)) { Who.RentLate = 0; return; }
		++Who.RentLate;
		Strain(Who, 10);
		if (Lives == Home::Apartment && Who.RentLate <= 5)
		{
			if (Who.RentLate == 1) { Tell(Who.Id, "You missed the rent. The landlord gives you a five-day notice."); }
			return;
		}
		Tell(Who.Id, Lives == Home::Motel ? "You couldn't pay for the room. The motel locks you out." : "You've been evicted. What you left behind goes to the curb.");
	}
	else { return; }
	LoseHome(Who);
}
}
