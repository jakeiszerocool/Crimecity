# Design summary

**Idea:** a life sim where you can go straight or criminal, with everything in between. You start at 18, right after high school. Real needs (food, sleep, a home, company) push you to act, and the town goes on around you. Realism comes first.

**Crime loop:** loot, get out, build up a home, in a realistic UE5 world where NPCs remember you. Single-player first, built as a one-person LAN match so co-op and 3v3 can come later.

**Maps**

| Map | For |
| --- | --- |
| Home plot | Building, storage, production, hiring; can be raided |
| Motel | Start point, cash stash, rumors, jobs, crew |
| City | Robberies, cops, witnesses |
| Sales center | Better prices, once you have a plot |

Only the current map is loaded. The others move on through simple background updates.

**Losing:** dying costs everything you carry. Arrest costs the loot plus jail time or a bribe. A raid takes some of what's stored at home.

**NPCs:** each has a personality, needs, goals, memories, and an opinion of everyone they know. What they answer is worked out by game code from those memories. An AI model, online or on the player's PC, can voice it, and all of them share the one model. Game code handles movement, fights, money and deaths. NPCs who die stay dead.

**Game master:** sees everything, starts events, and never hands NPCs its secrets.

**You:** base skills (strength, toughness, quickness, smarts, looks) are points you hand out once. Everything else improves only by doing it.

**The skill tree:** four perks for each skill, bought with points that come from skill levels. You still have to do the thing to get the level, so nobody learns to fight by delivering envelopes.

**The screen:** nothing floats in the world. One key turns you to the person or place in front of you, and what you can say and do shows beside them. `Sim::Choices` lists it, `GroupOf` says where on the screen it belongs, and `Sim::Do` refuses anything not on the list. The pause menu holds your skills, the tree, the map and a journal, and stops time when you play alone.

**The law:** see [LAW.md](LAW.md). Only people who were there can testify, so witnesses matter: they can be scared, befriended, paid or lost.

**Houses:** every house stands where a real one does, but its residents are made up. They come from its number, so nothing is saved until you get involved with them. From then on they are full townspeople. Interiors come from the house number too: four rooms, with valuables that suit how rich the house is. Being seen by someone who is awake is what brings the police, unless an alarm does it first.

**Loot:** what's in a container comes from its number and the day, so walking away or loading a save doesn't change it. Trash refills after three days, cars after two, most others after one. After three empty ones in a row, the next has something. Prices depend on who you sell to.

**Mini-games:** short, and each one feels like what it stands for. They are worked out from one number, so the host can check every move and the screen only draws. Skill makes them more forgiving. Nothing needs button mashing, and "Let your skill decide" skips any of them. At work they only add to the pay; failing a crime has the usual consequences.

**Limits:** everyone who can be dated, hurt or taken is an adult. Children are kept in a separate list that no crime can reach. Intimate scenes happen off screen and both people have to want them.

**Later modes:** co-op travels together and shares the host's town. 3v3 is cops against robbers in separate short matches.

## Build order

1. AI test: reply delay and cost per hour
2. NPC brain **(done, tested)**
3. The robbery: store, witnesses, cops, driving out **(first pass, on foot, not yet built in Unreal)**
4. Home and motel maps, travel, building
5. AI-driven game master
6. Realistic art pass on the finished block **(started: Antigo, Wisconsin, with 5th Avenue built by hand and every other building and tree placed from aerial surveys)**
7. Life sim: skills, needs, jobs, courts, prison, family, drugs, houses **(rules done and tested; first pass in Unreal, not yet played)**
8. Loot and mini-games **(rules done and tested; first pass in Unreal, not yet played)**
9. House interiors **(rules done and tested; compiled in Unreal, not yet played)**, driving, character models
10. Sales center, raids, more city, co-op, 3v3
