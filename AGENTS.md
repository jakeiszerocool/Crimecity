# Notes for AI coding agents

Read `docs/DESIGN.md` for what the game is meant to be. Read this for how the code works.

## Layout

| Path | Holds |
| --- | --- |
| `Source/CrimeTown/Core` | The NPC brain. Plain C++17, no Unreal includes, no exceptions. `TownSim` holds memory, gossip and saving; `TownDeals` skills, jobs and crew; `TownLaw` courts; `TownInside` jail and prison; `TownLife` needs, work, love and family; `TownStreet` drugs, houses and kidnapping; `TownHouse` being inside a house; `TownPerks` the skill tree and what the screens show; `TownLoot` what is in containers, the bag and selling; `TownGames` mini-games; `TownMind` understands what the player says and answers; `TownVoices` lines written for the starter town |
| `Source/CrimeTown/AI` | The only code that calls the online AI |
| `Source/CrimeTown/World` | Clock, sky and streetlights, game master hookup, saving, the town, loot, exit |
| `Source/CrimeTown/NPC`, `Player`, `UI` | Bodies, controls, screens. `ATownHud` opens and closes every screen; `TownStyle` holds the colors, fonts and shared widgets; `TownShots` photographs each screen when the game starts with `-TownShots` |
| `Art` | Scripts that make the textures and models, the exported kit, and previews |
| `Tests` | Tests for `Core`; run them after every change there. `Talk.cpp` lets you talk to people in a terminal |

## Rules to keep

- **Real town, invented people.** The streets, buildings, roofs and trees copy Antigo's, but residents and crimes are made up. Never name a real business or person.
- **Signs stay blank.** Copy a business's colors and design, but put no name on it, real or made up, until the project owner decides on the text.
- Measure only from the sources in `Art/README.md`. Google's terms don't allow copying from Street View or its aerial photos.
- `CityKitLayout.inl`, `CityKitHouses.inl` and `CityKitSolid.inl` are generated. Change `Art/Source`, not them.
- **Children are never NPCs.** They live in `Player::Children`, out of reach of every crime and romance action. Everyone in `Sim::Npcs()` is an adult.
- **NPCs only know their own memories.** `Sim::Truth()` is for the game master. Never put it in an NPC prompt.
- **The game decides outcomes.** AI text never changes money, damage or deaths. The AI returns words and one of four tones; anything else is ignored.
- **The host is in charge.** Solo play is a one-player LAN match. Clients ask through `Server...` functions, and the host checks distance and timing.
- **Never wait on the AI.** Every AI call must have an offline fallback. In talk, `HearLine` always decides the answer first and an AI only rewords it.
- **Never commit or log an API key.**
- The save format lives in `Sim::Save` and `Sim::Load`. Change both together and keep the round-trip test passing.
- Perks are saved by number. Add new ones without moving the old ones.
- Unreal treats a local variable that reuses a class member's name (such as `Owner`) as an error.

## Check your work

Run the three commands under "Test the brain" in `README.md`. They don't build the Unreal code: if you couldn't build that, say so.
