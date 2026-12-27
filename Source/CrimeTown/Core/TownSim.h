// The town's brain: who knows what, how they feel about it, and how news travels.
#pragma once
#include "TownPool.h"
#include "TownRoutine.h"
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

	// Needs, mood and home. See TownMood.cpp and TownHome.cpp.
	bool IsAsleep(PersonId PlayerId) const;
	int MoodOf(PersonId PlayerId) const;            // 0..100
	MoodBand BandOf(PersonId PlayerId) const;       // good moods learn faster
	std::vector<MoodPart> MoodParts(PersonId PlayerId) const; // why
	std::vector<WantCard> WantsOf(PersonId PlayerId) const;
	int ComfortOf(PersonId PlayerId) const;         // 0..100, of the place you live
	int HomeNumber(PersonId PlayerId) const;        // the inside of where you live: a house number, or HomeInside()
	void NoteRoof(PersonId PlayerId, bool bUnder);  // the game world tells whether you're out in the weather

	// Injuries, for players and townspeople alike. See TownBody.h for the body and TownClinic.cpp for what people do about it.
	const Body* BodyOf(PersonId Id) const;
	HitReport Injure(PersonId Id, const Hit& What);
	HitReport Punch(PersonId PlayerId, PersonId NpcId, BodyPart Where, const std::vector<PersonId>& Witnesses); // and what the town makes of it
	HitReport Attacked(PersonId PlayerId, PersonId NpcId);  // a townsperson hits a player
	void Fell(PersonId PlayerId, float Meters);
	int HealthOf(PersonId Id) const;                        // 0..MaxHealth, or 0..100 for townspeople. 0 is out cold or dead
	float Grit(PersonId Id) const;                          // 1 is ordinary
	bool IsOut(PersonId Id) const;                          // knocked out
	bool TakeRescue(PersonId PlayerId);                     // true once after an ambulance ride
	std::vector<InjuryCard> InjuriesOf(PersonId Id) const;  // every part, hurt or not, in the order of BodyPart
	std::vector<BodyAlarm> AlarmsOf(PersonId PlayerId) const;
	std::string ConditionOf(PersonId PlayerId) const;       // blood, pain, medicine and what it all does to you
	int CareCost(const Body& Of, std::string* What = nullptr) const; // at the hospital, surgery apart

	// The town makes things. How well each workplace is doing, 0..100, moves prices and more.
	int SupplyOf(int Work) const;
	int PriceAt(int Work, int Cost) const;
	bool IsAtWork(PersonId PlayerId, const Nearby& Here) const; // several jobs can share a building

	// Land. See TownGround.cpp.
	static int LandNumber(float X, float Y); // one for every meter of town, from centimeters. Round ground to the nearest 200 first. -1 is out of bounds
	static void LandSpot(int Number, float& X, float& Y); // and back again
	int TreeState(int Number) const;         // 0 standing, 1 a stump, 2 a sapling
	int GroundAt(int Number) const;          // steps of 25 cm, -12 to 12
	const std::map<int, int>& Dug() const { return Ground; }
	const std::map<int, int>& Cut() const { return Trees; } // number -> hour it was cut, or minus the hour it was planted

	// Houses to buy, fix and build. See TownProperty.cpp.
	bool IsVacant(int House) const;
	bool IsForSale(int House) const;
	static bool IsRunDown(int House);
	static int ValueOf(int House);             // in good repair
	int WorthOf(const Estate& Of) const;       // as it stands
	const Estate* EstateOf(PersonId PlayerId, int House) const;
	const Estate* EstateOn(int Lot) const;     // whoever owns it
	int HouseOnLot(int Lot) const;             // its number once somebody is building or living there, or -1

	// The unrest. See TownUnrest.cpp.
	const Unrest& Uprising() const { return Trouble; }
	int StandOf(PersonId NpcId) const;                       // -100 for the government to 100 for the uprising. 25 and up will act on it
	int BackersOf(bool bTown) const;                         // how many townspeople feel strongly one way
	int WarTax() const;                                      // percent of every paycheck
	bool IsCurfew() const { return IsCurfewAt(Clock); }
	bool IsCurfewAt(int Hour) const;
	static int PostAt(const Nearby& Here);                   // which of the four posts this is, or -1
	static int PostWork(int Post);                           // and the workplace it guards
	int PostState(int Post) const;                           // how high the barricade is, HeldPost for the troops, or -1 when nothing stands there
	int GuardPost(PersonId NpcId) const;                     // the post a soldier stands at, or -1 for the police station
	void SkipToUnrest(UnrestStage To);                       // for the console and the pictures: jumps ahead in the story
	bool IsDetained(PersonId NpcId) const { return Detained.count(NpcId) > 0; }
	std::vector<std::string> PoliticsOf(PersonId NpcId) const; // what they'd say about the war, the government and the troops
	std::string UnrestFacts(PersonId NpcId) const;           // the same for an AI's prompt, from what everybody in town knows
	std::string UnrestText(PersonId PlayerId) const;         // for the journal

	bool RideTo(PersonId PlayerId, int Extra, float& X, float& Y, int& House) const; // where Act::Ride goes

	// The street side
	std::string AskAround(PersonId PlayerId, PersonId NpcId, const std::string& Line); // what they let slip, or nothing
	static HouseFacts LookUpHouse(int House);
	std::vector<PersonId> MeetHousehold(int House); // the people who live there, made up the first time they matter
	PersonId Arrive(Role Job);                       // somebody new, with nowhere to live yet
	int FillStreets(const std::vector<int>& Near, int Most); // meets the next household on this list, nearest first. Never more than Most people in town. Returns how many are new
	bool IsHome(PersonId NpcId) const;

	// Everybody's day. See TownRoutine.cpp.
	Plan PlanOf(PersonId NpcId) const;                    // what they are doing right now
	std::string PlanText(PersonId NpcId) const;           // "working at the diner"
	std::string JobText(PersonId NpcId) const;            // "waitress at the diner", or nothing
	bool IsOpen(Site What) const;                         // the hours are right and somebody is there to run it
	void GiveDuty(PersonId NpcId);                        // a job that suits them, for people who live in the houses
	void SettlePlans(bool bNewOnly = false);                                   // who stands where, after people came or went
	bool IsSleeping(PersonId NpcId) const;
	static int HomeInside(int Lives) { return -10 - Lives; } // the inside of your own place, next to house numbers
	static std::vector<HouseItem> ItemsIn(int House);         // fixed for each house
	bool IsTaken(int House, int Item) const;
	bool Spotted(PersonId PlayerId, PersonId NpcId);          // a resident saw the player in their house. True the first time
	void WakeUp(PersonId NpcId);
	void StepOutside(PersonId PlayerId);

	// What people are like, what they want, and where life takes them. See TownWishes.cpp, and TownPool.h for the pool they're rolled from.
	std::vector<Quirk> NoticedIn(PersonId PlayerId, PersonId NpcId) const; // the traits this player has picked up on so far
	bool HasMet(PersonId PlayerId, PersonId NpcId) const;                  // talked, at least once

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
	Plan UsualPlan(const Npc& Person, int Hour) const;
	Plan OrdinaryPlan(const Npc& Person, int Hour) const;                      // what it would be without the unrest
	void LiveAnHour(Npc& Person);
	void Mingle(); // people who are in the same place talk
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
	void WorkChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const; // TownWork.cpp
	std::string DoWork(Player& Who, const Nearby& Here, Act What, int Extra);
	std::string Worked(Player& Who, float Quality);
	void LeaveJob(Player& Who);
	void UpdateSupplies();
	void RomanceChoices(const Player& Who, const Npc& With, std::vector<Choice>& Out) const;
	std::string DoRomance(Player& Who, Npc& With, Act What);
	std::string DoFamily(Player& Who, Act What);
	void EndRomance(Player& Who, Npc& With, bool bAngry);
	void UpdateWork(Player& Who);
	void UpdateFamily(Player& Who);

	// Being well. TownMood.cpp
	void Felt(Player& Who, Moment What);
	void Did(Player& Who, WantKind What, int Amount = 1); // you may have wanted that
	void Strain(Player& Who, int Amount);                 // stress. Streetwise people take more in their stride
	void Scare(Player& Who, Dread What);
	void Earn(Player& Who, int Amount, bool bBank);
	void FallSick(Player& Who, int Hours);
	void PickDream(Player& Who);
	void PickWants(Player& Who);
	int DreamCount(const Player& Who, WantKind What, int& Goal) const;
	void UpdateMood(Player& Who);

	// Home and shops. TownHome.cpp
	void NeedChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	void ShopChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	std::string DoNeed(Player& Who, const Nearby& Here, Act What, int Extra);
	std::string BuyWare(Player& Who, const Nearby& Here, int Ware);
	std::string MoveOut(Player& Who, const Nearby& Here);
	void LoseHome(Player& Who);
	void Tire(Player& Who, int Tired, int Grime);
	void UpdateNeeds(Player& Who);
	void UpdateHome(Player& Who);
	void Cooked(Player& Who, float Quality);
	void Trained(Player& Who, float Quality);
	std::string FixedJunk(Player& Who, float Quality);

	// Injuries and treatment. TownClinic.cpp
	void CareChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	std::string DoCare(Player& Who, const Nearby& Here, Act What, int Extra);
	std::string Treated(Player& Who, Task What, int Part, float Quality);
	std::string FirstAided(Player& Who, PersonId NpcId, float Quality);
	std::string Mishap(Player& Who, Task What, float Quality); // sloppy work can hurt you
	int MedicSkill(const Player& Who) const;
	bool UseUp(Player& Who, int Thing);
	void PickUp(Player& Who);            // somebody who collapsed wakes up in the hospital
	void UpdateBody(Player& Who);
	void UpdatePatients();

	// College. TownSchool.cpp
	void SchoolChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	std::string DoSchool(Player& Who, const Nearby& Here, Act What, int Extra);
	std::string Taught(Player& Who, float Quality);
	std::string Graded(Player& Who, float Quality);
	void UpdateSchool(Player& Who);

	// Farms. TownFarm.cpp
	void FarmChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	std::string DoFarm(Player& Who, const Nearby& Here, Act What, int Extra);
	std::string FarmWorked(Player& Who, int Chore, float Quality);
	void UpdateFarms(Player& Who);

	// Trees, lumber and earth. TownGround.cpp
	void LandChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	std::string DoLand(Player& Who, const Nearby& Here, Act What);
	std::string Felled(Player& Who, const Nearby& Here, int Tree, float Quality);
	void UpdateLand();

	// Bagging, extortion and contracts. TownCareers.cpp
	void CareerChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	std::string DoCareer(Player& Who, const Nearby& Here, Act What, int Extra);
	std::string Bagged(Player& Who, int What, float Quality);
	std::string ShookDown(Player& Who, const Nearby& Here, bool bWon, float Quality);
	std::string Followed(Player& Who, const Nearby& Here, bool bWon);
	std::string Struck(Player& Who, const Nearby& Here, bool bWon);
	Gig* ContractOn(PersonId PlayerId, PersonId Target);
	const Gig* ContractOn(PersonId PlayerId, PersonId Target) const;
	int WantedThing() const; // what buyers pay double for this week
	void UpdateRackets(Player& Who);

	// Real estate. TownProperty.cpp
	void PropertyChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	std::string DoProperty(Player& Who, const Nearby& Here, Act What, int Extra);
	std::string Repaired(Player& Who, int House, int Part, float Quality);
	Estate* MyEstate(Player& Who, int House);
	int MaterialsFor(const Player& Who, int Cost, int& BoardsUsed) const;
	void UpdateEstates(Player& Who);

	// Townspeople's wants, goals and comings and goings. TownWishes.cpp
	void WishChoices(const Player& Who, const Npc& With, std::vector<Choice>& Out) const;
	std::string DoWish(Player& Who, const Nearby& Here);
	std::string Favored(Player& Who, PersonId NpcId, int Chore, float Quality);
	void Helped(Player& Who, Npc& Person, float Trust); // and they get a little closer to their goal
	void MakeWish(Npc& Person, int Salt) const;
	void UpdatePeople();
	bool GoalComesTrue(PersonId Id, std::string& News); // false if it has to wait
	PersonId WeddingFor(PersonId Id);
	void MoveAway(PersonId Id);
	void CheckEmpty(int House);          // nobody left there: it goes up for sale
	void FindFriends(PersonId Id);
	void Newcomers();                    // the town finds new police, and somebody to stand at the register
	std::set<PersonId> Remembered() const; // everybody a player has had anything to do with
	void ForgetHousehold(int House);       // they come back the same, unless something happened to them
	bool IsPartnered(const Npc& Person) const; // married, to a townsperson or a player
	Npc RollNew(Mold From) const;        // somebody whose name isn't taken yet
	float TrustToJoin(const Npc& Person) const;

	// The unrest. TownUnrest.cpp
	void UnrestChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const;
	std::string DoUnrest(Player& Who, const Nearby& Here, Act What);
	std::string UnrestDone(Player& Who, const MiniGame& Done, const Nearby& Here, bool bWon, float Quality);
	void UnrestPlan(const Npc& Person, int Hour, Plan& Now) const; // what it changes about somebody's day: guard duty, marches, curfew
	void UpdateUnrest();
	void UpdateCurfew(Player& Who);
	void SetUnrest(UnrestStage To);
	void Rile(int Amount);                                   // the town's anger
	void Announce(const std::string& Text);                  // everybody hears of it
	void TroopsArrive();
	void TroopsLeave();
	void Push();                                             // the troops try to take a post
	void Detain(PersonId NpcId, int Hours);
	void SwayKin(PersonId NpcId, int Amount);                // everybody close to them
	void TakeSide(Player& Who, Side With);
	void SeenHelping(Player& Who, const Nearby& Here, bool bTown); // whoever is watching has an opinion about it

	void StreetChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const; // TownStreet.cpp
	std::string DoStreet(PersonId PlayerId, const Nearby& Here, Act What, int Extra);
	void InsideHouseChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const; // TownHouse.cpp
	std::string DoHouse(Player& Who, const Nearby& Here, Act What);
	std::string BreakIn(Player& Who, const Nearby& Here, bool bByForce);
	std::string TakeItem(Player& Who, int Item, bool bOpened = false);
	std::string JamDoor(Player& Who, const Nearby& Here);
	std::string LockSafe(Player& Who);
	int EmptyPockets(Player& Who);
	void Report(PersonId NpcId, int EventId);
	void UpdateHouse(Player& Who);
	void UpdateReports();
	std::string Grab(Player& Who, PersonId Victim, const Nearby& Here);
	void SetFree(Npc& Victim);
	void UpdateHostages();
	void ChargeForGoods(Player& Who);

	void BeginGame(Player& Who, Task What, const Nearby& Here, int Subject = 0, int Rounds = 0); // TownGames.cpp
	std::string EndGame(Player& Who, const Nearby& Here, bool bWon, float Quality);
	std::string SkillDecides(Player& Who, const Nearby& Here);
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
	std::map<int, int> Supply;   // workplace -> 0..100, 45 when nobody has touched it
	std::map<int, int> Trees;    // see Cut()
	std::map<int, int> Ground;   // land number -> steps up or down
	struct Cache { int Cash = 0; int Goods[static_cast<int>(Drug::Count)] = {}; int Bagged[static_cast<int>(Drug::Count)] = {}; int Grade[static_cast<int>(Drug::Count)] = {}; std::map<int, HeldThings> Things; };
	std::map<int, Cache> Buried; // under a square of ground
	std::set<int> MovedIn;       // houses players sold. Somebody lives there now
	std::map<int, int> Gone;     // house -> hour the last person in it died or moved away
	std::map<int, int> Turnover; // house -> how many households have come and gone
	Unrest Trouble;
	std::map<PersonId, int> Sway;     // how far somebody has been talked round, or pushed
	std::map<PersonId, int> Detained; // taken by the troops -> the hour they come home
	std::map<PersonId, std::vector<std::string>> Messages; // shown once, not saved
	std::map<PersonId, Plan> HourPlans; // this hour's. Worked out again after loading
	int NextId = 1;
	int NextGigId = 1;
	int Clock = 8;
	int LastDirectedEvent = 0;
	int LastDirectedHour = 0;
	int LastScare = 0; // killings already in the news
	unsigned long long RandomState = 1;
	unsigned TownRoll = 0; // different in every new game, so the same house has other people in it
	unsigned Throw(int First, int Second, unsigned Salt) const; // a number that is always the same in this town
};
}
