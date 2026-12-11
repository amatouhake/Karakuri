# Karakuri agent guide

Karakuri is a server-side LeviLamina mod (Minecraft Bedrock Dedicated Server,
Windows x64, C++20, clang-cl, xmake) that adds bots meant to be driven by AI
agents. This file is the working manual for coding agents.

## Where things are

- [docs/DESIGN.md](docs/DESIGN.md): goals, architecture, decisions, open
  questions. Read it before proposing structure.
- [docs/SPIKE-0.md](docs/SPIKE-0.md): what `SimulatedPlayer` was seen to do
  on a live server.
- [docs/SPIKE-1.md](docs/SPIKE-1.md): the same for the way to the Ender Dragon
  (portals, the End, bow, buckets, eyes of ender, beds).
- [docs/VALIDATION.md](docs/VALIDATION.md): what the mod was seen to do, per
  build. A server result goes there with the DLL hash.
- `src/core`: pure logic (jobs, reflex arbitration, the per-tick observation
  and the threat table, the closed-in check, the pathfinder search, craft
  planning, the next skill toward an item, the order a box is cleared and filled in, the column of rock a bot comes up in from under the lava sea, armor pieces by slot, the tool a way is dug with, what a
  field's cell needs, the block a closed-in bot breaks to make room for a station, the cells open to a gathering bot, where a shelter goes, whether a bot can walk back to the height a job started at, names typed into a form, the scaffold policy, inventory diffs) without game types, tested in
  `tests/` (the pathfinder and the closed-in check on ASCII maps).
- `src/mod`: game glue: `BotManager` (per-tick driver), `Jobs` and `PathJob`
  (L1 skills, path execution), `Crafting` (craft, smelt, chests, obtain), `Area` (clear and fill a
  box), `Farm` (tend a field), `Social` (follow, give), `Hunt` (kill animals or monsters for their drops), `Survival` (sleep, shelter, dig in), `Fortress` (the way to one through the Nether), `ComeUp` (up to it from under the lava sea), `World` (block classification for the
  pathfinder, block search), `Commands`, `Menu` (`/kr menu`, the forms), `Debug` (`/kr debug` probes), `Mcp`
  (the MCP server and its tools), `DecisionLog` (the JSONL log evaluation
  reads), `Game` (helpers, and `observe`, which fills the observation).
- `src/core/Events.h`: the thread-safe event log that `wait_for_event` reads.
- `spike/`: the feasibility probe mod. Throwaway code with its own
  `xmake.lua`.
- `tools/scenario.py`: repeats fixed cases (fights, a bot mining into water, jobs such as
  filling a pit or getting an iron pickaxe from nothing; no agent) on floating arenas and counts how they ended from the decision log. Run it before and after a
  change to reflexes or survival skills and put both counts in VALIDATION.md.
- `tools/world_reset.py`: puts the test world back to a saved template.
- `tools/night_run.py`: sets up an agent night run on that server (clears the
  spawn area's monsters through a ticking area), runs the prompt in
  `tools/night_prompt.txt` and scores it from the decision log.
- `tools/iron_run.py`: the same for task A (an iron pickaxe from nothing,
  prompt in `tools/iron_prompt.txt`).
- `tools/chest_run.py`: the same for task C (a stand-in player asks in chat
  for items in a chest, prompt in `tools/chest_prompt.txt`).
- `tools/help_run.py`: the same for the helper jobs (a stand-in player asks for stone cleared, a pit
  filled, a field tended, to be followed and handed bread; prompt in `tools/help_prompt.txt`).
- `tools/dragon_run.py`: the same for task I from its prepared start (an equipped bot on the End's
  main island kills the dragon and comes back through the exit portal; prompt in
  `tools/dragon_prompt.txt`).
- `tools/bds_driver.py`: runs a test server and forwards console commands
  from a file.
- Machine-specific paths: `AGENTS.local.md` if present (gitignored; never
  copy it into tracked files).

## Talking to the user

- Reply in the user's language. Code, comments, commit messages and repo
  docs are English.
- Do not claim runtime behavior nobody has seen. "It builds" is not "it
  works on the server". A result seen on the server goes into the docs with
  the build it was seen on.
- Decisions made in chat that affect the design go into DESIGN.md as the
  current state (rewrite the passage, do not append dated rounds).

## Build

```powershell
$env:PATH = "C:\Program Files\LLVM\bin;$env:PATH"   # LLVM 22 is required
xmake f -p windows -a x64 -m release -y
xmake build Karakuri                                 # -> bin/Karakuri/
xmake build KarakuriTests; xmake run KarakuriTests   # must print "all tests passed"
```

- Put logic that can be a pure function in `src/core` with a test first.
- Never keep `SimulatedPlayer*` or other game pointers across ticks; keep
  names, ids or positions and resolve them each tick.
- Confirm a skill's result from world state; some `simulate*` calls report
  success when nothing happened.
- Ask a job what it is through `Job::traits()`, never by comparing
  `describe()` strings; results that tools read go in `JobStep` facts.
- A new monster rule is a row in `profileOf` (`core/Observation.h`) and a
  scenario, not a new scan in the mod.

- Game types are in the SDK headers in the xmake package cache
  (`%LOCALAPPDATA%/.xmake/packages/l/levilamina/<version>/*/include/mc/`).
  Search there before guessing a name.
- Build notes and known environment problems: SPIKE-0.md, "Build notes".

## Rules

- Same rules as players (DESIGN.md 8.1): direct inventory manipulation is
  fine, but recipes, reach, capacity, break times and hunger are respected.
  Rule-breaking operations are admin-only debug commands.
- Never copy code from other mods. CFSP is AGPL-3.0 and Karakuri is
  LGPL-3.0: take ideas only.
- Run work that touches game state on the server thread.

## Git

- One logical change per commit. Subject: English, imperative, sentence
  case, about 70 characters.
- Work on a branch and do not push unless the user asks.
