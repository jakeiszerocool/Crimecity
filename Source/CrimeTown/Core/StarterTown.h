#pragma once
#include "TownSim.h"
#include <initializer_list>

namespace Town
{
// The people downtown on the first day.
void BuildStarterTown(Sim& World);
// Shopkeepers, regulars and everybody else with a name and a job. Adds only who is missing, so it can also update a loaded town. See Townsfolk.cpp.
void AddTownsfolk(Sim& World);
// Their traits, what they love and how they're built.
void Nature(Sim& World, PersonId Id, std::initializer_list<Quirk> Quirks, std::initializer_list<const char*> Loves, const Physique& Looks);
}
