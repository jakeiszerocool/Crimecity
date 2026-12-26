// Real estate: buy a run-down house, fix it, live in it, rent it out or sell it, or build one from the ground up on an empty lot.
// Which houses are for sale comes from their numbers, like everything else about them.
#include "TownSim.h"
#include "TownDice.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int OneInHouses = 30;    // for sale
constexpr int RunDownPercent = 68; // what a run-down house costs, of its value
constexpr int BuildPercent = 75;   // what building costs, of its value
constexpr int LotCost = 1500;
constexpr int AgentPercent = 4;    // of what a house sells for
constexpr int Installments = 40;   // days on a mortgage
constexpr int PaymentsMissed = 5;
constexpr int AllFixed = (1 << FixJobs) - 1;
constexpr int BoardWorth = 4;      // off the price of materials
constexpr int Plant = 4, MillWork = 13; // indexes into Workplaces()
constexpr int Market = 100;        // where Supply keeps how many houses players have sold lately

struct PartFacts { const char* Label; Task What; };
const PartFacts Repairs[FixJobs] = {{"Rewire it", Task::WireRoom}, {"Fix the pipes", Task::FixPipes}, {"Hang new cabinets", Task::HangCabinets}, {"Lay new floors", Task::LayFloor}, {"Paint it", Task::PaintWalls}};
const PartFacts Stages[BuildStages] = {{"Dig the footing", Task::DigFooting}, {"Pour the slab", Task::PourSlab}, {"Raise the frame", Task::RaiseFrame}, {"Shingle the roof", Task::ShingleRoof},
	{"Run the wiring", Task::WireRoom}, {"Put in the pipes", Task::FixPipes}, {"Paint and finish", Task::PaintWalls}};

std::string Worth(int Amount)
{
	std::string Out = std::to_string(Amount);
	for (int At = static_cast<int>(Out.size()) - 3; At > 0; At -= 3) { Out.insert(static_cast<size_t>(At), ","); }
	return "$" + Out;
}
bool IsLot(int House) { return House >= FirstLot; }
int LotOf(int House) { return (House - FirstLot) / 10; }
}

// Empty places in the real street plan, checked against every house, road and building in the kit. Yaw faces the street.
const std::vector<LotPlace>& Lots()
{
	static const std::vector<LotPlace> List = {{-5750.f, -14420.f, -90.f}, {23917.f, 13328.f, 90.f}, {-11671.f, -29822.f, -91.f}, {33687.f, 1708.f, -90.f}, {-9571.f, 32674.f, -90.f},
		{18283.f, 32635.f, -91.f}, {-36515.f, 9510.f, -90.f}, {-39757.f, 21390.f, 90.f}, {35112.f, -29938.f, -90.f}};
	return List;
}

bool Sim::IsRunDown(int House) { return !IsLot(House) && Luck::Scramble(House, 0, 501) % 100u < 65u; }
int Sim::ValueOf(int House)
{
	static const int ByWealth[] = {6000, 10000, 15000, 24000, 40000};
	return ByWealth[LookUpHouse(House).Wealth - 1] / 100 * (90 + static_cast<int>(Luck::Scramble(House, 0, 502) % 21u));
}
int Sim::WorthOf(const Estate& Of) const
{
	const int Full = ValueOf(Of.House);
	if (Of.Stage < BuildStages) { return LotCost + Of.Paid / 2; }
	if (IsLot(Of.House)) { return Full / 100 * (90 + Of.Quality * 20 / (100 * BuildStages)); }
	int Percent = IsRunDown(Of.House) ? RunDownPercent : 100;
	if (IsRunDown(Of.House)) { for (int Part = 0; Part < FixJobs; ++Part) { Percent += ((Of.Fixed >> Part) & 1) * 3; } Percent += Of.Quality * 20 / (100 * FixJobs); }
	return Full / 100 * Percent;
}

const Estate* Sim::EstateOf(PersonId PlayerId, int House) const
{
	const Player* Who = FindPlayer(PlayerId);
	if (Who) { for (const Estate& Of : Who->Estates) { if (Of.House == House) { return &Of; } } }
	return nullptr;
}
Estate* Sim::MyEstate(Player& Who, int House) { for (Estate& Of : Who.Estates) { if (Of.House == House) { return &Of; } } return nullptr; }
const Estate* Sim::EstateOn(int Lot) const
{
	for (const Player& Who : Humans) { for (const Estate& Of : Who.Estates) { if (IsLot(Of.House) && LotOf(Of.House) == Lot) { return &Of; } } }
	return nullptr;
}
int Sim::HouseOnLot(int Lot) const
{
	if (const Estate* Of = EstateOn(Lot)) { return Of->House; }
	for (int House : MovedIn) { if (IsLot(House) && LotOf(House) == Lot) { return House; } }
	return -1;
}

// Nobody lives in a house that's for sale, being built or owned by a player.
bool Sim::IsVacant(int House) const
{
	if (House >= 0 && Gone.count(House)) { return true; }
	if (House < 0 || MovedIn.count(House)) { return false; }
	return IsLot(House) || Luck::Scramble(House, 0, 500) % static_cast<unsigned>(OneInHouses) == 0;
}
bool Sim::IsForSale(int House) const
{
	if (!IsVacant(House)) { return false; }
	if (IsLot(House)) { return HouseOnLot(LotOf(House)) < 0; }
	return std::none_of(Humans.begin(), Humans.end(), [&](const Player& Who) { return EstateOf(Who.Id, House) != nullptr; });
}

int Sim::MaterialsFor(const Player& Who, int Cost, int& BoardsUsed) const
{
	Cost = PriceAt(MillWork, PriceAt(Plant, Cost));
	BoardsUsed = std::min(Who.Boards, Cost / 2 / BoardWorth);
	return Cost - BoardsUsed * BoardWorth;
}

void Sim::PropertyChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	const auto Offer = [&Out](Act What, int Extra, const std::string& Label) { Choice Next; Next.What = What; Next.Extra = Extra; Next.Label = Label; Out.push_back(Next); };
	const int House = Who.Inside >= 0 ? Who.Inside : Who.Inside == -1 ? Here.House : -1;
	if (House < 0) { return; }
	const Estate* Of = EstateOf(Who.Id, House);
	if (!Of)
	{
		if (!IsForSale(House)) { return; }
		if (IsLot(House)) { Offer(Act::BuyLot, House, "Buy this empty lot (" + Worth(LotCost) + ")"); return; }
		const int Price = ValueOf(House) / 100 * (IsRunDown(House) ? RunDownPercent : 100), Down = Price / 5, Daily = (Price - Down) * 11 / 10 / Installments;
		Offer(Act::BuyHouse, 1, std::string("Buy this ") + (IsRunDown(House) ? "run-down house" : "house") + " (" + Worth(Price) + ")");
		Offer(Act::BuyHouse, 0, "Buy it with a mortgage (" + Worth(Down) + " down, " + Worth(Daily) + " a day for " + std::to_string(Installments) + " days)");
		return;
	}
	const auto Materials = [&](int Cost) { int Used = 0; const int Money = MaterialsFor(Who, Cost, Used); return " (" + Worth(Money) + (Used ? " and " + std::to_string(Used) + " of your boards)" : ")"); };
	if (Of->Stage < 0)
	{
		static const char* const Plans[] = {"a cabin", "a small house", "a family house", "a big house"};
		for (int Nice = 1; Nice <= 4; ++Nice) { Offer(Act::PlanHouse, Nice, std::string("Plan ") + Plans[Nice - 1] + " (about " + Worth(ValueOf(House + Nice) / 100 * BuildPercent) + " to build, worth " + Worth(ValueOf(House + Nice)) + ")"); }
		return;
	}
	if (Of->Stage < BuildStages)
	{
		if (Clock >= Of->Ready) { Offer(Act::BuildStage, Of->Stage, std::string(Stages[Of->Stage].Label) + Materials(ValueOf(House) / 100 * BuildPercent / BuildStages)); }
		return;
	}
	const bool bHome = Who.Lives == static_cast<int>(Home::House) && Who.HomeHouse == House;
	if (IsRunDown(House)) { for (int Part = 0; Part < FixJobs; ++Part) { if (((Of->Fixed >> Part) & 1) == 0) { Offer(Act::FixHouse, Part, std::string(Repairs[Part].Label) + Materials(ValueOf(House) / 40)); } } }
	if (Who.Inside != -1) { return; }
	if (Of->Offer > 0)
	{
		Offer(Act::AcceptOffer, 0, "Take the offer of " + Worth(Of->Offer));
		Offer(Act::DeclineOffer, 0, "Turn down the offer of " + Worth(Of->Offer));
	}
	if (bHome) { return; }
	if (!Of->Rented && !Of->Asking) { Offer(Act::MoveIn, 0, "Move in"); Offer(Act::GoIn, 0, "Go inside"); }
	if (Of->Asking) { Offer(Act::Unlist, 0, "Take it off the market"); }
	else if (!Of->Rented) { for (int Percent : {90, 100, 115}) { Offer(Act::ListHouse, Percent, std::string("Put it up for sale at ") + Worth(WorthOf(*Of) / 100 * Percent) + (Percent == 90 ? ", to sell fast" : Percent == 100 ? "" : ", and wait")); } }
	if (!Of->Asking) { Offer(Act::RentOut, 0, Of->Rented ? "End the rental" : "Rent it out (" + Worth(WorthOf(*Of) / 160) + " a day)"); }
}

std::string Sim::DoProperty(Player& Who, const Nearby& Here, Act What, int Extra)
{
	const int House = Who.Inside >= 0 ? Who.Inside : Here.House;
	Estate* Of = MyEstate(Who, House);
	const auto Work = [&](const PartFacts& Part, int Number, int Cost) -> std::string
	{
		int Used = 0;
		const int Money = MaterialsFor(Who, Cost, Used);
		if (Who.Tired >= 95) { return "You're too worn out to hold a hammer."; }
		if (!Pay(Who, Money)) { return "You need " + Worth(Money) + " for materials."; }
		Who.Boards -= Used;
		Of->Paid += Money;
		Nearby Site = Here;
		Site.House = House;
		BeginGame(Who, Part.What, Site, HouseSubject + Number);
		return std::string();
	};
	switch (What)
	{
	case Act::BuyLot:
	{
		if (!Pay(Who, LotCost)) { return "You need " + Worth(LotCost) + "."; }
		Estate Fresh;
		Fresh.House = FirstLot + LotOf(House) * 10;
		Fresh.Paid = LotCost;
		Fresh.Stage = -1;
		Who.Estates.push_back(Fresh);
		return "Grass, a stake in each corner, and it's yours. Now decide what to build.";
	}
	case Act::PlanHouse:
		Of->House = FirstLot + LotOf(House) * 10 + Extra;
		Of->Stage = 0;
		Of->Ready = Clock;
		return "The plans are stamped. Seven jobs from here to the front door.";
	case Act::BuildStage: return Work(Stages[Of->Stage], Of->Stage, ValueOf(House) / 100 * BuildPercent / BuildStages);
	case Act::FixHouse: return Work(Repairs[Extra], Extra, ValueOf(House) / 40);
	case Act::BuyHouse:
	{
		const int Price = ValueOf(House) / 100 * (IsRunDown(House) ? RunDownPercent : 100), Down = Extra ? Price : Price / 5;
		if (!Extra && Who.Bills > 0 && Who.PowerOff) { return "The bank sees the unpaid bills and says no."; }
		if (!Pay(Who, Down)) { return "You need " + Worth(Down) + "."; }
		Estate Fresh;
		Fresh.House = House;
		Fresh.Paid = Price;
		Fresh.Owed = (Price - Down) * 11 / 10;
		Fresh.Payment = Fresh.Owed / Installments;
		Who.Estates.push_back(Fresh);
		return IsRunDown(House) ? "You have the keys. It needs wiring, pipes, cabinets, floors and paint before anybody pays full price for it." : "You have the keys. Move in, rent it out, or wait for a better price.";
	}
	case Act::MoveIn:
		if (Who.Inside != -1) { StepOutside(Who.Id); }
		Who.Lives = static_cast<int>(Home::House);
		Who.HomeHouse = House;
		Who.RentLate = Who.PowerOff = Who.Groceries = Who.Strikes = 0;
		for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Who.Hidden[Index] = Who.BagsHidden[Index] = 0; }
		Felt(Who, Moment::OwnPlace);
		return "Your name is on the mailbox.";
	case Act::RentOut:
		Of->Rented = Of->Rented ? 0 : 1;
		return Of->Rented ? "A couple with a van full of boxes moves in. The rent comes every morning." : "They're out by noon. It's empty again.";
	case Act::ListHouse:
		Of->Asking = WorthOf(*Of) / 100 * Extra;
		return "There's a sign out front. Come back when somebody makes an offer.";
	case Act::Unlist: Of->Asking = Of->Offer = 0; return "You pull the sign out of the grass.";
	case Act::DeclineOffer: Of->Offer = 0; return "You tell them no. Somebody else might pay more.";
	case Act::AcceptOffer:
	{
		const int Price = Of->Offer * (100 - AgentPercent) / 100, Money = Price - Of->Owed;
		if (Money < 0 && !Pay(Who, -Money)) { return "That wouldn't even cover what you owe the bank."; }
		const int Profit = Price - Of->Paid;
		if (Money > 0) { Earn(Who, Money, true); }
		Felt(Who, Moment::Sold);
		++Who.Feats[static_cast<int>(Feat::HousesSold)];
		MovedIn.insert(House); // and somebody new moves in
		if (Gone.erase(House)) { ++Turnover[House]; }
		Supply[Market] = std::min(100, SupplyOf(Market) + 20); // sell too many too fast and buyers get picky
		Who.Estates.erase(Who.Estates.begin() + (Of - Who.Estates.data()));
		return "Sold. The agent takes " + std::to_string(AgentPercent) + "%. " + (Money > 0 ? Worth(Money) + " goes in the bank. " : std::string()) + (Profit >= 0 ? "You made " + Worth(Profit) + " on it." : "You lost " + Worth(-Profit) + " on it.");
	}
	default: return std::string();
	}
}

std::string Sim::Repaired(Player& Who, int House, int Part, float Quality)
{
	Estate* Of = MyEstate(Who, House);
	if (!Of) { return std::string(); }
	Tire(Who, 8, 15);
	Practise(Who.Id, Skill::Work, 5 + static_cast<int>(8.f * Quality));
	Did(Who, WantKind::FixHouse);
	const int Score = static_cast<int>(100.f * Quality);
	const std::string Text = Quality >= 0.8f ? "That came out right." : Quality >= 0.4f ? "It'll do. A buyer might notice." : "It's crooked, and anybody can see it.";
	Of->Quality += Score;
	if (Of->Stage >= BuildStages)
	{
		if ((Of->Fixed >> Part) & 1) { Of->Quality -= Score; return std::string(); }
		Of->Fixed |= 1 << Part;
		return Text + (Of->Fixed == AllFixed ? " That was the last job. The house is worth about " + Worth(WorthOf(*Of)) + " now." : "");
	}
	const bool bSlab = Of->Stage == 1;
	Of->Ready = Clock + (bSlab ? 12 : 2);
	if (++Of->Stage < BuildStages) { return Text + (bSlab ? " The concrete needs until " + std::to_string(Of->Ready % 24) + ":00 to harden." : std::string(" Next: ") + Stages[Of->Stage].Label + "."); }
	++Who.Feats[static_cast<int>(Feat::HousesBuilt)];
	return Text + " It's a house. It's worth about " + Worth(WorthOf(*Of)) + ".";
}

void Sim::UpdateEstates(Player& Who)
{
	if (Clock % 24 != 9) { return; }
	for (size_t Index = 0; Index < Who.Estates.size();)
	{
		Estate& Of = Who.Estates[Index];
		if (Of.Owed > 0)
		{
			const int Due = std::min(Of.Owed, Of.Payment + 1);
			if (Pay(Who, Due)) { Of.Owed -= Due; Of.Late = 0; if (Of.Owed == 0) { Tell(Who.Id, "The mortgage is paid off. The house is all yours."); } }
			else
			{
				Strain(Who, 8);
				if (++Of.Late >= PaymentsMissed)
				{
					Tell(Who.Id, "You missed five mortgage payments. The bank takes the house.");
					const int House = Of.House;
					if (Who.Lives == static_cast<int>(Home::House) && Who.HomeHouse == House) { LoseHome(Who); }
					else if (Who.Inside == House) { StepOutside(Who.Id); }
					Who.Estates.erase(Who.Estates.begin() + static_cast<std::ptrdiff_t>(Index));
					Felt(Who, Moment::BadNews);
					continue;
				}
				Tell(Who.Id, "You missed a mortgage payment. After five, the bank takes the house.");
			}
		}
		if (Of.Rented)
		{
			Earn(Who, WorthOf(Of) / 160, true);
			if (Roll() < 0.03f)
			{
				const int Cost = std::max(20, WorthOf(Of) / 100);
				Who.Stashed = std::max(0, Who.Stashed - Cost);
				Tell(Who.Id, "Your tenants called. Something broke, and fixing it cost " + Worth(Cost) + ".");
			}
		}
		if (Of.Asking > 0 && Of.Offer == 0)
		{
			const int Percent = Of.Asking * 100 / std::max(1, WorthOf(Of));
			if (Roll() < (Percent <= 92 ? 0.6f : Percent <= 104 ? 0.35f : 0.12f))
			{
				Of.Offer = Of.Asking / 100 * (92 + static_cast<int>(Roll() * 9.f)) * (100 - std::max(0, SupplyOf(Market) - 45) / 2) / 100;
				Tell(Who.Id, "Somebody offers " + Worth(Of.Offer) + " for your house. Go there to answer.");
			}
		}
		++Index;
	}
}
}
