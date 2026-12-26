// The mini-games you play while working or breaking the law. The rules live here and the screen only draws them,
// so the host can judge every move. Each round is worked out from the game's seed, so both sides see the same one.
#include "TownSim.h"
#include <algorithm>
#include <cmath>

namespace Town
{
namespace
{
unsigned Dice(const MiniGame& Game, unsigned Salt)
{
	unsigned Value = Game.Seed * 2654435761u + static_cast<unsigned>(Game.Round) * 40503u + Salt * 65537u + 977u;
	Value ^= Value >> 15; Value *= 2246822519u; Value ^= Value >> 13; Value *= 3266489917u; Value ^= Value >> 16;
	return Value;
}
int Below(const MiniGame& Game, unsigned Salt, int Count) { return static_cast<int>(Dice(Game, Salt) % static_cast<unsigned>(Count)); }
float Share(const MiniGame& Game, unsigned Salt) { return static_cast<float>(Dice(Game, Salt) % 1000u) / 1000.f; }

// The numbers 0 to Count - 1 in a mixed-up order.
std::vector<int> Mixed(const MiniGame& Game, unsigned Salt, int Count)
{
	std::vector<int> Out;
	for (int Index = 0; Index < Count; ++Index) { Out.push_back(Index); }
	for (int Index = Count - 1; Index > 0; --Index) { std::swap(Out[static_cast<size_t>(Index)], Out[static_cast<size_t>(Below(Game, Salt + static_cast<unsigned>(Index), Index + 1))]); }
	return Out;
}

std::string Price(int Cents)
{
	const int Rest = Cents % 100;
	return "$" + std::to_string(Cents / 100) + (Rest < 10 ? ".0" : ".") + std::to_string(Rest);
}
std::string CallNumber(int Tenths)
{
	const std::string Whole = std::to_string(Tenths / 10);
	return std::string(Whole.size() < 3 ? 3 - Whole.size() : 0, '0') + Whole + "." + std::to_string(Tenths % 10); // libraries write 057.5
}

struct Shelved { const char* Name; int Shelf; };
const char* const Shelves[] = {"Drinks", "Canned food", "Snacks", "Cleaning"};
const Shelved Products[] = {{"orange juice", 0}, {"root beer", 0}, {"bottled water", 0}, {"iced tea", 0}, {"canned peaches", 1}, {"baked beans", 1}, {"chicken soup", 1}, {"tuna", 1},
	{"potato chips", 2}, {"beef jerky", 2}, {"trail mix", 2}, {"pretzels", 2}, {"dish soap", 3}, {"bleach", 3}, {"sponges", 3}, {"paper towels", 3}};
const char* const Meals[] = {"No salt", "Soft food", "No sugar", "Regular", "No dairy"};

float Center(const MiniGame& Game)
{
	if (Game.Kind == GameKind::Pour) { return 0.6f + 0.28f * Share(Game, 3); }
	return 0.3f + 0.4f * Share(Game, 3);
}
float HalfBand(const MiniGame& Game)
{
	const float Skilled = static_cast<float>(Game.Skill);
	return Game.Kind == GameKind::Pour ? 0.035f + 0.004f * Skilled : 0.1f + 0.01f * Skilled;
}
float DialTarget(const MiniGame& Game) { return 0.05f + 0.9f * Share(Game, 5); }
float DialSlack(const MiniGame& Game)
{
	const float Skilled = static_cast<float>(Game.Skill);
	return Game.Kind == GameKind::Safe ? 0.02f + 0.002f * Skilled : 0.035f + 0.005f * Skilled;
}

int Steps(int From, int To) { return std::abs(From % MopWide - To % MopWide) + std::abs(From / MopWide - To / MopWide); }
int Nearest(int From, unsigned Dirty)
{
	int Best = -1;
	for (int Tile = 0; Tile < MopWide * MopTall; ++Tile)
	{
		if (((Dirty >> Tile) & 1u) && (Best < 0 || Steps(From, Tile) < Steps(From, Best))) { Best = Tile; }
	}
	return Best;
}
int CountOf(unsigned Bits) { int Count = 0; for (; Bits; Bits &= Bits - 1) { ++Count; } return Count; }
int StepTo(int At, int Way)
{
	const int X = At % MopWide, Y = At / MopWide;
	switch (Way)
	{
	case 0: return Y > 0 ? At - MopWide : At;
	case 1: return X + 1 < MopWide ? At + 1 : At;
	case 2: return Y + 1 < MopTall ? At + MopWide : At;
	case 3: return X > 0 ? At - 1 : At;
	default: return At;
	}
}
}

GameStyle StyleOf(GameKind Kind)
{
	switch (Kind)
	{
	case GameKind::Lock: case GameKind::Safe: return GameStyle::Dial;
	case GameKind::Pocket: case GameKind::Pour: return GameStyle::Meter;
	case GameKind::Mop: return GameStyle::Grid;
	default: return GameStyle::Pick;
	}
}

bool IsWork(GameKind Kind) { return Kind >= GameKind::Shelves; }

// Where the moving bar stands, 0..1. The pour only rises. A person's attention wanders back and forth.
float MeterAt(const MiniGame& Game, float Seconds)
{
	if (Game.Kind == GameKind::Pour) { return std::min(1.f, std::max(0.f, Seconds - 0.6f) * (0.26f + 0.12f * Share(Game, 7))); }
	return 0.5f + 0.5f * std::sin(1.6f * Seconds + 6.28f * Share(Game, 8) + 0.6f * std::sin(0.7f * Seconds));
}

// How strongly the dial or the pick gives at this spot, 0..1. A safe only clicks when you are nearly there.
float DialFeel(const MiniGame& Game, float Value) { return std::max(0.f, 1.f - std::fabs(Value - DialTarget(Game)) / (Game.Kind == GameKind::Safe ? 0.09f : 0.5f)); }

GameBoard BoardOf(const MiniGame& Game)
{
	GameBoard Out;
	Out.Style = StyleOf(Game.Kind);
	Out.Low = Out.High = 0.f;
	if (Out.Style == GameStyle::Meter)
	{
		Out.Low = Center(Game) - HalfBand(Game);
		Out.High = Center(Game) + HalfBand(Game);
	}
	switch (Game.Kind)
	{
	case GameKind::Lock:
		Out.Title = "Pick the lock";
		Out.Prompt = "Find the spot where the pin gives.";
		Out.Help = "The further the lock turns, the closer you are.";
		break;
	case GameKind::Safe:
		Out.Title = "Crack the safe";
		Out.Prompt = "Turn the dial slowly and feel for the click.";
		Out.Help = "Set each number where the click is strongest.";
		break;
	case GameKind::Wires:
	{
		const int Count = 4 + (Game.Skill < 4 ? 1 : 0);
		Out.Title = "Shut off the alarm";
		Out.Prompt = "Which wire runs to the siren?";
		Out.Help = "Follow it with your eyes before you cut.";
		Out.Ends = Mixed(Game, 20, Count);
		Out.Goal = Below(Game, 30, Count);
		for (int Index = 0; Index < Count; ++Index) { Out.Options.push_back(std::to_string(Index + 1)); if (Out.Ends[static_cast<size_t>(Index)] == Out.Goal) { Out.Answer = Index; } }
		break;
	}
	case GameKind::Pocket:
		Out.Title = "Pick their pocket";
		Out.Prompt = Game.Round == 0 ? "Reach in while they're looking away." : "Now lift it out.";
		Out.Help = "Move only while the mark is in the green.";
		break;
	case GameKind::Shelves:
	{
		const Shelved& Next = Products[Mixed(MiniGame{Game.Kind, Game.Seed}, 40, 16)[static_cast<size_t>(Game.Round % 16)]];
		Out.Title = "Stock the shelves";
		Out.Prompt = std::string("Next off the cart: ") + Next.Name + ". Which shelf?";
		for (const char* Name : Shelves) { Out.Options.push_back(Name); }
		Out.Answer = Next.Shelf;
		break;
	}
	case GameKind::Books:
	{
		std::vector<int> Row;
		int Number = 200 + Below(Game, 50, 2500);
		for (unsigned Index = 0; Index < 5; ++Index) { Row.push_back(Number); Number += 3 + Below(Game, 51 + Index, 900); }
		Out.Answer = Below(Game, 60, 5);
		Out.Title = "Shelve the books";
		Out.Prompt = "Where does " + CallNumber(Row[static_cast<size_t>(Out.Answer)]) + " go?";
		Row.erase(Row.begin() + Out.Answer);
		Out.Options.push_back("Before " + CallNumber(Row[0]));
		for (size_t Index = 0; Index + 1 < Row.size(); ++Index) { Out.Options.push_back(CallNumber(Row[Index]) + " to " + CallNumber(Row[Index + 1])); }
		Out.Options.push_back("After " + CallNumber(Row.back()));
		break;
	}
	case GameKind::Mop:
		Out.Title = "Mop the hall";
		Out.Prompt = "Clean every spot before the bucket runs dry.";
		break;
	case GameKind::Trays:
	{
		// One list to remember for the whole game, so nothing here may depend on the round but the question.
		const MiniGame Whole{Game.Kind, Game.Seed};
		const std::vector<int> Food = Mixed(Whole, 70, 5), Asked = Mixed(Whole, 80, 4);
		std::vector<int> Rooms;
		int Room = 101 + Below(Whole, 90, 6);
		for (unsigned Index = 0; Index < 4; ++Index) { Rooms.push_back(Room); Room += 1 + Below(Whole, 91 + Index, 5); }
		for (size_t Index = 0; Index < 4; ++Index) { Out.Memo += (Index ? "\n" : "") + std::string("Room ") + std::to_string(Rooms[Index]) + ": " + Meals[Food[Index]]; }
		const size_t Now = static_cast<size_t>(Asked[static_cast<size_t>(Game.Round % 4)]);
		Out.Title = "Deliver the trays";
		Out.Prompt = "Which tray goes to room " + std::to_string(Rooms[Now]) + "?";
		for (const char* Name : Meals) { Out.Options.push_back(Name); }
		Out.Answer = Food[Now];
		break;
	}
	case GameKind::Pour:
		Out.Title = "Pour the castings";
		Out.Prompt = "Stop the pour inside the line.";
		Out.Help = "Too little leaves a gap. Too much spills.";
		break;
	default:
	{
		const int Cost = 400 + 25 * Below(Game, 100, 60), Paid = Cost < 1000 ? 1000 : 2000;
		const int Right = Paid - Cost;
		std::vector<int> Wrong = {Right + 100, Right - 25, Right + 25};
		if (Right >= 200) { Wrong[0] = Below(Game, 101, 2) ? Right - 100 : Right + 100; }
		if (Wrong[1] <= 0) { Wrong[1] = Right + 50; }
		Wrong.push_back(Right);
		const std::vector<int> Order = Mixed(Game, 102, 4);
		Out.Title = "Work the counter";
		Out.Prompt = "Shoes and a lane come to " + Price(Cost) + ". They hand you " + Price(Paid) + ". How much back?";
		for (int Index = 0; Index < 4; ++Index)
		{
			Out.Options.push_back(Price(Wrong[static_cast<size_t>(Order[static_cast<size_t>(Index)])]));
			if (Order[static_cast<size_t>(Index)] == 3) { Out.Answer = Index; }
		}
		break;
	}
	}
	return Out;
}

GameMove BestMove(const MiniGame& Game)
{
	GameMove Out;
	switch (StyleOf(Game.Kind))
	{
	case GameStyle::Dial: Out.Value = DialTarget(Game); break;
	case GameStyle::Pick: Out.Choice = BoardOf(Game).Answer; break;
	case GameStyle::Meter:
		for (float Time = 0.f; Time < 20.f; Time += 0.01f)
		{
			if (std::fabs(MeterAt(Game, Time) - Center(Game)) < 0.012f) { Out.Value = Time; break; }
		}
		break;
	default:
	{
		const int To = Nearest(Game.At, Game.Dirty);
		const int Across = To % MopWide - Game.At % MopWide;
		Out.Choice = To < 0 ? 0 : Across > 0 ? 1 : Across < 0 ? 3 : To > Game.At ? 2 : 0;
	}
	}
	return Out;
}

const MiniGame* Sim::GameOf(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	return Human && Human->Game.Active && Human->Asleep == 0 && !InCustody(PlayerId) ? &Human->Game : nullptr;
}

void Sim::BeginGame(Player& Who, GameKind Kind, const Nearby& Here, int Rounds)
{
	const auto Trait = [&Who](Base What) { return (Who.Traits[static_cast<int>(What)] - 1) / 2; };
	MiniGame Fresh;
	Fresh.Kind = Kind;
	Fresh.Seed = static_cast<unsigned>(Roll() * 16777215.f);
	Fresh.Number = Who.Game.Number + 1;
	Fresh.Active = true;
	Fresh.Rounds = Rounds;
	Fresh.Who = Here.Who;
	Fresh.House = Here.House;
	Fresh.Item = Here.Item;
	Fresh.Stash = Here.Stash;
	Fresh.StashOf = Here.StashOf;
	if (IsWork(Kind)) { Fresh.Skill = SkillLevel(Who.Id, Skill::Work); Fresh.MaxMisses = 1000; }
	else if (Kind == GameKind::Pocket) { Fresh.Skill = SkillLevel(Who.Id, Skill::Sneaking) + Trait(Base::Quickness); Fresh.MaxMisses = 1; }
	else
	{
		Fresh.Skill = SkillLevel(Who.Id, Skill::Streetwise) + Trait(Base::Smarts) + (Has(Who.Id, Perk::LocksAndWires) ? 3 : 0);
		Fresh.MaxMisses = Kind == GameKind::Lock ? 3 + 2 * Rounds : Kind == GameKind::Safe ? 2 : 1;
	}
	if (Kind == GameKind::Mop)
	{
		Fresh.At = MopWide * (MopTall / 2);
		for (int Tile : Mixed(Fresh, 110, MopWide * MopTall)) { if (Tile != Fresh.At && CountOf(Fresh.Dirty) < 8) { Fresh.Dirty |= 1u << Tile; } }
		// Enough water for a sensible route and a little more.
		int At = Fresh.At;
		for (unsigned Left = Fresh.Dirty; Left;) { const int Next = Nearest(At, Left); Fresh.Moves += Steps(At, Next); Left &= ~(1u << Next); At = Next; }
		Fresh.Moves += 1 + Fresh.Skill / 2;
	}
	Who.Game = Fresh;
}

std::string Sim::PlayMove(PersonId PlayerId, const Nearby& Here, const GameMove& Move)
{
	if (!GameOf(PlayerId) || !std::isfinite(Move.Value)) { return std::string(); }
	Player& Who = *FindPlayer(PlayerId);
	MiniGame& Game = Who.Game;
	++Game.Turn;
	float Worth = 0.f;
	switch (StyleOf(Game.Kind))
	{
	case GameStyle::Dial:
		Game.Feel = DialFeel(Game, Move.Value);
		Worth = std::fabs(Move.Value - DialTarget(Game)) <= DialSlack(Game) ? 1.f : 0.f;
		break;
	case GameStyle::Pick:
		Worth = Move.Choice != BoardOf(Game).Answer ? 0.f : IsWork(Game.Kind) && Move.Value > 10.f ? 0.75f : 1.f; // slow and right still counts
		break;
	case GameStyle::Meter:
	{
		const float Off = std::fabs(MeterAt(Game, std::max(0.f, Move.Value)) - Center(Game));
		Worth = Off <= HalfBand(Game) ? 1.f : Game.Kind == GameKind::Pour && Off <= 2.5f * HalfBand(Game) ? 0.5f : 0.f;
		break;
	}
	default:
	{
		const int To = StepTo(Game.At, Move.Choice);
		if (To == Game.At) { return std::string(); } // a wall costs nothing
		Game.At = To;
		--Game.Moves;
		Game.Good = ((Game.Dirty >> To) & 1u) != 0;
		if (Game.Good) { Game.Dirty &= ~(1u << To); Game.Points += 1.f / 8.f; }
		return Game.Dirty == 0 || Game.Moves <= 0 ? EndGame(Who, Here, true, Game.Points) : std::string();
	}
	}
	Game.Good = Worth > 0.f;
	Game.Points += Worth;
	if (!Game.Good) { ++Game.Misses; }
	if (Game.Misses > Game.MaxMisses) { return EndGame(Who, Here, false, 0.f); }
	if (Game.Good || IsWork(Game.Kind)) { ++Game.Round; }
	return Game.Round >= Game.Rounds ? EndGame(Who, Here, true, Game.Points / static_cast<float>(Game.Rounds)) : std::string();
}

// For anyone who would rather not play: the character's own skill settles it.
std::string Sim::SkillDecides(Player& Who, const Nearby& Here)
{
	const float Skilled = static_cast<float>(Who.Game.Skill);
	if (IsWork(Who.Game.Kind)) { return EndGame(Who, Here, true, std::min(0.9f, 0.35f + 0.05f * Skilled)); }
	return EndGame(Who, Here, Roll() < std::min(0.9f, 0.3f + 0.06f * Skilled), 1.f);
}

std::string Sim::EndGame(Player& Who, const Nearby& Here, bool bWon, float Quality)
{
	Who.Game.Active = false;
	Who.Game.Won = bWon;
	const MiniGame Done = Who.Game; // a copy: what follows can start the next one
	// Somebody pushed you away, or you were moved, before you were done.
	const bool bSamePlace = Done.House == Here.House && Done.Stash == Here.Stash && Done.Item == Here.Item && (Done.Kind != GameKind::Pocket || Done.Who == Here.Who);
	if (!IsWork(Done.Kind) && !bSamePlace) { Who.Game.Won = false; return "You lost your chance."; }
	switch (Done.Kind)
	{
	case GameKind::Lock: return Done.Stash >= 0 ? OpenStash(Who, Here, bWon) : bWon ? BreakIn(Who, Here, false) : JamDoor(Who, Here);
	case GameKind::Safe: return bWon ? TakeItem(Who, Done.Item, true) : LockSafe(Who);
	case GameKind::Wires:
		if (Who.Panel == 0) { return "Too late. They already called."; }
		Who.Panel = 0;
		Practise(Who.Id, Skill::Streetwise, 10);
		if (bWon) { Who.AlarmHour = 0; return "The siren dies. Quiet again."; }
		Who.AlarmHour = std::min(Who.AlarmHour, Clock + 1);
		return "Wrong wire. Now the police know it's real.";
	case GameKind::Pocket: return LiftPocket(Who, Here, bWon);
	default: break;
	}
	if (Who.Employer < 0) { return std::string(); }
	const int Bonus = static_cast<int>(static_cast<float>(Wage(Who.Id)) * Quality * 0.75f + 0.5f);
	Who.Stashed += Bonus;
	Practise(Who.Id, Skill::Work, 2 + static_cast<int>(6.f * Quality));
	return (Quality >= 0.9f ? "Great work. " : Quality >= 0.5f ? "Good enough. " : "Sloppy. ") + (Bonus > 0 ? "You earn $" + std::to_string(Bonus) + " extra." : std::string("Nothing extra for that."));
}

void Sim::StartTask(Player& Who, const Nearby& Here)
{
	// In the order of Workplaces().
	static const GameKind Tasks[] = {GameKind::Shelves, GameKind::Books, GameKind::Mop, GameKind::Trays, GameKind::Pour, GameKind::Change};
	const GameKind Kind = Tasks[Who.Employer];
	Who.LastTask = Clock;
	BeginGame(Who, Kind, Here, Kind == GameKind::Mop ? 1 : Kind == GameKind::Shelves ? 6 : Kind == GameKind::Pour ? 3 : 4);
}
}
