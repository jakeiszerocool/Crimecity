// How a townsperson understands what you say and decides what to answer, from their own memories, feelings and life.
// Works with no AI at all. When there is one, it puts the answer into its own words.
#pragma once
#include "TownSim.h"

namespace Town
{
// What the NPC says to one line of dialogue, and how that line came across.
struct TalkResult
{
	std::string Say;
	std::string PlayerTone = "neutral"; // kind, neutral, insult, threat
	bool bSure = true;                  // false when they had no real answer, so an AI is free to improvise
};

enum class Topic
{
	Unknown, Hello, Bye, Yes, No, Thanks, Sorry, Praise, Flirt, Insult, Threat,
	Feeling, Who, Work, Goal, Past, Tastes, Family, News, Whodunit, Person, WhereIs, Claim,
	AboutMe, WhyCold, TheirName, MyName, SelfFact, FindWork, Money, Food, Bed, Time, Drugs, Secret, Police, Joke, Advice, Trust,
	Danger, Accused, CrimeTalk, Town, Weather, Age, Why, WhoSaid, WhenWasIt, AreYouSure, More, Needs, Now, Politics, Blame, Count
};

// Where one conversation stands. Forgotten when it ends; what matters longer goes into Player::Met.
struct TalkState
{
	Topic Last = Topic::Unknown;
	PersonId LastPerson = Nobody;
	int LastEvent = 0;               // the event they last spoke of
	int EventTurn = -1;              // the turn they spoke of it
	int Turns = 0;
	std::string Asked;               // the NPC asked the player this: "name", "plans", "fun"
	std::set<int> ToldEvents;        // so "anything else?" moves on
	std::set<std::string> Said;      // lines already used
	std::set<std::string> Heard;     // what the player has said, in plain letters
};

// The NPC's first words when a conversation starts.
std::string OpenTalk(Sim& World, PersonId NpcId, PersonId SpeakerId, TalkState& State);

// Hears one line, remembers what is worth remembering, and answers.
TalkResult HearLine(Sim& World, PersonId NpcId, PersonId SpeakerId, TalkState& State, const std::string& Line);

// Lines the player could say next, best first. Built only from what the player has been told or could guess.
std::vector<std::string> SuggestLines(const Sim& World, PersonId NpcId, PersonId SpeakerId, const TalkState& State);

// How they feel about the player, in a few words.
std::string MoodText(const Sim& World, PersonId NpcId, PersonId SpeakerId);

// What this NPC calls someone. Players have no name until they give one.
std::string CallName(const Sim& World, PersonId NpcId, PersonId Who);

// Their own written lines, for the people downtown who have some. Empty if there is none.
std::string OwnWords(const std::string& Name, Topic About, const std::string& Person = std::string());
}
