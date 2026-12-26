// Crime as a career. It takes steps, like any other job: weigh and bag before you sell, scare people into paying every few days,
// and learn when somebody is alone before you take a contract on them.
#include "TownSim.h"
#include "TownDice.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int HoursBetweenDues = 72;
constexpr float PaysAtFear = 15.f;
constexpr int BagsAtOnce = 5;

std::string Take(int Amount) { return "$" + std::to_string(Amount); }
}

int SaleSizeOf(Drug What) // what one customer buys, in ounces, grams or pills
{
	static const int Sizes[] = {1, 1, 5};
	return Sizes[static_cast<int>(What)];
}

Gig* Sim::ContractOn(PersonId PlayerId, PersonId Target) { return const_cast<Gig*>(static_cast<const Sim*>(this)->ContractOn(PlayerId, Target)); }
const Gig* Sim::ContractOn(PersonId PlayerId, PersonId Target) const
{
	for (const Gig& Open : OpenGigs) { if (Open.Taker == PlayerId && Open.Target == Target && Open.Kind == GigKind::Kill && Open.State == GigState::Taken) { return &Open; } }
	return nullptr;
}

int Sim::WantedThing() const
{
	static const char* const Names[] = {"a television", "a game console", "a silverware set", "a laptop", "a jewelry box", "a gold watch", "a painting", "a phone", "a car stereo", "a power drill"};
	return ThingCalled(Names[Luck::Scramble(Clock / (7 * 24), 0, 730) % (sizeof(Names) / sizeof(Names[0]))]);
}

void Sim::CareerChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	const auto Offer = [&Out](Act What, int Extra, const std::string& Label) { Choice Next; Next.What = What; Next.Extra = Extra; Next.Label = Label; Out.push_back(Next); };
	const bool bTable = Who.Inside != -1 && Who.Inside == HomeNumber(Who.Id) && (Here.At == Corner::Any || Here.At == Corner::Kitchen || Here.At == Corner::Bench);
	for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index)
	{
		const int Size = SaleSizeOf(static_cast<Drug>(Index));
		if (bTable && Who.Goods[Index] >= Size && Who.SmallBags > 0) { Offer(Act::BagUp, Index, std::string("Weigh and bag ") + ToText(static_cast<Drug>(Index)) + " (" + std::to_string(std::min(std::min(BagsAtOnce, Who.SmallBags), Who.Goods[Index] / Size)) + " bags)"); }
	}
	const Npc* Person = FindNpc(Here.Who);
	if (!Person || !Person->Alive || Person->HeldBy != Nobody || IsSleeping(Here.Who) || Person->Job == Role::Cop || Person->Job == Role::Guard || Person->Job == Role::Inmate || InCustody(Who.Id)) { return; }
	const auto Racketed = Who.Rackets.find(Here.Who);
	if (Racketed == Who.Rackets.end())
	{
		if (Person->CrewOf != Who.Id && Person->Job != Role::Gangster && !IsSearched(StashKind::Threat, Here.Who)) { Offer(Act::DemandMoney, 0, "Make them pay you to be left alone"); }
	}
	else if (Clock >= Racketed->second.Next) { Offer(Act::CollectMoney, 0, "Collect what they owe you (" + Take(Racketed->second.Dues) + ")"); }
	if (const Gig* Contract = ContractOn(Who.Id, Here.Who))
	{
		if (Contract->Studied == 0) { Offer(Act::FollowTarget, 0, "Follow them and learn when they're alone"); }
		else { Offer(Act::StrikeTarget, 0, "Finish the contract"); }
	}
}

std::string Sim::DoCareer(Player& Who, const Nearby& Here, Act What, int Extra)
{
	switch (What)
	{
	case Act::BagUp:
		BeginGame(Who, Task::BagUp, Here, Extra, std::min(std::min(BagsAtOnce, Who.SmallBags), Who.Goods[Extra] / SaleSizeOf(static_cast<Drug>(Extra))));
		return std::string();
	case Act::DemandMoney:
		MarkSearched(StashKind::Threat, Here.Who); // once a day is plenty
		BeginGame(Who, Task::ShakeDown, Here);
		return std::string();
	case Act::CollectMoney:
	{
		Racket& Owed = Who.Rackets[Here.Who];
		const std::string Name = NameOf(Here.Who);
		if (OpinionOf(Here.Who, Who.Id).Fear < PaysAtFear)
		{
			Who.Rackets.erase(Here.Who);
			return Name + " looks you in the eye and says no. They aren't scared of you anymore.";
		}
		Owed.Next = Clock + HoursBetweenDues;
		const int Money = Owed.Dues;
		Earn(Who, Money, false);
		++Who.Feats[static_cast<int>(Feat::Collections)];
		Did(Who, WantKind::CollectDues);
		Practise(Who.Id, Skill::Streetwise, 6);
		Shift(*FindNpc(Here.Who), Who.Id, -4.f, 4.f, 0.f);
		return Name + " counts out " + Take(Money) + " without a word.";
	}
	case Act::FollowTarget: BeginGame(Who, Task::FollowThem, Here); return std::string();
	default: BeginGame(Who, Task::Strike, Here); return std::string();
	}
}

// Good bags and light ones end up in one pile, so what they're worth evens out.
void MoveBags(int& From, int FromGrade, int& To, int& ToGrade)
{
	if (From > 0) { ToGrade = (ToGrade * To + FromGrade * From) / (To + From); }
	To += From;
	From = 0;
}

std::string Sim::Bagged(Player& Who, int What, float Quality)
{
	const int Size = SaleSizeOf(static_cast<Drug>(What));
	const int Count = std::min(std::min(Who.Game.Rounds, Who.SmallBags), Who.Goods[What] / Size);
	int Fresh = Count, Grade = static_cast<int>(100.f * Quality);
	if (Count <= 0) { return std::string(); }
	Who.Goods[What] -= Count * Size;
	MoveBags(Fresh, Grade, Who.Bagged[What], Who.BagGrade[What]);
	Who.SmallBags -= Count;
	Practise(Who.Id, Skill::Streetwise, 3 + static_cast<int>(6.f * Quality));
	std::string Text = std::to_string(Count) + (Count == 1 ? " bag" : " bags") + (Grade >= 80 ? ", all weighed right." : Grade >= 50 ? ", close enough." : ". Half of them are light, and people will notice.");
	if (Who.Lives == static_cast<int>(Home::Parents) && Roll() < 0.2f)
	{
		++Who.Strikes;
		Strain(Who, 12);
		Text += Who.Strikes >= 2 ? " Your mother is standing in the doorway. Tomorrow you're out." : " Your father opens the door, looks at the table, and closes it again. Once more and you're out.";
	}
	return Text;
}

std::string Sim::ShookDown(Player& Who, const Nearby& Here, bool bWon, float Quality)
{
	const PersonId Id = Here.Who;
	const std::string Name = NameOf(Id);
	std::vector<PersonId> Others = Here.Witnesses;
	Others.erase(std::remove(Others.begin(), Others.end(), Id), Others.end());
	const int Event = Commit(Deed::Extortion, Who.Id, Id, FindNpc(Id)->Where, Others);
	Strain(Who, 5);
	const Npc& Person = *FindNpc(Id);
	if (!bWon) { Report(Id, Event); return Name + " says they're calling the police. They mean it."; }
	Racket Fresh;
	Fresh.Dues = 30 + std::min(200, Person.SecretWorth) / 2 + 5 * SkillLevel(Who.Id, Skill::Streetwise);
	Fresh.Next = Clock + HoursBetweenDues;
	Who.Rackets[Id] = Fresh;
	Practise(Who.Id, Skill::Streetwise, 8);
	Earn(Who, Fresh.Dues, false);
	++Who.Feats[static_cast<int>(Feat::Collections)];
	if (Roll() < 0.35f * Person.Personality.Honesty * Person.Personality.Bravery * LeanOf(Person, Bent::Reports) * (Quality >= 1.f ? 0.5f : 1.f)) { Report(Id, Event); }
	return Name + " pays you " + Take(Fresh.Dues) + ", and will again every three days as long as they're scared of you.";
}

std::string Sim::Followed(Player& Who, const Nearby& Here, bool bWon)
{
	Gig* Contract = ContractOn(Who.Id, Here.Who);
	if (!Contract) { return std::string(); }
	const std::string Name = NameOf(Here.Who);
	if (!bWon)
	{
		Shift(*FindNpc(Here.Who), Who.Id, -12.f, 14.f, 0.f);
		return Name + " stops, turns around and looks right at you.";
	}
	Contract->Studied = 1;
	Practise(Who.Id, Skill::Sneaking, 10);
	return "You know where " + Name + " goes and when nobody is around. The rest is up to you.";
}

std::string Sim::Struck(Player& Who, const Nearby& Here, bool bWon)
{
	const PersonId Id = Here.Who;
	const std::string Name = NameOf(Id);
	std::vector<PersonId> Others = Here.Witnesses;
	Others.erase(std::remove(Others.begin(), Others.end(), Id), Others.end());
	Practise(Who.Id, Skill::Sneaking, 8);
	if (bWon)
	{
		Commit(Deed::Kill, Who.Id, Id, FindNpc(Id)->Where, Others);
		return "It's over in a second. " + Name + " is dead." + (Others.empty() ? "" : " Somebody saw you.");
	}
	Report(Id, Commit(Deed::Hurt, Who.Id, Id, FindNpc(Id)->Where, Others));
	if (Gig* Contract = ContractOn(Who.Id, Id)) { Contract->Studied = 0; }
	Hit Blade;
	Blade.Where = Roll() < 0.5f ? BodyPart::LeftArm : BodyPart::RightArm;
	Blade.Kind = HitKind::Cut;
	Blade.Force = 24.f + 10.f * Roll();
	Injure(Id, Blade);
	Npc& Target = *FindNpc(Id);
	Target.HurtBy = Who.Id;
	Target.HurtHour = Clock;
	const bool bHitsBack = Target.Personality.Bravery > 0.5f;
	if (bHitsBack) { Attacked(Who.Id, Id); }
	return Name + (bHitsBack ? " hits you, gets away bleeding, and knows your face." : " gets away, bleeding, and knows your face.");
}

// Fear wears off, a little every day. So does patience with people who never come to collect.
void Sim::UpdateRackets(Player& Who)
{
	if (Clock % 24 != 7) { return; }
	for (auto Next = Who.Rackets.begin(); Next != Who.Rackets.end();)
	{
		Npc* Person = FindNpc(Next->first);
		if (!Person || !Person->Alive || Clock - Next->second.Next > 7 * 24) { Next = Who.Rackets.erase(Next); continue; }
		Shift(*Person, Who.Id, 0.f, -3.f, 0.f);
		++Next;
	}
}
}
