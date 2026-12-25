# Notes for AI coding agents

Read `docs/DESIGN.md` for what the game is meant to be. Read this for how the code works.

## Layout

| Path | Holds |
| --- | --- |
| `Source/CrimeTown/Core` | The NPC brain. Plain C++17, no Unreal includes, no exceptions |
| `Source/CrimeTown/AI` | The only code that calls the online AI |
| `Source/CrimeTown/World` | Clock, game master hookup, saving, test street, loot, exit |
| `Source/CrimeTown/NPC`, `Player`, `UI` | Bodies, controls, chat box, on-screen text |
| `Tests` | Tests for `Core`; run them after every change there |

## Rules to keep

- **NPCs only know their own memories.** `Sim::Truth()` is for the game master. Never put it in an NPC prompt.
- **The game decides outcomes.** AI text never changes money, damage or deaths. The AI returns words and one of four tones; anything else is ignored.
- **The host is in charge.** Solo play is a one-player LAN match. Clients ask through `Server...` functions, and the host checks distance and timing.
- **Never wait on the AI.** Every AI call must have an offline fallback.
- **Never commit or log an API key.**
- The save format lives in `Sim::Save` and `Sim::Load`. Change both together and keep the round-trip test passing.
- Unreal treats a local variable that reuses a class member's name (such as `Owner`) as an error.

## Check your work

Run the three commands under "Test the brain" in `README.md`. They don't build the Unreal code: if you couldn't build that, say so.
