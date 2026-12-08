# Karakuri design notes (draft)

- Started: 2026-11-27
- Status: prototype. Steps 1 and 3 of the first prototype (7) are done and step 2 mostly: a bot manager, L1 skills (pathfinding, mining, gathering, building, crafting with its ingredients, smelting, chests, sleeping, shelter, digging in) and reflexes (fight, flee, eat, creepers, crowds, endermen, spiders), driven by agents over MCP. Runs are recorded in a decision log, and fixed fight scenarios are counted from it with no agent involved (5.4). Of the representative tasks (8.3), agents passed A five times (the second time in 9 jobs and 3.0 minutes, against 68 jobs before `gather` and `craft` with its ingredients; the third, after `gather` changed its order, in 10 jobs and 5.3 minutes, its first gather for logs cut short at the edge of a radius that was then measured from where the job started; the fourth, with the radius the bot's again, in 9 jobs and 4.5 minutes, 54 s of them for coal the others did without; the fifth with one `obtain` call, in 3.6 minutes) and B in 3 of 3 runs on the build of 2026-11-29 (night runs 14 to 16; 1 of 3 before, runs 11 to 13). Of the two night runs since (on the builds of 2026-11-30), 17 failed with four deaths: the first gather sank in a pond, nightfall found the bot in the water, and after the first death three more came at a respawn point with monsters around it. 18 passed with no damage; its first gather went to other trees. 19 (with the flee hitting back) passed with no death: monsters at the spawn before night, and the flee dug the bot in. 20 (on the build of 2026-12-03) passed too: a zombie fought off with a wooden sword, the night sat out dug in, 4 logs after daybreak. C was run six times, and each time the 128 cobblestone asked for in chat reached the chest. The bot drowned on the way in the first two: once before the surface reflex was built, twice with it (its head was under the edge of a block over the column beside its own, which the reflex now swims clear of). The third run had no death, and spent 5 of its 12 minutes getting the bot out of the flooded shaft it had dug, because a job sent to a floating bot sank it; scenarios built from that shaft now pass (a `goto` out in 16 s, 10 of 10), and no run since has had a flooded shaft. In the fourth, a `gather` dug from y 66 down to y 1, took 11 points of damage from a fall on the way, and the climb back took 12 of the run's 18 minutes. A `gather` now takes its blocks around where it started, and the fifth run, with the same gather, took 7 minutes and 6 jobs with none failed: the bot ended three blocks under where it began. The sixth was the first with `obtain`: `obtain cobblestone 128` stopped at 91 with a third wooden pickaxe worn out, and the agent asked for a stone one itself; it makes a stone one now, and takes a tool out of the pack. With no agent that order then got as far as the stone pickaxe and drowned the bot in water its gather dug into under the ground, dirt over its head (the surface reflex breaks such a block now, and a `gather` leaves blocks with water over them, or beside them under cover, alone: the order then brought 140 cobblestone in 6.8 minutes). The goals of chapter 3 that had no job have one each since 2026-12-03: terraforming (`clear`, `fill`), helping a player (`follow`, `give`), farming (`farm`), and `obtain`, which gets an item from nothing by running the other skills. Each was run in scenarios with no agent, and by an agent since: `obtain` in the fifth A and the sixth C run, the others in one run where a stand-in player asked in chat for a block of stone cleared, a pit filled, a field tended, and to be followed and handed bread (`tools/help_run.py`: all five done, 5 jobs, none failed). Beside a real player, `follow` and `give` were used once, from the forms of `/kr menu`: the bot came 65 blocks to the player, followed them around and handed over three loaves; `clear`, `fill`, `farm` and `obtain` have not been. What was seen on a server is in [VALIDATION.md](VALIDATION.md).

## 1. In one sentence

A server-side LeviLamina mod that adds AI agents and bots that play Minecraft Bedrock survival. A client-side mod (LeviLamina Client) is optional.

## 2. Background

The project grew out of frustrations with building and using Endbot, a fake-player plugin on Endstone:

- Command completion is weak.
- Menus that plugins can add are hard to read.
- The bot should be able to handle complex work in principle, but writing scripts for it is tedious, whether in game or on the web.

Endbot aimed for stable operation. Karakuri also aims to be actually usable, but it is more experimental.

## 3. Goals and non-goals

**Goals**

- Design from the start for bots driven by AI agents.
- Cover survival work in general: gathering, crafting, terraforming, farming, combat, helping players.
- Provide the groundwork needed to solve the kinds of tasks players are likely to hand out.
- Allow a reasonable amount of manual control (commands with completion, forms).

**Non-goals**

- Creative mode. If you want creative-style building, it makes more sense for an agent to edit the world directly on the server than to go through a player.
- Permission design and operational polish. These wait until we know how practical the bots are.

**Intended users**: server operators and their players.

## 4. Platform

### 4.1 Why LeviLamina

| | Endstone | LeviLamina |
|---|---|---|
| How it gets in | Injects a DLL at startup (`LD_PRELOAD` on Linux) | Patches `bedrock_server.exe` with PeEditor into `bedrock_server_mod.exe`, which loads PreLoader |
| How it finds functions | Its own table of byte signatures (82 entries for BDS 1.26.65) | Generated BDS internal headers plus per-build `bedrock-runtime-data` (closed source), resolved by prelink and PreLoader |
| What plugins can touch | Only a Bukkit-like public API | BDS internal classes almost as-is; direct hooks are possible |
| Languages and OS | Python / C++; native on Windows and Linux | C++20; native on Windows (Linux via Wine) |
| Latest (2026-11) | v0.11.16 (BDS 1.26.65) | v26.60.9 (BDS 1.26.60.6) |

To build a detailed fake player, direct access to BDS internals makes LeviLamina the better fit. The costs we accept:

- Tight coupling to a specific BDS build.
- Dependence on the closed-source PreLoader and `bedrock-runtime-data`.
- Being Windows-centric.

LeviLamina's command registration supports dynamic candidates (soft enums, e.g. bot names) and typed arguments, so completion can be done well.

**Target version**: the BDS supported by the latest LeviLamina (currently 26.60.x and BDS 1.26.60.6).

### 4.2 The fake-player base: `SimulatedPlayer`

LeviLamina exposes BDS's `SimulatedPlayer` (derived from `ServerPlayer`).

- **Creation**: `SimulatedPlayer::create(name, pos, dim, rot)`
- **Actions**: `simulateDestroyBlock`, `simulateAttack`, `simulateUseItem`, `simulateInteract`, `simulateLocalMove` / `simulateWorldMove`, `simulateMoveToLocation`, `simulateNavigateToLocation`, `simulateLookAt`, `simulateJump`, `simulateRespawn`, `simulateChat`, and more.

**Known constraints**

- The constructor and tick processing (`preAiStep` / `postAiStep`, `_updateMovement`, etc.) are not callable (`MCNAPI`) and cannot be replaced.
- Attacking and using items have a 10-tick cooldown.
- There is no API equivalent to operating container GUIs; inventories have to be edited directly.
- Chunk loading seems to differ from real players (it overrides `_createChunkSource` and others). In practice, chunks, physics and mob spawning around the bot kept running with no real player online.
- Confirmed in a live run (2026-11-28, [SPIKE-0.md](SPIKE-0.md)):
  - Taking damage, death, regeneration, hunger, eating, sleeping, item pickup and tool-dependent break times all behave as in survival.
  - The respawn point is the spawn position, so the mod must manage it.
  - Reach is not enforced for simulated players, so skills enforce it (8.1).
  - Some `simulate*` calls report success when nothing happened, so skills confirm results in the world.
  - `simulateNavigateToLocation` only walks, and finds no path to targets more than 16 blocks away (measured on flat ground). It does not dig, pillar up or bridge. Karakuri plans its own paths and moves with `simulateMoveToLocation` plus jumps.
- Seen from a client (2026-11-29, [VALIDATION.md](VALIDATION.md)): a bot looks like a player (default skin, name tag, in the player list), its held item shows and follows `hold`, walking and mining animate, and it is visible again after dying. Placing a block shows no arm swing.
- Confirmed in Spike 1 (2026-12-06, [SPIKE-1.md](SPIKE-1.md)): a simulated player goes through Nether and End portals, shoots a bow (`simulateUseItem` then `simulateStopUsingItem`), uses buckets, flint and steel and eyes of ender, and wears armor. Two flows that wait on a client are finished by the mod: the End's exit portal (the credits are marked seen on spawn, and a bot standing in an exit portal is moved to its respawn point in the Overworld) and a respawn into another dimension (`simulateRespawn` keeps the dimension the bot died in, so the mod moves it to its point's). The respawn point is pinned in the Overworld only.
- No systematic list of behavioral differences from real players (achievements and so on) has been found.

**Existing implementation worth studying**: [CoralFans-Dev/CFSP](https://github.com/CoralFans-Dev/CFSP) (AGPL-3.0, supports 26.60.*, maintained)

- Centered on manual control through the `/sp` command and GUI forms.
- Fixes the held-item display by sending `MobEquipmentPacket` manually.
- Has fixed bugs with breaking liquid blocks and with load range.
- Has an open issue: the bot becomes invisible after its first death.
- Karakuri is LGPL-3.0, so CFSP's AGPL code is not copied. Only ideas are taken from it.

**How Karakuri differs from CFSP**: an agent-facing API, a skill layer and a reflex layer.

## 5. AI architecture

### 5.1 Basic approach

Stack layers that run at different speeds. If a slow layer (the LLM) stalls, the fast layers keep running.

Minecraft agents (Mindcraft, Voyager, Project Sid) and other fields (three-layer robot architectures, System 1/2 style VLAs, game AI, PUBG Ally) have converged on roughly the same shape.

### 5.2 Layers

This table is the target. What is built of it follows below.

| Layer | Rate | Implementation | Role |
|---|---|---|---|
| L0 reflex | Every tick (20 Hz) | Fixed code with priorities | Escape lava, fire, falls, suffocation, falling blocks, low HP. Can always override the layers above |
| L1 execution | Every tick | Behavior tree | Run skills (move, mine, place, craft, smelt, eat, chest work, combat, follow). Pathfinding runs as an async node, with recovery branches for getting stuck |
| L2 selection | 2–5 Hz | Utility AI | Arbitrate between fight, flee, eat, sleep and keep working. Hysteresis prevents flip-flopping |
| L3 planning | Per event, every few seconds | HTN / GOAP | Break goals (e.g. an iron pickaxe) into skill sequences, checked against preconditions and effects. Crafting dependencies are solved exactly |
| L4 small model (optional) | About 1 Hz | 1–4B language model, structured output | Routine chat, mapping vague instructions to goals, choosing decomposition rules |
| L5 LLM | Tens of seconds to minutes, per event | Large LLM | Talking with people, long-term goals, generating code for new skills and HTN rules, reflecting on failures |

**Where the code stands**

- **L0 (hazards)**: one is built, for drowning. A bot whose eyes have been under water for 5 s (the game's air supply, 15 s, is down by a third) gets its head out, whatever it was doing, and its job is stopped with the reason (5.5). It swims straight up until its eyes have been out for half a second, and toward the middle of its cell on the way where a block over the next column would stop its head (a body 0.6 wide off the middle of its cell reaches into that column: two deaths in the second task C run, a block under open air); where that does not lift it (water falling down a shaft holds a simulated player in place, whatever it does) it closes the water off with a block from the hotbar over its head, and the column under the block runs dry. With no block there it first breaks one out of the wall beside it, standing on the floor while it does (falling water lets a body down, and off the ground the block takes five times as long). A bot's head is kept above still water without waiting for the reflex, when it is idle and while a job or another reflex has its body (a job that does not move the body let a floating bot sink, and the reflex then stopped it). That includes `gather`: left to sink, it could not swim to logs over a pond, and since it takes its blocks around where it started it no longer digs down under a flooded pit kept afloat. Under something solid over its own column it breaks that block and goes on up (a bot drowned under dirt in a flooded cave before that; in the scenario built from it, 5 of 5 now get out, with one block to break; stone by hand takes longer than the air lasts). What the reflex does not do: close falling water off where it can get no block (no tool that makes the wall drop one: stone by hand drops nothing), or take the bot anywhere afterwards. It is left floating where it came up, or in the pit it closed, and the agent sends it on: a `goto` from there leaves by the wall (the planner makes no pillar step out of water, which a body cannot do; it digs two blocks over the water's edge and climbs onto it). Lava, fire and long drops are avoided when a path is planned; nothing reacts to burning or falling once it happens. The observation records those (on fire, fall distance) beside the air supply, so the decision log shows them before a death, and a reflex is added when a run shows one: drowning was the first (a bot mining its way down drowned in its own flooded pit, task C). A long fall has been seen once since (11 points of damage when the ground opened under a `gather`, the fourth task C run): not a death, and nothing is built for it.
- **L1 (skills)**: jobs, each a hand-written state machine stepped once a tick (not a behavior tree). Jobs nest (`mine` walks with an inner `goto`, `gather` runs `mine` and `collect_items`), each passing a pause on to its inner job by hand, and an agent can queue them. A `gather` looks its radius around the bot as it goes and around the place it started at, never farther than 64 blocks from that place, and takes the blocks in shells around that place, within a shell the one nearest to the bot: around the bot alone the block under its feet was always the nearest and it dug a shaft (130 stone asked for at the surface, the bot at y 1), and around the start alone two trees as far away were taken a log at a time. Of a shell, a block with a face open to where the bot is comes before one without (`core/Niche.h`, `OpenCells`). The drops are gone for once for a run of blocks; the drop of a block broken through its cover (dirt through the grass over it) is gone for at once, which puts the bot in the hole, where the blocks around it drop at its feet. Over a box of blocks there are `clear` and `fill` (`core/Area.h`: a box is cleared from the top layer down and filled from the bottom layer up, each layer from its far side back toward where the bot stood, and never a cell the bot's body is in: it steps out of the last ones first), over a field `farm` (`core/Farm.h`: ripe crops are taken and planted again, bare farmland planted, dirt opened with a hoe only for a seed that is there to go in), and about another player `follow` and `give` (the player is kept by name; a bot counts as one). A job says what it is through traits (`protective`, debug probes), not through its name.
  - **How a `gather` is kept to what a player would do.** It picks one block at a time (`clear`, `fill` and `farm` order their whole box or field first), and the rule that picks was changed three times (nearest to the bot, shells around the start, open faces first), each change leaving another odd way of digging. Watched from a client it dug a pit and stayed in it, dug stone straight down with nothing looked at under it, and at a tall tree pillared up and bridged sideways. What was added is not a fourth weighting but things that have to hold, each checked in `core/Niche.h` against the world as the pick would leave it. A block under the level the job started at is taken only if the bot can still walk back up to that level from where the drop will lie (`keepsWayOut`: the world without that block), so a dig goes down as steps. A block with an open drop of more than three blocks, water or lava under it is not taken (`overDrop`), and the job says how many it left. A `gather` or an `obtain` that ends below its level with no way back all the same paths out before it ends (`climbed_out`). The gathers inside an `obtain` do not: each ends where it is, the next step starts from that hole (a craft reaches the table from it or walks to it, the furnace is placed where the bot stands when it smelts); one that is stopped or replaced on the way is left in the hole it was in, and the `obtain` paths out once, at its end, so that it is not out of the stone's pit and down again for the ore. The goal of that path is a cell near the bot's column at the level or over it: "within one block of the cell at that height" also holds the cell under it, and climbs ended there. Those rules are for a mass of blocks. Where the blocks are few (ore, logs: 48 or fewer in reach), or more but apart (a wood: nowhere more than 40 within three blocks of one of them; seen: 63 logs in reach, and the bot left the tree it stood under for one nearer the job's start), the pick is the one that begins the shortest walk through as many as the job still wants, each next block the nearest to the last, and the shells are not kept: a seam of two a little nearer than a seam of three gave two blocks and then a tunnel across to the other seam for the third, and the shells cut a seam in two. The walk is chosen again at each block for as many as are still wanted, and a shorter one may then begin elsewhere (seen: the foot of one tree, a log of the next, then the rest of the first, all from one place), so blocks that touch the one just taken come before the rest. Of those few, a block whose drop is closed in, or that leaves no way back up, is passed over only for one within three blocks more of walk; the way out is the path at the job's end, and the other block was a tunnel through stone away. An item's name stands for its blocks (`dirt` is dirt and grass, `cobblestone` is stone). A drop is gone for where it comes to rest, not where it is while it falls, and one that came to rest over the bot's head on a block the gather is about to break is left for that block to bring down: every log of the tall tree was in reach from the ground, and the pillars and bridges were all to drops. Its collect goes for the drops of the blocks it broke and for nothing else lying around (seen: saplings a tree had shed, fetched from the bottom of a dig). Not built: places to stand chosen for a whole tree or seam before the first block (a drop on leaves still costs a climb). How far a job moved the bot is counted and reported (`walked`). The measure is in 5.4: every job that broke or placed a block reports how many, how far from its starting height it ended and whether it can walk back.
- **L2 (selection)**: the reflex arbiter (`core/Reflex.h`) is this layer in a first form: fixed rules with hysteresis that choose between getting to air, blocking with a shield, putting out fire, flee, fight, eat, rest and the job, every tick. It reads one observation per tick (`core/Observation.h`) through a table of what each monster is (shoots, explodes, keeps up, deadly); the thresholds themselves (health, counts, distances) are still fixed numbers in `ReflexConfig`. It holds L0's right to take the body from the job at any time, with two limits (5.5).
- **L3 (planning)**: the exact part exists, and one chain built on it. `planCraft` turns "make this item" into the crafts that lead to it and names the raw materials that are missing. `obtain` (`core/Obtain.h`) turns "have this item" into the next skill to run, a gather, a craft, a smelt, a fill or a carve, from a table of where raw materials come from (which blocks, with which pickaxe; which item out of a furnace; a carved pumpkin is shears on a pumpkin the bot places, carves and breaks again, since the game carves only a placed one), tools, table, furnace and fuel included. With stone in hand the pickaxe it makes is a stone one (when the bot has none, or before a dig of 32 blocks or more: a wooden one lasts 59). It keeps no plan: it is asked again after every skill with the inventory as it is then, so a gather that came back short or a death on the way only changes the answer. Where the game's recipes give a choice, `obtain` and `craft` take the one that leads back to something with a source, what is gathered before what comes out of a furnace (sticks from planks, not from bamboo; coal before charcoal), and a craft that is short lists what else would do (`1 coal (or charcoal)`). It knows nothing about where things are: it gathers what `gather` finds around the bot, and fails naming the material when that is nothing. It is not HTN or GOAP: one goal type, no preconditions beyond the inventory, the pickaxe and what stands nearby. Everything else an agent plans. Asking again after every skill meant it gathered for one craft at a time (seen: `gather 8 stone`, a furnace, `gather 2 stone`, a sword: two digs where a player makes one). The asking again is kept, and the amount of a gather now comes from a look ahead: the steps are played on a copy of the inventory (`gathersAhead`, 40 steps at most) and a gather takes what the later steps need of the same blocks too, 64 at most, and fewer than a wooden pickaxe lasts when that is the tool. What is added up is what each step lacks, not the four logs a walk to a tree takes at least: counted with that, an iron pickaxe from nothing took eight logs where the crafts take three and the fire two. A table or a furnace beside the bot when it is asked is not counted on after the first gather, which is a walk (seen: a table at the spawn, a new one made twenty blocks off out of a log the fire was to have). Fuel is planned on coal, charcoal and logs, not on the planks and sticks in the inventory, which the tools are made of (seen: a second walk for logs at the end). Spare planks are not counted either: they would save one log of the five an iron pickaxe takes, and the plan would have to tell the spare ones from those a craft is waiting for. A gather that `obtain` starts knows the item it is for and breaks up to 8 more blocks when the inventory gained fewer than asked (seen: a path pillared with two of the cobblestone, and a second dig for those two). What a step is gathered for is held back from the job's paths until the job ends, as planks are (6): they place something else or dig.
- **L4, L5**: outside the mod. An agent (Claude Code) calls the skills over MCP.

### 5.3 "Small model" means two different things

- **Small language model (L4)**: fast replies for chat and intent parsing. Precedent: PUBG Ally (a behavior tree for reflexes, a roughly 2B SLM for chat and intent). Once logs accumulate, distill it from a larger model.
- **Small control model**: only continuous control, such as combat spacing, bow aim and shield timing, leaves room to beat hand-written code. Postponed, in this order: collect logs with hand-written rules → behavior cloning → small-scale reinforcement learning. Avoiding lava and falls, pathfinding and eating are fine hand-written.

### 5.4 Keep the decision makers swappable

We do not decide up front whether to include a general decision model (a single learned model between the LLM and the reflexes that decides "what to do now"):

- Integrated models such as Optimus-3, JARVIS-VLA and SIMA assume large datasets, pixel input and Java Edition. They cannot be used as they are.
- Karakuri has no training data and no evaluation task suite yet.
- The server knows the exact state, so hand-written L2 and L3 can already be quite accurate.

Instead, three things are prepared from the start:

1. **Decision log**. Built: `mods/Karakuri/data/decisions.jsonl` gets one JSON line for every event (job started, queued, paused, resumed and finished with its result as data; reflex changes with the rule that fired; hurt, died, respawned; dusk, night, day; marks), each with the bot's state then (position, health, hunger, closed in, armed, threats, the monsters within 24 blocks, hazards, inventory, job, reflex). It does not record decisions that changed nothing. The file only grows; `"decision_log": false` in the mod's `config.json` turns it off.
2. **Evaluation tasks**. Built for survival: `tools/scenario.py` rebuilds floating grass arenas, puts a bot and monsters on them the same way every time (a spider, one or three zombies, one with a second sealed under the floor, a skeleton, a creeper, an angry enderman, an agent's `dig_in` under pressure; without monsters, a `gather` that mines its way into a column of water, still or falling, a bot under water with its head under the edge of a block over the next column, a bot floating in a shaft that is sent out of it or told to mine, a `gather` of stone under the bot and one of logs in two places, and a `goto` across a moat; for the jobs of 2026-12-03 a pit dug and one filled, a wall, a floor over a trench, cells beside the bot, a field tended, items handed to a second bot, a bot followed, and a stone and an iron pickaxe from nothing with the trees, stone and ore standing on the arena), runs several at once and counts deaths, damage, closed-in bots and how the job ended from the decision log. No agent is involved, so a sweep costs half an hour and nothing else, and two builds can be compared; ten trials catch regressions, not small gains. Beside how a job ended it counts what the job cost, from the data of its result: blocks broken (`blocks_broken`, and `path_broke` of them by its paths), blocks its paths placed (`placed:<block>`), how far above or below its starting height the bot ended (`level`) and whether it can walk back to that height with nothing broken or placed (`way_out`: `walk` or `none`, left out when the look around it did not reach or the bot was not standing on a block, which scenario.py counts as unsettled; `core/Niche.h`). These are what a change to how a job works is judged by; before them, "16 to 18 dirt broken for 12" was found by reading a log. `tools/night_run.py` scores an agent's night (task B) from the same log, `tools/iron_run.py` an agent's way to an iron pickaxe (task A: the pickaxe in the inventory within two in-game days, one spawn, no death, with the number of jobs it took), `tools/chest_run.py` a delivery asked for in chat (task C: a stand-in player asks, and the chest she stands at has to hold the amount), `tools/dragon_run.py` an agent's dragon fight from its prepared start (task I: the dragon dead, the bot back in the Overworld through the exit portal, no death), and `tools/world_reset.py` puts the world back to a template first.
3. **A common decider interface (later)**: each layer's decider takes "input = state summary, output = chosen action plus confidence", so a rule, a small model or an LLM can be plugged in. The input exists (`Observation`, and `BodyState` derived from it); the interface is not abstracted until a second implementation appears in the same layer, to avoid premature abstraction.

If learned models are added, start with narrow specialist models, not a general decision model. Order to try:

1. **Distilling skill and goal selection**: train a small model to imitate the LLM's decision logs (TinyAgent style). The logs accumulate naturally, so this can be tried first.
2. **Combat fine control**: spacing, aim, shield. The reward is clear.

### 5.5 Contracts between layers

**Passed down**

- L5 → L3: `Goal{type, params, priority, deadline, constraints}`, plus decomposition rules or skill code when needed.
- L5 does not drive L1 or L0 directly.
- Generated code is not registered in the skill library until it passes validation (types, preconditions, a run in a test world).

**Passed up**

- `Event{kind, severity, snapshot}`
- Planned kinds: `plan_failed`, `goal_done`, `threat`, `player_chat`, `stuck`, `damaged`, `health_low`, `death`, `inventory_changed`
- Kinds today: `job_started`, `job_queued`, `job_paused`, `job_resumed`, `job_finished`, `reflex`, `hurt`, `died`, `respawned`, `spawned`, `removed`, `chat`, `dusk`, `night`, `day`, `mark`. There is no severity.
- `chat` carries who spoke, the message and where the speaker stood, for players and bots alike (a bot's own words are marked). Every reader gets it: nothing decides yet which bot a sentence is meant for; the agent reads the name in it. Bots answer with `say`. Chat does not start jobs by itself (5.6, "separate talking from acting"): the agent decides.
- The snapshot is a summarized state (position, HP, inventory changes, nearby mobs). The decision log carries it with every event; over MCP an event carries its text, its job result as data and the inventory change, and the agent asks `bot_status` for the rest.

**Interrupt rules**

1. L0 can interrupt at any time. Afterwards it either resumes the interrupted skill or reports failure upward. Today the reflex arbiter has this right, with two limits:
   - A flee leaves the body to a protective job (`dig_in`, `shelter`, `sleep`) once there is room to finish it (11 blocks to the nearest monster, 12 to a creeper), and that job then keeps it. A protective job that was already running when the flee starts is held back like any other until there is that room: finishing a dig-in with a zombie 6 blocks off got the bot killed in its hole every time. An agent that sent one has decided how the bot gets out of danger; before, the job waited unseen behind the flee.
   - A reflex that is closing the bot in finishes that, even when the reason it started is gone.
   - Getting to air (the surface reflex) comes before the other reflexes and neither limit holds it back: it takes the body from a protective job and from a dig-in in progress. It stops the job instead of pausing it (`job_finished`, failed, with `stopped_by: surface` in its data): the job took the bot under water, and resumed it did so again (a `gather` in a flooded pit went back down every 10 s, and one bot in ten drowned under a ledge on the way). It stops whatever job the bot has, also one that was waiting behind a flee when the flee took the bot under water: there the reason it gives (the job took it under) is wrong, and stopping it is more than is needed. A job sent while the bot swims up waits like any other and runs afterwards. A flee that was interrupted goes on afterwards as it was.
   - A job held back by a reflex says so: `job_paused` and `job_resumed` events, and `paused_by` in its status.
2. L2 switching has hysteresis.
3. LLM responses arrive asynchronously as plan updates. They are applied at a tick boundary, and only if they pass L2/L3 validation.
4. While waiting for the LLM, the current goal continues.
5. An LLM timeout never stops the bot.

### 5.6 Ideas to adopt

| Idea | Source | How Karakuri uses it |
|---|---|---|
| Separate talking from acting | Cicero | Chat replies are conditioned on "current goal and state"; chat never decides actions directly |
| Actions as code | CodeAct, Voyager, Code as Policies | The LLM writes short scripts that call the skill API. Validated scripts are saved and reused. This is the answer to "scripting is tedious" |
| Offer only what is feasible | SayCan | Show the LLM only skills whose preconditions hold (the server knows the exact state, so no learning is needed) |
| Tell the LLM about interruptions | Mindcraft | When a reflex interrupts, notify the LLM so it can re-decide. Resume the original work when idle |
| Plan and act in parallel | Parallelized Planning-Acting, Speculative Actions | The game never pauses while the LLM is thinking |
| Let the LLM only state goals | LLM+P | The LLM specifies goals; the planner does the exact decomposition |

## 6. Bot API primitives

**Observation**

- Self: HP, hunger, air, burning, fall speed, effects, equipment, inventory.
- Surroundings: block search by type and radius, entity list (hostile or not, distance, line of sight, reachable or not), light level, biome, time.
- The LLM gets query-style summaries.

**Actions**

- Low level: movement input, look, jump, sneak, sprint, attack, use, slot selection.
- High level: path movement (goal types, with settings for digging, scaffolding and acceptable falls), mining a given block, placing, crafting, smelting, equipping, eating, chest work, following, attacking, fleeing.
- All are cancellable async jobs that return completion or a failure reason.

**Events**: see `Event` in 5.5.

**Skill persistence**: saving, searching and versioning named scripts; execution logs; a sandbox; time limits.

**External interface**: MCP, Streamable HTTP with JSON responses, inside the BDS process (decided 2026-11-28: simpler than a sidecar and it reads game state directly).

- Calls that touch the game are queued to the server thread and awaited on the HTTP thread; waiting (`wait_for_event`, `wait_seconds`) never blocks the game.
- It listens on localhost only and rejects requests whose `Origin` is not local.
- Tools mirror the commands (spawn, goto, mine, gather, place, craft, eat, attack, collect, stop, status, and `clear_area`, `fill_area`, `farm`, `follow`, `give`, `obtain`) plus observation (`find_blocks`, `nearby_entities`, `get_block`). Low-level controls are added only when a need shows up. Commands and tools are two hand-written lists over the same job factories: commands need typed parameters for completion, so they are not generated from one table.
- A job replaces the current one; with `queue` it runs after it. A failed or stopped job cancels what is queued behind it, since those steps assumed it worked.
- What a path may place is the bot's standing order, not an argument of each job: `set_scaffold` (`keep`: blocks held back; `planks`: off by default, they are crafting material) applies to every job that walks, until changed. A job adds what it is getting for its own sake, for as long as it runs: a `gather` holds back what the blocks it breaks give, and an `obtain` the item each of its gathers is for (seen: a furnace's cobblestone pillared with on the way out of the dig, and two more digs for it). A flee ignores both, `shelter` and `dig_in` use what they need, and the surface reflex closes falling water off with whatever scaffold block the hotbar has, planks included. A job's result says what its paths placed (`path placed …`, `placed:<block>` in its data), so the inventory change of a craft can be told from the cost of getting to the table. It is the first setting of this kind (9, standing orders).
- `craft` takes `ingredients`: the crafts leading up to the item are planned and run too (5.2, L3). It is opt-in because it spends items the agent may want to keep.
- `find_blocks` takes a name, a comma list or a `*` pattern (`*_log`) and reaches 64 blocks sideways, 16 up and down. Perception follows the same-rules idea (8.1) loosely: within 16 blocks it sees through the ground (kept from the first version; mining needs it), farther out only blocks with a face open to the air, so a far tree or a cave wall counts but not an ore inside a hill. It scans square rings outward and stops once it has the `limit` nearest.
- MCP is request/response, so events cannot be pushed to the agent. `wait_for_event` (long polling with a cursor) fills the gap, and job tools accept `wait_seconds` to return the result in one call. The log keeps the last 2048 events; a reader that fell behind that is told how many it missed.
- Cost with several bots: path planning shares 1200 nodes a tick between the bots that plan (about half a tick at worst; one bot alone gets 800), and every wait holds one HTTP thread (the server library grows its pool to 32 or more).

**Script execution**: an agent calling one tool per action may be too slow. If using the MCP tools shows that it is, provide `run_script`, which runs a short script calling the skill API in one go. This needs an embedded language and a sandbox (Endbot used Luau). Not built: the night runs failed on survival, not on the number of calls. The cheaper steps came first: a job queue, `gather`, and `craft` with its ingredients. Task A took 68 jobs before them and 9 after (one run each), so the number of calls is not what calls for a script language now.

## 7. Scope of the first prototype

0. **Feasibility check (spike)**: done; results in [SPIKE-0.md](SPIKE-0.md). Crafting and furnaces have no API and were not checked. One `SimulatedPlayer` was spawned on 26.60.x to check:
   - Which APIs actually exist in the target version's `SimulatedPlayer.h`.
   - Whether nearby chunks and mobs keep running with no real player close by.
   - Whether mobs target the bot, and whether damage, death and respawn work.
   - Whether it picks up items, gets hungry, can eat and can sleep.
   - Whether breaking blocks takes survival-equivalent time and reflects the tool.
   - How crafting, furnaces and chests can be handled.
   - Whether `simulateNavigateToLocation` can dig, pillar up or bridge.

   These results decide how much of chapter 5 can be built.
1. A base that creates and drives `SimulatedPlayer` on LeviLamina. **Done**: `BotManager` spawns and removes named bots, pins respawn points, respawns dead bots, and runs one per-tick driver (observe → L0 → job step). Game pointers are never kept across ticks.
2. Reflexes and the basic L1 skills (move, mine, place, craft, eat, chest work). **Built**, except for the items under "Next"; the numbers behind each rule are in [VALIDATION.md](VALIDATION.md).
   - **Jobs**: `goto`, `mine`, `gather`, `place`, `collect_items`, `craft`, `smelt`, `chest_put` / `chest_take`, `eat`, `attack`, `sleep`, `shelter`, `dig_in`, `clear`, `fill`, `farm`, `follow`, `give`, `obtain`. Each is cancellable and ends in `done` or a failure reason, with its result as data: where the job left the bot (`bot_at`), the station `craft` or `smelt` used or placed (`table`, `furnace`), the drops a `gather` left on the ground (`left_behind`, a lower bound), what a box or a field holds when its job ends (`left`, `growing`, `bare`), what a `give` dropped and the player picked up (`gave`, `received`), the steps an `obtain` ran and the stations they used. A job that broke or placed blocks adds what that cost and where it left the bot (`blocks_broken`, `path_broke`, `level`, `way_out`; 5.4). Items move directly; recipes, stations and reach are respected (8.1). A station is placed in a free cell beside the bot that its body does not reach into, on the ground, a level down or up, or on leaves; where it is closed in (the hole of a dig-in) it goes into a gap the bot breaks into the wall (`core/Niche.h`). `mine` picks the best hotbar tool, takes one out of the pack when the hotbar has none that gets the block's drop, and refuses blocks the bot has no tool for.
   - **Pathfinder** (`src/core/Pathfinder.h`): resumable A* over a block-query interface with walk, step up, drop (up to 3), dig through, bridge, pillar, dig down and swimming along a water surface; no digging next to liquids or under falling blocks; scaffold blocks come from the hotbar, the cheapest first, as far as the bot's scaffold policy allows (6). `goto` executes one step at a time, confirming each step and replanning on mismatch, and walks through straight runs without stopping (a flat 30-block run takes 7 s, a player's walking speed). After a dig down it walks to the middle of the new cell: off the middle, the bot's edge rested on the block beside the hole and it did not fall. The search sees the world as it is when the plan is made, not as the plan's own breaks leave it, so a found path is cut before the first step that stands on a block an earlier step breaks (`soundSteps`), and the rest is planned from there. A block on the way is broken with the hotbar item that digs it fastest, asked of the item (`Item::getDestroySpeed`); `Block::getDestroySpeed` gives the same number for every item, and while the choice was made with it a path broke with whatever the bot held. `attack` still chases with the engine's navigation, which never goes past 16 blocks.
   - **Reflexes**: getting to air wins over blocking with a shield, that over putting out fire, that over flee, flee over fight, fight over eat; each has hysteresis. A shield in the pack is kept in the off hand, and blocking is sneaking behind it, facing what comes: a creeper within 4 blocks (or fusing within 7) with no other monster near and not in the middle of a flee, for at most 5 s, after which it is run from (a blast 2 blocks off left bots in iron at 6 of 20, none behind a shield); and a blaze's or a ghast's fireballs, from when a blaze that sees the bot shows it is charging (its flag comes on about 4 s before a volley) until half a second after the last fireball seen coming, facing the blaze, but not with a monster at hand, when outnumbered (those that shoot from out of reach, all within 60 degrees of each other, are faced however many: four blazes in front made a bot dig in at once and none was killed; or, in a flee from too many, until it calms down: blazes in sight counted 4, 2, 4 within half a second and block and flee took turns each tick), standing in fire, burning with water at hand (blocking cut a cauldron douse short), or at or under the flee health (a bot blocked three blazes from 14 to dead without running) (each fireball that hits burns for about 8 s, 7 health through iron; with two blazes, 10 of 10 bots behind a shield lived where 7 of 10 without did). The first (`surface`) starts with the eyes under water and two thirds of the air left (5 s under: a `goto` across a moat did not set it off), ends once the eyes have been out for half a second, and stops the job. It swims straight up, and closes falling water off over the bot's head where swimming does not lift it. Fight starts when hurt with a monster near and uses the best weapon. A monster here is any creature the game files as one, or any other creature but a player whose target is the bot (a hoglin is an animal to the game: with two after them, 8 of 10 bots died with the reflexes seeing no threat; counted, 9 of 10 lived). Flee starts at low health with a monster near (8 HP armed, 14 unarmed), outnumbered at any health (2 monsters unarmed, 3 armed), from a creeper within 4 blocks or already fusing, from an enderman after the bot within 64 (unless the bot is in all iron armor or better), and in a cloud that hurts (the dragon's breath) or where a dragon fireball flying at the bot will land, at any health, until 3 blocks clear of it. Every cloud seen had a radius of 6, so the bot runs 7 blocks from where a fireball will land before it lands; a cloud hurts from 5 blocks over the feet to 4 under them. In a cloud the bot sprints straight out instead of following a path (each hit knocks it about, and a path was replanned at every one), jumps a step as it comes to it, drops a way that took it less than 2 blocks in a second, and digs no hole there. It runs away from the dragon wherever it is, not past it (the breath lies on the side away from the dragon's body, and each hit knocks the bot away from the dragon; bots that ran toward a dragon near them ran back into the next cloud and died, and two that ran in clouds with none within 24 went a block a second and died), and in the End not across the exit portal's basin (one caught against its rim and pillar died there). Once fleeing, the bot keeps fleeing while a monster that is coming (the bot is its target, or it sees the bot) is within 16 blocks: ending it with pursuers still walking up left the bot standing until they caught it. It runs for the point on a ring 10 blocks out whose way keeps farthest from the monsters, a point reached by a straight walk that keeps 3 blocks clear before one through walls (in a cave a bot ran for points through the rock, planning a second each time and standing while it did). Last comes rest: a bot with a job below 10 health, nothing near and hunger at 18 or more digs in and waits until 16, or until hunger drops under 18 and health stops coming back, and the job goes on; not a job that takes the bot out of danger itself, nor the dragon fight, which waits out of the middle on its own (a bot walked back into a cave at 9 health and was shot dead). A burning bot with a water bucket empties it at its feet and takes the water back (not in the Nether, where water boils away, nor in lava); in the Nether it sets a cauldron it carries down beside it (in a cell on fire when every cell beside it burns, hitting that fire out first: bots in a burning pit found no empty cell and burned on), fills it from the bucket and jumps in (a water cauldron there, within 8 blocks, is used again: one bot put itself out six times in one; an empty one is filled again from another bucket; with a spare water bucket the cauldron is broken and picked up after the douse to be set down at the next fire, since a bucket takes the water back only from a full one and a body in it leaves it less than full), hitting out a fire block it stands in on the way; in a shaft or the hole of a dig-in it first digs out the cell beside it and the two over that, and the block over its own head, room for the jump over the rim (with one cell dug, bots filled the cauldron and never got in); without water, it hits out the fire block it stands in, as a player does by hitting the top of the block under it (in a shaft it had dug a bot had no cell to step to and burned to death), else walks to the middle of a cell beside it (one burned from 9 to 0 by a lava lake with the bucket in its pack; bots stood in a fire block until dead). While blocking, fire beside the feet is hit out too: fireballs set the ground around a blocking bot alight, and it was lit again each time. A cloud or a creeper close comes first. Where the bot fled from too many monsters, or died, is kept for 15 minutes (`core/Danger.h`), and its gathers and prospects leave blocks within 16 of it: one dark cave killed three bots that went back to its ore after each flee, armored or not.
   - **What each monster is** (`profileOf`): monsters that shoot count as threats from 14 blocks, others from 6. Creepers are kept away from and never fought (a wooden sword does not kill one before it blows); only one that sees the bot counts. Spiders keep up with a sprinting bot, so an armed bot keeps fighting one at low health instead of running; unarmed, nothing tried worked, and agents are told to make a sword. Endermen and zombie pigmen count only once they are after the bot: an angry one may be after something else (in the End up to four were around at once, none after the bot), and hitting it turns it on the bot. A gaze guard keeps the head off an enderman's (it checks the current view and the pending look intent), except under a carved pumpkin, where looking at one is harmless. One after the bot starts the flee at any health, which digs in where the bot stands (it cannot be outrun); by hand the bot mostly loses that race. In all iron armor or better it is fought instead: the armor takes most of its hit, and in the End, where endermen are everywhere, running from each left no time for the dragon. The dragon itself is left to `fight_dragon`: the reflexes neither run from it nor fight it (it flies, so running opens no gap, and the fight reflex chased it until it got away, 13 times in one fight).
   - **Fleeing**: among a ring of destinations with safe ground, the one whose way and end keep farthest from every monster (creepers weigh double); sprinting when hunger allows, and hitting whatever catches up whenever the attack is ready, without stopping. It digs in once the nearest monster that is walking up is far enough to finish (2.6 blocks for every second the dig takes, about 11 for dirt by hand; 12 from a creeper; one that shoots does not count, since it need not arrive and running from it only gives it time), or at once when cornered or chased by something it cannot outrun (an angry enderman, or nothing but monsters that shoot: a flee from blazes hovering 10 blocks off waited for that room in their volleys and burned to death; but blazes within 5 blocks are run from first, as they strike at hand too and knock the bot off its hole: 9 of 10 dig-ins begun 2.2 blocks from five blazes failed), and only where digging is quick. A dig-in that has started is finished. A job the flee paused is stopped, not resumed, when the flee ends in a hole.
   - **Closed in** (`core/Pocket.h`): the open cells around the bot form a pocket of at most 48 cells with solid blocks on every side and no monster in it. While closed in, monsters do not count, so the reflexes stand down. It holds for the 1x1 hole of a dig-in, one widened from inside, and a shelter; a monster pressed against the outside of a wall does not count as inside.
   - **Standing orders**: what an agent or a player sets once for a bot: the scaffold policy (6), and `resume`, off by default: a job that a flee stopped by digging the bot in is started again by the mod 30 s after daybreak (by day 30 s after the stop, then 1, 2, 4 and 8 min), five times at most. Only a job that starts over from what the bot holds is taken up again (`obtain`).
   - **Staying alive otherwise**: `sleep`, `shelter` (walls from scaffold blocks, on ground it puts under them where a ledge leaves none, in the nearest cell where no mob or player stands in a cell of the wall: it never takes the other in), `dig_in` (a 1x1 hole three deep, capped with the dug dirt; refuses with a monster next to the bot); an idle bot surfaces in water; the respawn point is pinned to solid ground and stays there (same rules: only a bed moves it), and the `respawned` event says how many monsters wait there. `dusk`, `night` and `day` events let an agent plan the night.
   - **Next**: `clear`, `fill`, `farm` and `obtain` beside a real player (`follow` and `give` were, once), how a `follow` is going as something an agent can read, an `obtain` whose material is not around (it fails; nothing explores or digs down for ore), an `obtain` under the ground (it makes a stone sword before it goes for ore; not seen to help yet. by day in the generated world it made the iron pickaxe from four places in 2 to 4.4 min with no agent; through a night, with `resume` on, it sat the dark out in its hole and went on at daybreak: in one trial it died to three zombies in the cave the ore was in, the raw iron in hand; in another three flees by day used the order up; in the third it had the pickaxe 3.4 min after daybreak with no monster near), a witch (its poison took a bot to 1 health three times over, and the bot neither fights it nor has food to wait it out), a box beside or under water (`fill` leaves water as it is; `clear` digs into it), a field's water and a second visit to it once the crops are ripe, a respawn point with monsters around it on uneven ground (three lives of 5 to 10 s in night run 17; on flat ground, with the flee hitting back at what catches up, the scenario for it went from 6 deaths in 30 trials to none), a bot that respawns over the flooded pit it died in (it drops back in, is held under the water's top with air over it, and drowns again whatever it holds), the ground under a digging bot (nothing looks for a cave under the block it breaks: a fall cost 11 points of health in the fourth task C run), what is left around water (`gather` keeps out of it under the ground only: on open ground it digs into it and is stopped there; kept from sinking it dug on, so it is not kept afloat, and sinks between its paths in a pond too; `place` refuses a cell with water; a bot more than two blocks under the surface has no path; the way out of a shaft takes two replans), a bot under water with more over its own column than it can break in the air it has (the reflex breaks the block over its head since an `obtain` for 128 cobblestone drowned a bot under dirt, by day on peaceful; seen with one block of dirt only), an angry enderman (7 of 20 lived), monsters that keep up with an unarmed bot (spiders, baby zombies), a bot caught in an open hole (it neither fights nor climbs out), killing creepers (hit and back off; only an iron sword was seen to kill one before it blew), a camped respawn point, diving, armor, ranged combat, and the L0 hazards (5.2).
3. Expose this as MCP and use Claude Code itself as the first agent. No LLM inside the mod: the fastest way to see how practical it is. **Done** (see "External interface" in 6); `run_script` is postponed until MCP use shows the need.
   - This is a prototype exception: Claude Code (in the L5 role) calls L1 skills directly. The 5.5 rule "L5 does not drive L1 directly" applies once L3 exists.
   - Event waiting is built here too; `run_script` is not (6).
4. Manual control through commands with completion, and forms. **Built; the forms were opened from a client once and every button tried (a mistyped name was not). A job started there tells the player in chat how it ended, since a craft without its materials and a sleep by day said nothing; the player has seen those messages. A job started with a typed `/kr` command tells the player who ran it the same way (seen from a client before that: an `obtain` ended and nothing said so); that message has not been seen by a player yet**: `/karakuri` (`/kr`) has a typed subcommand for every job, with bot-name completion. `/kr menu` sends the player a form with the bots, then one with what the chosen bot can be told without coordinates (come to me, follow me, stop, give me an item it carries, get an item, gather blocks, craft, eat, sleep, take shelter); the jobs that need a name ask for it and a count in a second form. Server-side forms stay this small (see the client mod under "Added afterwards").

**Added afterwards**

- L2 Utility AI
- L3 HTN/GOAP
- Skill library
- Cicero-style chat
- Calling an LLM from inside the mod
- Client mod (built on LeviLamina Client, like Lamium. Server-side forms stay minimal; players with the mod get a dedicated UI)

**Postponed**

- Distillation into small models
- Behavior cloning and reinforcement learning for combat
- Data generation through self-play

## 8. Decisions (2026-11-27)

### 8.1 Same rules as players; direct means are allowed

"Same rules" and "same inputs" are treated separately.

- **Kept (rules)**: recipes and material use, crafting tables and furnaces within reach, break times and tool differences, reach distance, inventory capacity, hunger.
- **May be direct (means)**: container GUI slot clicks need not be imitated; inventories can be moved server-side. Rules such as "only nearby containers that can be opened" and "move only what fits" are still checked.
- **Rule-breaking operations**: giving items, teleporting and the like are separate debug commands for administrators only.

Three reasons:

- Breaking the rules would make it no different from creative mode, defeating the point of targeting survival.
- It stays fair to other players in multiplayer.
- Evaluations and training data keep their meaning in the real game.

### 8.2 Development and prototyping on native Windows

- Development and prototyping run on native Windows. Running on Linux is checked later with Wine.
- Parts that do not depend on BDS (planner, script execution, MCP) are written OS-independently, to ease a move if a native Linux LeviLamina appears.

### 8.3 Representative tasks (core of the evaluation suite)

| # | Task | Mainly exercises | Pass condition |
|---|---|---|---|
| A | Make an iron pickaxe from a fresh world | Planning, crafting chains, mining, furnace, pathfinding | Obtained within a time limit (e.g. two in-game days) without dying |
| B | Survive a night while working (e.g. while gathering wood) | Reflexes, combat, interrupting and resuming work | Alive in the morning, and the work has properly resumed |
| C | Deliver resources requested in chat to a chest (e.g. "two stacks of cobblestone in this chest") | Dialogue, instruction parsing, containers, long tasks | The given chest holds the given amount |

- Spike 0 showed the body mechanics these tasks need work. Crafting, furnaces and container transfer must be built in the mod (8.1).
- The order of the first skills is decided by what these three tasks need.

**The far goal: an agent kills the Ender Dragon, reliably** (decided 2026-12-06). It holds nearly everything a player is asked for (diamonds, obsidian, the Nether, blazes, endermen, a long trip, ranged combat), and it is one plain measure of "can play the game". Netherite lies on the same way (diamonds, obsidian, the Nether), so it is a waypoint, not another branch. Sponges are another branch (ocean monuments, fighting under water) on the body's weakest ground (water), and wait.

The way there is a ladder of tasks after A, each scored from the decision log like A to C, each one a step past the last:

| # | Task | New for the bot | Pass condition |
|---|---|---|---|
| D | A diamond pickaxe from a fresh world | Finding what is not around (`obtain` fails when nothing is in reach), going deep, lava, caves | Obtained within a time limit, no death |
| E | Into the Nether and back | Obsidian (or a cast portal with buckets), lighting it, the Nether's ground, fire and lava | Back in the Overworld with an item from the Nether |
| F | Blaze rods (and netherite on the side) | A fortress, monsters that fly and shoot, armor | The rods in the inventory |
| G | Eyes of ender | Ender pearls from endermen | The eyes in the inventory |
| H | Into the End | Following eyes to a stronghold far away, the portal room | The bot in the End |
| I | The dragon | The crystals (bow), the sword while the dragon sits, its breath, the exit portal | The dragon dead, the bot back in the Overworld |

- Each task gets a prepared start besides the fresh world: a world template and the items an earlier task would leave, set up by the admin commands of 8.1, the way `tools/scenario.py` sets up arenas. A run from nothing to the dragon takes hours, so it is the final check, not how each step is tuned.
- Spike 1 ([SPIKE-1.md](SPIKE-1.md)) checked that the body allows the way: portals both ways, the bow, buckets, flint and steel, eyes of ender, an eye into a frame, armor, a bed exploding in the End, and the dragon attacking a bot. The exit portal and a respawn into another dimension wait on a client, and the mod finishes them (4.2).
- Gear from nothing (D, and what F, G and I need): `obtain` plans a diamond pickaxe from an empty inventory (an ore not in sight is prospected for at the height it is common at, and past ore in sight that a gather would not break), and makes iron armor before the ores an iron pickaxe digs (diamond, gold, redstone, obsidian) and before endermen and blazes, then a shield when six planks' worth of wood and an iron ingot are in the pack (a bot down a mine or in the Nether is not sent back for wood): deep caves killed bots in no armor. A bot puts on armor it carries when it beats what it wears (never over the dragon fight's pumpkin). Drops no recipe makes (feathers, string, ender pearls, blaze rods, meat) come from `hunt`, which kills the nearest grown entity of a type and picks up what falls (with none within 48 blocks it walks out in 48-block legs of a spiral and looks again, up to eight; one farther than 12 is walked up to on a path first, since the attack's own navigation reached none 44 blocks off), and which `obtain` plans as a step, so arrows, a bow and eyes of ender can be planned; blazes and ghasts are shot when there is a bow. Without an agent a diamond pickaxe came from nothing in 3 of 12 runs (7.6, 15.5 and 15.2 minutes); the others were stopped by reflexes, by water beside an ore and by a planner loop (nuggets from ingots and back, fixed), or died in caves, four of them in the one large dark cave the reset world has near spawn (VALIDATION.md 2026-12-08). Pearls and rods in the numbers twelve eyes take are not worked out.
- Into the Nether (E) and to the blazes (F): `obtain` gets obsidian by mining it with a diamond pickaxe, where lava already met water, or casts it with a water bucket on lava in sight when there is none or its gather failed (the gather breaks obsidian beside water, since only lava is a danger to the obsidian's cell). `build_portal` picks the frame's place from the cells around the bot (`portalSite` in `core/Portal.h`): solid ground under the bottom row, no liquid in or next to it, not in the bot's own column, the fewest blocks to clear, and a side whose two cells in front can be stood in; it clears the box and the front, puts ground under the front where there is none, builds and lights it, and steps the bot out of the frame's plane to the middle of the cell in front (a bot whose body reached into the plane from a tunnel's side could not be lit around). Without an agent, from spawn in iron with a diamond pickaxe, a water bucket and flint and steel, 10 obsidian came in 9 of 11 full runs (6.4 to 12.3 minutes) and the last two of three went through and back in 7 and 10 minutes; the two deaths were creeper blasts in the cave under spawn in the first minute (VALIDATION.md 2026-12-08). Blazes are only in a fortress: in the Nether the hunt for rods first prospects for nether bricks and walks to them, and the obtain ends with "no Nether fortress found" when the prospect does not find them; a hunt walks no search legs for blazes. The fortresses of the lab world's Nether lie 390 to 610 blocks from its middle (by `locate`, the tests' oracle), far past the prospect's eight 32-block legs; a bot tunnels through the Nether at about a block a second. With a shield and a bow, a hunt walks to where the blaze it cannot shoot first sees it, and picks up what the fight reflex killed with the sword once none is in sight (two blazes in the open: all alive, a rod in 4 of 10). A hunt at 12 health or under with one it hunts after the bot within 16 blocks digs in, eats in the hole while hunger is under 18, and comes out at 18 or after 90 s (`core/HuntGround.h`): fortress probes had mostly died after fighting at the spawner down to the flee health of 8. A hunt sent while the bot is closed in under 18 health waits there the same way first, and a blaze within 3 blocks and in sight is struck with the sword rather than shot (the bow mostly found no clear shot at one so near). Beside a fortress's blaze spawner, five bots died in under 3 minutes, four of them burning after a fireball or a fire block; water does not stay in the Nether, but a water cauldron does, and a bot stepping into one stopped burning. Finding a fortress, fighting at a spawner and putting fire out in the Nether are not worked out.
- The dragon (`fight_dragon`, `kr dragon`; `tools/dragon_run.py` gives it to an agent from the prepared start): a fresh End loaded around its middle has a crystal on each of its ten pillars, two of them in cages of iron bars. The fight wears a carved pumpkin from the inventory in place of the helmet and puts the helmet back once the dragon is dead: endermen do not turn on a player who looks at them under one, and in the End they are everywhere (without one, 4 to 51 enderman hits a fight and most of the deaths; with one, none in 39 of 41 fights; in the other two, one angered before the fight began). The crystals go first, one at a time until it is down or given up (the nearest picked anew each tick sent bots to and fro between two crystals' places for up to 19 minutes), each shot from the ground where the low arc clears the pillar's edge (a high arc goes about 5 blocks long or short per degree of pitch, so it is the last resort), from a place out of the breath and away from the portal where it can be; the two in cages are left by default and the dragon heals from them between its sits, which makes the fight longer (with the pumpkin, the dragon died in 38 of 41 fights from the prepared start, 35 of 37 on `d519c817…`, `7789a6e3…`, `fd9babc5…` and `b596602c…`, 17 of 19 with an agent, where two bots died in clouds away from the portal on `7789a6e3…` and none in the 13 fights since; without the pumpkin, in 5 of 6 on `7789a6e3…`; with one crystal kept at a time, in 4 to 14 minutes; VALIDATION.md 2026-12-07). Opening a cage (`kr dragon <bot> cages` only; agents are not offered it) means a column of blocks beside it, walled in on three sides, at nearly full health and with the dragon away; before the walls, up there the dragon flying past knocked a bot off twice and its breath, lying on the cage's top, killed one, in three trials, and an agent that asked for it when the dragon's healing looked like a stuck fight lost its bot the same way; with the walls it has not been tried. The sitting dragon takes no damage from arrows, so it is hit with the sword from behind, away from where its head breathes, from a place out of its breath and not reached through it (a path from afar, a straight walk the last few blocks); a diamond sword mostly took 3 a hit from any part, head included (now and then far more; why is not known). It is shot only when it flies near. The fight sends `job_note` events as it goes (crystals down, the dragon sitting and flying off, the bot down to 8 health), reports the bot's lowest health, and a death names where the fight was (the dragon's health then); a wait for events that comes back empty for one bot says what its job is doing (agents had filtered to the job's end and polled `bot_status` for that). Afterwards `enter_portal` walks to the middle and waits for the exit portal to form, and for the breath left on its rim to go; it says when the bot comes out at night (the fight takes long enough that all six agents' bots did). The prepared start gives diamond armor, a diamond sword, a bow, 192 arrows, an iron pickaxe, food, cobblestone and a carved pumpkin; the agent's own way there will have less: in iron armor with an iron sword and 64 arrows the dragon died in 6 of 6 fights without an agent, in 30 to 56 arrows, with the bot down to 3 health in one. Coming through an End portal, the bot lands on the obsidian platform 100 blocks out, where the game has not loaded the dragon (things move only within 4 chunks of a player); the fight walks toward the middle until it sees it, and before it calls the crystals done it looks once from 12 blocks off the middle, where every pillar is in range (from one side a bot saw and shot the crystals there and fought a dragon healing from the other six). From the Overworld beside a portal, with a pumpkin and two iron ingots to carve it with, the dragon died in 29 of 30 runs, 14 of 14 with an agent that made the carved pumpkin itself (4 of those in iron armor with 64 arrows); the one bot that died had set off at 10 health past the middle for its next crystal while the dragon was there, and below 12 the crystal phase now waits out of the middle until 16.
- The way into the End (`find_stronghold`, `fill_portal`, `throw_eye`; `kr stronghold`, `kr fillportal`, `kr eye`; `dragon_run.py --stronghold N` puts the bot N blocks short of the stronghold with 20 eyes and the Overworld kit): a thrown eye flies about 12 blocks toward the stronghold's `locate` point, to within a degree, and is picked up when it drops (one throw in three). `find_stronghold` throws one, walks 48-block legs along a line 60 blocks to the side of the first so the second throw's line crosses the first at an angle, and once two lines cross (`strongholdGuess` in `core/Stronghold.h`, the least-squares crossing of the lines, refusing a point behind a throw or lines nearly parallel) walks to the crossing, throwing again halfway each time to narrow it, digs down 15 blocks at a time and looks for portal frames, and walks to them once in sight. It does not walk the lines from far off: two lines from throws 300 blocks apart, with the eye's error of a degree, can cross over a thousand blocks off when the stronghold is 3000 away, so it walks until the lines meet at a wide angle. A long walk is mostly swimming where the line crosses the sea. `fill_portal` puts an eye in each empty frame within 48 blocks, one use every 8 ticks (uses 2 ticks apart were ignored) and from beside a frame that did not take one; done when the portal blocks are there. From 500 blocks out in daylight and peace, the lines crossed 2 blocks from `locate`'s point after four throws and 4.8 minutes, and with the portal filled the bot went through to the End (VALIDATION.md 2026-12-08). The stronghold is found by the eyes the bot carries; `locate` is the tests' oracle only. In normal difficulty its dark halls hold zombies, skeletons, creepers and the portal room's silverfish spawner, and the reflexes as they were made for the surface kept stopping the jobs there: an armored, armed bot now fights three monsters and runs from four, silverfish never make it outnumbered, one that shoots counts from afar (14 blocks, 16 for an armed bot: a skeleton shot one ten times from 15) only when it sees the bot (not from the next hall), paths keep 4 blocks from creepers, and a creeper right beside the bot counts and is hit even when its sight of the bot flickers. A job a reflex stopped is sent again; `find_stronghold` then looks for the frames before it throws (at its feet and 20 blocks down), and goes back to where its lines crossed before rather than throwing from the start. A bot low on health with nothing near and under 18 hunger eats to heal (health comes back only from 18), the block a path climbs on and the sword are brought to the hotbar when they are not there, and a bot at 8 health or less sends a `job_note` whatever its job. From 500 blocks short in normal difficulty, the whole way to the dragon and home passed in 3 of 4 runs without an agent (2 of 2 since the last of those rules) and 6 of 6 with one (the first with the reflexes turned off by the agent in the halls, before the last of those rules), in 11 to 22 minutes.

## 9. Open questions

- Whether `run_script` is needed, and if so its embedded language and sandbox (Luau, JS, Lua, ...).
- How an agent hands the mod a standing order ("dig in at dusk", "never leave the base") instead of reacting to events seconds late. The yield rule (5.5) and the scaffold policy (6) are two cases, each built by hand; the general form is the `Goal` contract of 5.5.
- Whether the reflex thresholds should come from a table per monster (speed, damage, reach) instead of rules found one fight at a time; the scenarios can now tell whether a change helps.
- Which other jobs the `resume` order (7) should take up again, and on what besides daylight: only `obtain` starts over today, by the clock; a `clear`, `fill` or `farm` could, and a witch or a cave does not go away at daybreak.
- Which goals of chapter 3 get a representative task of their own (8.3 has none for terraforming, farming or going along with a player; the scenarios measure the jobs, not an agent using them).
- Whether `obtain` grows into the planner of 5.2 (goals with preconditions and effects, more than items) or stays a chain over the inventory with the agent planning the rest.
- API keys and cost if the mod calls an LLM itself.
- Remaining behavioral differences from real players (achievements, statistics). The held-item display and the invisibility after death that CFSP deals with were not seen from a client; fighting, eating, sleeping and swimming have not been watched yet.
- When Mojang removed symbols from BDS (no primary source found; does not affect the implementation).

## 10. References

**Platform**

- LeviLamina: https://github.com/LiteLDev/LeviLamina , https://levimc.org/LeviLamina/
- PreLoader: https://github.com/LiteLDev/PreLoader
- bedrock-runtime-data: https://github.com/LiteLDev/bedrock-runtime-data
- Endstone: https://github.com/EndstoneMC/endstone
- CFSP: https://github.com/CoralFans-Dev/CFSP
- endstone-bot: https://github.com/ReallocAll/endstone-bot
- bedboo: https://levimc.org/bedboo/
- Script API SimulatedPlayer: https://learn.microsoft.com/en-us/minecraft/creator/scriptapi/minecraft/server-gametest/simulatedplayer

**Minecraft AI agents**

- Mindcraft: https://github.com/kolbytn/mindcraft
- MineCollab: https://arxiv.org/abs/2504.17950
- Voyager: https://arxiv.org/abs/2305.16291
- Odyssey: https://arxiv.org/abs/2407.15325
- Project Sid: https://arxiv.org/abs/2411.00114
- Parallelized Planning-Acting: https://arxiv.org/abs/2503.03505
- mineflayer-pathfinder: https://github.com/PrismarineJS/mineflayer-pathfinder
- Baritone: https://github.com/cabaletta/baritone
- GITM: https://github.com/OpenGVLab/GITM
- JARVIS-1: https://arxiv.org/abs/2311.05997
- Optimus-1: https://arxiv.org/abs/2408.03615
- STEVE-1: https://arxiv.org/abs/2306.00937
- VPT: https://arxiv.org/abs/2206.11795
- minecraft-mcp-server: https://github.com/yuniko-software/minecraft-mcp-server

**Other fields**

- Figure Helix: https://www.figure.ai/news/helix
- GR00T N1: https://arxiv.org/abs/2503.14734
- π0.5: https://arxiv.org/abs/2504.16054
- Gemini Robotics 1.5: https://deepmind.google/blog/gemini-robotics-15-brings-ai-agents-into-the-physical-world/
- SayCan: https://say-can.github.io
- Code as Policies: https://arxiv.org/abs/2209.07753
- Nav2 BT Navigator: https://docs.nav2.org/configuration/packages/configuring-bt-navigator.html
- Three-layer architecture (Gat): https://u.cs.biu.ac.il/~galk/teach/current/intsys/readings/on-three-layer-arch-tla-1998.pdf
- GOAP in F.E.A.R.: https://pages.cs.wisc.edu/~dyer/cs540/handouts/gdc2006_orkin_jeff_fear.pdf
- HTN in Decima: https://guerrilla-games.com/read/htn-planning-in-decima
- PUBG Ally (NVIDIA ACE): https://developer.nvidia.com/blog/how-krafton-built-pubg-ally-a-co-playable-character-powered-by-nvidia-ace/
- SIMA 2: https://arxiv.org/abs/2512.04797
- Cradle: https://arxiv.org/abs/2403.03186
- OpenAI Five: https://cdn.openai.com/dota-2.pdf
- Cicero: https://noambrown.github.io/papers/22-Science-Diplomacy.pdf
- CodeAct: https://arxiv.org/abs/2402.01030
- LLM+P: https://arxiv.org/abs/2304.11477
- Speculative Actions: https://arxiv.org/abs/2510.04371
- TinyAgent: https://arxiv.org/abs/2409.00608
