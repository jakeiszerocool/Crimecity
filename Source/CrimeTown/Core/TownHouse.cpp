// Being inside a house: getting in, what is worth taking, who notices, and how long until the police come.
// The game world decides who can see whom. Everything that follows from being seen is decided here.
#include "TownSim.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int HouseRest = 7 * 24; // hours before a house is worth another visit
constexpr int ItemKinds = 9;
const HouseItem AllItems[ItemKinds] = {{"a jar of cash", 45, false}, {"a television", 90, false}, {"a game console", 120, false}, {"a silverware set", 150, false}, {"a laptop", 180, false},
	{"a jewelry box", 260, false}, {"a gold watch", 380, false}, {"a painting", 600, false}, {"the money in the safe", 1100, true}};

unsigned Stir(int House, unsigned Salt)
{
	unsigned Value = static_cast<unsigned>(House) * 2246822519u + Salt * 65537u + 131u;
	Value ^= Value >> 16; Value *= 3266489917u; Value ^= Value >> 13; Value *= 668265263u; Value ^= Value >> 16;
	return Value;
}
}

std::vector<HouseItem> Sim::ItemsIn(int House)
{
	std::vector<HouseItem> Out;
	if (House < 0) { return Out; }
	const int Wealth = LookUpHouse(House).Wealth;
	for (int Index = 0; Index < 2 + Wealth; ++Index)
	{
		// Richer houses draw from further down the list.
		HouseItem Next = AllItems[std::min(ItemKinds - 1, Wealth - 1 + static_cast<int>(Stir(House, static_cast<unsigned>(Index)) % 5u))];
		Next.Value = Next.Value * (70 + static_cast<int>(Stir(House, 50u + static_cast<unsigned>(Index)) % 61u)) / 100;
		Out.push_back(Next);
	}
	return Out;
}

bool Sim::IsTaken(int House, int Item) const
{
	if (IsVacant(House)) { return true; } // nothing in there, or it's your own
	const auto Found = Emptied.find(House);
	return Found != Emptied.end() && Item >= 0 && Item < 31 && ((Found->second >> Item) & 1);
}

bool Sim::IsSleeping(PersonId NpcId) const
{
	if (IsOut(NpcId)) { return true; } // knocked out is asleep, as far as anybody else can tell
	const Npc* Person = FindNpc(NpcId);
	if (!Person || Clock < Person->AwakeUntil || !IsHome(NpcId)) { return false; }
	const int HourOfDay = Clock % 24;
	const TradeFacts* Trade = Person->Trade >= 0 ? &Trades()[static_cast<size_t>(Person->Trade)] : nullptr;
	if (Trade && Trade->Leaves > Trade->Returns) { return HourOfDay >= Trade->Returns + 1 && HourOfDay < 15; } // night shift
	if (HasQuirk(*Person, Quirk::NightOwl)) { return HourOfDay >= 2 && HourOfDay < 8; }
	return HourOfDay >= 23 || HourOfDay < 6;
}

void Sim::WakeUp(PersonId NpcId)
{
	if (Npc* Person = FindNpc(NpcId)) { Person->AwakeUntil = std::max(Person->AwakeUntil, Clock + 2); }
}

void Sim::InsideHouseChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	if (Who.Inside == -1) { return; }
	const auto Offer = [&Out](Act What, const std::string& Label) { Choice Next; Next.What = What; Next.Label = Label; Out.push_back(Next); };
	const std::vector<HouseItem> Items = ItemsIn(Who.Inside);
	if (Here.Item >= 0 && Here.Item < static_cast<int>(Items.size()) && !IsTaken(Who.Inside, Here.Item))
	{
		const HouseItem& Item = Items[static_cast<size_t>(Here.Item)];
		Offer(Act::TakeItem, std::string("Take ") + Item.Name + " (worth $" + std::to_string(Item.Value) + ")");
	}
	if (Here.AtDoor && Who.Panel) { Offer(Act::ShutAlarm, "Open the alarm panel"); }
	if (Here.AtDoor) { Offer(Act::Leave, "Go outside"); }
}

std::string Sim::DoHouse(Player& Who, const Nearby& Here, Act What)
{
	switch (What)
	{
	case Act::GoIn:
		StepOutside(Who.Id);
		Who.Inside = EstateOf(Who.Id, Here.House) ? Here.House : HomeNumber(Who.Id);
		return std::string();
	case Act::Leave: StepOutside(Who.Id); return std::string();
	case Act::WakeThem:
		WakeUp(Here.Who);
		Shift(*FindNpc(Here.Who), Who.Id, -2.f, 0.f, 0.f);
		return FindNpc(Here.Who)->Name + " wakes up.";
	case Act::TakeItem: return TakeItem(Who, Here.Item);
	case Act::ShutAlarm: BeginGame(Who, Task::CutAlarm, Here); return std::string();
	case Act::Burgle:
		if (IsSearched(StashKind::Door, Here.House)) { return "The lock is jammed. Force the door, or come back later."; }
		if (Burgled.count(Here.House) && Clock - Burgled[Here.House] < HouseRest) { return BreakIn(Who, Here, false); } // says why not
		BeginGame(Who, Task::PickLock, Here, 0, 1 + (LookUpHouse(Here.House).Wealth + 1) / 2);
		SpendPicks(Who);
		return std::string();
	case Act::Knock:
	{
		for (PersonId Id : MeetHousehold(Here.House))
		{
			if (!IsHome(Id)) { continue; }
			const std::string Name = FindNpc(Id)->Name;
			if (IsSleeping(Id)) { Shift(*FindNpc(Id), Who.Id, -3.f, 0.f, 0.f); return Name + " yells through the door that it's the middle of the night."; }
			if (!WillDeal(Id, Who.Id)) { return Name + " sees you and doesn't open."; }
			if (OpinionOf(Id, Who.Id).Trust < 20.f) { Shift(*FindNpc(Id), Who.Id, 1.f, 0.f, 0.f); return Name + " opens the door a crack. \"Do I know you?\""; }
			StepOutside(Who.Id);
			Who.Inside = Here.House;
			Who.Invited = 1;
			return Name + " is happy to see you and lets you in.";
		}
		return "Nobody answers.";
	}
	default: return BreakIn(Who, Here, What == Act::RobHouse);
	}
}

std::string Sim::BreakIn(Player& Who, const Nearby& Here, bool bByForce)
{
	const auto Last = Burgled.find(Here.House);
	if (Last != Burgled.end() && Clock - Last->second < HouseRest) { return "The locks are new and the neighbors are watching. Leave this one alone for a while."; }
	StepOutside(Who.Id);
	Burgled[Here.House] = Clock;
	Emptied.erase(Here.House); // a week on, they have replaced things
	Who.Inside = Here.House;
	++Who.Feats[static_cast<int>(Feat::Burglaries)];

	const HouseFacts Facts = LookUpHouse(Here.House);
	std::vector<PersonId> Residents;
	for (PersonId Id : MeetHousehold(Here.House)) { if (IsHome(Id)) { Residents.push_back(Id); } }
	std::string Text;
	if (bByForce && !Residents.empty())
	{
		// Everybody is awake now, and has been threatened, so this is robbery from the first second.
		for (PersonId Id : Residents)
		{
			FindNpc(Id)->AwakeUntil = Clock + 4;
			const Npc& Resident = *FindNpc(Id);
			if (Resident.Personality.Bravery > 0.7f && !Has(Who.Id, Perk::DontTryIt) && Roll() < 0.6f) { Text += Resident.Name + " fights back. "; for (int Blow = 0; Blow < 2; ++Blow) { Attacked(Who.Id, Id); } }
			if (Who.Rescued) { return Text; } // and wins
			Commit(Deed::Threat, Who.Id, Id, Place::City, {});
		}
		std::vector<PersonId> Seen = Here.Witnesses;
		Seen.insert(Seen.end(), Residents.begin(), Residents.end());
		Who.BreakIn = Commit(Deed::Robbery, Who.Id, Residents.front(), Place::City, Seen);
		for (PersonId Id : Residents) { Report(Id, Who.BreakIn); }
		const int Cash = PickUpLoot(Who.Id, 20 + 25 * Facts.Wealth);
		Text += "You kick the door in, and " + NameOf(Residents.front()) + " hands over $" + std::to_string(Cash) + ". ";
	}
	else
	{
		Who.BreakIn = Commit(Deed::Burglary, Who.Id, Nobody, Place::City, Here.Witnesses);
		Text += bByForce ? "You kick the door in. Nobody's home. " : "The lock turns and you slip inside. ";
		// A dog wakes the house. Noise does too, unless you have a light touch.
		const float Wakes = ((Facts.Dog && !Has(Who.Id, Perk::Ghost) ? 0.45f : 0.1f) - 0.02f * static_cast<float>(SkillLevel(Who.Id, Skill::Sneaking))) * (Has(Who.Id, Perk::LightFeet) ? 0.5f : 1.f);
		for (PersonId Id : Residents) { if (IsSleeping(Id) && Roll() < Wakes * LeanOf(*FindNpc(Id), Bent::Wakes)) { FindNpc(Id)->AwakeUntil = Clock + 2; Text += "Somebody stirs. "; } }
	}
	if (Facts.Dog && !Has(Who.Id, Perk::Ghost) && Roll() < (bByForce ? 0.35f : 0.15f))
	{
		Hit Teeth;
		Teeth.Where = Roll() < 0.5f ? BodyPart::RightLeg : BodyPart::RightHand;
		Teeth.Kind = HitKind::Bite;
		Teeth.Force = 22.f + 14.f * Roll();
		Teeth.Dirt = 65;
		Text += std::string("The dog gets you in the ") + ToText(Teeth.Where) + ". ";
		Injure(Who.Id, Teeth);
		PickUp(Who);
		if (Who.Rescued) { return Text; }
	}
	// Anyone can try the panel by the door. Somebody who knows alarms is done with it before it makes a sound.
	const bool bBeatsAlarm = !bByForce && Has(Who.Id, Perk::LocksAndWires);
	if (Facts.Alarm && bBeatsAlarm) { Text += "You shut the alarm off in time."; }
	else if (Facts.Alarm) { Who.AlarmHour = Clock + 2; Who.Panel = 1; Text += "The alarm is going off. The panel is by the door."; }
	return Text;
}

std::string Sim::TakeItem(Player& Who, int Item, bool bOpened)
{
	const HouseItem Thing = ItemsIn(Who.Inside)[static_cast<size_t>(Item)];
	const int Hands = 2 + Who.Traits[static_cast<int>(Base::Strength)] + (Has(Who.Id, Perk::BigBag) ? 2 : 0);
	if (Who.Taken >= Hands) { return "You can't carry any more. Stronger people carry more."; }
	if (Thing.Locked && !bOpened && !Has(Who.Id, Perk::LocksAndWires))
	{
		if (IsSearched(StashKind::Safe, Who.Inside)) { return "The dial won't turn anymore."; }
		Nearby Here;
		Here.Item = Item;
		BeginGame(Who, Task::CrackSafe, Here);
		return std::string();
	}
	const int Kind = ThingCalled(Thing.Name); // -1 for cash
	if (Kind >= 0 && !PutInBag(Who, Kind, Thing.Value)) { return "Your bag is too full for that."; }
	if (Who.BreakIn == 0) { Who.BreakIn = Commit(Deed::Robbery, Who.Id, Nobody, Place::City, {}); } // a guest who steals
	Emptied[Who.Inside] |= 1 << Item;
	++Who.Taken;
	if (Kind < 0) { PickUpLoot(Who.Id, Thing.Value); }
	Practise(Who.Id, Skill::Sneaking, 6);
	std::string Text = std::string("You take ") + Thing.Name + (Kind < 0 ? ": $" : ", worth $") + std::to_string(Thing.Value) + (Kind < 0 ? "." : " new. Now find a buyer.");
	for (PersonId Id : MeetHousehold(Who.Inside))
	{
		if (IsSleeping(Id) && Roll() < (0.12f - 0.01f * static_cast<float>(SkillLevel(Who.Id, Skill::Sneaking))) * (Has(Who.Id, Perk::LightFeet) ? 0.5f : 1.f) * LeanOf(*FindNpc(Id), Bent::Wakes)) { FindNpc(Id)->AwakeUntil = Clock + 2; Text += " A floorboard creaks upstairs."; }
	}
	return Text;
}

// Noise at the door. Whoever is up comes to look, and whoever isn't might be soon.
std::string Sim::JamDoor(Player& Who, const Nearby& Here)
{
	MarkSearched(StashKind::Door, Here.House);
	Practise(Who.Id, Skill::Streetwise, 3);
	for (PersonId Id : MeetHousehold(Here.House))
	{
		if (!IsHome(Id)) { continue; }
		if (IsSleeping(Id)) { if (Roll() >= 0.4f * LeanOf(*FindNpc(Id), Bent::Wakes)) { continue; } WakeUp(Id); }
		Report(Id, Commit(Deed::Burglary, Who.Id, Id, Place::City, Here.Witnesses, true));
		return "The pick snaps. " + NameOf(Id) + " looks out and sees you.";
	}
	return "The pick snaps off in the lock. Nobody seems to have heard.";
}

std::string Sim::LockSafe(Player& Who)
{
	MarkSearched(StashKind::Safe, Who.Inside);
	for (PersonId Id : MeetHousehold(Who.Inside)) { if (IsSleeping(Id) && Roll() < 0.3f * LeanOf(*FindNpc(Id), Bent::Wakes)) { WakeUp(Id); return "The dial locks up with a clank. Somebody stirs."; } }
	return "The dial locks up. It won't turn again tonight.";
}

// Seeing the thief is what turns a missing television into a case. It also makes it burglary of an occupied home.
bool Sim::Spotted(PersonId PlayerId, PersonId NpcId)
{
	Player* Who = FindPlayer(PlayerId);
	Npc* Resident = FindNpc(NpcId);
	if (!Who || !Resident || !Resident->Alive || Who->Inside < 0 || Resident->House != Who->Inside || Who->BreakIn == 0 || IsSleeping(NpcId)) { return false; }
	const int Id = Who->BreakIn;
	if (std::any_of(Resident->Memories.begin(), Resident->Memories.end(), [Id](const Memory& Known) { return Known.EventId == Id; })) { return false; }
	TruthEvent& Fact = Log[static_cast<size_t>(Id - 1)];
	if (Fact.Target == Nobody) { Fact.Target = NpcId; }
	++Fact.Witnesses;
	Memory Seen;
	Seen.EventId = Id; Seen.What = Fact.What; Seen.Actor = PlayerId; Seen.Target = NpcId; Seen.Where = Fact.Where; Seen.Hour = Clock; Seen.How = Source::DoneToMe;
	Learn(*Resident, Seen);
	Report(NpcId, Id);
	Tell(PlayerId, Resident->Name + " caught you.");
	return true;
}

// People who are scared enough, or on your side, don't call.
void Sim::Report(PersonId NpcId, int EventId)
{
	Npc* Person = FindNpc(NpcId);
	if (!Person || !Person->Alive || EventId <= 0) { return; }
	const PersonId Thief = Log[static_cast<size_t>(EventId - 1)].Actor;
	const float Calls = LeanOf(*Person, Bent::Reports);
	if (Person->CrewOf == Thief || OpinionOf(NpcId, Thief).Fear >= (65.f + 30.f * Person->Personality.Bravery) * std::max(1.f, Calls)) { return; }
	if (Calls < 1.f && Roll() >= Calls) { return; } // some people settle things themselves
	Person->Reporting = EventId;
}

void Sim::UpdateReports()
{
	for (Npc& Person : People)
	{
		if (Person.Reporting == 0) { continue; }
		const int Id = Person.Reporting;
		Person.Reporting = 0;
		if (!Person.Alive || Person.HeldBy != Nobody) { continue; }
		const TruthEvent& Fact = Log[static_cast<size_t>(Id - 1)];
		Memory Call;
		Call.EventId = Id; Call.What = Fact.What; Call.Actor = Fact.Actor; Call.Target = Fact.Target; Call.Where = Fact.Where; Call.Hour = Clock;
		Call.How = Source::Heard; Call.ToldBy = Person.Id; Call.Certainty = 0.8f;
		for (Npc& Officer : People) { if (Officer.Alive && Officer.Job == Role::Cop) { Learn(Officer, Call); } }
		Tell(Fact.Actor, Person.Name + " called the police.");
		// Still in the house when they answer the call.
		Player* Who = FindPlayer(Fact.Actor);
		if (Who && Who->BreakIn == Id && Who->Inside >= 0 && (Who->AlarmHour == 0 || Who->AlarmHour > Clock + 1)) { Who->AlarmHour = Clock + 1; }
		if (Who && Who->BreakIn == Id) { Who->Panel = 0; } // cutting wires won't call them off
	}
}

void Sim::UpdateHouse(Player& Who)
{
	if (Who.Inside < 0 || Who.AlarmHour == 0 || Clock < Who.AlarmHour || Who.BreakIn == 0) { return; }
	const TruthEvent Fact = Log[static_cast<size_t>(Who.BreakIn - 1)];
	Memory Caught;
	Caught.EventId = Fact.Id; Caught.What = Fact.What; Caught.Actor = Who.Id; Caught.Target = Fact.Target; Caught.Where = Fact.Where; Caught.Hour = Clock;
	for (Npc& Officer : People)
	{
		if (!Officer.Alive || Officer.Job != Role::Cop) { continue; }
		// Seeing it beats having heard about it.
		Officer.Memories.erase(std::remove_if(Officer.Memories.begin(), Officer.Memories.end(), [&Fact](const Memory& Known) { return Known.EventId == Fact.Id; }), Officer.Memories.end());
		Learn(Officer, Caught);
	}
	Tell(Who.Id, "Blue lights fill the windows. The police are at every door.");
	Arrest(Who.Id);
}

void Sim::StepOutside(PersonId PlayerId)
{
	Player* Who = FindPlayer(PlayerId);
	if (!Who) { return; }
	Who->Inside = -1;
	Who->Invited = Who->BreakIn = Who->AlarmHour = Who->Taken = Who->Panel = 0;
}
}
