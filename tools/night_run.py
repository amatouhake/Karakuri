# Sets up and runs one agent night run (docs/VALIDATION.md, "Agent runs") against a server started
# with bds_driver.py. Usage: python -I night_run.py <workdir> <report.txt> [--setup-only]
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

send("gamerule dodaylightcycle true")
send("gamerule domobspawning true")
send("difficulty normal")
send("tickingarea add circle 0 64 0 4 kr_night_setup true", 8)  # 4 chunks: 64 blocks around the spawn
send("kill @e[family=monster]")  # animals stay: they are food
send("kill @e[type=item]", 1)
send("tickingarea remove kr_night_setup")
send("time set 11500", 1)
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
