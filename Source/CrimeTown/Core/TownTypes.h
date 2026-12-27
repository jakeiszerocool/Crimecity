// Plain C++ on purpose: no Unreal includes, so this compiles and tests anywhere.
#pragma once
#include "TownBody.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Town
{
using PersonId = int;
constexpr PersonId Nobody = -1; // "someone", used when a rumor has lost the name
constexpr int HoursPerChildYear = 48;
constexpr int HoursPerJailMonth = 12;  // a month in the county jail takes half a day
constexpr int HoursPerPrisonMonth = 4; // prison terms are long, so each month is shorter

enum class Place { Home, Motel, City, SalesCenter, Jail, Prison, Away, Count }; // Away is moved out of town for good
enum class Deed { Kindness, Insult, Threat, Dealing, Extortion, Burglary, Robbery, Hurt, Kidnap, Kill, Count }; // mildest first. From Dealing on, cops care
enum class Source { DoneToMe, Saw, Heard };
enum class Role { Civilian, Clerk, Cop, Gangster, Inmate, Guard, Soldier, Count };
enum class Need { Money, Safety, Food, Company, Count };
enum class Reaction { Normal, Friendly, Refuse, Flee, Fight, Arrest, Count };
enum class Base { Strength, Toughness, Quickness, Smarts, Looks, Count };                      // chosen at the start, never change
enum class Skill { Fighting, Sneaking, Charisma, Endurance, Work, Streetwise, Count };          // get better by doing
enum class Crime { Theft, TheftFromPerson, Robbery, Battery, BatteryToOfficer, ReducedHomicide, Homicide, BailJumping, FelonyBailJumping,
	Burglary, HomeBurglary, FalseImprisonment, Kidnapping, RansomKidnapping, Possession, DrugsI, DrugsH, DrugsG, DrugsF, DrugsE, DrugsD, DrugsC, Extortion, CivilDisorder, Count };
enum class Drug { Weed, Cocaine, Pills, Count };
enum class Home { Street, Parents, Motel, Apartment, House, Count };
enum class CourtStage { None, Report, Bond, Hearing, Offer, Trial, Count };
enum class Romance { None, Dating, Married, Count };
enum class GigKind { Rob, Scare, Deliver, Kill, Count };
enum class GigState { Offered, Taken, Done, Count };
enum class Season { Summer, Fall, Winter, Spring, Count }; // a game starts in summer, right after graduation
constexpr int DaysPerSeason = 7;

// How the player feels, 0 fine to 100 desperate. See TownMood.cpp.
enum class Feeling { Hunger, Tired, Lonely, Bored, Grime, Stress, Cold, Count };
enum class MoodBand { Miserable, Low, Fine, Good, Great, Count };
// Things that lift or sour the mood for a while. Saved by number, so add new ones at the end.
enum class Moment
{
	GoodMeal, BadMeal, SleptWell, SleptBadly, GoodWork, SloppyWork, Promoted, Fired, WeekDone, Date, Rejected, BrokenUp, Married, NewBaby, Grief,
	OwnPlace, Evicted, PowerOut, HomeRobbed, Sick, Fresh, WorkedOut, HadFun, WantDone, DreamDone, FacedFear, BadNews, Passed, Failed, Sold, Bargain, Harvest, LostHerd, CloseCall, Mended, HelpedSomebody, Marched, TownStood, TownFell, Count
};
enum class Dread { Hunger, Street, Loss, Violence, Lockup, Count }; // fears you can pick up, and get over
// What you feel like doing. The dreams come last. Saved by number.
enum class WantKind
{
	Eat, Rest, Talk, Play, Wash, Unwind, WarmUp, // answers to the worst feeling
	CookMeal, SleepHome, SeePeople, DoTasks, FinishBatch, GoOut, Flirt, Family, Scavenge, EarnToday, Exercise, SellBags, CollectDues, FixHouse, FarmChores, Study, BuyForHome, SellLoot, CutTree,
	SaveUp, OwnHouse, GetPromoted, GetMarried, HaveKids, EarnDegree, RunRackets, MoveWeight, FillContracts, FlipHouses, BuildHouse, CozyHome, RunFarm, MasterSkill, Count
};
constexpr int FirstDream = static_cast<int>(WantKind::SaveUp);
// Lifetime counts, for dreams and the journal.
enum class Feat { Tasks, Batches, BagsSold, Contracts, Collections, Burglaries, HousesSold, HousesBuilt, TreesCut, Harvests, HerdSold, WantsDone, DreamsDone, ClassesDone, Meals, FarmMoney, Patched, Count };
enum class Course { None, FireSchool, Paramedic, PoliceAcademy, LawSchool, FarmCourse, BuildingTrades, Count };
// What makes a place a home. Saved by number.
enum class Fixture { GoodBed, Couch, Television, Freezer, WoodStove, Bookshelf, WeightBench, Strongbox, Workbench, Scale, GoodLock, Rug, Count };
enum class FarmKind { Dairy, Beef, Potatoes, Count };
// What kind of person a townsperson is. Everyone has two to four. Saved by number, so add new ones at the end, with a row in TownPool.cpp.
enum class Quirk
{
	Hothead, Easygoing, Fearless, Timid, Stubborn, Honest, Liar, Loyal, SelfFirst, Gossip, TightLipped,
	Outgoing, Loner, Shy, HardWorker, TakesItEasy, PennyPincher, BigSpender, Generous, Cheerful, Gloomy, Joker,
	Nosy, Daydreamer, LightSleeper, HeavySleeper, NightOwl, Homebody, HoldsGrudges, Forgiving, Romantic, NotLooking,
	ThrillSeeker, ByTheBook, HatesPolice, StickyFingers, BigEater, Tough, Fragile, Sharp, Gullible, Worrier, Snob, SoftHeart, MeanStreak, Count
};
// What a quirk changes. Each one is a number that ordinary people have at 1.
enum class Bent
{
	Insulted, // how hard an insult or a threat lands
	Warms,    // how fast they come to trust you
	Scares,   // how much fear sticks
	Gossips,  // 0 never passes on news, over 1 tells two stories where others tell one
	Notices,  // how likely they are to catch you at something
	Wakes,    // how easily noise gets them out of bed
	Reports,  // how likely they are to call the police
	Strives,  // how fast they get to their goal
	Lonely, Spends, Hungry, // how fast they need company, money and food
	Flirts,   // your luck with them
	Haggles,  // what they pay for things
	Daring,   // how little trust they need before they join in something shady
	Cheers,   // what talking with them does for you
	Opens,    // how soon they tell you about themselves
	Forgives, // over 1, bad blood fades a little every day
	Roams,    // how late they stay out
	Holds,    // how hard they are to knock down
	Gives,    // how well they pay and thank you
	Count
};
// What somebody wants this week. You can do something about it.
enum class WishKind { None, Lunch, Talk, Thing, Loan, Help, Count };

const char* ToText(Place Value);
const char* ToText(Deed Value);
const char* ToText(Role Value);
const char* ToText(Need Value);
const char* ToText(Reaction Value);
const char* ToText(Skill Value);
const char* ToText(Base Value);
const char* ToText(Drug Value);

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
	PersonId Target = Nobody; // who to scare, deliver to or kill
	PersonId Taker = Nobody;  // the player it was offered to
	int Pay = 0;
	int Due = 0;              // hour the offer or the job runs out
	int Studied = 0;          // you know when they're alone
	std::string Text;         // what the giver says
};

// Places people go to in their day. FactsOf(Site) in TownRoutine.cpp says what each one is.
enum class Site
{
	Home, Street, Bench, Store, Diner, Burgers, IceCream, Bank, Furniture, Thrift, Clothing, Gym, Barber, PoolHall, Bar, Movies, Arcade, Antiques, Jewelry, Flowers,
	Records, Bridal, Salon, Candy, Dentist, Library, PostOffice,
	Courthouse, Hospital, Plant, Lanes, PoliceStation, FireStation, DairyFarm, CattleFarm, PotatoFarm, LumberMill, LoggingCamp, FarmSupply, College, CareHome, Church, School, Motel, Block, Elsewhere, Count
};
enum class Doing { Sleeping, AtHome, Hiding, Working, Eating, Shopping, Drinking, HavingFun, Reading, Errand, Praying, Studying, Strolling, Sitting, Held, Commuting, Guarding, Marching, Count };
// What somebody is up to this hour, and where.
struct Plan
{
	Doing What = Doing::AtHome;
	Site At = Site::Home;
	int Stand = -1; // index into Stands(), or -1
	int Until = 0;  // hour of the day a job ends, for Doing::Working
};
// A body's measurements and looks. Hair, Cut, Mark and so on are places in the lists in TownPool.cpp.
struct Physique
{
	int Height = 172; // centimeters
	int Muscle = 40;  // 0..100, 40 is ordinary
	int Fat = 35;     // 0..100, 35 is ordinary
	int Skin = 1;
	int Hair = 1;
	int Cut = 0;
	int Shirt = 0;
	int Mark = -1;    // something you'd recognize them by, or -1
};
struct Wish
{
	int Kind = 0;   // a WishKind
	int What = -1;  // for Thing, an index into Things(). For Help, a place in the list of odd jobs
	int Pay = 0;    // for Thing and Help. For Loan, how much they need
	int Until = 0;  // hour they give up on it
};

struct Npc
{
	PersonId Id = Nobody;
	std::string Name;
	Role Job = Role::Civilian;
	Place Where = Place::City;
	bool Alive = true;
	int Age = 30;       // everyone in Npcs() is an adult
	bool Woman = false; // matters only for pregnancy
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

	// Rolled from the pool in TownPool.cpp. The ten starter people have theirs chosen by hand.
	std::vector<int> Quirks;               // each one a Quirk
	std::vector<int> Interests;            // places in the list of interests
	int Trade = -1;                        // place in the list of jobs, or -1
	int Aim = -1;                          // place in the list of goals, or -1 for a goal written by hand
	Physique Looks;
	Wish Wants;
	PersonId OwesTo = Nobody;              // a player who lent them money
	int Owes = 0;
	int OwesDue = 0;

	// The street side of life. See TownStreet.cpp.
	int House = -1;                        // number of the house they live in, for people made by MeetHousehold
	int Sells = -1;                        // a Drug, or -1
	int Uses = -1;                         // a Drug, or -1
	int LastBought = -48;
	std::vector<PersonId> Tips;            // people they know to be selling
	PersonId HeldBy = Nobody;              // kidnapped by this player
	int HeldSince = 0;
	int RansomDue = 0;                     // hour the family answers, 0 if not asked
	int AwakeUntil = 0;                    // woken in the night

	// Their day. See TownRoutine.cpp.
	int Duty = -1;                         // index into Duties(), or NoDuty or Jobless
	bool Lodger = false;                   // lives at the motel
	int StayIn = 0;                        // too scared to go out until this hour
	int Reporting = 0;                     // the event they are about to call the police over

	Body Flesh;
	PersonId HurtBy = Nobody;              // whoever did it last, in case they die of it
	int HurtHour = -1;                     // one beating is one memory, not one for every punch
	int DownSince = 0;                     // the hour they were knocked out, which says where they are lying
};

// The unrest: the government keeps going to war, the town gets angry, and in the end federal troops come. See TownUnrest.cpp.
enum class UnrestStage { Quiet, Grumbling, Protests, RevoltTalk, Occupied, Won, Truce, Lost, Count }; // saved by number
enum class Side { None, Town, Troops, Count };
constexpr int PostCount = 4; // 5th Avenue, the courthouse, the hospital road and the mill road
struct PostPlace
{
	const char* Name;
	int Work;        // the workplace it guards, index into Workplaces()
	float X, Y, Yaw; // in the middle of the road, and which way the road runs
	float Wide;      // how much of the road the barricade fills. The sidewalks stay open
};
const std::vector<PostPlace>& PostPlaces();
constexpr int HeldPost = 200; // what Sim::PostState says when the troops hold it
struct Unrest
{
	int Stage = 0;             // an UnrestStage
	int Since = 0;             // the hour it began
	int Anger = 0;             // 0..100
	int Leaked = 0;            // 1 the town has read the files, 2 somebody made them disappear
	int Strength = 0;          // of the federal troops, 0..100
	int NextPush = 0;          // the hour they try to take a post
	int PushAt = -1;           // which one
	int Defense = 0;           // what players added to holding it
	int Taken = 0;             // one bit for each post the troops hold
	int Held = 0;              // pushes the town has turned back
	int Told = 0;              // how much of the news has been in the paper
	int Works[PostCount] = {}; // the barricade at each post, 0..100
};
// A player's part in it.
struct Cause
{
	int Side = 0;         // a Side
	int LastSide = -24;   // the hour they last changed it
	int Files = 0;        // 0..3 found at the library
	int LastFile = -24;   // the hour they found one
	int LastMarch = -24;
	int LastAct = -1;     // the hour of the last thing they did for either side
	int LastTruce = -24;
	int Marked = 0;       // the troops arrest them on sight until this hour
	int Stood = 0;        // pushes they were there for
	int LastStood = -1;   // the hour of the push they last stood at
};

struct Charge
{
	int EventId = 0;
	Crime What = Crime::Theft;
};

struct Bond
{
	int Love = 0;  // 0..100
	int Stage = 0; // Romance
	int LastFlirt = -24;
	int LastDate = -24;
	int LastNight = -24;
};

// What a townsperson remembers about talking with a player, apart from what happened between them.
struct ToldFact
{
	int Hour = 0;
	std::string About; // "name", "plans", "fun", "work" or "said"
	std::string Text;  // the player's own words
};
struct Acquaintance
{
	int Talks = 0;
	int LastHour = 0;
	std::vector<ToldFact> Told;
};

// A pregnancy, or an adoption when With is Nobody.
struct Expecting
{
	PersonId With = Nobody;
	int Due = 0;
	bool PlayerCarries = false;
};

// Children are kept apart from the townspeople on purpose: they can't be robbed, hurt, hired or dated.
struct Child
{
	std::string Name;
	PersonId OtherParent = Nobody;
	int Born = 0;
	int Care = 80; // 0..100
};

// Somewhere that can hold something worth having. The last four only remember that you tried.
enum class StashKind { Trash, Dumpster, Mailbox, Car, Wallet, Door, Safe, Pocket, Threat, Count };

// Everything you can carry in your bag. See TownLoot.cpp.
enum class ThingUse { Sell, Eat, Wake, Pick, Keep, Treat };
enum class Rarity { Common, Uncommon, Rare, VeryRare, Count }; // how hard it is to come by
struct ThingFacts
{
	const char* Name;
	int Value; // new, in a store
	int Size;  // room it takes in the bag
	ThingUse Use;
	Rarity Tier;
};
const std::vector<ThingFacts>& Things();
const char* ToText(Rarity Tier);
int ThingCalled(const char* Name); // -1 if there is no such thing
struct HeldThings
{
	int Count = 0;
	int Value = 0; // all of them together
};
struct Haul
{
	int Cash = 0;
	std::vector<int> Things;
};

// Mini-games. A GameKind is the picture and the rules; a Task is what it stands for. See TownGames.cpp and TownTasks.cpp.
enum class GameKind { Lock, Safe, Wires, Swing, Fill, Floor, Cards, Count };
enum class GameStyle { Dial, Pick, Meter, Grid };
enum class TaskSort { Crime, Work, Home, School };
enum class Task
{
	PickLock, CrackSafe, CutAlarm, LiftWallet, BagUp, ShakeDown, FollowThem, Strike,
	CheckDelivery, StockShelves, RingUp,
	SortReturns, ShelveBooks, HelpReader,
	EmptyBins, MopHall, LockUp,
	ReadCharts, DeliverTrays, MovePatient,
	SetFurnace, PourMetal, GrindEdges,
	HandShoes, WorkCounter, FixPins,
	AnswerCalls, TakeStatement, WriteReport,
	SizeUpScene, ChestCompressions, HandOver,
	GearUp, HoldHose, SearchRooms,
	FindLaw, CrossExamine, CloseCase,
	MilkCows, MixFeed, MuckOut,
	CountHerd, MendFence, LoadTrailer,
	PlantRows, GradePotatoes, FillTruck,
	ScaleLogs, SetSaw, GradeBoards,
	PickTree, FellTree, LoadLogs,
	Cook, Exercise, FixJunk,
	WireRoom, FixPipes, HangCabinets, LayFloor, PaintWalls,
	DigFooting, PourSlab, RaiseFrame, ShingleRoof,
	Lesson, Exam,
	StitchUp, SetBone, DigOut, FirstAid,
	DigRecords, WinOver, FillSandbags, HoldLine, CheckPapers, CutPower, Broker, Count
};
struct TaskFacts
{
	const char* Title;
	GameKind Kind;
	TaskSort Sort;
	int Rounds;
	const char* Prompt;
	const char* Help;
};
const TaskFacts& FactsOf(Task What);
constexpr int MopWide = 6;
constexpr int MopTall = 4;
struct MiniGame
{
	Task What = Task::PickLock;
	unsigned Seed = 0;   // every round is worked out from this
	int Subject = 0;     // which course, drug or job it's about
	int Number = 0;      // goes up with each new game
	int Turn = 0;        // goes up with each move
	bool Active = false;
	bool Won = false;    // once it's over
	bool Good = false;   // the last move
	int Skill = 0;       // makes it more forgiving
	int Round = 0;
	int Rounds = 1;
	int Misses = 0;
	int MaxMisses = 0;   // one more than this ends it
	float Points = 0.f;
	float Feel = 0.f;    // how close the last try at a lock was, 0..1
	int At = 0;          // on a floor: where you stand, which tiles need you and how many steps are left
	unsigned Dirty = 0;
	int Moves = 0;
	PersonId Who = Nobody; // what it's about
	int House = -1;
	int Item = -1;
	int Stash = -1;
	int Tree = -1;
	int Work = -1;
	int Spot = -1;
	int Inside = -1;
	StashKind StashOf = StashKind::Trash;

	MiniGame() = default;
	MiniGame(Task InWhat, unsigned InSeed) : What(InWhat), Seed(InSeed) {}
};
// What the screen draws for the current round.
struct GameBoard
{
	GameStyle Style = GameStyle::Dial;
	std::string Title;
	std::string Prompt;
	std::string Help;
	std::string Memo;                 // to remember before the first round
	std::vector<std::string> Options;
	int Answer = -1;
	std::vector<int> Ends;            // wires: where each one comes out
	int Goal = 0;                     // wires: the end you are looking for
	std::string EndName;              // and what is there
	float Low = 0.f;                  // meters: the good part
	float High = 0.f;
};
struct GameMove
{
	int Choice = 0;    // an option, or 0 up, 1 right, 2 down, 3 left
	float Value = 0.f; // where the dial stands, 0..1, or seconds since the round began
};
GameStyle StyleOf(Task What);
bool IsCrimeTask(Task What); // these can be failed. Everything else only goes well or badly
bool IsAboutPerson(Task What); // somebody has to stay within reach until it's over
bool IsAboutPerson(const MiniGame& Game); // the same, and lending somebody a hand
void MoveBags(int& From, int FromGrade, int& To, int& ToGrade); // bags of drugs, and how well they were weighed
GameBoard BoardOf(const MiniGame& Game);
float MeterAt(const MiniGame& Game, float Seconds);
float MeterLow(const MiniGame& Game);  // where the good part starts
float MeterHigh(const MiniGame& Game); // and ends
float DialFeel(const MiniGame& Game, float Value);
// What a task is for, when it isn't your job: MiniGame::Subject starts from one of these.
constexpr int FarmSubject = 100;  // plus the kind of farm times ten, plus the chore
constexpr int HouseSubject = 200; // plus the part of the house
constexpr int TreeSubject = 50;
constexpr int UnrestSubject = 60; // plus which post
constexpr int FavorSubject = 300; // plus which odd job it is
GameMove BestMove(const MiniGame& Game); // for tests and pictures

// The skill tree. Four in a row for each Skill, in the same order. See TownPerks.cpp.
enum class Perk
{
	HeavyHands, ThickSkin, Menacing, DontTryIt,
	LightFeet, Shadow, BigBag, Ghost,
	GoodListener, Charmer, Leader, TrustedFace,
	DeepBreath, LightEater, NightOwl, Runner,
	GoodReferences, Raise, Thrifty, QuickStudy,
	Haggler, LocksAndWires, FriendsInBlue, TopDollar, Count
};
constexpr int PerksPerSkill = 4;
constexpr int MaxLevel = 10;
enum class PerkState { Locked, NeedsPoint, Open, Learned };
struct PerkFacts
{
	const char* Name;
	const char* Text;
	Skill Of;
	int Level; // needed in that skill
	int Row;   // 0 comes first, 1 builds on it, 2 needs one of the two in row 1
};
const std::vector<PerkFacts>& Perks();

// Something the player can do here and now.
enum class Act
{
	ChooseBody, AddPoint, StartOver, FinishSetup,
	Business, GetToKnow, Pressure, Recruit,
	Flirt, AskOut, GoOnDate, SpendNight, TryForBaby, Propose, BreakUp,
	FamilyTime, Adopt,
	Apply, StartShift, EndShift, Quit,
	Eat, Sleep, SleepRough, WakeUp, Rent, HideGoods, TakeGoods,
	BuySome, BuyBulk, OfferGoods, Kidnap, DemandRansom, Release,
	DoTime, WorkDetail, WorkOut, AskGuard, LetIn, SendAway,
	LookInside, Burgle, RobHouse, Knock, GoIn, TakeItem, Leave, WakeThem,
	PostBail, StayInJail, HireLawyer, Appear, TakePlea, GoToTrial,
	SearchStash, StealStash, ReturnWallet, PickPocket, SellThings, UseThing, WorkTask, ShutAlarm, LetSkillDecide, StopGame,
	// Being well
	DropWant, Buy, Ride, HaveFun, Wash, Cook, WatchTv, ReadBook, LiftWeights, PayBills, Deposit, SeeDoctor, BurnLogs,
	// Your things
	StoreThings, FetchThings, FixJunk,
	// The other side of the law
	BagUp, DemandMoney, CollectMoney, FollowTarget, StrikeTarget, LoseEvidence, BuryBag, DigUpBag,
	// College
	Enroll, GoToClass, SitExam, DropOut,
	// Land
	LeaseFarm, EndLease, BuyStock, FarmChore, SellStock, ChopTree, PlantTree, SellLogs, SawLogs, SellBoards, DigGround, RaiseGround,
	// Houses to buy, fix, build and sell
	BuyHouse, FixHouse, MoveIn, RentOut, ListHouse, Unlist, AcceptOffer, DeclineOffer, BuyLot, PlanHouse, BuildStage,
	// Looking after injuries. See TownClinic.cpp
	Bandage, CleanWound, StitchWound, TakeOutBullet, SplintBone, TakePills, // Extra is a BodyPart
	HelpHurt, Surgery, HospitalBed, Therapy, PayHospital,
	// Doing something about what a townsperson wants. See TownWishes.cpp
	GrantWish,
	// The unrest. See TownUnrest.cpp
	March, JoinTown, JoinTroops, LeaveSide, DigRecords, PublishFiles, BuryFiles, WinOver, Barricade, HoldLine, Sabotage, ManCheckpoint, Inform, Broker, Count
};
struct Choice
{
	Act What = Act::Business;
	int Extra = 0;
	std::string Label;
};
// Where on the screen a choice belongs.
enum class ChoiceGroup { Setup, Person, Place, Anytime, Wants, Body };
ChoiceGroup GroupOf(Act What);
bool IsCrime(Act What);

// What you can tell about somebody by standing in front of them.
struct PersonCard
{
	std::string Name;
	std::string About; // "Police officer, dating you"
	int Trust = 0;     // -100..100
	int Fear = 0;
	int Respect = 0;
	int Love = 0;      // 0..100
	std::string Looks; // "Tall and heavyset, curly gray hair"
	std::string Traits; // the ones you've noticed so far, "Hothead, night owl"
	std::string Wants; // "Wants a fishing rod"
	std::string Dream; // "Hopes to pay off the house. Halfway there"
};
struct JournalEntry
{
	std::string Heading;
	std::string Text;
};

// Which part of a home you're standing in. Any offers everything, for a single room.
enum class Corner { Any, None, Bed, Kitchen, Bath, Lounge, Bench };

// What is close to the player right now. The game world fills this in.
struct Nearby
{
	PersonId Who = Nobody;
	int Work = -1;      // index into Workplaces()
	int Spot = -1;      // index into Spots()
	int House = -1;     // any house in town, by its number. On a lot: Sim::HouseOnLot, or FirstLot + Lot * 10 while it is empty
	int Item = -1;      // something worth taking, while inside a house
	bool AtDoor = false; // close enough to walk out
	int Stash = -1;      // something to search, by its number. A wallet has the number of its owner's house
	StashKind StashOf = StashKind::Trash;
	bool Court = false;
	bool Yard = false;   // the tree or the ground belongs to a house
	Corner At = Corner::Any;
	int Post = -1;       // a barricade in reach, index into PostPlaces()
	int Tree = -1;       // a tree in reach, by Sim::LandNumber
	int Ground = -1;     // the square you could dig, by Sim::LandNumber
	std::vector<PersonId> Witnesses;
};

// Seasons and weather come from the clock alone. See TownMood.cpp.
Season SeasonAt(int Hour);
int DayOfSeason(int Hour);
int TemperatureAt(int Hour); // Fahrenheit
std::string WeatherText(int Hour);
const char* ToText(Season Value);
const char* ToText(MoodBand Value);

// Places that matter for staying alive and having a life.
struct Spot
{
	enum class Kind { Food, Bed, Furniture, Thrift, Clothes, Tools, Bank, Fun, Gym, Barber, College };
	Kind What;
	Home Bed;          // for beds
	const char* Name;
	float X, Y, Reach; // centimeters
	const char* Offer = nullptr; // what you do there
	int Cost = 0;
};
const std::vector<Spot>& Spots();

struct HouseItem
{
	const char* Name;
	int Value;
	bool Locked; // a safe
};

struct HouseFacts
{
	int Wealth = 1; // 1..5
	bool Alarm = false;
	bool Dog = false;
};

struct Workplace
{
	const char* Name;  // "the corner store"
	const char* Title;
	int Pay;           // dollars an hour
	int Opens, Closes; // hour of the day
	int Smarts;        // needed to get hired
	int Skill;         // work level needed
	bool NoFelons;
	const char* Boss;  // a townsperson who decides, or null
	float X, Y, Reach; // where it is in the world, in centimeters
	Course Needs;      // what you have to have finished
	const char* Makes; // what the three steps turn out
	Task Steps[3];
	bool Outside;      // cold in winter
};
const std::vector<Workplace>& Workplaces();
// Where Act::Ride goes: 0 home, 1 your job, or a workplace's or a spot's number added to one of these.
constexpr int RideToWork = 100;
constexpr int RideToSpot = 200;
constexpr int RideCost = 6;
constexpr int HospitalWork = 3; // indexes into Workplaces()
constexpr int StepsPerBatch = 3;
constexpr int MaxRank = 3;

struct CourseFacts
{
	const char* Name;
	int Terms;
	int Classes;   // in each term, before the exam
	int Tuition;   // for each term
	int Smarts;    // needed to get in
	bool NoFelons;
	const char* LeadsTo;
};
const CourseFacts& FactsOf(Course What);

struct FixtureFacts
{
	const char* Name;
	int Price;
	int Comfort;
	const char* Text;
};
const std::vector<FixtureFacts>& Fixtures();

// Things a shop sells, for Act::Buy. A Fixture comes after FirstFixture.
enum class Ware { Groceries, SmallBags, WinterCoat, GoodClothes, Axe, Chainsaw, Shovel, Sapling, Haircut, Bandages, Disinfectant, SutureKit, Splint, Painkillers, Count };
constexpr int FirstFixture = 100;

struct FarmFacts
{
	const char* Name;
	const char* One;   // "a dairy cow"
	const char* Many;
	int Price;         // for one
	int Most;          // that fit
	int Feed;          // a day, for each
	int Lease;         // a day
	float X, Y, Reach;
	Task Chores[3];
};
const FarmFacts& FactsOf(FarmKind What);

// An empty lot you can build on. A finished house gets the number FirstLot + Lot * 10 + how nice it is.
struct LotPlace { float X, Y, Yaw; };
const std::vector<LotPlace>& Lots();
constexpr int FirstLot = 100000000;
constexpr int BuildStages = 7;
constexpr int FixJobs = 5;

// Something you want. Kind is a WantKind, or -1 for an empty place.
struct Want
{
	int Kind = -1;
	int Count = 0;
	int Goal = 1;
	int Until = 0; // hour it passes, 0 for a dream
};
constexpr int WantSlots = 4; // a dream, two for today, and one for how you feel right now
struct WantCard
{
	std::string Text;
	float Done = 0.f; // 0..1
	bool bDream = false;
	int Slot = 0;
};
// One part of a body, layer by layer, for the screen. The layers run from 0 to 100.
struct InjuryCard
{
	int Part = 0;       // a BodyPart
	std::string Name;
	std::string Text;   // everything wrong with it
	int Skin = 0;       // a wound or a burn
	int Muscle = 0;
	int Bone = 0;
	int Organs = 0;     // -1 when there are none in there
	int Stage = 0;      // 0 fine to 4 very bad
	bool Bleeds = false, Dressed = false, Held = false, Lodged = false; // Held is a splint or a cast
};
// Something about your body that can't wait, for the corner of the screen.
struct BodyAlarm
{
	std::string Text;
	int Stage = 1; // 1 to 4, like a feeling
};
struct MoodPart
{
	std::string Text;
	int Change = 0;
};

// A house or lot the player owns.
struct Estate
{
	int House = -1;
	int Paid = 0;      // everything put into it
	int Owed = 0;      // left on the mortgage
	int Late = 0;      // payments missed
	int Fixed = 0;     // one bit for each job done
	int Quality = 0;   // how well all of them went, added up
	int Asking = 0;    // 0 when it isn't for sale
	int Offer = 0;     // waiting for an answer
	int Rented = 0;
	int Stage = BuildStages; // less while it's being built
	int Ready = 0;     // hour the next stage can start
	int Payment = 0;   // a day, while there's a mortgage
};

// Somebody who pays you to be left alone.
struct Racket
{
	int Dues = 0;
	int Next = 0; // hour the next payment is due
};

struct Farm
{
	int Kind = 0;
	int Stock = 0;     // cows, steers or plots
	int Weight = 0;    // steers: pounds each. Potatoes: how grown, 0..100
	int Care = 0;      // how well it has been looked after, 0..100 for each day, added up
	int Days = 0;
	int Fed = -24;     // hour of the last time, for each chore
	int Milked = -24;
	int Cleaned = -24;
	int Late = 0;
};

struct Player
{
	PersonId Id = Nobody;
	std::string Name;
	int Carried = 0; // lost on death or arrest
	int Stashed = 0; // safe unless raided
	int JailHours = 0;

	// Who they are
	int Traits[static_cast<int>(Base::Count)] = {1, 1, 1, 1, 1};
	int Points = 10;  // left to hand out at the start
	int Ready = 0;    // finished setting up
	int Woman = 0;    // matters only for pregnancy
	int Practice[static_cast<int>(Skill::Count)] = {0, 0, 0, 0, 0, 0};
	std::set<int> Perks; // each one a Perk

	// Honest work
	int Employer = -1; // index into Workplaces()
	int OnShift = 0;   // hours worked in this shift, plus one; 0 is off the clock
	int LastWorked = 0;
	int Rank = 0;      // 0..MaxRank
	int Standing = 50; // 0..100, what the boss thinks of you
	int Step = 0;      // of the batch you're on
	int StepSum = 0;   // how well its steps went so far, 0..100 each
	int WeekBatches = 0;
	int JobBatches = 0; // since you were hired or promoted

	// The law. See TownLaw.cpp.
	int Stage = 0;             // CourtStage
	int NextCourt = 0;         // hour the next step happens
	int Bail = 0;
	int OutOnBail = 0;
	int BailPaid = 0;
	int Lawyer = 0;            // paid for one, rather than a public defender
	int Mistrials = 0;
	int HeldHours = 0;         // counts toward the sentence
	int OfferMonths = 0;
	int OfferCrime = 0;
	int Warrant = 0;
	int MissedCourt = 0;
	int Convictions = 0;
	int Felonies = 0;
	int InPrison = 0;          // serving in state prison rather than county jail
	int SupervisionWaiting = 0; // starts on release
	int SupervisedUntil = 0;
	int Revoked = 0;           // hours to serve for breaking supervision
	int Skipping = 0;          // chose to let the time pass
	int LastDetail = -24;
	int LastWorkOut = -24;
	int Visitor = Nobody;      // a guard at the cell door
	std::vector<Charge> Charges;
	std::set<int> Settled;     // events that already went to court

	// Staying alive. 0 is fine, 100 is desperate.
	int Hunger = 20;
	int Tired = 10;
	int Lonely = 20;
	int Lives = static_cast<int>(Home::Parents);
	int RentLate = 0;          // days
	int Asleep = 0;            // hours left
	int Rescued = 0;           // the ambulance took you, and the game world still has to follow
	int Bored = 10;
	int Grime = 10;
	int Stress = 0;
	int Cold = 0;
	int SickUntil = 0;
	int Coat = 0;              // a winter coat
	int Outfit = 0;            // good clothes
	int WarmUntil = 0;         // the stove is lit
	int Sheltered = 0;         // the game world says there's a roof overhead
	std::map<int, int> Moments; // Moment -> hour it wears off
	std::map<int, int> Dreads;  // Dread -> hour it passes
	Want Wants[WantSlots];
	int WantDay = -1;
	int Dropped = 0;           // wants let go, so the next ones differ
	int EarnedToday = 0;
	int Feats[static_cast<int>(Feat::Count)] = {};
	int LastMood = 2;          // MoodBand

	// Your body. See TownClinic.cpp
	Body Flesh;
	int HospitalBill = 0;      // still owed
	int InHospital = 0;        // a bed there until this hour
	int LastTherapy = -24;

	// A home of your own
	int HomeHouse = -1;        // which house, when Lives is Home::House
	int Furniture = 0;         // one bit for each Fixture
	int Groceries = 0;         // meals in the fridge
	int Bills = 0;             // waiting on the table
	int BillsDue = 0;
	int PowerOff = 0;
	int Strikes = 0;           // with your parents
	int LastFun = -24;
	std::map<int, HeldThings> Locker; // things kept at home

	// College
	int Degrees = 0;           // one bit for each Course
	int Studying = 0;          // a Course
	int TermsDone = 0;
	int ClassesDone = 0;       // this term
	int Grades = 0;            // of those classes, 0..100 each
	int LastClass = -24;
	int Loan = 0;

	// Land
	std::vector<Farm> Farms;
	std::vector<Estate> Estates;
	int Logs = 0;
	int Boards = 0;
	int Earth = 0;             // loads in the wheelbarrow

	// The street side
	int Goods[static_cast<int>(Drug::Count)] = {0, 0, 0};  // on you: ounces, grams, pills
	int Hidden[static_cast<int>(Drug::Count)] = {0, 0, 0}; // at home
	std::set<PersonId> Leads;  // people you know to be selling
	int Bagged[static_cast<int>(Drug::Count)] = {0, 0, 0};    // ready to sell, one customer each
	int BagsHidden[static_cast<int>(Drug::Count)] = {0, 0, 0};
	int BagGrade[static_cast<int>(Drug::Count)] = {0, 0, 0};  // how well they were weighed, 0..100
	int HiddenGrade[static_cast<int>(Drug::Count)] = {0, 0, 0};
	int SmallBags = 0;                                         // empty ones
	std::map<PersonId, Racket> Rackets;
	int Inside = -1;           // the house you are in, HomeInside() for your own place, -1 for outdoors
	int Invited = 0;
	int BreakIn = 0;           // the event, once there is one
	int AlarmHour = 0;         // when the police arrive, 0 if no alarm went off
	int Taken = 0;             // things picked up on this visit
	std::map<int, int> Cased;  // house -> hour you last looked it over
	int Panel = 0;             // the alarm can still be shut off

	// Loot and mini-games
	std::map<int, HeldThings> Bag; // index into Things()
	int Dry = 0;               // empty searches in a row
	int LastTask = -1;         // hour of the last bit of extra work
	MiniGame Game;             // not saved

	// Family
	int LastFamilyTime = -24;
	std::map<PersonId, int> LastTalks;
	std::map<PersonId, Acquaintance> Met; // everyone you have had a conversation with
	std::map<PersonId, Bond> Bonds;
	std::vector<Expecting> Babies;
	std::vector<Child> Children;

	Cause Part; // in the unrest

	std::map<PersonId, bool> Secrets; // whose secret they know -> already used against them
};

int LevelOf(const Player& Who, Skill What);      // 0..MaxLevel
float ProgressOf(const Player& Who, Skill What); // 0..1 of the way to the next level
int PerkPointsOf(const Player& Who);             // left to spend
int LevelOf(const Player& Who, Feeling What);    // 0..100
int FeelingStage(int Level);                     // 0 fine, 1 to 4 worse and worse
const char* FeelingText(Feeling What, int Stage); // "Hungry"
bool HasDegree(const Player& Who, Course What);
bool Owns(const Player& Who, Fixture What);
PerkState StateOf(const Player& Who, Perk What);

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
