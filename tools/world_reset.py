# Puts a test server's world back to a saved template, so every run starts from the same world
# (docs/DESIGN.md 5.4). The server must be stopped.
# Usage: python -I world_reset.py <serverdir> <templatedir> [--save]
#   --save   make the template from the server's current world (refuses to overwrite one)
import os, shutil, sys

server, template = sys.argv[1], sys.argv[2]
save = "--save" in sys.argv

name = None
for line in open(os.path.join(server, "server.properties"), encoding="utf-8"):
    if line.startswith("level-name="):
        name = line.split("=", 1)[1].strip()
if not name:
    sys.exit("no level-name in server.properties")
world = os.path.join(server, "worlds", name)

# A running server holds the database open: renaming its lock file fails then.
lock = os.path.join(world, "db", "LOCK")
if os.path.exists(lock):
    try:
        os.rename(lock, lock + ".probe")
        os.rename(lock + ".probe", lock)
    except OSError:
        sys.exit("the world is in use: stop the server first")

if save:
    if os.path.exists(template):
        sys.exit(f"{template} already exists; delete it to save a new template")
    shutil.copytree(world, template)
    print(f"saved {world} as {template}")
else:
    if not os.path.isdir(os.path.join(template, "db")):
        sys.exit(f"{template} is not a world (no db folder)")
    if os.path.exists(world):
        shutil.rmtree(world)
    shutil.copytree(template, world)
    print(f"reset {world} from {template}")
