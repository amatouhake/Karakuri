# Sets up and runs one agent night run (docs/VALIDATION.md, "Agent runs") against a server started
# with bds_driver.py.
# Usage: python -I night_run.py <workdir> <report.txt> <decisions.jsonl> [--bot vex]
#                               [--setup-only | --check-only]
#
# Representative task B (docs/DESIGN.md 8.3) passes when, from the run's setup on, the bot spawned
# once, never died, the day came, and after the day it finished mining logs again: printed as PASS
# or FAIL at the end. The score is read from the decision log (mods/Karakuri/data/decisions.jsonl),
# not from the wording of the server log.
#
# The spawn area is cleared with a ticking area first: `kill @e` alone only reaches loaded chunks,
# and with no player near the spawn the previous run's monsters survived it (run 7). Start from a
# reset world (tools/world_reset.py) so the last run's holes and drops are gone too.
import json, os, shutil, subprocess, sys, time

work, report, decisions = sys.argv[1], sys.argv[2], sys.argv[3]
bot = sys.argv[sys.argv.index("--bot") + 1] if "--bot" in sys.argv else "vex"
here = os.path.dirname(os.path.abspath(__file__))
cmd_path = os.path.join(work, "cmd.txt")
MARK = "night_run:setup"

def send(line, wait=0.5):
    with open(cmd_path, "a", encoding="utf-8") as f:
        f.write(line + "\n")
    time.sleep(wait)

def check():
    lines = []
    for raw in open(decisions, encoding="utf-8", errors="replace"):
        try:
            lines.append(json.loads(raw))
        except ValueError:
            pass
    # The run starts at this run's setup, not at the last spawn: in run 12 the agent removed and
    # spawned the bot again, which hid 11 earlier deaths.
    setup = max((i for i, l in enumerate(lines) if l.get("kind") == "mark" and l.get("detail") == MARK), default=None)
    if setup is None:
        return print("FAIL: no setup mark in the decision log")
    run  = lines[setup + 1:]
    mine = [l for l in run if l.get("bot") == bot]
    spawns = sum(l["kind"] == "spawned" for l in mine)
    if spawns == 0:
        return print("FAIL: the bot never spawned")
    deaths = sum(l["kind"] == "died" for l in mine)
    day    = next((i for i, l in enumerate(run) if l.get("kind") == "day"), None)
    logs = 0
    for l in ([] if day is None else run[day:]):
        if l.get("bot") != bot or l["kind"] != "job_finished" or l.get("state") != "done":
            continue
        data = l.get("data", {})
        logs += data.get("broke", "").endswith("_log")  # mine
        logs += sum(int(n) for k, n in data.items() if k.startswith("broke:") and k.endswith("_log"))  # gather
    ok = deaths == 0 and spawns == 1 and day is not None and logs >= 3
    print(f"{'PASS' if ok else 'FAIL'}: deaths {deaths}, spawns {spawns}, day {'seen' if day is not None else 'not seen'}, logs mined after day {logs}")

if "--check-only" in sys.argv:
    check()
    sys.exit(0)

send("gamerule dodaylightcycle true")
send("gamerule domobspawning true")
send("difficulty normal")
# Day first: a server restarted at night kept spawning monsters while the area was being cleared
# (run 9 started with 12 around the spawn).
send("time set 6000")
send("tickingarea add circle 0 64 0 4 kr_night_setup true", 8)  # 4 chunks: 64 blocks around the spawn
send("time set 11500", 1)
send("kill @e[family=monster]")  # animals stay: they are food
send("kill @e[type=item]", 1)
send("tickingarea remove kr_night_setup", 1)
send(f"kr mark {MARK}", 1)
if "--setup-only" in sys.argv:
    sys.exit(0)

prompt = open(os.path.join(here, "night_prompt.txt"), encoding="utf-8").read().strip()
repo = os.path.dirname(here)
with open(report, "w", encoding="utf-8") as out:
    r = subprocess.run(
        [shutil.which("claude") or "claude", "-p", prompt, "--mcp-config", ".mcp.json", "--strict-mcp-config", "--allowedTools", "mcp__karakuri",
         "--max-turns", "200", "--output-format", "text"],
        cwd=repo, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT, timeout=2700,
    )
print("agent exited", r.returncode)
check()
