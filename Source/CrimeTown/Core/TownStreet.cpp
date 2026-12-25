// The street side: finding a hookup, buying and selling, casing houses, burglary, and kidnapping for ransom.
// Everybody involved is an adult townsperson who remembers it and can testify.
#include "TownSim.h"
#include <algorithm>
#include <cctype>

namespace Town
{
namespace
{
struct Product
{
	const char* Unit;
	int Some, SomePrice; // a first purchase
	int Bulk, BulkPrice; // for people the seller trusts
	int Sale, SalePrice; // what one customer buys
	int Personal;        // up to this much on you is only possession
};
const Product& About(int What)
{
	static const Product List[] = {{"oz", 1, 120, 16, 1280, 1, 170, 1}, {"g", 3, 210, 56, 2240, 1, 100, 2}, {"pills", 10, 120, 200, 1200, 5, 100, 4}};
	return List[What];
}
constexpr float TipTrust = 20.f;
constexpr float BulkTrust = 45.f;
constexpr int HouseRest = 7 * 24; // hours before a house is worth another visit
constexpr int RansomHours = 12;

std::string Bucks(int Amount) { return "$" + std::to_string(Amount); }
std::string Amount(int Count, int What) { return std::to_string(Count) + " " + About(What).Unit + (What == static_cast<int>(Drug::Pills) ? "" : std::string(" of ") + ToText(static_cast<Drug>(What))); }

// The same house always gives the same numbers, so thousands of houses need no saving.
unsigned Mix(int House, unsigned Salt)
{
	unsigned Value = static_cast<unsigned>(House) * 2654435761u + Salt * 40503u + 977u;
	Value ^= Value >> 15; Value *= 2246822519u; Value ^= Value >> 13; Value *= 3266489917u; Value ^= Value >> 16;
	return Value;
}
template <size_t Count> const char* PickFrom(const char* const (&List)[Count], unsigned Number) { return List[Number % Count]; }
float Share(unsigned Number) { return static_cast<float>(Number % 1000u) / 1000.f; }
}

// Finding out

std::string Sim::AskAround(PersonId PlayerId, PersonId NpcId, const std::string& Line)
{
	std::string Text = " ";
	for (char Letter : Line) { Text += std::isalpha(static_cast<unsigned char>(Letter)) ? static_cast<char>(std::tolower(static_cast<unsigned char>(Letter))) : ' '; }
	Text += " ";
	const char* const Words[] = {" weed ", " pot ", " coke ", " cocaine ", " pills ", " drugs ", " hookup ", " hook up ", " dealer ", " plug ", " score ", " connect "};
	const bool bAsked = std::any_of(std::begin(Words), std::end(Words), [&Text](const char* Word) { return Text.find(Word) != std::string::npos; });
	const Npc* Person = FindNpc(NpcId);
	Player* Human = FindPlayer(PlayerId);
	if (!bAsked || !Person || !Human || Person->Job == Role::Cop || !WillDeal(NpcId, PlayerId) || OpinionOf(NpcId, PlayerId).Trust < TipTrust) { return std::string(); }
	std::vector<PersonId> Sellers = Person->Tips;
	if (Person->Sells >= 0) { Sellers.insert(Sellers.begin(), NpcId); }
	for (PersonId Id : Sellers)
	{
		const Npc* Seller = FindNpc(Id);
		if (!Seller || !Seller->Alive || Seller->Sells < 0 || Human->Leads.count(Id)) { continue; }
		Human->Leads.insert(Id);
		Practise(PlayerId, Skill::Streetwise, 10);
		const std::string What = ToText(static_cast<Drug>(Seller->Sells));
		Tell(PlayerId, "You learned that " + Seller->Name + " sells " + What + ".");
		return Id == NpcId ? "Keep your voice down. Yeah, I can get " + What + "." : "You didn't hear it from me, but " + Seller->Name + " can get " + What + ".";
	}
	return std::string();
}

// Houses

HouseFacts Sim::LookUpHouse(int House)
{
	HouseFacts Out;
	const unsigned Number = Mix(House, 1) % 100;
	Out.Wealth = Number < 25 ? 1 : Number < 55 ? 2 : Number < 80 ? 3 : Number < 94 ? 4 : 5;
	Out.Alarm = Mix(House, 2) % 100 < static_cast<unsigned>(Out.Wealth * Out.Wealth * 3);
	Out.Dog = Mix(House, 3) % 100 < 30;
	return Out;
}

std::vector<PersonId> Sim::MeetHousehold(int House)
{
	std::vector<PersonId> Out;
	if (House < 0) { return Out; }
	bool bMet = false;
	for (const Npc& Person : People) { if (Person.House == House) { bMet = true; if (Person.Alive) { Out.push_back(Person.Id); } } }
	if (bMet) { return Out; }

	static const char* const Women[] = {"Carol", "Dana", "Erin", "Gail", "Heidi", "Irene", "Jenna", "Kris", "Lena", "Monica", "Paula", "Tess"};
	static const char* const Men[] = {"Alan", "Brett", "Curt", "Doug", "Evan", "Glen", "Kurt", "Luke", "Neil", "Pete", "Ross", "Wade"};
	static const char* const Families[] = {"Aldrich", "Bergman", "Calloway", "Draeger", "Engstrom", "Fenner", "Halvorsen", "Jansen", "Kessler", "Lindqvist", "Maddox", "Norwood", "Oberlin", "Pruitt", "Sorensen", "Tillman"};
	static const char* const Hobbies[] = {"ice fishing", "crosswords", "old trucks", "baking", "football on Sundays", "gardening", "country music", "bird watching"};
	static const char* const Peeves[] = {"loud engines", "strangers at the door", "waste", "gossip", "being late", "people who don't wave back"};
	static const char* const Goals[] = {"pay off the house", "get the kids through school", "fix up the garage", "save up for a cabin on the lake", "get a promotion", "sell the house and move south"};
	static const char* const Pasts[] = {"grew up two streets over and never saw a reason to leave.", "moved here for a job at the plant that closed a year later.", "came back to town to look after a parent, and stayed.",
		"met half the neighborhood at the county fair in one summer.", "worked nights at the hospital for ten years."};
	static const char* const Hush[] = {"is three payments behind on the house and hasn't told anyone.", "lost most of the savings betting on football.", "has been secretly applying for jobs in another state.",
		"backed into a parked car last winter and drove off.", "hasn't filed taxes in four years."};
	static const char* const Voices[] = {"friendly and chatty, with plenty of weather talk", "short and careful with strangers", "dry, with a joke in most sentences", "tired, always on the way somewhere"};

	const HouseFacts Facts = LookUpHouse(House);
	const bool bCouple = Mix(House, 4) % 100 < 65;
	const std::string Family = PickFrom(Families, Mix(House, 5));
	const int Age = 23 + static_cast<int>(Mix(House, 6) % 48);
	const bool bFirstWoman = Mix(House, 7) % 2 == 0;
	const bool bSecondWoman = Mix(House, 8) % 12 == 0 ? bFirstWoman : !bFirstWoman;
	for (unsigned Index = 0; Index < (bCouple ? 2u : 1u); ++Index)
	{
		const unsigned Salt = 20 + Index * 20;
		Npc Person;
		Person.Woman = Index == 0 ? bFirstWoman : bSecondWoman;
		const unsigned FirstName = Mix(House, 20) + Index; // never the same first name twice in a house
		const std::string First = Person.Woman ? PickFrom(Women, FirstName) : PickFrom(Men, FirstName);
		Person.Name = First + " " + Family;
		Person.Age = std::max(21, Age + static_cast<int>(Mix(House, Salt + 1) % 7) - 3);
		Person.House = House;
		Person.Personality = {Share(Mix(House, Salt + 2)), Share(Mix(House, Salt + 3)), 0.4f + 0.6f * Share(Mix(House, Salt + 4)), 0.2f + 0.8f * Share(Mix(House, Salt + 5))};
		Person.Likes = PickFrom(Hobbies, Mix(House, Salt + 6));
		Person.Dislikes = PickFrom(Peeves, Mix(House, Salt + 7));
		Person.Goal = PickFrom(Goals, Mix(House, Salt + 8));
		Person.Backstory = First + " " + PickFrom(Pasts, Mix(House, Salt + 9));
		Person.Secret = First + " " + PickFrom(Hush, Mix(House, Salt + 10));
		Person.SecretWorth = 60 * Facts.Wealth;
		Person.Voice = PickFrom(Voices, Mix(House, Salt + 11));
		if (Mix(House, Salt + 12) % 100 < 22) { Person.Uses = static_cast<int>(Mix(House, Salt + 13) % 3); }
		Out.push_back(AddNpc(Person));
	}
	if (bCouple) { SetTie(Out[0], Out[1], bFirstWoman ? "wife" : "husband", bSecondWoman ? "wife" : "husband"); }
	return Out;
}

bool Sim::IsHome(PersonId NpcId) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person || !Person->Alive || Person->House < 0 || Person->HeldBy != Nobody || Person->Where != Place::City) { return false; }
	const int HourOfDay = Clock % 24;
	const unsigned Habit = Mix(Person->House, 60u + static_cast<unsigned>(Person->Id));
	const int Leaves = 7 + static_cast<int>(Habit % 4), Returns = 15 + static_cast<int>(Habit / 7 % 6);
	return HourOfDay < Leaves || HourOfDay >= Returns;
}

// The menu

void Sim::StreetChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	const auto Offer = [&Out](Act What, int Extra, const std::string& Label) { Choice Next; Next.What = What; Next.Extra = Extra; Next.Label = Label; Out.push_back(Next); };
	const Npc* Person = FindNpc(Here.Who);
	if (Person && Person->Alive && Person->HeldBy == Nobody)
	{
		if (Person->Sells >= 0 && Who.Leads.count(Person->Id))
		{
			const Product& Goods = About(Person->Sells);
			Offer(Act::BuySome, 0, "Buy " + Amount(Goods.Some, Person->Sells) + " (" + Bucks(Goods.SomePrice) + ")");
			if (OpinionOf(Person->Id, Who.Id).Trust >= BulkTrust) { Offer(Act::BuyBulk, 0, "Buy " + Amount(Goods.Bulk, Person->Sells) + " (" + Bucks(Goods.BulkPrice) + ")"); }
		}
		for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index)
		{
			if (Who.Goods[Index] >= About(Index).Sale && Person->Sells != Index) { Offer(Act::OfferGoods, Index, std::string("Offer them ") + ToText(static_cast<Drug>(Index))); }
		}
		if (Person->Job != Role::Cop && Person->Where == Place::City) { Offer(Act::Kidnap, 0, "Kidnap them"); }
	}
	if (Here.House >= 0)
	{
		Offer(Act::LookInside, 0, "Look in the windows");
		Offer(Act::Burgle, 0, "Break in quietly");
		Offer(Act::RobHouse, 0, "Force your way in");
		const auto Seen = Who.Cased.find(Here.House);
		if (Seen != Who.Cased.end() && Clock - Seen->second < 3)
		{
			for (const Npc& Resident : People) { if (Resident.House == Here.House && IsHome(Resident.Id)) { Offer(Act::KidnapFromHouse, Resident.Id, "Take " + Resident.Name + " from the house"); } }
		}
	}
	if (!Person)
	{
		for (const Npc& Victim : People)
		{
			if (!Victim.Alive || Victim.HeldBy != Who.Id) { continue; }
			if (Victim.RansomDue == 0) { Offer(Act::DemandRansom, Victim.Id, "Call " + Victim.Name + "'s family for ransom"); }
			Offer(Act::Release, Victim.Id, "Let " + Victim.Name + " go");
		}
	}
}

std::string Sim::DoStreet(PersonId PlayerId, const Nearby& Here, Act What, int Extra)
{
	Player& Who = *FindPlayer(PlayerId);
	switch (What)
	{
	case Act::BuySome:
	case Act::BuyBulk:
	{
		Npc& Seller = *FindNpc(Here.Who);
		if (!WillDeal(Seller.Id, PlayerId)) { return Seller.Name + " doesn't know what you're talking about."; }
		const Product& Goods = About(Seller.Sells);
		const bool bBulk = What == Act::BuyBulk;
		const int Price = bBulk ? Goods.BulkPrice : Goods.SomePrice;
		if (!Pay(Who, Price)) { return "You're short. It's " + Bucks(Price) + "."; }
		Who.Goods[Seller.Sells] += bBulk ? Goods.Bulk : Goods.Some;
		Shift(Seller, PlayerId, bBulk ? 8.f : 5.f, 0.f, 3.f);
		std::vector<PersonId> Seen = Here.Witnesses;
		Seen.erase(std::remove(Seen.begin(), Seen.end(), Seller.Id), Seen.end());
		const std::string Name = Seller.Name;
		Commit(Deed::Dealing, PlayerId, Nobody, FindNpc(Here.Who)->Where, Seen);
		return "You buy " + Amount(bBulk ? Goods.Bulk : Goods.Some, FindNpc(Here.Who)->Sells) + " from " + Name + (bBulk ? "." : ". Be a steady customer and they'll sell you more.");
	}
	case Act::OfferGoods:
	{
		Npc& Buyer = *FindNpc(Here.Who);
		const Product& Goods = About(Extra);
		if (Buyer.Job == Role::Cop && Buyer.Uses != Extra)
		{
			const std::string Name = Buyer.Name;
			Commit(Deed::Dealing, PlayerId, Here.Who, FindNpc(Here.Who)->Where, Here.Witnesses);
			return "You just offered drugs to " + Name + ". Run.";
		}
		if (!WillDeal(Buyer.Id, PlayerId)) { return Buyer.Name + " walks away."; }
		if (Buyer.Uses != Extra)
		{
			const std::string Name = Buyer.Name;
			if (Buyer.Personality.Honesty > 0.65f && OpinionOf(Buyer.Id, PlayerId).Trust < 40.f)
			{
				Commit(Deed::Dealing, PlayerId, Here.Who, FindNpc(Here.Who)->Where, {});
				return Name + " is shocked, and might tell the police.";
			}
			return Name + " isn't interested.";
		}
		if (Clock - Buyer.LastBought < 24) { return Buyer.Name + " is good for today."; }
		Buyer.LastBought = Clock;
		Who.Goods[Extra] -= Goods.Sale;
		Who.Carried += Goods.SalePrice;
		Shift(Buyer, PlayerId, 3.f, 0.f, 0.f);
		std::vector<PersonId> Seen = Here.Witnesses;
		Seen.erase(std::remove(Seen.begin(), Seen.end(), Buyer.Id), Seen.end());
		const std::string Name = Buyer.Name;
		Commit(Deed::Dealing, PlayerId, Nobody, FindNpc(Here.Who)->Where, Seen);
		return Name + " buys " + Amount(Goods.Sale, Extra) + " for " + Bucks(Goods.SalePrice) + ".";
	}
	case Act::LookInside:
	{
		const HouseFacts Facts = LookUpHouse(Here.House);
		static const char* const Looks[] = {"Not much in here", "An ordinary living room", "Nice furniture and a big TV", "Expensive art and a full liquor cabinet", "Jewelry on the dresser and a safe in the study"};
		std::string Text = Looks[Facts.Wealth - 1];
		Text += ". ";
		int Inside = 0;
		for (PersonId Id : MeetHousehold(Here.House))
		{
			if (!IsHome(Id)) { continue; }
			++Inside;
			Text += FindNpc(Id)->Name + " is home. ";
			if (Roll() < 0.2f - 0.02f * static_cast<float>(SkillLevel(PlayerId, Skill::Sneaking)))
			{
				Shift(*FindNpc(Id), PlayerId, -12.f, 8.f, 0.f);
				Text += "They saw you. ";
			}
		}
		if (Inside == 0) { Text += "Nobody's home. "; }
		if (Facts.Dog) { Text += "There's a dog. "; }
		if (Facts.Alarm) { Text += "You spot an alarm panel."; }
		Who.Cased[Here.House] = Clock;
		Practise(PlayerId, Skill::Sneaking, 4);
		return Text;
	}
	case Act::Burgle: return BreakIn(Who, Here, false);
	case Act::RobHouse: return BreakIn(Who, Here, true);
	case Act::Kidnap: return Grab(Who, Here.Who, Here);
	case Act::KidnapFromHouse: return Grab(Who, Extra, Here);
	case Act::DemandRansom:
		FindNpc(Extra)->RansomDue = Clock + RansomHours;
		return "You make the call. They have " + std::to_string(RansomHours) + " hours.";
	case Act::Release:
		SetFree(*FindNpc(Extra));
		return "You let " + NameOf(Extra) + " go. They know who you are.";
	default: return std::string();
	}
}

std::string Sim::BreakIn(Player& Who, const Nearby& Here, bool bByForce)
{
	const auto Last = Burgled.find(Here.House);
	if (Last != Burgled.end() && Clock - Last->second < HouseRest) { return "The locks are new and the neighbors are watching. Leave this one alone for a while."; }
	const HouseFacts Facts = LookUpHouse(Here.House);
	const auto Look = Who.Cased.find(Here.House);
	const bool bCased = Look != Who.Cased.end() && Clock - Look->second < 24;
	const int HourOfDay = Clock % 24;
	const bool bNight = HourOfDay >= 22 || HourOfDay < 6;

	std::vector<PersonId> Inside, Noticed;
	for (PersonId Id : MeetHousehold(Here.House)) { if (IsHome(Id)) { Inside.push_back(Id); } }
	const float Chance = 0.6f - 0.05f * static_cast<float>(SkillLevel(Who.Id, Skill::Sneaking)) + (Facts.Dog ? 0.25f : 0.f) - (bNight ? 0.2f : 0.f) - (bCased ? 0.1f : 0.f);
	for (PersonId Id : Inside) { if (bByForce || Roll() < Chance) { Noticed.push_back(Id); } }
	Burgled[Here.House] = Clock;

	float Value = static_cast<float>(Facts.Wealth) * (70.f + 80.f * Roll());
	std::string Text;
	if (bByForce && !Noticed.empty())
	{
		// Everyone inside is made to hand things over, so there is more to take and more people who saw it.
		Value *= 1.8f;
		for (PersonId Id : Noticed)
		{
			const Npc& Resident = *FindNpc(Id);
			if (Resident.Personality.Bravery > 0.7f && Roll() < 0.6f) { Who.Harm += 25; Text += Resident.Name + " fights back. "; }
			Commit(Deed::Threat, Who.Id, Id, Place::City, {});
		}
		std::vector<PersonId> Seen = Here.Witnesses;
		Seen.insert(Seen.end(), Noticed.begin(), Noticed.end());
		Commit(Deed::Robbery, Who.Id, Noticed.front(), Place::City, Seen);
	}
	else
	{
		if (Facts.Alarm && SkillLevel(Who.Id, Skill::Streetwise) < 3 && Who.Traits[static_cast<int>(Base::Smarts)] < 5)
		{
			Value *= 0.4f;
			Text += "The alarm goes off, so you grab what you can. ";
		}
		if (!Noticed.empty()) { Value *= 0.5f; Text += NameOf(Noticed.front()) + " catches you in the act. "; }
		std::vector<PersonId> Seen = Here.Witnesses;
		Seen.insert(Seen.end(), Noticed.begin(), Noticed.end());
		Commit(Deed::Burglary, Who.Id, Noticed.empty() ? Nobody : Noticed.front(), Place::City, Seen);
	}
	return Text + "You get away with " + Bucks(PickUpLoot(Who.Id, static_cast<int>(Value))) + " worth of cash and valuables.";
}

// Kidnapping

std::string Sim::Grab(Player& Who, PersonId Victim, const Nearby& Here)
{
	Npc& Person = *FindNpc(Victim);
	if (Who.Lives != static_cast<int>(Home::Motel) && Who.Lives != static_cast<int>(Home::Apartment)) { return "You have nowhere to keep anybody. You need a room of your own first."; }
	const std::string Name = Person.Name;
	const float Chance = 0.35f + 0.07f * static_cast<float>(Who.Traits[static_cast<int>(Base::Strength)]) + 0.04f * static_cast<float>(SkillLevel(Who.Id, Skill::Fighting))
		+ 0.1f * static_cast<float>(CrewSize(Who.Id)) - 0.35f * Person.Personality.Bravery;
	if (Roll() > Chance)
	{
		Commit(Deed::Threat, Who.Id, Victim, Place::City, Here.Witnesses);
		return Name + " breaks free and gets away.";
	}
	Commit(Deed::Kidnap, Who.Id, Victim, Place::City, Here.Witnesses);
	Npc& Held = *FindNpc(Victim);
	Held.CrewOf = Nobody;
	Held.HeldBy = Who.Id;
	Held.HeldSince = Clock;
	Held.RansomDue = 0;
	Held.Where = Place::Home;
	return "You take " + Name + " back to your place. Nobody can keep this up for long.";
}

void Sim::SetFree(Npc& Victim)
{
	Victim.HeldBy = Nobody;
	Victim.RansomDue = 0;
	Victim.Where = Place::City;
}

void Sim::UpdateHostages()
{
	for (Npc& Victim : People)
	{
		if (!Victim.Alive || Victim.HeldBy == Nobody) { continue; }
		const PersonId Taker = Victim.HeldBy;
		const Player* Who = FindPlayer(Taker);
		if (!Who || Who->Lives == static_cast<int>(Home::Street)) { SetFree(Victim); continue; }
		if (Clock - Victim.HeldSince > 24 && Roll() < 0.01f + 0.03f * Victim.Personality.Bravery)
		{
			SetFree(Victim);
			Tell(Taker, Victim.Name + " got loose and is on the way to the police.");
			continue;
		}
		if (Victim.RansomDue == 0 || Clock < Victim.RansomDue) { continue; }

		const Npc* Family = nullptr;
		for (const auto& Tie : Victim.Ties)
		{
			const Npc* Close = FindNpc(Tie.first);
			if (Close && Close->Alive && Close->HeldBy == Nobody && (!Family || Close->Personality.Loyalty > Family->Personality.Loyalty)) { Family = Close; }
		}
		if (!Family) { Victim.RansomDue = 0; Tell(Taker, "Nobody picks up. " + Victim.Name + " has no family who can pay."); continue; }
		const float Police = 0.25f + 0.4f * Family->Personality.Honesty - 0.04f * static_cast<float>(SkillLevel(Taker, Skill::Streetwise));
		if (Roll() < Police)
		{
			// The drop was watched. The officers saw it themselves, so they can testify.
			for (const TruthEvent& Fact : Log)
			{
				if (Fact.What != Deed::Kidnap || Fact.Actor != Taker || Fact.Target != Victim.Id || Fact.Hour != Victim.HeldSince) { continue; }
				Memory Seen;
				Seen.EventId = Fact.Id; Seen.What = Fact.What; Seen.Actor = Taker; Seen.Target = Victim.Id; Seen.Where = Fact.Where; Seen.Hour = Clock;
				for (Npc& Officer : People) { if (Officer.Alive && Officer.Job == Role::Cop) { Learn(Officer, Seen); } }
			}
			Tell(Taker, Family->Name + " called the police. They watched the drop, freed " + Victim.Name + ", and know it was you.");
			SetFree(Victim);
			continue;
		}
		const int Ransom = Victim.House >= 0 ? 700 * LookUpHouse(Victim.House).Wealth : 900;
		FindPlayer(Taker)->Carried += Ransom;
		Tell(Taker, Family->Name + " paid " + Bucks(Ransom) + ". " + Victim.Name + " is back home, and remembers your face.");
		SetFree(Victim);
	}
}

// What the police find in your pockets. The amount decides the charge, as it does in Wisconsin.
void Sim::ChargeForGoods(Player& Who)
{
	const int Ounces = Who.Goods[static_cast<int>(Drug::Weed)], Grams = Who.Goods[static_cast<int>(Drug::Cocaine)], Pills = Who.Goods[static_cast<int>(Drug::Pills)];
	const auto File = [&Who](Crime What) { Charge Found; Found.What = What; Who.Charges.push_back(Found); };
	if (Ounces > 0)
	{
		const int Weight = Ounces * 28;
		File(Ounces <= About(0).Personal ? Crime::Possession : Weight <= 200 ? Crime::DrugsI : Weight <= 1000 ? Crime::DrugsH : Weight <= 2500 ? Crime::DrugsG : Weight <= 10000 ? Crime::DrugsF : Crime::DrugsE);
	}
	if (Grams > 0) { File(Grams <= About(1).Personal ? Crime::Possession : Grams <= 5 ? Crime::DrugsF : Grams <= 15 ? Crime::DrugsE : Grams <= 40 ? Crime::DrugsD : Crime::DrugsC); }
	if (Pills > 0) { File(Pills <= About(2).Personal ? Crime::DrugsI : Crime::DrugsE); }
	for (int& Held : Who.Goods) { Held = 0; }
}
}
