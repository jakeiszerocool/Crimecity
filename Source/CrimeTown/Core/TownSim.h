// The town's brain: who knows what, how they feel about it, and how news travels.
#pragma once
#include "TownTypes.h"

namespace Town
{
struct WorldEvent
{
	enum class Kind { Crackdown, Revenge, JobOffer, GoalReached };
	Kind What = Kind::JobOffer;
	PersonId Who = Nobody;    // NPC who acts
	PersonId Against = Nobody;
	Place Where = Place::City;
	std::string Text;
};

class Sim
{
public:
	explicit Sim(unsigned Seed = 1);

	PersonId AddNpc(const Npc& Template);
	PersonId AddPlayer(const std::string& Name);
	void SetTie(PersonId A, PersonId B, const std::string& AIsBs, const std::string& BIsAs);

	Npc* FindNpc(PersonId Id);
	const Npc* FindNpc(PersonId Id) const;
	Player* FindPlayer(PersonId Id);
	const Player* FindPlayer(PersonId Id) const;
	std::string NameOf(PersonId Id) const;
	const std::vector<Npc>& Npcs() const { return People; }
	const std::vector<Player>& Players() const { return Humans; }
	const std::vector<TruthEvent>& Truth() const { return Log; }
	int Hour() const { return Clock; }

	// Something happened. Only the target and the listed witnesses learn of it. Returns the event id.
	int Commit(Deed What, PersonId Actor, PersonId Target, Place Where, const std::vector<PersonId>& Witnesses);

	// One NPC tells another something they do not know yet. False if there was nothing to tell.
	bool Gossip(PersonId Teller, PersonId Listener);

	Opinion OpinionOf(PersonId NpcId, PersonId About) const;
	Reaction ReactTo(PersonId NpcId, PersonId About) const;

	// Moves time on by one hour: needs, goals, trips between maps, gossip.
	void AdvanceHour();
	bool Travel(PersonId NpcId, Place To);

	// Rule-based game master. Sees the whole log, returns at most one event.
	bool Direct(WorldEvent& Out);

	// Money
	int PickUpLoot(PersonId PlayerId, int Value); // crew in the city help carry more; returns the amount
	int Extract(PersonId PlayerId);              // carried -> stashed, returns the amount
	int LoseCarried(PersonId PlayerId);          // death
	int Arrest(PersonId PlayerId, int JailHours); // arrest

	// Growing: skills improve by using them.
	int SkillLevel(PersonId PlayerId, Skill What) const; // 0..5
	int PunchDamage(PersonId PlayerId) const;
	float SightFactor(PersonId PlayerId) const;          // how far away people notice this player, 1 is normal
	int WantedLevel(PersonId PlayerId) const;            // 0..3, only from what living cops know
	std::string Reputation(PersonId PlayerId) const;

	// Dealings. Each returns the line to show the player. The caller checks distance.
	std::string DoBusiness(PersonId PlayerId, PersonId NpcId); // hand over, collect pay, accept, or ask for work
	std::string GetToKnow(PersonId PlayerId, PersonId NpcId);
	std::string Pressure(PersonId PlayerId, PersonId NpcId);   // bribe a cop who is after you, or use a secret
	std::string Recruit(PersonId PlayerId, PersonId NpcId);    // hire, or let go
	const std::vector<Gig>& Gigs() const { return OpenGigs; }
	int CrewSize(PersonId PlayerId) const;
	int CrewLimit(PersonId PlayerId) const;

	std::string StatusText(PersonId PlayerId) const;           // a few lines for the screen
	std::vector<std::string> TakeMessages(PersonId PlayerId);  // news for this player since the last call

	std::string Save() const;
	bool Load(const std::string& Text);

private:
	void Learn(Npc& Who, const Memory& What);
	void Feel(Npc& Who, const Memory& What);
	bool IsHotLead(const Memory& Known, PersonId About) const;
	bool WillDeal(PersonId NpcId, PersonId PlayerId) const;
	void Shift(Npc& Who, PersonId About, float Trust, float Fear, float Respect);
	void Practise(PersonId PlayerId, Skill What, int Amount);
	void Tell(PersonId PlayerId, const std::string& Text);
	bool Pay(Player& Who, int Amount); // pocket first, then the stash
	void CheckGigs(Deed What, PersonId Actor, PersonId Target);
	bool MakeOffer(PersonId PlayerId, Npc& Giver);
	void UpdateGigs();
	void UpdateCrew();
	float Roll(); // 0..1, same sequence for the same seed

	std::vector<Npc> People;
	std::vector<Player> Humans;
	std::vector<TruthEvent> Log;
	std::vector<Gig> OpenGigs;
	std::map<PersonId, std::vector<std::string>> Messages; // shown once, not saved
	int NextId = 1;
	int NextGigId = 1;
	int Clock = 8;
	int LastDirectedEvent = 0;
	int LastDirectedHour = 0;
	unsigned long long RandomState = 1;
};
}
