# Sets up and runs one agent run of "helping a player" (docs/DESIGN.md 3: terraforming, farming and
# working beside a player), against a server started with bds_driver.py.
# Usage: python -I help_run.py <workdir> <report.txt> <decisions.jsonl> [--bot vex]
#                              [--setup-only | --check-only]
#
# The setup builds a flat pad over the spawn area (y 80, x 8..24, z -8..8) with a block of stone on
# it, a pit in it and a place for a field, and puts a stand-in player (a second bot, ann) on it.
# Once the agent has spawned its bot, the bot is given a pickaxe, a hoe, seeds, dirt and bread, and
# ann asks in chat for four things: the stone cleared, the pit filled, the field tended, and to be
# followed and handed two loaves when she stops. She walks when the follow job starts. The agent's
# prompt (help_prompt.txt) does not say what she will ask.
#
# The run passes when the bot spawned once, did not die, and the decision log has: a clear and a
# fill that ended `done` with nothing left, a farm that ended `done` with every cell planted, a
# follow that started, and a give that ended `done` with two loaves received. Printed as PASS or
# FAIL with each part. Peaceful, daytime. Start from a reset world (tools/world_reset.py).
import json, os, shutil, subprocess, sys, time

def arg(name, default):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default

work, report, decisions = sys.argv[1], sys.argv[2], sys.argv[3]
bot = arg("--bot", "vex")
here = os.path.dirname(os.path.abspath(__file__))
cmd_path = os.path.join(work, "cmd.txt")
MARK = "help_run:setup"
ASKER = "ann"
REQUESTS = [
    f"{bot}, I put a pickaxe, a hoe, seeds, dirt and bread in your pack. First clear the block of stone from 14 81 -3 to 15 82 -2",
    "then fill the pit from 14 80 2 to 15 80 3 with dirt",
    "then tend the field from 19 80 -1 to 21 80 1: till it and plant the seeds",
    "then follow me while I walk around, and when I say I have stopped, give me 2 bread",
]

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
    mine = [l for l in run if l.get("bot") == bot]
    spawns = sum(l["kind"] == "spawned" for l in mine)
    if spawns == 0:
        return print("FAIL: the bot never spawned")
    deaths = sum(l["kind"] == "died" for l in mine)
    done = [l for l in mine if l["kind"] == "job_finished" and l.get("state") == "done"]
    def num(l, key):
        return int(l.get("data", {}).get(key, -1))
    parts = {
        "clear": any(l["detail"].startswith("clear ") and num(l, "left") == 0 and num(l, "cleared") > 0 for l in done),
        "fill": any(l["detail"].startswith("fill ") and num(l, "left") == 0 and num(l, "filled") > 0 for l in done),
        "farm": any(num(l, "planted") >= 9 and num(l, "bare") == 0 for l in done),
        "follow": any(l["kind"] == "job_started" and l["detail"].startswith(f"follow {ASKER}") for l in mine),
        "give": any(l.get("data", {}).get("to") == ASKER and num(l, "received") >= 2 for l in done),
    }
    jobs = sum(l["kind"] == "job_started" for l in mine)
    failed = sum(l["kind"] == "job_finished" and l.get("state") == "failed" for l in mine)
    ok = all(parts.values()) and deaths == 0 and spawns == 1
    print(f"{'PASS' if ok else 'FAIL'}: " + ", ".join(f"{k} {'yes' if v else 'no'}" for k, v in parts.items())
          + f", deaths {deaths}, spawns {spawns}, jobs started {jobs} ({failed} failed)")

if "--check-only" in sys.argv:
    check()
    sys.exit(0)

send("difficulty peaceful", "gamerule dodaylightcycle false", "gamerule doweathercycle false", "weather clear", "time set 1000")
send("tickingarea add circle 0 64 0 4 kr_help_setup true", wait=8)
send("fill 8 79 -8 24 79 8 dirt", "fill 8 80 -8 24 80 8 grass_block", "fill 8 81 -8 24 86 8 air",
     "fill 14 81 -3 15 82 -2 stone", "fill 14 80 2 15 80 3 air", "setblock 22 80 0 water", "kill @e[type=item]", wait=1)
send(f"kr spawn {ASKER} 11.5 81 5.5", wait=1)
for _ in range(60):
    if any(l.get("kind") == "spawned" and l.get("bot") == ASKER for l in log_lines()[-400:]):
        break
    time.sleep(1)
time.sleep(3)
send("tickingarea remove kr_help_setup", wait=1)
size = os.path.getsize(decisions)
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

prompt = open(os.path.join(here, "help_prompt.txt"), encoding="utf-8").read().strip()
repo = os.path.dirname(here)
with open(report, "w", encoding="utf-8") as out:
    agent = subprocess.Popen(
        [shutil.which("claude") or "claude", "-p", prompt, "--mcp-config", ".mcp.json", "--strict-mcp-config", "--allowedTools", "mcp__karakuri",
         "--max-turns", "200", "--output-format", "text"],
        cwd=repo, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT,
    )
    asked = walked = False
    deadline = time.time() + 2700
    while time.time() < deadline and agent.poll() is None:
        _, run = this_run(log_lines())
        mine = [l for l in run or [] if l.get("bot") == bot]
        if not asked and any(l["kind"] == "spawned" for l in mine):
            time.sleep(3)
            send(f"give {bot} wooden_pickaxe", f"give {bot} wooden_hoe", f"give {bot} wheat_seeds 9", f"give {bot} dirt 8", f"give {bot} bread 4", wait=1)
            for r in REQUESTS:
                send(f"kr say {ASKER} {r}", wait=1.5)
            asked = True
        if asked and not walked and any(l["kind"] == "job_started" and l["detail"].startswith(f"follow {ASKER}") for l in mine):
            time.sleep(2)
            send(f"kr goto {ASKER} 22 81 -6", wait=12)
            send(f"kr goto {ASKER} 10 81 6", wait=12)
            send(f"kr say {ASKER} I have stopped, {bot}")
            walked = True
        time.sleep(2)
    if agent.poll() is None:
        agent.kill()
        code = "timeout"
    else:
        code = agent.returncode
print("agent exited", code)
check()
