# Crimecity

A cops and robbers game in Unreal Engine 5. You rob places, get out with the loot, and build up a home base in a town where every NPC remembers what you did.

The code still uses the working title `CrimeTown` for its files and folders.

**Status: very early.** The NPC brain is tested. The Unreal code has not been compiled yet, so expect some build errors on the first try.

## What's here

- 10 townspeople with their own personality, needs, goals, opinions and memories
- News that spreads only when someone who knows it meets someone else
- One store to rob, cops, arrests, and a way out that makes the loot yours
- Typed conversations through an online AI, with pre-written lines when it's off
- A simple rule-based game master: revenge, police crackdowns, job offers
- Placeholder cubes and cylinders for all art

Not built yet: the home plot, motel and sales center maps, base building, driving, co-op testing, 3v3, real art, and an AI-driven game master. See [the design](docs/DESIGN.md).

## Run it (Windows)

1. Install Unreal Engine 5.8, and Visual Studio 2022 with **Game development with C++**.
2. Right-click `CrimeTown.uproject` and choose **Generate Visual Studio project files**.
3. Double-click `CrimeTown.uproject` and say yes to building the missing modules.
4. Press **Play**. The game builds its own test street, so an empty map is fine.

| Key | Does |
| --- | --- |
| WASD, mouse, Space | Move, look, jump |
| E | Talk to the nearest person |
| F | Grab the cash |
| Left click | Punch |

Reach the **WAY OUT** sign to bank what you're carrying. To start the town over, delete `Saved/Town`.

## Turn on the AI

Without a key, NPCs use pre-written lines. To use the online AI, put your key in `Saved/AI/key.txt`, or in an environment variable called `CRIMETOWN_AI_KEY`. **Never commit a key.**

- Spending stops at $5 a month by default. Put another number in `Saved/AI/monthly_cap.txt` to change it. The count is an estimate, so set a limit with your AI provider too.
- What you type to NPCs is sent to the AI service.
- The service, model and prices are in `Config/DefaultGame.ini`. `Service=OpenAiStyle` works with OpenAI-style services and local servers.

## Test the brain (no Unreal needed)

```
cmake -S Tests -B Tests/build
cmake --build Tests/build --config Release
ctest --test-dir Tests/build -C Release --output-on-failure
```

## Help out

People and AI coding agents are both welcome: see [CONTRIBUTING.md](CONTRIBUTING.md) and [AGENTS.md](AGENTS.md).

## License

[MIT](LICENSE): use it, change it, share it, even in something you sell. Just keep the license notice. Unreal Engine is separate and has its own terms from Epic.
