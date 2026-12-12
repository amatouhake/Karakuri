# Sets up and runs one agent run of task I (docs/DESIGN.md 8.3) from the prepared start: an
# equipped bot on the End's main island has to kill the Ender Dragon and come back through the exit
# portal, against a server started with bds_driver.py.
# Usage: python -I dragon_run.py <workdir> <report.txt> <decisions.jsonl> [--bot drake]
#                                [--setup-only | --check-only | --no-agent] [--no-crystals] [--no-pumpkin] [--iron] [--overworld]
#                                [--stronghold <blocks>]
#
# --overworld: the bot starts in the Overworld beside an End portal (a 3x3 floor of end_portal set by
# command, as a stronghold's would be once lit) with a pumpkin and two iron ingots in place of the
# carved pumpkin: it has to make that itself and go through, arriving on the End's obsidian platform
# about 100 blocks from the middle. No ticking area then: the game moves only what is within 4 chunks
# of the bot, as for a player.
#
# --stronghold N: as --overworld, but the bot starts N blocks short of the world's nearest stronghold
# (on the line from the spawn; the template's is at 1714 -2558 by `locate`, its portal room at y 13)
# with 20 eyes of ender and no portal set: it has to follow the eyes, find the room, fill the frames
# and go through (task H), then fight (task I). Day and night go on as they do.
#
# The run passes when, from the run's setup on, the bot never died, its fight_dragon job ended done
# with the dragon's health 0 (the job sees the dragon gone) and an enter_portal job ended done in
# the Overworld (data: dimension overworld): printed as PASS or FAIL at the end, with the minutes of
# game time it took and the lowest health. The score is read from the decision log
# (mods/Karakuri/data/decisions.jsonl), not from the agent's words. With --no-agent the same start
# is driven by `kr dragon` and then `kr enter` from the console: the skills alone.
#
# Start from a reset world (tools/world_reset.py): its End has never been entered, so the dragon
# and all ten crystals are there. A ticking area over the End's middle keeps the fight loaded (the
# bot alone is not a player the game loads the dragon's chunks for in every case).
import json, os, shutil, subprocess, sys, time

work, report, decisions = sys.argv[1], sys.argv[2], sys.argv[3]
bot = sys.argv[sys.argv.index("--bot") + 1] if "--bot" in sys.argv else "drake"
here = os.path.dirname(os.path.abspath(__file__))
cmd_path = os.path.join(work, "cmd.txt")
MARK = "dragon_run:setup"
# --iron: the kit a bot is more likely to bring on its own way there (iron armor and sword, one stack of arrows).
IRON = "--iron" in sys.argv
METAL = "iron" if IRON else "diamond"
GEAR = [f"{METAL}_sword", "bow", "iron_pickaxe", *(["arrow 64"] if IRON else ["arrow 64"] * 3), "cooked_beef 32", "cobblestone 64"]
STRONGHOLD = int(sys.argv[sys.argv.index("--stronghold") + 1]) if "--stronghold" in sys.argv else 0
OVERWORLD = "--overworld" in sys.argv or STRONGHOLD > 0
if "--no-pumpkin" in sys.argv:
    pass
elif OVERWORLD:
    GEAR += ["pumpkin", "iron_ingot 2"] # for shears: obtain carves the pumpkin
else:
    GEAR.append("carved_pumpkin") # the fight wears it: endermen do not turn on a player who looks at them under one
if STRONGHOLD:
    GEAR += ["ender_eye 20", "dirt 64"]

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
    if not mine:
        return print("FAIL: nothing from the bot after the setup")
    deaths = sum(l["kind"] == "died" for l in mine)
    finished = [l for l in mine if l["kind"] == "job_finished"]
    killed = next((l for l in finished if l.get("state") == "done" and l.get("data", {}).get("dragon_health") == "0"), None)
    home = next((l for l in finished if l.get("state") == "done" and l.get("data", {}).get("dimension") == "overworld"
                 and (killed is None or l["tick"] >= killed["tick"])), None)
    end = any(l.get("state") == "done" and l.get("data", {}).get("dimension") == "end" for l in finished)
    fights = sum(l["kind"] == "job_started" and "dragon" in l.get("detail", "") for l in mine)
    jobs = sum(l["kind"] == "job_started" for l in mine)
    hps = [int(l["detail"].split()[1]) for l in mine if l["kind"] == "hurt" and l.get("detail", "").startswith("hp ")]
    ok = killed is not None and home is not None and deaths == 0
    took = f"dead after {(killed['tick'] - mine[0]['tick']) / 1200:.1f} min" if killed else "alive"
    print(f"{'PASS' if ok else 'FAIL'}: {'' if not STRONGHOLD else 'into the End ' + ('yes' if end else 'no') + ', '}dragon {took}, back in the Overworld {'yes' if home else 'no'}, deaths {deaths}, "
          f"fights started {fights}, jobs started {jobs}, lowest health {min(hps) if hps else 20}")

if "--check-only" in sys.argv:
    check()
    sys.exit(0)

send("gamerule doweathercycle false", "weather clear", "difficulty normal")
if not OVERWORLD: # coming through a portal, the End is loaded around the bot as for a player
    send("execute in the_end run tickingarea add circle 0 64 0 4 kr_end true", wait=12)
if "--no-crystals" in sys.argv:
    send("kill @e[type=ender_crystal]", wait=2)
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
send(f"kr spawn {bot} 0.5 64 0.5", wait=3)
send(*[f"give {bot} {g}" for g in GEAR], wait=1)
for slot, item in [("head", "helmet"), ("chest", "chestplate"), ("legs", "leggings"), ("feet", "boots")]:
    send(f"replaceitem entity {bot} slot.armor.{slot} 0 {METAL}_{item}", wait=0.3)
if STRONGHOLD:
    import math
    SX, SZ = 1714, -2558 # the template world's stronghold (`locate structure stronghold`)
    k = (math.hypot(SX, SZ) - STRONGHOLD) / math.hypot(SX, SZ)
    send(f"effect {bot} slow_falling 40 1 true", f"tp {bot} {int(SX * k)} 140 {int(SZ * k)}", wait=30)
elif OVERWORLD:
    send("fill 3 63 -1 5 63 1 end_portal", wait=1)
else:
    send(f"execute in the_end run tp {bot} 30.5 64 0.5", wait=4)
if "--setup-only" in sys.argv:
    sys.exit(0)

# Sends the command and waits for the job's end. The log's size is taken first: a job that fails at
# once (the dragon outside the End) is written before send() comes back.
def run_job(command, name, seconds, retry=True):
    size = os.path.getsize(decisions)
    send(command)
    end = time.time() + seconds
    while time.time() < end:
        time.sleep(5)
        with open(decisions, encoding="utf-8", errors="replace") as f:
            f.seek(size)
            for raw in f:
                try:
                    l = json.loads(raw)
                except ValueError:
                    continue
                if l.get("bot") == bot and l.get("kind") == "job_finished" and l.get("detail", "").startswith(name):
                    # A job a reflex stopped asks to be sent again, as an agent would (once).
                    if retry and l.get("state") == "failed" and "send it again" in l.get("detail", ""):
                        return run_job(command, name, max(60, end - time.time()), retry=False)
                    return l
    return None

if "--no-agent" in sys.argv:
    with open(report, "w", encoding="utf-8") as out:
        if STRONGHOLD:
            for job, name, minutes in [("stronghold", "find the stronghold", 60), ("fillportal", "fill the portal", 5)]:
                r = run_job(f"kr {job} {bot}", name, minutes * 60)
                left = f"still going after {minutes} min"
                out.write(f"{name}: {r['state'] + ': ' + r['detail'] if r else left}\n")
        if OVERWORLD:
            if "--no-pumpkin" not in sys.argv:
                carve = run_job(f"kr obtain {bot} carved_pumpkin", "obtain", 180)
                out.write(f"carve: {carve['state'] + ': ' + carve['detail'] if carve else 'still going after 3 min'}\n")
            entered = run_job(f"kr enter {bot}", "enter a portal", 120)
            out.write(f"into the End: {entered['state'] + ': ' + entered['detail'] if entered else 'still going after 2 min'}\n")
        fight = run_job(f"kr dragon {bot}", "fight the dragon", 45 * 60)
        out.write(f"fight: {fight['state'] + ': ' + fight['detail'] if fight else 'still going after 45 min'}\n")
        if fight and fight.get("state") == "done":
            portal = run_job(f"kr enter {bot}", "enter a portal", 180)
            out.write(f"portal: {portal['state'] + ': ' + portal['detail'] if portal else 'still going after 3 min'}\n")
    check()
    sys.exit(0)

kit = (f"{METAL} armor and holds {'an' if IRON else 'a'} {METAL} sword, a bow, {64 if IRON else 192} arrows, an iron pickaxe, "
       f"32 cooked beef, 64 cobblestone" + (", 64 dirt, 20 eyes of ender" if STRONGHOLD else "") + ("" if "--no-pumpkin" in sys.argv else " and a pumpkin and 2 iron ingots" if OVERWORLD else " and a carved pumpkin"))
where = (f"in the Overworld, about {STRONGHOLD} blocks from the nearest stronghold in a direction it does not know; the End "
         "has never been entered" if STRONGHOLD else
         "in the Overworld beside an active End portal (a 3x3 floor of end_portal blocks 3 to 5 blocks east of it); the End "
         "through it has never been entered" if OVERWORLD else
         "on the End's main island, about 30 blocks east of the exit portal in the middle")
prompt = open(os.path.join(here, "dragon_prompt.txt"), encoding="utf-8").read().strip()
prompt = prompt.replace("{bot}", bot).replace("{kit}", kit).replace("{where}", where)
repo = os.path.dirname(here)
with open(report, "w", encoding="utf-8") as out:
    r = subprocess.run(
        [shutil.which("claude") or "claude", "-p", prompt, "--mcp-config", ".mcp.json", "--strict-mcp-config", "--allowedTools", "mcp__karakuri",
         "--max-turns", "400" if STRONGHOLD else "200", "--output-format", "text"],
        cwd=repo, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT, timeout=7200 if STRONGHOLD else 3600,
    )
print("agent exited", r.returncode)
check()
