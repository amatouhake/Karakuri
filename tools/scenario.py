# Runs fixed combat scenarios against a server started with bds_driver.py, several times each, and
# counts how they ended from the decision log (mods/Karakuri/data/decisions.jsonl). No agent is
# involved: the bots act on their reflexes and on console commands, so a run costs nothing and the
# counts of two builds can be compared (docs/VALIDATION.md, "Scenario runs").
#
# Usage: python -I scenario.py <workdir> <decisions.jsonl> [--dll Karakuri.dll] [--trials 10]
#                              [--lanes 5] [--only name,name] [--list]
#
# Each lane is a grass arena floating at y 100, 200 blocks from the next, rebuilt before every
# trial; one bot per lane, so `lanes` trials run at once. Night, no natural spawning, normal
# difficulty, clear weather.
import argparse, hashlib, json, os, re, sys, time

ARENA_Y = 100          # the grass layer; bots stand at y 101
ARENA_R = 32
LANE_X0, LANE_Z, LANE_STEP = 1000, 1000, 200
PORTAL_KIT = ["give {bot} diamond_pickaxe", "give {bot} obsidian 10", "give {bot} flint_and_steel", "give {bot} cobblestone 32"]
PORTAL_AFTER = [(1.0, "kr portal {bot}"), (50.0, "kr enter {bot}")]
IRON_KIT = [f"replaceitem entity {{bot}} slot.armor.{slot} 0 iron_{item}"
            for slot, item in (("head", "helmet"), ("chest", "chestplate"), ("legs", "leggings"), ("feet", "boots"))] + ["give {bot} iron_sword"]

NETHER_KIT = [*IRON_KIT, "give {bot} shield", "give {bot} bow", "give {bot} arrow 64", "give {bot} cooked_beef 16", "give {bot} cauldron",
              "give {bot} water_bucket", "give {bot} diamond_pickaxe", "give {bot} cobblestone 64"]
# A box of cobblestone round the bot, roofed, with a window at head height toward +x.
PILLBOX = ["fill {x-1} {y} {z-1} {x+1} {y+1} {z-1} cobblestone", "fill {x-1} {y} {z+1} {x+1} {y+1} {z+1} cobblestone",
           "fill {x-1} {y} {z} {x-1} {y+1} {z} cobblestone", "setblock {x+1} {y} {z} cobblestone",
           "fill {x-1} {y+2} {z-1} {x+1} {y+2} {z+1} cobblestone"]
NETHER_R = 20
IN_NETHER = "execute in nether run "

def burning(*layout, carried=False):
    # A bot in the Nether set alight eight times over, 16 s apart, healed and put back between: where its water
    # cauldron is (`layout`), or one carried. What it took by the burn is in the server's log (FireTick).
    back, alight = ["effect {bot} instant_health 1 4", "fill {x-9} {y} {z-2} {x+9} {y+3} {z+2} air replace cauldron", "fill {x-9} {y} {z-2} {x+9} {y+3} {z+2} air replace fire",
                    "kill @e[type=item]", *layout, IN_NETHER + "tp {bot} {x}.5 {y} {z}.5",
                    *(["clear {bot} cauldron", "clear {bot} water_bucket", "give {bot} cauldron", "give {bot} water_bucket"] if carried else
                      ["clear {bot} cauldron", "clear {bot} water_bucket"])], "setblock {x} {y} {z} fire"
    return [(t + d, c) for t in range(1, 129, 16) for d, c in [*[(0.0, c) for c in back], (2.0, alight)]]
BURN_HALL = ["fill {x-8} {y} {z-2} {x+8} {y+3} {z+2} netherrack", "fill {x-6} {y} {z} {x+6} {y+1} {z} air"]  # one wide and two high
WATER = 'cauldron ["fill_level"=6]'

# setup: commands before the monsters; monsters: (type, dx, dz); after: (delay s, command).
# In commands, {bot} is the lane's bot and {x} {y} {z} the arena center at standing height; {x+3}
# and the like are offsets from it. A case may build under the arena, down to y UNDER_Y within
# UNDER_R blocks of the center: that is cleared with the arena. water: the case is about water, and
# its lines say how the job ended, where the bot was and how often the surface reflex fired; job: the
# same lines for a case about a job; count: an item counted in each bot's inventory at the end. nether: the case is in the Nether, in a closed hall of netherrack
# (NETHER_R blocks round the center, 7 high) where fire on the floor never goes out; the bot spawns in
# the overworld lane and is carried there, and its commands that place blocks or monsters run there.
SCENARIOS = {
    "spider_armed":    dict(setup=["give {bot} wooden_sword", "damage {bot} 8"], monsters=[("spider", 3, 0)], seconds=45),
    "spider_unarmed":  dict(setup=["damage {bot} 8"], monsters=[("spider", 3, 0)], seconds=45),
    "zombie_unarmed":  dict(setup=["damage {bot} 8"], monsters=[("zombie", 3, 0)], seconds=45),
    "zombies3_unarmed": dict(setup=[], monsters=[("zombie", 3, 0), ("zombie", -3, 2), ("zombie", 0, -4)], seconds=45),
    # A respawn point camped as in night run 17: five zombies and two spiders 2 to 3 blocks around a
    # bot at full health with nothing in its hands. It respawns in the same place, so a trial can
    # hold several deaths; the line counts them all.
    "camped":          dict(setup=[], monsters=[("zombie", 2, 0), ("zombie", -2, 1), ("zombie", 0, -2), ("zombie", 1, 2),
                                                ("zombie", -1, -2), ("spider", 2, -2), ("spider", -2, 2)], seconds=60,
                            # Already after the bot, as they were there: a summoned zombie takes about a second to pick a target.
                            after=[(0.0, "damage @e[family=monster,x={x},y={y},z={z},r=6] 1 entity_attack entity {bot}")]),
    # A stronghold's halls as the bot on its way into the End met them: zombies all round a bot in
    # iron armor with an iron sword, already after it. Does it fight them or dig in?
    # A husk the bot cannot get at and that cannot get at it, hit once from it; the goto must come to its end. Under
    # the lip of the next room, the bot on a cauldron in a slot (where one stood for 15 minutes by a blaze), or at
    # the bottom of a pit beside it.
    "husk_under_lip":  dict(setup=[*IRON_KIT, "fill {x-2} {y-6} {z} {x+2} {y+3} {z+7} stone", "fill {x-1} {y-5} {z+1} {x+1} {y} {z+5} air",
                                   "fill {x} {y-5} {z+2} {x} {y-2} {z+2} stone", "fill {x-1} {y-1} {z+1} {x+1} {y-1} {z+3} glass",
                                   "setblock {x} {y-1} {z+2} air", "setblock {x} {y-1} {z} cauldron", "fill {x} {y} {z} {x} {y+1} {z} air",
                                   "tp {bot} {x}.5 {y} {z}.5", "summon husk {x} {y-1} {z+2}"],
                            monsters=[], seconds=60, job=True, after=[(1.0, "damage {bot} 1 entity_attack entity @e[type=husk,x={x},y={y-1},z={z+2},r=3,c=1]"),
                                                                     (1.5, "kr goto {bot} {x} {y} {z-10}")]),
    "husk_deep":       dict(setup=[*IRON_KIT, "fill {x+1} {y-6} {z-3} {x+6} {y-1} {z+3} air", "fill {x+1} {y-5} {z-1} {x+3} {y-5} {z+1} glass",
                                   "setblock {x+2} {y-5} {z} air", "summon husk {x+2} {y-5} {z}"],
                            monsters=[], seconds=60, job=True, after=[(1.0, "damage {bot} 1 entity_attack entity @e[type=husk,x={x+2},y={y-5},z={z},r=4,c=1]"),
                                                                     (1.5, "kr goto {bot} {x-10} {y} {z}")]),
    "zombies3_iron":   dict(setup=[*IRON_KIT], monsters=[("zombie", 3, 0), ("zombie", -3, 2), ("zombie", 0, -4)], seconds=45,
                            after=[(0.0, "damage @e[family=monster,x={x},y={y},z={z},r=6] 1 entity_attack entity {bot}")]),
    "zombies4_iron":   dict(setup=[*IRON_KIT], monsters=[("zombie", 3, 0), ("zombie", -3, 2), ("zombie", 0, -4), ("zombie", 4, 3)], seconds=60,
                            after=[(0.0, "damage @e[family=monster,x={x},y={y},z={z},r=6] 1 entity_attack entity {bot}")]),
    # The portal room's spawner: silverfish hit for 1 and come four at a time.
    "silverfish_iron": dict(setup=[*IRON_KIT], monsters=[("silverfish", 2, 0), ("silverfish", -2, 1), ("silverfish", 0, -2), ("silverfish", 1, 2)], seconds=45,
                            after=[(0.0, "damage @e[family=monster,x={x},y={y},z={z},r=6] 1 entity_attack entity {bot}")]),
    "zombies5_iron":   dict(setup=[*IRON_KIT], monsters=[("zombie", 3, 0), ("zombie", -3, 2), ("zombie", 0, -4),
                                                         ("zombie", 4, 3), ("zombie", -2, -4)], seconds=60,
                            after=[(0.0, "damage @e[family=monster,x={x},y={y},z={z},r=6] 1 entity_attack entity {bot}")]),
    # A creeper that cannot get out, beside the way: one in a stronghold's halls turned the creeper
    # reflex on 13 times in 2 minutes while the job walked back toward it each time. A corridor
    # through a block of stone with the creeper in a pit 2 deep beside it, and a goto past the block.
    "creeper_corridor": dict(setup=["fill {x+1} 101 {z-3} {x+12} 103 {z+3} stone", "fill {x+1} 101 {z} {x+12} 102 {z} air",
                                    "fill {x+4} 98 {z} {x+6} 100 {z+2} stone", "fill {x+5} 99 {z+1} {x+5} 102 {z+1} air",
                                    "summon creeper {x+5} 99 {z+1}"],
                             monsters=[], seconds=90, after=[(2.0, "kr goto {bot} {x+14} {y} {z}")], job=True),
    # A bot down its own 1x1 shaft that has opened into a hall beside its feet, a creeper in the hall:
    # its sight of the bot came and went, the flee stopped every 7 ticks, and it blew after 13 s.
    "creeper_shaft":   dict(setup=["give {bot} diamond_sword", "fill {x-2} 97 {z-2} {x+4} 100 {z+2} stone",
                                   "fill {x} 98 {z} {x} 100 {z} air", "fill {x+1} 98 {z} {x+4} 99 {z} air",
                                   "tp {bot} {x} 98 {z}", "summon creeper {x+3} 98 {z}"],
                            monsters=[], seconds=45),
    # A bot low and hungry with nothing around, food in its pack: health comes back only from hunger 18
    # (seen: one dug in at 8 health and hunger 15 sat there unhealed until its agent fed it).
    # A hurt bot told to walk, nothing near and hunger full: the rest reflex should stop the walk
    # and dig in until health is back to 16, then let the goto go on.
    "rest_hurt_goto":  dict(setup=["damage {bot} 12"], monsters=[], seconds=75,
                            after=[(2.0, "kr goto {bot} {x+20} {y} {z}")], job=True),
    "heal_hungry":     dict(setup=["give {bot} cooked_beef 8", "effect {bot} hunger 4 120", "damage {bot} 12"], monsters=[], seconds=60),
    "skeleton_unarmed": dict(setup=["damage {bot} 8"], monsters=[("skeleton", 12, 0)], seconds=45),
    # A night's pack as an obtain met it in the generated world: one that shoots and two that walk
    # up, the bot unarmed and at full health. The flee ran for room to dig until the arrows killed it.
    # A dark hall in the rock, the way out a corridor to the north and another hollow behind the west
    # wall, monsters on the east side: in a cave a bot ran for points through the rock, planning a
    # second each time and standing while it did, and died among seven monsters.
    "cave_hall_unarmed": dict(setup=["fill {x-14} 101 {z-14} {x+14} 105 {z+14} stone", "fill {x-5} 101 {z-5} {x+5} 103 {z+5} air",
                                     "fill {x-1} 101 {z-14} {x+1} 102 {z-6} air", "fill {x-12} 101 {z-3} {x-8} 103 {z+3} air"],
                              monsters=[("zombie", 4, 1), ("zombie", 4, -2), ("zombie", 3, 3), ("skeleton", 5, 4)], seconds=60),
    # Hunting endermen for pearls (task G): neutral until hit, and a hit one teleports off and comes back.
    "hunt_enderman_iron": dict(setup=[*IRON_KIT, "give {bot} cooked_beef 8", "summon enderman {x+6} {y} {z}",
                                      "summon enderman {x-7} {y} {z+3}", "summon enderman {x+2} {y} {z-8}"],
                               monsters=[], seconds=150, after=[(1.0, "kr hunt {bot} enderman ender_pearl 1")], job=True),
    # Hunting blazes for rods (task F): two blazes 10 blocks off a bot in iron with a shield, a bow
    # and arrows; the hunt job, scored by what it killed and picked up.
    "blaze_hunt": dict(setup=[*IRON_KIT, "give {bot} shield", "give {bot} bow", "give {bot} arrow 64", "give {bot} cooked_beef 8"],
                       monsters=[("blaze", 10, 0), ("blaze", -3, 10)], seconds=120, after=[(1.0, "kr hunt {bot} blaze blaze_rod 2")], job=True),
    # None of the type in sight: a cow 50 blocks off across the arena, past the 48 the bot looks (one
    # 60 off, 2 blocks from the edge, walked off it).
    "hunt_search_cow": dict(setup=["kill @e[type=cow,x={x},y={y},z={z},r=40]", "give {bot} iron_sword", "tp {bot} {x-30}.5 {y} {z}.5",
                                   "summon cow {x+20} {y} {z}"],
                            monsters=[], seconds=120, after=[(1.0, "kr hunt {bot} cow beef 1")], job=True),
    # One where the attack's own navigation cannot get: a pig in a pen on a block of stone five high (bots
    # in a warped forest stood under endermen on ledges for minutes).
    "hunt_ledge_pig": dict(setup=["kill @e[type=pig,x={x},y={y},z={z},r=40]", "give {bot} iron_sword", "give {bot} diamond_pickaxe", "give {bot} cobblestone 32",
                                  "fill {x+5} {y} {z-2} {x+9} {y+6} {z+2} stone", "fill {x+6} {y+5} {z-1} {x+8} {y+6} {z+1} air",
                                  "summon pig {x+7} {y+5} {z}"],
                           monsters=[], seconds=150, after=[(1.0, "kr hunt {bot} pig porkchop 1")], job=True),
    # A portal built and gone through (task E) where the full runs met trouble: flat ground, a 2-high
    # tunnel through rock (the place has to be dug), lava beside the bot, and a ledge with a drop.
    "portal_flat":   dict(setup=PORTAL_KIT, monsters=[], seconds=75, after=PORTAL_AFTER, job=True),
    "portal_tunnel": dict(setup=[*PORTAL_KIT, "fill {x-7} 101 {z-6} {x+7} 106 {z+6} stone", "fill {x-7} 101 {z} {x+7} 102 {z} air"],
                          monsters=[], seconds=90, after=PORTAL_AFTER, job=True),
    "portal_lava":   dict(setup=[*PORTAL_KIT, "fill {x+1} 100 {z-4} {x+4} 100 {z+4} lava"], monsters=[], seconds=75, after=PORTAL_AFTER, job=True),
    "portal_ledge":  dict(setup=[*PORTAL_KIT, "fill {x-12} 95 {z+1} {x+12} 100 {z+12} air"], monsters=[], seconds=75, after=PORTAL_AFTER, job=True),
    # The same creeper cases with a shield in the pack (the bot takes it in its off hand and blocks).
    "creeper_shield":      dict(setup=["give {bot} shield"], monsters=[("creeper", 6, 0)], seconds=40),
    "creeper_pack_shield": dict(setup=["give {bot} stone_sword", "give {bot} shield"], monsters=[("zombie", 2, 1), ("zombie", -2, 2), ("creeper", 5, -3)],
                                seconds=60, after=[(0.0, "damage @e[family=monster,x={x},y={y},z={z},r=8] 1 entity_attack entity {bot}")]),
    # A creeper set off 2 blocks in front of a bot in iron with its reflexes off: bare, and sneaking
    # with a shield in the off hand (a raised shield is said to stop a blast from the front).
    "creeper_blast_bare": dict(setup=[*IRON_KIT, "kr reflexes {bot} off", "tp {bot} {x}.5 {y} {z}.5 facing {x+3} {y} {z}",
                                      "summon creeper {x+2} {y} {z} ~ ~ minecraft:start_exploding_forced"], monsters=[], seconds=10),
    "creeper_blast_shield": dict(setup=[*IRON_KIT, "replaceitem entity {bot} slot.weapon.offhand 0 shield", "kr reflexes {bot} off",
                                        "kr debug sneak {bot}", "tp {bot} {x}.5 {y} {z}.5 facing {x+3} {y} {z}",
                                        "summon creeper {x+2} {y} {z} ~ ~ minecraft:start_exploding_forced"], monsters=[], seconds=10),
    # The same blast with the reflexes on, as in the cave deaths of the D and E probes: a bot in iron
    # running from it, and one with a shield in its off hand.
    "creeper_blast_run":    dict(setup=[*IRON_KIT, "tp {bot} {x}.5 {y} {z}.5 facing {x+3} {y} {z}",
                                        "summon creeper {x+2} {y} {z} ~ ~ minecraft:start_exploding_forced"], monsters=[], seconds=10),
    "creeper_blast_block":  dict(setup=[*IRON_KIT, "replaceitem entity {bot} slot.weapon.offhand 0 shield", "tp {bot} {x}.5 {y} {z}.5 facing {x+3} {y} {z}",
                                        "summon creeper {x+2} {y} {z} ~ ~ minecraft:start_exploding_forced"], monsters=[], seconds=10),
    # A blaze 6 blocks in front of a bot in iron with its reflexes off: bare, and sneaking with a
    # shield in the off hand (does a raised shield stop its fireballs as it stops a blast?).
    "blaze_bare":   dict(setup=[*IRON_KIT, "kr reflexes {bot} off", "tp {bot} {x}.5 {y} {z}.5 facing {x+6} {y+1} {z}",
                                "summon blaze {x+6} {y+1} {z}"], monsters=[], seconds=20),
    "blaze_shield": dict(setup=[*IRON_KIT, "replaceitem entity {bot} slot.weapon.offhand 0 shield", "kr reflexes {bot} off",
                                "kr debug sneak {bot}", "tp {bot} {x}.5 {y} {z}.5 facing {x+6} {y+1} {z}",
                                "summon blaze {x+6} {y+1} {z}"], monsters=[], seconds=20),
    # Two blazes 8 blocks off a bot in iron with a sword and its reflexes on, without and with a shield.
    "blaze_fight":        dict(setup=[*IRON_KIT], monsters=[("blaze", 8, 0), ("blaze", 0, 8)], seconds=60),
    "blaze_one_shield":   dict(setup=[*IRON_KIT, "give {bot} shield"], monsters=[("blaze", 8, 0)], seconds=40),
    "blaze_fight_shield": dict(setup=[*IRON_KIT, "give {bot} shield"], monsters=[("blaze", 8, 0), ("blaze", 0, 8)], seconds=60),
    # Four blazes on one side of a bot with a shield and a bow hunting them: in the open, and from a box
    # of cobblestone with one window toward them (does cover keep it out of their volleys?).
    "blaze_pack_hunt":    dict(setup=[*IRON_KIT, "give {bot} shield", "give {bot} bow", "give {bot} arrow 64", "give {bot} cooked_beef 8"],
                               monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4), ("blaze", 14, 0)], seconds=120,
                               after=[(1.0, "kr hunt {bot} blaze blaze_rod 2")], job=True),
    "blaze_pack_pillbox": dict(setup=[*IRON_KIT, "give {bot} shield", "give {bot} bow", "give {bot} arrow 64", "give {bot} cooked_beef 8",
                                      "fill {x-1} {y} {z-1} {x+1} {y+1} {z-1} cobblestone", "fill {x-1} {y} {z+1} {x+1} {y+1} {z+1} cobblestone",
                                      "fill {x-1} {y} {z} {x-1} {y+1} {z} cobblestone", "setblock {x+1} {y} {z} cobblestone",
                                      "fill {x-1} {y+2} {z-1} {x+1} {y+2} {z+1} cobblestone"],
                               monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4), ("blaze", 14, 0)], seconds=120,
                               after=[(1.0, "kr hunt {bot} blaze blaze_rod 2")], job=True),
    # The pack hunt where the fortress probes died: in the Nether, with what those bots carried (a
    # cauldron and a water bucket for burning, a pickaxe and cobblestone), and with two skeletons behind
    # it as well (arrows took 11 hits off one of them).
    "nether_blaze_hunt":  dict(setup=[*NETHER_KIT], monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4), ("blaze", 14, 0)], seconds=150,
                               after=[(1.0, "kr hunt {bot} blaze blaze_rod 2")], job=True, nether=True, count="minecraft:blaze_rod"),
    # The same with a pack full of what was dug on the way there.
    "nether_blaze_full":  dict(setup=[*NETHER_KIT, *["give {bot} netherrack 64"] * 30], monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4), ("blaze", 14, 0)], seconds=150,
                               after=[(1.0, "kr hunt {bot} blaze blaze_rod 2")], job=True, nether=True, count="minecraft:blaze_rod"),
    # Where fr6 and fr16 died beside a fortress's spawner: in the shaft its flee dug and capped, with
    # blazes crowding round its mouth, and sent to hunt again every 30 s.
    "nether_blaze_hole":  dict(setup=["fill {x-20} {y-7} {z-20} {x+20} {y-1} {z+20} netherrack", *NETHER_KIT,
                                      "fill {x} {y-3} {z} {x} {y-1} {z} air"],
                               monsters=[("blaze", 2, 0), ("blaze", -2, 0), ("blaze", 0, 2), ("blaze", 0, -2),
                                         ("blaze", 2, 2), ("blaze", -2, -2), ("blaze", 3, -2), ("blaze", -3, 2)],
                               seconds=180, after=[(0.0, "setblock {x} {y-1} {z} netherrack"),
                                                   (0.5, "damage @e[type=blaze,x={x},y={y},z={z},r=8] 1 entity_attack entity {bot}"),
                                                   *[(3.0 + 30 * i, "kr hunt {bot} blaze blaze_rod 6") for i in range(6)]],
                               job=True, nether=True, count="minecraft:blaze_rod"),
    # With two water buckets more: the cauldron is packed up after a douse to be set down at the next fire.
    "nether_blaze_water": dict(setup=[*NETHER_KIT, "give {bot} water_bucket", "give {bot} water_bucket"],
                               monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4), ("blaze", 14, 0)], seconds=150,
                               after=[(1.0, "kr hunt {bot} blaze blaze_rod 2")], job=True, nether=True, count="minecraft:blaze_rod"),
    "nether_blaze_skel":  dict(setup=[*NETHER_KIT], monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4), ("blaze", 14, 0),
                                                           ("skeleton", -8, 6), ("skeleton", -8, -6)], seconds=150,
                               after=[(1.0, "kr hunt {bot} blaze blaze_rod 2")], job=True, nether=True, count="minecraft:blaze_rod"),
    # The same sent again every 30 s as an agent or a probe would after a dig-in (a hunt still running
    # starts over), in the open and from a box of cobblestone with a window toward the blazes: does
    # cover keep the skeletons behind out of sight, the hunt going, and bring rods?
    "nether_skel_resend": dict(setup=[*NETHER_KIT], monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4), ("blaze", 14, 0),
                                                           ("skeleton", -8, 6), ("skeleton", -8, -6)], seconds=150,
                               after=[(t, "kr hunt {bot} blaze blaze_rod 2") for t in (1.0, 31.0, 61.0, 91.0, 121.0)], job=True, nether=True,
                               count="minecraft:blaze_rod"),
    "nether_skel_box":    dict(setup=[*NETHER_KIT, *PILLBOX], monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4), ("blaze", 14, 0),
                                                                     ("skeleton", -8, 6), ("skeleton", -8, -6)], seconds=150,
                               after=[(t, "kr hunt {bot} blaze blaze_rod 2") for t in (1.0, 31.0, 61.0, 91.0, 121.0)], job=True, nether=True,
                               count="minecraft:blaze_rod"),
    # The fight of nether_wither from the dead end of a corridor one wide and two high in the rock, which
    # a wither skeleton does not fit into and which shows the bot only to what is in front of its mouth.
    "nether_corridor":    dict(setup=[*NETHER_KIT, "fill {x-7} {y} {z-2} {x+1} {y+3} {z+2} netherrack", "fill {x-5} {y} {z} {x+1} {y+1} {z} air",
                                      "execute in nether run tp {bot} {x-4}.5 {y} {z}.5 facing {x+9} {y+1} {z}"],
                               monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4),
                                         ("wither_skeleton", -9, 5), ("wither_skeleton", -9, -5), ("skeleton", -8, 8)], seconds=150,
                               after=[(t, "kr hunt {bot} blaze blaze_rod 2") for t in (1.0, 31.0, 61.0, 91.0, 121.0)], job=True, nether=True,
                               count="minecraft:blaze_rod"),
    # Wither skeletons walking in from behind as in a fortress's halls (they strike, and wither), with
    # a skeleton and the blazes: the hunt sent again every 30 s.
    "nether_wither":      dict(setup=[*NETHER_KIT], monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4),
                                                           ("wither_skeleton", -8, 3), ("wither_skeleton", -8, -3), ("skeleton", -8, 8)], seconds=150,
                               after=[(t, "kr hunt {bot} blaze blaze_rod 2") for t in (1.0, 31.0, 61.0, 91.0, 121.0)], job=True, nether=True,
                               count="minecraft:blaze_rod"),
    # One or two wither skeletons coming at a bot that is down to 9 health: what a fortress's halls ended most
    # fights with.
    "wither_low":         dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "damage {bot} 11"], monsters=[("wither_skeleton", 7, 0)], seconds=40, nether=True),
    "wither_low2":        dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "damage {bot} 11"], monsters=[("wither_skeleton", 7, 2), ("wither_skeleton", 7, -2)],
                               seconds=40, nether=True),
    # The same with milk in the pack against the Wither; with blazes and a skeleton too; and the Wither alone.
    "wither_low2_milk":   dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "give {bot} milk_bucket", "damage {bot} 11"],
                               monsters=[("wither_skeleton", 7, 2), ("wither_skeleton", 7, -2)], seconds=40, nether=True),
    "nether_wither_milk": dict(setup=[*NETHER_KIT, "give {bot} milk_bucket"], monsters=[("blaze", 10, 0), ("blaze", 10, 4), ("blaze", 10, -4),
                                                           ("wither_skeleton", -8, 3), ("wither_skeleton", -8, -3), ("skeleton", -8, 8)], seconds=150,
                               after=[(t, "kr hunt {bot} blaze blaze_rod 2") for t in (1.0, 31.0, 61.0, 91.0, 121.0)], job=True, nether=True,
                               count="minecraft:blaze_rod"),
    "withered_milk":      dict(setup=[*NETHER_KIT, "give {bot} milk_bucket", "damage {bot} 12"], monsters=[], seconds=30, nether=True,
                               after=[(1.0, "effect {bot} wither 20 0 true")]),
    # The same at full health and no flee to begin with: how much of a fight each swing and block is worth.
    "wither_two":         dict(setup=[*NETHER_KIT, "give {bot} diamond_sword"], monsters=[("wither_skeleton", 7, 2), ("wither_skeleton", 7, -2)],
                               seconds=40, nether=True),
    # From farther off, with room to shoot them as they come; and one.
    "wither_far":         dict(setup=[*NETHER_KIT, "give {bot} diamond_sword"], monsters=[("wither_skeleton", 13, 2), ("wither_skeleton", 13, -2)],
                               seconds=40, nether=True),
    "wither_far1":        dict(setup=[*NETHER_KIT, "give {bot} diamond_sword"], monsters=[("wither_skeleton", 13, 0)], seconds=40, nether=True),
    # Three skeletons with bows, the same way.
    "skeletons_three":    dict(setup=[*NETHER_KIT, "give {bot} diamond_sword"], monsters=[("skeleton", 9, 0), ("skeleton", 9, 4), ("skeleton", 9, -4)],
                               seconds=60, nether=True),
    # Four round a bot at 16 health on nether brick, as where it ran from them into the line of their arrows.
    "skeletons_four":     dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "damage {bot} 4", "fill {x-9} {y-3} {z-9} {x+9} {y-1} {z+9} nether_brick"],
                               monsters=[("skeleton", 5, 1), ("skeleton", -5, 1), ("skeleton", 1, 6), ("skeleton", -1, -6)], seconds=60, nether=True),
    # Five blazes within 3 blocks of the bot on a fortress's nether brick (the hall's whole floor, as on
    # a bridge: a run ends on brick too), as at the spawner where three of eight probes died in their
    # first minute: the hunt sent at once and again 30 s on.
    "nether_blaze_close": dict(setup=[*NETHER_KIT, "fill {x-16} {y-4} {z-16} {x+16} {y-1} {z+16} nether_brick"],
                               monsters=[("blaze", 2, 1), ("blaze", -2, 1), ("blaze", 1, -2), ("blaze", 0, 3), ("blaze", -2, -2)], seconds=60,
                               after=[(t, "kr hunt {bot} blaze blaze_rod 2") for t in (1.0, 31.0)], job=True, nether=True,
                               count="minecraft:blaze_rod"),
    # Four blazes round a bot in a hall of nether brick with pillars in it: places out of their sight a few steps off.
    "nether_pillars":     dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "fill {x-16} {y-4} {z-16} {x+16} {y-1} {z+16} nether_brick",
                                      *["fill {x%+d} {y} {z%+d} {x%+d} {y+4} {z%+d} nether_brick" % (a, b, a + 2, b + 2) for a in (-6, 4) for b in (-6, 4)]],
                               monsters=[("blaze", 9, 1), ("blaze", -9, 1), ("blaze", 1, 9), ("blaze", 1, -9)], seconds=90,
                               after=[(t, "kr hunt {bot} blaze blaze_rod 2") for t in (1.0, 31.0, 61.0)], job=True, nether=True, count="minecraft:blaze_rod"),
    # Hoglins (animals to the game, but they attack on sight): two walking in, nothing else.
    # Piglins round a bot that carries a golden helmet (worn in the Nether): they leave it alone unless
    # it strikes one; and the same with no gold, when they are after it.
    "nether_piglin_gold": dict(setup=[*NETHER_KIT, "give {bot} golden_helmet"], monsters=[("piglin", 5, 2), ("piglin", 6, -3), ("piglin", -5, 4)],
                               seconds=60, nether=True),
    "nether_piglin":      dict(setup=[*NETHER_KIT], monsters=[("piglin", 5, 2), ("piglin", 6, -3), ("piglin", -5, 4)], seconds=60, nether=True),
    "nether_hoglin":      dict(setup=[*NETHER_KIT], monsters=[("hoglin", 8, 2), ("hoglin", 8, -2)], seconds=60, nether=True),
    # Four around it, as at a fortress's spawner: more than a shield faces, run from.
    "blaze_pack_shield":  dict(setup=[*IRON_KIT, "give {bot} shield"], monsters=[("blaze", 10, 0), ("blaze", 0, 10), ("blaze", -10, 0), ("blaze", 0, -10)], seconds=60),
    # Set alight (a fire block at the feet): one burned from 9 to 0 by a lava lake with a water bucket in its pack.
    "fire_douse":      dict(setup=["give {bot} water_bucket", "damage {bot} 6", "setblock {x} {y} {z} fire"], monsters=[], seconds=20),
    "fire_nobucket":   dict(setup=["damage {bot} 6", "setblock {x} {y} {z} fire"], monsters=[], seconds=20),
    # The same in a shaft the bot dug itself into, the fire on netherrack, where it never goes out: no
    # cell beside it to step to.
    "fire_shaft":      dict(setup=["setblock {x} {y-1} {z} netherrack", "fill {x-1} {y} {z-1} {x+1} {y+1} {z-1} netherrack", "fill {x-1} {y} {z+1} {x+1} {y+1} {z+1} netherrack",
                                   "fill {x-1} {y} {z} {x-1} {y+1} {z} netherrack", "fill {x+1} {y} {z} {x+1} {y+1} {z} netherrack",
                                   "damage {bot} 6", "setblock {x} {y} {z} fire"], monsters=[], seconds=20),
    # In the Nether with a cauldron and a water bucket, set alight in a 3x3 pit whose floor burns on
    # netherrack: every cell beside the bot is on fire (fireballs light the ground round a bot, and a
    # douse that counted only air there found no cell for the cauldron).
    "nether_fire_pit": dict(setup=["give {bot} cauldron", "give {bot} water_bucket", "give {bot} diamond_pickaxe",
                                   "fill {x-2} {y-1} {z-2} {x+2} {y+2} {z+2} netherrack", "fill {x-1} {y} {z-1} {x+1} {y+2} {z+1} air",
                                   "damage {bot} 6", "fill {x-1} {y} {z-1} {x+1} {y} {z+1} fire"], monsters=[], seconds=25, nether=True),
    # The same in the 1x1 hole of a dig-in through a fortress's nether brick, a sword in hand and the
    # pickaxe in the pack: a wall is dug for the cauldron (a bot burned to death in such a hole with two).
    "nether_fire_hole": dict(setup=["give {bot} iron_sword", "give {bot} cauldron", "give {bot} water_bucket", "give {bot} diamond_pickaxe",
                                    "fill {x-2} {y-1} {z-2} {x+2} {y+3} {z+2} nether_brick", "fill {x} {y} {z} {x} {y+2} {z} air",
                                    "damage {bot} 6", "setblock {x} {y} {z} fire"], monsters=[], seconds=25, nether=True),
    # How long a burn lasts with a cauldron of water two blocks off, six off, up a step, along a tunnel two
    # high, carried in the open and in the tunnel, and none. At a fortress 14 of 51 of them took as long as the fire burns.
    "nether_burn_none":   dict(setup=[*NETHER_KIT], monsters=[], seconds=132, nether=True, after=burning()),
    "nether_burn_near":   dict(setup=[*NETHER_KIT], monsters=[], seconds=132, nether=True, after=burning("setblock {x+2} {y} {z} " + WATER)),
    "nether_burn_far":    dict(setup=[*NETHER_KIT], monsters=[], seconds=132, nether=True, after=burning("setblock {x+6} {y} {z+1} " + WATER)),
    "nether_burn_step":   dict(setup=[*NETHER_KIT], monsters=[], seconds=132, nether=True,
                               after=burning("fill {x+2} {y} {z} {x+4} {y} {z} netherrack", "setblock {x+4} {y+1} {z} " + WATER)),
    # The cauldron six blocks off and a magma cube at the bot as it burns.
    "nether_burn_cube":   dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "clear {bot} cauldron", "setblock {x+6} {y} {z} " + WATER],
                               monsters=[("magma_cube", -3, 0)], seconds=30, nether=True,
                               after=[(1.0, "setblock {x} {y} {z} fire"), (1.5, "setblock {x} {y} {z} air")]),
    # The cauldron on the lip of a hole one deep, and behind the corner of two blocks.
    "nether_burn_lip":    dict(setup=[*NETHER_KIT], monsters=[], seconds=132, nether=True,
                               after=burning("fill {x-1} {y} {z-1} {x+1} {y} {z+1} netherrack", "setblock {x} {y} {z} air", "setblock {x+1} {y+1} {z} " + WATER)),
    "nether_burn_corner": dict(setup=[*NETHER_KIT], monsters=[], seconds=132, nether=True,
                               after=burning("fill {x+1} {y} {z} {x+1} {y+1} {z} netherrack", "fill {x} {y} {z+1} {x} {y+1} {z+1} netherrack", "setblock {x+1} {y} {z+1} " + WATER)),
    "nether_burn_hall":   dict(setup=[*NETHER_KIT, *BURN_HALL], monsters=[], seconds=132, nether=True, after=burning("setblock {x+3} {y} {z} " + WATER)),
    "nether_burn_carry":  dict(setup=[*NETHER_KIT], monsters=[], seconds=132, nether=True, after=burning(carried=True)),
    "nether_burn_hall_carry": dict(setup=[*NETHER_KIT, *BURN_HALL], monsters=[], seconds=132, nether=True, after=burning(*BURN_HALL, carried=True)),
    # Fallen into lava one block under the ground beside it, as at the end of a crossing's leg (a bot
    # burned there from 20 to dead in 5 s): out by jumping. Then the middle of a 3x3 pool, the ground
    # two cells off and a block up.
    "nether_lava_hole": dict(setup=[*NETHER_KIT, "fill {x-3} {y-3} {z-3} {x+3} {y-1} {z+3} netherrack", "setblock {x} {y-1} {z} lava"],
                             monsters=[], seconds=15, nether=True),
    "nether_lava_pool": dict(setup=[*NETHER_KIT, "fill {x-3} {y-3} {z-3} {x+3} {y-1} {z+3} netherrack", "fill {x-1} {y-1} {z-1} {x+1} {y-1} {z+1} lava"],
                             monsters=[], seconds=15, nether=True),
    # Dropped into the middle of a lava pool two deep, as bots knocked off a ledge into the Nether's lava sea,
    # where the ground was past the two cells a douse looked at ("no ground beside the fire") and they burned
    # to death: the shore 4 and 6 blocks off.
    "nether_lava_pool4": dict(setup=[*NETHER_KIT, "fill {x-6} {y-3} {z-6} {x+6} {y-1} {z+6} netherrack", "fill {x-3} {y-2} {z-3} {x+3} {y-1} {z+3} lava",
                                     "execute in nether run tp {bot} {x}.5 {y+3} {z}.5"], monsters=[], seconds=20, nether=True),
    "nether_lava_pool6": dict(setup=[*NETHER_KIT, "fill {x-8} {y-3} {z-8} {x+8} {y-1} {z+8} netherrack", "fill {x-5} {y-2} {z-5} {x+5} {y-1} {z+5} lava",
                                     "execute in nether run tp {bot} {x}.5 {y+3} {z}.5"], monsters=[], seconds=20, nether=True),
    # In the lava sea a step from its shore, too deep to stand in (two bots after pearls burned to death
    # there, up and back in five times over).
    "nether_lava_shore": dict(setup=[*NETHER_KIT, "fill {x-6} {y-6} {z-6} {x+6} {y-1} {z+6} netherrack", "fill {x} {y-5} {z-4} {x+5} {y-1} {z+4} lava",
                                     "execute in nether run tp {bot} {x}.8 {y-1} {z}.5"], monsters=[], seconds=20, nether=True),
    # At the end of its own tunnel, one wide and two high with a corner 4 behind it, when lava comes in there
    # (a bot after pearls stood still in it until dead).
    "nether_lava_tunnel": dict(setup=[*NETHER_KIT, "fill {x-8} {y-3} {z-8} {x+12} {y+5} {z+12} netherrack", "fill {x} {y} {z} {x+4} {y+1} {z} air",
                                      "fill {x+4} {y} {z} {x+4} {y+1} {z+10} air"], monsters=[], seconds=25, nether=True,
                               after=[(1.0, "fill {x-1} {y} {z} {x-1} {y+1} {z} lava")]),
    # The same two with a potion of fire resistance (the drinkable kind, 3 minutes) in the pack: out of
    # the lava before the effect runs out, and no standing in it for the drink.
    "nether_lava_pool_potion":  dict(setup=[*NETHER_KIT, "give {bot} potion 1 12", "fill {x-3} {y-3} {z-3} {x+3} {y-1} {z+3} netherrack",
                                            "fill {x-1} {y-1} {z-1} {x+1} {y-1} {z+1} lava"], monsters=[], seconds=15, nether=True),
    "nether_lava_pool4_potion": dict(setup=[*NETHER_KIT, "give {bot} potion 1 12", "fill {x-6} {y-3} {z-6} {x+6} {y-1} {z+6} netherrack",
                                            "fill {x-3} {y-2} {z-3} {x+3} {y-1} {z+3} lava", "execute in nether run tp {bot} {x}.5 {y+3} {z}.5"],
                                     monsters=[], seconds=200, nether=True),
    # An enderman hunt by lava, as in a warped forest over the lava sea: one enderman on a 3x3 island in
    # a lava pool two deep, 7 blocks off across it, and one more on the bot's side. The attack's own
    # navigation walked bots after endermen into the lava sea.
    "nether_enderman_moat": dict(setup=[*NETHER_KIT, "fill {x+3} {y-2} {z-6} {x+13} {y-1} {z+6} lava",
                                        "fill {x+7} {y-2} {z-1} {x+9} {y-1} {z+1} netherrack",
                                        "summon enderman {x+8} {y} {z}", "summon enderman {x-8} {y} {z+6}"],
                                 monsters=[], seconds=90, after=[(1.0, "kr hunt {bot} enderman ender_pearl 2")], job=True, nether=True,
                                 count="minecraft:ender_pearl"),
    # Up out of a tunnel through rock with a cave across it, four skeletons in the cave: two bots on their way
    # up to a fortress were shot from 20 to 8 from one.
    "nether_up_cave": dict(setup=[*NETHER_KIT, "fill {x-8} {y} {z-8} {x+8} {y+9} {z+8} netherrack", "fill {x-8} {y+14} {z-8} {x+8} {y+23} {z+8} netherrack",
                                  "fill {x} {y} {z} {x} {y+1} {z} air", "execute in nether run tp {bot} {x}.5 {y} {z}.5",
                                  "summon skeleton {x+5} {y+10} {z}", "summon skeleton {x-5} {y+10} {z+3}", "summon skeleton {x} {y+10} {z-5}",
                                  "summon skeleton {x+3} {y+10} {z+6}"],
                           monsters=[], seconds=90, job=True, nether=True, after=[(1.0, "kr comeup {bot} {x} {y+20} {z}")]),
    # The same up through two caves with nothing in them: its sides are walled a row at a time, and a block placed
    # right after a wall's is refused (item use has a cooldown). Count "placing failed" in the server's log.
    "nether_up_caves": dict(setup=[*NETHER_KIT, "fill {x-8} {y} {z-8} {x+8} {y+23} {z+8} netherrack", "fill {x-41} {y+5} {z-41} {x+41} {y+8} {z+41} air",
                                   "fill {x-41} {y+13} {z-41} {x+41} {y+16} {z+41} air", "fill {x} {y} {z} {x} {y+1} {z} air",
                                   "execute in nether run tp {bot} {x}.5 {y} {z}.5"],
                            monsters=[], seconds=90, job=True, nether=True, after=[(1.0, "kr comeup {bot} {x} {y+20} {z}")]),
    # No blaze in sight and a spawner 20 above: waited for beside it (a hunt at y 53 of a fortress missed its
    # spawner at 70; the bot ends within 8 blocks of it, at about y + 14).
    "nether_spawner_up": dict(setup=[*NETHER_KIT, "fill {x-8} {y+9} {z-8} {x+16} {y+24} {z+8} netherrack", "fill {x+9} {y+19} {z-1} {x+11} {y+21} {z+1} air",
                                     "setblock {x+10} {y+20} {z} mob_spawner"],
                              monsters=[], seconds=75, job=True, nether=True, after=[(1.0, "kr hunt {bot} blaze blaze_rod 2")]),
    # A flee with nowhere to run but up, on three blocks over lava, five wither skeletons on an island four blocks
    # off: a pillar jumped at a sprint is thrown forward, off the ledge.
    "nether_ledge_pillar": dict(setup=[*NETHER_KIT, "fill {x-1} {y+3} {z} {x+1} {y+3} {z} nether_brick", "fill {x-6} {y+3} {z-2} {x-5} {y+3} {z+2} nether_brick",
                                       "execute in nether run tp {bot} {x}.5 {y+4} {z}.5", "fill {x-20} {y-1} {z-20} {x+20} {y-1} {z+20} lava",
                                       *[f"summon wither_skeleton {{x-5}} {{y+4}} {{z{d:+d}}}" for d in (-2, -1, 0, 1, 2)]],
                                monsters=[], seconds=25, nether=True),
    # A blaze shut in a room 5 blocks off and two in sight beyond it.
    "nether_blaze_unseen": dict(setup=[*NETHER_KIT, "fill {x+4} {y} {z-2} {x+8} {y+4} {z+2} nether_brick hollow", "summon blaze {x+6} {y+1} {z}"],
                                monsters=[("blaze", -14, -3), ("blaze", -14, 3)], seconds=60, job=True, nether=True, count="minecraft:blaze_rod",
                                after=[(1.0, "kr hunt {bot} blaze blaze_rod 2")]),
    # Four blazes shut in a room 3 blocks off.
    "nether_blaze_shut": dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "fill {x+2} {y} {z-2} {x+6} {y+4} {z+2} nether_brick hollow",
                                     *["summon blaze {x+%d} {y+1} {z%+d}" % (a, b) for a in (3, 4) for b in (-1, 1)]],
                              monsters=[], seconds=60, job=True, nether=True, after=[(1.0, "kr hunt {bot} blaze blaze_rod 2")]),
    # In a closed shaft in nether brick, with a fence (joined on one side, as one at a fortress was) or stairs in one side at head
    # height and two blazes in the room behind it.
    **{f"nether_hole_{n}": dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "fill {x-8} {y} {z-8} {x+8} {y+5} {z+8} nether_brick",
                                       "fill {x+2} {y} {z-2} {x+6} {y+3} {z+2} air", "fill {x} {y} {z} {x} {y+1} {z} air",
                                       "setblock {x+1} {y+1} {z+1} air", "setblock {x+1} {y+1} {z} " + b, "execute in nether run tp {bot} {x}.5 {y} {z}.5", *more],
                                monsters=[], seconds=60, nether=True, after=[(0.5, "summon blaze {x+3} {y} {z+1}"), (0.5, "summon blaze {x+3} {y} {z+2}"),
                                                                           (1.5, "damage @e[type=blaze,x={x+3},y={y},z={z},r=8] 1 entity_attack entity {bot}")])
       for n, b, *more in (("fence", "nether_brick_fence"), ("fence_low", "nether_brick_fence", "damage {bot} 13"),
                           ("stairs", 'nether_brick_stairs ["weirdo_direction"=2]'))},
    # A floor with a layer of fences in it, where a bot run from a fight digs its hole: fences on all its sides.
    "nether_dig_fences": dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "fill {x-12} {y-4} {z-12} {x+12} {y-1} {z+12} nether_brick",
                                     "fill {x-12} {y-2} {z-12} {x+12} {y-2} {z+12} nether_brick_fence", "damage {bot} 13"],
                              monsters=[("wither_skeleton", 7, 2), ("blaze", 9, -2)], seconds=60, nether=True),
    # Two blazes in a low room beside the bot's, the wall between opened once its bow is drawn on them.
    "nether_blaze_opens": dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "fill {x-6} {y-1} {z-6} {x+6} {y+5} {z+6} nether_brick",
                                      "fill {x} {y} {z} {x} {y+1} {z} air", "fill {x+2} {y} {z-1} {x+3} {y+1} {z+1} air",
                                      "execute in nether run tp {bot} {x}.5 {y} {z}.5"],
                               monsters=[], seconds=60, job=True, nether=True, count="minecraft:blaze_rod",
                               after=[(0.5, "summon blaze {x+2} {y} {z-1}"), (0.5, "summon blaze {x+3} {y} {z+1}"), (1.0, "kr hunt {bot} blaze blaze_rod 2"),
                                      (2.0, "fill {x+1} {y} {z} {x+1} {y+1} {z} air")]),
    # Alight at 9 health with three blazes at hand and a cauldron of water three blocks off.
    "nether_burn_blazes": dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "clear {bot} cauldron", "setblock {x+3} {y} {z} " + WATER, "damage {bot} 11"],
                               monsters=[("blaze", 2, 3), ("blaze", 4, -2), ("blaze", -2, 2)], seconds=40, nether=True,
                               after=[(1.0, "setblock {x} {y} {z} fire"), (1.5, "setblock {x} {y} {z} air")]),
    # Three rods put away in a chest: in a closed shaft in nether brick, and in the open (it digs in first).
    "nether_stash":      dict(setup=[*NETHER_KIT, "give {bot} blaze_rod 3", "give {bot} chest 2", "fill {x-4} {y} {z-4} {x+4} {y+4} {z+4} nether_brick",
                                     "fill {x} {y} {z} {x} {y+1} {z} air", "execute in nether run tp {bot} {x}.5 {y} {z}.5"],
                              monsters=[], seconds=20, nether=True, after=[(1.0, "kr stash {bot} blaze_rod")], job=True, count="minecraft:blaze_rod"),
    "nether_stash_open": dict(setup=[*NETHER_KIT, "give {bot} blaze_rod 3", "give {bot} chest 2", "fill {x-6} {y-6} {z-6} {x+6} {y-1} {z+6} netherrack"],
                              monsters=[], seconds=30, nether=True, after=[(1.0, "kr stash {bot} blaze_rod")], job=True, count="minecraft:blaze_rod"),
    # Two skeletons in a pen of fences, shooting out of it where the bot cannot get at them, and no job to leave for.
    "skeletons_pen":    dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "fill {x+4} {y} {z-4} {x+12} {y} {z+4} nether_brick_fence",
                                    "fill {x+5} {y} {z-3} {x+11} {y} {z+3} air"],
                             monsters=[("skeleton", 8, -1), ("skeleton", 8, 1)], seconds=45, nether=True),
    # In an open shaft three deep in a fortress's floor, reflexes off: what reaches the bot there, and (_a) what it reaches.
    **{f"pit_{n}{a}": dict(setup=[*NETHER_KIT, "give {bot} diamond_sword", "fill {x-12} {y} {z-12} {x+12} {y+2} {z+12} nether_brick", "fill {x} {y} {z} {x} {y+2} {z} air",
                                  "execute in nether run tp {bot} {x}.5 {y} {z}.5", "kr reflexes {bot} off"],
                           monsters=[], seconds=40, nether=True,
                           after=[*[(0.0, "summon %s {x%+d} {y+3} {z%+d}" % (m, dx, dz)) for m, dx, dz in mobs],
                                  *([(t + 0.5, "kr attack {bot}") for t in range(1, 38, 2)] if a else [])])
       for n, mobs in {"blazes": [("blaze", 4, 2), ("blaze", -4, 2), ("blaze", 3, -4), ("blaze", -3, -3)],
                       "withers": [("wither_skeleton", 4, 2), ("wither_skeleton", -4, 2), ("wither_skeleton", 3, -4)],
                       "skels": [("skeleton", 5, 2), ("skeleton", -5, 2)]}.items() for a in ("", "_a")},
    # A flee in a slot in rock too hard to dig, a blaze behind bars beside it, no harm done to the bot: up is the only
    # way (at a fortress one hopped in its slot for 43 s, its pillar begun anew every half second, and was shot dead).
    "nether_slot_blaze": dict(setup=[*NETHER_KIT, "clear {bot} cauldron", "gamerule naturalregeneration false", "effect {bot} fire_resistance 60 0 true",
                                     "fill {x-12} {y-1} {z-12} {x+12} {y+4} {z+12} obsidian", "fill {x} {y} {z} {x} {y+4} {z+1} air",
                                     "fill {x+1} {y+1} {z} {x+2} {y+1} {z} iron_bars", "fill {x+3} {y} {z} {x+3} {y+1} {z} iron_bars",
                                     "fill {x+4} {y} {z} {x+4} {y+1} {z} air", "execute in nether run tp {bot} {x}.5 {y} {z}.5",
                                     "damage {bot} 23", "effect {bot} resistance 60 255 true"],
                              monsters=[("blaze", 4, 0)], seconds=15, nether=True, after=[(14.0, "gamerule naturalregeneration true")]),
    # A run from five wither skeletons along a walkway over lava, up a step and round two corners: at a fortress
    # bots fleeing with 20 health went off such ways into the lava sea.
    "nether_ledge_run": dict(setup=[*NETHER_KIT, "fill {x-12} {y+3} {z-2} {x-7} {y+3} {z+2} nether_brick", "fill {x-7} {y+3} {z} {x+3} {y+3} {z} nether_brick",
                                    "execute in nether run tp {bot} {x}.5 {y+4} {z}.5", "fill {x-20} {y-1} {z-20} {x+20} {y-1} {z+20} lava",
                                    "fill {x+4} {y+4} {z} {x+4} {y+4} {z+4} nether_brick", "fill {x+4} {y+4} {z+4} {x+9} {y+4} {z+4} nether_brick",
                                    "fill {x+9} {y+4} {z-4} {x+9} {y+4} {z+4} nether_brick", "fill {x+9} {y+4} {z-1} {x+12} {y+4} {z+1} nether_brick",
                                    *[f"summon wither_skeleton {{x-8}} {{y+4}} {{z{d:+d}}}" for d in (-2, -1, 0, 1, 2)]],
                             monsters=[], seconds=30, nether=True),
    # A fortress's bridge, three wide, over the lava sea 17 below, with magma cubes on it: at a fortress over the sea
    # three of seven deaths of bots that hunted there were in the sea, one in a fight with magma cubes that took
    # the bot off the bridge's side in 4 s.
    "nether_bridge_magma": dict(setup=[*NETHER_KIT, "fill {x-6} {y-19} {z-6} {x+6} {y-1} {z+6} netherrack", "fill {x-6} {y-1} {z-1} {x+6} {y-1} {z+1} nether_brick",
                                       # the bridge first: the bot stands on it while the rest is dug out
                                       "fill {x-5} {y-17} {z-5} {x+5} {y-1} {z+5} air replace netherrack", "fill {x-5} {y-18} {z-5} {x+5} {y-18} {z+5} lava"],
                                monsters=[("magma_cube", 4, 0), ("magma_cube", -4, 0), ("magma_cube", 3, 1)], seconds=45, nether=True),
    # Magma cubes of any size from every side, as in a basalt delta by the portal: two of five pearl probes
    # died among them at one place, on a flee.
    "nether_magma_pack": dict(setup=[*NETHER_KIT], monsters=[("magma_cube", 6, 0), ("magma_cube", -5, 4), ("magma_cube", 2, -7), ("magma_cube", -6, -5),
                                                             ("magma_cube", 4, 7)], seconds=60, job=True, nether=True,
                              after=[(1.0, "kr hunt {bot} enderman ender_pearl 1")]),
    # One angered across a strip of lava beside the bot, and one more on the bot's side: a bot stood at the
    # lava's edge for the one it had hit, was knocked in and died.
    "nether_enderman_shore": dict(setup=[*NETHER_KIT, "fill {x+2} {y-2} {z-8} {x+5} {y-1} {z+8} lava",
                                         "summon enderman {x+8} {y} {z}", "summon enderman {x+9} {y} {z+5}"],
                                  monsters=[], seconds=90, job=True, nether=True, count="minecraft:ender_pearl",
                                  after=[(1.0, "damage @e[type=enderman,x={x},y={y},z={z},r=20] 1 entity_attack entity {bot}"),
                                         (1.5, "kr hunt {bot} enderman ender_pearl 2")]),
    # The same from a shelf: the bot 5 blocks up on netherrack, lava two deep at the shelf's foot and
    # the enderman on the floor past it. Bots in a warped forest went from y 37 into the lava sea at
    # 31 within a second of an attack starting.
    "nether_enderman_ledge": dict(setup=[*NETHER_KIT, "fill {x-6} {y} {z-8} {x+2} {y+4} {z+8} netherrack",
                                         "fill {x+3} {y-2} {z-8} {x+8} {y-1} {z+8} lava",
                                         "execute in nether run tp {bot} {x}.5 {y+5} {z}.5", "summon enderman {x+11} {y} {z}"],
                                  monsters=[], seconds=60, after=[(1.0, "kr hunt {bot} enderman ender_pearl 1")], job=True, nether=True,
                                  count="minecraft:ender_pearl"),
    "pack_unarmed":    dict(setup=[], monsters=[("skeleton", 9, 0), ("zombie", -8, 3), ("zombie", 2, -9)], seconds=60),
    # The other side of digging in under fire: the one that shoots 5 blocks off, the bot hurt
    # enough to flee at once. The hole takes about four seconds, and the arrows keep coming.
    # One that shoots from just past 14 blocks, already after the bot: at 14.7 to 15.3 one shot an
    # armed bot in iron ten times while it counted no threat.
    "skeleton_far_iron": dict(setup=[*IRON_KIT], monsters=[("skeleton", 15, 0)], seconds=45,
                              after=[(0.0, "damage @e[family=monster,x={x},y={y},z={z},r=20] 1 entity_attack entity {bot}")]),
    # What killed two bots after diamonds and iron in caves: a stone sword, no armor, zombies at its
    # side and a creeper coming, all after it (the zombies hit it through the creeper flee).
    "creeper_pack_stone": dict(setup=["give {bot} stone_sword"], monsters=[("zombie", 2, 1), ("zombie", -2, 2), ("creeper", 5, -3)], seconds=60,
                               after=[(0.0, "damage @e[family=monster,x={x},y={y},z={z},r=8] 1 entity_attack entity {bot}")]),
    "skeleton_close":  dict(setup=["damage {bot} 8"], monsters=[("skeleton", 5, 0)], seconds=45),
    "creeper":         dict(setup=[], monsters=[("creeper", 6, 0)], seconds=40),
    "enderman_angry":  dict(setup=[], monsters=[("enderman", 8, 0)], seconds=45,
                            after=[(1.0, "damage @e[type=enderman,x={x},y={y},z={z},r=20] 1 entity_attack entity {bot}")]),
    # A second zombie sealed in a cell under the floor, 3 blocks to the side: it never sees the bot, and
    # must not keep the flee from digging in or from ending.
    "zombie_cave":     dict(setup=["damage {bot} 8", "fill {x-3} 97 {z+3} {x-3} 98 {z+3} air", "summon zombie {x-3} 97 {z+3}"],
                            monsters=[("zombie", 3, 0)], seconds=45),
    # The agent's own dig_in while a monster closes in: does asking for it help or hurt?
    "digin_zombie_3":  dict(setup=["damage {bot} 8"], monsters=[("zombie", 3, 0)], seconds=45, after=[(0.0, "kr digin {bot}")]),
    "digin_zombie_6":  dict(setup=["damage {bot} 8"], monsters=[("zombie", 6, 0)], seconds=45, after=[(0.0, "kr digin {bot}")]),
    # A dig-in from inside the water cauldron of a douse, on nether brick (a bot dug under one four
    # times and never dropped).
    # Beside two holes already there: the side of its own is open to them (one dug in so eight times, each time
    # taken for open and left, and was shot in between until it died).
    "digin_beside_hole": dict(setup=["give {bot} diamond_pickaxe", "give {bot} cobblestone 16", "fill {x+1} {y-3} {z} {x+1} {y-1} {z} air",
                                     "fill {x} {y-3} {z+1} {x} {y-1} {z+1} air", "tp {bot} {x}.5 {y} {z}.5"],
                              monsters=[], seconds=20, after=[(1.0, "kr digin {bot}")]),
    "digin_cauldron":  dict(setup=["give {bot} diamond_pickaxe", "give {bot} cobblestone 16", "fill {x-2} {y-4} {z-2} {x+2} {y-1} {z+2} nether_brick",
                                   'setblock {x} {y} {z} cauldron ["fill_level"=6,"cauldron_liquid"="water"]'],
                            monsters=[], seconds=30, nether=True, after=[(1.0, "kr digin {bot}")]),
    "digin_zombie_9":  dict(setup=["damage {bot} 8"], monsters=[("zombie", 9, 0)], seconds=45, after=[(0.0, "kr digin {bot}")]),
    # The death of the task C run: a bot gathering stone mines its way into water and goes on working
    # under it. A block of stone under the bot with a 1x1 column of water in it, four deep, under the
    # stone the bot stands on: that one is the nearest stone, so the bot opens the column itself.
    "drown_mining":    dict(setup=["give {bot} stone_pickaxe", "fill {x-4} 80 {z-4} {x+4} 100 {z+4} stone",
                                   "fill {x} 96 {z} {x} 99 {z} water"],
                            monsters=[], seconds=90, after=[(0.0, "kr gather {bot} stone 40")], water=True),
    # The same with one source at the top and the water falling down the column from it, as it does
    # into a pit dug under a lake or an aquifer.
    # The bot has a few blocks, as one that has been gathering has: the reflex closes falling water
    # off with one.
    "drown_flowing":   dict(setup=["give {bot} stone_pickaxe", "give {bot} cobblestone 4",
                                   "fill {x-4} 80 {z-4} {x+4} 100 {z+4} stone",
                                   "fill {x} 96 {z} {x} 99 {z} air", "setblock {x} 99 {z} water"],
                            monsters=[], seconds=90, after=[(0.0, "kr gather {bot} stone 40")], water=True),
    # The same without them: all it can have is the drop of the one block it broke on the way in.
    # Until the gather took its blocks around where it started, it dug the pit's floor next and had
    # two; since then the reflex often has nothing to close the water off with.
    "drown_flowing_noblock": dict(setup=["give {bot} stone_pickaxe", "fill {x-4} 80 {z-4} {x+4} 100 {z+4} stone",
                                         "fill {x} 96 {z} {x} 99 {z} air", "setblock {x} 99 {z} water"],
                                  monsters=[], seconds=90, after=[(0.0, "kr gather {bot} stone 40")], water=True),
    # The same with a bot that has no block for certain: what it picked up is taken from it just
    # before the reflex begins (5 s under water, about 6 s after the gather starts). It keeps its
    # pickaxe, and the pit's walls are stone.
    "drown_flowing_bare": dict(setup=["give {bot} stone_pickaxe", "fill {x-4} 80 {z-4} {x+4} 100 {z+4} stone",
                                      "fill {x} 96 {z} {x} 99 {z} air", "setblock {x} 99 {z} water"],
                               monsters=[], seconds=60,
                               after=[(0.0, "kr gather {bot} stone 40"), (5.6, "clear {bot} cobblestone")], water=True),
    # The two deaths of the second task C run: a bot under water, 0.2 from the edge of its cell, with
    # air over its own column and a block over the next one, at the height its head comes up to. Two
    # columns of water three deep in stone, the one under the bot open to the sky; the bot drops in and
    # is then put off the middle, 0.1 of its body under the other column's roof.
    "drown_ledge":     dict(setup=["fill {x-4} 80 {z-4} {x+4} 100 {z+4} stone", "fill {x-1} 96 {z} {x} 98 {z} water",
                                   "fill {x} 99 {z} {x} 100 {z} air"],
                            monsters=[], seconds=60, after=[(2.0, "tp {bot} {x}.2 96 {z}.5")], water=True),
    # Under water with a block over its own column (the death of an obtain for 128 cobblestone: dirt
    # over the bot under the ground, "not rising" for 34 s). A flooded room in stone two high, three
    # by three, two blocks of dirt over it and open air above those; the bot is put in its middle.
    "drown_roofed":    dict(setup=["fill {x-4} 80 {z-4} {x+4} 100 {z+4} stone", "fill {x-1} 96 {z-1} {x+1} 97 {z+1} water",
                                   "fill {x} 98 {z} {x} 99 {z} dirt", "setblock {x} 100 {z} air"],
                            monsters=[], seconds=60, after=[(2.0, "tp {bot} {x}.5 96 {z}.5")], water=True),
    # Where the third task C run lost five minutes: a bot floating in the shaft it dug, the walls
    # five blocks higher than the water. A 1x1 shaft in stone with water three deep at its bottom;
    # the bot drops in, floats, and is sent to a place on the grass. It has a pickaxe and blocks to
    # place, as the bot of that run had: with blocks the plan was to pillar up out of the water.
    "shaft_goto":      dict(setup=["give {bot} stone_pickaxe", "give {bot} cobblestone 32",
                                   "fill {x-4} 80 {z-4} {x+4} 100 {z+4} stone", "fill {x} 93 {z} {x} 95 {z} water",
                                   "fill {x} 96 {z} {x} 100 {z} air"],
                            monsters=[], seconds=75, after=[(4.0, "kr goto {bot} {x+6} {y} {z}")], water=True),
    # The same bot told to break a block of the shaft's wall, the one over the water's edge: a job
    # that does not move the body must not let it sink.
    "shaft_mine":      dict(setup=["give {bot} stone_pickaxe", "fill {x-4} 80 {z-4} {x+4} 100 {z+4} stone",
                                   "fill {x} 93 {z} {x} 95 {z} water", "fill {x} 96 {z} {x} 100 {z} air"],
                            monsters=[], seconds=40, after=[(4.0, "kr mine {bot} {x+1} 96 {z}")], water=True),
    # How deep a gather goes: the fourth task C run asked for stone at the surface and had the bot
    # 65 blocks down. A mass of stone under the bot, 22 deep, and a gather of fewer blocks than
    # that: the height the bot ends at is the measure.
    "gather_stone":    dict(setup=["give {bot} stone_pickaxe", "fill {x-5} 79 {z-5} {x+5} 100 {z+5} stone"],
                            monsters=[], seconds=75, after=[(0.0, "kr gather {bot} stone 16")], job=True),
    # The same stone with a cave under it: a room six high whose roof is three blocks of stone, under
    # the bot. Nothing looks at what is under a block before it is broken (seen from a client: stone
    # dug straight down): how often the bot ends in the room, and hurt.
    "gather_cave":     dict(setup=["give {bot} stone_pickaxe", "fill {x-5} 79 {z-5} {x+5} 100 {z+5} stone",
                                   "fill {x-2} 92 {z-2} {x+2} 97 {z+2} air"],
                            monsters=[], seconds=150, after=[(0.0, "kr gather {bot} stone 24")], job=True),
    # Stone where it is in the generated world: under two blocks of dirt and the grass (seen from a
    # client: dug straight down to it). How the bot gets down to it and where that leaves it.
    "gather_deep":     dict(setup=["give {bot} stone_pickaxe", "fill {x-5} 90 {z-5} {x+5} 97 {z+5} stone"],
                            monsters=[], seconds=90, after=[(0.0, "kr gather {bot} stone 16")], job=True),
    # Ore as it lay in the generated world: a seam of three, one over the other, some blocks down
    # on one side, and a seam of two a little nearer on the other side (seen: two taken from the first, then
    # a walk of 14 blocks to the other seam for the third, 15 s more than three from one seam).
    "gather_seams":    dict(setup=["give {bot} stone_pickaxe", "fill {x-6} 88 {z-5} {x+6} 97 {z+5} stone",
                                   "fill {x+6} 91 {z} {x+6} 93 {z} iron_ore", "fill {x-4} 92 {z+1} {x-4} 93 {z+1} iron_ore"],
                            monsters=[], seconds=120, after=[(0.0, "kr gather {bot} iron_ore 3")], job=True),
    # Dirt by hand from the ground the bot stands on, as a player asked for from the menu: how long
    # twelve blocks take (breaking one takes 0.75 s).
    "gather_dirt":     dict(setup=[], monsters=[], seconds=60, after=[(0.0, "kr gather {bot} dirt 12")], job=True),
    # Blocks in two places as far from the start, as the logs of two trees are: the order must not
    # send the bot back and forth between them. Two columns of four logs, four blocks east and west.
    "gather_logs":     dict(setup=["fill {x+4} {y} {z} {x+4} {y+3} {z} oak_log", "fill {x-4} {y} {z} {x-4} {y+3} {z} oak_log"],
                            monsters=[], seconds=75, after=[(0.0, 'kr gather {bot} "*_log" 8')], job=True),
    # A tree taller than the bot reaches, with a branch, as an acacia has: a trunk of seven logs and
    # three more going off sideways near the top (seen from a client: the bot pillared up, then
    # placed blocks sideways and walked along them). How many blocks it places for ten logs.
    "gather_tall":     dict(setup=["give {bot} dirt 32", "fill {x+4} {y} {z} {x+4} {y+6} {z} oak_log", "setblock {x+5} {y+5} {z} oak_log",
                                   "fill {x+6} {y+6} {z} {x+7} {y+6} {z} oak_log"],
                            monsters=[], seconds=120, after=[(0.0, 'kr gather {bot} "*_log" 10')], job=True),
    # A tree at the edge of the radius, as the nearest one was in task A: four logs in a row away
    # from the bot, the first 31 blocks off and inside the default radius of 32, the others beyond
    # it. A bot that has walked to the first must find the rest.
    "gather_edge":     dict(setup=["setblock {x+22} {y} {z+22} oak_log", "setblock {x+23} {y} {z+23} oak_log",
                                   "setblock {x+24} {y} {z+24} oak_log", "setblock {x+25} {y} {z+25} oak_log"],
                            monsters=[], seconds=60, after=[(0.0, 'kr gather {bot} "*_log" 4')], job=True),
    # A tree over a pond, as the one the first gather of night run 17 went to: four logs in a column
    # over the middle of a pond 11 wide and 5 deep, out of reach from the bank. The bot has to swim
    # to them and break them from the water.
    "gather_pond":     dict(setup=["fill {x+3} 96 {z-5} {x+13} 100 {z+5} water", "fill {x+8} {y} {z} {x+8} {y+3} {z} oak_log"],
                            monsters=[], seconds=180, after=[(0.0, 'kr gather {bot} "*_log" 4')], water=True),
    # Swimming on purpose must not look like drowning: a moat six wide around the bot, its surface
    # one block under the grass, and a goto to the far side.
    "swim_across":     dict(setup=["fill {x-8} 96 {z-8} {x+8} 99 {z+8} water", "fill {x-8} 100 {z-8} {x+8} 100 {z+8} air",
                                   "fill {x-2} 96 {z-2} {x+2} 99 {z+2} dirt", "fill {x-2} 100 {z-2} {x+2} 100 {z+2} grass_block"],
                            monsters=[], seconds=40, after=[(0.0, "kr goto {bot} {x+14} {y} {z}")], water=True),
    # Terraforming (clear, fill): the line's job detail says what the box held when the job ended,
    # read from the world. A pit 4 x 4 and two deep dug into the arena beside the bot, by hand.
    "clear_pit":       dict(setup=[], monsters=[], seconds=120,
                            after=[(0.0, "kr clear {bot} {x+2} 99 {z-2} {x+5} 100 {z+1}")], job=True),
    # A block of stone 3 x 3 x 3 standing on the grass, with a pickaxe: the top comes off first.
    "clear_block":     dict(setup=["give {bot} stone_pickaxe", "fill {x+3} {y} {z-1} {x+5} {y+2} {z+1} stone"], monsters=[], seconds=120,
                            after=[(0.0, "kr clear {bot} {x+3} {y} {z-1} {x+5} {y+2} {z+1}")], job=True),
    # The same pit, already there, filled with dirt the bot holds (32 cells, 40 blocks).
    "fill_pit":        dict(setup=["give {bot} dirt 40", "fill {x+2} 99 {z-2} {x+5} 100 {z+1} air"], monsters=[], seconds=120,
                            after=[(0.0, "kr fill {bot} {x+2} 99 {z-2} {x+5} 100 {z+1} dirt")], job=True),
    # The bot in the pit it is to fill: it must not build itself in.
    "fill_pit_inside": dict(setup=["give {bot} dirt 40", "fill {x-2} 99 {z-2} {x+1} 100 {z+1} air"], monsters=[], seconds=120,
                            after=[(2.0, "kr fill {bot} {x-2} 99 {z-2} {x+1} 100 {z+1} dirt")], job=True),
    # A wall on the grass, five wide and three high, of cobblestone.
    "fill_wall":       dict(setup=["give {bot} cobblestone 20"], monsters=[], seconds=90,
                            after=[(0.0, "kr fill {bot} {x+3} {y} {z-2} {x+3} {y+2} {z+2} cobblestone")], job=True),
    # A floor over a gap: a trench three wide and five long, four deep, to be covered at ground
    # level only (one layer, nothing under it: each block hangs on the one before).
    "fill_floor":      dict(setup=["give {bot} cobblestone 20", "fill {x+3} 97 {z-2} {x+5} 100 {z+2} air"], monsters=[], seconds=90,
                            after=[(0.0, "kr fill {bot} {x+3} 100 {z-2} {x+5} 100 {z+2} cobblestone")], job=True),
    # Cells on the bot's own level right beside it, the bot off the middle of its cell (put 0.3
    # from the edge toward them): its body is in the nearest ones, and it has to step back.
    "fill_beside":     dict(setup=["give {bot} cobblestone 12"], monsters=[], seconds=60,
                            after=[(0.0, "tp {bot} {x}.8 {y} {z}.5"), (1.5, "kr fill {bot} {x+1} {y} {z-1} {x+2} {y} {z+1} cobblestone")], job=True),
    # An item from nothing (obtain). Everything it takes stands on the arena: two trunks of six
    # logs, a block of stone and four iron ore, each within 8 blocks of the bot, which has nothing.
    "obtain_stone_pickaxe": dict(setup=["fill {x+4} {y} {z-1} {x+4} {y+5} {z} oak_log", "fill {x-7} {y} {z-2} {x-5} {y+2} {z+2} stone"],
                                 monsters=[], seconds=150, after=[(0.0, "kr obtain {bot} stone_pickaxe")], job=True),
    "obtain_iron_pickaxe":  dict(setup=["fill {x+4} {y} {z-1} {x+4} {y+5} {z} oak_log", "fill {x-7} {y} {z-2} {x-5} {y+2} {z+2} stone",
                                        "fill {x-1} {y} {z+6} {x} {y} {z+7} iron_ore"],
                                 monsters=[], seconds=360, after=[(0.0, "kr obtain {bot} iron_pickaxe")], job=True),
    # Shears out of two ingots, a pumpkin from the ground, placed, carved and picked up again.
    "obtain_carved_pumpkin": dict(setup=["give {bot} iron_ingot 2", "setblock {x+5} {y} {z+1} pumpkin"],
                                  monsters=[], seconds=90, after=[(0.0, "kr obtain {bot} carved_pumpkin")], job=True),
    # The same with birch for the tree: nothing on the way may ask for oak by name.
    "obtain_birch":         dict(setup=["fill {x+4} {y} {z-1} {x+4} {y+5} {z} birch_log", "fill {x-7} {y} {z-2} {x-5} {y+2} {z+2} stone",
                                        "fill {x-1} {y} {z+6} {x} {y} {z+7} iron_ore"],
                                 monsters=[], seconds=360, after=[(0.0, "kr obtain {bot} iron_pickaxe")], job=True),
    # What the generated world has and the cases above do not (seen there: 13 steps, logs twice,
    # stone four times, 15 blocks placed). A crafting table beside the bot and the tree, the stone
    # and the ore 20 blocks and more away, out of the 16 a craft looks for a table in.
    "obtain_far_table":     dict(setup=["setblock {x+1} {y} {z+1} crafting_table", "fill {x+24} {y} {z-1} {x+24} {y+5} {z} oak_log",
                                        "fill {x+20} {y} {z+3} {x+22} {y+2} {z+5} stone", "fill {x+19} {y} {z-4} {x+20} {y} {z-3} iron_ore"],
                                 monsters=[], seconds=360, after=[(0.0, "kr obtain {bot} iron_pickaxe")], job=True),
    # Stone under two blocks of dirt and a furnace asked for: eight cobblestone, and the way back up
    # from the dig is not to be paid for with them (seen: a pillar of two out of the hole, the count
    # short by those, and a second and a third dig).
    "obtain_deep":          dict(setup=["give {bot} wooden_pickaxe", "give {bot} crafting_table", "fill {x-5} 90 {z-5} {x+5} 97 {z+5} stone"],
                                 monsters=[], seconds=150, after=[(0.0, "kr obtain {bot} furnace")], job=True),
    # Where an obtain ends: the furnace is in the wall at the bottom of a shaft five deep, out of
    # reach from the grass, and the bot has the ore and the coal (seen: an iron pickaxe made beside
    # the furnace in the ore's hole, three blocks down, and no way up on foot).
    "obtain_furnace_pit":   dict(setup=["give {bot} raw_iron 1", "give {bot} coal 1", "fill {x+3} 96 {z} {x+3} 100 {z} air",
                                        "setblock {x+4} 96 {z} furnace"],
                                 monsters=[], seconds=90, after=[(0.0, "kr obtain {bot} iron_ingot")], job=True),
    # Something lying where the job did not drop it: a sapling on top of a pillar five high, six
    # blocks from the dig (seen: saplings from a tree fetched from a pit, seven blocks pillared).
    "gather_stray":         dict(setup=["give {bot} stone_pickaxe", "fill {x-5} 79 {z-5} {x+5} 100 {z+5} stone",
                                        "fill {x+4} {y} {z+4} {x+4} {y+4} {z+4} dirt", "setblock {x+4} {y+5} {z+4} oak_sapling",
                                        "setblock {x+4} {y+5} {z+4} air destroy"],
                                 monsters=[], seconds=75, after=[(0.0, "kr gather {bot} stone 12")], job=True),
    # Stone in hand and no pickaxe: the one to make is a stone one, not a wooden one that wears out
    # after 59 blocks (seen in an agent run: three wooden ones toward 128 cobblestone).
    "obtain_stone_tool":    dict(setup=["give {bot} cobblestone 3", "fill {x+4} {y} {z-1} {x+4} {y+5} {z} oak_log", "fill {x-7} {y} {z-2} {x-5} {y+2} {z+2} stone"],
                                 monsters=[], seconds=150, after=[(0.0, "kr obtain {bot} cobblestone 20")], job=True),
    # The pickaxe in the pack and the hotbar full of dirt: the gather is to take it in hand.
    "gather_pack_tool":     dict(setup=[*[f"replaceitem entity {{bot}} slot.hotbar {i} dirt 64" for i in range(9)],
                                        "replaceitem entity {bot} slot.inventory 0 wooden_pickaxe", "fill {x-7} {y} {z-2} {x-5} {y+2} {z+2} stone"],
                                 monsters=[], seconds=60, after=[(0.0, "kr gather {bot} stone 3")], job=True),
    # The standing order `resume`: a skeleton sends a hurt bot into a hole and stops its obtain; the
    # day comes 20 s in, and 30 s after that the bot is to take the obtain up again and finish it.
    "resume_obtain":        dict(setup=["damage {bot} 8", "fill {x+4} {y} {z-1} {x+4} {y+5} {z} oak_log", "fill {x-7} {y} {z-2} {x-5} {y+2} {z+2} stone"],
                                 monsters=[("skeleton", 0, 7)], seconds=150,
                                 after=[(0.0, "kr resume {bot} on"), (0.2, "kr obtain {bot} stone_pickaxe"), (20.0, "time set 0")], job=True),
    # A station where there is no room for one: the bot in a hole one block wide, with three logs.
    # The table has to go into a gap broken into the wall. Then the same in the hole of a dig-in.
    "craft_in_hole":        dict(setup=["give {bot} oak_log 3", "fill {x} 99 {z} {x} 100 {z} air"],
                                 monsters=[], seconds=60, after=[(2.0, "kr obtain {bot} wooden_pickaxe")], job=True),
    "craft_dug_in":         dict(setup=["give {bot} oak_log 3"],
                                 monsters=[], seconds=90, after=[(0.0, "kr digin {bot}"), (20.0, "kr obtain {bot} wooden_pickaxe")], job=True),
    # A station beside a bot that stands off the middle of its cell in a corridor one block wide:
    # the cell its shoulder is in is no place for the furnace (seen: "nothing was placed").
    "smelt_offcentre":      dict(setup=["give {bot} furnace", "give {bot} raw_iron", "give {bot} oak_planks 2",
                                        "fill {x-1} {y} {z-1} {x+1} {y+1} {z+1} stone", "fill {x-1} {y} {z} {x+1} {y+1} {z} air"],
                                 monsters=[], seconds=40, after=[(0.0, "tp {bot} {x}.2 {y} {z}.5"), (1.5, "kr smelt {bot} raw_iron")], job=True),
    # And up a tree: the bot on a leaf with air beside it and leaves a level up, as after a gather.
    "craft_in_tree":        dict(setup=["give {bot} oak_log 3", 'setblock {x} 103 {z} oak_leaves ["persistent_bit"=true]',
                                        'setblock {x+1} 104 {z} oak_leaves ["persistent_bit"=true]'],
                                 monsters=[], seconds=40, after=[(0.0, "tp {bot} {x}.5 104 {z}.5"), (1.5, "kr obtain {bot} wooden_pickaxe")], job=True),
    # A pillar from off the middle of a cell, with a block over the next column at the height the
    # jump reaches: the bot's shoulder is under it (seen in a tunnel: "pillar jump did not rise").
    "pillar_offcentre":     dict(setup=["give {bot} cobblestone 8", "setblock {x+1} 103 {z} stone", "setblock {x+1} 104 {z} stone"],
                                 monsters=[], seconds=40, after=[(0.0, "tp {bot} {x}.78 101 {z}.5"), (1.5, "kr goto {bot} {x} 104 {z}")], job=True),
    # Farming. A field of three rows beside the bot: ripe wheat on farmland, bare farmland, and
    # grass (one with a tuft on it). A hoe and nine seeds: every cell is to end with wheat growing.
    "farm_field":      dict(setup=["give {bot} wooden_hoe", "give {bot} wheat_seeds 9",
                                   "fill {x+2} 100 {z-1} {x+3} 100 {z+1} farmland",
                                   'fill {x+2} {y} {z-1} {x+2} {y} {z+1} wheat ["growth"=7]',
                                   "setblock {x+4} {y} {z} short_grass"],
                            monsters=[], seconds=60, after=[(0.0, "kr farm {bot} {x+2} 100 {z-1} {x+4} 100 {z+1}")], job=True),
    # The same field and no hoe and no seeds but what the harvest gives: the ripe row is taken and
    # planted again, and the rest as far as the seeds go.
    "farm_harvest":    dict(setup=["fill {x+2} 100 {z-1} {x+3} 100 {z+1} farmland",
                                   'fill {x+2} {y} {z-1} {x+2} {y} {z+1} wheat ["growth"=7]'],
                            monsters=[], seconds=60, after=[(0.0, "kr farm {bot} {x+2} 100 {z-1} {x+4} 100 {z+1}")], job=True),
    # A shelter with somebody standing in one of its wall cells (seen from a client: the player stood
    # beside the bot, and the job went on clicking at that cell until another job replaced it). The
    # job is to end, saying which cell took no block.
    "shelter_alone":   dict(setup=["give {bot} dirt 20"], monsters=[], seconds=30, after=[(3.0, "kr shelter {bot}")], job=True),
    # At a ledge (seen from a client: the ground a block lower on one side, that side left open with
    # "4 gaps had nothing to place against"): the wall there needs ground put under it first.
    "shelter_ledge":   dict(setup=["give {bot} dirt 20", "fill {x+1} 100 {z-2} {x+3} 100 {z+2} air"], monsters=[], seconds=30,
                            after=[(3.0, "kr shelter {bot}")], job=True),
    # Fewer blocks than gaps (seen from a client: "out of blocks with 1 gaps left" with none at all):
    # it is to say how many it needs and has, and keep them.
    "shelter_short":   dict(setup=["give {bot} dirt 4"], monsters=[], seconds=15, after=[(3.0, "kr shelter {bot}")], job=True),
    "shelter_blocked": dict(setup=["give {bot} dirt 20", "kr spawn {bot}x {x+1}.5 {y} {z}.5"], monsters=[], seconds=40,
                            after=[(3.0, "kr shelter {bot}")], job=True),
    # What a craft says it is short of, from an empty inventory (seen from a client: "short of 2
    # bamboo, 1 charcoal" for a torch): the detail is to name what can be gathered.
    "craft_torch":     dict(setup=[], monsters=[], seconds=10, after=[(1.0, "kr craft {bot} torch")], job=True),
    # Helping a player (follow, give). The player is a second bot, {bot}x, 8 blocks off; the lines
    # say how far from it the bot was at the end.
    # Three of five loaves handed over: the detail says what left the bot and what the other got.
    "give_bread":      dict(setup=["give {bot} bread 5", "kr spawn {bot}x {x+8}.5 {y} {z}.5"], monsters=[], seconds=30,
                            after=[(3.0, "kr give {bot} {bot}x bread 3")], job=True),
    # The other walks 25 blocks away around a corner, then back past the bot: the follower is to be
    # within its distance (3) at the end, the job still running.
    "follow_walk":     dict(setup=["kr spawn {bot}x {x+8}.5 {y} {z}.5"], monsters=[], seconds=50,
                            after=[(3.0, "kr follow {bot} {bot}x"), (5.0, "kr goto {bot}x {x+20} {y} {z+15}"),
                                   (25.0, "kr goto {bot}x {x-12} {y} {z-10}")], job=True),
}
UNDER_Y, UNDER_R = 78, 6  # as wide as the widest thing a case puts under the grass, and one more

ap = argparse.ArgumentParser()
ap.add_argument("workdir")
ap.add_argument("decisions")
ap.add_argument("--dll")
ap.add_argument("--trials", type=int, default=10)
ap.add_argument("--lanes", type=int, default=5)
ap.add_argument("--only", default="")
ap.add_argument("--list", action="store_true")
args = ap.parse_args()

if args.list:
    print("\n".join(SCENARIOS))
    sys.exit(0)

cmd_path = os.path.join(args.workdir, "cmd.txt")

def send(*lines, wait=0.4):
    with open(cmd_path, "a", encoding="utf-8") as f:
        for line in lines:
            f.write(line + "\n")
    time.sleep(wait)

def lane(k):
    return LANE_X0 + LANE_STEP * k, ARENA_Y + 1, LANE_Z

def fill_in(command, bot, x, y, z):
    at = dict(x=x, y=y, z=z)
    command = re.sub(r"\{([xyz])([+-]\d+)?\}", lambda m: str(at[m.group(1)] + int(m.group(2) or 0)), command)
    return command.replace("{bot}", bot)

def read_log():
    out = []
    with open(args.decisions, encoding="utf-8", errors="replace") as f:
        for line in f:
            try:
                out.append(json.loads(line))
            except ValueError:
                pass  # a line still being written
    return out

def between(label_begin, label_end):
    lines = read_log()
    b = max((i for i, l in enumerate(lines) if l.get("kind") == "mark" and l.get("detail") == label_begin), default=None)
    e = max((i for i, l in enumerate(lines) if l.get("kind") == "mark" and l.get("detail") == label_end), default=None)
    if b is None or e is None or e < b:
        return None, None
    return lines[b + 1:e], lines[e]

def build_arena(k):
    x, y, z = lane(k)
    x1, x2, z1, z2 = x - ARENA_R, x + ARENA_R, z - ARENA_R, z + ARENA_R
    g = ARENA_Y
    return [
        f"fill {x - UNDER_R} {UNDER_Y} {z - UNDER_R} {x + UNDER_R} {g - 6} {z + UNDER_R} air",
        # Up to the top of the tallest thing a case builds (a pillar of six logs): a log left at
        # {g + 6} was gathered by the next case's bot (seen: "+1 birch_log" in gather_logs).
        f"fill {x1} {g + 1} {z1} {x2} {g + 7} {z2} air",  # 65 x 65 x 7: a fill takes 32768 blocks at most
        f"fill {x1} {g - 5} {z1} {x2} {g - 1} {z2} dirt",
        f"fill {x1} {g} {z1} {x2} {g} {z2} grass_block",
    ]

def build_hall(k):
    # A shell of netherrack with air inside: no lava in the walls can flow in.
    x, y, z = lane(k)
    g, r = ARENA_Y, NETHER_R
    return [IN_NETHER + f"fill {x - r - 4} {g - 2} {z - r - 4} {x + r + 4} {g + 10} {z + r + 4} netherrack",
            IN_NETHER + f"fill {x - r} {g} {z - r} {x + r} {g + 8} {z + r} netherrack hollow"]

def placed(command, nether):
    # The commands that place blocks or monsters, or pick them by position, run in the Nether there.
    return IN_NETHER + command if nether and command.split()[0] in ("fill", "setblock", "summon", "damage") else command

def run_batch(name, sc, batch, lanes):
    bots = [f"s{k}" for k in range(lanes)]
    send(*[f"kr remove {b}" for b in bots], *[f"kr remove {b}x" for b in bots], "kill @e[family=monster]", "kill @e[type=hoglin]", "kill @e[type=item]", "kill @e[type=xp_orb]", wait=1.0)
    nether = sc.get("nether", False)
    for k in range(lanes):
        send(*build_arena(k), wait=0.3)
        if nether:
            send(*build_hall(k), wait=0.5)
    send("time set 18000", "weather clear", wait=0.5)
    for k, b in enumerate(bots):
        x, y, z = lane(k)
        send(f"kr spawn {b} {x}.5 {y} {z}.5", wait=0.1)
    time.sleep(2.5)  # land and settle; the respawn point pins here
    if nether:
        for k, b in enumerate(bots):
            x, y, z = lane(k)
            send(IN_NETHER + f"tp {b} {x}.5 {y} {z}.5", wait=0.3)
        time.sleep(3.0)
        # What an earlier run left there, only now loaded (a run's hoglins were in the next one's fights).
        send("kill @e[family=monster]", "kill @e[type=hoglin]", "kill @e[type=item]", wait=0.5)
    for k, b in enumerate(bots):
        x, y, z = lane(k)
        send(*[placed(fill_in(c, b, x, y, z), nether) for c in sc["setup"]], wait=0.1)
    time.sleep(1.0)
    begin, end = f"sc:{name}:{batch}:begin", f"sc:{name}:{batch}:end"
    send(f"kr mark {begin}", wait=0.5)
    for k, b in enumerate(bots):
        x, y, z = lane(k)
        send(*[placed(f"summon {m} {x + dx} {y} {z + dz}", nether) for m, dx, dz in sc["monsters"]], wait=0.05)
    t0 = time.time()
    for delay, c in sorted(sc.get("after", []), key=lambda a: a[0]):
        time.sleep(max(0.0, t0 + delay - time.time()))
        for k, b in enumerate(bots):
            x, y, z = lane(k)
            send(placed(fill_in(c, b, x, y, z), nether), wait=0.02)
    time.sleep(max(0.0, t0 + sc["seconds"] - time.time()))
    send(f"kr mark {end}", wait=1.5)
    events, last = between(begin, end)
    if events is None:
        sys.exit(f"{name}: the marks did not reach the decision log (is the server running this build?)")
    t_begin = min((e["tick"] for e in events), default=0)
    out = []
    for b in bots:
        mine = [e for e in events if e.get("bot") == b]
        snap = last.get("bots", {}).get(b, {})
        digs = [e for e in mine if e["kind"] == "job_finished" and e["detail"].startswith("dig in")]
        ends = [e for e in mine if e["kind"] == "job_finished"]
        out.append(dict(
            deaths=sum(e["kind"] == "died" for e in mine),
            hurts=sum(e["kind"] == "hurt" for e in mine),
            hp=snap.get("hp"),
            enclosed=bool(snap.get("enclosed")),
            flees=sum(e["kind"] == "reflex" and "-> flee" in e["detail"] for e in mine),
            dig=(digs[0]["state"], round((digs[0]["tick"] - t_begin) / 20, 1)) if digs else None,
            surfaces=sum(e["kind"] == "reflex" and e.get("data", {}).get("to") == "surface" for e in mine),
            # How the bot's job ended: (state, seconds in, what it said), or None while it still runs.
            job=(ends[-1]["state"], round((ends[-1]["tick"] - t_begin) / 20, 1), ends[-1]["detail"]) if ends else None,
            died_working=any(e["detail"].endswith(": died") for e in ends),
            wet=bool(snap.get("in_water")),
            air=snap.get("air", 300),  # ticks of air left of 300 (builds before the surface reflex do not log it)
            y=(snap.get("pos") or [None, None, None])[1],
            # How far the bot is from its partner ({bot}x), in cases that have one.
            partner=dist(snap.get("pos"), last.get("bots", {}).get(b + "x", {}).get("pos")),
            # What the last job cost and where it left the bot, from the data of its result (builds
            # before these facts give None): blocks broken (and how many of them by its paths),
            # blocks its paths placed, how far above or below where it started it ended, and whether
            # it can walk back to that height without breaking or placing anything.
            work=work_of(ends[-1]) if ends else None,
            have=(snap.get("inventory") or {}).get(sc["count"], 0) if sc.get("count") else None,
        ))
    return out

def work_of(e):
    d = e.get("data") or {}
    if "blocks_broken" not in d:
        return None
    return dict(broke=int(d["blocks_broken"]), path=int(d["path_broke"]),
                placed=sum(int(v) for k, v in d.items() if k.startswith("placed:")),
                level=int(d["level"]), out=d.get("way_out", "unsettled"), walked=int(d.get("walked", 0)))

def span(v):
    return "-" if not v else str(min(v)) if min(v) == max(v) else f"{min(v)} to {max(v)}"

def dist(a, b):
    return None if not a or not b else round(sum((p - q) ** 2 for p, q in zip(a, b)) ** 0.5, 1)

def median(v):
    v = sorted(v)
    return v[len(v) // 2] if v else None

if args.dll:
    print("Karakuri.dll SHA-256", hashlib.sha256(open(args.dll, "rb").read()).hexdigest())
names = [n for n in args.only.split(",") if n] or list(SCENARIOS)
for n in names:
    if n not in SCENARIOS:
        sys.exit(f"unknown scenario {n}")

# Clear weather, held: in rain an enderman keeps teleporting away and hardly attacks, and whole
# server runs differed by it (20 of 20 unhurt in one, 7 of 10 alive in the next, same build).
send("gamerule dodaylightcycle false", "gamerule domobspawning false", "gamerule doweathercycle false", "weather clear",
     "difficulty normal", "time set 18000")
for k in range(args.lanes):
    x, y, z = lane(k)
    send(f"tickingarea add circle {x} {y} {z} 3 kr_lane{k} true", wait=0.3)
    if any(SCENARIOS[n].get("nether") for n in names):
        send(IN_NETHER + f"tickingarea add circle {x} {y} {z} 3 kr_nlane{k} true", wait=0.3)
time.sleep(8)  # chunks load

try:
    for name in names:
        sc, trials, batch = SCENARIOS[name], [], 0
        while len(trials) < args.trials:
            lanes = min(args.lanes, args.trials - len(trials))
            trials += run_batch(name, sc, batch, lanes)
            batch += 1
        alive = [t for t in trials if t["deaths"] == 0]
        print(f"{name}: survived {len(alive)}/{len(trials)}, enclosed at the end {sum(t['enclosed'] for t in alive)}, "
              f"unhurt {sum(t['hurts'] == 0 for t in trials)}, median end hp of survivors {median([t['hp'] for t in alive])}, "
              f"deaths in all {sum(t['deaths'] for t in trials)}")
        print("   " + " ".join(
            ("D" if t["deaths"] else "a") + str(t["hp"] if not t["deaths"] else "") + ("e" if t["enclosed"] else "")
            + (f"[dig {t['dig'][0]} {t['dig'][1]}s]" if t["dig"] else "") for t in trials))
        if sc.get("count"):
            print(f"   {sc['count']} at the end: " + " ".join(str(t["have"]) for t in trials)
                  + f" (in {sum(1 for t in trials if t['have'])} trials)")
        if sc.get("water") or sc.get("job"):
            states = {}
            for t in trials:
                key = t["job"][0] if t["job"] else "running"
                states[key] = states.get(key, 0) + 1
            print(f"   died with the job running {sum(t['died_working'] for t in trials)}, surface reflex in "
                  f"{sum(t['surfaces'] > 0 for t in trials)} trials ({sum(t['surfaces'] for t in trials)} times), "
                  f"job at the end: " + ", ".join(f"{k} {v}" for k, v in sorted(states.items()))
                  + f", in water at the end {sum(t['wet'] for t in alive)}"
                  + (f", least air at the end {min(t['air'] for t in alive)} of 300" if alive else ""))
            w = [t["work"] for t in trials if t["work"]]
            if w:
                outs = {}
                for x in w:
                    outs[x["out"]] = outs.get(x["out"], 0) + 1
                print(f"   work in {len(w)} trials: broke {span([x['broke'] for x in w])} blocks ({span([x['path'] for x in w])} by its paths), "
                      f"placed {span([x['placed'] for x in w])}, walked {span([x['walked'] for x in w])} blocks, "
                      f"ended {span([x['level'] for x in w])} blocks from the height it started at, "
                      "way back to that height on foot: " + ", ".join(f"{k} {v}" for k, v in sorted(outs.items())))
            for t in trials:
                print(f"     y {t['y']} hurts {t['hurts']} surface {t['surfaces']} "
                      + (f"partner at {t['partner']} " if t["partner"] is not None else "") + "job "
                      + (f"{t['job'][0]} after {t['job'][1]} s: {t['job'][2][:90]}" if t["job"] else "still running"))
        sys.stdout.flush()
finally:
    send(*[f"kr remove s{k}" for k in range(args.lanes)], *[f"kr remove s{k}x" for k in range(args.lanes)],
         "kill @e[family=monster]", wait=0.5)
    send(*[f"tickingarea remove kr_lane{k}" for k in range(args.lanes)])
    if any(SCENARIOS[n].get("nether") for n in names):
        send(*[IN_NETHER + f"tickingarea remove kr_nlane{k}" for k in range(args.lanes)])
