#pragma once

class ATownHud;

// Started with -TownShots, the game opens every screen by itself, saves a picture of each to Saved/TownShots, and quits.
// With -TownMonkey as well, it then tries choices at random all over town before it quits. The online Unreal check runs both.
// For looking at the interface where nobody can play. Does nothing otherwise.
void StartTownShots(ATownHud* Hud);
