# Roadmap

For every AI model or person working on this repo. [AGENTS.md](../AGENTS.md) says how the code works, [DESIGN.md](DESIGN.md) says what the game is, and this file says what to do next and in what order.

Where this differs from "Build order" in DESIGN.md, follow this one.

It comes from a review of `main` at `fe51a82` and pull requests 20 to 25, on 2026-12-27. The order is a recommendation. Whatever the project owner asks for comes first; when it changes the order, change this file in the same pull request.

## Where we're going

One town, the real one, where you turn 18 and can live any life: a factory job, a farm, building houses, dealing, contracts, or several at once. Needs push you, work is done with your hands, and straight and criminal lives are equally deep. People remember what you did. Realism decides ties.

The rules for this are mostly written. What's missing is a game somebody has played for an evening. So the direction for now is **fewer new systems, and more of the ones we have made real in the world**.

## What the review found

**Keep doing this**

- `Core` has no Unreal in it, so the rules can be tested in seconds. The tests pass, also with the memory and undefined-behavior checkers on, and cover 85 to 100% of the lines in each large file measured.
- `Sim::Do` checks every action against `Sim::Choices` again, so a client can't invent one.
- The game decides outcomes and the AI only rewords them. It has a spending cap, and keys are never logged.
- The online check compiles Unreal, imports the city, plays the game and can take pictures.

**Fix this**

| Problem | Evidence | Step |
| --- | --- | --- |
| Models build side by side and collide | PRs 22 and 24 conflict in 8 files, because every feature edits the same few | 1, 3 |
| Features outrun play | About 17 pull requests in two days. DESIGN.md's step 3, "play it, and fix what isn't fun", hasn't happened | 2 |
| One wrong line in a save throws the town away | `Sim::Load` rejects the whole file, the game starts a new town, and there is no upgrade path | 3 |
| The save keeps growing | In a made-up very busy life it reached 3.2 MB and 29 ms after 60 days. It is written on the game thread every game hour, so that is a visible hitch. The hourly rules took 1 ms and are fine | 3 |
| No packaged build has been tried | Only `UI` is listed for packaging, and `/Game/CityKit` is found by name while the game runs, so a packaged town may come out as cubes. Not tested | 4 |
| There is no sound | No code plays any, and `Content/Audio` is empty | 5 |
| Work happens in a panel | Job steps open a mini-game anywhere within reach of the workplace, up to 120 m from its middle | 6 |
| The old game shows through | See "Small fixes" | 3 |

## The order

Finish a step before starting the next, unless a step says it can run alongside.

### 1. Land what's open

Merge in this order: **20, 21, 23, 25, 22, then 24.**

- 20, 21, 22, 23 and 25 were merged together as a trial. The only conflict was one paragraph in `docs/DESIGN.md`, between 21 and 22: keep both. Core built and its tests passed on 20 to 23 together. The combination has not been built in Unreal.
- 21 makes saves from `main` unreadable, so say so before merging it.
- 24 has to be reworked on top of 22, by whoever owns it:
  - 22 replaced the hourly loop with `LiveAnHour`, `SettlePlans` and `Mingle`, so 24's `IsLaw` checks move there.
  - `Topic` needs the new entries of both.
  - `ForgetHousehold` clears both `HourPlans` and `Sway`.
  - 22 replaced `SpotFor`, so soldiers need their own placement.
- After the last merge, run the Unreal check on `main`, then one rebuild and one city import on the PC.
- Issues 18 and 19 look fixed on `main`. Check them against the code, then close them.

**Done when** no feature pull request is open, `main` passes both checks, and it runs on the owner's PC.

### 2. Play it

The owner plays one evening each way: a week with a straight job, and a week of crime. Until then, no new systems. Models prepare by making it easy:

- a short list of things to try, and a console command to reach each one
- one place to write down what was boring, confusing or broken
- fixes from that list before anything else

**Done when** the list exists and its worst five items are fixed.

### 3. Make room for several models

Small pull requests, one at a time, with nothing else touching `Core` meanwhile. None of them changes how the game plays.

1. **Saves that survive.** Name each field instead of counting them, give missing ones a default, and skip unknown lines with a warning. Add an old save to `Tests` and check that it still loads. Then write the file off the game thread.
2. **One helper header.** Dollar text is written about 15 times under different names (`Cash`, `Bill`, `Bucks`...), and adding a choice about 14 times. Put them in `TownText.h`.
3. **One table of places.** The courthouse, motel and hospital are coordinates and list positions repeated across `Core`, `World` and `Player`. Look them up by name.
4. **Split the shared files.** One test file per feature instead of one 2,300-line `main()`. Let CMake find the source files. Then let each feature own its choices, actions, hourly update and saved fields, so adding one doesn't edit `TownSim.h` and the switch in `TownLife.cpp`. Move one small feature first (`TownFarm`) to prove the shape.
5. **Forget old news.** Limit the event log and old memories. `Arrest` finds an event by its position in the log, so that has to change first.

**Done when** a new feature touches its own files, one line that registers it, and its docs.

### 4. A build that runs without the editor

Package it for Windows, list the city kit and maps for packaging, and start it on the PC. Add a settings page: volume, mouse speed, graphics. Pick one Unreal version: the project file and online check say 5.8, the PC has 5.9.

**Done when** the owner starts the game from an icon and the town looks as it does in the editor.

### 5. Make it feel like a place

These can run alongside each other, and alongside steps 3 and 4 when they stay out of `Core`.

- **People.** MetaHumans for the main ten and the player, lighter people for the crowd. This is on the PC and not in the repo. Push the code that swaps the bodies, with the simple shapes as the fallback when the art isn't there. `UTownFigure` is the one place to swap: keep `Show`, `Walk` and `IsBuilt`. Fab files stay out of the repo.
- **Sound.** Footsteps, doors, weather, traffic, workplaces, and a sound for each mini-game. Only sounds we made or may share.
- **Interiors.** Houses and owner-built homes are still plain boxes. Use the art kit.
- **Speed.** The PC ran `main` at 57 to 90 frames a second. 60 full MetaHumans took an empty street from 91 to 45. Measure after each merge, with a full street.

### 6. Work at the real thing

Move each job step to its machine: walk to the furnace, use it, carry the mold. Measured spots for the walk-in buildings are in the project folder under `city/work_spots.md`; copy them into the places table from step 3. Do one job from start to finish and have it played before doing the rest. Then do the same for crime: the scale on your table, the car you're breaking into.

### 7. Driving

Your truck, trailer and getaway, in place of $6 rides. The city is far too wide to walk, so jobs, farms, deliveries and escapes all wait on this. Roads come from the same surveys as the town.

### 8. Something to spend money on

Money piles up with too little to do with it. In this order: get a home, fill it, be able to lose it, run a business with staff and stock, and always have a next step in the journal. Balance it from the notes in step 2, not from guesses.

### 9. The rest of the city, then other players

- Keep hand-building, block by block. It can run alongside everything. Signs stay blank.
- The town is one compiled table of about 100,000 lines, so every art change means a recompile and a full import. Load it as data, and in pieces, before adding much more.
- Co-op: test two players, and give guests an identity that lasts. The AI game master and 3v3 come after that.

## Small fixes

Good first tasks. One pull request for all of them is fine.

- `TownTalk.cpp` tells the AI it is "in a crime game". It's a life sim now.
- `TownDeals.cpp` still says "Get it out of town to keep it safe", from the first version of the game.
- The way out of town (`ATownExit`) still banks your cash. The bank does that now. Ask the owner whether to keep it.
- `CrimeTown.uproject` still says "Loot, get out, and live with what the town remembers."
- `LandChoices` offers "Bury what you're carrying" when all you carry is your shovel, because the shovel counts. It leaves an empty bag in the ground.
- `ATownTestBlock` is the whole town. Give it a name that says so.
- The boss is found by the name "Marcus Bell". Use a role.

## How to work

1. **Look first.** Read this file, the open pull requests and the project's threads. If somebody has the task, pick another.
2. **One model in `Core` at a time**, until step 3 is done. Art, sound, UI and docs can go side by side.
3. **One thing per pull request**, small enough to read. Aim for under 500 lines, not counting art and generated files.
4. **Start from the newest `main`.** Don't build on somebody else's open branch. If you must, say so in the first line.
5. **At most three open feature pull requests.** At three, help land one instead of starting a fourth.
6. **Say what you decided for the owner**, so it can be changed. Ask before a choice that changes what the game is.
7. **Say what you didn't test.** "It compiles" is not "I played it".
8. **Unreal on the owner's PC:** ask first, one copy at a time.
9. **Update this file** when you finish a step, find it was wrong, or the owner changes direction.

### Done means

- `Core` tests pass, with a test for the new rule.
- The online check named `unreal` passes, if anything under `Source`, `Config` or `Art/Export` changed. The `brain` checks don't compile Unreal.
- Saves from `main` still load, or the pull request says in its first line that they don't.
- You can find and do the new thing in the game, not only in a test.
- A picture, if it changes what you see.
- README, DESIGN.md and this file still tell the truth.
