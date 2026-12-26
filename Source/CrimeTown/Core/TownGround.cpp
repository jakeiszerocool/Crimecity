// The land itself: trees you can cut down, sell, saw and plant again, and ground you can dig, move and bury things in.
// Trees and squares are known by where they stand. The game world draws what this remembers.
#include "TownSim.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace Town
{
namespace
{
constexpr int MostLogs = 12;       // on the trailer behind you
constexpr int MostEarth = 8;       // loads in the wheelbarrow
constexpr int DeepestStep = -12;   // three meters
constexpr int HighestStep = 12;
constexpr int GrowHours = 14 * 24; // sapling to tree
constexpr int LogPrice = 11;
constexpr int SawFee = 2;
constexpr int BoardsPerLog = 6;
constexpr int BoardPrice = 3;
constexpr int Mill = 13;           // index into Workplaces()
constexpr int Across = 8000;       // meters covered by the numbering
constexpr int South = 2500;        // meters south of downtown that still count

std::string Coins(int Amount) { return "$" + std::to_string(Amount); }
}

// North is minus Y, as in the art kit. The numbering covers 4 km west and east, 2.5 km south and 5.5 km north.
int Sim::LandNumber(float X, float Y)
{
	const float West = X / 100.f + static_cast<float>(Across / 2), Up = -Y / 100.f + static_cast<float>(South);
	if (!(West >= 0.f && West < static_cast<float>(Across - 1) && Up >= 0.f && Up < static_cast<float>(Across - 1))) { return -1; }
	return static_cast<int>(std::lround(West)) * Across + static_cast<int>(std::lround(Up));
}

void Sim::LandSpot(int Number, float& X, float& Y)
{
	X = static_cast<float>(Number / Across - Across / 2) * 100.f;
	Y = static_cast<float>(South - Number % Across) * 100.f;
}

int Sim::TreeState(int Number) const
{
	const auto Found = Trees.find(Number);
	return Found == Trees.end() ? 0 : Found->second < 0 ? 2 : 1;
}
int Sim::GroundAt(int Number) const
{
	const auto Found = Ground.find(Number);
	return Found == Ground.end() ? 0 : Found->second;
}

void Sim::LandChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	if (Who.Inside != -1) { return; }
	const auto Offer = [&Out](Act What, const std::string& Label) { Choice Next; Next.What = What; Next.Label = Label; Out.push_back(Next); };
	const bool bSaw = Who.Bag.count(ThingCalled("a chainsaw")) > 0, bAxe = Who.Bag.count(ThingCalled("an axe")) > 0;
	if (Here.Tree >= 0 && TreeState(Here.Tree) == 0 && (bSaw || bAxe)) { Offer(Act::ChopTree, bSaw ? "Cut this tree down" : "Chop this tree down"); }
	if (Here.Tree >= 0 && TreeState(Here.Tree) == 1 && Who.Bag.count(ThingCalled("a sapling"))) { Offer(Act::PlantTree, "Plant a sapling by the stump"); }
	if (Here.Work == Mill)
	{
		if (Who.Logs > 0)
		{
			Offer(Act::SellLogs, "Sell your " + std::to_string(Who.Logs) + (Who.Logs == 1 ? " log" : " logs") + " (" + Coins(Who.Logs * PriceAt(Mill, LogPrice)) + ")");
			Offer(Act::SawLogs, "Have them sawn into " + std::to_string(Who.Logs * BoardsPerLog) + " boards (" + Coins(Who.Logs * SawFee) + ")");
		}
		if (Who.Boards > 0) { Offer(Act::SellBoards, "Sell your " + std::to_string(Who.Boards) + (Who.Boards == 1 ? " board" : " boards") + " (" + Coins(Who.Boards * BoardPrice) + ")"); }
	}
	if (Here.Ground < 0 || Who.Bag.count(ThingCalled("a shovel")) == 0) { return; }
	const int Step = GroundAt(Here.Ground);
	if (Step > DeepestStep && Who.Earth < MostEarth) { Offer(Act::DigGround, "Dig here"); }
	if (Step < HighestStep && Who.Earth > 0) { Offer(Act::RaiseGround, "Dump dirt here (" + std::to_string(Who.Earth) + (Who.Earth == 1 ? " load)" : " loads)")); }
	const bool bBuried = Buried.count(Here.Ground) > 0;
	const bool bHolding = !Who.Bag.empty() || Who.Carried > 0 || Who.Goods[0] + Who.Goods[1] + Who.Goods[2] + Who.Bagged[0] + Who.Bagged[1] + Who.Bagged[2] > 0;
	if (Step <= -2 && !bBuried && bHolding) { Offer(Act::BuryBag, "Bury what you're carrying"); }
	if (bBuried) { Offer(Act::DigUpBag, "Dig up what's buried here"); }
}

std::string Sim::DoLand(Player& Who, const Nearby& Here, Act What)
{
	switch (What)
	{
	case Act::ChopTree:
		if (Who.Tired >= 95) { return "You're too worn out to swing at anything."; }
		BeginGame(Who, Task::FellTree, Here, TreeSubject, Who.Bag.count(ThingCalled("a chainsaw")) ? 3 : 5);
		return std::string();
	case Act::PlantTree:
	{
		const auto Held = Who.Bag.find(ThingCalled("a sapling"));
		if (--Held->second.Count <= 0) { Who.Bag.erase(Held); }
		Trees[Here.Tree] = -Clock;
		Tire(Who, 2, 6);
		Strain(Who, -4);
		return "Two weeks from now that's a tree.";
	}
	case Act::SellLogs:
	{
		const int Money = Who.Logs * PriceAt(Mill, LogPrice);
		Supply[Mill] = std::min(100, SupplyOf(Mill) + 1 + Who.Logs / 4);
		Who.Logs = 0;
		Earn(Who, Money, false);
		return "The yard boss counts them and hands you " + Coins(Money) + ".";
	}
	case Act::SawLogs:
		if (!Pay(Who, Who.Logs * SawFee)) { return "You can't pay the saw fee."; }
		Who.Boards += Who.Logs * BoardsPerLog;
		Who.Logs = 0;
		return "They come off the green chain still warm. Boards cut the cost of building and repairs.";
	case Act::SellBoards:
	{
		const int Money = Who.Boards * BoardPrice;
		Who.Boards = 0;
		Earn(Who, Money, false);
		return "Sold, for " + Coins(Money) + ".";
	}
	case Act::DigGround:
	{
		if (Who.Tired >= 95) { return "You're too worn out to dig."; }
		int& Step = Ground[Here.Ground];
		if (--Step == 0) { Ground.erase(Here.Ground); }
		++Who.Earth;
		Tire(Who, 1, 4);
		Practise(Who.Id, Skill::Endurance, 1);
		if (Buried.count(Here.Ground)) { return "The shovel hits something. There's a bag down here."; }
		if (Roll() < 0.03f && PutInBag(Who, ThingCalled("an old coin"), 45)) { return "Something shines in the dirt. It's an old coin."; }
		return std::string();
	}
	case Act::RaiseGround:
	{
		int& Step = Ground[Here.Ground];
		if (++Step == 0) { Ground.erase(Here.Ground); }
		--Who.Earth;
		Tire(Who, 1, 3);
		return std::string();
	}
	case Act::BuryBag:
	{
		Cache& Hole = Buried[Here.Ground];
		Hole.Cash = Who.Carried;
		Who.Carried = 0;
		for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Hole.Goods[Index] = Who.Goods[Index]; Hole.Bagged[Index] = Who.Bagged[Index]; Who.Goods[Index] = Who.Bagged[Index] = 0; }
		for (auto Next = Who.Bag.begin(); Next != Who.Bag.end();)
		{
			if (Things()[static_cast<size_t>(Next->first)].Use == ThingUse::Keep) { ++Next; continue; } // you'll need the shovel
			Hole.Things[Next->first] = Next->second;
			Next = Who.Bag.erase(Next);
		}
		return "Nobody will find it unless they dig right here. Remember the spot.";
	}
	default:
	{
		const auto Found = Buried.find(Here.Ground);
		Cache& Hole = Found->second;
		Who.Carried += Hole.Cash;
		Hole.Cash = 0;
		for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { Who.Goods[Index] += Hole.Goods[Index]; Who.Bagged[Index] += Hole.Bagged[Index]; Hole.Goods[Index] = Hole.Bagged[Index] = 0; }
		for (auto Next = Hole.Things.begin(); Next != Hole.Things.end();)
		{
			while (Next->second.Count > 0 && PutInBag(Who, Next->first, Next->second.Value / Next->second.Count)) { Next->second.Value -= Next->second.Value / Next->second.Count; --Next->second.Count; }
			if (Next->second.Count > 0) { ++Next; } else { Next = Hole.Things.erase(Next); }
		}
		if (!Hole.Things.empty()) { return "Your bag is full. The rest is still down there."; }
		Buried.erase(Found);
		return "It's all still here.";
	}
	}
}

std::string Sim::Felled(Player& Who, const Nearby& Here, int Tree, float Quality)
{
	if (Tree < 0 || TreeState(Tree) != 0) { return "Somebody else got to it first."; }
	Trees[Tree] = Clock;
	const int Cut = 1 + static_cast<int>(3.f * Quality + 0.5f), Room = MostLogs - Who.Logs, Got = std::min(Cut, Room);
	Who.Logs += Got;
	++Who.Feats[static_cast<int>(Feat::TreesCut)];
	Practise(Who.Id, Skill::Work, 2 + static_cast<int>(4.f * Quality));
	Practise(Who.Id, Skill::Endurance, 4);
	Tire(Who, Who.Bag.count(ThingCalled("a chainsaw")) ? 3 : 7, 12);
	Did(Who, WantKind::CutTree);
	if (Here.Yard) { Commit(Deed::Robbery, Who.Id, Nobody, Place::City, Here.Witnesses, true); } // that was somebody's tree
	std::string Text = "It cracks, leans and comes down. ";
	if (Quality < 0.3f && Roll() < 0.2f) { Who.Harm += 15; Text = "It twists and the butt kicks back into you. "; Scare(Who, Dread::Violence); }
	return Text + (Got == 0 ? "You have no room for more logs." : "You load " + std::to_string(Got) + (Got == 1 ? " log." : " logs."));
}

void Sim::UpdateLand()
{
	if (Clock % 24 != 5) { return; }
	for (auto Next = Trees.begin(); Next != Trees.end();) { if (Next->second < 0 && Clock + Next->second >= GrowHours) { Next = Trees.erase(Next); } else { ++Next; } }
}
}
