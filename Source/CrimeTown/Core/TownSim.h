// The town's brain: who knows what, how they feel about it, and how news travels.
#pragma once
#include "TownTypes.h"

namespace Town
{
struct WorldEvent
{
	enum class Kind { Crackdown, Revenge, JobOffer };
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
	void PickUpLoot(PersonId PlayerId, int Value);
	int Extract(PersonId PlayerId);              // carried -> stashed, returns the amount
	int LoseCarried(PersonId PlayerId);          // death
	int Arrest(PersonId PlayerId, int JailHours); // arrest

	std::string Save() const;
	bool Load(const std::string& Text);

private:
	void Learn(Npc& Who, const Memory& What);
	void Feel(Npc& Who, const Memory& What);
	float Roll(); // 0..1, same sequence for the same seed

	std::vector<Npc> People;
	std::vector<Player> Humans;
	std::vector<TruthEvent> Log;
	int NextId = 1;
	int Clock = 8;
	int LastDirectedEvent = 0;
	int LastDirectedHour = 0;
	unsigned long long RandomState = 1;
};
}
