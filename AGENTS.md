# Notes for AI coding agents

Read `docs/DESIGN.md` for what the game is meant to be. Read this for how the code works.

## Layout

| Path | Holds |
| --- | --- |
| `Source/CrimeTown/Core` | The NPC brain. Plain C++17, no Unreal includes, no exceptions. `TownSim` holds memory, gossip and saving; `TownDeals` skills, jobs from townspeople and crew; `TownLaw` courts; `TownInside` jail and prison; `TownLife` love and family, and `Sim::Choices` and `Sim::Do`, which hand everything to the right file; `TownMood` feelings, mood, wants, fears and weather; `TownHome` food, sleep, shops, bills and furniture; `TownWork` legal jobs and prices; `TownSchool` college; `TownBody` what a hit does to a body and how it heals, with nothing about the town in it; `TownClinic` who gets hurt, first aid, the hospital; `TownFarm` farms you rent; `TownGround` trees, digging and lumber; `TownProperty` buying, fixing, building and selling houses; `TownCareers` bagging, extortion and contracts; `TownStreet` drugs, who lives in a house and kidnapping; `TownPool` the lists people are rolled from (traits, interests, jobs, goals, names, builds) and the dice; `TownWishes` what they want day to day, goals that come true, who moves in and out, and which strangers are kept in memory; `TownHouse` being inside a house; `TownUnrest` the war tax, the protests, the troops and what players do about them; `TownPerks` the skill tree and what the screens show; `TownLoot` what is in containers, the bag and selling; `TownGames` the seven kinds of mini-game, and `TownTasks` what each one stands for; `TownDice` numbers worked out from a number; `TownMind` understands what the player says and answers; `TownVoices` lines written for the starter town |
| `Source/CrimeTown/AI` | The only code that calls the online AI |
| `Source/CrimeTown/World` | Clock, sky and streetlights, game master hookup, saving, the town, loot, exit. `TownLand` shows cut trees and dug ground, `TownLots` the lots you can build on, `TownBarricades` what stands across the roads during the unrest, `TownInterior` rooms |
| `Source/CrimeTown/NPC`, `Player`, `UI` | Bodies, controls, screens. `TownFigure` builds a person from shapes to match their build; `ATownGameMode::FillStreets` is the spawner; `ATownHud` opens and closes every screen; `STownBody` draws the figure with your injuries; `TownStyle` holds the colors, fonts and shared widgets; `TownShots` photographs each screen when the game starts with `-TownShots` |
| `Art` | Scripts that make the textures and models, the exported kit, and previews |
| `Tests` | Tests for `Core`; run them after every change there. `Talk.cpp` lets you talk to people in a terminal |

## Rules to keep

- **Real town, invented people.** The streets, buildings, roofs and trees copy Antigo's, but residents and crimes are made up. Never name a real business or person.
- **Signs stay blank.** Copy a business's colors and design, but put no name on it, real or made up, until the project owner decides on the text.
- Measure only from the sources in `Art/README.md`. Google's terms don't allow copying from Street View or its aerial photos.
- `CityKitLayout.inl`, `CityKitHouses.inl` and `CityKitSolid.inl` are generated. Change `Art/Source`, not them.
- **The unrest blames decisions, not people.** Townspeople are angry at what the government does and at made-up officials. No line, news item or mini-game blames a people or a religion, uses a real official's name, or makes Jewish people, or anybody else because of who they are, the villain.
- **Children are never NPCs.** They live in `Player::Children`, out of reach of every crime and romance action. Everyone in `Sim::Npcs()` is an adult.
- **NPCs only know their own memories.** `Sim::Truth()` is for the game master. Never put it in an NPC prompt.
- **The game decides outcomes.** AI text never changes money, damage or deaths. The AI returns words and one of four tones; anything else is ignored.
- **The host is in charge.** Solo play is a one-player LAN match. Clients ask through `Server...` functions, and the host checks distance and timing.
- **Never wait on the AI.** Every AI call must have an offline fallback. In talk, `HearLine` always decides the answer first and an AI only rewords it.
- **Never commit or log an API key.**
- The save format lives in `Sim::Save` and `Sim::Load`. Change both together and keep the round-trip test passing.
- Perks, workplaces, things, furniture, wants, moments and everything in `TownPool` are saved by number. Add new ones without moving the old ones.
- Unreal treats a local variable that reuses a class member's name (such as `Owner`) as an error.

## Check your work

Run the three commands under "Test the brain" in `README.md`. They don't build the Unreal code: if you couldn't build that, say so.
