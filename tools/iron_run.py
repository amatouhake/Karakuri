# Sets up and runs one agent run of representative task A (docs/DESIGN.md 8.3): an iron pickaxe from
# nothing, against a server started with bds_driver.py.
# Usage: python -I iron_run.py <workdir> <report.txt> <decisions.jsonl> [--bot smith]
#                              [--setup-only | --check-only]
#
# The run passes when, from the run's setup on, the bot spawned once, never died, and its inventory
# held an iron pickaxe within two in-game days (48000 ticks) of the spawn: printed as PASS or FAIL
# at the end, with the number of jobs started and the ticks it took. The score is read from the
# decision log (mods/Karakuri/data/decisions.jsonl): the inventory in the state attached to every
# event, not the wording of any message.
#
# Conditions as in the first run (docs/VALIDATION.md, 2026-11-28): peaceful, daytime with the
# daylight cycle off, and no crafting table, furnace or chest left within 64 blocks of the spawn,
# so the bot has to make its own. Start from a reset world (tools/world_reset.py).
import json, os, shutil, subprocess, sys, time

work, report, decisions = sys.argv[1], sys.argv[2], sys.argv[3]
bot = sys.argv[sys.argv.index("--bot") + 1] if "--bot" in sys.argv else "smith"
here = os.path.dirname(os.path.abspath(__file__))
cmd_path = os.path.join(work, "cmd.txt")
MARK = "iron_run:setup"
GOAL = "minecraft:iron_pickaxe"
LIMIT = 48000  # ticks: two in-game days

def send(*lines, wait=0.5):
    with open(cmd_path, "a", encoding="utf-8") as f:
        for line in lines:
            f.write(line + "\n")
    time.sleep(wait)

def check():
    lines = []
    for raw in open(decisions, encoding="utf-8", errors="replace"):
        try:
            lines.append(json.loads(raw))
        except ValueError:
            pass
    setup = max((i for i, l in enumerate(lines) if l.get("kind") == "mark" and l.get("detail") == MARK), default=None)
    if setup is None:
        return print("FAIL: no setup mark in the decision log")
    mine = [l for l in lines[setup + 1:] if l.get("bot") == bot]
    spawned = [l for l in mine if l["kind"] == "spawned"]
    if not spawned:
        return print("FAIL: the bot never spawned")
    deaths = sum(l["kind"] == "died" for l in mine)
    got = next((l for l in mine if l.get("snap", {}).get("inventory", {}).get(GOAL, 0) > 0), None)
    ticks = got["tick"] - spawned[0]["tick"] if got else None
    # Jobs up to the pickaxe (all of them when it never came): what the agent had to send.
    jobs = sum(l["kind"] == "job_started" and (got is None or l["tick"] <= got["tick"]) for l in mine)
    failed = sum(l["kind"] == "job_finished" and l.get("state") == "failed" and (got is None or l["tick"] <= got["tick"]) for l in mine)
    ok = got is not None and deaths == 0 and len(spawned) == 1 and ticks <= LIMIT
    took = f"after {ticks} ticks ({ticks / 1200:.1f} min of game time)" if got else "never"
    print(f"{'PASS' if ok else 'FAIL'}: iron pickaxe {took}, deaths {deaths}, spawns {len(spawned)}, jobs started {jobs} ({failed} failed)")

if "--check-only" in sys.argv:
    check()
    sys.exit(0)

send("difficulty peaceful", "gamerule dodaylightcycle false", "gamerule doweathercycle false", "weather clear", "time set 1000")
send("tickingarea add circle 0 64 0 4 kr_iron_setup true", wait=8)  # 4 chunks: 64 blocks around the spawn
# Stations left by earlier runs would save the bot the work the task is about. `fill` takes at most
# 32768 blocks, so the area goes in cubes of 32.
for station in ("crafting_table", "furnace", "lit_furnace", "chest"):
    for x in range(-64, 64, 32):
        for z in range(-64, 64, 32):
            for y in (40, 72):
                send(f"fill {x} {y} {z} {x + 31} {y + 31} {z + 31} air replace {station}", wait=0.03)
send("kill @e[type=item]", wait=1)
send("tickingarea remove kr_iron_setup", wait=1)
# The server takes the commands one a tick: wait until the mark is in the log, so the run cannot
# start (or be scored) before its setup is done.
size = os.path.getsize(decisions) if os.path.exists(decisions) else 0
send(f"kr mark {MARK}", wait=1)
for _ in range(60):
    with open(decisions, encoding="utf-8", errors="replace") as f:
        f.seek(size)
        if MARK in f.read():
            break
    time.sleep(1)
else:
    sys.exit("the setup mark did not reach the decision log")
if "--setup-only" in sys.argv:
    sys.exit(0)

prompt = open(os.path.join(here, "iron_prompt.txt"), encoding="utf-8").read().strip()
repo = os.path.dirname(here)
with open(report, "w", encoding="utf-8") as out:
    r = subprocess.run(
        [shutil.which("claude") or "claude", "-p", prompt, "--mcp-config", ".mcp.json", "--strict-mcp-config", "--allowedTools", "mcp__karakuri",
         "--max-turns", "200", "--output-format", "text"],
        cwd=repo, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT, timeout=2700,
    )
print("agent exited", r.returncode)
check()
