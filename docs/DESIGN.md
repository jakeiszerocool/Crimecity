# Design summary

**Idea:** a life sim where you can live any life the town has room for. You are 18 and just out of high school, in a copy of Antigo, Wisconsin. You need food, sleep, money, company and a place of your own. How you get them is up to you: work a shift, go to college, run a farm, fix up houses, sell drugs, or all of those in one week. Nothing honest or criminal is locked away from anybody.

Single-player first, built as a one-person LAN match so co-op and 3v3 can come later.

## The loop

1. **You need something.** Feelings build up by the hour, and small wishes show up on the screen.
2. **You do something real for it.** Every job, chore and crime is a few steps you do by hand.
3. **You bring something home.** Money, groceries, tools, furniture, stolen goods.
4. **It stays.** The house you painted, the tree you cut, the hole you dug and the people who remember you are still there after a save.
5. **That opens the next thing.** Tuition, a farm lease, a lot to build on, a customer who trusts you.

Losing sets you back and never ends the game: starve or get beaten unconscious and you wake up in the hospital with empty pockets and a bill, get arrested and the police keep what is in your pockets, miss five mortgage payments and the bank takes the house. The town goes on.

## Needs, mood and wants

The Sims and Project Zomboid do this best, in opposite ways. The Sims makes needs a rhythm and puts the fun in what a Sim *wants*. Zomboid shows how you feel in words that get stronger, and lets small problems feed each other. This takes both.

**Feelings:** hunger, tiredness, loneliness, boredom, dirt, stress and cold. Each stays off the screen until it matters, then gets a word, and a stronger one as it grows: *Peckish, Hungry, Very hungry, Starving*. Hunger and cold also wear your body down.

**Mood** is one number from 0 to 100, and the pause menu lists every reason behind it with its size: *A good meal +6, Lost your job -15*. It has one effect: you learn at 70, 85, 100, 110 or 125% speed.

**Wants:** one for your worst feeling right now, two for today, and one dream. They come from your life, so a farmer wants to finish chores and a dealer wants to sell bags. You can let go of any want, and dream of something else. A finished want lifts the mood, and a finished dream also gives a point for the skill tree.

**Fears** come from things that happened to you, like a night on the street or a stay in jail. They pass if it doesn't happen again for a week.

**Weather** runs on the game clock. A season lasts seven days, starting in summer. Winter without a coat kills in about 15 hours outdoors, and with one in about 44.

## Your body

Twelve body parts, each with skin, muscle and bone, and ten organs behind them. A hit goes in from the outside, and each layer takes its share before passing on the rest. So a punch to the thigh leaves a bruise, while the same punch to the ribs can break one and send it into a lung.

**What hurts you:** fights, falls, dogs, hunger, cold, and careless work. Each injury takes away something you'd miss: a bad leg stops you from running, a bad hand makes mini-games harder, a hurt head slows your learning.

**What helps:** bandages, soap, stitches, splints, pills, surgery, rest and food. Do it yourself as a mini-game, pay the hospital, or let it heal crooked. A broken arm takes about four days in a cast and nearly seven without. You can also help other people who are hurt, and they remember it.

The **Body** page shows every part and what to do about it. On the street you only see what can't wait. Rules, numbers and sources are in [BODY.md](BODY.md).

## The people

About 4,000 houses have somebody in them, and each person is rolled from a pool: 45 traits, 64 interests, 41 jobs, 26 goals, 144 first names and 96 last names, a past, a secret, something they can't stand, and a build. The order matters, so that people fit together: the house sets what they can afford, that sets the job, and the job sets when they're home and how strong they are. A new game rolls the whole town again, so nobody meets the same neighbors twice.

**Traits** are two to four each, and never two that contradict each other. A trait has to show, so every one changes a number or two: a hothead takes an insult harder, a timid person scares for longer, a gossip tells two stories where others tell one, a light sleeper hears you on the stairs, somebody who hates the police won't call them, a penny pincher pays less for your loot. It also changes how they say hello, how they are today, what advice they give and how they talk about their goal. You notice one trait the first time you talk, and the rest as they come to trust you.

**A day** follows the job. People leave for work, spend the shift there and come home, with days off when the place is closed, and some evenings they go out. Out of a shift they stay around their own block or go to 5th Avenue for a meal, a shop or a drink. The ones who live closest to downtown walk there, and take the jobs it needs filled, such as the candy store. Somebody at work across town isn't standing in their yard, so what keeps the streets busy by day is everybody else: plumbers and mail carriers on the job, people on their lunch, on a day off or retired. A test makes sure enough of them are out.

**Interests** are two or three each, from different corners of life. People who share one become friends, and friends are who news travels through.

**A build** is height, muscle and fat, plus hair and something you'd know them by. Work and hobbies build it, and food and years soften it. Strong people hit harder, take more, and are harder to drag off.

**What they want:** on about half of all days somebody wants something you can help with. Lunch, somebody to talk to, a fishing rod, a loan until Friday, a hand with the roof. Helping earns trust and cash, and brings their goal closer. Most loans come back.

**Goals come true** whether or not you're there, and change that person's life: they marry somebody in town, open a shop, get clean, join the police, or move away. An empty house goes up for sale, and a week later somebody new lives there. When the last officer, clerk or gangster in town dies, somebody new turns up.

**The spawner** fills the 40 houses closest to each player, nearest first, a few every three seconds. The town remembers at most 140 people nobody has met. Past that it forgets the ones farthest off, and because the same house always rolls the same person, they are there again when you come back. The 44 people written by hand and whoever works on 5th Avenue are always kept. Anybody you have talked to, hurt or robbed is never forgotten, and neither is anybody who saw you do it. Type `SpawnPeople 8` in the console to make eight strangers on the spot.

The ideas come from RimWorld (traits that rule each other out), Dwarf Fortress (likes and dreams that come up in talk), The Sims 4 (a trait is worth having only if you can see it) and Watch Dogs: Legion (jobs first, then a day that fits).

## Making a living

Every job is three steps that turn out something real, with a mini-game for each. Doing them well earns extra and leads to promotions. "Let your skill decide" skips any of them. What each workplace turns out feeds the town: a slow week at the castings plant or the mill makes things cost more, a busy one makes them cheaper.

| Work | What you do | You make | Needs |
| --- | --- | --- | --- |
| Stock clerk | Check the delivery, stock shelves, ring up customers | A full store | |
| Library assistant | Sort returns, shelve books, help a reader | A cart of books put back | Smarts 3 |
| Night janitor | Empty bins, mop the hall, lock up | Clean offices | Work skill 1, no felonies |
| Orderly | Answer call lights, deliver trays, move a patient | A ward looked after | Smarts 3, work skill 2, no felonies |
| Furnace hand | Set the furnace, pour castings, grind the edges | A crate of castings | Work skill 2 |
| Lane attendant | Hand out shoes, work the counter, fix the pin machine | A smooth league night | |
| Dairy hand | Milk cows, mix feed, clean the barn | A tank of milk | |
| Cattle hand | Count the herd, mend the fence, load the trailer | A trailer of steers | |
| Field hand | Plant rows, grade potatoes, fill the truck | A truck of potatoes | |
| Sawyer | Scale logs, set the saw, grade boards | A stack of boards | Work skill 1 |
| Logger | Read the woods, cut the tree, load the logs | A truck of logs | |
| Police officer | Answer calls, take a statement, write the report | A closed call | Police academy |
| Paramedic | Size up the scene, do compressions, hand over the patient | A patient brought in alive | Paramedic program |
| Firefighter | Gear up, hold the hose, search the rooms | A fire put out | Fire school |
| Attorney | Look up the law, question the witness, close to the jury | A case closed | Law school |

**College** costs tuition for each term, up front or on a loan. A term is classes and then an exam that asks what the classes taught.

| Course | Terms and tuition | Leads to |
| --- | --- | --- |
| Fire school | 1 for $400 | Firefighter |
| Paramedic program | 2 for $600 each | Paramedic |
| Police academy | 2 for $550 each, no felonies | Police officer |
| Law school | 4 for $1,200 each | Attorney, and you can defend yourself in court |
| Farm course | 1 for $250 | Better harvests and healthier herds |
| Building trades | 1 for $350 | Better repairs |

**Your own farm:** rent part of a dairy, cattle or potato farm, buy animals or seed, and keep up with the chores. Milk pays daily. Steers and potatoes pay once, after more than a week. Skip the feeding and animals die. Leave potatoes in the ground and winter takes them.

**The land:** with an axe or a chainsaw you can cut any tree in town, sell the logs, or have them sawn into boards that make building cheaper. A stump grows back in two weeks if you plant a sapling. With a shovel you can dig down three meters or pile earth up as high, two meters square at a time, and bury a bag where nobody will look.

**Houses:** about one in thirty is for sale, often run down. Rewire it, fix the pipes, hang cabinets, lay floors and paint, then live in it, rent it out or sell it. Or buy an empty lot, choose from four plans, and do seven jobs from the footing to the paint. Selling many at once floods the market.

**Your place:** furniture makes it cozier and does something useful. A freezer holds more food, a wood stove burns your own logs, a better lock halves break-ins. Bills come, and unpaid ones turn off the power.

## Making a living the other way

Crime takes steps too, and each step can go wrong.

| Career | How it works |
| --- | --- |
| Dealer | Earn a supplier's trust, buy in bulk, **weigh and bag it at home**, sell to people who use. Light bags cost customers. The street price falls as you flood it |
| Burglar | Watch the house, pick the lock, shut off the alarm, crack the safe, get out before the police come, sell to somebody who doesn't ask |
| Extortion | Scare somebody into paying, then collect every three days while the fear lasts. Too hard and they call the police |
| Hit man | Take a contract, follow the target until you know when they are alone, then strike. Miss and they know your face |
| Robbery, kidnapping, pockets | As before |

People who saw it remember, talk, and testify. See [LAW.md](LAW.md).

## The unrest

A late-game story that moves by itself, whether or not you take part. The government goes to war again, this time alongside Israel, and a war tax comes out of every paycheck. From there the town gets angrier.

| Stage | Starts, if you do nothing | What changes |
| --- | --- | --- |
| Grumbling | Day 10, four months in on the game's calendar | War tax of 4%, news about the war and the aid money |
| Protests | Around day 21 | Marches at the courthouse. Government files turn up at the library |
| Talk of revolution | Around day 34 | A town committee signs people up. The first sandbags go across the roads |
| Troops in town | Around day 46 | Curfew from 10 PM to 5 AM, seven soldiers, and an attack every two or three days on one of four roads |
| The end | | The town wins, both sides sign a truce, the committee stands down before the troops ever come, or the troops take all four roads. If they do, it can start again a month later |

**Going either way:**

- **With the town:** march, talk neighbors round, build barricades out of your own boards and logs, stand in the street when the troops come, and cut the power to their checkpoints.
- **With the government:** talk people down, check papers for pay, and give up names. Talk enough people down early and the troops never come.
- **Neither:** pay the tax, stay in after ten, or get both sides to sit down together.

**The files** show that two made-up officials, Defense Secretary Conrad Vail and Senator Dana Strand, got rich off the war and held back the list of the dead. Print them and the town stands firmer. Sell them and you're $3,000 up, unless somebody saw.

**People disagree.** Where somebody stands comes from their traits, how angry the town is, what happened to their family, and who has talked to them. Some want the war stopped, some say you don't walk out on an ally, and a lot of them just want to get to work.

**It shows in people's days.** Anybody from around downtown who is angry enough marches on 5th Avenue from 5 to 7 PM, once work is done. Soldiers stand at their posts around the clock. During the curfew only people with a night job are out.

**Who the anger is aimed at:** what a government decides, and the made-up officials who took money for it. Nobody in the story blames a people or a religion for the war, and people in town cut you off if you do. No real official is named.

The barricades and checkpoints stand in real streets, and the higher the barricade, the more there is to see. In a script that played it over and over, a town left alone lost all 8 times and a good defense won all 8. A clumsy one lost 14 times out of 32, won 9 and signed a truce 9 times.

To see it without waiting, open the console and type `StartUnrest 4`. The number is the row in the table.

## Is every life worth living?

A script played 60 game days of each career at 75% of perfect, six times over. This is the average money plus belongings at the end. It is a tool for balance and says nothing about fun.

| Life | Day 60 | | Life | Day 60 |
| --- | --- | --- | --- | --- |
| Store clerk | $13,900 | | Dairy farm | $39,100 |
| Clerk, then castings plant | $30,500 | | Cattle farm | $44,100 |
| Logger for wages | $25,500 | | Potato farm | $37,700 |
| Own logging | $23,500 | | House flipper | $27,200 |
| Police officer | $34,000 | | House builder | $49,900 |
| Attorney | $45,300, in debt until about day 20 | | Dealer, never caught | $17,400 |
| Extortion | $6,900 with five convictions | | Careless burglar | $2,600 with three convictions |

Crime pays fast at first: the burglar made $5,500 in the first week. Then the convictions add up.

## How the rest works

**NPCs:** each has a personality, needs, goals, memories, and an opinion of everyone they know. What they answer is worked out by game code from those memories. An AI model, online or on the player's PC, can voice it, and all of them share the one model. Game code handles movement, fights, money and deaths. NPCs who die stay dead.

**Their days:** where somebody is comes from the clock, their job and their habits, so it needs no saving and two players always agree on it. Written habits come first, such as Walt's mornings at the diner, then their shift, then sleep, and then whatever they feel like: a meal, a drink, a walk, church on Sunday. A shop without staff is shut, so losing the barber closes the barbershop. News passes between people who are in the same room, which makes a bartender worth knowing. An hour passes in 45 seconds, too fast to cross town on foot, so people nobody is watching skip ahead.

**Game master:** sees everything, starts events, and never hands NPCs its secrets.

**You:** base skills (strength, toughness, quickness, smarts, looks) are points you hand out once. Everything else improves only by doing it.

**The skill tree:** four perks for each skill, bought with points that come from skill levels and dreams. You still have to do the thing to get the level, so nobody learns to fight by delivering envelopes.

**The screen:** nothing floats in the world, and nothing sits in a box. Words are white on the town, the row you're on turns solid white, orange means go here or decide, and red means hurt or against the law. While you walk, only the time, your money, a small map and your health stay up. Needs, injuries, wants, news and what you pick up show when they matter and then leave. One key turns you to the person or place in front of you, and what you can say and do shows beside them. `Sim::Choices` lists it, `GroupOf` says where on the screen it belongs, and `Sim::Do` refuses anything not on the list. The pause menu holds your feelings, mood, wants and skills, the tree, the map and a journal, and stops time when you play alone.

**Getting around:** on foot, plus a $6 ride from the map to anywhere that is a long walk from downtown. Nobody gives a ride to somebody the police are looking for. Rides are a stand-in until there is driving.

**Houses you can enter:** every house stands where a real one does, but its residents are made up. They come from its number, as described under [The people](#the-people). Rooms and valuables come from the number too. Being seen by someone who is awake is what brings the police, unless an alarm does it first.

**Loot:** what's in a container comes from its number and the day, so walking away or loading a save doesn't change it. Trash refills after three days, cars after two, most others after one. After three empty ones in a row, the next has something. Prices depend on who you sell to. Everything has a rarity, from common to very rare, with a color to go with it. It says how hard a thing is to come by, not only what it costs: rare things weigh far less in the draw, and a safe or a nice house tilts it their way.

**Mini-games:** seven kinds of play stand in for 78 tasks, each with its own words and a scene in 3D: the lock, the safe, the mold, the wires, set up in front of you with the town out of focus behind it. They are worked out from one number, so the host can check every move and the scene only shows it. Skill makes them more forgiving, and nothing needs button mashing. At work they only add to the pay; failing a crime has the usual consequences.

**Limits:** everyone who can be dated, hurt or taken is an adult. Children are kept in a separate list that no crime can reach. Intimate scenes happen off screen and both people have to want them. Drug work is weighing and bagging, with no recipes.

**Later modes:** co-op travels together and shares the host's town. 3v3 is cops against robbers in separate short matches.

## To add a career

1. Add its three steps to `Task` in `TownTypes.h`, and a row for each in `TownTasks.cpp`. Pick the kind of play that fits: a lock to feel out, a meter to stop, a floor to cover, cards to choose from.
2. Add a row to `Workplaces()` in `TownWork.cpp`: where, hours, pay, what it needs and what it makes.
3. If it takes college, add a course in `TownSchool.cpp` and its questions in `TownTasks.cpp`.

New rows go at the end, because saves store them by number.

## To add somebody to the town

1. Add a row to `Duties()` in `TownRoutine.cpp` if they need a new job. New rows go at the end, because saves store them by number.
2. Add them to `Folks` in `Townsfolk.cpp`, with traits and a build in `GiveNatures`, somebody they know in `Bonds` and something they want done in `Errands`.
3. Give them habits in `TownRoutine.cpp` and a few lines in `TownVoices.cpp`.

Towns that were saved before get them on the next load.

## To add a trait, an interest or a goal

Add a row to the end of its list in `TownPool.cpp`. A trait also needs a name at the end of `Quirk` in `TownTypes.h`. Give a trait at least one `Bent`, or a push on bravery, temper, loyalty or honesty: the tests fail if it does nothing. To see who comes out, run `talk --people 12`. A new job also needs a place in `WorkplaceOf()` in `TownRoutine.cpp`, or its people work somewhere out of sight.

## Build order

1. The rules for all of the above **(done, tested)**
2. A first pass of all of it in Unreal, on simple shapes **(done, not yet played)**
3. Play it, and fix what isn't fun
4. Bending ground: holes and mounds are drawn as flat earth and blocks for now
5. Driving, so your truck, trailer and getaway are real
6. Interiors for shops and workplaces, with the steps done at real machines
7. Character models
8. The city: 5th Avenue and public buildings built by hand, every other building and tree placed from aerial surveys **(under way)**
9. AI-driven game master, co-op, 3v3

## Where the numbers come from

The game shortens and rounds all of these so a season fits in an evening.

| What | Source | In the game |
| --- | --- | --- |
| Temperatures | [Antigo, 1971 to 2000](https://www.aos.wisc.edu/oldsco/stations/CLIM20-WI/470239.pdf): July 79 and 55, October 55 and 34, January 20 and -1, April 52 and 30 | The same, one month for each season |
| Milk | [$19.50 a hundredweight, 2,125 pounds a cow each month](https://datcp.wi.gov/Documents2/WisconsinFarmReporter202607.pdf) | $26 a cow each milking, so four cows are worth keeping |
| Potatoes | [420 hundredweight an acre at $15.50](https://data-origin.nass.usda.gov/Statistics_by_State/Wisconsin/Publications/Crops/2024/WI-Potatoes-09-24.pdf) | The same, in plots of a tenth of an acre |
| Police | [720-hour academy, 60 college credits, no felony](https://wilenet.widoj.gov/sites/default/files/public_files-2024-05/WISCONSIN%20LAW%20ENFORCEMENT%20TRAINING%20FACTSHEET.pdf) | Two terms, no felony |
| Paramedic | [About two years, about $4,600 a year](https://www.wtcsystem.edu/programs/find-your-program/paramedic-technician/) | Two terms |
| Firefighter | [No license, a minimum of training](https://docs.legis.wisconsin.gov/misc/lc/issue_briefs/2023/health/ib_firefighter_ems_training_kam_2023_07_17) | One term |
| Attorney | [Graduates of the state's two law schools skip the bar exam](https://wicourts.gov/services/attorney/bar.htm); [tuition is about $19,600 a year](https://www.wisconsin.edu/budget-planning/download/tuition/2026-27-Tuition-Schedule-FINAL.pdf) | Four terms at $1,200, no bar exam |
| Needs and wants | [The AI behind The Sims](https://www.kmjn.org/notes/sims2_ai.html), [Sims 4 wants and fears](https://www.gosunoob.com/guides/sims-4-wants-fears-explained/), [Project Zomboid's moodles](https://www.bisecthosting.com/blog/project-zomboid-moodles-status-effects-pictures-icons-faces-moods) | See above |

Wages, prices in town, house values and rents are made up for play.
