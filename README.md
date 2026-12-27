# Crimecity

A life sim in Unreal Engine 5. You're 18 and just out of high school, in a town where every NPC remembers what you did. Punch a clock, go to college, run a farm, build houses, sell drugs, or a bit of everything.

**For adults.** The game has crime, drugs, violence and relationships. Everybody in it is an adult except the children you can raise, who can't be harmed. Intimate scenes happen off screen.

The code still uses the working title `CrimeTown` for its files and folders.

![5th Avenue](Art/Previews/main_street.jpg)

*Blender render of the art kit, not a game screenshot.*

**Status: very early.** The rules are tested. The Unreal code compiles on Linux, but nobody has played it yet.

## What's here

- 44 townspeople with a past, a secret, goals that can come true, opinions and memories
- **Everybody else, rolled from a pool:** the people in 4,000 houses each get a name, a build, a job, two to four of 45 traits, a few of 64 interests, something they want today and a goal for life. They fill the streets around you, make friends, marry, move away and get replaced ([how it works](docs/DESIGN.md#the-people))
- **Days of their own:** those 44 have shifts, meals, favorite places, days off and a bed, and everybody rolled from the pool keeps the hours of their job, goes home, and comes to 5th Avenue to eat and shop. Shops only open when somebody is there to run them, and scared people stay in. Everybody walks where they're going
- **You:** points to hand out at the start, and skills that improve by doing: fighting, sneaking, charisma, endurance, work, streetwise
- **A skill tree:** every second skill level gives a point for one of 24 perks
- **A map of the town** you can zoom, and a small one on the screen that turns with you and shows your waypoint
- **Needs, moods and wants:** hunger, sleep, company, boredom, dirt, stress and cold, a mood with every reason listed, small wishes, one big dream, and fears you pick up on the way. Your parents give you two weeks
- **A body that breaks and heals:** skin, muscle, bones and organs in twelve body parts. Bandage it, stitch it, splint it, or pay the hospital ([how it works](docs/BODY.md))
- **15 jobs**, each with three hands-on steps that make something: castings, milk, boards, a closed case. What gets made moves prices around town
- **College:** tuition, classes and exams to become a police officer, paramedic, firefighter or attorney
- **Your own farm:** milk cows, raise steers or grow potatoes on rented land, before winter comes
- **The land:** cut any tree, plant new ones, have logs sawn into boards, dig holes, pile up earth, bury a bag
- **Houses:** buy a run-down one, fix it, live in it, rent it out or sell it, or build your own from the footing up
- **Love and family:** dating, marriage, pregnancy, adoption, children
- **Crime as a career:** weigh and bag drugs before you sell them, make people pay to be left alone, follow a target before a contract killing, burglary, robbery, kidnapping for ransom, blackmail, bribes and a crew
- **The law:** charges, bail, plea offers, jury trials, jail, prison and supervision, modeled on Wisconsin ([how it works](docs/LAW.md))
- **A town that has had enough:** months in, another war and a war tax bring marches, talk of revolution, and federal troops. Defend the town, work for the troops, talk both sides into a truce, or keep your head down ([how it works](docs/DESIGN.md#the-unrest))
- News that spreads only when someone who knows it meets someone else
- **Things to find:** trash cans, dumpsters, mailboxes, parked cars, lost wallets and pockets, all where they stand in town. What you find goes in a bag with limited room. Eat it, use it, or sell it to somebody who buys that sort of thing. Everything has a picture and is common, uncommon, rare or very rare, and the best things turn up in safes and nice houses
- **Mini-games** for 78 tasks, from picking a lock to milking a cow, played on 3D close-ups of the thing in front of you. Skills make them easier, and you can always let your character's skill decide instead
- One store to rob, cops, arrests, and a way out that makes the loot yours
- Conversations: type anything or pick a suggested line. People answer from what they saw, heard and feel, won't tell a stranger everything, and remember your name and what you told them. An AI can put it in better words, but none is needed
- A simple rule-based game master: revenge, police crackdowns, job offers
- A city modeled on Antigo, Wisconsin: two hand-built blocks of 5th Avenue, hand-built public buildings, and the rest of town from map data ([see it](Art/README.md)). People are put together from simple shapes, sized and dressed to match who they are
- **Houses you can go inside:** sneak in, force the door or get invited. People sleep, wake up, catch you and call the police, and you can only carry so much out
- **Shops you can walk into:** 21 on 5th Avenue, such as the diner, bank, jewelry store, bar and movie theater

Not built yet: interiors for public buildings, bending ground (holes and mounds are flat patches and blocks for now), driving, co-op testing, 3v3, character models, and an AI-driven game master. See [the design](docs/DESIGN.md).

## Run it (Windows)

1. Install Unreal Engine 5.8, and Visual Studio 2022 with **Game development with C++**.
2. Right-click `CrimeTown.uproject` and choose **Generate Visual Studio project files**.
3. Double-click `CrimeTown.uproject` and say yes to building the missing modules.
4. To bring in the art, choose **Tools > Execute Python Script** and pick `Content/Python/import_city_kit.py`.
5. Press **Play**. The game builds the town itself, so an empty map is fine.

| Key | Does |
| --- | --- |
| WASD, mouse, Space | Move, look, jump |
| E | Face the person or place in front of you, and see what you can say and do there |
| Q | Use the place when a person is standing in it |
| F | Grab the cash |
| Left click | Punch whatever part you aim at |
| Shift | Run |
| Tab or Esc | Pause menu: how you feel and why, what you want, and what you carry |
| T | While talking: say something in your own words |
| 1 to 9 | In a mini-game: pick an answer |
| B, K, M, J | Your body and injuries, skills, map (with rides), journal |

In the editor, Esc stops the game, so use Tab there.

Follow 5th Avenue east to the **US 45 - WAY OUT** sign to bank what you're carrying. To start the town over, delete `Saved/Town`. Towns saved by earlier versions can't be loaded; a copy is kept as `town.broken.txt`.

## Conversations and the AI

People can hold a conversation without any AI: the game works out what you mean and what they know, and answers in simple sentences. An AI makes them sound more natural. There are two ways.

**Free, on your own PC:** open [LM Studio](https://lmstudio.ai), load a model and turn its server on (Developer tab). The game finds it by itself, even while you're playing. Set the model's context length to 8192: left at its default, it can fill a 12 GB card and answer five to ten times slower. Llama 3.1 8B then takes about 5.5 GB next to Unreal and answers in about a second. If a reply loses a fact or names somebody it shouldn't, the game uses its own words instead. Settings are `LocalUrl` and `LocalModel` in `Config/DefaultGame.ini`.

**Online:** used first when there is a key. To use it, put your key in `Saved/AI/key.txt`, or in an environment variable called `CRIMETOWN_AI_KEY`. **Never commit a key.**

- Spending stops at $5 a month by default. Put another number in `Saved/AI/monthly_cap.txt` to change it. The count is an estimate, so set a limit with your AI provider too.
- What you type to NPCs is sent to the AI service.
- The service, model and prices are in `Config/DefaultGame.ini`. `Service=OpenAiStyle` works with OpenAI-style services and local servers.

## Test the brain (no Unreal needed)

```
cmake -S Tests -B Tests/build
cmake --build Tests/build --config Release
ctest --test-dir Tests/build -C Release --output-on-failure
```

To try a conversation in the terminal, run `Tests/build/talk "Joy Okafor"` (on Windows, `Tests\build\Release\talk.exe`). `talk --people 12` makes up the people of twelve houses and introduces them.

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
