// Arrest to release, modeled on how Wisconsin does it: police report, the D.A.'s charging decision, initial appearance and bail,
// preliminary hearing for felonies, plea offer, jury trial, and a sentence from the judge. docs/LAW.md lists the sources and shortcuts.
#include "TownSim.h"
#include <algorithm>
#include <cstdlib>

namespace Town
{
namespace
{
struct CrimeFacts
{
	const char* Name;
	const char* Class;
	bool bFelony;
	bool bViolent;
	int MaxConfinement; // months behind bars
	int MaxSupervision; // months of extended supervision after prison
	int Usual;          // months a first offender might get after a trial
	int Bail;
};
const CrimeFacts& Facts(Crime What)
{
	static const CrimeFacts List[] = {
		{"theft", "Class A misdemeanor", false, false, 9, 0, 1, 150},
		{"theft from a person", "Class G felony", true, false, 60, 60, 12, 400},
		{"robbery", "Class E felony", true, true, 120, 60, 36, 700},
		{"battery", "Class A misdemeanor", false, true, 9, 0, 2, 200},
		{"battery to an officer", "Class H felony", true, true, 36, 36, 12, 500},
		{"second-degree intentional homicide", "Class B felony", true, true, 480, 240, 150, 5000},
		{"first-degree intentional homicide", "Class A felony", true, true, 240, 240, 240, 10000}, // life; the game allows release after 20 years
		{"bail jumping", "Class A misdemeanor", false, false, 9, 0, 2, 300},
		{"bail jumping", "Class H felony", true, false, 36, 36, 12, 600},
		{"burglary", "Class F felony", true, false, 90, 60, 18, 500},
		{"burglary with someone home", "Class E felony", true, true, 120, 60, 30, 700},
		{"false imprisonment", "Class H felony", true, true, 36, 36, 18, 600},
		{"kidnapping", "Class C felony", true, true, 300, 180, 96, 2500},
		{"kidnapping for ransom", "Class B felony", true, true, 480, 240, 180, 5000},
		{"possession of drugs", "misdemeanor", false, false, 6, 0, 1, 150},
		{"possession with intent to deliver", "Class I felony", true, false, 18, 24, 8, 300},
		{"possession with intent to deliver", "Class H felony", true, false, 36, 36, 14, 500},
		{"possession with intent to deliver", "Class G felony", true, false, 60, 60, 20, 700},
		{"possession with intent to deliver", "Class F felony", true, false, 90, 60, 30, 1000},
		{"possession with intent to deliver", "Class E felony", true, false, 120, 60, 42, 1500},
		{"possession with intent to deliver", "Class D felony", true, false, 180, 120, 60, 2500},
		{"possession with intent to deliver", "Class C felony", true, false, 300, 180, 96, 4000},
		{"extortion", "Class H felony", true, true, 36, 36, 14, 500},
		{"civil disorder", "federal felony", true, true, 60, 36, 14, 800}};
	static_assert(sizeof(List) / sizeof(List[0]) == static_cast<size_t>(Crime::Count), "one row for every crime");
	return List[static_cast<int>(What)];
}

const char* const JudgeName = "Judge Whitlock";
constexpr int LawyerFee = 250;
constexpr int HoursToRespond = 6;
constexpr int GraceHours = 3;

std::string Dollars(int Amount) { return "$" + std::to_string(Amount); }
std::string Term(int Months)
{
	if (Months < 24) { return std::to_string(Months) + (Months == 1 ? " month" : " months"); }
	const int Years = Months / 12, Rest = Months % 12;
	return std::to_string(Years) + " years" + (Rest ? " and " + std::to_string(Rest) + (Rest == 1 ? " month" : " months") : "");
}
int Months(int Hours, int HoursPerMonth) { return std::max(1, (Hours + HoursPerMonth - 1) / HoursPerMonth); }
bool AnyFelony(const std::vector<Charge>& List)
{
	return std::any_of(List.begin(), List.end(), [](const Charge& Of) { return Facts(Of.What).bFelony; });
}
std::string ListCharges(const std::vector<Charge>& List)
{
	std::string Out;
	for (const Charge& Of : List) { Out += (Out.empty() ? "" : ", ") + std::string(Facts(Of.What).Name) + " (" + Facts(Of.What).Class + ")"; }
	return Out;
}
Charge Worst(const std::vector<Charge>& List)
{
	return *std::max_element(List.begin(), List.end(), [](const Charge& A, const Charge& B) { return Facts(A.What).Usual < Facts(B.What).Usual; });
}
Crime Reduced(Crime What)
{
	switch (What)
	{
	case Crime::Homicide: return Crime::ReducedHomicide;
	case Crime::Robbery: return Crime::TheftFromPerson;
	case Crime::TheftFromPerson: return Crime::Theft;
	case Crime::BatteryToOfficer: return Crime::Battery;
	case Crime::FelonyBailJumping: return Crime::BailJumping;
	case Crime::HomeBurglary: return Crime::Burglary;
	case Crime::Burglary: return Crime::Theft;
	case Crime::RansomKidnapping: return Crime::Kidnapping;
	case Crime::Kidnapping: return Crime::FalseImprisonment;
	case Crime::DrugsI: return Crime::Possession;
	case Crime::DrugsH: case Crime::DrugsG: case Crime::DrugsF: case Crime::DrugsE: case Crime::DrugsD: case Crime::DrugsC:
		return static_cast<Crime>(static_cast<int>(What) - 1);
	default: return What;
	}
}
bool HasLawyer(const Player& Who) { return Who.Lawyer || HasDegree(Who, Course::LawSchool); } // you can speak for yourself, and mean it
CourtStage StageOf(const Player& Who) { return static_cast<CourtStage>(Who.Stage); }
void SetStage(Player& Who, CourtStage To, int Hour) { Who.Stage = static_cast<int>(To); Who.NextCourt = Hour; }
}

bool Sim::InCustody(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	return Human && (Human->JailHours > 0 || (StageOf(*Human) != CourtStage::None && !Human->OutOnBail));
}

bool Sim::CanSkipTime(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	return (Human && Human->Asleep > 0) || (Human && Human->Skipping && Human->Visitor == Nobody && InCustody(PlayerId) && (Human->JailHours > 0 || (StageOf(*Human) != CourtStage::Bond && StageOf(*Human) != CourtStage::Offer)));
}

// Taking money without force is theft. Threatening or hurting somebody for it makes it robbery.
Crime Sim::Classify(const TruthEvent& Fact) const
{
	if (Fact.What == Deed::Kill) { return Crime::Homicide; }
	if (Fact.What == Deed::Hurt)
	{
		const Npc* Victim = FindNpc(Fact.Target);
		return Victim && IsLaw(*Victim) ? Crime::BatteryToOfficer : Crime::Battery;
	}
	if (Fact.What == Deed::Dealing) { return Crime::DrugsI; }
	if (Fact.What == Deed::Extortion) { return Crime::Extortion; }
	if (Fact.What == Deed::Burglary) { return Fact.Target == Nobody ? Crime::Burglary : Crime::HomeBurglary; }
	if (Fact.What == Deed::Kidnap)
	{
		// Letting the victim go unharmed before trial is what brings a ransom case down a class.
		const Npc* Victim = FindNpc(Fact.Target);
		return Victim && Victim->Alive ? Crime::Kidnapping : Crime::RansomKidnapping;
	}
	for (const TruthEvent& Other : Log)
	{
		if (Other.Actor == Fact.Actor && Other.Where == Fact.Where && std::abs(Other.Hour - Fact.Hour) <= 1 && (Other.What == Deed::Threat || Other.What == Deed::Hurt)
			&& (Fact.Target == Nobody || Other.Target == Fact.Target)) { return Crime::Robbery; }
	}
	return Crime::Theft;
}

// Only people who were there can testify: what somebody heard from a friend is hearsay. Scared people, crew and loved ones stay quiet.
float Sim::CaseStrength(PersonId PlayerId, const Charge& Of) const
{
	if (Of.EventId == 0) { return 0.95f; } // no witness needed: court records, or what was in your pockets
	const Player* Human = FindPlayer(PlayerId);
	float Doubt = 1.f;
	for (const Npc& Person : People)
	{
		if (!IsAround(Person) || Person.CrewOf == PlayerId) { continue; } // people who moved away don't come back to testify
		const Opinion View = OpinionOf(Person.Id, PlayerId);
		const auto Tie = Human ? Human->Bonds.find(Person.Id) : std::map<PersonId, Bond>::const_iterator();
		const bool bLoves = Human && Tie != Human->Bonds.end() && Tie->second.Stage != static_cast<int>(Romance::None);
		const bool bCop = IsLaw(Person);
		if (!bCop && (bLoves || View.Trust >= 50.f || View.Fear >= 65.f + 30.f * Person.Personality.Bravery)) { continue; }
		for (const Memory& Known : Person.Memories)
		{
			if (Known.EventId != Of.EventId || Known.Actor != PlayerId || Known.How == Source::Heard || Known.Certainty < 0.6f) { continue; }
			Doubt *= Known.How == Source::DoneToMe ? 0.4f : bCop ? 0.35f : 0.55f;
		}
	}
	return 1.f - Doubt;
}

int Sim::Arrest(PersonId PlayerId)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human || InCustody(PlayerId)) { return 0; }
	const int Seized = EmptyPockets(*Human);
	Human->OnShift = 0;
	Human->Asleep = 0;
	StepOutside(PlayerId);

	std::set<int> Leads;
	for (const Npc& Person : People)
	{
		if (!Person.Alive || !IsLaw(Person)) { continue; }
		for (const Memory& Known : Person.Memories) { if (IsHotLead(Known, PlayerId)) { Leads.insert(Known.EventId); } }
	}
	for (const TruthEvent& Fact : Log)
	{
		const Npc* Victim = FindNpc(Fact.Target);
		if (Fact.What == Deed::Kidnap && Fact.Actor == PlayerId && Victim && Victim->HeldBy == PlayerId && !Human->Settled.count(Fact.Id)) { Leads.insert(Fact.Id); }
	}
	if (Human->Warrant)
	{
		Charge Skipped;
		Skipped.What = AnyFelony(Human->Charges) ? Crime::FelonyBailJumping : Crime::BailJumping;
		Human->Charges.push_back(Skipped);
		Human->Warrant = 0;
	}
	if (Clock < Human->Part.Marked) // the troops want them for what they did in the unrest
	{
		Charge Rebel;
		Rebel.What = Crime::CivilDisorder;
		Human->Charges.push_back(Rebel);
		Human->Part.Marked = 0;
	}
	for (int Id : Leads)
	{
		Charge Fresh;
		Fresh.EventId = Id;
		Fresh.What = Classify(Log[static_cast<size_t>(Id - 1)]);
		Human->Charges.push_back(Fresh);
		Human->Settled.insert(Id);
	}
	ChargeForGoods(*Human);
	for (Npc& Person : People)
	{
		if (Person.HeldBy != PlayerId) { continue; }
		Tell(PlayerId, "The police find " + Person.Name + " at your place.");
		SetFree(Person);
	}
	Human->OutOnBail = 0;
	Strain(*Human, 20);
	MeetInmates(*Human);
	SetStage(*Human, CourtStage::Report, Clock + 1);
	Tell(PlayerId, "You're booked into the county jail. The D.A. is reading the police report.");
	return Seized;
}

void Sim::FileCharges(Player& Who)
{
	// The D.A. only files what they believe they can prove.
	std::vector<Charge> Filed;
	for (const Charge& Of : Who.Charges) { if (CaseStrength(Who.Id, Of) >= 0.3f) { Filed.push_back(Of); } }
	Who.Charges.swap(Filed);
	if (Who.Charges.empty())
	{
		Tell(Who.Id, "The D.A. declined to file charges. There aren't enough witnesses. You're free to go.");
		CloseCase(Who, false);
		return;
	}
	if (Clock < Who.SupervisedUntil)
	{
		Who.Revoked = std::max(1, Who.SupervisedUntil - Clock);
		Who.SupervisedUntil = 0;
		Tell(Who.Id, "Your supervision is revoked. You owe " + Term(Months(Who.Revoked, HoursPerPrisonMonth)) + " on top of whatever happens here.");
	}
	// Bail is there to bring people back to court, so it looks at the charge, the record and past no-shows.
	const Charge Top = Worst(Who.Charges);
	const bool bSign = !Facts(Top.What).bFelony && Who.Convictions == 0 && Who.MissedCourt == 0;
	Who.Bail = bSign ? 0 : Facts(Top.What).Bail * (2 + std::min(4, Who.Convictions) + 2 * Who.MissedCourt) / 2;
	SetStage(Who, CourtStage::Bond, Clock + HoursToRespond);
	Tell(Who.Id, "Initial appearance. The D.A. charges you with " + ListCharges(Who.Charges) + ". "
		+ (bSign ? std::string(JudgeName) + " lets you out on a signature bond." : std::string(JudgeName) + " sets bail at " + Dollars(Who.Bail) + "."));
}

void Sim::HoldHearing(Player& Who)
{
	if (AnyFelony(Who.Charges))
	{
		// Preliminary hearing: is there probable cause that a felony was committed? Misdemeanors skip this.
		std::vector<Charge> Bound;
		for (const Charge& Of : Who.Charges) { if (!Facts(Of.What).bFelony || CaseStrength(Who.Id, Of) >= 0.25f) { Bound.push_back(Of); } }
		if (Bound.size() < Who.Charges.size()) { Tell(Who.Id, "Preliminary hearing: a felony charge is dismissed for lack of probable cause."); }
		Who.Charges.swap(Bound);
	}
	std::vector<Charge> Alive;
	for (const Charge& Of : Who.Charges) { if (CaseStrength(Who.Id, Of) > 0.f) { Alive.push_back(Of); } }
	Who.Charges.swap(Alive);
	if (Who.Charges.empty())
	{
		Tell(Who.Id, "Nobody is left to testify. The case is dismissed.");
		CloseCase(Who, false);
		return;
	}
	const Charge Top = Worst(Who.Charges);
	const float Strength = CaseStrength(Who.Id, Top);
	const Crime Deal = Strength < 0.8f ? Reduced(Top.What) : Top.What; // a shaky case gets a better deal
	Who.OfferCrime = static_cast<int>(Deal);
	Who.OfferMonths = std::max(1, Facts(Deal).Usual * (HasLawyer(Who) ? 5 : 6) / 10 * (4 + std::min(4, Who.Convictions)) / 4);
	SetStage(Who, CourtStage::Offer, Clock + HoursToRespond);
	Tell(Who.Id, "The D.A.'s offer: plead guilty to " + std::string(Facts(Deal).Name) + " and they'll recommend " + Term(Who.OfferMonths) + ". The judge doesn't have to follow it.");
}

void Sim::HoldTrial(Player& Who)
{
	std::vector<Charge> Guilty, Hung;
	for (const Charge& Of : Who.Charges)
	{
		const float Case = CaseStrength(Who.Id, Of) - (HasLawyer(Who) ? 0.12f : 0.f) + 0.3f * (Roll() - 0.5f);
		int Votes = 0;
		for (int Juror = 0; Juror < 12; ++Juror) { if (Case + 0.2f * (Roll() - 0.5f) > 0.55f) { ++Votes; } }
		if (Votes == 12) { Guilty.push_back(Of); }
		else if (Votes > 0) { Hung.push_back(Of); }
	}
	if (!Guilty.empty())
	{
		Tell(Who.Id, "The jury of twelve finds you guilty of " + ListCharges(Guilty) + ".");
		Sentence(Who, Guilty, false);
		return;
	}
	if (!Hung.empty() && Who.Mistrials == 0)
	{
		++Who.Mistrials;
		Who.Charges.swap(Hung);
		Tell(Who.Id, "The jury can't agree. It's a mistrial, and the D.A. will try again.");
		HoldHearing(Who);
		return;
	}
	Tell(Who.Id, Hung.empty() ? "Not guilty. You walk out of the courthouse." : "The jury is stuck again, and the D.A. drops the case.");
	CloseCase(Who, false);
}

// The judge weighs how serious the crime was, the person's character, and the need to protect the public.
void Sim::Sentence(Player& Who, const std::vector<Charge>& Guilty, bool bPlea)
{
	const Charge Top = Worst(Guilty);
	const CrimeFacts& Main = Facts(Top.What);
	float Weight = 0.f;
	if (bPlea) { Weight = static_cast<float>(Who.OfferMonths) * (0.8f + 0.5f * Roll()); }
	else
	{
		for (const Charge& Of : Guilty) { Weight += static_cast<float>(Facts(Of.What).Usual) * 0.4f; }
		Weight += static_cast<float>(Main.Usual) * 0.6f;
		Weight *= (1.f + 0.3f * static_cast<float>(std::min(5, Who.Convictions))) * (0.85f + 0.3f * Roll());
	}
	if (Who.Employer >= 0) { Weight *= 0.85f; }    // steady work
	if (!Who.Children.empty()) { Weight *= 0.9f; } // children to look after
	if (Who.Revoked > 0) { Weight *= 1.3f; }       // did this while already supervised
	int Total = std::max(1, std::min(Main.MaxConfinement, static_cast<int>(Weight + 0.5f)));
	if (Top.What == Crime::Homicide) { Total = Main.MaxConfinement; } // life
	const bool bProbation = !Main.bViolent && Who.Convictions == 0 && Who.Revoked == 0 && Total <= 12;

	const int Served = Who.HeldHours;
	Who.Convictions += static_cast<int>(Guilty.size());
	for (const Charge& Of : Guilty) { if (Facts(Of.What).bFelony) { ++Who.Felonies; } }

	std::string Text = std::string(JudgeName) + " sentences you to ";
	if (bProbation)
	{
		const int Length = Main.bFelony ? 24 : 12;
		Who.SupervisedUntil = Clock + Length * HoursPerPrisonMonth;
		Text += Term(Length) + " of probation. Stay out of trouble or it turns into time.";
	}
	else if (!Main.bFelony || Total < 12)
	{
		// County jail: a quarter off for good behavior, and people with a job may leave for work.
		Who.InPrison = 0;
		Who.JailHours = std::max(1, (Total * HoursPerJailMonth * 3 + 3) / 4 - Served);
		Text += Term(Total) + " in the county jail.";
		if (Who.Employer >= 0) { Text += " You may leave to go to work."; }
	}
	else
	{
		// State prison: every day is served, then supervision of at least a quarter of that.
		Who.InPrison = 1;
		Who.JailHours = std::max(1, Total * HoursPerPrisonMonth - Served);
		const int After = std::min(Main.MaxSupervision, std::max(1, (Total + 2) / 4 + 1));
		Text += (Top.What == Crime::Homicide ? "life in prison, with release possible after " : "") + Term(Total) + (Top.What == Crime::Homicide ? "" : " in prison")
			+ ", then " + Term(After) + " of extended supervision.";
		Who.SupervisionWaiting = After * HoursPerPrisonMonth;
		if (Who.Employer >= 0) { LeaveJob(Who); Text += " You lose your job."; }
	}
	Tell(Who.Id, Text);
	CloseCase(Who, true);
	if (Who.JailHours > 0) { MeetInmates(Who); }
}

void Sim::CloseCase(Player& Who, bool bConvicted)
{
	if (Who.BailPaid > 0)
	{
		const int Back = bConvicted ? Who.BailPaid * 3 / 4 : Who.BailPaid;
		Who.Stashed += Back;
		Tell(Who.Id, "Your bail comes back: " + Dollars(Back) + (bConvicted ? ", after court costs and restitution." : "."));
	}
	if (Who.Revoked > 0)
	{
		if (Who.JailHours == 0) { Who.InPrison = Who.Revoked >= 12 * HoursPerPrisonMonth ? 1 : 0; }
		Who.JailHours += Who.Revoked;
		Who.Revoked = 0;
	}
	Who.Charges.clear();
	Who.Stage = static_cast<int>(CourtStage::None);
	Who.Bail = Who.OutOnBail = Who.BailPaid = Who.Lawyer = Who.Mistrials = Who.HeldHours = Who.OfferMonths = Who.OfferCrime = Who.Warrant = 0;
}

void Sim::MissCourt(Player& Who)
{
	Who.Warrant = 1;
	++Who.MissedCourt;
	Tell(Who.Id, "You missed court. " + (Who.BailPaid > 0 ? "Your " + Dollars(Who.BailPaid) + " bail is gone, and " : std::string()) + JudgeName + " signed a warrant for your arrest.");
	Who.BailPaid = 0;
}

void Sim::UpdateCourt(Player& Who)
{
	if (Who.JailHours > 0)
	{
		--Who.JailHours;
		if (!Who.InPrison && Who.Employer >= 0)
		{
			if (Clock % 24 >= 9 && Clock % 24 < 17) { Who.Stashed += Wage(Who.Id) / 2; } // work release: the county keeps some for room and board
			Who.LastWorked = Clock;
		}
		if (Who.JailHours == 0)
		{
			Tell(Who.Id, Who.SupervisionWaiting > 0 ? "You're out. You'll be on extended supervision for " + Term(Months(Who.SupervisionWaiting, HoursPerPrisonMonth)) + "." : "You're out. Time served.");
			if (Who.SupervisionWaiting > 0) { Who.SupervisedUntil = Clock + Who.SupervisionWaiting; }
			Who.SupervisionWaiting = 0;
			Who.InPrison = 0;
			Who.Skipping = 0;
			Who.Visitor = Nobody;
		}
		return;
	}
	if (Who.SupervisedUntil > 0 && Clock >= Who.SupervisedUntil)
	{
		Who.SupervisedUntil = 0;
		Tell(Who.Id, "Your supervision is over. You're done with the court.");
	}
	const CourtStage Stage = StageOf(Who);
	if (Stage == CourtStage::None || Who.Warrant) { return; }
	if (!Who.OutOnBail) { ++Who.HeldHours; }
	if (Who.OutOnBail && Who.NextCourt - Clock == 2) { Tell(Who.Id, "You're due at the courthouse in 2 hours."); }
	if (Clock < Who.NextCourt) { return; }
	switch (Stage)
	{
	case CourtStage::Report: FileCharges(Who); break;
	case CourtStage::Bond: DoCourt(Who, Act::StayInJail); break;
	case CourtStage::Offer: Tell(Who.Id, DoCourt(Who, Act::GoToTrial)); break;
	case CourtStage::Hearing:
	case CourtStage::Trial:
		if (Who.OutOnBail)
		{
			if (Clock >= Who.NextCourt + GraceHours) { MissCourt(Who); }
		}
		else if (Stage == CourtStage::Hearing) { HoldHearing(Who); }
		else { HoldTrial(Who); }
		break;
	default: break;
	}
}

void Sim::CourtChoices(const Player& Who, bool bAtCourt, std::vector<Choice>& Out) const
{
	const CourtStage Stage = StageOf(Who);
	if (Stage == CourtStage::None || Who.JailHours > 0 || Who.Warrant) { return; }
	const auto Offer = [&Out](Act What, const std::string& Label) { Choice Next; Next.What = What; Next.Label = Label; Out.push_back(Next); };
	if (Stage == CourtStage::Bond)
	{
		Offer(Act::PostBail, Who.Bail > 0 ? "Post " + Dollars(Who.Bail) + " bail" : "Sign the bond and go home");
		Offer(Act::StayInJail, "Stay in jail until court");
	}
	const bool bDue = (Stage == CourtStage::Hearing || Stage == CourtStage::Trial) && Who.OutOnBail && Clock >= Who.NextCourt - GraceHours;
	if (bAtCourt && bDue) { Offer(Act::Appear, Stage == CourtStage::Trial ? "Go in for your trial" : "Go in for your hearing"); }
	if (Stage == CourtStage::Offer)
	{
		Offer(Act::TakePlea, "Plead guilty to " + std::string(Facts(static_cast<Crime>(Who.OfferCrime)).Name) + " (" + Term(Who.OfferMonths) + " recommended)");
		Offer(Act::GoToTrial, "Go to trial");
	}
	if (!HasLawyer(Who) && (InCustody(Who.Id) || bAtCourt)) { Offer(Act::HireLawyer, "Hire a private lawyer for " + Dollars(LawyerFee)); }
}

std::string Sim::DoCourt(Player& Who, Act What)
{
	switch (What)
	{
	case Act::PostBail:
		if (!Pay(Who, Who.Bail)) { return "You can't cover " + Dollars(Who.Bail) + "."; }
		Who.BailPaid = Who.Bail;
		Who.OutOnBail = 1;
		SetStage(Who, CourtStage::Hearing, Clock + 36);
		return "You're out. Be at the courthouse in 36 hours, or lose the bail and get a warrant.";
	case Act::StayInJail:
		SetStage(Who, CourtStage::Hearing, Clock + 24); // cases move faster for people who are locked up
		return "You wait in the county jail. It counts toward any sentence.";
	case Act::HireLawyer:
		if (!Pay(Who, LawyerFee)) { return "You can't afford one. The public defender stays on your case."; }
		Who.Lawyer = 1;
		return "You hired a private lawyer. Expect a better offer and a better trial.";
	case Act::Appear:
		if (StageOf(Who) == CourtStage::Trial) { HoldTrial(Who); }
		else { HoldHearing(Who); }
		return std::string();
	case Act::TakePlea:
	{
		Charge Deal = Worst(Who.Charges);
		Deal.What = static_cast<Crime>(Who.OfferCrime);
		Sentence(Who, {Deal}, true);
		return std::string();
	}
	case Act::GoToTrial:
		SetStage(Who, CourtStage::Trial, Clock + (Who.OutOnBail ? 48 : 24));
		return "You plead not guilty. A jury of twelve will hear the case in " + std::to_string(Who.NextCourt - Clock) + " hours.";
	default: return std::string();
	}
}

std::string Sim::LawText(const Player& Who) const
{
	std::string Out;
	if (Who.JailHours > 0) { Out += std::string("\nServing time in ") + (Who.InPrison ? "state prison" : "the county jail") + ": " + Term(Months(Who.JailHours, Who.InPrison ? HoursPerPrisonMonth : HoursPerJailMonth)) + " left"; }
	if (Who.Warrant) { Out += "\nThere's a warrant out for you"; }
	else if (StageOf(Who) != CourtStage::None)
	{
		Out += "\nCourt: " + (StageOf(Who) == CourtStage::Report ? std::string("waiting on the D.A.") : ListCharges(Who.Charges));
		if (Who.OutOnBail && StageOf(Who) != CourtStage::Offer) { Out += ", be at the courthouse in " + std::to_string(std::max(0, Who.NextCourt - Clock)) + " hours"; }
	}
	if (Who.SupervisedUntil > Clock) { Out += "\nOn supervision for " + Term(Months(Who.SupervisedUntil - Clock, HoursPerPrisonMonth)); }
	if (Who.Convictions > 0) { Out += "\nRecord: " + std::to_string(Who.Convictions) + " convictions, " + std::to_string(Who.Felonies) + " of them felonies"; }
	return Out;
}
}
