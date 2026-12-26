// The town's brain: who knows what, how they feel about it, and how news travels.
#pragma once
#include "TownTypes.h"

namespace Town
{
struct WorldEvent
{
	enum class Kind { Crackdown, Revenge, JobOffer, GoalReached, KillerScare };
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
	int Commit(Deed What, PersonId Actor, PersonId Target, Place Where, const std::vector<PersonId>& Witnesses, bool bPetty = false); // petty theft doesn't count as pulling off a job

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
	int Arrest(PersonId PlayerId);               // starts a court case, returns the amount seized

	// Growing: skills improve by using them.
	int SkillLevel(PersonId PlayerId, Skill What) const; // 0..MaxLevel
	int BaseOf(PersonId PlayerId, Base What) const;      // 1..6
	bool Has(PersonId PlayerId, Perk What) const;
	std::string LearnPerk(PersonId PlayerId, Perk What); // nothing if it isn't open to them
	int PunchDamage(PersonId PlayerId) const;
	int MaxHealth(PersonId PlayerId) const;
	float SpeedFactor(PersonId PlayerId) const;
	float SprintSeconds(PersonId PlayerId) const;
	void Ran(PersonId PlayerId, int Meters);
	void HadTalk(PersonId PlayerId, PersonId NpcId);     // an ordinary chat that went fine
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

	// What this player can do here, and doing it. Anything not on offer is refused.
	std::vector<Choice> Choices(PersonId PlayerId, const Nearby& Here) const;
	std::string Do(PersonId PlayerId, const Nearby& Here, Act What, int Extra);

	// The law
	bool InCustody(PersonId PlayerId) const;
	bool CanSkipTime(PersonId PlayerId) const;                    // asleep, or locked up with nothing to decide
	float CaseStrength(PersonId PlayerId, const Charge& Of) const; // 0..1, from people who saw it and will testify

	// Needs and home
	bool IsAsleep(PersonId PlayerId) const;
	int TakeHarm(PersonId PlayerId); // injuries since the last call

	// The street side
	std::string AskAround(PersonId PlayerId, PersonId NpcId, const std::string& Line); // what they let slip, or nothing
	static HouseFacts LookUpHouse(int House);
	std::vector<PersonId> MeetHousehold(int House); // the people who live there, made up the first time they matter
	bool IsHome(PersonId NpcId) const;
	bool IsSleeping(PersonId NpcId) const;
	static int HomeInside(int Lives) { return -10 - Lives; } // the inside of your own place, next to house numbers
	static std::vector<HouseItem> ItemsIn(int House);         // fixed for each house
	bool IsTaken(int House, int Item) const;
	bool Spotted(PersonId PlayerId, PersonId NpcId);          // a resident saw the player in their house. True the first time
	void WakeUp(PersonId NpcId);
	void StepOutside(PersonId PlayerId);

	// Loot. See TownLoot.cpp.
	static Haul HaulOf(StashKind What, int Id, int Day);
	bool IsSearched(StashKind What, int Id) const;
	int BagRoom(PersonId PlayerId) const;
	std::string BagText(PersonId PlayerId) const;

	// Mini-games. See TownGames.cpp.
	const MiniGame* GameOf(PersonId PlayerId) const; // null when none is going on
	std::string PlayMove(PersonId PlayerId, const Nearby& Here, const GameMove& Move); // what came of it, once it's over

	// Work and family
	int Wage(PersonId PlayerId) const;
	void EndShift(PersonId PlayerId);

	// For the screen
	std::vector<JournalEntry> Journal(PersonId PlayerId) const; // everything going on in the player's life, most pressing first
	PersonCard CardOf(PersonId PlayerId, PersonId NpcId) const;
	std::string PlaceName(PersonId PlayerId, const Nearby& Here) const;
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

	int Thrift(const Player& Who, int Cost) const;
	void SetupChoices(const Player& Who, std::vector<Choice>& Out) const; // TownLife.cpp
	std::string DoSetup(Player& Who, Act What, int Extra);
	void WorkChoices(const Player& Who, int Where, std::vector<Choice>& Out) const;
	std::string DoWork(Player& Who, int Where, Act What);
	void RomanceChoices(const Player& Who, const Npc& With, std::vector<Choice>& Out) const;
	std::string DoRomance(Player& Who, Npc& With, Act What);
	std::string DoFamily(Player& Who, Act What);
	void EndRomance(Player& Who, Npc& With, bool bAngry);
	void UpdateWork(Player& Who);
	void UpdateFamily(Player& Who);

	void NeedChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const; // TownLife.cpp
	std::string DoNeed(Player& Who, const Nearby& Here, Act What);
	void UpdateNeeds(Player& Who);
	void StreetChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const; // TownStreet.cpp
	std::string DoStreet(PersonId PlayerId, const Nearby& Here, Act What, int Extra);
	void InsideHouseChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const; // TownHouse.cpp
	std::string DoHouse(Player& Who, const Nearby& Here, Act What);
	std::string BreakIn(Player& Who, const Nearby& Here, bool bByForce);
	std::string TakeItem(Player& Who, int Item, bool bOpened = false);
	std::string JamDoor(Player& Who, const Nearby& Here);
	std::string LockSafe(Player& Who);
	void Report(PersonId NpcId, int EventId);
	void UpdateHouse(Player& Who);
	void UpdateReports();
	std::string Grab(Player& Who, PersonId Victim, const Nearby& Here);
	void SetFree(Npc& Victim);
	void UpdateHostages();
	void ChargeForGoods(Player& Who);

	void BeginGame(Player& Who, GameKind Kind, const Nearby& Here, int Rounds); // TownGames.cpp
	std::string EndGame(Player& Who, const Nearby& Here, bool bWon, float Quality);
	std::string SkillDecides(Player& Who, const Nearby& Here);
	void StartTask(Player& Who, const Nearby& Here);
	void MarkSearched(StashKind What, int Id); // TownLoot.cpp
	void UpdateLoot();
	bool PutInBag(Player& Who, int Thing, int Value);
	std::string Receive(Player& Who, const Haul& Found);
	std::string OpenStash(Player& Who, const Nearby& Here, bool bWon);
	std::string LiftPocket(Player& Who, const Nearby& Here, bool bWon);
	float BuyerRate(PersonId PlayerId, PersonId NpcId) const; // 0 if they won't buy
	void LootChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	std::string DoLoot(Player& Who, const Nearby& Here, Act What, int Extra);
	void SpendPicks(Player& Who);

	Place LockupOf(const Player& Who) const; // TownInside.cpp
	bool CanMeet(const Player& Who, const Npc& Person) const; // both locked up in the same place, or both free
	void MeetInmates(const Player& Who);
	void InsideChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	std::string DoInside(Player& Who, const Nearby& Here, Act What);
	void UpdateInside(Player& Who);
	void Investigate();

	void CourtChoices(const Player& Who, bool bAtCourt, std::vector<Choice>& Out) const; // TownLaw.cpp
	std::string DoCourt(Player& Who, Act What);
	void UpdateCourt(Player& Who);
	Crime Classify(const TruthEvent& Fact) const;
	void FileCharges(Player& Who);
	void HoldHearing(Player& Who);
	void HoldTrial(Player& Who);
	void Sentence(Player& Who, const std::vector<Charge>& Guilty, bool bPlea);
	void CloseCase(Player& Who, bool bConvicted);
	void MissCourt(Player& Who);
	std::string LawText(const Player& Who) const;
	float Roll(); // 0..1, same sequence for the same seed

	std::vector<Npc> People;
	std::vector<Player> Humans;
	std::vector<TruthEvent> Log;
	std::vector<Gig> OpenGigs;
	std::map<int, int> Burgled;  // house -> hour
	std::map<std::pair<int, int>, int> Searched; // StashKind and number -> hour
	std::map<int, int> Emptied;  // house -> one bit for each item taken
	std::map<PersonId, std::vector<std::string>> Messages; // shown once, not saved
	int NextId = 1;
	int NextGigId = 1;
	int Clock = 8;
	int LastDirectedEvent = 0;
	int LastDirectedHour = 0;
	int LastScare = 0; // killings already in the news
	unsigned long long RandomState = 1;
};
}
