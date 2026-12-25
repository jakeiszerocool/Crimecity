// Plain C++ on purpose: no Unreal includes, so this compiles and tests anywhere.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace Town
{
using PersonId = int;
constexpr PersonId Nobody = -1; // "someone", used when a rumor has lost the name

enum class Place { Home, Motel, City, SalesCenter, Count };
enum class Deed { Kindness, Insult, Threat, Robbery, Hurt, Kill, Count };
enum class Source { DoneToMe, Saw, Heard };
enum class Role { Civilian, Clerk, Cop, Gangster, Count };
enum class Need { Money, Safety, Food, Company, Count };
enum class Reaction { Normal, Friendly, Refuse, Flee, Fight, Arrest, Count };
enum class Skill { Muscle, Sneaking, Charm, Count };
enum class GigKind { Rob, Scare, Deliver, Count };
enum class GigState { Offered, Taken, Done, Count };

const char* ToText(Place Value);
const char* ToText(Deed Value);
const char* ToText(Role Value);
const char* ToText(Need Value);
const char* ToText(Reaction Value);
const char* ToText(Skill Value);

// All traits run 0..1.
struct Traits
{
	float Bravery = 0.5f;
	float Temper = 0.5f;
	float Loyalty = 0.5f;
	float Honesty = 0.5f;
};

// All opinions run -100..100. Zero means "no feeling either way".
struct Opinion
{
	float Trust = 0.f;
	float Fear = 0.f;
	float Respect = 0.f;
};

struct Memory
{
	int EventId = 0;
	Deed What = Deed::Kindness;
	PersonId Actor = Nobody;
	PersonId Target = Nobody;
	Place Where = Place::City;
	int Hour = 0;
	Source How = Source::Saw;
	PersonId ToldBy = Nobody;
	float Certainty = 1.f; // drops every time a story is retold
};

// Work someone wants done. Finished, failed and refused jobs are removed.
struct Gig
{
	int Id = 0;
	GigKind Kind = GigKind::Rob;
	GigState State = GigState::Offered;
	PersonId Giver = Nobody;
	PersonId Target = Nobody; // who to scare or deliver to
	PersonId Taker = Nobody;  // the player it was offered to
	int Pay = 0;
	int Due = 0;              // hour the offer or the job runs out
	std::string Text;         // what the giver says
};

struct Npc
{
	PersonId Id = Nobody;
	std::string Name;
	Role Job = Role::Civilian;
	Place Where = Place::City;
	bool Alive = true;
	Traits Personality;
	std::string Likes;
	std::string Dislikes;
	std::string Goal;
	float GoalProgress = 0.f;              // 0..1
	float Needs[static_cast<int>(Need::Count)] = {0.3f, 0.1f, 0.3f, 0.3f}; // 0 fine, 1 desperate
	std::map<PersonId, Opinion> Opinions;
	std::map<PersonId, std::string> Ties;  // person -> "brother", "friend"...
	std::vector<Memory> Memories;

	// Who they are underneath
	std::string Backstory;                 // told to people they trust a little
	std::string Secret;                    // told only to people they trust a lot
	int SecretWorth = 0;                   // what they would pay to keep it quiet
	std::string Voice;                     // how they talk
	std::map<Reaction, std::string> Lines; // their own words when the online AI is off

	// What they do when their goal comes true
	std::string GoalNews;
	std::string NextGoal;
	Role NextJob = Role::Civilian;
	bool GoalDone = false;

	std::vector<Gig> Work;                 // personal jobs, handed out in order
	PersonId CrewOf = Nobody;              // the player they work for
};

struct Player
{
	PersonId Id = Nobody;
	std::string Name;
	int Carried = 0; // lost on death or arrest
	int Stashed = 0; // safe unless raided
	int JailHours = 0;
	int Practice[static_cast<int>(Skill::Count)] = {0, 0, 0};
	std::map<PersonId, bool> Secrets; // whose secret they know -> already used against them
};

// The game master's full record. NPCs must never be given this.
struct TruthEvent
{
	int Id = 0;
	Deed What = Deed::Kindness;
	PersonId Actor = Nobody;
	PersonId Target = Nobody;
	Place Where = Place::City;
	int Hour = 0;
	int Witnesses = 0;
};
}
