# Karakuri design notes (draft)

- Started: 2026-11-27
- Status: prototype. Steps 1 and 3 of the first prototype (7) are done and step 2 mostly: a bot manager, L1 skills (pathfinding, mining, building, crafting, smelting, chests, sleeping, shelter, digging in) and L0 reflexes (fight, flee, eat, creepers, crowds, endermen, spiders), driven by agents over MCP. Of the representative tasks (8.3), agents passed A once and B in 1 of 3 runs on the same build (night runs 11 to 13); C is not tried yet. What was seen on a server is in [VALIDATION.md](VALIDATION.md).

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

| Layer | Rate | Implementation | Role |
|---|---|---|---|
| L0 reflex | Every tick (20 Hz) | Fixed code with priorities | Escape lava, fire, falls, suffocation, falling blocks, low HP. Can always override the layers above |
| L1 execution | Every tick | Behavior tree | Run skills (move, mine, place, craft, smelt, eat, chest work, combat, follow). Pathfinding runs as an async node, with recovery branches for getting stuck |
| L2 selection | 2–5 Hz | Utility AI | Arbitrate between fight, flee, eat, sleep and keep working. Hysteresis prevents flip-flopping |
| L3 planning | Per event, every few seconds | HTN / GOAP | Break goals (e.g. an iron pickaxe) into skill sequences, checked against preconditions and effects. Crafting dependencies are solved exactly |
| L4 small model (optional) | About 1 Hz | 1–4B language model, structured output | Routine chat, mapping vague instructions to goals, choosing decomposition rules |
| L5 LLM | Tens of seconds to minutes, per event | Large LLM | Talking with people, long-term goals, generating code for new skills and HTN rules, reflecting on failures |

### 5.3 "Small model" means two different things

- **Small language model (L4)**: fast replies for chat and intent parsing. Precedent: PUBG Ally (a behavior tree for reflexes, a roughly 2B SLM for chat and intent). Once logs accumulate, distill it from a larger model.
- **Small control model**: only continuous control, such as combat spacing, bow aim and shield timing, leaves room to beat hand-written code. Postponed, in this order: collect logs with hand-written rules → behavior cloning → small-scale reinforcement learning. Avoiding lava and falls, pathfinding and eating are fine hand-written.

### 5.4 Keep the decision makers swappable

We do not decide up front whether to include a general decision model (a single learned model between the LLM and the reflexes that decides "what to do now"):

- Integrated models such as Optimus-3, JARVIS-VLA and SIMA assume large datasets, pixel input and Java Edition. They cannot be used as they are.
- Karakuri has no training data and no evaluation task suite yet.
- The server knows the exact state, so hand-written L2 and L3 can already be quite accurate.

Instead, three things are prepared from the start:

1. **Decision logs**: record a state summary, which layer and decider made the decision, the chosen action, and the outcome (success or failure, damage, time taken). These logs are the material for distillation and learning.
2. **Evaluation tasks**: tasks that can be scored automatically, such as "collect 16 logs", "survive the night" and "make an iron pickaxe". They measure whether replacing a rule with a model is worth it. A resettable world (e.g. copied from a template) makes every run start from the same conditions.
3. **A common decider interface (later)**: each layer's decider takes "input = state summary, output = chosen action plus confidence", so a rule, a small model or an LLM can be plugged in. This is not abstracted until a second implementation appears in the same layer, to avoid premature abstraction.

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
- Example kinds: `plan_failed`, `goal_done`, `threat`, `player_chat`, `stuck`, `damaged`, `health_low`, `death`, `inventory_changed`
- The snapshot is a summarized state (position, HP, inventory changes, nearby mobs).

**Interrupt rules**

1. L0 can interrupt at any time. Afterwards it either resumes the interrupted skill or reports failure upward.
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
- Tools mirror the commands (spawn, goto, mine, place, eat, attack, collect, stop, status) plus observation (`find_blocks`, `nearby_entities`, `get_block`). Low-level controls are added only when a need shows up.
- `find_blocks` takes a name, a comma list or a `*` pattern (`*_log`) and reaches 64 blocks sideways, 16 up and down. Perception follows the same-rules idea (8.1) loosely: within 16 blocks it sees through the ground (kept from the first version; mining needs it), farther out only blocks with a face open to the air, so a far tree or a cave wall counts but not an ore inside a hill. It scans square rings outward and stops once it has the `limit` nearest.
- MCP is request/response, so events cannot be pushed to the agent. `wait_for_event` (long polling with a cursor) fills the gap, and job tools accept `wait_seconds` to return the result in one call.

**Script execution**: an agent calling one tool per action may be too slow. If using the MCP tools shows that it is, provide `run_script`, which runs a short script calling the skill API in one go. This needs an embedded language and a sandbox (Endbot used Luau). Decided 2026-11-28: wait until MCP use shows the need.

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
2. L0 reflexes and the basic L1 skills (move, mine, place, craft, eat, chest work).
   - **Done**: jobs `goto` (engine navigation), `mine`, `place`, `eat`, `attack`, each cancellable and ending in `done` or a failure reason. Reflexes `fight` (when hurt with a monster near) and `eat` (when hungry) pause the job and resume it afterwards. Job bookkeeping and reflex arbitration are pure headers in `src/core` with unit tests.
   - **Done**: a pathfinder (`src/core/Pathfinder.h`): resumable A* over a block-query interface with walk, step up, drop (up to 3), dig through, bridge, pillar and dig down; no digging next to liquids or under falling blocks; scaffold blocks come from the hotbar. `goto` uses it and executes one step at a time, confirming each step and replanning on mismatch; `mine` and `place` walk within reach first.
   - **Done**: `craft` (the game's crafting recipes; a crafting table within reach for 3x3 recipes, found nearby or placed from the hotbar), `smelt` (a real furnace loaded with input and fuel from the inventory; the furnace does the smelting), `chest_put` / `chest_take` (a chest within reach) and `collect_items`. Items move directly; recipes, stations and reach are respected (8.1). `mine` picks the best hotbar tool.
   - **Done**: a flee reflex above fight and eat (low health with a monster near: run, pillar up when cornered); fights switch to the best weapon; `mine` refuses blocks the hotbar cannot harvest; swimming along water surfaces (planner and executor) and surfacing an idle bot; `sleep` and `shelter`; night/day events.
   - **Done**: `dig_in` (a 1x1 hole three deep, capped with the dug dirt) and an `enclosed` state: while walled or dug in, monsters do not count as threats, so the reflexes stand down. Flee picks among a ring of destinations with safe ground the one whose way and end keep farthest from every monster (creepers weigh double; pure, unit tested), sprints when hunger allows, and digs in once it has a gap (or when cornered) where that is quick; a job the flee paused is stopped, not resumed, when the flee ends in a hole. Monsters that shoot count as threats from 14 blocks, others from 6. Walks through straight runs without stopping at each block (a flat 30-block run now takes 7 s, a player's walking speed).
   - **Done**: creepers are kept away from, not fought. One within 4 blocks (measured in 3D, so one below or above counts too), or one already fusing, starts the flee at any health, and the flee runs until it is 16 blocks off; it digs in only with a creeper at least 12 blocks away (one closed about 2.6 blocks a second and lit its fuse at 3, and a quick dig takes 3 s). A creeper is slower than a walking bot, but one that stopped being chased came back after a couple of seconds. Fight and `attack` never pick a creeper: with a wooden sword the creeper exploded mid-fight and killed the bot from full health. Only creepers that can see the bot count (`Actor::canSee` to its eyes): none lit its fuse at a walled-in bot, and in an agent run a creeper behind dirt pulled a bot out of a sealed pocket to its death.
   - **Done**: outnumbered, the bot runs at any health instead of fighting: from 2 monsters near at once without a weapon, 3 with one (creepers aside), until fewer than that have been near for 5 s; the reflex event says why (`flee (3 monsters near)`). The respawn point stays where it is (same rules: only a bed moves it), so the `respawned` event says how many monsters wait there.
   - **Done**: spiders keep up with a sprinting bot. Armed, the bot keeps fighting one at low health instead of fleeing (the flee at 8 HP turned a won fight into a death twice; standing, it won 4 of 4 from 12 HP with a wooden sword). Unarmed nothing tried worked: fleeing, fighting, digging in once caught and digging in early each lost some trials from 12 HP, so the server instructions tell agents to make a sword; an open shaft three deep keeps a spider off once dug.
   - **Done**: endermen. Looking at an enderman's head angers it within 7 ticks, and an angry one hits for 7 once a second: an unarmed bot died 2 s after the first hit. Bots look wherever their skills point them, so after every tick a gaze guard turns the head to the ground on the far side when a calm enderman's head with a line of sight is within 25 degrees of the view (pure check in `core/Gaze.h`, unit tested; looking at the body from 10 blocks for 15 s did not anger one, looking at a point 1.5 blocks east of the head from 5.5 did). `simulateLookAt` does not turn the head at once: it leaves a look intent the player applies on its own tick, so the guard checks both the current view and the pending intent (`mLookAtIntent`). Checking only the view let a skill look at the head every other tick (98 of 300 ticks in a guarded stare, now 0), which likely explains one enderman found angry with the guard on. It runs with reflexes off too, and the debug `stare` probes bypass it. Calm endermen and zombie pigmen are not hostile: they are not counted as threats, not attacked by fight or `attack`, and `nearby_entities` reports them `hostile: false`. An angry enderman within 64 blocks starts the flee at any health (running cannot outpace one that teleports, but a capped hole held: angry ones at a dug-in bot teleported 20 to 30 blocks off, never hit it, and left the cap). `isAngry` alone counts, so one angry at another player also sends the bot running. `hurt` events name the attacker (`EntityAttack by enderman`).
   - **Done**: a `dusk` world event about 75 s before night, so an agent can finish up and take cover. A hole or shelter with a monster in the bot's own column is not `enclosed`, and `dig_in` refuses with a monster within a block (it had capped a pit a zombie stood in). Night runs are set up and scored by `tools/night_run.py`: task B (8.3) passes with no death and 3 logs mined after the `day` event.
   - **Next**: killing creepers (hit and back off; only an iron sword was seen to kill one before it blew), so that one that keeps coming back stops costing work time; diving, armor, ranged combat. `attack` keeps the engine's navigation: a chase never goes past 14 blocks, inside the engine's 16-block range.
3. Expose this as MCP and use Claude Code itself as the first agent. No LLM inside the mod: the fastest way to see how practical it is. **Done** (see "External interface" in 6); `run_script` is postponed until MCP use shows the need.
   - This is a prototype exception: Claude Code (in the L5 role) calls L1 skills directly. The 5.5 rule "L5 does not drive L1 directly" applies once L3 exists.
   - `run_script` and event waiting are built here too.
4. Manual control through commands with completion. **Started**: `/karakuri` (`/kr`) has typed subcommands and bot-name completion; it grows with the skills.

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

## 9. Open questions

- Whether `run_script` is needed, and if so its embedded language and sandbox (Luau, JS, Lua, ...).
- API keys and cost if the mod calls an LLM itself.
- Remaining behavioral differences from real players (achievements, statistics, the invisibility-after-death issue seen in CFSP).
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
