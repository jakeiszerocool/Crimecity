#pragma once
#include "TownSim.h"

namespace Town
{
// The people downtown on the first day.
void BuildStarterTown(Sim& World);
// Shopkeepers, regulars and everybody else with a name and a job. Adds only who is missing, so it can also update a loaded town. See Townsfolk.cpp.
void AddTownsfolk(Sim& World);
}
