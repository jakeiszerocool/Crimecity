// The mini-games you play while working or breaking the law. The rules live here and the screen only draws them,
// so the host can judge every move. Each round is worked out from the game's seed, so both sides see the same one.
#include "TownSim.h"
#include "TownDice.h"
#include <algorithm>
#include <cmath>

namespace Town
{
namespace
{
using Luck::Below;
using Luck::Mixed;
using Luck::Part;

GameKind KindOf(const MiniGame& Game) { return FactsOf(Game.What).Kind; }
float Center(const MiniGame& Game) { return KindOf(Game) == GameKind::Fill ? 0.6f + 0.28f * Part(Game, 3) : 0.3f + 0.4f * Part(Game, 3); }
float HalfBand(const MiniGame& Game)
{
	const float Skilled = static_cast<float>(Game.Skill);
	return KindOf(Game) == GameKind::Fill ? 0.035f + 0.004f * Skilled : 0.1f + 0.01f * Skilled;
}
float DialTarget(const MiniGame& Game) { return 0.05f + 0.9f * Part(Game, 5); }
float DialSlack(const MiniGame& Game)
{
	const float Skilled = static_cast<float>(Game.Skill);
	return KindOf(Game) == GameKind::Safe ? 0.02f + 0.002f * Skilled : 0.035f + 0.005f * Skilled;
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

GameStyle StyleOf(Task What)
{
	switch (FactsOf(What).Kind)
	{
	case GameKind::Lock: case GameKind::Safe: return GameStyle::Dial;
	case GameKind::Swing: case GameKind::Fill: return GameStyle::Meter;
	case GameKind::Floor: return GameStyle::Grid;
	default: return GameStyle::Pick;
	}
}

bool IsCrimeTask(Task What) { return FactsOf(What).Sort == TaskSort::Crime; }
bool IsAboutPerson(Task What) { return What == Task::LiftWallet || What == Task::ShakeDown || What == Task::FollowThem || What == Task::Strike || What == Task::FirstAid || What == Task::WinOver; }
bool IsAboutPerson(const MiniGame& Game) { return IsAboutPerson(Game.What) || Game.Subject >= FavorSubject; }

// Where the moving bar stands, 0..1. A pour only rises. Everything else wanders back and forth.
float MeterAt(const MiniGame& Game, float Seconds)
{
	if (KindOf(Game) == GameKind::Fill) { return std::min(1.f, std::max(0.f, Seconds - 0.6f) * (0.26f + 0.12f * Part(Game, 7))); }
	return 0.5f + 0.5f * std::sin(1.6f * Seconds + 6.28f * Part(Game, 8) + 0.6f * std::sin(0.7f * Seconds));
}
float MeterLow(const MiniGame& Game) { return Center(Game) - HalfBand(Game); }
float MeterHigh(const MiniGame& Game) { return Center(Game) + HalfBand(Game); }

// How strongly the dial or the pick gives at this spot, 0..1. A safe only clicks when you are nearly there.
float DialFeel(const MiniGame& Game, float Value) { return std::max(0.f, 1.f - std::fabs(Value - DialTarget(Game)) / (KindOf(Game) == GameKind::Safe ? 0.09f : 0.5f)); }

GameMove BestMove(const MiniGame& Game)
{
	GameMove Out;
	switch (StyleOf(Game.What))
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

void Sim::BeginGame(Player& Who, Task What, const Nearby& Here, int Subject, int Rounds)
{
	const TaskFacts& Facts = FactsOf(What);
	const auto Trait = [&Who](Base Of) { return (Who.Traits[static_cast<int>(Of)] - 1) / 2; };
	const auto Level = [&](Skill Of) { return SkillLevel(Who.Id, Of); };
	MiniGame Fresh;
	Fresh.What = What;
	Fresh.Subject = Subject;
	Fresh.Seed = static_cast<unsigned>(Roll() * 16777215.f);
	Fresh.Number = Who.Game.Number + 1;
	Fresh.Active = true;
	Fresh.Rounds = Rounds > 0 ? Rounds : Facts.Rounds;
	Fresh.MaxMisses = 1000;
	Fresh.Who = Here.Who;
	Fresh.House = Here.House;
	Fresh.Item = Here.Item;
	Fresh.Stash = Here.Stash;
	Fresh.StashOf = Here.StashOf;
	Fresh.Tree = Here.Tree;
	Fresh.Work = Here.Work;
	Fresh.Spot = Here.Spot;
	Fresh.Inside = Who.Inside;
	switch (What)
	{
	case Task::PickLock: case Task::CrackSafe: case Task::CutAlarm:
		Fresh.Skill = Level(Skill::Streetwise) + Trait(Base::Smarts) + (Has(Who.Id, Perk::LocksAndWires) ? 3 : 0);
		Fresh.MaxMisses = What == Task::PickLock ? 3 + 2 * Fresh.Rounds : What == Task::CrackSafe ? 2 : 1;
		break;
	case Task::LiftWallet: case Task::FollowThem: Fresh.Skill = Level(Skill::Sneaking) + Trait(Base::Quickness); Fresh.MaxMisses = 1; break;
	case Task::ShakeDown: Fresh.Skill = Level(Skill::Streetwise) + Trait(Base::Strength); Fresh.MaxMisses = 1; break;
	case Task::Strike: Fresh.Skill = (Level(Skill::Fighting) + Level(Skill::Sneaking)) / 2 + Trait(Base::Quickness); Fresh.MaxMisses = 1; break;
	case Task::BagUp: Fresh.Skill = Level(Skill::Streetwise) + (Owns(Who, Fixture::Scale) ? 5 : 0); break;
	case Task::Lesson: case Task::Exam: Fresh.Skill = 2 * Trait(Base::Smarts) + (Owns(Who, Fixture::Bookshelf) ? 2 : 0); break;
	case Task::Exercise: Fresh.Skill = Level(Skill::Endurance) + Trait(Base::Strength); break;
	case Task::WireRoom: case Task::FixPipes: case Task::HangCabinets: case Task::LayFloor: case Task::PaintWalls: case Task::DigFooting: case Task::PourSlab: case Task::RaiseFrame: case Task::ShingleRoof:
		Fresh.Skill = Level(Skill::Work) + (HasDegree(Who, Course::BuildingTrades) ? 4 : 0); break;
	case Task::StitchUp: case Task::SetBone: case Task::DigOut: case Task::FirstAid: Fresh.Skill = MedicSkill(Who); break;
	case Task::DigRecords: Fresh.Skill = 2 * Trait(Base::Smarts) + Level(Skill::Work) / 2; break;
	case Task::WinOver: case Task::Broker: Fresh.Skill = Level(Skill::Charisma) + (Has(Who.Id, Perk::GoodListener) ? 2 : 0); break;
	case Task::HoldLine: Fresh.Skill = (Level(Skill::Fighting) + Level(Skill::Endurance)) / 2 + Trait(Base::Toughness); break;
	case Task::CheckPapers: Fresh.Skill = Level(Skill::Streetwise) + Trait(Base::Smarts); break;
	case Task::CutPower: Fresh.Skill = Level(Skill::Sneaking) + Trait(Base::Quickness); Fresh.MaxMisses = 1; break;
	default: Fresh.Skill = Level(Skill::Work); break;
	}
	// Some people have eyes in the back of their head. Others wouldn't notice a parade.
	const Npc* Mark = What == Task::LiftWallet || What == Task::FollowThem ? FindNpc(Here.Who) : nullptr;
	if (Mark) { Fresh.Skill = std::max(0, Fresh.Skill - static_cast<int>(4.f * (LeanOf(*Mark, Bent::Notices) - 1.f))); }
	// It's hard to keep your hands steady when you're sick or overwhelmed.
	// Pain, a broken hand and a knock on the head don't help either.
	const int Hurts = PainOf(Who.Flesh, Clock) / 25 + static_cast<int>(5.f * (1.f - Handiness(Who.Flesh))) + static_cast<int>(6.f * (1.f - Clearness(Who.Flesh)));
	Fresh.Skill = std::max(0, Fresh.Skill - std::max(0, FeelingStage(Who.Stress) - 1) - (Clock < Who.SickUntil ? 1 : 0) - Hurts);
	if (Facts.Kind == GameKind::Floor)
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
	switch (StyleOf(Game.What))
	{
	case GameStyle::Dial:
		Game.Feel = DialFeel(Game, Move.Value);
		Worth = std::fabs(Move.Value - DialTarget(Game)) <= DialSlack(Game) ? 1.f : 0.f;
		break;
	case GameStyle::Pick:
		Worth = Move.Choice != BoardOf(Game).Answer ? 0.f : !IsCrimeTask(Game.What) && Move.Value > 10.f ? 0.75f : 1.f; // slow and right still counts
		break;
	case GameStyle::Meter:
	{
		const float Off = std::fabs(MeterAt(Game, std::max(0.f, Move.Value)) - Center(Game));
		Worth = Off <= HalfBand(Game) ? 1.f : KindOf(Game) == GameKind::Fill && Off <= 2.5f * HalfBand(Game) ? 0.5f : 0.f;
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
	if (Game.Good || KindOf(Game) == GameKind::Cards || !IsCrimeTask(Game.What)) { ++Game.Round; }
	return Game.Round >= Game.Rounds ? EndGame(Who, Here, true, Game.Points / static_cast<float>(Game.Rounds)) : std::string();
}

// For anyone who would rather not play: the character's own skill settles it.
std::string Sim::SkillDecides(Player& Who, const Nearby& Here)
{
	const float Skilled = static_cast<float>(Who.Game.Skill);
	if (!IsCrimeTask(Who.Game.What)) { return EndGame(Who, Here, true, std::min(0.9f, 0.35f + 0.05f * Skilled)); }
	return EndGame(Who, Here, Roll() < std::min(0.9f, 0.3f + 0.06f * Skilled), 1.f);
}

std::string Sim::EndGame(Player& Who, const Nearby& Here, bool bWon, float Quality)
{
	Who.Game.Active = false;
	Who.Game.Won = bWon;
	const MiniGame Done = Who.Game; // a copy: what follows can start the next one
	// Somebody pushed you away, or you were moved, before you were done. Only your own wounds go where you go.
	const bool bCrime = IsCrimeTask(Done.What), bPerson = IsAboutPerson(Done);
	const bool bOwnWound = Done.What == Task::StitchUp || Done.What == Task::SetBone || Done.What == Task::DigOut;
	const Npc* Mark = bPerson && Done.Who == Here.Who ? FindNpc(Here.Who) : nullptr;
	const bool bSamePlace = bCrime ? Done.House == Here.House && Done.Stash == Here.Stash && Done.Item == Here.Item
		: bPerson || bOwnWound || (Done.Inside == Who.Inside && Done.Work == Here.Work && Done.Spot == Here.Spot
			&& (Done.Subject != TreeSubject || Done.Tree == Here.Tree) && (Done.Subject < HouseSubject || Done.House == (Who.Inside >= 0 ? Who.Inside : Here.House)));
	if (!bSamePlace || (bPerson && (!Mark || !Mark->Alive))) { Who.Game.Won = false; return bCrime ? "You lost your chance." : "You left before it was done."; }
	const auto Hurting = [&](std::string Text) { Text += Mishap(Who, Done.What, Quality); PickUp(Who); return Text; }; // sloppy work can hurt you
	switch (Done.What)
	{
	case Task::PickLock: return Done.Stash >= 0 ? OpenStash(Who, Here, bWon) : bWon ? BreakIn(Who, Here, false) : JamDoor(Who, Here);
	case Task::CrackSafe: return bWon ? TakeItem(Who, Done.Item, true) : LockSafe(Who);
	case Task::CutAlarm:
		if (Who.Panel == 0) { return "Too late. They already called."; }
		Who.Panel = 0;
		Practise(Who.Id, Skill::Streetwise, 10);
		if (bWon) { Who.AlarmHour = 0; return "The siren dies. Quiet again."; }
		Who.AlarmHour = std::min(Who.AlarmHour, Clock + 1);
		return "Wrong wire. Now the police know it's real.";
	case Task::LiftWallet: return LiftPocket(Who, Here, bWon);
	case Task::ShakeDown: return ShookDown(Who, Here, bWon, Quality);
	case Task::FollowThem: return Followed(Who, Here, bWon);
	case Task::Strike: return Struck(Who, Here, bWon);
	case Task::BagUp: return Bagged(Who, Done.Subject, Quality);
	case Task::StitchUp: case Task::SetBone: case Task::DigOut: return Treated(Who, Done.What, Done.Subject, Quality);
	case Task::FirstAid: return FirstAided(Who, Done.Who, Quality);
	case Task::DigRecords: case Task::WinOver: case Task::FillSandbags: case Task::HoldLine: case Task::CheckPapers: case Task::CutPower: case Task::Broker: return UnrestDone(Who, Done, Here, bWon, Quality);
	case Task::Cook: Cooked(Who, Quality); return Hurting(Quality >= 0.75f ? "That smells good, and it tastes better." : Quality >= 0.4f ? "Edible. You've had worse." : "Half of it is black and the other half is raw. You eat it anyway.");
	case Task::Exercise: Trained(Who, Quality); return Hurting(Quality >= 0.75f ? "Your arms shake, in a good way." : "You call it early.");
	case Task::FixJunk: return FixedJunk(Who, Quality);
	case Task::Lesson: return Taught(Who, Quality);
	case Task::Exam: return Graded(Who, Quality);
	default: break;
	}
	// The same task can be paid work, your own farm, your own house or a tree in the woods. Subject says which.
	if (Done.Subject >= FavorSubject) { return Hurting(Favored(Who, Done.Who, Done.Subject - FavorSubject, Quality)); }
	if (Done.Subject >= FarmSubject && Done.Subject < FarmSubject + 100) { return Hurting(FarmWorked(Who, Done.Subject - FarmSubject, Quality)); }
	if (Done.Subject >= HouseSubject) { return Hurting(Repaired(Who, Done.House, Done.Subject - HouseSubject, Quality)); }
	if (Done.Subject == TreeSubject) { return Hurting(Felled(Who, Here, Done.Tree, Quality)); }
	return Hurting(Worked(Who, Quality));
}
}
