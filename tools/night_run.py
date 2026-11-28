# Sets up and runs one agent night run (docs/VALIDATION.md, "Agent runs") against a server started
# with bds_driver.py. Usage: python -I night_run.py <workdir> <report.txt> [--setup-only | --check-only]
#
# Representative task B (docs/DESIGN.md 8.3) passes when, from the bot's spawn on, it never died, the
# day came, and after the day it finished mining logs again: printed as PASS or FAIL at the end.
#
# The spawn area is cleared with a ticking area first: `kill @e` alone only reaches loaded chunks,
# and with no player near the spawn the previous run's monsters survived it (run 7).
import os, shutil, subprocess, sys, time

work, report = sys.argv[1], sys.argv[2]
here = os.path.dirname(os.path.abspath(__file__))
cmd_path = os.path.join(work, "cmd.txt")

def send(line, wait=0.5):
    with open(cmd_path, "a", encoding="utf-8") as f:
        f.write(line + "\n")
    time.sleep(wait)

def check():
    import re
    lines = open(os.path.join(work, "out.log"), encoding="utf-8", errors="replace").read().splitlines()
    lines = [re.sub("\x1b\\[[0-9;]*m", "", l) for l in lines]
    # The run starts at this run's setup, not at the last spawn: in run 12 the agent removed and
    # spawned the bot again, which hid 11 earlier deaths.
    setup = max((i for i, l in enumerate(lines) if "tickingarea add" in l and "kr_night_setup" in l), default=0)
    run   = lines[setup:]
    spawns = sum("vex spawned" in l for l in run)
    if spawns == 0:
        return print("FAIL: the bot never spawned")
    deaths = sum("vex died" in l for l in run)
    day    = next((i for i, l in enumerate(run) if "world: day broke" in l), None)
    logs   = 0 if day is None else sum(bool(re.search(r"vex job mine .* done: broke minecraft:\w*_log", l)) for l in run[day:])
    ok     = deaths == 0 and spawns == 1 and day is not None and logs >= 3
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
