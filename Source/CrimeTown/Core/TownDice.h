// Numbers for a mini-game, worked out from its seed and round, so both sides of a network game see the same thing.
#pragma once
#include "TownTypes.h"
#include <utility>

namespace Town
{
namespace Luck
{
// Turns a few numbers into one that looks random and never changes.
inline unsigned Scramble(int First, int Second, unsigned Salt)
{
	unsigned Value = static_cast<unsigned>(First) * 2654435761u + static_cast<unsigned>(Second) * 40503u + Salt * 65537u + 977u;
	Value ^= Value >> 15; Value *= 2246822519u; Value ^= Value >> 13; Value *= 3266489917u; Value ^= Value >> 16;
	return Value;
}
inline unsigned Dice(const MiniGame& Game, unsigned Salt) { return Scramble(static_cast<int>(Game.Seed), Game.Round, Salt); }
inline int Below(const MiniGame& Game, unsigned Salt, int Count) { return static_cast<int>(Dice(Game, Salt) % static_cast<unsigned>(Count)); }
inline float Part(const MiniGame& Game, unsigned Salt) { return static_cast<float>(Dice(Game, Salt) % 1000u) / 1000.f; }

// The numbers 0 to Count - 1 in a mixed-up order.
inline std::vector<int> Mixed(const MiniGame& Game, unsigned Salt, int Count)
{
	std::vector<int> Out;
	for (int Index = 0; Index < Count; ++Index) { Out.push_back(Index); }
	for (int Index = Count - 1; Index > 0; --Index) { std::swap(Out[static_cast<size_t>(Index)], Out[static_cast<size_t>(Below(Game, Salt + static_cast<unsigned>(Index), Index + 1))]); }
	return Out;
}
// The same for the whole game, whatever the round is.
inline MiniGame Whole(const MiniGame& Game) { MiniGame Out(Game.What, Game.Seed); Out.Subject = Game.Subject; return Out; }
}
}
