// Where everybody in town is, hour by hour, and how they walk there. The day is worked out from the clock, a person's job and their
// habits, so none of it needs saving. Nothing here knows about Unreal.
#pragma once
#include "TownTypes.h"

namespace Town
{
// A place people go. The ones marked Far are a long way from 5th Avenue.
enum class SiteKind { Street, Eat, Shop, Drink, Fun, Quiet, Errand, Work };
struct SiteFacts
{
	const char* Name;  // "the diner"
	SiteKind Kind;
	int Opens, Closes; // for guests. Closes can be past midnight, such as 26
	unsigned Days;     // one bit for each day, Monday first
	bool Far;
	bool Inside;       // nothing to see in there, so nobody who is in has a body
};
const SiteFacts& FactsOf(Site What);

// A job somebody in town has. Townspeople's jobs are apart from Workplaces(), which are the ones a player can get.
struct Duty
{
	const char* Title;    // "waitress"
	Site At;
	int Starts, Ends;     // Ends can be past midnight
	unsigned Days;
	int Room;             // how many of the people who live in the houses can have it. 0 for the ones written by hand
	bool Must;            // the place can't open without it, so it is filled first
};
const std::vector<Duty>& Duties(); // saved by number, so add new ones at the end
constexpr int NoDuty = -1;        // hasn't been given one
constexpr int Jobless = -2;       // retired or out of work

int DayOfWeek(int Hour);          // 0 is Monday, the day the game starts
const char* DayName(int Hour);
std::string HourWord(int HourOfDay); // "7 in the morning"

// Walking around downtown
struct GroundPoint { float X = 0.f, Y = 0.f; };
struct Stand
{
	Site At;
	bool Staff;
	int Yaw;
	std::vector<GroundPoint> Way; // from the sidewalk. One point only when it is far from downtown
};
const std::vector<Stand>& Stands();
std::vector<int> HousesNearby();                              // the ones people can walk downtown from, closest first
bool IsWritten(const Npc& Person);                              // one of the people written by hand, not rolled from the pool
Site WorkplaceOf(int Trade);                                   // where somebody with this Trade from the pool goes to work. Site::Home when it isn't work
bool WalksDowntown(const Npc& Person);                         // spends the day around 5th Avenue, so has a body there wherever the players are
bool HasBody(const Plan& Of);                                  // could you see them, if you were there
std::vector<GroundPoint> WayTo(const Plan& Of, const Npc& Who); // from the sidewalk to where the plan takes them
GroundPoint BeatSpot(PersonId Who, int Leg);                   // the next stretch of sidewalk for people out walking

// Takes somebody along the sidewalks from wherever they are, and back out of a building the way they came in.
class Walker
{
public:
	void PutAt(const std::vector<GroundPoint>& InWay);                          // at the end of it, without walking
	void Go(GroundPoint At, const std::vector<GroundPoint>& InWay, int Lane); // Lane keeps people from walking in one line
	bool IsDone() const { return Next >= Trail.size(); }
	GroundPoint Target() const { return IsDone() ? Last : Trail[Next]; }
	void Reached();                                                              // the target
	const std::vector<GroundPoint>& Left() const { return Trail; }
	size_t At() const { return Next; }

private:
	std::vector<GroundPoint> Trail;
	size_t Next = 0;   // where they are heading
	size_t Street = 0; // the first point on the sidewalk
	size_t Door = 0;   // the first point of the way in
	GroundPoint Last;
};
}
