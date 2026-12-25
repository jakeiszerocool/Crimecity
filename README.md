# Crimecity

A cops and robbers game in Unreal Engine 5. You rob places, get out with the loot, and build up a home base in a town where every NPC remembers what you did.

The code still uses the working title `CrimeTown` for its files and folders.

![5th Avenue](Art/Previews/main_street.jpg)

*Blender render of the art kit, not a game screenshot.*

**Status: very early.** The NPC brain is tested. The Unreal code has not been compiled yet, so expect some build errors on the first try.

## What's here

- 10 townspeople with their own personality, needs, goals, opinions and memories
- News that spreads only when someone who knows it meets someone else
- One store to rob, cops, arrests, and a way out that makes the loot yours
- Typed conversations through an online AI, with pre-written lines when it's off
- A simple rule-based game master: revenge, police crackdowns, job offers
- A city modeled on Antigo, Wisconsin: two hand-built blocks of 5th Avenue, hand-built public buildings, and the rest of town from map data ([see it](Art/README.md)). People are still plain cylinders

Not built yet: the home plot, motel and sales center maps, base building, driving, co-op testing, 3v3, character models, and an AI-driven game master. See [the design](docs/DESIGN.md).

## Run it (Windows)

1. Install Unreal Engine 5.8, and Visual Studio 2022 with **Game development with C++**.
2. Right-click `CrimeTown.uproject` and choose **Generate Visual Studio project files**.
3. Double-click `CrimeTown.uproject` and say yes to building the missing modules.
4. To bring in the art, choose **Tools > Execute Python Script** and pick `Content/Python/import_city_kit.py`.
5. Press **Play**. The game builds the town itself, so an empty map is fine.

| Key | Does |
| --- | --- |
| WASD, mouse, Space | Move, look, jump |
| E | Talk to the nearest person |
| F | Grab the cash |
| Left click | Punch |

Follow 5th Avenue east to the **US 45 - WAY OUT** sign to bank what you're carrying. To start the town over, delete `Saved/Town`.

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

## Check the Unreal build online

The **Unreal check** on GitHub compiles the game and tries the art import in Epic's own Linux image. It needs one secret:

1. Link your GitHub account to your [Epic account](https://www.epicgames.com/account/connections) and accept the EpicGames invitation from GitHub.
2. Make a [classic token](https://github.com/settings/tokens/new?scopes=read:packages&description=Unreal%20image) with only `read:packages`.
3. Save it as the repository secret `UNREAL_IMAGE_TOKEN` under **Settings > Secrets and variables > Actions**.

It runs when the Unreal code or the art changes. A pass on Linux doesn't prove the Windows build works, and nobody plays the game in it.

## Help out

People and AI coding agents are both welcome: see [CONTRIBUTING.md](CONTRIBUTING.md) and [AGENTS.md](AGENTS.md).

## License

[MIT](LICENSE): use it, change it, share it, even in something you sell. Just keep the license notice. The town layout uses map data (c) [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), under the Open Database License: see [Art/README.md](Art/README.md#licenses). Unreal Engine is separate and has its own terms from Epic.
