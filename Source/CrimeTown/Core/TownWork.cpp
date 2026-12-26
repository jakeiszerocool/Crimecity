// Honest work. Every job is three steps that turn out something real, and what each workplace turns out moves prices around town.
// To add a job, add its three tasks in TownTasks.cpp and a row here.
#include "TownSim.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int ShiftHours = 8;
constexpr int RestHours = 10;      // from the end of one shift to the start of the next
constexpr int WeekTarget = 5;      // whole jobs in a week
constexpr int UsualSupply = 45;
constexpr int PoliceStation = 6;
constexpr int BatchesToRise = 6;   // for the first promotion, twice that for the second

std::string Wages(int Amount) { return "$" + std::to_string(Amount); }
void Post(std::vector<Choice>& Out, Act What, const std::string& Label, int Extra = 0)
{
	Choice Next;
	Next.What = What;
	Next.Extra = Extra;
	Next.Label = Label;
	Out.push_back(Next);
}
bool SamePlace(const Workplace& A, const Workplace& B) { return A.X == B.X && A.Y == B.Y; }
}

const std::vector<Workplace>& Workplaces()
{
	// Saved by number, so add new ones at the end. The three numbers after the boss are where, and how close counts. Two jobs in one building share them.
	static const std::vector<Workplace> List = {
		{"the corner store", "stock clerk", 9, 7, 21, 1, 0, false, "Marcus Bell", 0.f, 1100.f, 1200.f, Course::None, "a full store", {Task::CheckDelivery, Task::StockShelves, Task::RingUp}, false},
		{"the library", "library assistant", 11, 9, 18, 3, 0, false, nullptr, 1500.f, -9400.f, 3500.f, Course::None, "a cart of books back where they belong", {Task::SortReturns, Task::ShelveBooks, Task::HelpReader}, false},
		{"the courthouse", "night janitor", 12, 16, 24, 1, 1, true, nullptr, -9830.f, -38920.f, 4500.f, Course::None, "a clean floor of offices", {Task::EmptyBins, Task::MopHall, Task::LockUp}, false},
		{"the hospital", "orderly", 15, 0, 24, 3, 2, true, nullptr, 114500.f, -18000.f, 8000.f, Course::None, "a ward looked after", {Task::ReadCharts, Task::DeliverTrays, Task::MovePatient}, false},
		{"the castings plant", "furnace hand", 17, 6, 22, 1, 2, false, nullptr, -38600.f, -155700.f, 9000.f, Course::None, "a crate of castings", {Task::SetFurnace, Task::PourMetal, Task::GrindEdges}, false},
		{"the bowling alley", "lane attendant", 10, 12, 24, 1, 0, false, nullptr, 53500.f, -128300.f, 5000.f, Course::None, "a league night without a hitch", {Task::HandShoes, Task::WorkCounter, Task::FixPins}, false},
		{"the police station", "police officer", 22, 0, 24, 2, 1, true, nullptr, -11500.f, -43600.f, 5500.f, Course::PoliceAcademy, "a closed call", {Task::AnswerCalls, Task::TakeStatement, Task::WriteReport}, false},
		{"the hospital", "paramedic", 20, 0, 24, 2, 1, true, nullptr, 114500.f, -18000.f, 8000.f, Course::Paramedic, "a patient brought in alive", {Task::SizeUpScene, Task::ChestCompressions, Task::HandOver}, false},
		{"the fire station", "firefighter", 19, 0, 24, 1, 1, true, nullptr, -21000.f, -20500.f, 3500.f, Course::FireSchool, "a fire put out", {Task::GearUp, Task::HoldHose, Task::SearchRooms}, false},
		{"the courthouse", "attorney", 36, 8, 18, 4, 2, true, nullptr, -9830.f, -38920.f, 4500.f, Course::LawSchool, "a case closed", {Task::FindLaw, Task::CrossExamine, Task::CloseCase}, false},
		{"the dairy farm", "dairy hand", 14, 4, 20, 1, 0, false, nullptr, -165000.f, -133000.f, 7000.f, Course::None, "a tank of milk", {Task::MilkCows, Task::MixFeed, Task::MuckOut}, true},
		{"the cattle farm", "cattle hand", 14, 6, 19, 1, 0, false, nullptr, -49500.f, -213000.f, 8000.f, Course::None, "a trailer of steers", {Task::CountHerd, Task::MendFence, Task::LoadTrailer}, true},
		{"the potato farm", "field hand", 13, 6, 20, 1, 0, false, nullptr, -188500.f, -97500.f, 8000.f, Course::None, "a truck of potatoes", {Task::PlantRows, Task::GradePotatoes, Task::FillTruck}, true},
		{"the lumber mill", "sawyer", 16, 6, 20, 1, 1, false, nullptr, -20000.f, -175300.f, 7000.f, Course::None, "a stack of boards", {Task::ScaleLogs, Task::SetSaw, Task::GradeBoards}, false},
		{"the logging camp", "logger", 15, 6, 19, 1, 0, false, nullptr, -104100.f, -250000.f, 12000.f, Course::None, "a truck of logs", {Task::PickTree, Task::FellTree, Task::LoadLogs}, true}};
	return List;
}

// How the town is doing

int Sim::SupplyOf(int Work) const
{
	const auto Found = Supply.find(Work);
	return Found == Supply.end() ? UsualSupply : Found->second;
}
int Sim::PriceAt(int Work, int Cost) const
{
	const int Level = SupplyOf(Work);
	return Level < 25 ? Cost * 6 / 5 : Level > 70 ? Cost * 9 / 10 : Cost;
}
void Sim::UpdateSupplies()
{
	if (Clock % 6) { return; }
	for (auto Next = Supply.begin(); Next != Supply.end();)
	{
		Next->second += Next->second < UsualSupply ? 1 : -1;
		if (Next->second == UsualSupply) { Next = Supply.erase(Next); } else { ++Next; }
	}
}

// The job

bool Sim::IsAtWork(PersonId PlayerId, const Nearby& Here) const
{
	const Player* Who = FindPlayer(PlayerId);
	if (!Who || Who->Employer < 0 || Here.Work < 0 || Here.Work >= static_cast<int>(Workplaces().size())) { return false; }
	return SamePlace(Workplaces()[static_cast<size_t>(Who->Employer)], Workplaces()[static_cast<size_t>(Here.Work)]);
}

int Sim::Wage(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	if (!Human || Human->Employer < 0) { return 0; }
	const int Full = Workplaces()[static_cast<size_t>(Human->Employer)].Pay;
	const int Earned = Full + Full * (10 * SkillLevel(PlayerId, Skill::Work) + (Has(PlayerId, Perk::Raise) ? 15 : 0) + 12 * Human->Rank) / 100;
	return Earned - (Earned * WarTax() + 50) / 100;
}

void Sim::WorkChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	if (Here.Work < 0 || Here.Work >= static_cast<int>(Workplaces().size()) || Who.Inside != -1) { return; }
	if (IsAtWork(Who.Id, Here))
	{
		const Workplace& Work = Workplaces()[static_cast<size_t>(Who.Employer)];
		if (Who.OnShift && Who.LastTask < Clock) { Post(Out, Act::WorkTask, std::string(FactsOf(Work.Steps[Who.Step]).Title) + " (step " + std::to_string(Who.Step + 1) + " of 3)"); }
		if (Who.OnShift && Who.Employer == PoliceStation && WantedLevel(Who.Id) > 0) { Post(Out, Act::LoseEvidence, "Lose the evidence against you"); }
		if (Who.OnShift) { Post(Out, Act::EndShift, "Clock out"); return; }
		Post(Out, Act::StartShift, "Start your shift");
		Post(Out, Act::Quit, "Quit this job");
	}
	for (int Index = 0; Index < static_cast<int>(Workplaces().size()); ++Index)
	{
		const Workplace& Work = Workplaces()[static_cast<size_t>(Index)];
		if (Index == Who.Employer || !SamePlace(Work, Workplaces()[static_cast<size_t>(Here.Work)])) { continue; }
		Post(Out, Act::Apply, std::string("Apply to be a") + (std::string("aeiou").find(Work.Title[0]) != std::string::npos ? "n " : " ") + Work.Title + " (" + Wages(Work.Pay) + " an hour" + (HasDegree(Who, Work.Needs) ? "" : std::string(", needs ") + FactsOf(Work.Needs).Name) + ")", Index);
	}
}

std::string Sim::DoWork(Player& Who, const Nearby& Here, Act What, int Extra)
{
	const Workplace& Work = Workplaces()[static_cast<size_t>(What == Act::Apply ? Extra : Who.Employer)];
	const Npc* Boss = nullptr;
	for (const Npc& Person : People) { if (Work.Boss && Person.Name == Work.Boss) { Boss = &Person; } }
	const bool bBossHatesYou = Boss && Boss->Alive && OpinionOf(Boss->Id, Who.Id).Trust <= -10.f;
	const int HourOfDay = Clock % 24;
	switch (What)
	{
	case Act::Apply:
		if (bBossHatesYou) { return Boss->Name + " remembers what you did. No."; }
		if (!HasDegree(Who, Work.Needs)) { return std::string("You need to finish ") + FactsOf(Work.Needs).Name + " first. They teach it at the technical college."; }
		if (Work.NoFelons && Who.Felonies > 0) { return "They ran a background check. No felony records."; }
		if (Who.Traits[static_cast<int>(Base::Smarts)] < Work.Smarts) { return "You aren't smart enough for this one. It takes " + std::to_string(Work.Smarts) + "."; }
		if (SkillLevel(Who.Id, Skill::Work) + (Has(Who.Id, Perk::GoodReferences) ? 1 : 0) + (Work.Needs != Course::None ? 1 : 0) < Work.Skill) { return "They want more experience: work level " + std::to_string(Work.Skill) + "."; }
		LeaveJob(Who);
		Who.Employer = Extra;
		Who.LastWorked = Clock - RestHours; // so you can start right away
		Who.Standing = Who.Outfit ? 55 : 50; // first impressions
		return std::string("You're hired as a") + (std::string("aeiou").find(Work.Title[0]) != std::string::npos ? "n " : " ") + Work.Title + ". Miss three days and you're out.";
	case Act::StartShift:
		if (bBossHatesYou) { LeaveJob(Who); Felt(Who, Moment::Fired); return Boss->Name + " fires you. You know why."; }
		if (HourOfDay < Work.Opens || HourOfDay >= Work.Closes) { return "Work runs from " + std::to_string(Work.Opens) + ":00 to " + std::to_string(Work.Closes) + ":00."; }
		if (Who.Grime >= 85) { return "They send you home. You can't work smelling like that."; }
		if (Clock - Who.LastWorked < RestHours) { return "You already worked today. Come back in " + std::to_string(RestHours - (Clock - Who.LastWorked)) + " hours."; }
		Who.OnShift = 1;
		return "You're on the clock. Stay close until you're done.";
	case Act::Quit: LeaveJob(Who); return "You quit.";
	case Act::WorkTask:
		Who.LastTask = Clock;
		BeginGame(Who, Work.Steps[Who.Step], Here);
		return std::string();
	case Act::LoseEvidence:
		if (Roll() < 0.3f - 0.02f * static_cast<float>(SkillLevel(Who.Id, Skill::Streetwise)))
		{
			LeaveJob(Who);
			Felt(Who, Moment::Fired);
			for (Npc& Officer : People) { if (Officer.Alive && Officer.Job == Role::Cop) { Shift(Officer, Who.Id, -30.f, 0.f, -20.f); } }
			return "Somebody checks the log. You're off the force, and they still have the evidence.";
		}
		for (Npc& Officer : People) { if (Officer.Alive && Officer.Job == Role::Cop) { for (Memory& Known : Officer.Memories) { if (IsHotLead(Known, Who.Id)) { Known.Certainty = 0.5f; } } } }
		Strain(Who, 15);
		return "One envelope goes in the wrong box. The case against you is gone.";
	default: EndShift(Who.Id); return "You clock out.";
	}
}

void Sim::LeaveJob(Player& Who)
{
	Who.Employer = -1;
	Who.OnShift = Who.Rank = Who.Step = Who.StepSum = Who.WeekBatches = Who.JobBatches = 0;
	Who.Standing = 50;
}

void Sim::EndShift(PersonId PlayerId) { if (Player* Human = FindPlayer(PlayerId)) { Human->OnShift = 0; } }

// One step done. Three make a whole job, and whole jobs are what the boss counts.
std::string Sim::Worked(Player& Who, float Quality)
{
	if (Who.Employer < 0) { return std::string(); }
	const Workplace& Work = Workplaces()[static_cast<size_t>(Who.Employer)];
	const int Bonus = static_cast<int>(static_cast<float>(Wage(Who.Id)) * Quality * 0.5f + 0.5f);
	Earn(Who, Bonus, true);
	Practise(Who.Id, Skill::Work, 2 + static_cast<int>(6.f * Quality));
	Who.Bored = std::max(0, Who.Bored - static_cast<int>(6.f * Quality));
	Who.Standing = std::max(0, std::min(100, Who.Standing + static_cast<int>(6.f * Quality) - 3));
	++Who.Feats[static_cast<int>(Feat::Tasks)];
	Did(Who, WantKind::DoTasks);
	Felt(Who, Quality >= 0.75f ? Moment::GoodWork : Moment::SloppyWork);
	Who.StepSum += static_cast<int>(100.f * Quality);
	std::string Text = (Quality >= 0.9f ? "Great work. " : Quality >= 0.5f ? "Good enough. " : "Sloppy. ") + (Bonus > 0 ? "You earn " + Wages(Bonus) + " extra." : std::string("Nothing extra for that."));
	if (++Who.Step < StepsPerBatch) { return Text + " Next: " + FactsOf(Work.Steps[Who.Step]).Title + "."; }

	const int Average = Who.StepSum / StepsPerBatch;
	Who.Step = Who.StepSum = 0;
	if (Average < 40) { return Text + " The whole job has to be done over."; }
	const int Whole = Wage(Who.Id) * Average / 100;
	Earn(Who, Whole, true);
	++Who.WeekBatches;
	++Who.JobBatches;
	++Who.Feats[static_cast<int>(Feat::Batches)];
	Did(Who, WantKind::FinishBatch);
	Supply[Who.Employer] = std::min(100, SupplyOf(Who.Employer) + 2 + Average / 20);
	return Text + " That makes " + Work.Makes + ", and another " + Wages(Whole) + ".";
}

void Sim::UpdateWork(Player& Who)
{
	if (Who.Employer < 0) { return; }
	const Workplace& Work = Workplaces()[static_cast<size_t>(Who.Employer)];
	if (Work.NoFelons && Who.Felonies > 0)
	{
		Tell(Who.Id, std::string("They ran the records again at ") + Work.Name + ". With a felony you can't work there.");
		LeaveJob(Who);
		Felt(Who, Moment::Fired);
		return;
	}
	if (Who.OnShift)
	{
		Earn(Who, Wage(Who.Id), true); // paid into the bank, so nobody can take it off you
		Who.LastWorked = Clock;
		Practise(Who.Id, Skill::Work, 10);
		if (Who.OnShift++ >= ShiftHours || Clock % 24 == Work.Closes % 24)
		{
			Who.OnShift = 0;
			static const char* const Ranks[] = {"", "senior ", "lead ", "chief "};
			if (Who.Standing >= 80 && Who.Rank < MaxRank && Who.JobBatches >= BatchesToRise * (Who.Rank + 1))
			{
				++Who.Rank;
				Who.JobBatches = 0;
				Who.Standing = 65;
				Felt(Who, Moment::Promoted);
				Tell(Who.Id, std::string("You're promoted to ") + Ranks[Who.Rank] + Work.Title + ". The pay is " + Wages(Wage(Who.Id)) + " an hour now.");
			}
			else { Tell(Who.Id, "Your shift is over."); }
			if (Who.Standing < 10)
			{
				Tell(Who.Id, "The boss has seen enough sloppy work. You're fired.");
				LeaveJob(Who);
				Felt(Who, Moment::Fired);
				return;
			}
		}
	}
	else if (Clock - Who.LastWorked > 72)
	{
		Tell(Who.Id, std::string("You lost your job at ") + Work.Name + ". You stopped showing up.");
		LeaveJob(Who);
		Felt(Who, Moment::Fired);
		return;
	}
	if (Clock % (7 * 24) == 8)
	{
		if (Who.WeekBatches >= WeekTarget)
		{
			const int Extra = 4 * Wage(Who.Id);
			Earn(Who, Extra, true);
			Felt(Who, Moment::WeekDone);
			Tell(Who.Id, "You finished " + std::to_string(Who.WeekBatches) + " whole jobs this week. The boss adds " + Wages(Extra) + " to your check.");
		}
		Who.WeekBatches = 0;
	}
}
}
