# How bodies work in the game

Everybody in town has the same kind of body: twelve parts, each with skin, muscle and bone, and ten organs behind them. A hit lands on one part and goes in from the outside. This is a game, not medical advice.

## What a hit does

Every hit has a force. An untrained punch is about 25, a baseball bat 70 and a pistol 110. Each layer takes its share and passes on the rest.

**Example: a hard blow of 62 to the chest**

1. **Skin** holds. It only splits where bone sits right under it, like the head and hands, or above a force of 90.
2. **Muscle** soaks up 14 and bruises. 48 goes on.
3. **Ribs** break at 45, so they break.
4. **Organs** get what comes through: a bruise to the heart or a lung.
5. Half the time a broken rib goes into a lung as well, and that bleeds where no bandage reaches.

The same blow to the thigh meets twice the muscle and a much thicker bone, so it leaves a deep bruise. To the belly it meets no bone at all, and the liver, spleen, kidneys or gut take what the muscle doesn't.

| Kind | What it does |
| --- | --- |
| Blunt | Bruises first, then breaks bones, then reaches the organs |
| Cut | Opens the skin wide and bleeds. Seldom breaks a bone |
| Stab | Small hole, goes deep. A bone in the way can stop it |
| Bullet | Goes through or stays in. Bones it meets shatter |
| Bite | Tears skin and carries dirt |
| Burn, frostbite | Skin first, then muscle. Slow to heal |

Where a punch lands depends on where you aim. Toughness means thicker muscle, denser bone and more pain before you drop.

## What it takes away

| Hurt | Effect |
| --- | --- |
| Leg or foot | You limp. Below 70% walking you can't run or jump |
| Arm or hand | Weaker punches, harder mini-games |
| Ribs or lung | Short of breath, so you run out sooner |
| Head | Dizzy, slower to learn. A bad enough blow knocks you out |
| Blood | 5 liters. Light-headed below 85%, fainting at 60%, dead at half |
| Pain | Harder mini-games, a worse mood. Enough of it drops you |

You also get hurt by falls of more than 2.5 meters, careless work, dogs, people who fight back, hunger and cold. Twenty kinds of work can go wrong, but only when you do them badly.

**You never die for good.** When you drop, an ambulance takes you to the hospital, you lose the money you carry, and there is a bill. Townspeople who are knocked out lie where they fell until somebody finds them. That takes three hours, or six at night. If they bleed to death before that, you killed them.

## Healing

Everything heals by itself or gets worse, hour by hour. Food, sleep and a hospital bed make it faster. Hunger makes it slower.

| Problem | At home | Doctor | If you leave it |
| --- | --- | --- | --- |
| Bleeding | Bandage, or a strip of your shirt | Same | Small cuts stop, big ones don't |
| Dirty wound | Soap and water at home, or disinfectant | Same | Gets infected |
| Deep cut | Suture kit | Stitches, $60 | Never closes without a bandage |
| Bullet inside | Suture kit | Surgery, $900 | The wound stays open |
| Broken bone | Splint, or a piece of wood | Cast, $140 | Slower, and it heals crooked |
| Shattered bone | Splint | Surgery | Same, only worse |
| Infection | Nothing works | Pills, $40 | Makes you weak and can put you in the hospital |
| Bleeding inside | Nothing works | Surgery | Can put you in the hospital |
| Pain | Painkillers. They hide it and heal nothing | Same | Wears off as you heal |
| Old damage that never healed right | | Therapy, $45 a session | Stays |

About one car in eight has a first-aid kit in it. A visit costs $75, a bed $150 and an ambulance $350. These are the starting prices, and they move with prices in town. A bill is paid off at $20 a day. Doing your own stitching, splinting and bullet removal are mini-games, and how well you do decides the scar. Smarts, practice and the paramedic program make them easier. You can do first aid on other people too, and they remember it.

**A broken arm, measured in the tests:** 6.7 days left alone, 4.7 in a splint, 4.4 in a cast, and 1.5 if you never leave the hospital bed.

## What other games do, and what we took

| Game | How it works | What we took |
| --- | --- | --- |
| Dwarf Fortress | [Each layer is tested in order, and what gets through carries on inward](https://dwarffortresswiki.org/index.php/Combat). [Care goes in steps: clean, stitch, set the bone, dress](https://dwarffortresswiki.org/index.php/Health_care) | The layers, and the steps |
| RimWorld | [Parts inside parts](https://rimworldwiki.com/wiki/Body_Parts), [too much pain knocks you down, and how well you're treated decides infection and scars](https://rimworldwiki.com/wiki/Injury) | Pain as the usual way to lose a fight, and treatment quality |
| Project Zomboid | [Each wound has its own fix](https://pzfans.com/first-aid/), and [a splint cuts a fracture from weeks to days](https://pzfans.com/how-to-heal-fracture-in-project-zomboid/) | Bandage, clean, stitch, splint |
| ACE3 for Arma 3 | [Fractures, splints, and bandages that can reopen until stitched](https://ace3.acemod.org/wiki/feature/medical-system) | A new hit undoes the bandage |
| Escape from Tarkov | [Damage per part. A broken leg slows you, a broken arm slows your hands](https://www.gamepressure.com/escape-from-tarkov/health-and-injuries/z1cf2f) | What each limb takes away |
| SCUM | [Very detailed, but most of it can be ignored](https://gamesbeat.com/?p=148945) | The game only warns you about what can't wait. The rest is on the Body page |

## Where the real numbers come from

| Number | Real life | In the game |
| --- | --- | --- |
| Blood | [About 5 liters. Signs show from 15% lost, and over 40% is deadly without help](https://www.ncbi.nlm.nih.gov/books/NBK470382/) | Light-headed at 15%, out at 40%, dead at 50% |
| Bones | [Weeks to knit: upper arm 6 to 8, shin 10, thigh 12](https://radiopaedia.org/articles/18632) | One week is half a game day |
| Broken ribs | [Can puncture a lung](https://www.ncbi.nlm.nih.gov/books/NBK541020/) | Half of them do |

## Guesses, made for play

- How much force each layer takes, how fast skin and muscle heal, how fast wounds bleed, how often a rib reaches a lung, and every price. No source gave these.
- Bleeding never goes faster than 900 ml an hour, so there is time to do something about it. A real artery doesn't wait.
- An arm and a leg are one bone each. There are no nerves, joints, teeth or eyes.
- Punches to knock somebody out, on average over 100 fights: 8 anywhere, 4 to the head, 17 to one leg.
- The only blade used on a person so far is a contract strike that goes wrong, and nobody shoots yet. The rules for stabs and bullets are written and tested, but nothing in the game sets them off.

The rules are in `Core/TownBody` and what people do about injuries is in `Core/TownClinic`.
