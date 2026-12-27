// Loot: what turns up in trash, mail, parked cars, lost wallets and pockets, what it is worth, and who buys it.
// What a place holds comes from its number and the day, so loading an old save never changes it.
#include "TownSim.h"
#include <algorithm>
#include <cstring>

namespace Town
{
namespace
{
struct Odds { int What; int Weight; }; // What is an index into Things()

unsigned Churn(int Id, int Day, unsigned Salt)
{
	unsigned Value = static_cast<unsigned>(Id) * 3266489917u + static_cast<unsigned>(Day) * 668265263u + Salt * 374761393u + 131u;
	Value ^= Value >> 15; Value *= 2246822519u; Value ^= Value >> 13; Value *= 2654435761u; Value ^= Value >> 16;
	return Value;
}
template <size_t Count> int Draw(const Odds (&Table)[Count], unsigned Number)
{
	int Total = 0;
	for (const Odds& Next : Table) { Total += Next.Weight; }
	int Left = static_cast<int>(Number % static_cast<unsigned>(Total));
	for (const Odds& Next : Table) { if (Left < Next.Weight) { return Next.What; } Left -= Next.Weight; }
	return Table[0].What;
}

enum : int { Tv, Console, Silver, Laptop, Jewels, Watch, Painting, Phone, Stereo, Drill, Copper, Jacket, Shades, Rod, Card, Ring, Sandwich, Soda, Picks };
constexpr Odds InTrash[] = {{Copper, 30}, {Sandwich, 22}, {Shades, 14}, {Picks, 8}, {Drill, 6}, {Jacket, 5}, {Card, 1}};
constexpr Odds InCar[] = {{Shades, 26}, {Soda, 18}, {Stereo, 16}, {Phone, 12}, {Drill, 10}, {Jacket, 9}, {Rod, 8}, {Picks, 6}, {Laptop, 5}, {Watch, 1}};
constexpr Odds InMail[] = {{Phone, 10}, {Shades, 14}, {Console, 5}, {Card, 2}, {Watch, 1}};
constexpr Odds OnPerson[] = {{Phone, 20}, {Shades, 10}, {Watch, 2}, {Ring, 1}};

int HoursToRefill(StashKind What)
{
	switch (What)
	{
	case StashKind::Trash: return 72;
	case StashKind::Car: return 48;
	case StashKind::Door: return 2;
	default: return 24;
	}
}
std::string InDollars(int Amount) { return "$" + std::to_string(Amount); }
constexpr float FriendTrust = 40.f;
}

const std::vector<ThingFacts>& Things()
{
	// Saved by position, so add new ones at the end.
	static const std::vector<ThingFacts> List = {
		{"a television", 90, 5, ThingUse::Sell, Rarity::Uncommon}, {"a game console", 120, 2, ThingUse::Sell, Rarity::Rare}, {"a silverware set", 150, 2, ThingUse::Sell, Rarity::Rare}, {"a laptop", 180, 1, ThingUse::Sell, Rarity::Rare},
		{"a jewelry box", 260, 1, ThingUse::Sell, Rarity::Rare}, {"a gold watch", 380, 1, ThingUse::Sell, Rarity::VeryRare}, {"a painting", 600, 4, ThingUse::Sell, Rarity::VeryRare}, {"a phone", 110, 1, ThingUse::Sell, Rarity::Uncommon},
		{"a car stereo", 60, 1, ThingUse::Sell, Rarity::Uncommon}, {"a power drill", 70, 2, ThingUse::Sell, Rarity::Uncommon}, {"a coil of copper wire", 24, 1, ThingUse::Sell, Rarity::Common}, {"a leather jacket", 85, 2, ThingUse::Sell, Rarity::Uncommon},
		{"sunglasses", 18, 1, ThingUse::Sell, Rarity::Common}, {"a fishing rod", 55, 2, ThingUse::Sell, Rarity::Uncommon}, {"a rare baseball card", 240, 1, ThingUse::Sell, Rarity::VeryRare}, {"a wedding ring", 320, 1, ThingUse::Sell, Rarity::VeryRare},
		{"a wrapped sandwich", 0, 1, ThingUse::Eat, Rarity::Common}, {"an energy drink", 0, 1, ThingUse::Wake, Rarity::Common}, {"a set of lockpicks", 0, 1, ThingUse::Pick, Rarity::Uncommon},
		{"an axe", 0, 2, ThingUse::Keep, Rarity::Uncommon}, {"a chainsaw", 0, 3, ThingUse::Keep, Rarity::Rare}, {"a shovel", 0, 2, ThingUse::Keep, Rarity::Common}, {"a sapling", 0, 1, ThingUse::Keep, Rarity::Common}, {"a rebuilt radio", 95, 2, ThingUse::Sell, Rarity::Uncommon}, {"an old coin", 45, 1, ThingUse::Sell, Rarity::Uncommon},
		{"a bandage", 0, 0, ThingUse::Treat, Rarity::Common}, {"a bottle of disinfectant", 0, 1, ThingUse::Treat, Rarity::Common}, {"a suture kit", 0, 1, ThingUse::Treat, Rarity::Uncommon}, {"a splint", 0, 1, ThingUse::Treat, Rarity::Common}, {"a painkiller", 0, 0, ThingUse::Treat, Rarity::Common}};
	return List;
}

const char* ToText(Rarity Tier)
{
	static const char* const Names[] = {"Common", "Uncommon", "Rare", "Very rare"};
	return Names[static_cast<int>(Tier)];
}

int ThingCalled(const char* Name)
{
	for (size_t Index = 0; Index < Things().size(); ++Index) { if (std::strcmp(Things()[Index].Name, Name) == 0) { return static_cast<int>(Index); } }
	return -1;
}

Haul Sim::HaulOf(StashKind What, int Id, int Day)
{
	Haul Out;
	const auto Chance = [&](unsigned Salt, unsigned Percent) { return Churn(Id, Day, Salt) % 100u < Percent; };
	const auto Cash = [&](int Low, int High) { return Low + static_cast<int>(Churn(Id, Day, 9) % static_cast<unsigned>(High - Low + 1)); };
	switch (What)
	{
	case StashKind::Trash:
		if (Chance(1, 20)) { Out.Cash = Cash(1, 6); }
		if (Chance(2, 32)) { Out.Things.push_back(Draw(InTrash, Churn(Id, Day, 3))); }
		break;
	case StashKind::Dumpster:
		for (unsigned Index = 0; Index < 2; ++Index) { if (Chance(10 + Index, 45)) { Out.Things.push_back(Draw(InTrash, Churn(Id, Day, 20 + Index))); } }
		break;
	case StashKind::Mailbox:
		if (Chance(1, 22)) { Out.Cash = Cash(10, 50); } // somebody's birthday card
		else if (Chance(2, 14)) { Out.Things.push_back(Draw(InMail, Churn(Id, Day, 3))); }
		break;
	case StashKind::Car:
		if (Chance(1, 55)) { Out.Cash = Cash(2, 25); }
		for (unsigned Index = 0; Index < 2; ++Index) { if (Chance(10 + Index, Index == 0 ? 70 : 25)) { Out.Things.push_back(Draw(InCar, Churn(Id, Day, 20 + Index))); } }
		if (Chance(30, 12)) { Out.Things.push_back(ThingCalled("a bandage")); Out.Things.push_back(ThingCalled("a painkiller")); } // a first-aid kit under the seat
		break;
	case StashKind::Wallet: Out.Cash = Cash(15, 90); break;
	default: break;
	}
	return Out;
}

bool Sim::IsSearched(StashKind What, int Id) const
{
	const auto Found = Searched.find({static_cast<int>(What), Id});
	return Found != Searched.end() && Clock - Found->second < HoursToRefill(What);
}
void Sim::MarkSearched(StashKind What, int Id) { Searched[{static_cast<int>(What), Id}] = Clock; }

void Sim::UpdateLoot()
{
	for (auto Next = Searched.begin(); Next != Searched.end();)
	{
		if (Clock - Next->second >= HoursToRefill(static_cast<StashKind>(Next->first.first))) { Next = Searched.erase(Next); }
		else { ++Next; }
	}
}

// Carrying

int Sim::BagRoom(PersonId PlayerId) const
{
	const Player* Who = FindPlayer(PlayerId);
	if (!Who) { return 0; }
	int Used = 0;
	for (const auto& Held : Who->Bag) { Used += Held.second.Count * Things()[static_cast<size_t>(Held.first)].Size; }
	return 8 + 2 * Who->Traits[static_cast<int>(Base::Strength)] + (Has(PlayerId, Perk::BigBag) ? 4 : 0) + 2 * CrewSize(PlayerId) - Used;
}

bool Sim::PutInBag(Player& Who, int Thing, int Value)
{
	if (BagRoom(Who.Id) < Things()[static_cast<size_t>(Thing)].Size) { return false; }
	HeldThings& Held = Who.Bag[Thing];
	++Held.Count;
	Held.Value += Value;
	return true;
}

std::string Sim::BagText(PersonId PlayerId) const
{
	const Player* Who = FindPlayer(PlayerId);
	if (!Who || Who->Bag.empty()) { return std::string(); }
	std::string Out;
	int Worth = 0;
	for (const auto& Held : Who->Bag)
	{
		Out += (Out.empty() ? "" : ", ") + std::string(Things()[static_cast<size_t>(Held.first)].Name) + (Held.second.Count > 1 ? " x" + std::to_string(Held.second.Count) : "");
		Worth += Held.second.Value;
	}
	if (Out[0] >= 'a' && Out[0] <= 'z') { Out[0] = static_cast<char>(Out[0] - 'a' + 'A'); }
	return Out + (Worth > 0 ? "\nWorth about " + InDollars(Worth) + " new. A gangster, or a friend who doesn't ask, will buy it for less." : "");
}

std::string Sim::Receive(Player& Who, const Haul& Found)
{
	std::string Text;
	if (Found.Cash > 0) { Earn(Who, Found.Cash, false); Text = InDollars(Found.Cash); }
	bool bFull = false;
	for (int Thing : Found.Things)
	{
		if (!PutInBag(Who, Thing, Things()[static_cast<size_t>(Thing)].Value)) { bFull = true; continue; }
		Text += (Text.empty() ? "" : " and ") + std::string(Things()[static_cast<size_t>(Thing)].Name);
	}
	Text = Text.empty() ? std::string() : "You find " + Text + ".";
	if (bFull) { Text += (Text.empty() ? "" : " ") + std::string("Your bag is too full for the rest."); }
	return Text;
}

// Searching

std::string Sim::OpenStash(Player& Who, const Nearby& Here, bool bWon)
{
	const StashKind What = Here.StashOf;
	if (IsSearched(What, Here.Stash)) { return "Somebody got here first."; }
	MarkSearched(What, Here.Stash);
	if (What == StashKind::Mailbox || What == StashKind::Car)
	{
		Commit(Deed::Robbery, Who.Id, Nobody, Place::City, Here.Witnesses, true);
		Practise(Who.Id, Skill::Sneaking, Here.Witnesses.empty() ? 6 : 3);
	}
	if (!bWon) { Practise(Who.Id, Skill::Streetwise, 3); return "The pick snaps and the car starts honking. Time to go."; }
	if (What == StashKind::Car) { Practise(Who.Id, Skill::Streetwise, 6); }
	if (What == StashKind::Trash || What == StashKind::Dumpster) { Did(Who, WantKind::Scavenge); Who.Grime = std::min(100, Who.Grime + 6); }
	Haul Found = HaulOf(What, Here.Stash, Clock / 24);
	// Bad luck has a limit: after three empty ones in a row, the next always holds something.
	for (int Again = 1; Again < 50 && Found.Cash == 0 && Found.Things.empty() && Who.Dry >= 3; ++Again) { Found = HaulOf(What, Here.Stash, Clock / 24 + 5000 * Again); }
	if (Found.Cash == 0 && Found.Things.empty()) { ++Who.Dry; return What == StashKind::Mailbox ? "Bills and a pizza coupon." : "Nothing worth keeping."; }
	Who.Dry = 0;
	return Receive(Who, Found);
}

std::string Sim::LiftPocket(Player& Who, const Nearby& Here, bool bWon)
{
	const PersonId Victim = Here.Who;
	const std::string Name = NameOf(Victim);
	MarkSearched(StashKind::Pocket, Victim);
	std::vector<PersonId> Others = Here.Witnesses;
	Others.erase(std::remove(Others.begin(), Others.end(), Victim), Others.end());
	if (!bWon)
	{
		Practise(Who.Id, Skill::Sneaking, 3);
		Commit(Deed::Robbery, Who.Id, Victim, FindNpc(Victim)->Where, Others, true);
		return Name + " grabs your wrist. \"What do you think you're doing?\"";
	}
	Practise(Who.Id, Skill::Sneaking, 12);
	Commit(Deed::Robbery, Who.Id, Nobody, FindNpc(Victim)->Where, Others, true); // the victim never knows
	Haul Found;
	Found.Cash = 6 + static_cast<int>(Roll() * 40.f);
	if (Roll() < 0.3f) { Found.Things.push_back(Draw(OnPerson, static_cast<unsigned>(Roll() * 10000.f))); }
	return Receive(Who, Found) + (Others.empty() ? "" : " Somebody was watching.");
}

// What you can do with it all

float Sim::BuyerRate(PersonId PlayerId, PersonId NpcId) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person || !Person->Alive || IsLaw(*Person) || Person->Job == Role::Guard || !WillDeal(NpcId, PlayerId)) { return 0.f; }
	const float Skilled = 0.02f * static_cast<float>(SkillLevel(PlayerId, Skill::Streetwise));
	const float Haggles = LeanOf(*Person, Bent::Haggles);
	if (Person->Job == Role::Gangster) { return (0.5f + Skilled) * Haggles; }
	return Person->Personality.Honesty < 0.5f && OpinionOf(NpcId, PlayerId).Trust >= FriendTrust / LeanOf(*Person, Bent::Daring) ? (0.35f + Skilled) * Haggles : 0.f;
}

void Sim::LootChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	const auto Offer = [&Out](Act What, int Extra, const std::string& Label) { Choice Next; Next.What = What; Next.Extra = Extra; Next.Label = Label; Out.push_back(Next); };
	if (Who.Inside == -1 && Here.Stash >= 0 && !IsSearched(Here.StashOf, Here.Stash))
	{
		switch (Here.StashOf)
		{
		case StashKind::Trash: Offer(Act::SearchStash, Here.Stash, "Search the trash"); break;
		case StashKind::Dumpster: Offer(Act::SearchStash, Here.Stash, "Search the dumpster"); break;
		case StashKind::Mailbox: Offer(Act::StealStash, Here.Stash, "Go through the mail"); break;
		case StashKind::Car: Offer(Act::StealStash, Here.Stash, "Break into the car"); break;
		case StashKind::Wallet:
			Offer(Act::StealStash, Here.Stash, "Keep the wallet");
			Offer(Act::ReturnWallet, Here.Stash, "Take the wallet back to its owner");
			break;
		default: break;
		}
	}
	const Npc* Person = FindNpc(Here.Who);
	if (Person && Person->Alive && Person->HeldBy == Nobody && !IsSleeping(Here.Who))
	{
		if (!IsLaw(*Person) && Person->Job != Role::Guard && Person->CrewOf != Who.Id && !IsSearched(StashKind::Pocket, Here.Who)) { Offer(Act::PickPocket, 0, "Pick their pocket"); }
		int Worth = 0;
		for (const auto& Held : Who.Bag) { Worth += Held.second.Value * (Held.first == WantedThing() ? 2 : 1); }
		const int Price = static_cast<int>(static_cast<float>(Worth) * BuyerRate(Who.Id, Here.Who));
		if (Price > 0) { Offer(Act::SellThings, 0, "Sell what's in your bag (" + InDollars(Price) + ")"); }
	}
	for (const auto& Held : Who.Bag)
	{
		const ThingFacts& Facts = Things()[static_cast<size_t>(Held.first)];
		if (Facts.Use == ThingUse::Eat && Who.Hunger >= 10) { Offer(Act::UseThing, Held.first, std::string("Eat ") + Facts.Name); }
		if (Facts.Use == ThingUse::Wake && Who.Tired >= 10) { Offer(Act::UseThing, Held.first, std::string("Drink ") + Facts.Name); }
	}
}

std::string Sim::DoLoot(Player& Who, const Nearby& Here, Act What, int Extra)
{
	switch (What)
	{
	case Act::SearchStash: return OpenStash(Who, Here, true);
	case Act::StealStash:
		if (Here.StashOf != StashKind::Car) { return OpenStash(Who, Here, true); }
		if (Churn(Here.Stash, Clock / 24, 30) % 100u < 25u) { return "It isn't even locked. " + OpenStash(Who, Here, true); } // small-town habits
		BeginGame(Who, Task::PickLock, Here, 0, 1);
		SpendPicks(Who);
		return std::string();
	case Act::ReturnWallet:
	{
		const int Held = HaulOf(StashKind::Wallet, Here.Stash, Clock / 24).Cash;
		MarkSearched(StashKind::Wallet, Here.Stash);
		const std::vector<PersonId> Family = MeetHousehold(Here.Stash);
		if (Family.empty()) { return "Nobody lives there anymore. You leave it on the step."; }
		const PersonId Person = Family.front();
		Commit(Deed::Kindness, Who.Id, Person, Place::City, {});
		const int Reward = FindNpc(Person)->Personality.Honesty > 0.5f ? 5 + Held / 5 : 0;
		Who.Carried += Reward;
		return FindNpc(Person)->Name + " counts the money twice. It's all there." + (Reward > 0 ? " You get " + InDollars(Reward) + " for your trouble." : " You get a thank you.");
	}
	case Act::PickPocket: BeginGame(Who, Task::LiftWallet, Here); return std::string();
	case Act::SellThings:
	{
		const float Rate = BuyerRate(Who.Id, Here.Who);
		int Worth = 0;
		for (auto Next = Who.Bag.begin(); Next != Who.Bag.end();)
		{
			if (Next->second.Value <= 0) { ++Next; continue; }
			Worth += Next->second.Value * (Next->first == WantedThing() ? 2 : 1); // somebody has a buyer waiting for one of those this week
			Next = Who.Bag.erase(Next);
		}
		const int Price = static_cast<int>(static_cast<float>(Worth) * Rate);
		Earn(Who, Price, false);
		Did(Who, WantKind::SellLoot);
		Shift(*FindNpc(Here.Who), Who.Id, 2.f, 0.f, 1.f);
		Practise(Who.Id, Skill::Streetwise, 4 + Worth / 100);
		return NameOf(Here.Who) + " looks it all over and gives you " + InDollars(Price) + ".";
	}
	default:
	{
		const ThingUse Use = Things()[static_cast<size_t>(Extra)].Use;
		if (--Who.Bag[Extra].Count <= 0) { Who.Bag.erase(Extra); }
		if (Use == ThingUse::Eat) { Who.Hunger = std::max(0, Who.Hunger - 30); return "It's been in there a while, but it's food."; }
		Who.Tired = std::max(0, Who.Tired - 20);
		return "Your hands shake a little. You're awake.";
	}
	}
}

// A real set of picks makes one lock easier, and doesn't survive it.
void Sim::SpendPicks(Player& Who)
{
	const auto Held = Who.Bag.find(Picks);
	if (Held == Who.Bag.end()) { return; }
	Who.Game.Skill += 3;
	Who.Game.MaxMisses += 2;
	if (--Held->second.Count <= 0) { Who.Bag.erase(Held); }
}
}
