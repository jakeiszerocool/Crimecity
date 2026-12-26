// The technical college: tuition, classes, exams and what they qualify you for. The questions are in TownTasks.cpp.
#include "TownSim.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int HoursBetweenClasses = 6;
constexpr int LoanPayment = 25; // a day, once you're out
constexpr int OnLoan = 100;     // added to a course's number when you borrow for it

std::string Tuition(int Amount) { return "$" + std::to_string(Amount); }
}

const CourseFacts& FactsOf(Course What)
{
	// Shortened from what Wisconsin asks for. The sources are in docs/DESIGN.md.
	static const CourseFacts List[] = {
		{"nothing", 0, 0, 0, 0, false, ""},
		{"fire school", 1, 3, 400, 1, false, "firefighter"},
		{"the paramedic program", 2, 3, 600, 2, false, "paramedic"},
		{"the police academy", 2, 3, 550, 2, true, "police officer"},
		{"law school", 4, 4, 1200, 4, false, "attorney"},
		{"the farm course", 1, 3, 250, 1, false, "better harvests and healthier herds"},
		{"building trades", 1, 3, 350, 1, false, "better repairs"}};
	static_assert(sizeof(List) / sizeof(List[0]) == static_cast<size_t>(Course::Count), "one row for every course");
	return List[static_cast<int>(What)];
}

bool HasDegree(const Player& Who, Course What) { return What == Course::None || ((Who.Degrees >> static_cast<int>(What)) & 1) != 0; }

void Sim::SchoolChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	if (Who.Inside != -1 || Here.Spot < 0 || Here.Spot >= static_cast<int>(Spots().size()) || Spots()[static_cast<size_t>(Here.Spot)].What != Spot::Kind::College) { return; }
	const auto Offer = [&Out](Act What, int Extra, const std::string& Label) { Choice Next; Next.What = What; Next.Extra = Extra; Next.Label = Label; Out.push_back(Next); };
	if (Who.Studying)
	{
		const CourseFacts& Facts = FactsOf(static_cast<Course>(Who.Studying));
		if (Who.ClassesDone >= Facts.Classes) { Offer(Act::SitExam, 0, "Sit the exam for term " + std::to_string(Who.TermsDone + 1)); }
		else { Offer(Act::GoToClass, 0, "Go to class (" + std::to_string(Who.ClassesDone + 1) + " of " + std::to_string(Facts.Classes) + ")"); }
		Offer(Act::DropOut, 0, std::string("Drop out of ") + Facts.Name);
		return;
	}
	for (int Index = 1; Index < static_cast<int>(Course::Count); ++Index)
	{
		if (HasDegree(Who, static_cast<Course>(Index))) { continue; }
		const CourseFacts& Facts = FactsOf(static_cast<Course>(Index));
		const std::string Terms = std::to_string(Facts.Terms) + (Facts.Terms == 1 ? " term" : " terms");
		if (Who.Carried + Who.Stashed >= Facts.Tuition) { Offer(Act::Enroll, Index, std::string("Enroll in ") + Facts.Name + " (" + Tuition(Facts.Tuition) + " a term, " + Terms + "). For: " + Facts.LeadsTo); }
		else { Offer(Act::Enroll, OnLoan + Index, std::string("Enroll in ") + Facts.Name + " on a student loan (" + Tuition(Facts.Tuition) + " a term, " + Terms + "). For: " + Facts.LeadsTo); }
	}
}

std::string Sim::DoSchool(Player& Who, const Nearby& Here, Act What, int Extra)
{
	switch (What)
	{
	case Act::Enroll:
	{
		const CourseFacts& Facts = FactsOf(static_cast<Course>(Extra % OnLoan));
		if (Facts.NoFelons && Who.Felonies > 0) { return "They ran a background check. No felony records."; }
		if (Who.Traits[static_cast<int>(Base::Smarts)] < Facts.Smarts) { return "The entrance test is too hard for you. It takes smarts " + std::to_string(Facts.Smarts) + "."; }
		if (Extra >= OnLoan) { Who.Loan += Facts.Tuition; }
		else if (!Pay(Who, Facts.Tuition)) { return "You can't afford it."; }
		Who.Studying = Extra % OnLoan;
		Who.TermsDone = Who.ClassesDone = Who.Grades = 0;
		Who.LastClass = Clock - HoursBetweenClasses;
		return "You're a student. Classes run from 8:00 to 20:00.";
	}
	case Act::GoToClass:
		if (Clock % 24 < 8 || Clock % 24 >= 20) { return "The building is dark. Classes run from 8:00 to 20:00."; }
		if (Clock - Who.LastClass < HoursBetweenClasses) { return "Your next class isn't for a few hours."; }
		Who.LastClass = Clock;
		BeginGame(Who, Task::Lesson, Here, Who.Studying);
		return std::string();
	case Act::SitExam:
		if (Clock % 24 < 8 || Clock % 24 >= 20) { return "The building is dark. Exams run from 8:00 to 20:00."; }
		if (Clock - Who.LastClass < HoursBetweenClasses) { return "The exam isn't for a few hours. Get some rest."; }
		Who.LastClass = Clock;
		BeginGame(Who, Task::Exam, Here, Who.Studying);
		return std::string();
	default:
		Who.Studying = Who.TermsDone = Who.ClassesDone = Who.Grades = 0;
		return "You hand in your card. The tuition is gone.";
	}
}

std::string Sim::Taught(Player& Who, float Quality)
{
	if (Who.Studying == 0) { return std::string(); }
	Who.Grades += static_cast<int>(100.f * Quality);
	++Who.ClassesDone;
	++Who.Feats[static_cast<int>(Feat::ClassesDone)];
	Tire(Who, 5, 0);
	Did(Who, WantKind::Study);
	const CourseFacts& Facts = FactsOf(static_cast<Course>(Who.Studying));
	const std::string Next = Who.ClassesDone >= Facts.Classes ? " The exam is next." : "";
	return (Quality >= 0.75f ? "It's starting to make sense." : Quality >= 0.5f ? "You got most of that." : "You wrote it all down. You'll have to read it again.") + Next;
}

std::string Sim::Graded(Player& Who, float Quality)
{
	if (Who.Studying == 0) { return std::string(); }
	const CourseFacts& Facts = FactsOf(static_cast<Course>(Who.Studying));
	const float InClass = static_cast<float>(Who.Grades) / static_cast<float>(100 * std::max(1, Facts.Classes));
	const int Score = static_cast<int>(100.f * (0.75f * Quality + 0.25f * std::min(1.f, InClass)) + 0.5f);
	if (Score < 60)
	{
		--Who.ClassesDone; // one more class, then another try
		Who.Grades = Who.Grades * Who.ClassesDone / std::max(1, Facts.Classes);
		Felt(Who, Moment::Failed);
		Strain(Who, 10);
		return "You scored " + std::to_string(Score) + ". It takes 60. Go to one more class and try again.";
	}
	Felt(Who, Moment::Passed);
	Who.ClassesDone = Who.Grades = 0;
	if (++Who.TermsDone >= Facts.Terms)
	{
		Who.Degrees |= 1 << Who.Studying;
		Who.Studying = Who.TermsDone = 0;
		return "You scored " + std::to_string(Score) + ", and that's the last one. You've finished " + Facts.Name + ". It's good for: " + Facts.LeadsTo + ".";
	}
	const bool bPaid = Pay(Who, Facts.Tuition);
	if (!bPaid) { Who.Loan += Facts.Tuition; }
	return "You scored " + std::to_string(Score) + ". Term " + std::to_string(Who.TermsDone + 1) + " starts now, and the " + Tuition(Facts.Tuition) + (bPaid ? " is paid." : " goes on your student loan.");
}

void Sim::UpdateSchool(Player& Who)
{
	if (Who.Loan <= 0 || Who.Studying || Clock % 24 != 8 || InCustody(Who.Id)) { return; }
	const int Due = std::min(Who.Loan, LoanPayment);
	if (!Pay(Who, Due)) { Who.Loan += 2; Strain(Who, 6); if (Clock % 72 == 8) { Tell(Who.Id, "You can't cover your student loan payment. The interest keeps growing."); } return; }
	Who.Loan -= Due;
	if (Who.Loan == 0) { Tell(Who.Id, "Your student loan is paid off."); }
}
}
