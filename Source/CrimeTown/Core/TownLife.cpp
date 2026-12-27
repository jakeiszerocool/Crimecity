// Who you are, love and family. Also the list that ties all the choices together.
#include "TownSim.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int MaxBase = 6;
constexpr int StartPoints = 10;
constexpr int DateCost = 30;
constexpr int RingCost = 300;
constexpr int AdoptionCost = 500;
constexpr int ChildCost = 10;       // a day
constexpr int PregnancyHours = 9 * 24; // a day for each month
constexpr int AdoptionHours = 3 * 24;
constexpr int OldestMother = 45;

int Capped(int Value) { return std::max(0, std::min(100, Value)); }
std::string Cash(int Amount) { return "$" + std::to_string(Amount); }
void Add(std::vector<Choice>& Out, Act What, const std::string& Label, int Extra = 0)
{
	Choice Next;
	Next.What = What;
	Next.Extra = Extra;
	Next.Label = Label;
	Out.push_back(Next);
}
bool IsLover(const Bond& Tie) { return Tie.Stage != static_cast<int>(Romance::None); }
bool IsSpouse(const Bond& Tie) { return Tie.Stage == static_cast<int>(Romance::Married); }
bool HasSpouse(const Player& Who) { return std::any_of(Who.Bonds.begin(), Who.Bonds.end(), [](const std::pair<const PersonId, Bond>& Tie) { return IsSpouse(Tie.second); }); }
Bond BondWith(const Player& Who, PersonId Id)
{
	const auto Found = Who.Bonds.find(Id);
	return Found == Who.Bonds.end() ? Bond() : Found->second;
}
}

// Setting up

void Sim::SetupChoices(const Player& Who, std::vector<Choice>& Out) const
{
	for (int Index = 0; Index < static_cast<int>(Base::Count); ++Index)
	{
		if (Who.Points > 0 && Who.Traits[Index] < MaxBase) { Add(Out, Act::AddPoint, std::string("Add to ") + ToText(static_cast<Base>(Index)) + " (" + std::to_string(Who.Traits[Index]) + ")", Index); }
	}
	Add(Out, Act::ChooseBody, Who.Woman ? "Woman" : "Man");
	if (Who.Points < StartPoints) { Add(Out, Act::StartOver, "Start over"); }
	if (Who.Points == 0) { Add(Out, Act::FinishSetup, "Done, start living"); }
}

std::string Sim::DoSetup(Player& Who, Act What, int Extra)
{
	switch (What)
	{
	case Act::ChooseBody: Who.Woman = Who.Woman ? 0 : 1; return std::string();
	case Act::AddPoint: ++Who.Traits[Extra]; --Who.Points; return Who.Points ? std::to_string(Who.Points) + (Who.Points == 1 ? " point left." : " points left.") : "No points left. Pick Done when you're happy with it.";
	case Act::StartOver:
		for (int& Value : Who.Traits) { Value = 1; }
		Who.Points = StartPoints;
		return "All points are back.";
	default: Who.Ready = 1; PickWants(Who); PickDream(Who); return "You're 18, high school is over, and you have a bed at your parents' house for two weeks. After that it's up to you.";
	}
}

// Love. Everyone in town is an adult, everyone can say no, and what happens at night stays off screen.

void Sim::RomanceChoices(const Player& Who, const Npc& With, std::vector<Choice>& Out) const
{
	if (!WillDeal(With.Id, Who.Id)) { return; }
	const Bond Tie = BondWith(Who, With.Id);
	const bool bInside = InCustody(Who.Id);
	if (!IsLover(Tie))
	{
		if (Tie.Love >= 30) { Add(Out, Act::AskOut, "Ask " + With.Name + " out"); }
		Add(Out, Act::Flirt, "Flirt with " + With.Name);
		return;
	}
	if (bInside) { Add(Out, Act::Flirt, "Flirt with " + With.Name); Add(Out, Act::BreakUp, "Break up"); return; }
	Add(Out, Act::GoOnDate, "Take " + With.Name + " out (" + Cash(DateCost) + ")");
	Add(Out, Act::SpendNight, "Spend the night together");
	if (Who.Woman != (With.Woman ? 1 : 0)) { Add(Out, Act::TryForBaby, "Try for a baby"); }
	if (!IsSpouse(Tie) && !HasSpouse(Who)) { Add(Out, Act::Propose, "Propose (" + Cash(RingCost) + " ring)"); }
	Add(Out, Act::BreakUp, IsSpouse(Tie) ? "Get divorced" : "Break up");
}

std::string Sim::DoRomance(Player& Who, Npc& With, Act What)
{
	Bond& Tie = Who.Bonds[With.Id];
	const float Trust = OpinionOf(With.Id, Who.Id).Trust;
	const int Appeal = Who.Traits[static_cast<int>(Base::Looks)] + SkillLevel(Who.Id, Skill::Charisma) / 2 + (Has(Who.Id, Perk::Charmer) ? 2 : 0) + Who.Outfit - (Who.Grime >= 70 ? 3 : 0);
	switch (What)
	{
	case Act::Flirt:
		if (Clock - Tie.LastFlirt < 3) { return With.Name + " laughs. Give it a little time."; }
		Tie.LastFlirt = Clock;
		if (Trust < 0.f || Roll() > 0.45f + 0.05f * static_cast<float>(Appeal) + Trust / 200.f + 0.25f * (LeanOf(With, Bent::Flirts) - 1.f))
		{
			Tie.Love = Capped(Tie.Love - 2);
			Felt(Who, Moment::Rejected);
			return With.Name + " isn't feeling it.";
		}
		Tie.Love = Capped(Tie.Love + 5 + Appeal);
		Did(Who, WantKind::Flirt);
		Practise(Who.Id, Skill::Charisma, 5);
		return With.Name + (Tie.Love >= 30 ? " can't stop smiling at you." : " smiles.");
	case Act::AskOut:
		if (With.Personality.Honesty >= 0.8f && Who.Felonies > 0) { return With.Name + " won't date somebody with your record."; }
		if (Trust < 10.f) { return With.Name + " likes you, but doesn't trust you yet."; }
		Tie.Stage = static_cast<int>(Romance::Dating);
		Tie.LastDate = Clock - 12;
		return "You and " + With.Name + " are dating.";
	case Act::GoOnDate:
		if (Clock - Tie.LastDate < 12) { return "You just went out. Let " + With.Name + " miss you."; }
		if (!Pay(Who, DateCost)) { return "You can't afford a night out."; }
		Tie.LastDate = Clock;
		Tie.Love = Capped(Tie.Love + 10 + Appeal);
		Shift(With, Who.Id, 4.f, -5.f, 2.f);
		With.Needs[static_cast<int>(Need::Company)] = 0.f;
		Who.Lonely = Capped(Who.Lonely - 50);
		Who.Bored = Capped(Who.Bored - 30);
		Felt(Who, Moment::Date);
		return "You and " + With.Name + " have a great time.";
	case Act::SpendNight:
	case Act::TryForBaby:
	{
		if (Clock - Tie.LastNight < 12) { return With.Name + " needs some sleep."; }
		if (Tie.Love < 50 || Trust < 10.f) { return With.Name + " wants to take it slower."; }
		const bool bTrying = What == Act::TryForBaby;
		if (bTrying && !IsSpouse(Tie) && Tie.Love < 80) { return With.Name + " isn't ready for a baby."; }
		if (Roll() > 0.6f + static_cast<float>(Tie.Love) / 250.f) { return With.Name + " isn't in the mood tonight."; }
		Tie.LastNight = Clock;
		Tie.Love = Capped(Tie.Love + 5);
		Who.Lonely = Capped(Who.Lonely - 60);
		Strain(Who, -20);
		With.Needs[static_cast<int>(Need::Company)] = 0.f;
		const bool bPlayerCarries = Who.Woman != 0;
		const bool bPossible = Who.Woman != (With.Woman ? 1 : 0) && (bPlayerCarries || With.Age <= OldestMother);
		const bool bAlready = std::any_of(Who.Babies.begin(), Who.Babies.end(), [&](const Expecting& Baby) { return Baby.PlayerCarries ? bPlayerCarries : Baby.With == With.Id; });
		if (bPossible && !bAlready && Roll() < (bTrying ? 0.3f : 0.02f))
		{
			Expecting Baby;
			Baby.With = With.Id;
			Baby.Due = Clock + PregnancyHours;
			Baby.PlayerCarries = bPlayerCarries;
			Who.Babies.push_back(Baby);
			return "The lights go out. Weeks later there's news: " + (bPlayerCarries ? std::string("you're") : With.Name + " is") + " pregnant.";
		}
		return "The lights go out. You wake up next to " + With.Name + ".";
	}
	case Act::Propose:
		if (Tie.Love < 80 || Trust < 40.f) { return With.Name + " isn't ready to get married."; }
		if (!Pay(Who, RingCost)) { return "You can't afford a ring."; }
		Tie.Stage = static_cast<int>(Romance::Married);
		Tie.Love = 100;
		Felt(Who, Moment::Married);
		return With.Name + " says yes! You get married at the courthouse.";
	default:
		EndRomance(Who, With, false);
		return "It's over between you and " + With.Name + ".";
	}
}

void Sim::EndRomance(Player& Who, Npc& With, bool bAngry)
{
	Bond& Tie = Who.Bonds[With.Id];
	if (IsSpouse(Tie))
	{
		// Wisconsin is a community property state, so a divorce starts from an even split.
		const int Half = Who.Stashed / 2;
		Who.Stashed -= Half;
		Tell(Who.Id, "The divorce splits your savings. " + With.Name + " gets " + Cash(Half) + ".");
	}
	Tie.Stage = static_cast<int>(Romance::None);
	Tie.Love = 0;
	Felt(Who, Moment::BrokenUp);
	Shift(With, Who.Id, bAngry ? -40.f : -15.f, 0.f, -5.f);
}

std::string Sim::DoFamily(Player& Who, Act What)
{
	if (What == Act::Adopt)
	{
		if (Who.Felonies > 0 || Who.SupervisedUntil > Clock) { return "The agency turned you down after a background check."; }
		if (Who.Employer < 0 && !HasSpouse(Who)) { return "The agency wants to see a steady job or a spouse first."; }
		if (!Pay(Who, AdoptionCost)) { return "Adoption costs " + Cash(AdoptionCost) + "."; }
		Expecting Soon;
		Soon.Due = Clock + AdoptionHours;
		Who.Babies.push_back(Soon);
		return "You're approved. Your child comes home in three days.";
	}
	if (Clock - Who.LastFamilyTime < 6) { return "You just spent time together."; }
	Who.LastFamilyTime = Clock;
	for (Child& Kid : Who.Children) { Kid.Care = Capped(Kid.Care + 25); }
	Practise(Who.Id, Skill::Charisma, 6);
	Who.Lonely = Capped(Who.Lonely - 30);
	Strain(Who, -10);
	Did(Who, WantKind::Family);
	return "You spend time with your family.";
}

void Sim::UpdateFamily(Player& Who)
{
	static const char* const Names[] = {"Rosie", "Eli", "June", "Theo", "Maya", "Owen", "Ruby", "Leo", "Nora", "Sam", "Ivy", "Max"};
	const bool bMorning = Clock % 24 == 8;

	std::vector<PersonId> Lovers;
	for (auto& Tie : Who.Bonds)
	{
		if (!IsLover(Tie.second)) { continue; }
		const Npc* Person = FindNpc(Tie.first);
		if (!Person || !Person->Alive)
		{
			Tell(Who.Id, "You lost " + NameOf(Tie.first) + ".");
			Felt(Who, Moment::Grief);
			Scare(Who, Dread::Loss);
			Tie.second.Stage = static_cast<int>(Romance::None);
			continue;
		}
		Lovers.push_back(Tie.first);
	}
	for (PersonId Id : Lovers)
	{
		Npc& Person = *FindNpc(Id);
		Bond& Tie = Who.Bonds[Id];
		if (Lovers.size() > 1 && Roll() < 0.02f)
		{
			Tell(Who.Id, Person.Name + " found out you're seeing somebody else.");
			EndRomance(Who, Person, true);
			continue;
		}
		if (!bMorning) { continue; }
		if (Clock - std::max(Tie.LastFlirt, std::max(Tie.LastDate, Tie.LastNight)) > 24) { Tie.Love = Capped(Tie.Love - 3); }
		if (IsSpouse(Tie)) { Who.Stashed += 25; } // a second income
		if (Tie.Love < 15 || OpinionOf(Id, Who.Id).Trust < -15.f)
		{
			Tell(Who.Id, Person.Name + " left you.");
			EndRomance(Who, Person, true);
		}
	}

	for (size_t Index = 0; Index < Who.Babies.size();)
	{
		const Expecting Baby = Who.Babies[Index];
		const Npc* Parent = FindNpc(Baby.With);
		const bool bLost = !Baby.PlayerCarries && Baby.With != Nobody && (!Parent || !Parent->Alive);
		if (!bLost && Clock < Baby.Due) { ++Index; continue; }
		Who.Babies.erase(Who.Babies.begin() + static_cast<std::ptrdiff_t>(Index));
		if (bLost) { continue; }
		Child Kid;
		Kid.Name = Names[static_cast<size_t>(std::min(11, static_cast<int>(Roll() * 12.f)))];
		Kid.OtherParent = Baby.With;
		Kid.Born = Clock;
		Who.Children.push_back(Kid);
		Felt(Who, Moment::NewBaby);
		Tell(Who.Id, Baby.With == Nobody ? Kid.Name + " comes home with you. You're a parent now." : "You and " + NameOf(Baby.With) + " have a baby: " + Kid.Name + "!");
	}

	if (!bMorning) { return; }
	const bool bHelp = std::any_of(Lovers.begin(), Lovers.end(), [&](PersonId Id) { return IsSpouse(Who.Bonds[Id]); });
	for (size_t Index = 0; Index < Who.Children.size();)
	{
		Child& Kid = Who.Children[Index];
		if ((Clock - Kid.Born) / HoursPerChildYear >= 18)
		{
			Tell(Who.Id, Kid.Name + " is all grown up and moves out on their own.");
			Who.Children.erase(Who.Children.begin() + static_cast<std::ptrdiff_t>(Index));
			continue;
		}
		Kid.Care -= bHelp ? 3 : 8;
		if (Who.Stashed >= ChildCost) { Who.Stashed -= ChildCost; }
		else { Kid.Care -= 15; }
		if (InCustody(Who.Id) && !bHelp) { Kid.Care -= 10; }
		if (Who.Lives == static_cast<int>(Home::Street)) { Kid.Care -= 10; }
		Kid.Care = Capped(Kid.Care);
		if (Kid.Care == 0)
		{
			Tell(Who.Id, "The county placed " + Kid.Name + " with relatives. They weren't being looked after.");
			Felt(Who, Moment::Grief);
			Who.Children.erase(Who.Children.begin() + static_cast<std::ptrdiff_t>(Index));
			continue;
		}
		++Index;
	}
}

// What you can do

std::vector<Choice> Sim::Choices(PersonId PlayerId, const Nearby& Here) const
{
	std::vector<Choice> Out;
	const Player* Human = FindPlayer(PlayerId);
	if (!Human) { return Out; }
	if (!Human->Ready) { SetupChoices(*Human, Out); return Out; }
	CourtChoices(*Human, Here.Court, Out);
	if (InCustody(PlayerId)) { InsideChoices(*Human, Here, Out); return Out; }
	if (Human->Asleep > 0) { Out.clear(); Add(Out, Act::WakeUp, "Wake up"); return Out; }
	if (Human->Game.Active) { Out.clear(); Add(Out, Act::LetSkillDecide, "Let your skill decide"); Add(Out, Act::StopGame, "Stop"); return Out; }
	// Court first, then the person in front of you, then the place you're in.
	const Npc* Person = FindNpc(Here.Who);
	if (Person && Person->Where == Place::Away) { Nearby Without = Here; Without.Who = Nobody; return Choices(PlayerId, Without); }
	// Nobody deals, talks or dates while asleep or held captive.
	if (Person && Person->Alive && Person->HeldBy == Nobody && !IsSleeping(Here.Who))
	{
		Add(Out, Act::Business, "Ask about work");
		Add(Out, Act::GetToKnow, "Get to know them");
		const auto Known = Human->Secrets.find(Here.Who);
		if (Known != Human->Secrets.end() && !Known->second) { Add(Out, Act::Pressure, "Use their secret against them"); }
		else if (Person->Job == Role::Cop && ReactTo(Here.Who, PlayerId) == Reaction::Arrest) { Add(Out, Act::Pressure, "Offer a bribe"); }
		if (Person->CrewOf == PlayerId) { Add(Out, Act::Recruit, "Let them go from your crew"); }
		else if (!IsLaw(*Person) && OpinionOf(Here.Who, PlayerId).Trust >= TrustToJoin(*Person)) { Add(Out, Act::Recruit, "Hire them for your crew"); }
		WishChoices(*Human, *Person, Out);
		if (Human->BreakIn == 0) { RomanceChoices(*Human, *Person, Out); } // nor with somebody who broke in
	}
	UnrestChoices(*Human, Here, Out); // while it lasts, it's what everybody is there for
	LootChoices(*Human, Here, Out);
	InsideHouseChoices(*Human, Here, Out);
	StreetChoices(*Human, Here, Out);
	CareerChoices(*Human, Here, Out);
	CareChoices(*Human, Here, Out);
	NeedChoices(*Human, Here, Out);
	WorkChoices(*Human, Here, Out);
	SchoolChoices(*Human, Here, Out);
	FarmChoices(*Human, Here, Out);
	PropertyChoices(*Human, Here, Out);
	LandChoices(*Human, Here, Out);
	if (!Person)
	{
		if (!Human->Children.empty()) { Add(Out, Act::FamilyTime, "Spend time with your family"); }
		const bool bAdopting = std::any_of(Human->Babies.begin(), Human->Babies.end(), [](const Expecting& Baby) { return Baby.With == Nobody; });
		if (Here.Court && !bAdopting) { Add(Out, Act::Adopt, "Apply to adopt a child (" + Cash(AdoptionCost) + ")"); }
	}
	for (int Slot = 0; Slot <= 2; ++Slot) { if (Human->Wants[Slot].Kind >= 0) { Add(Out, Act::DropWant, Slot == 0 ? "Dream of something else" : "Let this want go", Slot); } }
	return Out;
}

std::string Sim::Do(PersonId PlayerId, const Nearby& Here, Act What, int Extra)
{
	const std::vector<Choice> Offered = Choices(PlayerId, Here);
	const bool bOffered = std::any_of(Offered.begin(), Offered.end(), [&](const Choice& Next) { return Next.What == What && Next.Extra == Extra; });
	if (!bOffered) { return std::string(); }
	Player& Human = *FindPlayer(PlayerId);
	switch (What)
	{
	case Act::ChooseBody: case Act::AddPoint: case Act::StartOver: case Act::FinishSetup: return DoSetup(Human, What, Extra);
	case Act::Business: return DoBusiness(PlayerId, Here.Who);
	case Act::GetToKnow: return GetToKnow(PlayerId, Here.Who);
	case Act::Pressure: return Pressure(PlayerId, Here.Who);
	case Act::Recruit: return Recruit(PlayerId, Here.Who);
	case Act::Flirt: case Act::AskOut: case Act::GoOnDate: case Act::SpendNight: case Act::TryForBaby: case Act::Propose: case Act::BreakUp:
		return DoRomance(Human, *FindNpc(Here.Who), What);
	case Act::GrantWish: return DoWish(Human, Here);
	case Act::FamilyTime: case Act::Adopt: return DoFamily(Human, What);
	case Act::Apply: case Act::StartShift: case Act::EndShift: case Act::Quit: case Act::WorkTask: case Act::LoseEvidence: return DoWork(Human, Here, What, Extra);
	case Act::Eat: case Act::Sleep: case Act::SleepRough: case Act::WakeUp: case Act::Rent: case Act::HideGoods: case Act::TakeGoods:
	case Act::Buy: case Act::Ride: case Act::HaveFun: case Act::Wash: case Act::Cook: case Act::WatchTv: case Act::ReadBook: case Act::LiftWeights: case Act::PayBills: case Act::Deposit: case Act::BurnLogs:
	case Act::StoreThings: case Act::FetchThings: case Act::FixJunk:
		return DoNeed(Human, Here, What, Extra);
	case Act::Bandage: case Act::CleanWound: case Act::StitchWound: case Act::TakeOutBullet: case Act::SplintBone: case Act::TakePills:
	case Act::HelpHurt: case Act::SeeDoctor: case Act::Surgery: case Act::HospitalBed: case Act::Therapy: case Act::PayHospital:
		return DoCare(Human, Here, What, Extra);
	case Act::DropWant:
		++Human.Dropped;
		if (Extra == 0) { PickDream(Human); } else { Human.Wants[Extra] = Want(); }
		return std::string();
	case Act::BagUp: case Act::DemandMoney: case Act::CollectMoney: case Act::FollowTarget: case Act::StrikeTarget: return DoCareer(Human, Here, What, Extra);
	case Act::Enroll: case Act::GoToClass: case Act::SitExam: case Act::DropOut: return DoSchool(Human, Here, What, Extra);
	case Act::LeaseFarm: case Act::EndLease: case Act::BuyStock: case Act::FarmChore: case Act::SellStock: return DoFarm(Human, Here, What, Extra);
	case Act::ChopTree: case Act::PlantTree: case Act::SellLogs: case Act::SawLogs: case Act::SellBoards: case Act::DigGround: case Act::RaiseGround: case Act::BuryBag: case Act::DigUpBag: return DoLand(Human, Here, What);
	case Act::BuyHouse: case Act::FixHouse: case Act::MoveIn: case Act::RentOut: case Act::ListHouse: case Act::Unlist: case Act::AcceptOffer: case Act::DeclineOffer: case Act::BuyLot: case Act::PlanHouse: case Act::BuildStage:
		return DoProperty(Human, Here, What, Extra);
	case Act::BuySome: case Act::BuyBulk: case Act::OfferGoods: case Act::Kidnap: case Act::DemandRansom: case Act::Release:
	case Act::LookInside:
		return DoStreet(PlayerId, Here, What, Extra);
	case Act::DoTime: case Act::WorkDetail: case Act::WorkOut: case Act::AskGuard: case Act::LetIn: case Act::SendAway: return DoInside(Human, Here, What);
	case Act::Burgle: case Act::RobHouse: case Act::Knock: case Act::GoIn: case Act::TakeItem: case Act::Leave: case Act::WakeThem: case Act::ShutAlarm: return DoHouse(Human, Here, What);
	case Act::SearchStash: case Act::StealStash: case Act::ReturnWallet: case Act::PickPocket: case Act::SellThings: case Act::UseThing: return DoLoot(Human, Here, What, Extra);
	case Act::March: case Act::JoinTown: case Act::JoinTroops: case Act::LeaveSide: case Act::DigRecords: case Act::PublishFiles: case Act::BuryFiles: case Act::WinOver:
	case Act::Barricade: case Act::HoldLine: case Act::Sabotage: case Act::ManCheckpoint: case Act::Inform: case Act::Broker:
		return DoUnrest(Human, Here, What);
	case Act::LetSkillDecide: return SkillDecides(Human, Here);
	case Act::StopGame: Human.Game.Active = false; Human.Game.Won = false; return std::string();
	default: return DoCourt(Human, What);
	}
}
}
