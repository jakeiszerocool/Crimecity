# Design summary

**Idea:** loot, get out, build up a home, in a realistic UE5 world where NPCs remember you. Single-player first, built as a one-person LAN match so co-op and 3v3 can come later.

**Maps**

| Map | For |
| --- | --- |
| Home plot | Building, storage, production, hiring; can be raided |
| Motel | Start point, cash stash, rumors, jobs, crew |
| City | Robberies, cops, witnesses |
| Sales center | Better prices, once you have a plot |

Only the current map is loaded. The others move on through simple background updates.

**Losing:** dying costs everything you carry. Arrest costs the loot plus jail time or a bribe. A raid takes some of what's stored at home.

**NPCs:** each has a personality, needs, goals, memories, and an opinion of everyone they know. One online AI model voices them all in turn. Game code handles movement, fights, money and deaths. NPCs who die stay dead.

**Game master:** sees everything, starts events, and never hands NPCs its secrets.

**Later modes:** co-op travels together and shares the host's town. 3v3 is cops against robbers in separate short matches.

## Build order

1. AI test: reply delay and cost per hour
2. NPC brain **(done, tested)**
3. The robbery: store, witnesses, cops, driving out **(first pass, on foot, not yet built in Unreal)**
4. Home and motel maps, travel, building
5. AI-driven game master
6. Realistic art pass on the finished block **(started: Antigo, Wisconsin, with 5th Avenue built by hand)**
7. Sales center, raids, more city, co-op, 3v3
