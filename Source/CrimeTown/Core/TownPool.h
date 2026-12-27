// The pool townspeople are rolled from: traits, interests, peeves, jobs, goals, pasts, secrets, names and builds.
// The same seed always rolls the same person. TownWishes.cpp has what they do with it from day to day.
#pragma once
#include "TownTypes.h"
#include <utility>

namespace Town
{
struct QuirkFacts
{
	const char* Name;    // "Hothead"
	const char* Text;    // "loses their temper over nothing"
	int Side;            // two quirks from the same side never go together
	int Common;          // how often it turns up, 10 is ordinary
	Traits Push;         // added to bravery, temper, loyalty and honesty
	std::vector<std::pair<Bent, float>> Bends;
	const char* Hello;   // to somebody they don't know
	const char* Feeling; // when you ask how they are
};
const QuirkFacts& FactsOf(Quirk What);
bool Clash(Quirk A, Quirk B); // never in the same person

enum class Field { Outdoors, Sports, Making, Music, Home, Games, Motors, Animals, Reading, Town, Kitchen, Screen, Count };
struct InterestFacts
{
	const char* Name;  // fits after "likes" and "I'm into"
	Field Kind;
	const char* Line;  // what they say about it
	const char* Pal;   // what they call a friend they share it with
	const char* Wants; // a name from Things() they would love to have, or null
	int Muscle;        // what it does to a body
};
const std::vector<InterestFacts>& Interests();

struct TradeFacts
{
	const char* Title;     // "line cook at the diner"
	const char* Line;      // what they say about it
	int Leaves, Returns;   // the hours they're out. Leaving later than they return is a night shift
	int Poorest, Richest;  // the houses it pays for, 1..5
	int Youngest, Oldest;
	int Common;
	int Muscle;
};
const std::vector<TradeFacts>& Trades();

// What a goal does to somebody's life when it comes true.
enum class GoalEnd { Nothing, Leaves, GetsClean, JoinsPolice, Marries, Richer, OpensShop, Slims, Retires };
enum class GoalFor { Anybody, Couples, Singles, Users, Workers };
struct AimFacts
{
	const char* Text;     // "pay off the house", fits after "I want to"
	const char* News;     // after their name: " finally paid off the house."
	int Size;             // 1 small, 4 takes a season or more
	GoalFor For;
	int Poorest, Richest;
	int Youngest, Oldest;
	int Common;
	GoalEnd End;
	int Fits;             // a Quirk that makes it three times as likely, or -1
};
const std::vector<AimFacts>& Aims();

struct ChoreFacts
{
	const char* Doing; // "fix a leaking pipe"
	Task What;
	int Pay;
};
const std::vector<ChoreFacts>& Chores();

// What is already settled about somebody before the dice are thrown.
struct Mold
{
	unsigned Seed = 0;
	int House = -1;
	int Wealth = 2;        // 1..5
	int Woman = -1;        // 1, 0, or -1 to leave it to chance
	int Youngest = 21;     // everybody is an adult
	int Oldest = 78;
	Role Job = Role::Civilian;
	bool bCouple = false;  // lives with a partner
	std::string First;     // names, or empty to leave them to chance
	std::string Family;
};
Npc RollPerson(const Mold& From);
std::string RollFirstName(unsigned Seed, bool bWoman);
std::string RollFamilyName(unsigned Seed);
int RollAim(const Npc& Person, unsigned Seed, int Wealth, bool bCouple, int Except); // a goal that suits them, or -1

bool HasQuirk(const Npc& Person, Quirk What);
float LeanOf(const Npc& Person, Bent What);    // 1 for ordinary people
std::string BuildText(const Npc& Person);      // "Tall and heavyset"
std::string LooksText(const Npc& Person);      // "Tall and heavyset, with curly gray hair and reading glasses on a cord"
std::string InterestText(const Npc& Person);   // "ice fishing and old trucks"
std::string WishText(const Npc& Person);       // "a fishing rod", or nothing
std::string TradeText(const Npc& Person);      // "Line cook at the diner"
int InterestCalled(const char* Name);           // its place in the list, or -1
int MarkCalled(const char* Text);               // the same for something you'd know them by
int TradeCalled(const char* Title);            // its place in the list, or -1
bool IsAround(const Npc& Person);              // alive, and still living in town
bool HasTitle(const std::string& Name);        // "Officer Ruiz" goes by both words
bool IsLaw(const Npc& Person);                 // the police, and the federal troops while they're here
float PaceOf(const Npc& Person);               // how fast they get around, 1 for most people
}
