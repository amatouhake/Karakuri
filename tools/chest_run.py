# Sets up and runs one agent run of representative task C (docs/DESIGN.md 8.3): deliver what a player
# asks for in chat to a chest, against a server started with bds_driver.py.
# Usage: python -I chest_run.py <workdir> <report.txt> <decisions.jsonl> [--bot vex] [--item cobblestone]
#                               [--count 128] [--setup-only | --check-only]
#
# The setup puts a stand-in player (a second bot, ann) near the spawn with an empty chest next to
# her. Once the agent has spawned its bot, ann asks in chat for `count` of `item` in that chest; the
# agent's prompt (chest_prompt.txt) does not say what she will ask. The run passes when the bot
# spawned once and its last chest job at that chest left at least `count` of `item` in it (the
# condition of DESIGN.md 8.3: "the given chest holds the given amount"): printed as PASS or FAIL at
# the end, with the deaths on the way, which do not fail the run but are what to look at next. The score is read from the decision log
# (mods/Karakuri/data/decisions.jsonl): a chest job reports what the chest holds, read back from it.
#
# Peaceful, daytime with the daylight cycle off, and no crafting table, furnace or other chest within
# 64 blocks of the spawn. Start from a reset world (tools/world_reset.py).
import json, os, shutil, subprocess, sys, time

def arg(name, default):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default

work, report, decisions = sys.argv[1], sys.argv[2], sys.argv[3]
bot, item, count = arg("--bot", "vex"), arg("--item", "cobblestone"), int(arg("--count", "128"))
here = os.path.dirname(os.path.abspath(__file__))
cmd_path = os.path.join(work, "cmd.txt")
MARK = "chest_run:setup"
ASKER = "ann"
REQUEST = f"{bot}, please bring {count} {item.replace('_', ' ')} and put it in the chest next to me"

def send(*lines, wait=0.5):
    with open(cmd_path, "a", encoding="utf-8") as f:
        for line in lines:
            f.write(line + "\n")
    time.sleep(wait)

def log_lines():
    lines = []
    if os.path.exists(decisions):
        for raw in open(decisions, encoding="utf-8", errors="replace"):
            try:
                lines.append(json.loads(raw))
            except ValueError:
                pass
    return lines

def this_run(lines):
    setup = max((i for i, l in enumerate(lines) if l.get("kind") == "mark" and l.get("detail") == MARK), default=None)
    return (None, None) if setup is None else (lines[setup], lines[setup + 1:])

def check():
    mark, run = this_run(log_lines())
    if mark is None:
        return print("FAIL: no setup mark in the decision log")
    where = mark.get("bots", {}).get(ASKER, {}).get("pos")
    if not where:
        return print("FAIL: the asker was not in the world at the setup")
    chest = f"{int(where[0] // 1) + 1},{int(where[1] // 1)},{int(where[2] // 1)}"  # set next to her, at her feet
    mine = [l for l in run if l.get("bot") == bot]
    spawned = [l for l in mine if l["kind"] == "spawned"]
    if not spawned:
        return print("FAIL: the bot never spawned")
    deaths = sum(l["kind"] == "died" for l in mine)
    asked = next((l for l in run if l.get("kind") == "chat" and l.get("data", {}).get("from") == ASKER), None)
    if asked is None:
        return print("FAIL: the request was never made")
    at_chest = [l for l in mine if l["kind"] == "job_finished" and l.get("data", {}).get("chest") == chest]
    holds = int(at_chest[-1]["data"].get(f"holds:minecraft:{item}", 0)) if at_chest else 0
    done = next((l for l in at_chest if int(l["data"].get(f"holds:minecraft:{item}", 0)) >= count), None)
    end = done["tick"] if done else None
    jobs = sum(l["kind"] == "job_started" and (end is None or l["tick"] <= end) for l in mine)
    failed = sum(l["kind"] == "job_finished" and l.get("state") == "failed" and (end is None or l["tick"] <= end) for l in mine)
    replies = sum(l.get("kind") == "chat" and l.get("data", {}).get("from") == bot for l in run)
    ok = holds >= count and len(spawned) == 1
    took = f"{(end - asked['tick']) / 1200:.1f} min of game time after the request" if done else "never complete"
    print(f"{'PASS' if ok else 'FAIL'}: chest at {chest} holds {holds} of {count} {item} ({took}), deaths {deaths}, "
          f"spawns {len(spawned)}, jobs started {jobs} ({failed} failed), chat replies {replies}")

if "--check-only" in sys.argv:
    check()
    sys.exit(0)

send("difficulty peaceful", "gamerule dodaylightcycle false", "gamerule doweathercycle false", "weather clear", "time set 1000")
send("tickingarea add circle 0 64 0 4 kr_chest_setup true", wait=8)  # 4 chunks: 64 blocks around the spawn
# Stations and chests left by earlier runs would do part of the task. `fill` takes at most 32768
# blocks, so the area goes in cubes of 32.
for station in ("crafting_table", "furnace", "lit_furnace", "chest"):
    for x in range(-64, 64, 32):
        for z in range(-64, 64, 32):
            for y in (40, 72):
                send(f"fill {x} {y} {z} {x + 31} {y + 31} {z + 31} air replace {station}", wait=0.03)
send("kill @e[type=item]", wait=1)
send("tickingarea remove kr_chest_setup", wait=1)
send(f"kr spawn {ASKER} 3 67 0", wait=1)
# The server takes the commands one a tick, and she has to land before the chest goes next to her.
for _ in range(60):
    if any(l.get("kind") == "spawned" and l.get("bot") == ASKER for l in log_lines()[-400:]):
        break
    time.sleep(1)
time.sleep(3)
size = os.path.getsize(decisions)
send(f"execute at {ASKER} run setblock ~1 ~ ~ chest", f"kr mark {MARK}", wait=1)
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

prompt = open(os.path.join(here, "chest_prompt.txt"), encoding="utf-8").read().strip()
repo = os.path.dirname(here)
with open(report, "w", encoding="utf-8") as out:
    agent = subprocess.Popen(
        [shutil.which("claude") or "claude", "-p", prompt, "--mcp-config", ".mcp.json", "--strict-mcp-config", "--allowedTools", "mcp__karakuri",
         "--max-turns", "200", "--output-format", "text"],
        cwd=repo, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT,
    )
    # She asks once the agent's bot is in the world; the event log keeps the request for an agent
    # that starts listening a little later.
    deadline = time.time() + 300
    while time.time() < deadline and agent.poll() is None:
        _, run = this_run(log_lines())
        if any(l.get("kind") == "spawned" and l.get("bot") == bot for l in run or []):
            time.sleep(3)
            send(f"kr say {ASKER} {REQUEST}")
            break
        time.sleep(2)
    try:
        code = agent.wait(timeout=2700)
    except subprocess.TimeoutExpired:
        agent.kill()
        code = "timeout"
print("agent exited", code)
check()
