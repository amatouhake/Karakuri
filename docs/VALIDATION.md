# Validation

What the Karakuri mod was seen to do on a live server. "Builds and tests pass" is not listed
here; only behavior read from the server log is. Raw logs are not kept in the repository.

## Setup

- LeviLamina 26.60.7 / BDS 1.26.60.6 / Windows 11, survival, normal difficulty.
- Driven from the server console with [`tools/bds_driver.py`](../tools/bds_driver.py). No real
  client was connected until the first look on 2026-11-29 (below); unless a section says so, nobody
  watched.
- From 2026-11-29 on, counts come from the decision log (`mods/Karakuri/data/decisions.jsonl`),
  read by [`tools/scenario.py`](../tools/scenario.py) and [`tools/night_run.py`](../tools/night_run.py).

## 2026-12-08: shields, blazes and the Nether (toward task F), without an agent

Scenarios on the second lab unless said, 10 trials each, iron armor and an iron sword.

**A shield against a blaze**, reflexes off (`1c710c7d…`, 5 trials): a blaze 6 blocks in front for
20 s left bots at a median of 9 health (`blaze_bare`); sneaking behind a shield in the off hand,
facing it, 5 of 5 were unhurt (`blaze_shield`). Each fireball that hits sets the bot alight, and
the burn ran about 8 s, 1 health a second: about 7 a hit through iron.

**The block reflex** (`6b019f8`, `f58a9c3`). A blaze's Charged flag came on about 4 s before each
volley and went off at its first fireball (a probe build); a fireball flew about 1.4 blocks a tick.

| Case | Build | Alive | Unhurt | Median end health |
|---|---|---|---|---|
| `blaze_fight` (two blazes, no shield) | `53951677…` | 7 | 0 | 15 |
| `blaze_fight_shield` before the block reflex knew fireballs | `1c710c7d…` | 8 | 0 | 14 |
| `blaze_fight_shield`, blocking fireballs seen coming | `f95ce3e8…` | 9 | 0 | 15 |
| `blaze_fight_shield`, raised while a blaze charges, facing it | `53951677…` | 10 | 3 | 20 |
| `blaze_one_shield` (one blaze), the same | `53951677…` | 10 | 8 | 20 |
| `blaze_one_shield`, not with a monster at hand | `8abea7d1…` | 10 | 10 | 20 |
| `blaze_one_shield`, nor among three, nor standing in fire | `4c25cb96…` | 10 | 9 | 20 |
| `blaze_fight_shield`, the same | `4c25cb96…` | 10 | 2 | 18 |

Creepers on the first lab, before (`d2c39ce0…`) and after: every case (`creeper`, `creeper_shield`,
`creeper_pack_stone`, `creeper_pack_shield`, `creeper_corridor`, and the forced blast 2 blocks off
with the reflexes on, `creeper_blast_run` and `creeper_blast_block`) 10 of 10 alive before, and
the lone creepers unhurt. None of these reproduce the cave deaths of the D and E probes (even
`creeper_blast_run` got away unhurt 10 of 10). On `5a5c19a8…` (`6b019f8`) `creeper_pack_shield`
fell to 9 of 10, none dug in: block and flee took turns every few ticks as zombies stepped in and
out of reach. On `bd349c88…` (`f58a9c3`'s creeper rule) 10 of 10 again, all dug in; the other
cases as before, `creeper_shield` and `creeper_blast_block` 10 of 10 unhurt (blocked, not dug in).

**Hunting blazes** (`blaze_hunt`: two blazes 10 blocks off, a shield, a bow and 64 arrows,
`kr hunt blaze blaze_rod 2`, 120 s): 10 of 10 alive on both builds; a rod in 1 of 10 trials on
`4c25cb96…`, 4 of 10 on `464e6900…` (`d3afd55`: the hunt picks up what the fight reflex killed
with the sword). Most blazes were killed by the fight reflex, few by arrows.

**At a fortress** (`probe_f.py` from (208, 70, 496) in the Nether, a pocket cleared in the rock,
iron, diamond sword and pickaxe, bow, 64 arrows, a shield, `kr obtain blaze_rod 6`). The start is
beside a blaze spawner: two to six blazes within 14 blocks at once.

| Run | Build | Ended | What happened |
|---|---|---|---|
| ef3 | `a5f967b3…` | gave up in 25 s | no clear shot from the pocket at three blazes, twice |
| ef4 | `1c710c7d…` | dead at 0.8 min | walked nearer, killed two with the sword; fireballs and the fire on the netherrack (no water there) burned it from 18 to 0 |
| ef5 | `53951677…` | dead at 1.4 min | blocked a blaze that came to hit it in hand; rested from 4 to 16; then four wither skeletons, blocked instead of fled |
| ef6 | `8abea7d1…` | dead at 0.9 min | five or six blazes; blocked among them, hit from the side, burned |
| ef7, ef8 | `8abea7d1…` | dead at 2.4, 3.1 min | burns (11 and 12 hits of FireTick), standing in fire, magma cubes, a wither skeleton |

Four of the five deaths ended in FireTick after a fireball or a fire block. The first lab's
`locate structure fortress` (an oracle, the tests' only) from points of the lab world's Nether:
387 to 612 blocks to the nearest, 559 from (0, 0); the nearest bastion 457.

**Where the fortresses are** (`locate structure` from every point of a 250-block grid over ±1500 in
the lab world's Nether, an oracle map): 20 fortresses and 41 bastions, about one structure to each
480-block square and one in three of them a fortress. Nearest to (0, 0): (208, 496), (-176, -608),
(48, -720), (-288, 480).

**How far a fortress shows** (second lab, `25dbdb0d…`: a bot kept from harm by effects, reflexes off,
teleported to eight points 64, 96, 128, 160 and 192 blocks out from (208, 496) and (-288, 480), its
place read back before `find_blocks nether_brick*` with the 64-block look, after 6 s for the chunks;
where the point was open the bot fell, down to y 20 to 33, and looked from there). Seen from y 40 and
from y 70 (the counts in that order) from 15 and 15 of 16 points at 64 blocks, 14 and 13 at 96, 10
and 11 at 128, 6 and 5 at 160, 2 and 1 at 192. An earlier sweep along the four axes from (0, 70, 0) did not read the bot's
place back; its one hit, a brick 60 blocks off at (-60, 26, -577), puts the bot at y 26, so it does not
stand for a walk at one height and is left out.

**Rock by height** (first lab, the same bot, at 33 columns: (0, 0) and 96 to 384 blocks out along
eight headings; at each 10 blocks of height the lava and the air within `find_blocks`' radius 8, a
ball of about 2145 cells; where it was open the bot fell, 0 to 14 of 33 at a height): at y 15 a median
of 0 air cells and 1 lava (lava in 26 of 33 columns, mostly single cells), at y 25 and 35 the lava sea
(medians 57 and 71 lava), from y 45 to 105 caverns (medians of 78 to 250 air), at y 115 under the
roof rock again (0 air, 1 lava). (`find_blocks` stops its rings once it has its 50 nearest, so counts over 50 are
lower bounds; the zeros and the small counts are whole.) From y 15 at the same points round the two fortresses, bricks
(their pillars down to y 22 to 31) showed from 14 of 16 points at 64 blocks, 13 at 96, 8 at 128, 5
at 160, and from both fortresses' own points. Eight more fortresses of the map ((-176, -608), (48, -720),
(1040, 288), (880, 960), (224, 1056), (-656, -592), (-720, -1216), (-1360, -608)), from y 15 at each
one's point and 64 blocks out along the four axes: seen from all eight points and from 36 of the 40
looks, their nearest bricks at y 23 to 30.

**How high the halls are** (first lab, `71192e43…`, the same bot at each of the ten fortresses' points,
looking from y 40, 56, 72 and 88; the heights of the 50 nearest bricks of each look): the highest brick
at y 53 to 77 (53, 59, 61, 61, 69, 71, 73, 73, 75, 77), the median at y 52 to 65; the lowest at y 24 to
28 where the look from y 40 reached the pillars' feet in the lava sea. From y 60, 16 up and down
reaches 44 to 76: every fortress's top bricks but one brick's height.

The same crossing from y 45 (second lab, `a0ef0581…`, the start pocket walled with netherrack, toward
(208, 496), (-288, 480), (48, -720) and (-176, -608)): en25 came within 203 blocks and died in the lava
sea at 5.5 min; en26 stood 20 min with 45 of 47 legs failed for no progress; en27 died in the lava
sea at 1.8 min; en28 stopped on three no-path failures in a row at 2.6 min. Their paths broke about 5
blocks each.

Down from y 45 to y 15 (first lab, `a0ef0581…`, `kr goto <bot> x 15 z` from a walled pocket at y 45 in
ten columns: (0, 0), 96 out along the four axes and two diagonals, 192 out along three): done in 9,
digging 29 to 38 blocks of netherrack (two placed 7 and 18 cobblestone), no hurt from lava, no death;
at (-96, -96) no path within 20 000 nodes.

**Across the Nether at y 15** (second lab, `a0ef0581…`, the same crossing with every 48-block leg
sent to y 15, from a walled pocket at y 15 under (0, 0), iron, a shield, a diamond pickaxe, 64
cobblestone): all four reached the column of their fortress's `locate` point, en31 within 13 blocks
of (208, 496) in 8.5 min, en32 within 1 of (-288, 480) in 9.3, en33 of (48, -720) in 12.3 (2 legs
failed), en34 of (-176, -608) in 10.3. No death; one hurt by fire or lava (en31, then burning from 18 to
10 after a piglin and an arrow), magma cubes took en33 to 8, arrows the rest. About 2.45 km in 40 min,
1.0 blocks a second with the probe's pauses between legs. The paths broke 1072 to 1476 blocks a
crossing, about two for every block crossed; at one use a block, a diamond pickaxe (1561 uses)
would last about one such crossing (computed, not seen: the pickaxe's wear was not read).

**From y 15 to the blazes** (`kr obtain <bot> blaze_rod 6` from a walled pocket at y 15 about 100
blocks short of (208, 496), (-176, -608), (-288, 480) and (48, -720), sent again after a stop; iron,
diamond sword and pickaxe, bow, 64 arrows, shield, 3 cauldrons, 3 water buckets). On `71192e43…`
(each tool's uses left in `bot_status`): no rods. eo1 and eo3 prospected, saw bricks and walked to
them, ending at a pillar's foot at (161, 22, 425) and (-364, 26, 412); eo2 and eo4 had bricks in sight
from the start and hunted where they stood. Every hunt then failed with no blaze within 48 blocks,
sent again for the rest of the 20 min; three of the four died while it did. eo3's pickaxe went from
1561 uses to 1219 over its prospect, its walk (about 82 blocks across) and 20 min of hunts. On `0eaef7b9…` (not kept: with no blaze within 48
blocks, to a spawner in sight, else up to the highest brick in sight, six times at most): eo5 to eo8
all died in 0.6 to 3.2 min. eo5 hunted from the pillar's foot and eo6 after one climb to y 32: each
went up beside the pillar on blocks it placed (to y 47 and 55), a flee from 4 monsters began up
there, and each fell into the lava sea beside the pillar and burned to death sinking (y 31 down to
24). eo8 was struck by a fireball on its second climb, with no threat counted, and went the same
way. eo7 met a blaze 15 blocks off, walked nearer and was killed there by wither skeletons and
fireballs. The pillars stand in the lava sea.

Up through the rock first (`71192e43…`, from a walled pocket at y 15, 64 or 96 blocks short of four
fortresses on the side toward (0, 0), `kr goto <bot> x 60 z` in the same column, then the obtain; the
bar set before: up alive with hall bricks in sight). Up in 2 of 8: eo13 (96 short of (208, 496)) with
50 hall bricks in sight, the nearest 23 blocks off, then died on its first hunt; eo23 (96 short of
(-288, 480)) with none in sight, then died walking to the fortress. Three died on the way up, in the
lava sea at y 25 to 32 (eo12, eo22, eo24); three found no path within 20 000 nodes and stood at y 23
to 25 (eo11, eo14, eo21; eo21 died later). What was over those three
was not read; at ea1, stopped the same way at (173, 21, 411) (`f687987a…`), lava lay from y 23 on. Rock to come
up in there is: within 40 blocks of seven such places at y 15, four of them fortresses' own points, 66 to 571
columns went up to y 33 past no lava or water (the same to y 48, but for a few), the nearest 1 to 22 blocks off
(`93557a8d…`). The three deaths on the way up (of the gotos) began on
the bot's own pillar at y 47 to 55: a fireball or a flee, then the lava sea; in eo22 a douse for a fireball's
fire began and the bot was 7 blocks lower a second later, with no line on the cauldron between. Not
kept (`cad5069b…`): no cauldron begun in the Nether where a step beside the bot drops more than 3
blocks or into lava. On a ledge of two blocks four high over lava with a blaze 8 off
(`nether_ledge_blaze`, not kept either) the build before survived 10 of 10 (8 unhurt) and that one 10
of 10 (5 unhurt): the case did not make a bot fall, so what threw eo22 off is not known.

Up inside a column of rock (`kr comeup <bot> x 60 z` from a walled pocket at y 15 by eight fortresses, then the
obtain for 4 min): on `b85254fa…` up alive in 7 of 8, 6 of them with hall
bricks in sight (the goto above: 2 of 8). eu1 and eu4 were stopped by a dig-in at y 50 and 54, beside the bricks;
eu8 left its column on a ledge at y 49, was struck by a wither skeleton and died in the lava sea; eu2 was shot by
skeletons in a cave beside its column. After it, with one life: eu1 3 rods, eu5 and eu7 1 each, eu3 0 (no bricks in
sight of where it came up), alive; eu2, eu4 and eu6 dead. Columns with rock at their sides preferred (`aeb7dd21…`):
three up of three started, ev2 only to y 39, shot from 20 to 8 from a cave.
Straight up it, the open sides walled as it goes: no more than that in the first two builds (`b0c1aca9…`, ew1: a
fight put it out of the column at y 52 and it went down to y 15 for the next; `2041964b…`, ex1: up into the middle
of a hall, seven to nine monsters, dead in four seconds). With a climb taken up again after a fight and a wait in
the rock under two monsters or more (`6b7fccc5…`): ey1 up at y 60 with 20 health, then 3 rods and alive; ey2 up at
57 with 20, then off a bridge in a fight and dead. `26a95c84…`, six places: five up at 60 with 15 to 20 health within the
6 min, and ez1, which waited under seven monsters at three columns, after them. Nobody died on the way. After it: ez4 5
rods, ez3 3, ez1 1, alive; ez2 (blazes) and ez5 dead without one; ez6, stopped after 2 min, had no blaze within 48. ez5
and eu6 died at the same place and the same way: the hunt, with no clear shot, climbed through the rock among four to
nine monsters, blazes first, and the flee, with 20 health, went off an edge into the lava sea 35 blocks below.
A step of 8 blocks up takes 7 s (15 s while a bot off the middle of its cell waited a second before each jump).
`nether_up_cave` (a cave with skeletons across the column, third lab, 6 trials) does not show the walls: unhurt 6 of
6 on `aeb7dd21…` and on `26a95c84…`.

A walk in place of a sprint where the body carried on 3 cells past the end of a straight run would meet a drop of more
than 3 or lava was not kept (`46ffe02e…` against `c1bc71ec…`, `nether_ledge_run`: five wither skeletons after the bot
along a walkway over lava with a step and two corners, first lab, 20 trials each): alive 8 before, 4 after. Every fall
into the lava in both came within 1.5 s of a blow, so this case shows bots knocked off, not ones running off.

Pillaring at a sprint (the place eu6 and ez5 died at, (891, 956), five fights each way with the position logged every
tick): on `c1bc71ec…` three of five, with 20 health and no blow since the climb, jumped to pillar 0.05 to 0.14 off the
middle of the last block of a ledge while the flee had them sprinting; the jump threw them forward at 0.13 to 0.15 a tick,
and they came down a block past it and fell 35 blocks into the lava sea. A fourth was knocked off by a blaze. With the
sprint off and the bot still before a pillar jump (`74f79d46…`) none of five fell so, but all five died: three went over
into the sea two or three seconds after a blow, two in the fight. First lab, 10 trials, before and after, alive:
`nether_ledge_pillar` (a flee with nowhere to run but up, on three blocks over lava) 0 and 10, all ten unhurt;
`nether_wither` 8, 9; `wither_low2` 10, 10; `nether_magma_pack` 10, 10; `nether_ledge_run` 2, 4; `pillar_offcentre` 10, 10.

The whole way from the portal's place to rods, with up to four lives (`26a95c84…`, second lab; the fortress at
(208, 496) is given; a dead bot is put back at (5, 46, -2) with a spare kit by command): fw1 walked its tunnel at y 15
to under the fortress in 10 min, and in 4.5 to 7.5 min in each life after by the tunnel it had dug, and came up at y 60
every time (four of four), but held no rod in 75 min. It died among four to six blazes, between a wither
skeleton and a hoglin, and under a zombified piglin's blows where its path kept failing to place a block; in
the fourth life the hunt ended seven times with no blaze within 48 blocks. fw2 held 5 of the 6 rods in its third life
and died burning at 58 min (dug in with the fire on it, no water at hand), four lives gone at 68 min: before that
burning under skeletons' arrows and among magma cubes, and in the last life, with 20 health and no blow, off the way
from its column at (300, 60, 495) into the lava sea seven seconds into the walk for what it had dropped.

The whole way again on `632241fa…` (the fortress's place given): fw10 had its rods (7) in 24.7 min with one death. fw8
used its four lives in 69.5 min, held 3 at most and none at the end. fw12 died once, without a rod, at 17.3 min, and
was stopped in its second life. Of the six deaths five came burning: in fw12's, and for two seconds in fw10's (which a
wither skeleton ended), flee and douse took turns, about twenty times in six seconds in fw12, as monsters stepped in and out of the
6 blocks in which a flee is not left for a cauldron, and the bot burned from 11 to 5 without getting into one; fw8's
burned in a hole it had just dug, behind its shield with fire at its feet, beside its cauldron ("still burning
beside the cauldron") and from fireballs, after arrows or a wither skeleton's blows had taken part of its health.

With a flee kept from the cauldron until the nearest is 12 blocks off, once one within 6 has (`634a258e…` before, `248ef998…`
after; third lab, 10 trials each): flee, douse and flee again within a second 2 and 0 times; alive in `nether_wither` 7 and 7,
`nether_magma_pack` 10, 10, `nether_blaze_close` 10, 10, `nether_blaze_hole` 8, 10, `nether_corridor` 10, 9.

The fortress looked for by the bot itself (`find_fortress` in the obtain, nothing given from `locate`; second lab, a
walled pocket at (0, 46, 300), chosen so that the spiral's second leg passes the fortress at (208, 496)): fq1
(`248ef998…`) went nowhere, as the pocket lies over the lava sea and no path straight down was found in 20000 nodes. fq2
(`3216bc6e…`, down in a column of rock) was going down at (27, 284) after 1.7 min, saw bricks at (306, 22, 466) from
(255, 15, 439) after 7.0, and was up at (307, 60, 467) after 8.6, with no death. There the hunts ended at once with no
blaze within 48 blocks, again and again, until it was stopped. fq3 (`f961b98f…`, from the same place, its hunts walking on through the fortress) came to it in each of its first three
lives; the walks on found blazes, and it died there at 9.6 and 23.0 min to wither skeletons, arrows and a hoglin,
two rods on it the second time, and at about 30.4 min to an arrow. That last time it had hopped in one cell for 43 s
with a blaze 3 blocks off: a flee with nowhere to run but up was begun anew every half second, and no block of its pillar
was placed. It was stopped in its fourth life. fq4 (`92d056f1…`, the same start) died at 14.3, 25.6 and 34.3 min with
one rod at most and was stopped in its fourth life. From where portals come out, (5, -2), the same spiral
passes its first known fortress after about 3400 blocks.

That search run (`4cf20265…`, four diamond pickaxes, second lab; a new life was put back at its start): gq1 and gq5,
both from (5, 46, -2), saw the same fortress, at (320, 24, 496), on the spiral's leg 7, after 59 and 47 min, each
in its second life. gq1's first life ended at 33 min beside a delta at (494, 15, -258), by a ghast's fireballs; gq5's a few
blocks from there, in a crowd of more than ten magma cubes. gq1's hour was over 2 s after it saw the bricks. gq4, from (400, 46, 0), had worn out
all four pickaxes after some 48 min and 6244 broken blocks (about two a block walked) with no fortress in sight. gq3, from
(-300, 46, -300), over the lava sea, never got down to the search: four columns of rock tried, no path to any.
gq5 came to the fortress in each of its last three lives and died there at some 53, 70 and 80 min, with no rod held at any time:
to skeletons' arrows while burning, off the fortress into the lava with two blazes by it, and of the Wither after two wither skeletons'
blows, each time with no water bucket left (its spare kit has one, and one cauldron, and no golden helmet).

With stone pickaxes made on the way (`bf5978e0…`, third lab; netherrack dug with the tool that lasts least of those no more than a tick
slower than the fastest; one diamond pickaxe, sticks, a crafting table and cobblestone in the pack): gq7, from (400, 46, 0), made four
at a time three times in its first 13 min and still had its diamond one when it died at some 15 min, in a pack of
magma cubes. The table, taken up after each making, was left behind the third time: the pack was full. Its second life's kit had two diamond
pickaxes and neither sticks nor table, and the second wore out after 23 min; stopped, no fortress seen.
Other digging is as it was (first lab, 10 trials each, `468ad317…` and `bf5978e0…`): `obtain_iron_pickaxe`, `obtain_deep`, `shaft_goto` and
`portal_tunnel` all done on both (the iron pickaxe in 78 to 91 s before, 80 to 96 after), `nether_dig_fences` 10 and 10 alive.
With room made in the pack (`a26805d0…`), from (5, 46, -2) with one diamond pickaxe: gq8 made 36 stone ones and saw the fortress at
(320, 24, 496) after 65 min in its first life (it died up there 4 min later), gq9 died after 34 min. na1 (the same code, `14aa3c69…`)
from (400, 46, 0) died after 16 min where gq7 had. Both deaths, like gq5's and gq7's, were in packs of magma cubes.

Those searches lost their health in the open: over gq1, gq4, gq5 and gq7 to gq9 they were hurt 29 times in 211 min of ways that mostly
dug (0.14 a minute) and 90 times in 45 min of ways that mostly walked (2.0). A way that keeps to the rock: each step that digs nothing costs
40 ticks more (`d83e5e8c…`), then 100 (`339360a9…`). Fourteen minutes from (261, 15, -258), through the delta by (491, 7, -248) where
gq1, gq5 and gq9 ended: hurt 16 times and dead, and 5 times, on `14aa3c69…`; never in two runs on `d83e5e8c…`. Six blocks north of
that line: never in two runs on `d83e5e8c…` and two on `339360a9…`. But na2 (`d83e5e8c…`, from (400, 46, 0)) came out in that delta
from the west at 12 health and died there after 26 min. A leg of 48 blocks takes about 36 s, its whole way found at once.

On `339360a9…`, the whole way with the place not given: nb1 from (5, 46, -2) saw the bricks at (320, 24, 496) after 42 min and nb2
after about 43, neither hurt on the way. No rod was kept. nb1 died there three times, 34 s to 5 min into the hunt (a rod in hand once): struck
by a wither skeleton at (306, 68, 489), where it stood shooting a block over the deck, down 18 blocks; struck by one at (307, 64, 463), 33
blocks down into the lava sea; and off the edge while dousing, 16 blocks. It was stopped in its fourth life. nb2 died three times: the
attack walked it off its own pillar, 18 blocks over the lava sea, which it looks for 8 blocks down; its arrows shot off, to the
blazes' fireballs round its cauldron on the bridge; and to three blazes and a wither skeleton at (296, 66, 497). nb3, from (400, 46, 0), saw the bricks after 49 min and **had its six rods after 55.5 min in its
first life**, the first time with the place not given: 46 s of coming up and 4 min 34 s of hunt, every rod picked up at x 221 to 260, where the
blazes it was after took it along the bridges.

By place (all the probes at this fortress of the five days before, on many builds): at x 150 to 250, round the spawner at (196, 70, 494) where
the runs with the place given are sent, 303 rods and 58 deaths in 424 min, 3 of the deaths by a fall; at x 300 to 350, where the search
comes to it, 1 rod and 6 deaths in 18 min, 4 by a fall. That is one place, seen six times.

Running sooner from a wither skeleton in reach: at 12 health rather than 8. Two of its blows took bots at the spawner from 15 to 4 and
from 17 to 7, about a second each, and one of them died before its dig-in was done (nb4, nb6 above). Lab 2, 20 trials each, `7a7216c4…`
→ `8aebb01b…`: wither_two survived 19 → 20 (deaths 2 → 0, median end health 9 → 14), wither_low2 19 → 20 (8 → 11), nether_wither 15 → 17
(rods in 11 → 7 trials). The same build had 16 of 20 in nether_wither an hour before, so that row is within its noise.

A fortress's bridge over the lava sea (nether_bridge_magma: three wide, the sea 17 below, three magma cubes on it), lab 2, 20 trials on
`87ef3358…`: 13 and 12 of 20 lived in two runs. The bots that died went off the bridge's side: after a magma cube that jumped off it, or
knocked off it on a flee along its edge. Not kept, against it: the attack looking 24 blocks down for lava rather than 8 (`abdcc93c…`, 13 of
20: no bot walked off after a target, "lava on the way" each time, but the flees went off the side as before), and a flee's path costing
more beside a drop of five or onto lava (`cb3ebdf9…` against `87ef3358…`: the bridge 12 → 8, nether_ledge_run 11 → 9, nether_magma_pack
20 → 20, zombies3_unarmed 19 → 19).

Not kept: a flee under fireballs not broken off for a cauldron (`1ef2d56f…` against `7a7216c4…`, 20 each): nether_blaze_close 20 → 20,
nether_pillars 20 → 17 (rods in 5 → 9 trials), nether_wither 16 → 16.

The search goes on to a spawner now. From (366, 15, 500), on `2afbb107…`: ns4 went from brick to brick under the fortress and ended at the
spawner at (238, 70, 428), 219 s after its start. (Two builds before ended by the first bricks: one did not look for bricks over y 64, where the
bridges are, and the next forgot those it had seen from farther back.)

Whole ways on that build's commit (`7a7216c4…`), from (5, 46, -2), the place not given, four lives each: nb5, nb6 and nb7 saw the spawner at
(196, 70, 494) after about 47 min and **had their six rods after 58.2 min (one death, burning by a blaze at 4 health, two rods lost),
80.8 min (one death, its three rods stashed and fetched) and 51.2 min (no death)**; nb4 saw it as soon, died there four times and ended without rods after 88 min (two wither skeleton blows from 15 to 4; twice
among blazes, going to and from its cauldron; burning after a ghast's fireball at y 83, among skeletons). Three of four, one in its first life. From (400, 46, 0), nb8 went east as far as x 912 on its spiral, saw the same spawner after 51 min and had six rods (eight) after 85.4 min with one death, burning with its water and cauldrons used up: **four of five on this build, one in its first life, all four at that one fortress**. Other starts find other fortresses, whose
spawners stand lower, in halls: from (300, 46, 900), on `8aebb01b…` (fleeing wither skeletons sooner), nb10 saw a spawner at (257, 56, 1086) after
12 min, stashed four rods and died four times in 52 min, every time in its halls among wither skeletons and blazes (13 at once in a flee,
against 10 at most at (196, 70, 494) in nb5 to nb8), once off a ledge into the lava sea with its water and cauldrons used up. Two runs in one world from one place are not two draws: their way there
was the same block for block.

From a start that found the spawner at (-375, 56, 491) after 17.8 min, nb9 (`8aebb01b…`) died there four times in 94 min with four rods at most.
Coming up 10 blocks below a spawner lower than y 70 rather than at y 60 (`e64f1121…`, not kept): nb11 had six rods after 50.5 min at
(257, 56, 1086) with three deaths; nb12 at (-375, 56, 491) died twice and spent its last 97 of 150 min in a loop of fleeing out of a hole it had
dug and digging in again (215 times: four monsters about at full health each time it stepped out). Both first lives died in the spawner's room
all the same: the hunt, with no clear shot from below, walked up into it, met 6 to 23 monsters, ran, and walked back in once calm.

Short runs under those two spawners (`tools/scenario.py`'s probe from y 15 below each, the world reset each time, 40 min, four lives; a run
succeeds with six rods), on `8aebb01b…` against `87ef3358…` (its tree, not walking into three monsters or more nor back for 3 minutes within
10 blocks of where a reflex took over among them):

| spawner | `8aebb01b…` | `87ef3358…` |
|---|---|---|
| (257, 56, 1086) | 0 of 5 (deaths 3, 4, 4, 3, 4) | 3 of 7 (8.5 min no death, 36.7 min two, 21.7 min one; four failures with 4, 3, 4, 4 deaths) |
| (-375, 56, 491) | 1 of 4 (29.1 min, three deaths; failures with 4, 4 and 0 deaths, the last in the hole loop) | 3 of 6 (19.8 min no death, 13.2 and 37.3 min two; failures with 4, 4, 4 deaths) |
| (196, 70, 494), from y 15 | 1 of 1 (21.0 min, one death) | 1 of 1 (16.6 min, no death) |

**1 of 9 against 6 of 13 under the low spawners**, the successes in a first life 0 against 2. Few runs: by Fisher's exact test the
difference is short of the usual 5 % (two-sided p about 0.16).

The fixes made in review of the five pull requests (fight reach of 16 for an armed bot, no rest where the world does not heal,
the creeper rule under a shield, a fireball arc only from blazes and ghasts, a lava escape not held back for a cauldron trip,
among others) on reflex and fire scenarios (second lab, `87ef3358…` before, `f5b25b9a…` after, with all of them but the last
three, which touch the obtain job and the death spots; an in-between build `f630971b…` with the first half):

| scenarios | `87ef3358…` | `f630971b…` | `f5b25b9a…` |
|---|---|---|---|
| `creeper_shield`, `creeper_blast_shield`, `creeper_pack_shield`, `skeletons_four`, `blaze_pack_shield`, `nether_blaze_close` (10 each) | 60 of 60 alive | 60 of 60 | 60 of 60 |
| `skeleton_far_iron` (10) | 10 alive, 1 unhurt | 10, 3 unhurt | 10, 3 unhurt |
| `blaze_fight_shield` (10) | 9 alive | 10 | 10 |
| `fire_douse`, `digin_cauldron`, `nether_burn_near`, `nether_burn_hall`, `nether_fire_hole`, `nether_lava_pool`, `nether_lava_shore`, `nether_lava_tunnel` (6 each) | 48 of 48 | | 48 of 48 |
| `nether_burn_blazes` (6) | 6 alive | | 5 |

`nether_burn_blazes` lived 24 and 26 of 30 on earlier builds (above): one death in six is as often as it was. No scenario has a bot
knocked into lava with a monster in reach, nor a bastion's spawner, nor a death spot partly out of reach: those fixes are not seen yet.

A full pack kept the rods out. Bots that came the whole way to the fortress had dug some 1000 netherrack: in fw1, fw2,
fw14, fw15 and fw16 the pack's 36 slots were taken in 50 to 93 of 100 logged hurts and reflexes. fw15 and fw16 (`0fcc28c3…`, as
fw10 but with eight water buckets and three cauldrons a life, which filled it sooner) died at 26.1 and 14.2 min without a
rod, fw15 after twelve kills or more of one monster or another, and were stopped in their second lives. Over each 10 min
out of a hole with a blaze or a wither skeleton within 32 blocks, the runs begun at the fortress with an empty pack (rl, rm
above) picked up 13 rods and died 1.5 and 2.3 times, the whole ways 4 rods (second lab) and none (third) and died 1.6 and
1.8 times. A hunt with fewer than four slots free now throws all its rubble but two stacks away, and leaves it lying
(`1dfa32a9…` before, `5fd60f8b…` after, second lab, 10 trials): in `nether_blaze_full` (four blazes, the pack full of netherrack) 5
rods in 3 trials before, 17 in all ten after, all alive on both.

Whole ways on that build (`5fd60f8b…`; from the portal's place to the fortress, whose place was given, and six rods
there; a life starts with three cauldrons and four water buckets, a spare one with three and three, four lives at most; second
and third lab): fw22 seven rods at 16.0 min with no death, fw24 six at 36.0 min with one (at 2 rods, burning beside a
cauldron with a blaze 4 blocks off). fw21 spent its four lives
(at about 20, 32, 47 and 57 min, three rods at most): burning with no cauldron left, under four blazes on the way to
what it had dropped, struck by a wither skeleton as it dug in, and run from four skeletons into their arrows from 16
health. fw23 spent its four too (the last at 55.6 min, five rods at most), two of them on the way to what it had dropped.
fw25 ran to and fro on one spot from about 17 min on, unhurt at 20 health, and was stopped after 20 minutes of it: two of
five got their rods.

That flee held its dig-in back for four blazes within 5 blocks that did not see it, and chose its way anew every half
second. Only blazes in sight hold a dig-in back now, and for five seconds at most (`69476c72…` before, `e736731d…` after,
third lab, 10 trials): in `nether_blaze_shut` (four blazes shut in a room 3 blocks off) 12 dig-ins held back before and nine
dug in at the end, none and ten after, nobody hurt on either; none of the ten stood as long as fw25 did.

The same on `e736731d…` (that flee, the cauldrons, the skeletons and the rests of the next passages in it): fx2 six rods at
24.9 min with no death, fx4 six at
38.3 min with two deaths, at 15 min (three blows of wither skeletons in two seconds) and 27 (arrows, then one blow and the
wither). Its rests in a hole went on past their meals, to 16 health.
fx1 was stopped at 75 min in its fourth life, five rods at most: struck dead by one blaze in the hole it was digging (13.5
min), shot dead in a hole with a nether brick fence in two of its sides, which counted as walls (45 min, at five rods), and
on the way to what it had dropped, behind its shield half a minute with a blaze two blocks off (55 min).
fx5 spent its four lives by 51 min, two rods at most: burning on its way to a cauldron with a magma cube at it, among
skeletons and a wither skeleton (twice, once on the way to what it had dropped), and burning. The batch was cut there, at two
of four, for the next change.

What is put away outlives a death. Counted over all lives, fw23 picked up nine rods and fx1 five or six, and both lost them
by dying; `kr stash` (`stash_items`) puts an item into a chest set into the wall of the hole the bot is closed in (`64bef2bf…`,
third lab, 10 trials each): `nether_stash` (in a closed shaft) and `nether_stash_open` (on netherrack, dug in first) all twenty
with the three rods in the chest, in 1.2 to 2.5 s.

Whole ways with it (`8f9d1b7a…`, the code of `1337ae9`, otherwise that of `e736731d…`; a probe that puts rods away whenever the
bot has dug in, does not go back for what a death dropped, and has eight chests in the kit and the spare kit; not to be counted with the runs before). fs4 had six rods in
the pack, alive, at 52 min in its third life (two put away, one of them fetched by then), and eleven at 58; the probe missed the sixth
and was stopped by hand. fs1 put five away at 15 min, in its first life, and died four times by 51 min without a sixth: wither
skeletons twice (once with an arrow last, once a zombified piglin), burning among blazes with a wither skeleton at hand, and, in the tunnel on
the way back, three piglins and a skeleton.
fs2 (six at 19.4 min) and fs3 (eight at 19.2 min, none put away) did it without a death, fs5 in its second life (seven at 26.3 min). fs2
put three away in two chests and fetched them, fs5 two in one.
fs8 did it in 20.5 min without a death. fs6 put four away in its third life and died four times by 49 min, two rods short: burning among
blazes twice at (205, 67, 495), under magma cubes and a wither skeleton in the hall at (239, 67, 519), and withered after two
blows of one it did not see come and a fall.
fs9 had seven at 46 min in its fourth life, after three deaths among the blazes at the spawner (196, 70, 494), in two of them
with a flee and a douse taking turns. Six of eight so.
Three of the eight did it in their first life, which is what counts where nobody hands out a spare kit. The chests gave little of it: of
the six, only fs4 had a rod among its first six that a death had passed over, and both that failed left theirs in the chests. What
else is new against the two of four on `e736731d…` is that no life was spent going back for what a death dropped.
fs7 is not counted: piglins killed it in the tunnel on the way at 9 min, and after that the probe, which should take it
to the fortress, took it to where it had died, and up 115 blocks short (it fell 20 blocks down a cliff there, its second death, and was cut).

Whole ways on the next build (`4cf20265…`, the code of `a8da9f7`) with the same probe and a golden helmet in both kits: three things
changed at once (a wither skeleton shot as it comes, a blaze come to hand struck, the helmet), and none is told apart. ga1 had eight
at 14.3 min without a death; ga4 six at 43.9 min in its third life; ga2 seven at 52.7 min in its fourth; ga3 six at 52.1 min in its third.
ga5 had all six at 20.8 min in its first life, one of them in a chest, and died with the other five on the way to that one, in a hall of
skeletons; it died three times more by 58 min without getting back to them.
ga6 had six at 41.9 min in its second life. Five of six so, one in the first life.
Here the chests did it: of the five, ga2, ga3 and ga4 held fewer than six without what a death had passed over in one.

A cauldron no jump gets into. In the logs of the whole ways 75 of some 590 douses that went for a cauldron ended "still burning
beside" it after 5 s; in fw24 three did, one on the way to its death. From a block under the cauldron's foot, or with a
block in between, the bot jumped at its side until the fire had burned out; it now goes by a planned way to the cell over it
(`4f3f5ca0…` before, `553d0b6c…` after, first lab, 3 bots set alight 8 times each): `nether_burn_lip` (the cauldron on the lip of
a hole) 24 of 24 still burning before, 0 of 24 after, 7 ticks of fire damage a burn before and 3 after; `nether_burn_corner`
(behind a corner) 24 and 0, 7 and 4. All alive on both.

Skeletons alone are fought by an armed bot in armor up to six of them, where it ran from four (`553d0b6c…` before, `b0244f26…`
after, first lab, 10 trials; fw21's last life is the case it is for). `skeletons_four` (four round a bot at 16 health on nether
brick): all alive on both; before, ten dug in and no skeleton killed, after, 38 of 40 killed and one dug in, at a median of 17
health and with 54 arrows taken to 8. `skeletons_three`, which neither runs from, the same on both.

A target out of the sword's reach and no nearer for a second and a half is shot, three arrows at a time (`92d056f1…` before,
`0fcc28c3…` after; first lab). In fq4 a bot stood under a skeleton 4.5 blocks off for 15 s and took four arrows. In
`skeletons_pen` (two skeletons in a pen of fences), 10 trials: all alive on both, at a median of 9 health and ten
dug in before, 16 and one after. In `nether_blaze_unseen` 8 of 10 alive before, 9 after. In
`nether_blaze_hunt` 29 of 30 alive before and 28 after, with two rods in 21 and 14, so blazes are no longer shot so.

A wither skeleton after the bot, in sight and within 14 blocks, is shot as it comes and struck at once when it is there, where
the bot first fought back once struck (`8f9d1b7a…` before, `26a1ef49…` after). `wither_far1` (one from 13 blocks off), 10 trials:
hurt in all ten before, at 17 health, unhurt in all ten after. `wither_far` (two): all alive on both, at a median of 9 and 14.
`wither_two` (from 7 blocks) the same on both. Alive in 20 trials: `nether_wither` 15 and 16, at a median of 14 and 19, with a rod in
6 and 10 (and in 10 trials before that 9 and 9, with a rod in 7 and 3); `nether_blaze_hunt` 19 and 20, with a rod in 16 and 19. Alive in 10: `nether_pillars` 10, 10; `wither_low2` 9, 9;
`nether_magma_pack` 10, 10.

A blaze come to hand while the hunt's bow is drawn gets the sword (`26a1ef49…` before, `80bb9953…` after; 10 trials). fs9's second
death is the case it is for: twelve seconds with the bow up and three blazes beside it, no arrow loosed. `nether_blaze_opens` (the wall
between the bot and two blazes opened once the bow is drawn): all alive on both, unhurt in 0 and 4, hurt 18 times and 10.
Also in that pair `nether_blaze_close` 10 and 10 alive, `nether_pillars` 10 and 8; the build after held a longer flee before a
douse as well, not kept (below).
On the build with the sword alone (`4cf20265…`, the one the whole ways below were next run on) against `26a1ef49…`, 20 trials:
`nether_blaze_opens` 20 and 20 alive, hurt 28 times before and 24 after, with a rod in 10 and 17; `nether_pillars` 18 and 17 alive;
`nether_blaze_hunt` 19 and 18 alive, with a rod in 19 and 18.

Milk drunk against the Wither at 12 health or below, with nothing near or coming (20 trials, a milk bucket in the pack on every
build; `4cf20265…` twice without it, `468ad317…` with it). `withered_milk` (the Wither for 20 s and no monsters): 10 and 10 health at
the end without, 18 with. `wither_low2_milk`: 18 and 19 alive without, 18 with; `nether_wither_milk`: 16 and 17 without, 18 with, a rod
in 10 and 10, and 9. So it costs nothing in a fight; what it saves there (a bot dug in at 3 to 5 health with the Wither on) is too
little to count. Drunk with a wither skeleton 4 blocks off or more (`917a5b58…`), `wither_low2_milk` had none of 20 alive. The first
quarter of a second after a dig-in the engine refuses the drink, six times of ten.

Tried and not kept, at a fortress or against what lives there. Wither skeletons and hoglins struck first once within 5
blocks (`fd8e2737…`; the whole way as fw10, fw14: dead at 26.6 and 49.1 min without a rod, stopped in its third life): with
no hoglins of an earlier run in the arena, `wither_two` 10 of 10 alive at a median of 8 health (9 without, 18 of 20),
`wither_low2` 18 of 20 (20 of 20 without). Three blocks of reach in place of 2.8, a shield raised between blows, and a
flee from 12 health with a blaze or a ghast about: no difference in 10 trials each of three or four cases. A hunt
that shoots the blazes in sight before nearer ones behind walls (`4000e4ea…`): in `nether_blaze_unseen` no trial of 10 with
two rods, against 3 (`fd8e2737…`). A hunt that gives a blaze out of sight up after 5 ticks, not 60 (`faa4a92b…`, against `0fcc28c3…`; alive,
10 trials): `skeletons_pen` 10, 10; `nether_blaze_unseen` 9, 9; `nether_blaze_hunt` 9, 8 (two rods in 6, 2, and in 7 on
`92d056f1…`). Fighting from an open shaft three deep, reflexes off (`0fcc28c3…`, `pit_*`, 5 trials): alive in 15 of 15 when told to
attack every 2 s, against 9 of 15, but with some ten kills among 45 monsters, and no arrow or fireball hit even without
attacks, so it says nothing of those; not built. From a niche beside the foot of such a shaft, by a probe that strikes
what comes in reach (`8c3c4103…`, three mixes of blazes and skeletons, 5 trials of 2 min each): unhurt in 15 of 15, and
no rod: three blows at a wither skeleton in all, nothing else came down. A place to heal, not to hunt from; not built.
A flee that runs out of sight of those that shoot before it digs in (`d1489017…` before, `4f3f5ca0…` after, 10 trials; it
ran so 34 times): `nether_pillars`, `nether_wither`, `nether_blaze_hunt` 9, 9, 9 alive before and 9, 8, 9 after, at a median of
18, 17, 20 health and 15, 16, 14, with 6, 7, 16 rods and 12, 6, 14.
Three ways of hitting back that the deaths of fx1 and fx5 asked for, and whose cases showed nothing for it. At what strikes the
bot in the hole it is digging (`e736731d…` before, `0cdcf8a8…` after): it came up twice in 30 trials of `nether_blaze_close`,
`nether_pillars` and `nether_wither` (10, 9, 9 alive before; 10, 8, 10 after). At a blaze in reach from behind the shield
(`3cabaffa…`, `58c45dad…`; it came up in 11 blocks): `blaze_one_shield`, `nether_blaze_close`, `nether_pillars`,
`nether_blaze_hunt` 10, 10, 8, 10 alive before and 10, 10, 9, 10 after, 19 rods and 19. On the way to a cauldron
(`58c45dad…`, `8a32b675…`; 13 blows): `nether_burn_cube` (a magma cube at a bot six blocks from its cauldron) 20 of 20 alive on
both, at a median of 20 health.
Blows at what is within three blocks of the eyes, as a player's reach, in place of 2.8 from the feet (`e736731d…` before, `e6b88e94…`
after, 20 trials): `wither_two` 19 and 20 alive, at a median of 9 health on both, `nether_wither` 16 and 15. More kills (19 and
40 in all), no fewer blows taken (99 and 110), fewer rods (15 and 10).
A fence in the side of a hole not counted as a wall, dug out and a block put there (`8f9d1b7a…` before, `478f3c39…` after; second
death of fx1; 10 trials, alive, unhurt): `nether_hole_fence` (two angry blazes behind it) 9, 6 and 10, 0;
`nether_hole_fence_low` (at 7 health) 9, 6 and 10, 1; `nether_blaze_close` 10, 9 both; `nether_pillars` 9, 1 both;
`nether_dig_fences` (a layer of fences under the floor it digs in) 7, 0 and 3, 0. The digging out never came up. Blazes
behind stairs (`nether_hole_stairs`) did not hurt the bot on either build.
A flee that a blaze at hand keeps from a cauldron for a second and a half after it is off (`26a1ef49…` before, `80bb9953…` after;
fs9's first death, 13 turns of flee and douse): in `nether_burn_blazes` (alight at 9 health, three blazes at hand, a cauldron three blocks
off) the two took turns 76 times before and 54 after in 30 trials, 24 and 26 alive.

A flee straight up that is not begun anew in the air, nor within two seconds (`9f496341…` before, `92d056f1…` after;
second lab): the 43 s of hopping were not seen in a scenario on either build. `nether_slot_blaze` (a blaze at hand behind
bars, up the only way), 5 trials: alive in all; before, each got out with a pillar and ran in the open at 1 health, after,
each was walled in. `nether_ledge_pillar` 10 of 10 alive on both, `nether_blaze_hole` 10 of 10 on both.

Placing a block right after another use (`3b44fe76…`; the engine refuses a use within 10 ticks of the last, and the
refused ones were counted as tries): `nether_up_caves` (a climb through two caves, its sides walled as it goes),
first lab, 10 trials: up in all ten before and after, with "placing failed" 40 times and "pillar jump did not rise"
20 times before (`4f4ebbb8…`), none after, in 32 s against 35. Of two runs of the whole way on
it, fw4 had its 6 rods in 19.9 min from the portal's place, in one life (the first to get them; fw2 had no such
"placing failed" either, so the change is not shown to be why). fw5 stood in its first life from 12 to 27 min, when
it was stopped, in the fight reflex: on a cauldron in a slot one block wide, at (218.5, 69, 497.2), by a blaze in
the next room at (218.5, 68.2, 499.0), the lip of the room's ceiling between their eyes. From its eyes to the blaze's
feet was 3.0 and it strikes from 2.8; it did not walk nearer, and the blaze did not hurt it. With the fight let go after 15 s without a blow from
anything, and the attack given up after 10 s without a step or a hit (`88c67904…`; `3b44fe76…` before), the same
shape with a husk (`husk_under_lip`, first lab): the goto still waiting at 60 s in 10 of 10 before, done in 10 of 10
after. 10 trials each, alive before and after: `nether_ledge_pillar` 10, 10; `nether_ledge_run` 2, 5;
`nether_magma_pack` 10, 10; `nether_wither` 8, 9; `wither_low2` 10, 9; `pillar_offcentre` 10, 10; `zombies4_iron` 10, 10;
in the third lab `hunt_ledge_pig` and `hunt_enderman_iron` 10, 10 (jobs done 10, 10 and 9, 9), `nether_enderman_shore`
8, 10, `nether_enderman_moat` and `nether_enderman_ledge` 10, 10, `nether_blaze_hunt` 9, 9 (2 rods or more in 6, 4).
The `3b44fe76…` column is also the first count on the build that lands before it plans (4, 9, 10, 10 and 10 on
`74f79d46…` for the ledge run, `nether_wither`, `wither_low2`, `nether_magma_pack` and the ledge pillar).

A hole dug beside another one, open to that side. fw6 (`3b44fe76…`, the whole way above) died in its first life at
12 min on the way: at (205, 28, 473), with skeletons about, it dug in eight times in 32 s, each time beside its own
last hole, took the hole for open and left it again, and was shot down between. With the open sides walled after the
cap (`632241fa…`; `88c67904…` before), second lab: `digin_beside_hole` closed in at the end 0 and 10 of 10;
`digin_zombie_3`, `_6`, `_9` and `digin_cauldron` all alive both ways, `nether_blaze_hole` alive 8 and 10 of 10,
`pack_unarmed` 25 and 24 of 30. fw6 was then stopped in its second life, as the build was known to be at fault.

Resting in a dug-in hole until health is full, eating on the way, was not kept (`cbf80992…` against `aeb7dd21…`, third
lab, 10 trials each): `nether_wither` survived 8 before and 7 after, with rods in 6 trials before and 1 after,
`wither_low2` 10 and 9.

At hall height (`71192e43…`, a walled pocket at the height of the fortress's upper bricks, 40 blocks
from six fortresses no probe had dug at, toward (0, 0), then the obtain for 15 min): no rods (eo34 had
one when it died). Alive at 5 min: 2 of 6, and those two (eo31, eo33) stood in their pockets the whole
time, the hunt failing with no blaze within 48 blocks after 0 search legs. Four died in 1.0 to 2.5 min:
eo32 burned in the lava sea at y 23 after falling, no ground beside it; eo34 among a hoglin, skeletons'
arrows and fireballs, after a dig-in; eo35 burning, a fall, then fire; eo36 to wither skeletons, dying
in the hole it dug in.

Spawners (the same lab and build, a bot set at each fortress's point at y 48 and 72, `find_blocks
mob_spawner` at radius 64): one or two at 9 of the 10, at y 56 to 76, 12 to 63 blocks from the point;
none at (-288, 480). Four of the looks meant for y 48 were made from about y 30, where the bot
landed. From eo31's pocket the nearest was 78 blocks off, past the hunt's 48.

From cover (`71192e43…`, a cobblestone box round the bot set by commands, floored and roofed, a window
at head height toward a spawner 8 blocks off, then the obtain for 10 min; the bar set before: alive at
10 min, rods in the pack). eo43 and eo44 on the second lab suffocated in 4 s from the moment they were set in
the box, though the server reported the box filled and its window placed; why is not known (the
trials do not count). eo41 (spawner (196, 70, 494)) and eo42 ((891, 70, 956)) both
found no clear shot through the window at the nearest blaze 6 to 8 blocks off and walked nearer,
breaking out of the box: eo41 died to wither skeletons at 0.8 min, eo42 picked up 4 rods, dug in twice
and died to a hoglin at 6.3 min. The hunt does not stay in cover.

The box alone, no job (first lab, `71192e43…`, reflexes on, 10 min, the same two spawners): alive at
10 min 4 of 4. With the window, eo51 (196, 70, 494) met no monster at all (no reflex in 10 min); eo52
(891, 70, 956) raised its shield 32 times at one or two monsters, was hurt once (lowest 17) and from
8 min stood a block out toward the window. Sealed (eo53, eo54): unhurt. Only eo52 says anything about
the window.

Diamond armor and a milk bucket in place of iron, in the open (second lab, the same build, a 3x3x3 room
cleared round the bot 8 blocks from four spawners, then the obtain for 10 min): eo55 (196, 70, 494) got
all 6 rods in 7.2 min, alive, after one dig-in; eo57 2 rods, alive at 10 min; eo58 1 rod, dead at 8.3
min burning at y 42 after falling; eo56's cleared room had no floor and it fell to the lava sea at once
(the trial does not count). Alive at 10 min 2 of 3.

Not kept (`e6f510e8…`): a hunt with no clear shot from cover (a roof, walls round the feet, one or two
openings at head height) waited 2 s and looked again, for up to 2 min, before walking out. From the
box 8 blocks from a spawner (obtain, 10 min): eo63 (196, 70, 494) waited, found no clear shot through
the window at blazes 6 to 14 blocks off again and again, got no rod and was alive at 10 min; eo64
(891, 70, 956) killed one blaze with 3 arrows (the rod not picked up), waited out its 2 min and was
killed by a fireball 6 blocks out of the box at 3.3 min. eo61 and eo62 on the second lab suffocated
in 4 s again, at the same two places as eo43 and eo44. `blaze_pack_pillbox`: 10 of 10 survived and 1
job done on `71192e43…`, 9 of 10 and 2 on `e6f510e8…`. A window one block wide gives the bow almost no
shot.

Diamond against iron, paired (`71192e43…`, the open start as above with a floor put under the room
where there was none, six spawners, each with diamond armor and a milk bucket and again with iron, the
obtain for 10 min; eo71 to eo76 first lab, eo81 to eo86 second):

| Spawner near | Diamond | Iron |
|---|---|---|
| (196, 70, 494) | 7 rods, alive | 4 rods, alive |
| (1079, 62, 267) | dead at 9.1 min (burning) | 6 rods in 5.7 min, alive |
| (257, 56, 1086) | dead at 0.9 min (burning) | dead at 0.5 min (a blaze) |
| (-709, 70, -1190) | dead at 1.8 min (burning) | 3 rods, alive |
| (-180, 57, -597) | 5 rods, alive | dead at 1.1 min (a piglin) |
| (-623, 68, -588) | dead at 1.9 min (a blaze) | dead at 1.8 min (the Wither) |

Alive at 10 min: diamond 2 of 6, iron 3 of 6; all 6 rods within the 10 min: 1 of 6 each (three of the
living held 3 to 5 when the time ran out). 7 deaths in about 61 minutes alive, 1.1 per 10 minutes, as
in the table above; 6 of the 7 within 2 min of being set by the spawner. The armor made no difference
that six pairs show. (These starts are set beside a spawner by teleport, not those of the table.)

**Search patterns on that map** (scored offline: blocks walked until a point within 96 or 128 blocks
of a fortress, from 289 starts over ±1000 in each of eight rotations and reflections, given up at 4000
blocks): with 128, a square spiral of 256-block legs found one in 86% of runs and half of all runs by
1352 blocks (1832 and 77% with 96); straight lines found one in 44 to 60%; spirals of 96 to 320-block
legs and stars of 300 to 700-block arms did worse.

**A water cauldron in the Nether**: a bot used its water bucket on a cauldron there (the bucket
came back empty), and a bot set alight by a fire block stopped burning as it stepped into the
cauldron; one stepping into an empty cauldron burned on.

**Across the Nether** (`probe_n.py`, first lab, `464e6900…`): a bot in iron with a shield, from
(0, 70, 0) toward the fortress at (208, ?, 496) in 48-block gotos at its own height (the way an
oracle gives; no search). Five legs went 240 blocks in 4.7 min, nearly all of it tunnelled through
netherrack (54 to 126 blocks broken a leg, about 0.9 blocks a second); one leg found no path in
20 000 nodes. Then magma cubes, five at once, took it from 17 to 5, and a fire block it fled into
burned it to death 301 blocks short.

The same crossing toward (-176, ?, -608) (first lab, from (0, 70, 0) at y 70, iron, a shield, 64
cobblestone): on `25dbdb0d…` en11 to en13 died after 3.5, 3.1 and 4.3 min, 55 to 190 blocks out, all
three in the lava sea at y 31: a ghast's fireball blew en11 off a ledge at y 49 and en12 off a bridge
at y 70, and en13 fell from a bridge at y 70; each burned to death in about 5 s (en11 from 10 health, the others from 16 and 20),
the fire reflex finding no ground within 2 blocks. Legs had bridged up to 41 blocks in the open over
the sea, 31 cobblestone in one leg. With a bridge over a drop of 4 or more costing as much as four
netherrack blocks dug (`60b1ee91…`, not kept): en14 bridged on over the sea until it had no block to
place, stood 13 min where no path was found, and was blown off into the lava; en15 stepped from the
end of its first leg into lava a block lower beside it and burned from 20 to dead in 5 s while its
two paths out ended at the cell's edge and waited to land; en16 died to magma cubes and fire at
y 78 after 1.4 min. Six deaths in about 700 blocks.

**Out of lava** (scenarios, second lab, 10 trials each, iron armor, in the Nether): a bot dropped into
lava a block under the ground beside it (`nether_lava_hole`), or into the middle of a 3x3 pool one
deep (`nether_lava_pool`). On `25dbdb0d…` 0 and 0 of 10 alive. On `dbf27429…` (the fire reflex
climbs out of lava straight toward the nearest cell with ground, jumping every tick, instead of on a
planned path, and holds off the other reflexes while it does): 10 and 10 alive, the first with a
median of 3 health left, the second 17. `fire_shaft` 10 on both. In the hole the bot had gone for
its cauldron first (set off on the tick it fell in, before its body was in the lava) and was at 4
health when that gave up; on `a0ef0581…` (lava touching the body drops the cauldron, and out first):
10 and 10 alive with a median of 20 and 17 health left (every trial had the bot climb out of lava); `nether_fire_pit` and
`nether_fire_hole` 10 and 10 (median 19 and 18), as on the build before (`4ae9dca0…`, the same counts).

**At a fortress with a cauldron** (`probe_f.py` as above with a cauldron and a water bucket as well,
`89404a9a…`; ef9 and ef11 from (208, 70, 496), ef10 and ef12 from 50 blocks short): no rods in any.
Each hunt ended in seconds: a blaze nearly overhead was "out of the bow's range" three times in a
fifth of a second (the aim stopped at 60 degrees), and block and flee took turns each tick as the
blazes in sight counted 4, 2, 4; a flee dug the bot in, the hunt sent again walked out of the hole to
get a shot, and the next flee dug it in a block lower (ef12 from y 52 to 44). ef11 set the cauldron
down and filled it mid-fight, but the log does not show the douse finishing: block cut in. ef12
died at 7.4 min standing in a fire block at the bottom of a shaft it had dug, no cell beside it to
step to, its cauldron used and left behind.

The same probe on `fb9023b8…` (the shield faced, fire hit out, the flee digging in; ef13 and ef15 on
the second lab, ef14 and ef16 on the first) got no rods either: all four died, at 0.9, 5.3, 6.4 and
4.6 min. Burning did most of it: FireTick 16, 17, 32 and 14 hits, Fire (standing in it) 9, 3, 2 and
0, against 1 to 6 blaze fireballs each. The rest came from what the scenarios do not have:
skeleton arrows (11 hits on ef16, 3 on ef14), ghast fireballs (4 on ef15) and magma cubes (ef16).
Each bot put its one cauldron down and filled it at the first burn (ef13 within a second of the
first hit) and had no water left for the next; ef15 also dug in once and was sent again. ef14 took
Fire damage for about 50 ticks in a douse that hit no fire block.

On `280557f7…` (the cauldron packed up with a spare bucket, an empty one filled again, the nearest
fire hit when stepping out) with two water buckets more in the kit, ef17 (second lab) and ef18
(first lab) did not die: each shot one blaze and got 1 rod (ef17 in 28 s; ef18 after a dig-in and a
second send, at 2.4 min), and then the hunt failed twice with "no blaze within 48 blocks", which
ended the obtain: no blaze had come from the spawner yet.
ef19 (second lab) and ef20 (first lab), with the hunt waiting at a spawner within 24 blocks for up
to 2 minutes when no blaze is in sight (`4bb05f34…`), never got to that wait: blazes were in sight
all along. Both dug in once (at y 64, six blocks down), and the obtain sent again shot from inside
the shut hole: "no clear shot" 25 times at blazes 1 to 3 blocks over it, each "walking nearer" ended
at once (it was within the 5 blocks it walks to), and ef20's hunt gave up after 75 s with no rod
("three blaze in a row got away"). ef19 got out, burned at 9 with its three buckets empty, walked 3
blocks back to its cauldron under a skeleton's arrows, and was shot dead fleeing at 5. So ef17 to ef20
are one sample of the same fighting: 2 rods and 1 death in 4.
On `76f01bbd…` (a blocked shot walking nearer than the blaze is) ef21 and ef22 both died at 1.1
min with 1 rod each. ef21 set its cauldron down at its second fire with four blazes on it and could
not get in; the douse failed after 5 s ("still burning beside the cauldron"), was taken up again at
once, and the blazes struck it from 17 to dead at the rim. ef22 packed its cauldron up after each of
three fires in 10 s, among blazes 2 to 5 blocks off, spent its three water buckets and was struck to
death burning at the fourth.
On `5ddd0af4…` (the cauldron packed up only with no monster within 16 blocks, a failed douse not
taken up again for 5 s) ef23 (second lab) got all 6 rods in 8.9 min and did not die: it fled 8 times
(4 to 7 monsters near in five of them), dug in 7 times and was sent again each time, and fell as
low as 3 (FireTick 16 hits, blaze strikes 5, the Wither 4). ef24 (first lab) died at 1.6 min with 1
rod: a flee from three magma cubes and a blaze, a dig-in, and sent again; then skeleton arrows took
it from 19 to 16 and a wither skeleton from 16 to 7 in 2 s while the fight reflex killed a skeleton;
the flee ran (no dig-in), was knocked off its path, and the wither skeleton struck it dead. Its
cauldron and three water buckets were never used. A wither skeleton only strikes, but `profileOf`
counts it among those that shoot ("skeleton" as a substring), so a flee does not race it for room.

**Wither skeletons in the hall** (`nether_wither`: three blazes 10 blocks off, two wither skeletons
and a skeleton 8 behind, the Nether kit, the hunt sent every 30 s; 10 trials on each lab):

| Build | Alive (first lab, second) | Deaths in the Nether | Trials with rods |
|---|---|---|---|
| `5ddd0af4…` | 6, 2 | 4, 8 | 5, 1 |
| `ec1e4030…` (a wither skeleton strikes: not among the shooters) | 6, 4 | 4, 6 | 4, 4 |
| `a2f02c71…` (tried, not kept: the fight reflex turning to one in reach from one out of it) | 5, 5 | 5, 5 | 2, 2 |
| `c1e3a6d9…` (a dig-in steering back over its hole when off it; first lab only) | 2 | 8 | 2 |

Deaths are counted from the server logs; some bots also died again after respawning in the
overworld, at the lanes' spawn points, to a skeleton and a blaze there. Read from those logs, 30 of
the 32 Nether deaths over the three builds had wither skeleton blows (5 to 7 through iron, often 15,
10, 5, 0 a second apart) or the Wither among their last hurts; one bot fell, one burned among
fireballs and arrows. The three builds are about one sample (28 of 60 alive): 20 trials a build
cannot tell them apart. The dig-in steering back over its hole is judged on that step: "did not drop
into the hole" ended 15 of about 250 dig-ins in the six runs before it, none of 29 with it (one was
knocked more than 3 blocks away and given up); 2 of 10 alive is within this case's spread or worse,
and none of its 8 deaths followed a dig-in that failed. Three ways seen on `ec1e4030…`: the hunt sent again walked out of the hole to a blaze and the
wither skeletons waiting over it struck at once (from 17 to 5 in two blows while the fight reflex
went after a blaze out of reach); one got into the opened hole, the dig-in could not close the top
with it there and the pillar did not rise; and a flee across the floor at 2 with the Wither on
(health does not come back under it) was caught up with.

**At a fortress, eight probes** on `ec1e4030…` (the kit as for ef23; ef25 to ef28 on the second lab,
ef29 to ef32 on the first; the obtain sent again after each dig-in, up to 8 times, 15 minutes):

| Run | Ended | Rods | What happened |
|---|---|---|---|
| ef25 | dead at 1.6 min | 0 | the douse failed beside its cauldron ("still burning"); fled, dug in at 2 and burned to death in the hole |
| ef26 | 8 sends used, 10.8 min | 3 | dug in after every send |
| ef27 | all 6 at 7.1 min | 6 | 4 dig-ins |
| ef28 | gave up at 2.4 min | 0 | the hunt found no blaze within 48 blocks twice and no spawner within the 24 blocks it looks for one to wait at (no spawner line in its log) |
| ef29 | dead at 5.3 min | 0 | arrows from 11 to 8, a fireball; fled burning, the dig-in "did not drop into the hole", burned to death about 13 blocks from where it had set its cauldron down, with two water buckets and no cauldron carried (no douse can start there) |
| ef30 | dead at 3.6 min | 0 | fled with the Wither on, the dig-in "did not drop into the hole", shot dead by skeletons |
| ef31 | 8 sends used, 5.5 min | 0 | dug in after every send, each a little lower |
| ef32 | all 6 at 3.1 min | 6 | 1 dig-in |

With ef23 and ef24 on the build before: all 6 rods in 3 of 10, a death in 4, and the rest stopped by
the probe's limits. Fire killed two of the four, arrows and the Wither one, a wither skeleton one.

**Three cauldrons** (the probe as above, a cauldron for each of the three water buckets; ef33 to ef36
on `ec1e4030…`, second lab; ef37 to ef40 on `c1e3a6d9…`, first lab): all 6 rods in ef33 (8 at the
end) and ef39; the other six died. Two to hoglins (ef35, ef40): an animal to the game, not counted
among the threats, so the reflexes logged none while one struck, and one bot sat eating. ef36 burned
from 16 to 5 with two cauldrons and two water buckets carried: the douse looked for an empty cell
beside the bot for the cauldron, every one was on fire, and it ended "out of the fire; it burns out"
again each tick. ef34 was shot fleeing with the Wither on, ef37 withered while a dig-in took 55
ticks, ef38 was struck by blazes with 14 monsters near.

On `4392a4c9…` (a cell on fire taken for the cauldron, hoglins counted; three cauldrons; ef41 to ef44
second lab, ef45 to ef48 first): all 6 rods in ef41 (4.9 min) and ef46 (12.7 min), 3 in ef48 at the
15 minutes; five died. ef42 was struck by a wither skeleton while a dig-in started at 5; ef43 burned
to death in its dig-in's hole through the fortress's nether brick, looping on "it burns out" with two
cauldrons carried (see the fire hole below); ef44 was struck down by blazes with 17 monsters near;
ef45 burned and was shot at 1 after a douse that came too late; ef47's douse failed beside the
cauldron at 3 and blazes struck it dead while it dug in. So 4 of the 16 three-cauldron probes got all 6
rods, 11 died.

Where the bots fought: the spawner is at (196, 70, 494), 12 blocks from the start. Over ef23 to ef48
most hunt sends and flees came 6 to 17 blocks from it with 5 to 8 blazes within 16 of the bot, and
the bots that dug in rested inside its 16 blocks. Tried and not kept (`64bead6e…`, ef49 to ef56,
both labs): a blaze hunt within 16 blocks of a spawner with 3 or more blazes near walked out to 22
blocks from it first (0 to 4 times a probe). All 6 rods in 1 of 8, 7 died, five of them burning
(three in a dig-in's hole, still alight, after a douse that failed or was held back).

**Going to ground** (`21290984…`: a blaze hunt at 12 health or under, with a blaze after the bot
within 16 blocks, digs in and waits for 18 health or 90 s; ef57 to ef60 second lab, ef61 to ef64
first, three cauldrons): all 6 rods in ef57 (11.0 min, 9 at the end) and ef62 (5.2 min); six died,
the count of the builds before. The step started 6 times in three probes: 5 dug in, four of them
came out at 18 after 24 to 32 s, and one (ef63, already in a hole the flee had dug, hunger 16) sat
the 90 s out and came out at 17; ef62's dig-in "did not drop into the hole" and the hunt went on at
10. Four of the six deaths never reached the step. Their last flees began at 10 to 20 health with 4
to 12 monsters near; ef58, ef61 and ef64 died within 1.3 minutes of the first send with five blazes
within 3 blocks, and five of the six deaths came after a flee's dig-in begun 0.2 to 6.4 blocks from
a blaze (blazes strike at hand too, 3 a blow through iron) that failed or was too slow.

**Blazes at hand** (`nether_blaze_close`: five blazes within 3 blocks of a bot on nether brick, the
Nether kit, the hunt sent at once and 30 s on, 60 s; 10 trials a run):

| Build | Brick floor | Alive (runs) | Trials with rods |
|---|---|---|---|
| `21290984…` | 9x9 round the bot | 6 | 2 |
| `d5b8cf95…` (the hunt eats in its hole) | 9x9 | 7, 7 | 2, 3 |
| `6daf63ea…` (and runs from blazes within 5 blocks before digging in) | 9x9 | 9, 9 | 1, 2 |
| `21290984…` | the hall's whole floor | 5 | 1 |
| `6daf63ea…` | the hall's whole floor | 10, 10 | 4, 6 |

On `21290984…` 9 of the 10 first dig-ins, begun 2.2 blocks from the nearest blaze, failed: knocked
more than 3 blocks off the hole or "did not drop into the hole", "moved out of reach" of the block,
the top could not be closed with the bot or a blaze in the cell; the deaths were blazes' blows. On
`d5b8cf95…` the first dig-ins still began at 2.2: no blaze was after the bot yet, so the room check
passed and the hold-back for being cornered never came up. On `6daf63ea…` the bots ran first and dug
in 5.3 to 8 blocks off (once 20). On the 9x9 floor the run ended on netherrack (5 ticks to dig instead of 23),
so the whole floor is the case to go by. The same build against `21290984…` in the other blaze cases
(10 trials a run, each build on both labs): `nether_blaze_hunt` 10 and 10 alive against 8,
`blaze_pack_shield` 10 everywhere, `nether_wither` 4, 3 and 7 (the last on `ee3f1596…`, the same with
a log line where the dig-in is held back) against 7, 6 and 3, its deaths wither skeletons' blows as
before. After the 5 dig-ins held back on `ee3f1596…` the bot dug in 5 to 6 blocks off, or the flee
ended with no blaze near; none of those bots died there.

At the fortress the scenario does not stand in for the opening. On `ee3f1596…` (ef65 to ef68 second
lab, ef69 to ef72 first; three cauldrons) all 6 rods in ef68 (2.8 min) and ef72 (6.2 min), six
died; ef69, ef70 and ef71 within 1.4 minutes, each burning: ef70 doused and blocked by turns from 16
to 3 under fireballs and never fled, ef69 was struck by blazes from 12 to 1 while it doused, ef71's
flee dig-in could not close its top. ef67 doused at 11 among four blazes and was struck dead; ef65
died to a wither skeleton at 13 minutes, ef66 doused from 14 to 7 and burned out in its flee. On
`2c184ffe…` (a Nether douse held while outnumbered above 10 health; ef73 to ef76, second lab) all 6
rods in ef75 only; ef74 (0.6 min) and ef76 (1.7 min) died burning with a douse under way, ef73 to
a wither skeleton at 9.7 minutes. So 3 of 12 got all the rods, as before these changes: the scenario's blazes have no
target yet and the bot is not alight, while at the spawner the deaths come burning, mostly with a
douse running.

On `06d403d7…` (as `25dbdb0d…` below, with the douse hold; ef77 to ef80 second lab, ef81 to ef84
first): all 6 rods in ef82 (7.9 min) and ef83 (4.5 min), six died: three ended on a wither
skeleton's blow with 6 to 14 monsters near (two with a hoglin among the last hurts), one burned in a
run with blazes 2 to 4 blocks behind, one was struck down by blazes cornered among 14 monsters, one
burned when its flee's dig-in was knocked off its hole. No build since ef23 has changed the rate:

| Probes | Build | All 6 rods | Died (within 2 min) | Deaths per 10 minutes alive |
|---|---|---|---|---|
| ef25 to ef48 (16 with a summary) | several | 4 | 11 (3) | 1.1 |
| ef49 to ef56 | the spawner back-off, not kept | 1 | 7 (3) | 1.8 |
| ef57 to ef64 | `21290984…` | 2 | 6 (3) | 1.5 |
| ef65 to ef72 | `ee3f1596…` | 2 | 6 (3) | 1.4 |
| ef73 to ef76 | `2c184ffe…` | 1 | 3 (2) | 1.9 |
| ef77 to ef84 | `06d403d7…` | 2 | 6 (2) | 1.5 |

The world is put back from its template before each probe and the Nether is not in it, so each
probe meets a newly made fortress. Of the 94 times a flee held its dig-in back for blazes at hand
over ef65 to ef84, the dig-in began before the next hurt 64 times, the bot was hurt first 24 times, and 6
ended otherwise (2 in a douse). Tried and not kept: holding a Nether douse back among more monsters than the bot fights while
above 10 health (`2c184ffe…`, `aeda0599…` letting one under way finish). Replayed on the logs it
would have come up in 2 of the 7 fire deaths over ef65 to ef76, and the scenarios did not tell it
from the build without it.

**At hand and in a hole** (`25dbdb0d…`: a blaze within 3 blocks and in sight is struck with the
sword, not shot; a hunt sent while the bot is closed in under 18 health waits there and eats until
18 first): drawn on blazes within 3 blocks the bow loosed nothing 265 of 373 times over ef23 to
ef76, and after 157 of the 176 walks nearer that followed, the way out of the bot's hole began
with a pillar step. In the scenarios below the sword took 8 such blazes in 1 to 3 blows, 16 more were
out of sight and the bow found no clear shot; a hunt sent into a hole waited 8 times (4 on each lab), from 11 to 17 health, and
came out at 18 after 6 to 28 s. `nether_blaze_hunt` 9, `nether_blaze_close` 10, `nether_skel_resend`
10 (main lab) and 10 (lab 2), `nether_wither` 5 (lab 2) of 10 alive.

**A dig-in from a cauldron** (`digin_cauldron`: the bot standing in a water cauldron on nether brick
with a diamond pickaxe and cobblestone, `kr digin`; second lab, 10 trials a build): after a douse a
bot stands in its cauldron, feet 0.3 up in the cell, and a rest at the close blazes below gave up
four times on "did not drop into the hole (0.0 off its middle, feet at y 101.3)". On `d5b8cf95…` all
10 ended "already enclosed" 1.2 to 1.4 s after the order with no "dug in" line: the top was never
closed, yet the pocket check counted the bot closed in. With the cauldron broken first
(`6daf63ea…`), all 10 dug in three blocks down, capped, in 3.1 to 3.6 s. Why the pocket check
counts a bot in a cauldron closed in was not looked into.

**A fire pit** (`nether_fire_pit`: a 3x3 pit in netherrack whose floor burns, the bot in its middle at
14 with a cauldron and a water bucket; second lab, 5 trials): on `c1e3a6d9…` all 5 looped on "it
burns out" and ended at 13; with a cell on fire taken for the cauldron, its fire hit out first
(`4392a4c9…`), all 5 set it down, put the fire out in it and ended at 19.

**A fire hole** (`nether_fire_hole`: the 1x1 hole of a dig-in through nether brick, fire at the feet,
a sword in hand and a diamond pickaxe, a cauldron and a water bucket in the pack; second lab, 5
trials): on `4392a4c9…` all 5 looped on "it burns out", burned to 8 and ended at 13, as ef43 did. The
break estimate left out that a block wanting its tool breaks at a third of the speed without one:
nether brick came out at about 25 ticks held by a sword, past the 20 a douse digs a wall for. Counted
(`806224cc…`), all 5 dug the wall, doused in the cauldron at 12 and ended at 18. The same 8 job cases
(shaft goto and mine, gather cave and deep, obtain an iron pickaxe and a deep furnace, a dig-in, a
portal through a tunnel; 3 trials each) ended alike on both builds, the same blocks broken, the iron
pickaxe in 79 to 83 s against 81 to 85.

**Hoglins** (`nether_hoglin`: two hoglins 8 blocks off in the hall, the Nether kit, 60 s, first lab, 10
trials): on `c1e3a6d9…` 2 alive, the reflexes never seeing a threat; with any creature after the bot
counted as hostile, monster or not (`797e3738…`), 9 alive, 9 of them dug in, median end health 18.

**Fire in a shaft** (`fire_shaft`: a fire block on netherrack in a 1x1 shaft, 6 health down, first
lab, 3 to 5 trials): starting to break the fire block did nothing (hit six times, `098e73b3…`, all at
7); hitting the top of the block under it put it out at the first hit (`cde245f5…`, all at 12).

**Blaze packs** (four blazes 10 to 14 blocks off on one side, iron and a sword, 10 trials;
`blaze_pack_shield` with a shield; `blaze_pack_hunt` with a bow and 64 arrows as well,
`kr hunt blaze blaze_rod 2`, 120 s; `blaze_pack_pillbox` the same from a cobblestone box with one
window toward them):

| Case | Build | Alive | Deaths | Blazes killed in a trial |
|---|---|---|---|---|
| `blaze_pack_shield` | `89404a9a…`, `baa1f2c9…` | 10, 10 | 0 | all dug in, unhurt |
| `blaze_pack_hunt` | `098e73b3…` | 10 | 0 | none: all dug in within 9 s |
| `blaze_pack_pillbox` | `098e73b3…` | 5 | 8 | 0 to 1; fireballs through the window lit the box's floor, and the hit did not put it out |
| `blaze_pack_pillbox`, the fire hit out | `cde245f5…` (lab 2) | 9 | 1 | 0, but 2 in one trial |
| `blaze_pack_hunt`, those on one side of a shield faced | `c71a18e5…` | 8 | 2 | 1 to 4; 2 rods in 2 trials |
| `blaze_pack_pillbox`, the same | `c71a18e5…` | 5 | 5 | 0 to 4 |
| `blaze_pack_hunt`, and fire beside the feet hit out while blocking | `c28862d6…` | 8 | 2 | 1 to 4; 2 rods in 2 trials |
| `blaze_pack_pillbox`, the same | `c28862d6…` | 9 | 1 | 0 to 2; 2 rods in 2 trials |
| `blaze_pack_hunt`, and a flee from shooters digs in where it stands | `7c9806c8…` | 10 | 0 | 1 to 4; 2 rods in 4 trials |
| `blaze_pack_pillbox`, the same | `7c9806c8…` | 10 | 0 | 1 to 4; 2 rods in 3 trials |
| `blaze_pack_hunt`, and no block at or under the flee health, a blaze close counted as a shooter | `fb9023b8…` | 10 | 0 | 1 to 4; 2 rods in 5 trials |
| `blaze_pack_pillbox`, the same | `fb9023b8…` | 9 | 1 | 1 to 4 |

The deaths with the shield faced were burns: 12 to 22 hits of FireTick each against 1 to 4
fireball hits, the bot lit again by fire on the ground around it as it blocked. On `c28862d6…` the
two `blaze_pack_hunt` deaths blocked three blazes from 14 health to 3 over about 35 s without
running, lit again 3 or 4 times. On the second lab `c28862d6…` kept `blaze_hunt`,
`blaze_fight_shield`, `blaze_one_shield` and `blaze_pack_shield` at 10 of 10 alive. A build that
also ran from blazes at 15 health or less while burning with no water (`458c5e46…`) lost one of ten
in both `blaze_hunt` and `blaze_fight_shield`: shot while it ran. With the flee digging in where
it stands (`7c9806c8…`, `fb9023b8…`), the deaths left were a flee that took 5 to 11 s to dig in
because a blaze close by counted as a walker, and a bot that blocked on its way out of a flee at 8.
On `fb9023b8…` `blaze_fight_shield` 10 of 10 (main lab) and 9 of 10 (lab 2), `blaze_hunt` and
`blaze_one_shield` 10 of 10, `blaze_fight` (no shield) 9 of 10.

A build that counted 7 health off while burning with no water when choosing to flee or block, and
blocked again after a flee only 2 health above where flees start (`28921740…`), was worse:
`blaze_pack_hunt` 9, `blaze_pack_pillbox` 9 and `blaze_fight_shield` 9 of 10 on the main lab;
`blaze_hunt` 9, `blaze_fight_shield` 9, `blaze_one_shield` 10 and `blaze_fight` 7 of 10 on lab 2. Its
deaths fled at 14 or 15 health, burning, and either had blazes come up to strike it in its hole or
burned on to death in it. It was not kept.

**Into a cauldron from a shaft** (`np.py`, scratch: lab 2, the Nether, peaceful, a bot with a diamond
pickaxe, a water bucket and a cauldron put into a fire block on the floor of a 1x1 netherrack shaft;
np1 netherrack under it, np2 soul sand and soul fire, np3 open ground, np4 the shaft with no
cauldron, np5 the shaft shut a block over its head as a dig-in leaves it). The fire block was hit
out at the first hit in every case, soul fire too. With one cell beside it dug (`1438f3eb…`) np1 and
np2 set the cauldron down and filled it but never got in ("still burning beside the cauldron"); np3
got in. With two cells over the cauldron and one over the bot dug as well (`843c3b3d…`) np1 and np5
got in; np2, on soul sand, waited beside one set a cell lower once in two runs, 0.125 under its rim
with no jump. With the jump taken anywhere under the rim (`aeb95e29…`) np1, np2 and np5 got in and
stopped burning in 3 of 3 runs. np4 burned on.
In the overworld scenarios `aeb95e29…` kept `blaze_pack_pillbox`, `blaze_fight_shield` and
`fire_shaft` at 10 of 10 (main lab), `blaze_hunt` 10, `blaze_fight` 9 and `blaze_pack_hunt` 9 of 10
(lab 2), as before.

**Blaze packs in the Nether** (`nether_blaze_hunt`: the four blazes of `blaze_pack_hunt` in a closed
netherrack hall in the Nether, where fire on the floor stays, the bot with the fortress probes' kit
(iron, a shield, a bow and 64 arrows, a cauldron, a water bucket, a diamond pickaxe, cobblestone),
150 s; `nether_blaze_skel` with two skeletons behind it as well; 10 trials each):

| Case | Build | Alive | Rods |
|---|---|---|---|
| `nether_blaze_hunt` | `aeb95e29…` (main lab) | 9 | 2 in 3 trials |
| `nether_blaze_skel` | `aeb95e29…` (main lab) | 10 | none: all dug in within 7 to 17 s, the hunt stopped |
| `nether_blaze_hunt`, a step out of fire that hits the nearest fire block and gives up a walk that does not move | `ef40c8ff…` (lab 2) | 10 | 2 in 3 trials |
| `nether_blaze_skel`, the same | `ef40c8ff…` (lab 2) | 10 | none, all dug in |

The death on `aeb95e29…` had set its one cauldron down and used it, and burned three times more with
an empty bucket (block, then a flee at 8, burning to death in it): as at the fortress. The hall does
not kill as the fortress does (there blazes keep coming from the spawner, and skeletons, ghasts and
magma cubes come too), but with monsters on two sides no bot got anything done.

**A cauldron used again** (`np2.py`, scratch: lab 2, peaceful, three bots on netherrack set in a fire
block six times 20 s apart; nq1 in a 1x1 shaft and nq3 in the open with a cauldron and two water
buckets, nq4 in the open with one): on `8cec307a…` every bot, nq4 too, put itself out all six times
in the cauldron it had set down the first time, and nq4's bucket could not take the water back
afterwards (`26efcf7c…`: "its water is left in it"). With the cauldron broken and picked up after a
douse while a spare water bucket is carried (`a21d6dbd…`), nq1 and nq3 packed it up after the first
fire, set it down and filled it from the spare at the second, and used that one for the other four;
nq4 used its first one six times. An earlier build that waited only half a second for the dropped
cauldron (`578c937d…`) reported it not picked up, though the bot had it at the next fire.

| Case | Build | Alive | Rods |
|---|---|---|---|
| `nether_blaze_water` (two water buckets more) | `ef40c8ff…` (lab 2) | 8 | 2 in 5 trials |
| `nether_blaze_hunt`, the cauldron packed up with a spare bucket, an empty one filled again | `ff3f5f23…` (main lab) | 9 | 2 in 1 trial |
| `nether_blaze_water`, the same | `ff3f5f23…` (main lab) | 9 | 2 or 3 in 3 trials |

On `ff3f5f23…` the cauldron was packed up 8 times in the water case, and its item not picked up 3
times. Neither death had to do with it: each fled at 8 or 6 health burning, with no water at hand,
and burned to death.

**Sent again, and from cover** (blazes in front and two skeletons behind, the hunt sent again every
30 s as an agent or a probe would after a dig-in, rods counted in the inventory at the end;
`4bb05f34…`, 10 trials each):

| Case | Build | Alive | Rods at the end |
|---|---|---|---|
| `nether_skel_resend` (in the open) | `4bb05f34…` (main lab) | 9 | 2 0 1 1 2 0 0 0 0 0: in 4 trials |
| `nether_skel_box` (from a roofed box of cobblestone with a window toward the blazes) | `4bb05f34…` (lab 2) | 6 | 3 0 2 0 1 0 0 2 0 0: in 4 trials |

Sent again, the hunt got rods where the same case sent once got none in 20 trials. The box got no
more and lost four bots: burning in it, the douse had no cell to set the cauldron down in but one it
broke out of the wall, and the bots went back and forth between douse and flee while the skeletons
and blazes shot them through the gap. Cover built round the bot is not worth a skill as it stands.

A shot blocked from inside the hole of a dig-in walked "nearer" to within 5 blocks of a blaze already
within 5, so the walk ended at once (ef20). With the walk taken to 2 blocks nearer than the blaze is
(at least 1.5; `76f01bbd…`):

| Case | Build | Alive | Rods at the end |
|---|---|---|---|
| `nether_skel_resend` | `76f01bbd…` (main lab) | 7 | 0 0 0 1 3 0 0 1 1 3: in 5 trials |
| `nether_skel_resend` | `76f01bbd…` (lab 2) | 9 | 0 1 1 3 2 2 1 1 0 2: in 8 trials |
| `nether_blaze_hunt` | `76f01bbd…` (main lab) | 9 | in 6 trials |
| `nether_blaze_water` | `76f01bbd…` (lab 2) | 8 | in 7 trials |

Rods in 13 of 20 trials sent again (22 rods), against 4 of 10 (6) before; 4 deaths in 20 against 1 in
10. None of the deaths walked out of a hole to a blaze: burning in the open among five or six
monsters, put out and lit again, going between douse and flee to death; and a blaze striking a
fleeing bot from beside it.

With a douse that failed not taken up again for 5 s, and the cauldron packed up only with no
monster within 16 blocks (`5ddd0af4…`, main lab and lab 2, 10 trials each):

| Case | Alive | Rods at the end |
|---|---|---|
| `nether_skel_resend` | 10, 6 | in 6 and 5 trials |
| `nether_blaze_water` | 9, 9 | in 7 and 8 trials |

Against `76f01bbd…`: sent again 16 of 20 alive both times, rods in 11 of 20 trials against 13; with
the buckets 18 of 20 against 8 of 10, rods in 15 of 20 against 7 of 10. The hold-back came into play
once. Of the four deaths on lab 2, two fled from six monsters and were struck to death by a blaze
beside them, one was shot fleeing, one burned.

## 2026-12-08: into the Nether and back (task E), without an agent

`probe_e.py` (scratch, like the D probes): the reset lab world, a bot at spawn with a diamond
pickaxe, iron armor and sword, a water bucket, flint and steel, 64 cobblestone and 16 cooked beef,
normal difficulty, day held. It runs `kr obtain obsidian 10`, `kr portal`, `kr enter`,
`kr gather netherrack 4` and `kr enter`, retrying a step a reflex stopped. On the second lab unless
said; "portal start" gives the 10 obsidian and begins at `kr portal`.

| Run | Build | Ended | What happened |
|---|---|---|---|
| ee5 | `e7b58a26…` | dead at 1.0 min | a creeper's blast in the cave under spawn (y 7), at 15 health in iron, fleeing it |
| ee6 | `e7b58a26…` | stopped at 16 min | the gather left 11, then 7, obsidian "beside water under the ground" |
| ee7 | `0aff8ca0…` | portal | 11 obsidian in 6.4 min; the frame's fixed place (two blocks ahead) was beside a lava lake at y -56 |
| ee8 | `0aff8ca0…` | portal | 10 obsidian in 12.3 min, back on the surface; air under the frame's bottom row |
| ep1 to ep4 | `667f6373…`, `472405d4…` | portal | portal start: the clearing broke the corner it had just put in, 28 to 39 times |
| ep5 | `531b8ec7…` | portal | lit, then the clearing tried to break the portal block |
| ep6 | `9c44c592…` | enter | lit; its inside a block over the ground beside it, no cell to step in from |
| ep7 | `7fd77107…` | portal | frame sunk a block (since undone): the bot stepped into the hole dug for it |
| ep8 | `b8075390…` | back, 0.6 min | portal start |
| ee10 (first lab), ee11 | `b8075390…` | portal | 11 obsidian in 9.0 and 11.7 min (ee11 cast twice); the frame in the cell beside the bot's |
| ee12 (first lab) | `cadc44f6…` | enter | 11 obsidian in 8.2 min, lit in a hillside; rock in front of its inside |
| ee13 | `cadc44f6…` | portal | stopped by a flee, then by the surface reflex, then 10 obsidian at y -55 in 7.5 min; the bot stood in the frame's place |
| ee14 | `27929c39…` | dead at 0.8 min | a creeper's blast in the cave under spawn (y 14), at 14 health, fleeing five monsters |
| ee15 | `27929c39…` | **back, 9.5 min** | 10 obsidian in 8.9 min, the portal at the surface |
| ee16 | `27929c39…` | **back, 7.1 min** | 10 obsidian in 6.5 min (two casts), the portal at y -48 |

`27929c39…` is `331a5dd` with the fortress search of `d67c1be` (not yet its end when no fortress
is found) in it. Obsidian came in 9 of the 11 full runs that did not die or get stopped by hand,
in 6.4 to 12.3 minutes. The two deaths were in the first minute, in the same cave under spawn the
D probes died in.

Portals in scenarios (`portal_*`: the kit and 10 obsidian, `kr portal`, `kr enter` 50 s later), 5
trials each, through to the Nether: flat ground, lava beside the bot and a ledge 5 of 5 on
`93ce5f02…`; a 2-high tunnel through rock 0 of 5 there (the bot's body still reached into the
frame's plane from the cell it stepped out to), 5 of 5 on `d2c39ce0…` (`5360279`, flat 5 of 5 too).

**A creeper's blast and a shield** (`creeper_blast_*`, `93ce5f02…`, 5 trials each): a creeper set
off 2 blocks in front of a bot in iron with its reflexes off left it at a median of 6 health of
20; the same bot sneaking with a shield in its off hand, facing the creeper (`kr debug sneak`),
was unhurt in 5 of 5.

**Hunting further** (`dbf4cfe`, `6ec8f1cc…`, first lab, 5 trials each): `hunt_search_cow` (a cow
50 blocks off, past the 48 the bot looks) 5 of 5, a search leg and the walk up to the cow, 14 to
17 s; `hunt_enderman_iron` 5 of 5. Before the walk up to it (`d8400beb…`), the attack's own
navigation took none of five bots to a cow 44 blocks off in a minute.

**A fortress** (task F), `probe_f.py`: a bot in iron with a diamond sword and pickaxe, a bow and 64
arrows put in the Nether at (0, 70, 0) (on `cadc44f6…`; it suffocated to 10 health in the rock
before the pocket was cleared), `kr obtain blaze_rod 6`. No bricks in sight after 8 legs of 32
blocks at y 70 (9.4 min); its hunt then walked a search leg, a magma cube hit it at y 75 and it
fell to y 29. Since `d67c1be` the obtain ends there instead, and a hunt walks no legs for blazes.

## 2026-12-08: resting, fleeing in caves, fire (scenarios on the second lab)

Run on a second copy of the lab server (other ports, its own decision log) while the first ran the D
probes; 10 trials a case unless said.

**Rest** (`f39eb0c`): `rest_hurt_goto` (12 damage, a goto 20 blocks off, nothing around) on
`1aaed255…`, 3 trials: each bot dug in at 8 health and hunger 20, rested to 14 (hunger fell to 17,
where health stops coming back), and the goto then finished; the same, 10 of 10 done at 14, on
`d0f42816…` and `149de57b…`. On the first lab, 10 trials a case, `5eca3e59…` (before) and
`4248c3dc…` (rest), survived / enclosed at the end / unhurt:

| Case | Before | Rest |
|---|---|---|
| `rest_hurt_goto` | 10 / 0 / 10, goto done in about 5 s | 10 / 0 / 10, done in about 27 s after the rest |
| `heal_hungry` | 10 / 0 / 10 | 10 / 0 / 10 |
| `zombie_unarmed` | 10 / 8 / 8 | 10 / 10 / 10 |
| `camped` | 9 / 7 / 2 | 9 / 8 / 2 |
| `pack_unarmed` | 10 / 10 / 6 | 10 / 9 / 5 |
| `creeper_pack_stone` | 10 / 10 / 0 | 10 / 9 / 0 |
| `gather_pack_tool`, `shaft_goto`, `creeper_corridor` | 10 / 0 / 10 each | 10 / 0 / 10 each |

Both end at a median of 14 health in `rest_hurt_goto`: the one before healed as much standing at
the goal for the rest of the 75 s. No case got worse beyond one trial.

**The flee's straight way** (`0d9b0fa`), `4248c3dc…` (before) and `21c698dd…`:

| Case | before | after |
|---|---|---|
| `cave_hall_unarmed` (a dark hall in rock, exit corridor, a hollow behind the west wall, 3 zombies and a skeleton) | survived 10/10, 9 dug in, unhurt 8 | survived 10/10, 8 dug in, unhurt 10 |
| `pack_unarmed` | 10/10, unhurt 5 | 10/10, unhurt 5 |
| `camped` | 10/10, unhurt 3 | 10/10, unhurt 3 |
| `zombies3_unarmed` | 9/10 | 10/10 |

The hall does not reproduce the cave deaths (every bot dug in before the pack reached it); it holds
the line for what the change touches.

**Fire** (`24bade7`), `d0f42816…` (before), `149de57b…` (the water bucket only) and `22c53c5b…`
(stepping out as well):

| Case | before | bucket | and stepping out |
|---|---|---|---|
| `fire_douse` (a fire block at the feet, 14 health, a water bucket) | 0/10, 17 deaths | 10/10, unhurt, put out within a tick | 10/10, unhurt |
| `fire_nobucket` (the same without the bucket) | 0/10, 16 deaths | 0/10 | 10/10, end health 9 |
| `zombie_unarmed`, `heal_hungry`, `rest_hurt_goto`, `skeleton_unarmed` | 10/10 each | 10/10 each | |

Stepping out first failed: the walk ended at the edge of the cell beside the fire, the body (0.6
wide) still in it, and the feet's cell was read a block low; both fixed before `22c53c5b…`.

**Hunting endermen** (`hunt_enderman_iron`, three endermen on the arena, iron armor, one pearl
asked): done 6 of 10 on `d0f42816…` and 8 of 10 on `149de57b…`; 17 kills for 8 pearls in the second
set, a done hunt taking 8 to 25 s, every bot alive (2 hurt). The failures killed every enderman there and
none dropped a pearl.

## 2026-12-08: a diamond pickaxe from nothing (task D), without an agent

`kr obtain <bot> diamond_pickaxe` from an empty inventory at the lab world's spawn, normal difficulty,
the day held, the world reset each time (a scratch probe that sends the obtain again when a reflex
stopped it, as an agent would: from dd2 on after a dig-in, after any reflex stop only from dd6 on).

| Run | Build | How it ended |
|---|---|---|
| dd1 | `1107a1a5…` | in 7.8 minutes an iron pickaxe and 3 diamonds, one stick short of the craft, when a dig-in among three monsters stopped it (the probe did not send it again yet) |
| dd2 | `80afa4ff…` (a hunt waits for an enderman) | stopped once by a dig-in, sent again; then the only iron ore within 48 blocks lay beside water under the ground, the gather would not break it, and it failed twice |
| dd3 | `2e0f284b…` (prospects past ore it would not break) | **done in 7.6 minutes, one call**: 15 steps, the diamonds found by prospecting at y -53, back up for logs at the end; no death |
| dd4 | `2e0f284b…` | dead in 4.2 minutes, prospecting for diamonds at y -12 in no armor with a stone sword: a creeper's blast 20 to 8, a fall to 4, skeletons |
| dd5 | `18cb53f6…` (iron armor before the deep ores, armor worn) | stopped in 2.6 minutes by the surface reflex (the log gather had taken it under water); the probe did not send it again |
| dd6 | `18cb53f6…` | dead in 6.4 minutes gathering the 21 iron ore the armor and pickaxe take, at y 32 in a cave, still in no armor: three zombies and a creeper |
| dd7 | `5eca3e59…` (archers counted from 16 for an armed bot) | **done in 15.5 minutes, one call**: 27 steps, iron armor made and worn on the way, one prospect "elsewhere" |
| dd8 | `5eca3e59…` | dead in 6.8 minutes gathering iron in the cave at (110,32,-3), unarmored; it had gone on at 9 health into skeletons (what the rest reflex is for) |
| dd9 | `5eca3e59…` | dead in 7.0 minutes in the same cave at 18 health: eight monsters, the flee picking a point through the rock again and again, a second of planning each time |
| dd10 | `5eca3e59…` | dead in 12.0 minutes in iron armor, prospecting for diamonds, in the same cave system at y 16: eight monsters, zombie villagers among them |
| dd11 | `5eca3e59…` | four dig-ins in that cave, sent again each time, then "no recipe makes iron_boots" with 12 raw iron and 2 ingots: the planner made nuggets from the two ingots and the two back, and found no plan (fixed on `7e50f01b…`) |
| dd12 | `5eca3e59…` | **done in 15.2 minutes**, the diamond pickaxe made before the last dig-in stopped the call; the next call found it in hand |

The cave at (103 to 116, y 15 to 35, -18 to 4) holds no spawner (none in the box, counted by replacing
with glass); it is a large dark cave, and the world is the same each run, so dd8 to dd11 met it.

The pumpkin and enderman fields of `fight_dragon`'s result on `1107a1a5…` (pk1, the prepared start
without an agent): `pumpkin: worn`, `endermen_after_bot: 0`, the dragon dead in 40 arrows, home.

## 2026-12-08: hunting for drops (toward tasks F and G)

**Ender pearls from the world's spawn at night** (2026-12-09, second lab, `25dbdb0d…`, `kr obtain <bot>
ender_pearl 12` sent again 15 s after a reflex stopped it; diamond sword and pickaxe, iron, a bow,
64 arrows and cobblestone, food, a shield, midnight held, normal difficulty): no pearl in eg1 (15 min)
or eg2 (2.7 min). The hunt's search legs went up to a platform at y 100 over spawn that the world
template has, where zombies, skeletons and spiders kept the bot fleeing and digging in; endermen were
seen 23 to 35 blocks off and lost; eg2 spent its 64 cobblestone on paths and ended with "no path (1
nodes searched, 0 scaffold blocks to place)" on three search legs in a row. The start is not a fair
one for G: a probe from open ground away from spawn is still to be run.

Away from spawn (2026-12-09, `71192e43…`, the same kit and night, the bot set 600 blocks out in each
direction, the obtain for 20 min). Of eight trials five began in or beside the sea (the placing command
found no dry ground, or the biome lookup did not parse) or fell before they were placed; those do not
count. eg4 (0, 600) killed 3 endermen and had 3 pearls at 20 min, alive; eg8 (0, -600) killed 3, among
drowned by the shore, and had none (where the drops went was not read); eg10 (0, 600) was killed by a
spider at 4.4 min after a dig-in, having seen no enderman. 3 pearls in about 45 minutes of hunting, 6
endermen killed: at that rate twelve take about three hours.
Two more from plains found by `locate biome minecraft:plains`: eg13 killed 3 and was killed by an
enderman at 16.5 min (its pearls then were not read), eg14 had 2 at 20 min, alive.

In a warped forest in the Nether (2026-12-09, `71192e43…`, the same kit, a walled pocket at the
forest's warped nylium above the lava sea near (-97, 59, 17), the obtain for 20 min; four earlier
starts burned while being placed and do not count): eg21 (first lab) had 3 pearls at 3.0 min, then
fell from y 68 into the lava sea after a fight with an enderman and burned; eg22 (second lab) had 6 at
8.4 min (19 attacks ended with the enderman down), then fled endermen at 8 health, fell into the lava
sea at y 31 and burned. 9 pearls in about 11 minutes, near a pearl a minute, against about one in 15
minutes on the Overworld's plains; both bots died in the lava sea by the forest. (The probe read the
pack after death, when it is empty: the pearls are from the decision log's snapshots.) `nether_enderman_hunt`
(three endermen in the Nether hall, 3 pearls asked, 150 s; not kept) picked up 7 pearls over 10 trials,
all alive.

Eight more there, the probe now reading the most pearls held from the decision log (four on
`71192e43…`, eg31, eg32 first lab and eg41, eg42 second; four on `80a1e3bb…`, not kept: a hunt passes
over a target with lava or magma within two blocks of its feet, eg33, eg34, eg43, eg44):

| Build | 12 pearls (min) | Others |
|---|---|---|
| `71192e43…` | eg31 (15.4), eg32 (10.2) | eg41 dead at 1.0 min, 0; eg42 0 at 10.3 min ("three enderman in a row got away") |
| `80a1e3bb…` | eg34 (19.0) | eg33 dead at 1.4 min, 0; eg43 dead at 16.8 min, 2; eg44 killed by endermen at 13.1 min, 10 held |

12 pearls in 3 of 8 within 20 min. Three of the four deaths began with lava a block or two from the
start pocket, at (-99, 63, 22) or (-84, 50, 23), within the first minute and a half, as the bot's
first paths broke out of it; the lava rule made no difference these eight show.
From a walled pocket at (0, 70, 0) in the Nether, about 100 blocks from that forest (`854f5acd…`, which
looks for warped nylium before an enderman hunt in the Nether; here it never did, nylium being within
24 blocks of the start): 12 pearls in eg52 (8.7 min) and eg53 (11.7 min), 6 in eg51 at 20 min (alive),
and eg54 died at 8.4 min with 1. So far 5 of 12 Nether starts by warped nylium got all 12 within 20
min, and 9 of 12 got some.
From a walled pocket at (100, 70, 180), about 135 blocks from the nearest warped forest (12, 67, 76),
on `854f5acd…`: the obtain looked for warped nylium first in all four. eg62 found it at (-1, 40, 124),
walked there, had 3 pearls and died burning at 16.1 min; eg61 looked again after each stop and died
burning at 17.3 min with none; eg63 (magma, then burning, 5.0 min) and eg64 (magma cubes, burning,
2.2 min) died on the way. These pearl probes (eg21 to eg64) carried one water bucket and no cauldron,
which the douse needs in the Nether (the fortress probes carried three of each), so the deaths that
came burning away from lava (eg33, eg41, eg61, eg63, eg64) may be the kit's. Of their eleven deaths,
five began in the lava sea (eg21 and eg54 fell in after a fight with an enderman, eg22 followed a hunt's
path down to it, eg43 and eg62 not traced), five burning away from it and one to endermen (eg44); in
all the warped-pocket starts (eg21 to eg44) the first burn was lava beside the pocket.

Eight more on `03486fcf…` (HEAD at 1417db6) with the fortress probes' kit (three cauldrons, three water
buckets) and a start on warped nylium at (-47, 58, 18), chosen as the first of 20 spread over the
forest with no lava within 8 blocks and no magma within 6, unwalled: 12 pearls in eg75 (11.6 min),
eg77 (11.2) and eg78 (12.4); 11 in eg72 at 20 min, alive (it dug in fleeing three times and was sent
again). eg71 died in the lava sea (y 30) at 2.1 min with 1, eg73 to magma cubes by it (y 33) at 6.4 min
with 8; eg74 (0, 6.6 min) and eg76 (1, 8.0 min) were given up after two hunts in which three endermen
in a row were not reached: every attack timed out walking after an enderman 9 to 12 blocks off over the
forest's ground. 12 in 3 of 8, 11 or more in 4; two deaths in 8.

The same eight on `ff234627…` (not kept, branch `shelved/enderman-stare`: the hunt looks an enderman it
can see in the face for up to 5 s, so it turns on the bot, and waits up to 5 s for one that is after
the bot, instead of walking after it): 12 pearls in eg81 (9.0 min), eg82 (10.1) and eg86 (15.7); 5 in
eg84 at 12.4 min, given up; eg83 died in the lava sea (y 31) at 5.9 min and eg88 by it (y 29) at 2.4
min, eg85 to endermen at 2.6 min, eg87 to magma cubes by the lava sea (y 33) at 5.6 min. 12 in 3 of 8
and four deaths, against 3 of 8 and two. Both bots that died in the lava sea had gone after an
enderman by its shore (y 35, 36).

The same eight on `f8338ecd…` (not kept, branch `shelved/hunt-lavasea`: a hunt in the Nether passes
over a target whose feet are below y 35 or with lava or magma within two blocks across and three
below, and lets one go that gets there during the attack): 12 pearls in eg92 (12.8 min) and eg93
(18.8); 10 in eg98 and 6 in eg96 at 20 min, alive; eg91 died in the lava sea (y 28) at 6.4 min with 3,
fleeing magma cubes on a path the flee picked; eg94 (y 29, 1.9 min, 1 held) burned after walking a
hunt's path down to an enderman at y 35 (`goto (-61,35,16)`, ten descends); eg97 (y 27, 15.1 min, 4
held) burned in a fight with magma cubes while after an enderman, having walked a hunt's path down
from y 68; eg95 died beside the start at 0.5 min after two hits by an enderman (17, then 13 health
logged; what took the rest is not in the log). 12 in 2 of 8 and four deaths. The rule did not cover
the case it was made for: a target at y 35 passes `y < 35`, and the lava sea at y 31 is four below its
feet, past the three the lava check reaches; the two deaths behind it (y 35, 36) would have passed it
too. What these eight show is only that this filter made no difference.

How the eight that died in or beside the lava sea from that start got there (eg71, eg73, eg83, eg87,
eg88, eg91, eg94, eg97; the decision log's positions and the server log's lines over the last minute):
four (eg71, eg83, eg88, eg94) stepped into it within 1 to 7 s of an attack starting (`hunt: after the
nearest enderman`), no hit just before, after the hunt's own paths had brought them down near its
shore; two fell into it from 15 and 18 blocks up in a flee (eg91) and a fight with magma cubes (eg97);
two died fighting magma cubes on the shore at y 32 to 33 (eg73, eg87). The attack follows the game's
own navigation.

On `0f79add9…` (an attack stops and fails when the next two blocks the bot moves into, or toward the
target before it moves, hold lava, fire or magma at the body or feet or as the first thing under a
drop of up to 8; a hunt lets that target go without counting it as one got away): scenarios
`nether_enderman_moat` (an enderman on an island in a lava pool two deep, one more on the bot's side,
90 s) and `nether_enderman_ledge` (the bot 5 up on a shelf, lava two deep at its foot, the enderman on
the floor past it, 60 s), 10 trials each against `03486fcf…`: no bot was hurt by lava in either, on
either build (moat: pearls in 2 trials against 0, the attack stopping at the pool every time on
`0f79add9…`; ledge: none on either). The arenas do not make the game's navigation walk into lava as
the forest did. In the warped forest, the probe as above: 12 pearls in eg101 (8.9 min), eg102 (7.4),
eg105 (11.6) from (-47, 58, 18), eg103 (10.5) from (-49, 57, 19), eg107 (9.4) from (-50, 56, 12), and
13 in eg104 (14.3) and 12 in eg108 (11.9) from (-144, 35, 16), about 100 blocks west at the lava sea's
edge (lava 4.6 blocks off, magma 1.4; no lava-free start a further 24 blocks away was found among the
candidates); eg106 died at 3.2 min from (-49, 57, 19): the hunt went to ground at 11 health with an
enderman near, and the enderman struck the bot four times from beside its hole while the reflexes,
the bot being closed in, counted no threat and it rested; eg109 died at 8.3 min from (-144, 35, 16)
with 8: on the shore at y 32 an enderman's hit put it into the lava as the attack stopped for it
(`lava or fire on the way to the target`), and it burned after climbing out. 12 or more in 7 of 9
within 15 minutes, two deaths, against 3 of 8 and two on `03486fcf…`.

On `ad5a4206…` (that, and a bot closed in that an entity hit within 2 s counts the monsters round it
again, so the fight reflex answers rather than the rest), four more: 12 pearls in eg111 (13.9 min) and
eg112 (15.7) from (-47, 58, 18); eg113 died at 0.3 min from a new start at (-148, 41, -61), falling
10 blocks into lava in a fight with a piglin; eg114 died at 4.7 min from (-144, 35, 16), fighting an
enderman on the shore. On `0812b0f6…` (not kept, branch `shelved/hunt-shore`: a hunt also passes over
a target with lava, fire or magma within two blocks sideways, at its feet or up to four under):
12 pearls in eg122 (13.1 min) from (-47, 58, 18) and eg123 (11.4) from (-144, 35, 16); eg121 gave up
with 5 at 13.6 min; eg124 died at 7.9 min from (-148, 42, -61): with every enderman near passed over,
the obtain prospected for a warped forest again, its path bridged over the lava sea, and it burned
fighting piglins there. 2 of 4.

Scenarios, 10 trials each, `03486fcf…` against `ad5a4206…` (survived, unhurt): `spider_armed` 10, 0
and 10, 0; `zombies3_iron` 10, 0 and 10, 0; `zombies4_iron` 10, 10 and 10, 9; `skeleton_close` 10, 10
and 10, 10; `cave_hall_unarmed` 4, 4 and 5, 5; `hunt_enderman_iron` 10, 4 and 10, 8; `enderman_angry`
6, 5 and 8, 6; `zombie_cave` 10, 10 and 10, 10; `digin_zombie_3` 10, 8 and 10, 10; `digin_zombie_6`
10, 9 and 10, 10; `camped` 10, 5 and 10, 3; `rest_hurt_goto` 10, 10 and 10, 10; `blaze_pack_pillbox`
10, 2 and 10, 1; `nether_blaze_hunt` 10, 4 (rods in 9 trials) and 9, 1 (in 7); `nether_lava_pool` 10, 4
and 10, 4. In `nether_blaze_hunt` the attack stopped 69 times: the fireballs' fire on the floor counted
as danger. So the attack now stops for lava only (fire and magma are walked through or on). Against
`37a71612…` (lava only, and the target filter above): `nether_blaze_hunt` 8, 1 (rods in 4) and 10, 0
(in 8); `blaze_pack_pillbox` 10, 2 and 10, 2; `nether_wither` 4, 0 and 2, 0; `nether_blaze_close` 10, 5
and 10, 6; `hunt_enderman_iron` 10, 8 and 10, 9; `enderman_angry` 3, 2 and 3, 3; `nether_enderman_moat`
9, 9 (pearls in 0) and 10, 9 (in 2). The attack did not stop once there. `03486fcf…` gave 6, 5 and
3, 2 in `enderman_angry` one batch apart: at 10 trials these differ by chance as much as by build.

On `5ef8bd69…` (811050d: the attack stops for lava only, and the closed-in rule), eight more, four
from each of two starts. From (-47, 59, 18): 12 pearls in eg131 (7.4 min), eg135 (7.0) and eg136
(11.2); 10 in eg132 at 20 min, alive. From (-144, 35, 16) and (-148, 42, -61): 12 in eg133 (17.2);
eg134 died at 2.0 min, falling from a bridge a hunt's path built over the lava sea (`not where the
step starts`), as eg124 had; eg137 (0.4 min) and eg138 (1.2 min) died to piglins (arrows, then lava;
blows while digging in). 4 of 8 with 12, three deaths. On `aa943172…` (also: no bridge where lava
is the first thing under it, down to 32 blocks): 12 in eg141 (17.2 min) and eg142 (16.5) from
(-47, 59, 18) and eg144 (11.5) from (-144, 35, 16); eg143 died at 3.4 min from there, having dug in at
the shore's height with an enderman near and fled out of the hole into the lava. On `025ea3da…` (also:
in the Nether a golden piece is worn over any other in its slot), with golden boots in the pack, from
the western starts only: 9 in eg151 and 7 in eg153 at 20 min, alive, from (-144, 35, 16); eg152 died at
1.6 min from (-148, 42, -61), the boots worn: the fight reflex struck piglins, which it counted as
threats, and they killed it; eg154 died at 0.7 min there, a fight with a magma cube ending in lava.

Scenario `nether_piglin_gold` (three piglins round a bot in iron with golden boots in the pack, 60 s,
10 trials; survived, unhurt): `03486fcf…` 6, 0 (iron boots kept: 2 points beat gold's 1);
`025ea3da…` 10, 7; `45168b2f…` (a piglin counted as a threat only when it is after the bot, as an
enderman is) 9, 9, the one death to a hoglin 6 s in. `nether_hoglin` 8, 0; 10, 1; 9, 1.
On `45168b2f…` (139abbe), golden boots in the pack, the western starts again: eg161 gave up with none
at 6.6 min from (-144, 35, 16), six attacks timing out walking after endermen it did not reach; eg163
had 4 at 20 min there, alive; eg162 died at 14.4 min with none from (-148, 42, -61) (a ghast's
fireballs, three flees from an angry enderman); eg164 died 4 s in at y 24 under a new start at
(-49, 65, -20) that the probe chose with lava more than 8 blocks off but under it (the probe's, not
counted). From the western starts on the builds with the attack stopping for lava: 12 in 4 of 11 in
iron (eg104, eg108, eg133, eg144), and in 0 of 7 with golden boots (eg151 to eg163). The boots took
the armor to 14, under the 15 (`kArmorAgainstDeadly`) at which a bot stands and fights an angry
enderman: eg161 and eg162 fled endermen at full health (`none -> flee (hp 20 ... deadly ...)`), and
eg161 to eg163 were each stopped by digging in while fleeing. So the Nether's gold is now the
helmet only (a golden helmet gives 2, as iron's does). From (-47, 58, 18) and its neighbours, 12 of 14. On `2ca22497…` (the helmet only), a golden helmet in the pack, from (-144, 35, 16): 12 pearls in
eg171 (12.5 min), eg172 (10.1) and eg174 (10.4); eg173 died at 9.7 min with 5, an enderman's hit on the
shore putting it into the lava as the attack stopped for it. No piglin hit any of the four. 3 of 4,
against 4 of 9 in iron from that start.

On lab 2, `03486fcf…` against `2ca22497…` (survived, unhurt; 10 trials): `nether_piglin` (three
piglins, no gold) 7, 0 and 8, 0, the piglins counted as threats once after the bot (`threats` 1 to 3 in
the fight reflex's lines); `nether_piglin_gold` (a golden helmet in the pack) 9, 0 and 10, 10. The
reflex set on `2ca22497…` alone: `spider_armed` 10, 0; `zombies3_iron` 10, 0; `zombies4_iron` 10, 7;
`skeleton_close` 10, 10; `cave_hall_unarmed` 6, 5; `hunt_enderman_iron` 10, 6; `enderman_angry` 4, 3;
`zombie_cave` 10, 10; `digin_zombie_3` 10, 8; `digin_zombie_6` 10, 10; `camped` 9, 3;
`rest_hurt_goto` 10, 10; `blaze_pack_pillbox` 9, 2; `nether_blaze_hunt` 9, 0 (rods in 7);
`nether_lava_pool` 10, 4: within what `03486fcf…` gave over its two batches above, but for `camped`
and `blaze_pack_pillbox` one death each, where it had none.

**The fortress again, and fire** (`probe_f.py` from (208, 70, 496) beside the spawner, three
cauldrons, on `2ca22497…`, first lab): fr1 to fr4 all died, at 4.5, 14.5, 4.1 and 1.9 min, holding at
most 1, 4, 3 and 0 rods (the probe had printed the count after the respawn; it now prints the most
held). Of their hurts 73 were FireTick and 12 Fire, against 21 blaze fireballs, 23 arrows (fr2) and a
few blaze blows and Wither: no change from the rate of the builds before (about a quarter with all
six). Then the same four with `effect <bot> fire_resistance` given by a command for the whole run
(a debug ceiling test, not something a bot can do): fr5 had 7 rods at 17.8 min, fr7 6 at 11.0 and fr8
6 at 4.5, alive; fr6 died at 3.4 min holding 4, struck by blazes (7 blows) and a wither skeleton. No
fireball hit any of them. Burning kills there first; then wither skeletons, arrows and blaze blows. Piglins barter a potion of fire resistance (3
minutes; drinkable or splash, each weight 8 of 469 in the server's `piglin_barter` table, so about one
in 29 gold ingots).

With potions in the pack (two drinkable, two splash, fire resistance for 3 minutes, as bartered),
taken by the hunt once a blaze is within 24 blocks and by the douse before anything else: on
`b5631375…` fr10 had 8 rods at 4.3 min (2 potions) and fr11 7 at 15.5 (4); fr12 died at 2.7 min to 21
skeleton arrows (1 potion, 1 rod); fr9 sat 9 minutes in holes at 7 health and got none: the potion
brought to the hotbar had taken the food's place, so it could not eat and with hunger 17 did not heal
(2cba5fd; fr15 ate four times after a potion). On `c7217fbd…` (2cba5fd's code) fr13 had 6 at 6.9 min (3 potions); fr14 (1.3 min, 3
held), fr15 (12.0 min, 5 held, 4 potions) and fr16 (2.8 min, 3 held) died: fr14 and fr15 of the Wither
in a hole their flee dug (21 Wither hurts and 11 blows by wither skeletons on fr15), fr16 struck by
blazes among six monsters. With potions, all six in 3 of 8, against 3 of 4 under the command's effect
and about a quarter with neither, not a difference these counts show; but deaths fell, 5 of 12
under the effect either way against about three in four from ef25 to fr4, and burning killed none.
The three that got all six took 2, 3 and 4 potions, about one for each 3 minutes at the fortress:
at one potion in about 29 gold ingots bartered, some 90 ingots a run.
Of the nine deaths from fr1 to fr16, six came holding 3 to 5 rods (fr2, fr3, fr6, fr14, fr15, fr16)
and three holding 0 or 1 (fr1, fr4, fr12), so most were lost with a part of the haul in the pack.
fr6 and fr16 died alike: each had dug in while fleeing beside the spawner 53 and 46 s before,
was sent again at 20 health, and among 4 to 7 blazes within 3 blocks fled without moving off its
cell (only jumping) while blazes struck every second, 20 to dead in 5 to 8 s.

Bots that went through portals they built by the Overworld's spawn came out in the Nether at
(5, 46, -2) and (-4, 39, 12) (ee15 and ee16, 2026-12-08). From (0, 64, 0) there, `locate` gives a
warped forest at (-96, 32, -32), 101 blocks off (the pearl probes' forest start is on its nylium), and
a fortress at (-288, 480), 559 blocks off. `locate` does not give the nearest: from (100, 15, 180) it gave a warped
forest at (4, 64, 84) and before that (12, 67, 76), about 84 and 77 blocks from (0, 0).

Lava pools with one drinkable potion of fire resistance in the pack (5 trials each, first lab):
`nether_lava_pool_potion` 5/5 alive on both `3206036c…` (2cba5fd) and `f783d235…` (the douse drinks no
potion in lava and a bot under the effect counts as burning there); `nether_lava_pool4_potion` (two
deep, 200 s) 0/5 on both, dead when the 3 minutes ran out: on `3206036c…` the reflexes let the bot be
once the effect was on, on `f783d235…` the douse tried to step out and found no ground beside it, as
without a potion. In both the potion was taken as the bot came down into the lava, before its feet
were in it.

The reflex set on `3206036c…` (2cba5fd), second lab, 10 trials (survived, unhurt): `spider_armed` 10,
1; `zombies3_iron` 10, 0; `cave_hall_unarmed` 4, 2; `enderman_angry` 2, 2; `camped` 9, 3;
`rest_hurt_goto` 10, 10; `blaze_pack_pillbox` 10, 2; `nether_blaze_hunt` 7, 1; `nether_lava_pool` 10,
4; `nether_piglin_gold` 10, 10. The two lower than on `2ca22497…` again, paired: `cave_hall_unarmed`
4 on `2ca22497…` and 7 on `3206036c…`, `nether_blaze_hunt` 10 and 9: chance.

From the walled pocket at (100, 70, 180), 135 blocks from the nearest warped forest, on `2ca22497…`
(second lab, three cauldrons): eg181 to eg184 all died on the way, prospecting for warped nylium, at
13.2, 10.0, 12.3 and 4.8 min: three among magma cubes (50 blows in all; eg181 climbed out of lava and
burned, eg183 burned fleeing them), eg182 fell to its death from 18 health after one (the prospect's
legs keep to the bot's height, y 75 there, and bridged 6 to 10 blocks a leg over open drops), eg184
under a ghast's fireballs. 0 of 4, as before.

The same pocket 55 blocks lower, at (100, 15, 180), on `f783d235…` (lab server): eg191 to eg194 all
lived 25 minutes and held no pearl. The legs at y 15 run through solid netherrack and the path digs
them: each bot broke some 1555 netherrack and wore out its diamond pickaxe. In eg191 the prospect ended
after 7.9 min with "no warped_nylium in sight after 8 legs of 32 blocks at y 15" (eight legs of 32 to
128 blocks, some 640 blocks dug, the first six east and south of a forest north-west); the hunt that
followed walked its search legs through the rock, saw an enderman 43 blocks off after 9 min more, and
five of its attacks there ended "target down" (the target dead or gone after a hit) with no pearl held
(lava all round: "let the enderman go, lava on the way" 20 times); then, its pickaxe gone, it dug in
under a ghast's fireballs and its attacks timed out. eg192 to eg194 never had nylium or an enderman in
sight. At y 15 the spiral's length, not the height, spent the pickaxe.

From a walled pocket at (5, 46, -2), where ee15's portal came out (`probe_g.py`, 25 minutes, three
cauldrons, no gold, first lab), on `f783d235…`: eg205 to eg208 all lived and ended with 2, 6, 0 and 12
pearls. The forest is at hand: eg205 and eg207 found warped nylium in sight at (3, 31, 14) and
(-25, 51, -8), and all four met endermen. The misses were attacks that "timed out" at 60 s each (13,
8, 12 and 6 a run; eg207 spent its last 15 minutes on them, 7 to 12 blocks from endermen it never hit;
one plan up to such a one had eight ascending steps) and endermen let go for the lava before them. On
`01925715…` (the chase below): eg209, eg210 and eg211 died at 1.9, 0.9 and 0.6 min with none, eg212
had 12 at 15.8 min. So 12 pearls in 1 of 4 before and 1 of 4 after, with no death before and three
after. eg209 died of a ghast's fireballs. eg210 went down into lava at (-8, 35, 22) two seconds into a
goto to (-11, 32, 26) that followed a kill (by the order of the job, the collect going for the drop,
some 15 blocks down); eg211 was in the lava at (-1, 31, 19) after nine attacks stopped by lava
ahead, the last at an enderman 3 blocks off. Whether the new chase had a part in it is not
known: it ran once in those three (eg210, on a climb that ended in a kill 12 s later). What killed
eg210 and eg211 once in was the climb out (below).

A hunt's chase that gets no nearer for 8 s now goes by the bot's own path. `hunt_ledge_pig` (a pig in a
pen five blocks up, 150 s): the pork in 0 of 5 trials on `f783d235…`, 3 of 5 on `99834b5d…` (the climb
ended 3.5 blocks off, under the pen), 10 of 10 on `90b4f5b3…` (it ends 2.5 off), 5 of 5 on
`01925715…` (a target that teleports starts the watch over). `hunt_search_cow` 5 of 5 on
all; `hunt_enderman_iron` a pearl in 5, 2 and 4 of 5 on `f783d235…`, `99834b5d…` and `01925715…` (the
misses on `99834b5d…` killed three or more and no pearl fell).

**A hunt in a hole with a crowd at its mouth.** The server log of fr6 (2026-12-10) shows what
killed it: dug in beside the spawner, sent again, 26 arrows with no clear shot, then "walking nearer"
broke its cap among 13 monsters. `nether_blaze_hole` repeats it: eight angry blazes round the mouth of
a capped shaft three deep, the hunt sent six times at 30 s, 180 s. Alive of 10, and rods in all:

| Build | Alive | Rods |
|---|---|---|
| `f783d235…` | 1 | 3 |
| `c208d689…` (out by a tunnel) | 5 | 6 |
| `8433d686…` (and closed in up to 144 cells, not 48: in its second tunnel the flee had taken the bot up through the roof) | 8 | 7 |
| `fb2ced20…` (and on the same way, not round in its own tunnels) | 9 | 7 |

(An earlier form of the case, the rock only 3 blocks round the shaft and the hunt sent every 15 s,
gave 3 alive of 10 on `f783d235…` and 3 on `8a259936…`, a flee that capped a shaft at once with blazes
at hand and did not start its path over for the same goal: no difference, not kept.)

At the fortress it made none: fr17 to fr22 on `fb2ced20…` (as fr1 to fr4: (208, 70, 496), three
cauldrons, no potions, second lab) had all six rods in 1 of 6 (fr18, 5.1 min); the other five died at
4.9, 5.4, 2.2, 1.6 and 6.4 min having held 3, 2, 0, 1 and 5. fr17 came out of a hole with a blaze 7
blocks off and nine monsters round it, wither skeletons and skeletons with them (the tunnel counted
only blazes then; it counts all monsters since, from `1b933bb2…`); fr19 withered and then was shot;
fr20 failed to cap its hole under three fireballs ("the bot is standing in that spot") with 11
monsters about; fr21 stood 45 s behind its shield while two threats became six, failed to cap its hole
the same way, and was struck down in it by blazes, the flee starting a path to the same place over
each half second as in fr6; fr22 died to zombie pigmen.

**Out of lava.** A douse that climbed out of lava ended "climbed out" at the top of a jump, stopped, and
the bot fell back in: eg211 five times over, a block from the shore. And in lava deeper than it stands
a simulated player sinks: over 60 ticks (`/kr debug rise*`, two blocks up in a pool six deep) 0.04
blocks a tick with no input or with jumps (a jump lifts it 0.8 off the floor), held level by
`simulateWorldMove` straight up at either speed, and up 0.04 a tick with 0.04 added to its vertical
velocity each tick, what the douse does now (DESIGN 8.1). Alive of 5:

| Case | `f783d235…` | `d189c0dd…` (ends on ground, shore up to 5 off) | `215a4c06…` (and swims up) |
|---|---|---|---|
| `nether_lava_hole` | 5 | 5 | 5 |
| `nether_lava_pool` | 5 | 5 | 5 |
| `nether_lava_pool4` (two deep, the shore 4 blocks off) | 0 | 0 | 5 |
| `nether_lava_pool6` (6 off) | 0 | 0 | 0 |

Six blocks is past what 20 health lasts at this pace (2 health each half second).

At the top of a hop over the lava the douse turned to a cauldron on the shore (three of ten sank on the way
there). `nether_lava_shore` (10 trials): `f783d235…` 0 alive, `215a4c06…` 7, `9617243d…` (no cauldron begun
while climbing out) 6, its four deaths under the top of a left-over cauldron two blocks over the lava that
it took for the shore. On `9617243d…` `nether_lava_hole` and `nether_lava_pool` 10 and 10;
`nether_lava_pool4` on `215a4c06…` 10 (0 of 5 on `f783d235…`).
With only a shore at most a block over the lava's top headed for (`1cc581b1…`, third lab):
`nether_lava_shore` 10, `nether_lava_hole`, `nether_lava_pool` and `nether_lava_pool4` 10 each,
`digin_zombie_3` and `camped` 10 each.

Lava let into the bot's own tunnel (`nether_lava_tunnel`, first lab, 10 trials; as eg202 died after pearls, standing
still in it, "no ground beside the fire to step onto"): 0 alive on `de445eb8…`, `3c29cc1f…` (a way back through
the lava) and `b0b71308…` (to a cell away from it): through lava a bot walked a block a second and the lava came
faster. On `f687987a…`, which puts blocks in the lava beside it and waits for the rest to run off (2 s): 10, 16 to
18 health left. `nether_lava_shore`, `nether_lava_pool`, `nether_lava_pool4`, `nether_lava_hole` and
`nether_burn_hall_carry` 10 each on it. (`3c29cc1f…`, `b0b71308…` and `f687987a…` also hold the two blaze
changes above, not in the repository; what is there builds `570f374b…`, not run on these.)

Pearls from the portal's place (`probe_g.py`, (5, 46, -2), `d076e881…`, second lab, 25 min): eg201 12 in 12.4 min,
no death; eg202 dead at 10.0 min with none, as above; eg203 stopped by hand at about 10.5 min, alive.

With the lava wall (`f687987a…`, first lab, 25 min): eg211 dead at 15.7 min with none: beside lava for an
angered enderman across it, hit from 16 to 9, in the lava, then burning, its three cauldrons used up; eg212 12
in 22.3 min and eg213 12 in 8.2 min, no death; eg214 dead at 4.5 min with none, among magma cubes (up to 18
monsters within 16 blocks) at (30, 32, 52), hit from 16 to dead in 8 s while it fled. eg215 dead at 2.5 min with
none, at (32, 32, 45), by a ghast's fireballs and then magma cubes; eg216 12 in 8.6 min, no death. Twelve in
3 of 6. Blows from magma cubes 62 in the first five, from endermen 29.

With up to four lives (`c1bc71ec…`, third lab; a dead bot is put back at (5, 46, -2) with a spare kit by command, goes
for what it dropped and takes the obtain up again): gl1 12 in 18.3 min and gl2 12 in 16.3 min, both in one life;
gl3 none in 43 min and five deaths (four in the Nether, at least three of them in the lava sea after endermen; it held
6 at most); gl4 12 in 16.3 min and gl5 12 in 11.7 min, in one life; gl6 12 in 17.0 min with one death (in the lava
at 100 s). Twelve in 5 of 6.

Stepping back from lava for an angered monster across it and waiting there (not kept; `f687987a…` before,
`77f905c6…` with it, second lab, 10 trials, alive): `nether_enderman_shore` 9, 9; `nether_enderman_moat` 10, 10;
`nether_enderman_ledge` 10, 10; `hunt_enderman_iron` 10 (job done in all), 10 (done in 6); `enderman_angry` 6, 6.
None of them makes a bot die as eg211 did.

Magma cubes fought rather than run from when there are many (counted like silverfish; not kept): five of any size
round the bot (`nether_magma_pack`, first lab, 10 trials, alive) 10 without (`570f374b…`, nine dug in at the end),
8 with (`a2f6e068…`).

**Beside the spawner, 2026-12-10 (all figures 10 trials unless said).** Reflex cases, alive,
`f783d235…` then `9617243d…` (a capped hole tried again when the bot is thrown up into it, the climb out
of lava; second lab): `spider_armed` 10, 10; `zombies3_iron` 10, 10; `zombies4_iron` 10, 10;
`skeleton_close` 10, 10; `cave_hall_unarmed` 6, 4; `hunt_enderman_iron` 10, 10; `enderman_angry` 4, 5;
`zombie_cave` 10, 10; `digin_zombie_3` 10, 9; `camped` 7, 10; `rest_hurt_goto` 10, 10;
`blaze_pack_pillbox` 8, 10; `nether_blaze_hunt` 9, 9; `nether_fire_pit` 10, 10; `nether_enderman_moat`
10, 9. On `9617243d…`, first lab: `nether_blaze_hole` 8 and then 10, `hunt_ledge_pig` the pork in 8.

`9f5c4dc2…` adds a limit on blocking fireballs (5 s, then 4 s without; fr20 and fr21 had spent 84 of 125 s
and 69 of 90 s of their lives blocking), a flee from 12 health rather than 8 with a blaze, zombie pigman or
wither skeleton about, and a fight begun with a wither skeleton that comes, before it hits. Against
`9617243d…`, first lab: `nether_wither` 6 alive against 7, rods in 2 trials against 3; `nether_blaze_hole`
10 against 10, rods in 1 against 3; `nether_blaze_hunt` 9 against 8, rods in 0 against 6 (it fled at 12 and
dug in; the case does not send the hunt again).

Fortress probes as fr17 to fr22 ((208, 70, 496), three cauldrons, no potions): on `9617243d…` fr23 and
fr24 died at 10.8 and 10.9 min to wither skeletons, having held 3 and 2. On `9f5c4dc2…`:

| Run | End | Rods held | Run | End | Rods held |
|---|---|---|---|---|---|
| fr31 | dead 4.1 min | 0 | fr41 | dead 4.1 min | 2 |
| fr32 | dead 12.4 | 5 | fr42 | dead 4.4 | 2 |
| fr33 | alive 12.0 | 6 | fr43 | dead 14.0 | 5 |
| fr34 | alive 20.1 | 3 | fr44 | alive 13.4 | 7 |
| fr35 | alive 16.0 | 6 | fr45 | dead 15.7 | 4 |
| fr36 | dead 1.5 | 3 | fr46 | dead 4.1 | 0 |

All six in 3 of 12, alive 4 of 12, against 1 of 6 on `fb2ced20…`: no difference these counts can show.
Burning was the most of five of the eight deaths (fr32, fr36, fr41, fr42, fr46). A cauldron did not help
there as the counts of "put the fire out in a cauldron" say: over 46 such douses nine took 4.9 s or more,
which is as long as the burn lasts by itself (1 health a second), and five more ended "still burning beside
the cauldron" after 5 s; the median is 1.6 s.

Fought from the dead end of a corridor one wide and two high (`nether_corridor`: three blazes in front, two
wither skeletons and a skeleton behind, the hunt sent again every 30 s, 150 s; third lab):

| Build | Alive | Rods |
|---|---|---|
| `9617243d…` | 8 | 8, in 6 trials |
| `c20d31ea…` (the hunt stays in and comes back to it) | 7 | 5, in 3 trials |
| `940ea1b4…` (and the fight reflex does not walk out) | 9 | 3, in 2 trials |

Bots in it were unhurt until they walked out. From the same dead end with a cauldron of water to stand in
(`nether_nest`, `abcde9cf…`) 10 alive, six unhurt, and one rod in all: the blazes drew off to 20 blocks and
the bow had no clear shot out of the corridor. Safe cover has so far always been cover without a shot.

**Why the cauldron did not put it out.** It was never in it: the hollow of a cauldron is 0.75 wide and a body
0.6, and a bot that walked to its middle at full speed went past it each time and stood on the rim, the feet
at the cauldron's top, until the fire had burned out. The fast douses were those that happened to drop in.
Cases that set a bot alight eight times a trial, 16 s apart (5 trials, 40 burns each; the hits of `Fire` and
`FireTick` a burn took, the same in all 40):

| Case: where the water is | `1cc581b1…` | `d186b166…` (slower the nearer the middle) | `688c1497…`, `dccc1708…` (a way that ends beside it; the roof over the rim broken) |
|---|---|---|---|
| `nether_burn_none` (nowhere) | 8 | | |
| `nether_burn_near` (2 blocks off) | 8 | 1 | 1 |
| `nether_burn_far` (6 off) | | 3 | |
| `nether_burn_step` (4 off, a block up) | | 8 | 3 |
| `nether_burn_hall` (3 off in a passage two high) | 8 | 8 | 2 |
| `nether_burn_carry` (in the pack) | | 2 | |
| `nether_burn_hall_carry` (in the pack, in the passage) | | | 2 |

Up the step and in the passage the path to within 1.5 blocks (from the eyes) of it dug into the ground
instead, and under a roof two high there is no jump over the rim.

With that fixed, at the fortress as fr31 to fr46 (`dccc1708…`, first and second lab):

| Run | End | Rods held | Run | End | Rods held |
|---|---|---|---|---|---|
| fr51 | alive 4.7 min | 6 | fr61 | dead 6.6 min | 0 |
| fr52 | dead 1.0 | 3 | fr62 | dead 12.3 | 1 |
| fr53 | dead 1.5 | 0 | fr63 | alive 20.1 | 5 |
| fr54 | dead 12.6 | 5 | fr64 | dead 3.7 | 3 |
| fr55 | alive 3.7 | 6 | fr65 | dead 9.4 | 1 |
| fr56 | alive 3.9 | 6 | fr66 | dead 12.1 | 2 |
| fr57 | dead 6.6 | 1 | fr67 | dead 5.3 | 4 |
| fr58 | dead 3.3 | 0 | fr68 | dead 16.0 | 4 |

Six in 3 of 16, dead 12 of 16: the working cauldron did not move it (3 of 12 on `9f5c4dc2…`). The last blow
in the eight read (fr57, fr58, fr62, fr64 to fr68) was a wither skeleton's in five, an arrow in two and
fire in one. Four dig-ins begun with a wither skeleton 5.6 to 7.4 blocks off were each lost to it: it
struck 1.0 to 1.5 s later, so it came at about 3.5 blocks a second, not the 2.6 a dig-in allows for.
Over fr31 to fr63 a bot that got to dig was safe (148 dig-ins, median 2.3 s, half a health lost each).

`1cc581b1…` against `dccc1708…`, 10 trials, alive and trials with a rod: `nether_wither` 8 (5) against
1 (1) on lab 3, and again on the first lab 7 (4) against 6 (3); `nether_blaze_hunt` 10 (7), 10 (9);
`nether_blaze_water` 10 (7), 10 (8); `nether_skel_resend` 8 (6), 9 (2). In the second `nether_wither` pair all
seven douses that took the body from a flee ended dead within 8 s: one left the hole it had just dug for a
cauldron outside, one stopped running with a wither skeleton in reach.

With a wither skeleton raced at 3.5 blocks a second and no flee dropped for a cauldron with a monster within 6
blocks, nor a hole left for one (`d076e881…` before, `de445eb8…` after, first lab, 10 trials, alive): `wither_low`
(one wither skeleton at a bot down to 9 health) 10, 10; `wither_low2` (two) 6, 10; `nether_wither` 4, 6;
`nether_blaze_hunt` 10, 9.

Going back for what it dropped (`kr recover`, `b3b68375…`, at the fortress, put back at the start with a spare
iron kit 30 s after each death): rl2 picked up 249 items 86 s after its first death and 331 after its second,
three and four rods among them, and died on the way to the third pile; 4 lives and 17.3 min, four rods held
at most. rl1 had 7 rods in its first life (10.1 min), rl3 6 (16.0 min). rl4 had 7 in its third life (17.7 min),
rl5 6 in its fourth (24.9 min), rl6 6 in its second (16.1 min; 275 of the 308 items it died with, 6 rods among
them). Six rods in 5 of 6, two of them without a death. The way back to the fortress is not in it: the bot is
put back by command.

Diamond armor or iron at the fortress (`3c29cc1f…`, second lab, one life, 20 min; stopped by hand after three and
two): diamond no six rods in 3 (dead at 10.8, 20.0 and 11.6 min with 3, 3 and 5 at most), iron 1 of 2 (6 at
13.8 min; dead at 13.5 min with 4). Too few to tell them apart.

A hunt with no blaze in sight looks for the spawner 64 blocks off and 49 up and down (it was 24 off and 16 up and
down, and then 64 off: `414c8182…`). `nether_spawner_up` (a spawner 10 blocks off and 20 up, third lab, 6 trials):
before (`aeb7dd21…`, 64 off) all six hunts ended at once with no blaze, after (`26a95c84…`) all six climbed to it and
waited there. At the fortress (`414c8182…`, as rl1 to rl6 above): six rods in 6 of 6 with lives, rm2 (4.7 min) and rm4
(6.6) without a death, rm3 (21.1), rm5 (17.5) in their second life and rm1 (17.2), rm6 (17.8) in their third. None of them walked to the
spawner for it (rm5 waited at it, from near), so the six do not show the change; in rm3 a hunt ended at y 53 with
the spawner at 70, which the 16 up missed.

Striking the blazes over the cap of a hole from inside it (a patch not kept; `nether_blaze_hole`): 3 and 2 of
10 alive (`0598fe26…`, `c5c02dfe…`), against 8 to 10 without.

A flee that holds its dig-in back for blazes at hand for 3 s at most, and a hunt that shoots at a blaze in sight
before a nearer one that is not (`de445eb8…` before, `3c29cc1f…` after, first lab, 10 trials, alive, rods in all):
`nether_blaze_hole` 8 (22 rods in 4 trials), 10 (1 in 1, six still dug in at the end); `nether_blaze_close` 10 (2),
10 (1); `nether_blaze_hunt` 8 (7), 9 (12).
Each alone (third lab, 10 trials, alive, rods in all; without either `570f374b…`, the hold-back `b91473f7…`, the
sight `1ca35926…`): `nether_blaze_hole` 8 (7), 9 (3), 10 (13); `nether_blaze_hunt` 10 (13), 9 (10), 10 (9). Attacks
that ended with no clear shot did not fall with the sight (150 such lines in 97 attacks without, 140 in 89 with).
Neither kept.

Standing in a cauldron to fight, in the open (`nether_wither`): `ed577a87…` 8 alive, rods in 1 trial, the
bots fleeing from four monsters before ever stepping into one; `e46943ee…`, where a cauldron carried made
no number of monsters too many, 1 alive: they fought wither skeletons hand to hand and died in 10 s. Not
kept.

Scenarios on lab 2 (a copy of the lab server), `03486fcf…` against `45168b2f…`, 10 trials each:
`portal_ledge`, `portal_lava`, `portal_tunnel`, `gather_edge`, `pillar_offcentre`, `shaft_goto`,
`swim_across`, `fill_pit`, `clear_pit`, `shelter_ledge`, `obtain_stone_pickaxe`: all 10/10 alive and
unhurt with the job done on both.

Out of a lava pool two deep (2026-12-09, scenarios `nether_lava_pool4` and `nether_lava_pool6`, the bot
dropped in its middle, the shore 4 and 6 blocks off, 10 trials each), 0/10 and 0/10 on each of three
escapes: `03486fcf…` (looks for ground within 2 cells: "no ground beside the fire to step onto", and
stays), `dd9f2af9…` (within 6 cells: heads for the right shore with jumps) and `81822445…` (the same,
moving with an upward component as the path job swims in water). None kept. On the last two the bots
burned from 20 to dead in about 5 s. In the 4-block pool they died at its floor (y 99.7, the ground to
climb onto at 101) against the shore's wall: they got there and not up it; in the 6-block pool they
died about 3 blocks out. The upward move did not lift the bot in lava as it does in water. These three
escapes do not get a bot out of such a pool. `nether_lava_pool`, `nether_lava_hole` and `portal_lava`
stayed at 10/10 on all three (unhurt 4, 8, 10 on `03486fcf…`; 2, 6, 10 on `81822445…`).

`hunt` (`kr hunt <bot> <type> <item> [count]`) and `obtain` planning a hunt for feathers, string,
pearls, blaze rods and meat, without an agent, in normal difficulty with the day held. The bot in
iron armor with an iron sword; the animals and monsters summoned. A scratch probe, not a tracked tool.

- On `e30de411…` at the world's spawn: the summoned animals were not found within 48 blocks (summoned
  at the bot's height beside it, likely into the hills), and the three attacks on cows 36 blocks off
  ended without a kill. At night skeletons shot the bot (bones dropped), an enderman took it from 18
  health to 5 and it dug in; a blaze rod came while the bot fled.
- On `ba7823a3…` (the platform for the animals was not built: the fill ran before its chunks were
  loaded, and the bot fell to y 103): 5 chickens killed with a hit each, 2 feathers in all, then
  `obtain arrow 8` hunted a chicken and crafted 8 arrows, and `obtain cooked_beef 3` smelted the
  beef. A skeleton after the bot and seeing it shot it ten times from 14.7 to 15.3 blocks while the
  observation counted no threat (archers counted from 14). The bot went at a blaze with the sword,
  was set on fire and shot from 13 health to dead.
- On `e66e6c80…` (blazes and ghasts shot when there is a bow; archers counted from 16; on a fenced
  grass field at y 120): 3 cows killed in 13 s (4 beef, 2 leather); 2 chickens in 82 s (one ran
  for 60 s first, and was left); `obtain arrow 8` crafted from those feathers; `obtain cooked_beef
  3` smelted; at midnight one spider in 73 s gave 4 string (the fight reflex took two others); the
  enderman, hit, teleported away and the hunt failed with none in range; the blaze was shot down in
  14 arrows but dropped no rod (half do not).
- On `80afa4ff…` (a hunt keeps after a hit enderman that is still angry): cows, `obtain arrow 8` and
  `obtain cooked_beef 3` as before; one chicken of four killed in 187 s (one ran for 60 s first), a
  spider gave 2 string; the summoned enderman was not within 48 blocks when the hunt began, so the
  wait for one coming back was not tried; the blaze shot down in 23 arrows, no rod.

Archers counted from 16 blocks instead of 14 (10 trials each; `skeleton_far_iron`: iron armor and
sword, a skeleton 15 blocks off made to target the bot):

| Case | `868b09c2…` (14, the build before) | `1107a1a5…` (16) |
|---|---|---|
| `skeleton_far_iron` | survived 10/10, hurt in all, end health 8 to 20 (median 19) | survived 10/10, hurt in all, end health 15 to 20 (median 20) |
| `skeleton_unarmed` | survived 10/10, all dug in at 18 | the same |
| `skeleton_close` | survived 10/10, all dug in at 18 | the same |
| `pack_unarmed` | survived 10/10, all dug in, unhurt 8 | survived 10/10, all dug in, unhurt 4 (end health 15 to 20) |
| `zombies3_iron` | survived 10/10, dug in 2, end health 11 to 20 | survived 10/10, dug in 0, end health 14 to 18 |

At 20 trials `pack_unarmed` (unarmed, a skeleton 9 blocks off and two zombies) was 20/20 on `868b09c2…`
(14) with 19 dug in and 14 unhurt, and 19/20 on `18cb53f6…` (16 for every bot) with one dead and one at
4. So far archers count from 16 only for an armed bot, which goes for them; an unarmed one runs, and
counting a far one only keeps it in the open. On that build, `5eca3e59…` (10 trials; 20 for
`pack_unarmed`; `creeper_pack_stone`: a stone sword, no armor, two zombies beside the bot and a
creeper 6 blocks off, all after it, as two bots died in caves):

| Case | `868b09c2…` | `5eca3e59…` |
|---|---|---|
| `pack_unarmed` (20) | survived 20/20, dug in 19, unhurt 14 | survived 20/20, dug in 17, unhurt 14, two out in the open at 1 and 7 |
| `skeleton_far_iron` | survived 10/10, unhurt 1, end health 7 to 20 (median 16) | survived 10/10, unhurt 2, end health 7 to 20 (median 20) |
| `creeper_pack_stone` | survived 10/10, dug in 9, end health 14 to 20 | survived 9/10, dug in 7, one dead |

Neither of the last two builds changes anything for an unarmed bot or a case without an archer, so
the one death in each of `pack_unarmed` (on `18cb53f6…`) and `creeper_pack_stone` is within what the
same case does run to run.

## 2026-12-08: following eyes of ender into the End (task H)

Nobody watched; from the server log and the decision log, in the template world (`karakuri-spike`).
`locate structure stronghold` was the oracle only: "1714, (y?), -2558 (3079 blocks away)".

**The stronghold.** A bot taken there with resistance (`tp`, then down through the ground) and
`find_blocks` at each height found stone bricks from y 44 down to y -2. The twelve
`end_portal_frame` blocks of the portal room were at y 13, round (1710, -2540), 17 blocks from
`locate`'s point. From y 30 up they were out of the search's reach; from y 15 and y 0 all twelve were
in sight.

**The eye.** `throw_eye` (`429e3db`, `6d00f880…`): thrown at the spawn, the eye flew 12 blocks toward
heading 34 (dir 0.556, -0.831), the same from 8 blocks on and from 300 blocks along the line; the
bearing to `locate`'s point is 33.8 from all three. One of three throws came back as an item and was
picked up, two shattered. The first throw's pick-up was a collect of every item around, and it walked
off and dug 12 blocks down after stone and dirt (`db35bf7` picks up only what lies under where the eye
stopped).

**A long walk.** A `goto` 300 blocks along the line took 262 s and 21 replans, most of it swimming
(the line crosses water near the spawn); the chunks ahead loaded as it went. It failed at the very end
only because its goal was a cell in the air.

**Into the End.** `find_stronghold`, `fill_portal` and `enter_portal` from the console, the bot put
down 500 blocks short of the stronghold on the line from the spawn with 20 eyes, iron armor and tools,
in peaceful with the time held at day:
- `763b5916…`: the first eye flew toward heading 34; the lines crossed at (1712, -2557) after the
  second throw, 279 blocks off, and at (1712, -2556) after the third and fourth, 145 and 55 blocks
  off. At the crossing it dug down and saw the 12 frames from y 26; 4.8 minutes, 790 blocks walked,
  3 eyes lost. `fill_portal` then failed: the frames were 22 blocks off and it looked only 16 around.
- `1462d60b…` (the job walks to the frames): the same crossing, the bot by the frames. `fill_portal`
  approached one and stopped: its reach check (4 blocks to the top of the frame) and the approach's
  disagreed, and it counted 40 walks in 2 s.
- `a3358c63…` (the reach measured as other jobs do): 4 eyes went in, then 24 uses 2 ticks apart did
  nothing, and all 8 frames left were given up on within 3 s.
- `a9f80597…` (8 ticks between uses, a frame that did not take tried again from beside it): all 12
  eyes in (no frame had one), "the portal is open", and `enter_portal` took the bot to the End's
  platform at (100, 50, 0).

**In normal difficulty** (`dragon_run.py --no-agent --stronghold 500`, `a9f80597…`, run sn1): the
lines crossed at (1714, -2559), (1713, -2558) twice; at the crossing after 4 throws it dug down, and
at y 29, in the stronghold's halls, eight zombies and a skeleton were within 25 blocks, three zombies
after it within 12. In diamond armor with a diamond sword it ran from the three (`outnumbered`), dug
in, and the job stopped. `fill_portal` from the hole put all 12 eyes in. `enter_portal` set off from
beside the frames; silverfish from the room's spawner hurt it, and with three in reach it ran
(`outnumbered`), dug in and stopped, and the bot never got to the End. (The driver then waited 45
minutes for a dragon job that had failed before it began to read the log: fixed in `24b654d`.)

On `95f896e4…` (armored bots flee from six, `aaf0c40`; runs sm1, sm2, no agent), both found the room
after 4 throws:
- sm1: a creeper in the halls, kept from the bot and never reaching it, turned the creeper reflex on
  13 times in 2 minutes, the walk to the frames turning back each time (`after`, not `sees`, so the
  flee let go at once). The walk gave up 31.5 blocks off, `find_stronghold` still said done, and
  `fill_portal` found no frame within 32.
- sm2: `fill_portal` put 12 eyes in. `enter_portal` walked onto the frame's rim (y 13.8) with its
  middle over the portal's cell, took that for being in it, and waited until it timed out at 90 s:
  the portal block is 0.75 high, and the bot never touched it.

On `d9a273e0…` (the fixes below; runs sc1, sc2, no agent):
- sc1: digging down at the crossing at night, at y 32 in the halls among a creeper, zombies and
  skeletons, it fled, came down to 10 health and dug in; the job stopped. Sent again, it threw an eye
  underground beside the room and walked 8 legs along its line to nowhere (`c0a67bd` now looks for
  the frames before the first throw); `fill_portal` found none within 48. Never in the End.
- sc2: **the whole way**. 4 throws, the room, 12 eyes in, through to the End, the dragon dead in 49
  arrows (17.7 minutes from the start), and back to the Overworld; lowest health 11, no death.

**With an agent** (`1b843091…`: the fixes and `c0a67bd`; prompt `tools/dragon_prompt.txt`, 500 blocks
short, normal difficulty; runs sd1, sd2): both passed. Each carved the pumpkin, called
`find_stronghold` (4 throws, about 800 blocks) and was stopped by a dig-in in the halls on the way
down.
- sd1: three skeletons, a zombie and a zombie villager 8 to 10 blocks off, behind the halls' walls,
  counted as four threats and the bot ran at full health, twice (`find_stronghold`, then
  `fill_portal`). The agent turned the reflexes off, filled the portal, went through and turned them
  on again in the End: the dragon dead in 53 arrows, 17.3 minutes from the start, back home, lowest
  health 8. Its report: the flee kept the jobs from ever finishing among the monsters, the sword had
  left the hotbar (eyes brought up in its place), the pickaxe broke unannounced, and the tool said
  the frames come with eyes in (all 12 were empty).
- sd2: in its own 1x1 shaft at y 33, a creeper 1 to 2 blocks off in the hall it had opened into; the
  creeper's sight of the bot came and went, so the flee began and ended every 7 ticks for 13 s, until
  the creeper blew: 20 health to 2 in diamond armor. The bot dug in; the agent fed it back to 20 and
  sent `find_stronghold` again, which found the room at once (0 more throws). 12 eyes in, the End,
  the dragon dead in 33 arrows, 15.3 minutes from the start, home at night; lowest health 2. Its
  report asked for a warning when a job's bot is low (it learned of the 2 from `bot_status`).

What followed, each a commit: a monster that shoots counts from farther than melee reach only when
it sees the bot (`ce1d1df`); bringing an item to the hotbar never takes the weapon's slot
(`aa7af4d`); a creeper within 2.5 blocks counts seen or not, and the flee hits it (`5fd99cb`); a
`job_note` for any job when its bot is down to 8 health (`0ee1fb8`).

| Case (10 trials) | `1b843091…` | `6d1162c9…` |
|---|---|---|
| `creeper_shaft` (a bot with a diamond sword, no armor, in a 1x1 shaft open to a hall beside its feet, a creeper in the hall) | dead 10/10 | survived 10/10, unhurt |
| `creeper` | survived 10/10, unhurt, all dug in | the same |
| `skeleton_unarmed` | survived 10/10, end health 18, all dug in | the same |
| `skeleton_close` | survived 10/10, end health 18, all dug in | the same |
| `pack_unarmed` | survived 10/10, dug in 8, unhurt 6 | survived 10/10, dug in 9, unhurt 9 |
| `zombies3_iron` | survived 10/10, dug in 0, end health 14 to 20 | survived 10/10, dug in 1, end health 13 to 18 |

**With an agent on `6d1162c9…`** (runs sf1, sf2): both passed, the reflexes on throughout.
- sf1: dug in once on the way down, among two zombies, a skeleton and a spider within 7 blocks (a
  creeper's blast there cost nothing in diamond armor); `find_stronghold` sent again found the room
  at once. The dragon dead in 53 arrows, 18.9 minutes from the start, home; lowest health 9. Its
  report: 78 cobblestone and 67 dirt below the hotbar and `placeable` 0, the hotbar full of shears,
  seeds and the bow.
- sf2: dug in on the way down; `find_stronghold` sent again from y 30, 17 blocks over the frames and
  out of the search's reach, threw an eye and walked 200 blocks back along a new line, where night
  and its monsters stopped it twice more (one `job_note` said the bot was down to 8 health, from an
  arrow). The agent walked back with `goto`, down to y 10 by hand, then `fill_portal`: the dragon
  dead in 33 arrows, 21.4 minutes from the start, home; lowest health 8, 15 jobs. Its report: the
  search forgets the crossing when sent again, and a bot dug in at 8 health with hunger 15 did not
  heal (health comes back only from 18) until the agent fed it.

Since then: a search sent again goes back to where its lines crossed, and looks for the frames 20
blocks lower too (`9f40f27`); a path brings blocks up to the hotbar when there are none there, and
bringing an item up never takes the slot of a tool, a weapon or the bow (`8bf7a00`).
Below 14 health, under 18 hunger and with nothing in reach, the bot eats until 18, except in a job
that eats for itself, the dragon fight (`e42c01f`).

Now below 18 health: na2 (above) had tunnelled for 14 minutes at 14, with hunger 17 and less. Third lab, 20 trials, `d83e5e8c…` and
`339360a9…`: `heal_hungry` 20 and 20 alive, `nether_pillars` 16 and 20 (a rod in 5 and 5), `nether_blaze_hunt` 20 and 20 (a rod in 20 and 19).

| Case (10 trials) | `6d1162c9…` | `3d972385…` |
|---|---|---|
| `heal_hungry` (8 health, hunger drained, 8 cooked beef, nothing around, 60 s) | end health 8 in all | end health 19 in all |
| `zombie_unarmed` | survived 10/10, end health 18, all dug in | survived 10/10, 9 dug in at 18, one out at 15 |
| `camped` | survived 10/10, dug in 10, unhurt 4 | survived 10/10, dug in 6, unhurt 5 |
| `gather_pack_tool`, `shaft_goto`, `pillar_offcentre`, `craft_in_hole`, `obtain_iron_pickaxe` | done 10/10 each, unhurt | the same |

**Without an agent on `3d972385…`** (runs sh1, sh2): both the whole way with no dig-in. 4 throws
each, the room found and walked to, 12 eyes in, the End, the dragon dead in 39 and 30 arrows, home
(at night); 11.8 and 11.4 minutes from the start, lowest health 15 and 12.

**With an agent on `3d972385…`** (runs si1, si2): both passed with no dig-in and no death; the
agents called `obtain`, `find_stronghold`, `fill_portal`, `enter_portal`, `fight_dragon` and
`enter_portal` once each (28 to 42 tool calls, most of them `wait_for_event`). The lines crossed 1 to
2 blocks from `locate`'s point after 4 throws, the room found 56 blocks down, 12 eyes in. The dragon
dead in 52 and 29 arrows, the two caged crystals left; 15.7 and 12.2 minutes from the start, lowest
health 12 and 14, home at night. Their reports: whether the carved pumpkin was worn cannot be told
from the result (both asked for a field), `fight_dragon`'s description does not say it walks from
the arrival platform to the island, eyes lost in the search are not reported as they go, and
nothing takes the bot out of the open when it comes home at night.

**Without an agent on `5eca3e59…`** (runs sx1, sx2, archers counted from 16 for an armed bot): both
the whole way, 4 throws each, the room found, 12 eyes in, the End, the dragon dead (50 arrows in
sx2), home at night; 12.8 and 14.5 minutes, no death. sx2 fell to 2 health in the dragon fight from
three hits of the breath in a row (8, 5, 2), then fled and healed; sx1's lowest was 19.

**Scenarios for it** (10 trials each, iron armor and an iron sword, the monsters already after the
bot; `creeper_corridor`: a goto through a 1-wide corridor past a creeper penned in a pit beside it):

| Case | `a9f80597…` | `95f896e4…` (flee from six) | `d9a273e0…` (flee from four; paths 4 blocks from creepers) |
|---|---|---|---|
| `zombies3_iron` | survived 10/10, dug in 8 | survived 10/10, dug in 0, end health 14 to 20 | survived 10/10, dug in 1, end health 9 to 18 |
| `zombies4_iron` | | | survived 10/10, dug in 10, 9 unhurt |
| `zombies5_iron` | survived 10/10, dug in 8 | survived 10/10, dug in 8, end health 9 to 13 | |
| `silverfish_iron` | | | (on `5f1d7d69…`, the same rule for them) survived 10/10, dug in 0, end health 20 |
| `creeper_corridor` | | | goal reached 10/10 in 5.5 to 5.8 s, unhurt |

On `5f1d7d69…`, `zombies4_iron` and `zombies5_iron` (flee from six) ended in a hole 17 times of 20
after fighting down to 10 to 14 health: fighting four or five only spends health before the dig-in,
so an armored bot now fights three and runs from four. `creeper_corridor` on `5f1d7d69…`, where a
creeper within 5.5 blocks of the bot when the path was planned was left out of it (the bot starts
5.1 off), still had all 10 gotos running at 90 s, the creeper reflex on and off as in sm1.

## 2026-12-07: the dragon killed from its prepared start (task I)

Nobody watched from a client: everything here is from the server log and the decision log. Each
trial: the world reset to the template (an End never entered), a ticking area of 4 chunks' radius
over the End's middle (`tickingarea add circle 0 64 0 4`), a bot given diamond armor, a diamond
sword, a bow, 192 arrows, an iron pickaxe, 32 cooked beef and 64 cobblestone (from `1169a537…` on
also a carved pumpkin) and put on the island 30 blocks east of the middle; then `kr dragon` and,
once it was done, `kr enter` from the console, or an agent with `tools/dragon_run.py`. This is the
prepared start only: the bot is already in the End in diamond gear.

**The End.** Every fresh End loaded this way had a crystal on each of its ten pillars (Spike 1's
two had none; see SPIKE-1.md). Two are in cages: the crystal on bedrock on the pillar's top, iron
bars two blocks out on every side for three blocks up and a full layer over that. The dragon sat on
the portal in the middle for 5 to 50 s at a time, every 20 to 50 s. Its breath leaves clouds
that hurt 3 a hit through diamond armor, twice a second where two overlap, up to about 3.5 blocks
above and below a cloud.

**Through a portal.** On `8ceb26e8…`, twice from a reset world, a bot walked into a 3x3 floor of
`end_portal` set by command in the Overworld and came out on the End's obsidian platform at
(100,50,0). From there `testfor` found two crystals and no dragon, again 20 s later; with a ticking
area over the middle added then, all ten crystals and the dragon. With the ticking area, `kr dragon`
from the platform pillared out of it, shot crystals from the island and fought the dragon as from
the prepared start (4 minutes watched, the dragon from 200 to 138). Without one, the fight failed at
once: "no dragon within 160 blocks". The server's `tick-distance` is 4 chunks, so this is most
likely the game loading only what is near a player.

From there on with no ticking area (`dragon_run.py --overworld`: the bot starts beside the portal
with a pumpkin and two iron ingots in place of the carved pumpkin):
- `1a1faa3f…` (the fight walks toward the middle when no dragon is in sight): 8 of 8 passed, 4 from
  the console (`kr obtain carved_pumpkin`, `kr enter`, `kr dragon`, `kr enter`) and 4 with an agent.
  Every bot made shears from the ingots and carved the pumpkin, and bridged off the platform with 7
  to 21 cobblestone. But each saw only the 4 crystals on its side, shot 3, called the crystals done
  with one in a cage and fought a dragon that healed from the other six. One agent's fight got no hit
  in its last three sits while the dragon went from 109 back to 155; the agent stopped it, and the
  fight it started again, nearer the middle, saw 7 more crystals and shot 5.
- `cf4dc514…` (before the crystals are done, a look from 12 blocks off the middle): 6 of 6 passed,
  4 from the console and 2 with an agent. Every fight shot all eight open crystals and left only the
  two caged ones. Two prepared starts on the same build passed as well.
- `4087ca75…` (the job's notes from a start's own wait come back with it): 4 of 4 with an agent. All four
  agents followed the crystals going down; three read "1 left in sight" followed by "6 left in sight" as the
  fight going backwards (since `86c46e1` a note says when more come into sight). One used the `now` of an
  empty wait to see the flee reflex holding the bot.
- `c15bdc66…` (a sit with no hit says why; a note when more crystals come into sight): 4 of 4 with an
  agent in iron armor with an iron sword and 64 arrows. Of 32 sits, 6 got no hit: the notes gave the breath
  ("no place by it out of its breath") for 4 and the bot still on its way for 2. Agents still asked for one
  count of all ten crystals, and one asked for the bot to come in behind the dragon once the breath is gone.
- `0edc48ab…`: 1 of 2 from the console. The other bot died in the crystal phase with the dragon at 200:
  down to 10 to 12 health from the dragon's strikes and breath, it set off past the middle for its next
  crystal's place while the dragon was there, and two breath hits took it from 8 to 0 at (10,64,-5).
- `6cf95876…` (below 12 health in the crystal phase, the bot stops walking to the next crystal, goes out
  to 32 blocks from the middle and waits for 16): 6 of 6 from the console. No bot got that low before
  the crystals were done, so the wait was not seen; the lowest, 4, was from the breath while the dragon sat.
- `eaef5aee…` (the wait given up after a minute), forced from the console: at the first crystal down, the
  chestplate and leggings taken off for `damage <bot> 11` and put back. With food, the bot waited at 10
  health ("the bot waits at 10 health to get back to 16 before the next crystal"), took up the crystals 23 s
  later, and killed the dragon. With its food cleared and its hunger drained to 0 first, it waited at 9 while
  starving down to 1, gave up after the minute ("health did not come back in a minute (1, hunger 0), on with
  the crystals"), shot 5 more and died to the dragon at 1 health.

**Arrows.** The first ticks of each arrow matched `core/Ballistics.h` (drag 0.99, gravity 0.05,
2.96 to 3.02 blocks a tick at launch).
- Low arcs hit: crystals 20 to 45 blocks off went down with 1 to 4 arrows.
- Misses: of the eight open crystals, 1 to 5 per fight were given up on after two volleys of six.
  Of those followed, some went where the model said and hit the pillar's side 2.3 blocks under the
  crystal, because the modelled arc passed only a tenth of a block over the pillar's edge (in one
  case the arrow reached the crystal's height at its distance to 0.1 block), and a second volley
  from the same place went where the first did. Others left at pitches matching a point about two
  blocks over the crystal (41.4 degrees for 39.0, 47.1 for 43.7). Both are changed since
  (`97f7201`, `aa57eeb`), not yet seen.
- On high arcs, at 71 degrees arrows came down 8 to 12 blocks beyond the crystal and at 80 two
  blocks short on the pillar's top; at 46 degrees, with the release allowing the head 3.6 degrees
  off the aim (now 1), four passed 4.5 blocks from it. Low arcs are preferred.
- Caged crystals: every arrow of a high arc stopped on the cage's top.
- The sitting dragon: ten arrows passed within 0.8 of the middle of its head's box and fell beside
  it, its health at 200 throughout (`a0557f9c…`). Arrows into the flying dragon hurt it (200 to
  195).

**The sword.** On the sitting dragon a diamond sword mostly took 3 a hit, on the head, the neck,
the body or the tail alike; now and then much more (in one sit, 52 in four hits; why is not
known). Standing under its head, a bot lost 15 health to the breath in 2.5 s and died
(`393b29ee…`); from behind it the breath mostly did not reach it, but a walk to a place beside it
went straight through two clouds by its head and took a bot from 18 to 3 in 2 s (`4f8b9649…`;
places in or through a cloud are skipped since `6674d00`, not yet seen).

**Cages.** With the bars facing the middle broken from a column of cobblestone beside the pillar,
the crystal was shot through the hole from the ground. Up on the column, the dragon flying past
knocked a bot off twice (17 blocks down, dead; `7764bc06…`, `beef650b…`) and its breath lying on
the cage's top killed one (`beef650b…`). Since `53dba6e0…` cages are left unless asked; the walls
round the column built when one is opened have not been tried.

**Endermen.** Angry endermen were counted as threats whoever they were after: in one fight the bot
fled from 3 to 8 of them through whole sits (the dragon at 199 after 25 min, `3a9acab5…`). On
`4f8b9649…` the fight logged how many there were: 1 to 4 angry within 32 blocks, none after the
bot, in almost every count; those after the bot are the only ones counted now. Some still came
after it (hits of about 2 through diamond armor, down to 7 health once while it fought two). From
`1ef970a3…` to `8192b106…` they were the main damage: 4 to 51 enderman hits in each of 19 fights,
and two bots died mostly to them. In iron armor or better an angry one is already fought rather
than fled at any health; also not counting them toward being outnumbered and standing to fight them
at low health (`3dcaa4d`, on `8192b106…`) did worse in a scenario of three angry endermen against a
bot in diamond with a diamond sword (`endermen3_diamond`: 5 of 10 alive, against 10 of 10 running
on `6c111833…`) and was reverted. Under a carved pumpkin (worn from the start by the run on
`1169a537…`, put on by the fight itself since `de2ce91`): no enderman hit in 39 of 41 fights
(`1169a537…`, `d519c817…`, `7789a6e3…`, `fd9babc5…`, `b596602c…`). In the other two, both with an
agent, an enderman was angry before the agent started the fight: one hit the bot twice from 1.3 s
after the pumpkin went on; the other (`b596602c…`) once 1.6 s before the fight began and once after
the pumpkin, while the dragon hit it too, from 20 to 8 health in 7 s. Without one on `7789a6e3…`: 3 to 16
enderman hits in each of 6 fights, and one bot died to them (14 hits). One agent on `d519c817…` saw the helmet back on after the
kill; another cancelled the fight under the pumpkin, and the fight it started again did not put the
helmet back. Since `26903d4` it puts any helmet back: on `8ceb26e8…` a fight stopped from the console
40 s in, under the pumpkin, and started again ended with the helmet on and the pumpkin in the
inventory (once).

**The breath, run from the wrong way.** On `6c111833…` and before, a bot fleeing a cloud took the
way with the least cloud, often toward the dragon or across the portal; the breath lies away from
the dragon's body and its knockback pushes that way, and bots died going back into it. Since
`c232b6a` the escape runs away from a dragon within 24 blocks; on `1169a537…` one bot still died in
the portal's basin, caught against its rim and pillar, and since `8910268` the escape does not
cross the basin. No death to the breath in the 9 fights on `d519c817…`.

**Clouds away from the portal.** On `7789a6e3…` two of six bots with an agent died in clouds 25
and 50 blocks from the portal, where the sitting dragon's breath does not lie, so most likely left
by its fireballs (none was logged flying at them); one after 30 s, one with the dragon at 6 health.
Every cloud logged had a radius of 6 (34 of them), and the bot ran 4 blocks from where a fireball
would land. In the clouds both went about a block a second with a new way picked every second, 3 a
hit, one held at the same x for 3 s, one drifting the other way from where it was headed, and no
dragon within 24 blocks of either at the start (the escape kept away from a dragon only within 24).
Six bots were also hurt with their feet 4.3 to 4.5 blocks under a cloud, where a cloud was counted
to reach 4; one of the two deaths came that way. Since `22cdc7c` the bot runs 7 blocks from a
fireball's landing and a cloud counts from 5 blocks over the feet; since `875c75c` it keeps away from
the dragon at any distance, drops a way that took it less than 2 blocks in a second, and jumps a
step as it comes to it. On `b596602c…` (both) no bot died in 12 fights, but the breath did not hurt
less: 45 breath hits in 12 fights (0 to 9 each), against 41 in the last 12 on `7789a6e3…` (0 to
9). What changed is how long it lasted: the longest run of breath hits 25 ticks apart or less was 3
in one fight and 2 or fewer in the rest, against 5 and 4 (the two deaths) on `7789a6e3…`; the
slowest second of a flee from a cloud was 1.6 blocks or less in 6 fights, against 7 of 12, and
the slowest of all was 0.2 (against 0.6): the stalls in a cloud are not seen to be fewer. Twelve
fights cannot tell either from luck.

**Crystals, to and fro.** On `1169a537…` and `d519c817…` the first crystal went down in about 15 s
and the second 3 to 27 minutes later in all 13 fights; the rest followed within 2 minutes. The bot
walked between two shooting places, (6,63,-16) and (22,64,-5), every 7.5 s: the nearest crystal was
picked anew each tick, and walking to one's place brought the other nearer. Meanwhile the bot fled
clouds every few seconds, and the fights took 6 to 35 minutes, most of it this walk. Three agents
saw the fight stall; two shot crystals by hand to get it going. Since `ce1d07c` it keeps one
crystal until it is down or given up: on `7789a6e3…` no gap between two crystals was over 0.5 min
in 9 fights, and the dragon died in 4.8 to 9.3 minutes.

**The dragon as a monster.** It was counted as one: hit by it, the fight reflex chased it until it
got away, 13 times in one fight (`53dba6e0…`). The reflexes leave it to the fight since `a54e1c2`.

**The exit portal.** It formed some seconds after the dragon died. Twice the bot was 20 blocks off
and found no portal within 16, once it looked before the portal formed (`53dba6e0…`,
`3a9acab5…`); with the walk to the middle and the wait (`be6c71c`) it went through at once in the
three runs of `4f8b9649…` and two of `1ef970a3…`. For the first agent (`5d8d92bf…`) a cloud left on
the portal's rim sent the bot running each time it stepped up, and `enter_portal` failed twice
until the agent walked it to the far side; the place beside the portal now has to be clear of
clouds, or the job waits (`6459420`, not yet seen).

**A flee stuck in a hole.** In one agent run (`1ef970a3…`) a cloud-only flee dug in beside the
breath, the dig failed, and the bot stood in the hole under a cloud's edge for 150 s, unhurt,
while the dragon healed from 46 to 173: with no straight way out of the cloud the escape cancelled
the flee's path every tick. Fixed by `ad303df` and `237fc8c` (no dig-in with only clouds to run
from), not yet seen; on `4f8b9649…` a cloud-only flee had dug in twice in one fight.

**Runs without an agent** (wall-clock minutes from `kr dragon`; "missed": open crystals left
standing besides the two caged):

| DLL | result | arrows | lowest health | missed |
|---|---|---|---|---|
| `029f9e88…` | crystals killed by command first: the dragon dead in 3.1 min | 10 | | |
| `952feda6…` | 6 of 10 crystals, then stopped by a dig-in after 6.4 min, the dragon at 200 | | | |
| `283b0e9d…` | the dragon dead in 12.7 min (a cage opened) | 45 | | |
| `7764bc06…` | died: knocked off a cage's column | | | |
| `beef650b…` | timed out with 4 crystals left; twice died at a cage | | | |
| `53dba6e0…` | the dragon dead in 21.4 min, exit portal not found | 71 | 3 | 1 |
| `53dba6e0…` | died at 23.4 min, the dragon at 21 (breath to 1, then a fall) | | 0 | 1 |
| `3a9acab5…` | the dragon dead in 5.9 min, exit portal not formed yet | 38 | 14 | 1 |
| `3a9acab5…` | stopped after 25 min, the dragon at 199 (fleeing from endermen) | | | 0 |
| `4f8b9649…` | the dragon dead in 6.9 min, through the exit portal | 72 | 3 | 3 |
| `4f8b9649…` | the dragon dead in 7.7 min, through the exit portal | 57 | 7 | 2 |
| `4f8b9649…` | the dragon dead in 14.2 min, through the exit portal | 91 | 7 | 5 |
| `6c111833…` | 5 of 6 died (9 to 33 enderman hits in each); one: the dragon dead in 27.7 min, through the portal | 40 | 1 | 0 |
| `8192b106…` | the dragon dead in 8.8, 12.0 and 8.8 min, through the portal | 36, 33, 38 | 3, 3, 7 | 0 |
| `8192b106…` | 2 died to endermen; 1 stopped after 45 min (29 sits, 7 with no hit) | | | |
| `1169a537…`, pumpkin | the dragon dead in 22.2, 34.9 and 22.2 min, through the portal | 48, 42, 63 | 4, 7, 6 | 0 |
| `1169a537…`, pumpkin | died in the portal's basin (breath) | | 0 | |
| `d519c817…` | 6 of 6: the dragon dead in 16.3, 15.3, 20.1, 23.3, 6.3 and 23.2 min, through the portal | 34 to 51 | 5 to 14 | 0 |
| `7789a6e3…` | 6 of 6: the dragon dead in 5.6, 7.8, 4.8, 7.9, 9.3 and 7.5 min, through the portal | 35 to 47 | 7 to 15 | 0 |
| `7789a6e3…`, no pumpkin | 5 of 6: the dragon dead in 7.3, 4.2, 13.9, 7.6 and 5.0 min, through the portal; one died to endermen (14 hits) | 23 to 72 | 10 to 15 | 0 |
| `b596602c…` | 6 of 6: the dragon dead in 5.2, 4.6, 7.7, 13.8, 5.9 and 7.3 min, through the portal | 36 to 49 | 10 to 19 | 0 |
| `8ceb26e8…`, iron armor and sword, 64 arrows | 6 of 6: the dragon dead in 4.8, 8.5, 4.9, 8.1, 5.8 and 7.6 min, through the portal; 9 to 17 sits a fight (with diamond 3 to 10) | 30 to 56 | 3 to 14 | 0 |
| `1a1faa3f…`, from the Overworld (no ticking area) | 4 of 4: the dragon dead in 3.8, 7.9, 15.6 and 16.9 min from the spawn, through the portal; 6 crystals never seen | 18, 41, 67, 87 | 14, 8, 3, 9 | 0 |
| `cf4dc514…`, from the Overworld (no ticking area) | 4 of 4: the dragon dead in 10.7, 9.5, 7.6 and 14.0 min from the spawn, through the portal; all eight open crystals down | 53, 44, 44, 65 | 10, 14, 18, 8 | 0 |
| `cf4dc514…` | 2 of 2: the dragon dead in 6.4 and 16.5 min, through the portal | 30, 80 | 14, 9 | 0 |
| `0edc48ab…`, from the Overworld | 1 of 2: the dragon dead in 5.3 min, through the portal; one died in the crystal phase (see above) | 34 | 13, 0 | |
| `6cf95876…`, from the Overworld | 6 of 6: the dragon dead in 5.8, 6.3, 15.0, 10.9, 5.9 and 7.8 min from the spawn, through the portal | 37 to 74 | 4 to 16 | 0 |

**Runs with an agent** (`tools/dragon_run.py`, Claude through the MCP tools; game minutes from the
spawn to the kill):

| DLL | score | the agent's calls | lowest health | missed |
|---|---|---|---|---|
| `5d8d92bf…` | PASS: dead after 5.0 min, back in the Overworld, no death | about 25 (15 of them for the portal, see above) | 14 | 0 |
| `1ef970a3…` | PASS: dead after 10.2 min, back, no death | about 33, two jobs | 8 | 4 |
| `1ef970a3…` | PASS: dead after 11.2 min, back, no death (the 150 s in a hole) | about 32, two jobs | 4 | 3 |
| `1ef970a3…` | FAIL: died (11 breath and 9 enderman hits) | 3 jobs | 0 | |
| `6c111833…` | PASS: dead after 20.2 min / 9.7 min, back, no death | 5 jobs / 2 jobs | 3 / 9 | 0 |
| `6c111833…` | FAIL: died (breath) | 1 job | 0 | |
| `8192b106…` | PASS: dead after 8.3 min, back, no death | 2 jobs | 3 | 0 |
| `8192b106…` | FAIL twice: died (breath and endermen; once after 34 min and 16 jobs, 51 enderman hits) | | 0 | |
| `d519c817…` | PASS: dead after 16.7 min, back, no death (the fight stalled; restarted, crystals shot by hand) | about 55, 9 jobs | 12 | 0 |
| `d519c817…` | PASS: dead after 13.2 min, back, no death | about 37, 2 jobs | 11 | 0 |
| `d519c817…` | PASS: dead after 13.8 min, back, no death (the fight stalled; crystals shot by hand) | about 50, 8 jobs | 5 | 0 |
| `7789a6e3…` | PASS three times: dead after 5.9, 6.1 and 5.1 min, back, no death | about 13, 15 and 25, 2 jobs each | 9, 13, 18 | 0 |
| `7789a6e3…` | PASS four times: dead after 5.8, 6.1, 7.6 and 4.8 min, back, no death | about 32, 22, 16 and 21, 2 jobs each | 17, 11, 14, 16 | 0 |
| `7789a6e3…` | FAIL twice: died in clouds away from the portal (see above), after 0.5 min and after 6 min | 7 and about 24, 1 job each | 0 | |
| `fd9babc5…` (`22cdc7c` only) | PASS: dead after 7.5 min, back, no death | 2 jobs | 16 | 0 |
| `b596602c…` | PASS six times: dead after 8.4, 6.7, 4.7, 8.0, 8.8 and 9.5 min, back, no death | about 20, 15, 12, 20, 17 and 30, 2 jobs each | 8, 9, 13, 8, 6, 8 | 0 |
| `1a1faa3f…`, from the Overworld | PASS four times: dead after 4.9, 4.0, 4.5 and 13.0 min, back, no death (the last: the fight stopped by the agent and started again, see above) | 16, 17, 18 and about 40; 4, 5, 4 and 6 jobs | 14, 14, 14, 14 | 0 |
| `cf4dc514…`, from the Overworld | PASS twice: dead after 6.5 and 4.8 min, back, no death | 17 and about 23, 4 jobs each | 16, 14 | 0 |
| `4087ca75…`, from the Overworld | PASS four times: dead after 15.5, 7.4, 5.7 and 6.3 min, back, no death | about 49, 21, 27 and 26, 4 jobs each | 10, 13, 15, 15 | 0 |
| `c15bdc66…`, from the Overworld, iron armor and sword, 64 arrows | PASS four times: dead after 4.7, 9.0, 13.2 and 8.7 min, back, no death | about 22, 30, 38 and 15, 4 jobs each | 17, 14, 9, 4 | 0 |

What the agents asked for besides: the fight's arrow count was off from the inventory's (it now
counts what left the inventory), caged and missed crystals were reported as one number (now apart),
five waits for events got nothing during a five-minute fight (it now sends `job_note` events), and
the bot comes out at night in the Overworld with nothing said about it. On `d519c817…` they also
asked why a sit ended with no hit (the log says, the note does not), and for a note when the
crystals make no progress. On `7789a6e3…`: worn armor is not in `bot_status` (so none could tell
the helmet was back on), and `wait_for_event` says nothing when its list is cut short or its cursor
is past the newest event. The next six asked for a note when health runs low during the fight
(the deaths came between two notes), a failed fight to say the bot died and the dragon's health
then, the dragon's state once the bot has left the End, waits longer than 45 s, and for the
pumpkin to show as worn (armor is in `bot_status` since `0b2ccfe`, after that DLL). On
`b596602c…` two agents saw the helmet back on in `bot_status`. The six asked again for waits longer
than 45 s (6 to 13 waits a fight, most with nothing), for the bot's lowest health in the fight's
result (one reported 14 where the log says 8: it saw only what `bot_status` showed when it looked),
for a word that it is night where the exit portal lets out (all six came out at night), for the
job's step in a wait that ran out with nothing, and for one arrival height (the portal's text, its
`bot_at` and `bot_status` gave 65, 64 and 63). One read `paused_by: flee` with no threats as a stuck
job (a flee from a cloud).

**Reflex scenarios** (`tools/scenario.py`, 10 trials, `enderman_angry` 20) on the builds of these
changes: `b138a86e…` (before `f25d2b9`), `6c111833…` (the cloud reflex and the path to the sit),
`8192b106…` (the escape away from the dragon, the shot places, and `3dcaa4d`) and `7789a6e3…`
(`3dcaa4d` reverted, no gaze guard under a pumpkin, no escape across the portal's basin, one
crystal at a time):

| Case | `b138a86e…` | `6c111833…` | `8192b106…` | `7789a6e3…` | `b596602c…` |
|---|---|---|---|---|---|
| `enderman_angry` | 6 of 20 alive | 9 of 20, then 6 of 20 | 7 of 20 | 4 of 20, then 8 of 20 | 5 of 20 |
| `zombies3_unarmed` | 8 of 10 | 10 of 10 | 10 of 10 | 10 of 10 | 10 of 10 |
| `camped` | 10 of 10 | 10 of 10 | 9 of 10 | 10 of 10, then 28 of 30 | 8 of 10, then 30 of 30 |
| `endermen3_diamond` (since removed with `3dcaa4d`) | | 10 of 10 | 5 of 10 | | |
| `spider_armed`, `spider_unarmed`, `zombie_unarmed`, `skeleton_unarmed`, `pack_unarmed`, `skeleton_close`, `creeper`, `zombie_cave`, `digin_zombie_3` / `_6` / `_9` | 10 of 10 in each | the same | the same | the same | the same |
| `obtain_carved_pumpkin` (5 trials) | | | | | 5 of 5 done in 6.9 to 7.9 s: shears made, a pumpkin gathered, carved |

The second `enderman_angry` runs of `6c111833…` and `7789a6e3…` were on the same day, one after the
other: 15 and 12 of 40 alive. On earlier builds this case went from 1 of 5 to 9 of 20 alive, so
the two are not told apart. `camped` on `b596602c…` lost two trials of ten. Run again back to back, 30
trials each: 28 of 30 alive on `7789a6e3…` and 30 of 30 on `b596602c…`, so not a regression.

## 2026-12-06: portals, the End and the dragon (Spike 1)

The checks and what was seen are in [SPIKE-1.md](SPIKE-1.md), with the DLL of each. In short: a bot
went through Nether and End portals, shot a bow, used buckets, flint and steel and eyes of ender, put
an eye into a frame, took half damage in iron armor, set off a bed in the End, and was attacked by
the dragon. No end crystals were found in two fresh Ends (later Ends had all ten: see 2026-12-07). Three things went wrong and are handled by
the mod since: the exit portal dropped a bot out of the level while the server waited for its client
to end the credits; with the credits marked seen it left the bot in the End at its respawn point's
coordinates; and a bot that died in the End respawned there, then (pinned in the Overworld only) at
the Overworld point's coordinates inside the End's end stone. On `552afefe…` a bot through the exit
portal and, on `2646ec18…`, a bot killed in the End were each back at their respawn point in the
Overworld (once each).

## 2026-12-05: an obtain's gathers end where they are

Nobody watched from a client: everything here is from the server log and the decision log.

Before: `0795f02920ab08124ac7ccabbef18b94f24ad9febfea1444432daee6e697d1e0` (the build of the entry
below). After: `debb170534a12d104d8c4e65c896000ac8e594dae7a7aae6916c798a713ceb77`.

A gather that ended below the height it started at with no way back on foot climbed back before
it ended, and so did each gather inside an `obtain`: out of the stone's pit to craft, then down
again for the ore. The gathers of an `obtain` now end where they are, and the `obtain` paths out
once, at its end.

**The same job, the two builds in turn** (`/kr obtain vex iron_pickaxe` from the console on the
reset world, a bot with nothing; five runs each):

| build | time | logs | stone | ore | smelt | the last craft and the way out | ended, from the start height | walked |
|---|---|---|---|---|---|---|---|---|
| `0795f029…` | 114, 109, 120, 113, 112 s | 23, 24, 26, 24, 24 s | 35, 31, 37, 34, 34 s | 20, 23, 21, 18, 18 s | 30 to 31 s | 5, under 1, 3, 5, 5 s | -3, 0, -4, -5, -5 | 101, 90, 116, 100, 97 |
| `debb1705…` | 114, 107, 109, 105, 126 s | 25, 23, 25, 23, 30 s | 24, 23, 21, 23, 35 s | 17, 16, 17, 16, 14 s | 30 to 31 s | 17, 13, 14, 12, 14 s | 1, 1, 1, 0, 1 | 91, 87, 77, 74, 122 |

Medians 113 and 109 s. In the pairs the new build was the same once, shorter three times (2, 11
and 8 s) and longer once (14 s). In four runs the stone took 8 to 16 s less; the last step took
7 to 13 s more and the ore 2 to 7 s less: the way back from the ore's hole toward the table was
the end of the ore's gather on the old build and is in the last step now, and after the craft
the bot goes on up to the height it started at (`climbed_out` in all five; way out on foot from
where it ended in all ten). The old build ended 3 to 5 blocks under that height in four runs of
five. The furnace was left in the ore's hole, at y 62, in all five runs of the new build and in
four of the old.

The longer run: in its log step there were two searches for a way to (-64,73,8) that ran out
of nodes (1.1 and 1.3 s; none in the other nine runs), and its stone step began at another place
than in the other four and had a path of 21 steps in it (35 s for the stone, 122 blocks walked).
The searches are not from this change; why that run went so was not looked into further.

So the job is a few seconds shorter in most runs, not in all, and five pairs do not settle by
how much. Of a run of about 110 s, the logs by hand, the stone, the ore and the smelting
are about 64 s that the game's break and smelt times fix.

**All 27 cases that gather or obtain, five trials each, on `debb1705…`**, beside the same cases
on `0795f029…`: all 27 done 5 of 5, no hurt counted, no surface reflex (`resume_obtain` ended at 18 health in
all five; `resume_obtain` and
`drown_flowing_bare` had one failure each on the old build; neither failure is in code this
change touches). `obtain_iron_pickaxe` 82 to 90 s before, 77 to 85 s now; `obtain_birch` 83 to
92 s, 80 to 84 s; `obtain_far_table` 82 to 92 s, 83 to 91 s; every obtain ended at the height
it started at but `obtain_stone_tool` (0 to 3 over) and `resume_obtain` (3 over).
Others outside 3 s at either end: `gather_stone` 13 to 16 s, 13 to 21 s; `gather_seams` 21 to
23 s, 22 to 31 s; `gather_stray` 10 to 24 s, 10 to 15 s; `drown_mining` 49 to 60 s, 44 to 48 s;
`drown_flowing` 47 to 51 s, 46 to 57 s; `drown_flowing_noblock` 48 to 70 s, 45 to 54 s;
`drown_flowing_bare` 36 to 52 s, 48 to 57 s. A gather on its own is as it was (it still climbs
back).

**A second table in the ore's hole would not shorten it** (looked at before building it; one
run of `/kr obtain vex iron_ingot 3` on `debb1705…`, which ends in that hole after the smelt). No
way out on foot from the hole at y 62; the climb to the start height was 26 steps (three blocks
placed, three broken) and took 14 s, as long as the last step of the pickaxe runs above (12 to
17 s, the walk to the table and the climb from under it). The bot had one plank left, so a
second table is a sixth log as well. What is left of the last step is what ending at the start
height costs.

**Not run: an obtain that fails after a gather has stayed down.** Every obtain above ended done.
From the code, each way an obtain ends on its own (it has the item, nothing more can be done,
a step failed twice, too many steps) goes through the same check and climb; one that is stopped
or replaced stays where it is, where before it would have been left at most one gather deep. The fights and the cases that neither gather nor obtain were not run on this build.

Still not seen from a client: the tree the bot keeps to (entry below), and the chat message of
a `/kr` command (two entries down).

## 2026-12-05: the tree being cut before a log of the next

Nobody watched from a client: everything here is from the server log and the decision log.

Before: `cd27e6a0e75cc4c799ce42dc9b80dea81baff7dd2e97ccaa989a4efa0cd77d38` (the build of the entry
below). After: `0795f02920ab08124ac7ccabbef18b94f24ad9febfea1444432daee6e697d1e0`.

The entry below ends with the order the logs were cut in: the foot of one tree, a log of the
tree beside it, then the rest of the first. Of the few blocks a gather takes by the shortest
walk, those that touch the block just taken (a block away on each axis at most) now come before
the rest.

**The same job, the two builds in turn** (as below; five runs each):

| build | time | the logs | places gone to for logs | stone | ore and the climb back |
|---|---|---|---|---|---|
| `cd27e6a0…` | 119, 116, 118, 115, 113 s | 27, 28, 28, 29, 28 s | 2 in all five | 29, 30, 33, 29, 29 s | 32, 27, 26, 26, 25 s |
| `0795f029…` | 121, 120, 118, 112, 115 s | 24, 24, 22, 24, 25 s | 1 in all five | 32, 32, 33, 34, 35 s | 31, 30, 29, 18, 24 s |

On the new build the bot went to the tree at (-61,68,8) and took all five logs there (no second
`approach` in the log step of any run; which five was not read from the world). The logs took 3
to 6 s less. The job as a whole was not shown to be shorter: medians 116 and 118 s, the new
build longer in three pairs (2, 4 and 2 s), the same in one, shorter in one (3 s); the stone
took 0 to 6 s more and the ore went either way. Since the build of main two entries down
(`f18530e0…`) the logs went from 30 to 35 s to 22 to 25 s and the whole job from medians near
118 s to 118 s: what the logs gave, the steps after them took.

**All 27 cases that gather or obtain, five trials each, on `0795f029…`**, beside the same cases
on `cd27e6a0…`: 25 done 5 of 5 on both. `resume_obtain` done 4, failed 1 (stopped by a flee that
dug in, the failure this case had on 2 of 20 on two builds, two entries down);
`drown_flowing_bare` done 4, failed 1 by the surface reflex (done 3, running 2 before). Times
within 3 s at both ends but for `gather_seams` 22 to 30 s before, 21 to 23 s now; `gather_stray`
10 to 17 s, 10 to 24 s; `obtain_iron_pickaxe` 79 to 86 s, 82 to 90 s; `obtain_birch` 81 to
85 s, 83 to 92 s; `obtain_far_table` 82 to 97 s, 82 to 92 s; `drown_mining` 44 to 61 s, 49 to
60 s; `drown_flowing` 42 to 53 s, 47 to 51 s; `drown_flowing_noblock` 50 to 53 s, 48 to 70 s.
The fights and the cases that neither gather nor obtain were not run on this build.

Still not seen: the chat message of a `/kr` command (entry below).

## 2026-12-05: logs in a wood taken by the shortest walk

Before: `f18530e053a9a4f7851b072011ffe289e538a28f716eff09c125e8584653b32f` (the build of the entry
below). After: `cd27e6a0e75cc4c799ce42dc9b80dea81baff7dd2e97ccaa989a4efa0cd77d38`.

**Watched from a client on `f18530e0…`** (one `/kr obtain vex iron_pickaxe`, 130 s, nine steps):
the bot left a tree it had begun, whose logs looked to be in reach from another side, and went
to cut another; the whole seemed faster than before; and nothing in chat said when the job had
ended. From the log of that run: 63 logs were in reach, more than the 48 up to which a gather
takes blocks by the shortest walk, so the pick was the one for a mass of stone (only blocks
within 1.5 of the one nearest the job's start). The log over the bot was 22.7 from the start and
the nearest 21.1, and the bot walked six blocks to the next tree. Four logs of the first tree
were still there afterwards.

Changed: more than 48 blocks in reach are still taken by the shortest walk unless more than 40
of them lie within three blocks of one of them. And a job started with a `/kr` command now tells
the player who ran it how it ended, as the forms did.

**Not seen: the chat message.** It goes to a player, and the runs below were driven from the
console. The forms and the commands hand over the same name (`getRealName`). The old pick on the
watched layout is a test in `tests/` (the tree nearer the start before, the log over the bot
now), not a second look from a client.

**The same job, the two builds in turn** (as in the entry below; five runs each, nobody
watching):

| build | time | the logs | places gone to for logs | stone | ore and the climb back | broken (by paths) | placed |
|---|---|---|---|---|---|---|---|
| `f18530e0…` | 126, 116, 125, 116, 118 s | 31, 30, 35, 30, 30 s | 4, 4, 3, 4, 4 | 32, 33, 35, 33, 33 s | 29, 19, 23, 19, 20 s | 35 to 36 (14 to 15) | 3, 0, 8, 0, 0 |
| `cd27e6a0…` | 117, 117, 119, 120, 117 s | 28, 27, 28, 28, 28 s | 2 in all five | 29, 34, 31, 34, 33 s | 28, 20, 28, 26, 26 s | 36 to 41 (16 to 20) | 9, 0, 5, 10, 8 |

The logs took 2 to 7 s less. The job as a whole was not shown to be shorter: medians 118 and
117 s, and of the five pairs the new build was shorter in three (by 9, 6 and 1 s) and longer in
two (by 1 and 4 s). After the logs the bot stands somewhere else, and in four of the five runs
it went for other ore, at (-63,61,-1), deeper and with a climb back that the paths dig and
pillar (more blocks broken by paths, more placed); the old build took ore at (-71,63,9) in four
runs and at (-57,62,8) in one. What the ore step costs from each place was not looked into.

**The order of the five logs on the new build** (a gather of five acacia logs at the same place
on a copy of the build that logs each pick, `5e81d29f5380bc0a17ee14b4a595f4cbd67f5d8a8390ff3b7b7a20b5db94fd5f`): the foot of one tree at (-61,68,8), then one log of
the tree six blocks from it at (-62,71,2), then the three logs over the first; all five from two
places a block apart, the bot at (-57.4,68,6.5) and (-58.5,68,5.6). The search held three logs
of the first tree and four of the second, so with four wanted the shorter walk began at the
second, and with three wanted it was back at the first. The bot no longer walks off to a tree,
but to a player it still takes a log of another tree before it is done with one, and what the
watched run left is left again: after the same gather on `cd27e6a0…` the second tree still had
its four logs at (-62,72,2), (-62,73,1), (-62,74,0) and (-62,75,0), and the first one at
(-62,72,8). Five were wanted and five taken; a begun tree is not finished for its own sake. In that world
the two nearest trees are stubs of one log each, high up (earlier runs cut them); the old build
goes to both first.

**Twenty-one of the cases that gather or obtain, five trials each, on `cd27e6a0…`**, beside the sweep
of the entry below: all done 5 of 5 on both. Times: `gather_pond` 100 to 114 s before, 88 to
100 s now; `obtain_stone_tool` 33 to 39 s, 35 to 46 s; `drown_mining` 44 to 57 s, 44 to 61 s;
`obtain_birch` 78 to 89 s, 81 to 85 s; the other seventeen within 3 s of the sweep before at
both ends. Blocks broken in the stone cases, before and now: `gather_stone` 16 to 17 and 16 to
17, `gather_cave` 24 to 25 and 24, `gather_deep` 20 to 21 and 20 to 21, `gather_dirt` 12 and 12,
`drown_mining` 40 and 40, `clear_pit` 32 to 34 and 32 to 33. The other five cases that run a gather or an obtain, five
trials each: `drown_flowing`, `drown_flowing_noblock`, `craft_in_hole`, `craft_dug_in` and
`craft_in_tree` done 5 of 5 on both, nobody hurt, no surface reflex; `drown_flowing_bare` done
5 before and done 3, still running at the end 2 now (on `686129f7…` it was done 3, failed 1,
running 1: the entries below have the lean of that case). The fights and the cases that neither
gather nor obtain were not run on this build.

A build between the two (`b8c9cee251873733585682f9c7d7eadaa151b72d15a69fef6c0a1f3b1410a3e8`) counted the blocks beside the one nearest the bot. Run the
same way it gave the same two places for logs (27 to 29 s) and 118 to 125 s. It was dropped
because a bot at the edge of the 96 blocks a search hands over has few of them beside it in the
middle of stone: replayed in a test, the pick left the shell there; none of the cases showed it.

## 2026-12-05: five logs for an iron pickaxe, not eight

Nobody watched from a client: everything here is from the server log and the decision log.

Before: `686129f7d4388d9b6ce1ccfa3e8a4f968c8a7550c2bcafe97b2578df4c3fa57e` (the build of the entry
below). After: `f18530e053a9a4f7851b072011ffe289e538a28f716eff09c125e8584653b32f`.

An `obtain iron_pickaxe` from nothing began with `gather 8 *_log`. The crafts on the way take
three logs (a table, three pickaxes and a sword: 11 planks) and the furnace two for three items.
The eight came from the look ahead: each gather it added up was at least the four logs a walk to
a tree takes, twice, and the logs for the fire were counted one too many when they divide evenly.
The look ahead now adds up what each step lacks; the first gather still takes four at least.

**The same job as below, the two builds in turn** (the world reset to its template before each
run, one bot at -40.5 69 6.5 with nothing, peaceful, by day; five runs each, and five more each after the sweep further down):

| build | time | median | first gather | the logs | gathers | steps |
|---|---|---|---|---|---|---|
| `686129f7…` | 134, 136, 132, 131, 138, 129, 143, 125, 128, 139 s | 133 s | 8 logs | 40, 39, 45, 40, 42, 40, 48, 39, 43, 41 s | 3 | 9 |
| `f18530e0…` | 119, 128, 116, 127, 116, 117, 127, 118, 117, 125 s | 118.5 s | 5 logs | 30, 33, 30, 32, 30, 30, 32, 30, 30, 33 s | 3 | 9 |

The times overlap by 3 s (125 to 143 s and 116 to 128 s; in each of the ten pairs the new build
was the shorter, by 4 to 22 s); the logs do not (39 to 48 s and 30 to 33 s). No run on the new
build went back for wood (three gathers in all
ten: logs, stone, ore; which of the wood the furnace burned was not read). Against the build
two entries down (`2ed2e91c…`, median 142 s over 15 runs, taken at other times) the median is
23.5 s lower.

The trees at that place were cut by earlier runs (entry below). At a whole tree four blocks from
the bot (the first gather of `obtain_iron_pickaxe`, five trials): eight logs in 28.0 to 29.1 s on
`686129f7…`, five logs in 16.9 to 19.6 s on `f18530e0…`. Five logs by hand are about 15 s.

**The obtain cases, five trials each**:

| case | `686129f7…` | `f18530e0…` |
|---|---|---|
| `obtain_iron_pickaxe` | done 5, 92.3 to 99.0 s, 24 to 27 broken | done 5, 80.1 to 88.5 s, 21 to 23 broken |
| `obtain_birch` | done 5, 90.3 to 94.2 s | done 5, 81.8 to 90.5 s |
| `obtain_far_table` | done 5, 91.2 to 105.3 s | done 5, 84.7 to 88.5 s |
| `obtain_stone_pickaxe` | done 5, 21.8 to 26.4 s | done 5, 21.1 to 24.5 s |
| `obtain_stone_tool` | done 5, 36.8 to 41.4 s | done 5, 35.5 to 39.9 s |
| `obtain_deep` | done 5, 19.6 to 20.1 s | done 5, 19.7 to 21.0 s |
| `obtain_furnace_pit` | done 5 | done 5, 14.8 to 15.1 s |
| `resume_obtain` | done 5, 75.6 to 76.7 s | done 4, 76.8 to 78.7 s; failed 1 |

`resume_obtain` did not differ between the builds once it was run more. Ten more trials on
`f18530e0…` gave done 9, failed 1, which with the five above was 2 of 15 failed against none in
the 25 run until then on `686129f7…` and `2ed2e91c…`. Twenty more on each build, one after the
other: done 18, failed 2 on `f18530e0…` and done 18, failed 2 on `686129f7…`. In a failed trial
the job was stopped by a flee that dug in, taken up again by day as the case means it to be, and
stopped the same way a second time (the bot hurt one to four times; the trial ended with the job
taken up once more; why the skeleton was still there by day was not read). The case asks for a
stone pickaxe, whose first gather is four logs on both builds (`gather 4 *_log` in every trial).
In all: 4 of 40 on `f18530e0…`, 2 of 35 on `686129f7…`.

**All 63 cases, five trials each, on `f18530e0…`**, beside the same sweep on `686129f7…` (entry
below). The cases that end a job ended it the same way in every case but one:
`drown_flowing_bare` was done 3, failed 1, running 1 before and done 5 now (the lean of the water
cases is in the entry below). Times that moved: `obtain_iron_pickaxe` 92 to 99 s before, 80 to
83 s now; `obtain_birch` 90 to 94 s, 78 to 89 s; `obtain_far_table` 91 to 105 s, 84 to 94 s;
`gather_pond` 93 to 104 s, 100 to 114 s (the case runs `kr gather`, which the changed code is
not part of; why it was slower was not read). The times of the other job cases overlap those of the sweep before. The fights
(survived, enclosed, unhurt of 5; the change is not in what they run): `camped` 5, 3, 2 before
and 5, 1, 5 now; `pack_unarmed` 5, 4, 4 and 5, 5, 3; `zombies3_unarmed` 5, 4, 4 and 5, 5, 5;
`digin_zombie_9` 5, 4, 4 and 5, 5, 5; `zombie_cave` unhurt 3 and 2; `enderman_angry` survived 1
and 0; the other eight alike.

**Open**:

- Where the 116 to 128 s of the ten runs on `f18530e0…` went, from the log's step lines: the
  logs 30 to 33 s, the 13 stone 32 to 34 s, the three ore 19 to 32 s, the smelt 30 or 31 s
  (three items at the game's ten seconds each), the last craft 1 to 4 s. The logs are a
  walk to the third tree from the bot (the two nearer were cut by earlier runs); at a whole
  tree they took 16.9 to 19.6 s.
- Tried, not kept: the stone pickaxe made out of the first three stone and the other ten dug
  with it (a trial build, `516e024ad916…`, not in the repository: 10 steps, `gather 3`, the
  craft, `gather 10`). Three runs of each in turn: 123, 120, 120 s against 120, 119, 117 s on
  `f18530e0…`; the two digs took 14 or 15 s and 18 to 20 s, the one dig 33 s in all three. What
  the faster pickaxe saves the second climb out and way down spend.
- Decided, not built: the fire on two planks in place of two logs (a plank burns as long as a
  log). It would make the first gather four logs, one fewer: about 3 to 4 s by the timing at a
  whole tree (eight logs 28.0 to 29.1 s, five 16.9 to 19.6 s), of some 120. A smelt is planned
  on logs because planks and sticks left over were once burned out from under the last craft;
  for that one log the plan would have to hold planks back for the crafts and the smelt burn
  only the spare ones.
- The rest as in the entry below. Nobody has watched this build from a client.

## 2026-12-05: which of a few blocks a gather takes, and the fall after a dig down

What the ore step of the generated world's run was read for after the entry below, and what was
changed. Nobody watched from a client: everything here is from the server log and the decision
log.

Before: `2ed2e91c19adcbe0b0b7f330d4581129ada2e7e305983657eeef75b17168889a` (the build of the entry
below). After: `686129f7d4388d9b6ce1ccfa3e8a4f968c8a7550c2bcafe97b2578df4c3fa57e`.

**The same job as below** (the world reset to its template before each run, one bot at -40.5 69
6.5 with nothing, peaceful, by day, `obtain iron_pickaxe`):

| build | runs | time | median | the three ore | `did not land` | `step timed out` |
|---|---|---|---|---|---|---|
| `2ed2e91c…` | 15 | 156, 142, 142, 124, 126; 154, 143, 145, 142, 132; 142, 141, 142, 151, 144 s | 142 s | 18 to 49 s, median 33 | in 8 runs | none |
| `686129f7…` | 10 | 139, 133, 136, 141, 130; 140, 130, 144, 134, 136 s | 136 s | 21 to 34 s, median 28.5 | none | none |

The first five on `2ed2e91c…` are the runs of the entry below; its second five were taken in turn
with `05fdf64b…`, the first five on `686129f7…` on their own, and the last five of each in turn
with each other (142, 141, 142, 151, 144 s against 140, 130, 144, 134, 136 s). The ranges overlap
(124 to 156 s, 130 to 144 s): the median is 6 s lower, the two shortest runs are on the earlier
build, and what is gone is the long ore step (44, 45 and 49 s there, 34 s at most here).

- **Two seams, and the third block from the other one.** Around the place the ore is dug there
  are two seams of three, about 14 blocks apart. The slow ore steps took two blocks of one seam
  and then tunnelled to the other for the third: the pick was the nearest block of the nearest
  shell around the start, one at a time, with nothing looked at past it. Where the blocks in
  reach are few (48 or fewer) the pick is now the block that begins the shortest walk through as
  many as the job still wants. All three ore came from one seam in the five runs on `686129f7…`.
- **Two builds on the way were worse, and why.** `05fdf64b…` (the walk alone, the old
  preferences kept): 164, 149, 149, 169, 149 s. A block whose drop is closed in, or that leaves
  no way back up, was passed over for any other block however far, and in solid stone that is
  most of a seam, so the pick went to the far seam first. `d5bfefcc…` (such a block passed over
  only for one within three blocks more of walk, where it leaves no way back): 150, 142, 156,
  147, 150 s; the closed-in preference still sent it far. On `686129f7…` both are passed over
  only within those three blocks.
- **`did not land`** (a wait of 2 s) came after a dig down that left the bot on the edge of the
  hole, its body resting on the block beside it. After a dig down the bot now walks to the
  middle of the new cell. Logged in 8 of the 15 runs on `2ed2e91c…` (in 7 of the first ten, in 1
  of the last five) and in none of the 15 on `d5bfefcc…` (5) and `686129f7…` (10).

**A case for it**, `gather_seams` (stone, a seam of three ore six blocks to one side, a seam of
two a little nearer on the other, `gather iron_ore 3`; five trials each):

| build | time | broken (by paths) | placed | walked |
|---|---|---|---|---|
| `2ed2e91c…` | 41.9 to 44.9 s | 31 or 32 (28 or 29) | 8 | 51 to 54 |
| `686129f7…` | 20.9, 31.2, 21.6, 21.7, 21.2 s | 12 to 17 (9 to 14) | 8 to 12 | 32 to 39 |

The trial of 31.2 s placed 12 blocks where the others placed 8; what it did was not read.

**All 63 cases, five trials each** (62 on `2ed2e91c…`, which has no `gather_seams`; that case
was run on it apart): alike, with the differences below. Where a case that digs or gathers
differed, it was run ten times on each build.

| case, ten trials | `2ed2e91c…` | `686129f7…` |
|---|---|---|
| `drown_flowing` | done 10, 43.5 to 55.1 s (median 51.0), drops left in 1, in water at the end 4, unsettled 4, walk 6 | done 10, 44.5 to 61.4 s (50.7), drops left in 1, in water 5, unsettled 5, walk 5 |
| `drown_flowing_bare` | done 7, failed 1, running 2; 45.8 to 54.4 s (51.0); in water 4, unsettled 3, walk 5 | done 7, failed 1, running 2; 48.5 to 58.9 s (54.0); in water 4, unsettled 4, walk 4 |
| `drown_mining` | done 10, 41.0 to 58.0 s (50.8), drops left in 1, in water 4, unsettled 4, walk 6 | done 10, 42.4 to 53.0 s (49.4), in water 7, unsettled 7, walk 3 |
| `drown_flowing_noblock` | done 10, 45.5 to 59.2 s (49.7), in water 4, unsettled 4, walk 6 | done 10, 45.5 to 55.1 s (52.0), drops left in 1, in water 6, unsettled 6, walk 4 |
| `resume_obtain` | done 10, 76.8 to 78.9 s, unhurt 10 | done 10, 76.5 to 78.5 s, unhurt 10 |
| `clear_pit` | done 10, 33.6 to 39.0 s, way back: none 8, walk 2 | done 10, 32.9 to 40.3 s, none 9, walk 1 |
| `spider_unarmed` | survived 10, unhurt 7 | survived 10, unhurt 10 |

What the sweep had shown and the ten trials did not: a `drown_flowing` trial of 72.3 s with 43
broken, `drown_flowing_bare` done 3 against 4, a `resume_obtain` trial hurt three times (end
health 5; what hurt it was not read), `spider_unarmed` unhurt in 3 against 5. Times, ends and
drops are alike on the two builds. One thing leans: over the four water cases the bot ended in
water in 22 of 40 trials on the new build against 16 of 40, its way back unsettled in 22 of 38
against 15 of 38. It is most likely the spread of the trials: the stone there is a mass, where
the pick is as it was, and the largest gap is in `drown_mining` (7 against 4), where no path
broke a block in any of the ten trials on the new build, so no path dug down and the walk to the
middle never ran. The rest of the
sweep, before and after: `obtain_iron_pickaxe` 89.5 to 96.2 s and 92.3 to 99.0 s; `camped` 4 and
5 of 5; `enderman_angry` 1 of 5 on both; `clear_pit` way back none 5, and none 4, walk 1.

**Open**:

- The eight logs take 39 to 47 s on `686129f7…` (39 to 46 s before): the new pick applies to
  logs and did not change the step. In the run that was read (136 s; 41 s for the logs) the bot
  took one log at each of two trees and five at a third, 17 steps of walk away, those five in
  16 s, which is what a log takes by hand (61 ticks, logged once). The first two trees are what
  earlier runs left in the template: a single log at y 74 over six cells of air, no trunk under
  it (probed in the reset world at -41 74 -4 and -45 74 -4). So about 24 s of the step is eight
  logs by hand, and the rest is the walk between trees already cut down; what a whole tree costs
  was not measured, and places to stand are still not planned for one. In another run a collect
  went for a drop it had no path to (two searches of 20000 nodes, 2 to 3 s).
- Of a run's 136 s, 30 s is the furnace (three items) and about 24 s the logs by hand, both the
  game's own times.
- The lean in the water cases above (ended in water 22 of 40 against 16 of 40) was not run
  further.
- What the search charged for a break while the bot held something that is not a tool (about 37
  ticks against 11 with the pickaxe) was the speed without the block's tool, a third of it, scaled
  by the pickaxe's speed; the estimate counts the pickaxe in the pack since `806224cc…` (see the
  fire hole). A path still breaks by hand when the tool is in the pack.
- The generated world was run at one place, peaceful, by day. Nobody has watched these builds
  from a client.

## 2026-12-04: the tool a path breaks with, a climb that ends at its height, a plan cut at its own breaks

What the generated world's run was read for after the entry below, and what was changed. Nobody
watched from a client: everything here is from the server log and the decision log.

Before: `ce2edaa6936d1b11a95994231832594410aa303729eb1f1a6ffbd8f842f31a8b` (the last build of the
entry below). After: `2ed2e91c19adcbe0b0b7f330d4581129ada2e7e305983657eeef75b17168889a`.

**The same job on both builds, in turn** (the world reset to its template before each run, one bot
at -40.5 69 6.5 with nothing, peaceful, by day, `obtain iron_pickaxe`; five runs each, the two
builds alternating):

| build | time | steps | broken (by paths) | placed | `step timed out` | walk back |
|---|---|---|---|---|---|---|
| `ce2edaa6…` | 150, 215, 140, 154, 146 s | 9 in all five | 40 to 57 (16 to 34) | 3 to 9 dirt | 4, in three runs | walk 5 |
| `2ed2e91c…` | 156, 142, 142, 124, 126 s | 9 in all five | 36 to 50 (12 to 27) | 0 to 7 dirt | none | walk 5 |

The times overlap; the medians are 150 and 142 s. Where the time of the runs on `2ed2e91c…` went,
from the log's step lines: the eight logs 39 to 46 s, the 13 stone 30 to 35 s, the three ore 18
to 45 s, the smelt 30 or 31 s, the last craft 0 to 4 s. The run of 215 s on `ce2edaa6…` spent
101 s on the ore (32 to 39 s in its other four); that build does not log what a block was broken
with, so why was not read.

What was found, in the order it was found. The builds between the two were diagnostic and their
hashes were not kept, except where one is named.

- **Walking is counted**: a job reports `walked`, the blocks it moved the bot. On the build with
  only this (`e4866a0155c4ca1be33782c65cd9ac11a4a863f4d71ebcd99e2376d9c7624ace`): 150 and 142 s,
  167 and 141 blocks walked. On `2ed2e91c…`: 102 to 162.
- **A path broke with whatever the bot held.** A log line for a block that took more than 60
  ticks gave `took 151 ticks to break minecraft:stone ... with minecraft:iron_ingot in hand`: after the smelt the ingots were in the selected slot, and the walk to the
  crafting table broke two to four blocks of stone at 7.5 s each, in three of the eight runs that
  had the log line. The pickaxes were in the hotbar (slots 3 and 7 in the run that listed them).
  The slot was chosen with `Block::getDestroySpeed(item)`, which gave one number for every item
  (logged: 0.5 on dirt and 0.6 on grass for a pickaxe, a sword, a log and an ingot alike), so the
  "best" slot was always the one already selected. Read from the code, not from a log: a path
  after a `mine` step had the pickaxe because that step had selected it (its choice asks the item
  whether it can harvest the block). The speed is now asked of the item; logged after the change: 2.0 for a wooden pickaxe
  and 4.0 for a stone one on andesite, diorite and ores, 1.5 for a sword on leaves, 1.0 for
  everything else. No block took 100 ticks or more in the 17 runs since.
- **A climb back to a height ended a block under it.** On a build that left the walk back to the
  end of the obtain (`d90701b7493005cf55fae5a3f9e5e95732c263a123fea928ff0071873083e9e6`), two of
  three runs ended `climbed_out` with `level -1` and `way_out: none`: the path's goal was "within
  one block of the cell over the bot at that height", which the cell under it also is. The goal
  now holds the height. The same goal was in a gather's own walk back. In the 22 runs since: walk
  21, unsettled 1, none 0. (Leaving the walk back to the
  end of the obtain was not kept: 123 to 183 s on the builds that had it, no shorter than
  without.)
- **A step onto a block the path itself breaks.** `step timed out` came at the same cells run
  after run (an ascend to a cell two over the bot's feet, the bot on the ground in that cell's
  own column, where it was read): 19 times in 12 of the 16 runs that logged where. The search plans on the world as
  it is; a step into a column broke the block over the bot's head, and a later step of the same
  plan stood on that block. A found plan is now cut before such a step and the rest planned from
  there: a plan was cut (`plan cut to 5 of 9 steps`) 7 times in the 9 runs since, and no `step timed out` in them.
  Each timeout was 4 s.

**The arenas**, all 62 cases of `tools/scenario.py`, 5 trials each. The first table is the 17 cases
the entry below ran on `ce2edaa6…`; in all of them, on both builds, every job was done and nobody
was hurt.

| case | `ce2edaa6…` (from the entry below) | `2ed2e91c…` |
|---|---|---|
| `gather_dirt` / `gather_stone` | 12.9 to 17.3 s / 13.0 to 16.2 s | 12.8 to 14.6 s / 12.9 to 15.9 s |
| `gather_cave` / `gather_deep` | 21.4 to 24.4 s / 20.8 to 25.1 s, 3 placed | 21.4 to 26.1 s / 21.8 to 24.2 s, 3 placed |
| `gather_logs` / `gather_tall` / `gather_edge` | 29.9 to 32.1 s / 40.7 to 44.5 s / 28.4 to 29.8 s | 29.5 to 32.5 s / 41.3 to 43.0 s, nothing placed / 29.4 to 30.4 s |
| `gather_pack_tool` / `gather_stray` | 6.3 to 6.6 s / 10.2 to 18.1 s | 6.3 to 7.0 s / 10.4 to 15.4 s, nothing placed, the sapling in the inventory at the end of one trial |
| `obtain_stone_pickaxe` / `obtain_stone_tool` | 21.7 to 25.7 s / 35.1 to 41.9 s | 21.6 to 25.7 s / 36.5 to 47.9 s |
| `obtain_iron_pickaxe` / `obtain_far_table` | 93.9 to 101.2 s / 93.3 to 99.4 s, 9 steps | 89.5 to 96.2 s / 91.2 to 98.7 s, 9 steps |
| `obtain_deep` / `obtain_furnace_pit` | 20.0 to 20.9 s, 2 steps / 14.1 to 14.3 s, level -1 | 19.6 to 21.2 s, 2 steps / 14.8 to 15.1 s, level 0 |
| `drown_mining` / `gather_pond` | 43.0 to 51.6 s / 92.8 to 103.4 s, one drop left in one trial | 42.7 to 51.9 s / 95.4 to 98.2 s, no drop left |

The walk back was `walk` in all five trials of each, but `gather_pond` (unsettled 5: the bot ends
in the water). `obtain_furnace_pit` ends at the height it started at, not a block under it.

The other 45 cases were run on both builds for this entry, `ce2edaa6…` after `2ed2e91c…`:

| cases | `ce2edaa6…` | `2ed2e91c…` |
|---|---|---|
| `spider_armed`, `zombie_unarmed`, `zombies3_unarmed`, `skeleton_unarmed`, `skeleton_close`, `creeper`, `pack_unarmed`, `digin_zombie_3`, `digin_zombie_6` | 5 of 5 alive in each; unhurt 0, 5, 5, 5, 5, 5, 2, 2, 4 | The same counts |
| `spider_unarmed` / `digin_zombie_9` / `zombie_cave` | 5 of 5 alive; unhurt 4 / 4 / 0 | 5 of 5 alive; unhurt 5 / 5 / 2 |
| `camped` | 5 of 5 alive, 3 unhurt | 4 of 5 alive, 1 death, 3 unhurt |
| `enderman_angry` | 2 of 5 alive, 3 deaths | 1 of 5 alive, 4 deaths |
| `drown_flowing` | done 4, failed 1 (`running out of air`, the surface reflex), 31.4 to 51.5 s | done 5, 48.8 to 54.5 s |
| `drown_flowing_noblock` / `drown_flowing_bare` | done 5 / done 5, 47.0 to 56.5 s | done 5, 45.8 to 69.3 s / done 4 and one still running when the case ended (`no path` to a block under the water after 20000 nodes), 45.4 to 52.1 s |
| `drown_ledge`, `drown_roofed`, `shaft_goto`, `shaft_mine`, `swim_across` | 5 of 5 alive and unhurt; 14.7 to 15.0 s, 3.6 to 3.9 s, 15.1 to 15.3 s for the last three | The same; 14.7 to 14.9 s, 3.7 to 4.0 s, 15.1 to 15.3 s |
| `clear_pit` / `clear_block` | 32.1 to 39.3 s / 24.7 to 27.1 s | 34.8 to 38.2 s / 24.9 to 28.8 s |
| `fill_pit`, `fill_pit_inside`, `fill_wall`, `fill_floor`, `fill_beside` | 17.9 to 18.3, 17.0 to 17.2, 7.2 to 7.4, 7.3 to 7.6, 2.9 to 3.1 s | 17.9 to 18.1 s, the rest the same |
| `obtain_birch` / `resume_obtain` | 91.0 to 96.6 s / 77.0 to 79.5 s | 93.1 to 104.3 s / 77.7 to 78.8 s |
| `craft_in_hole`, `craft_dug_in`, `craft_in_tree`, `smelt_offcentre`, `pillar_offcentre` | done 5 in each | done 5 in each, within 0.3 s of the same times |
| `farm_field` / `farm_harvest` | 10.9 to 13.9 s / 5.2 to 10.3 s | 10.3 to 13.3 s / 5.2 to 8.7 s |
| `shelter_alone`, `shelter_ledge`, `shelter_blocked`, `give_bread`, `follow_walk` | done 5 in each (the first four; `follow_walk` has no job at its end), nobody hurt | The same |
| `shelter_short`, `craft_torch` (cases that are to fail) | failed 5 in each | failed 5 in each |

`camped` and `enderman_angry` have lost trials before (9 of 10 and 26 of 30 alive, 4 of 10 and 7
of 20, in "the older cases on the build with the new jobs" of 2026-12-03); five trials do not
tell the two builds apart. What the jobs of these 45 cases broke, how much of it their paths
broke and what they placed were the same ranges on both builds in every case that reports them
but three: `drown_flowing` (22 to 40 broken with 0 to 4 by paths before, the failed trial among
them; 40 and 0 after), `obtain_birch` (24 to 25 with 0 to 1 by paths; 24 to 27 with 0 to 3) and
`drown_flowing_bare` (four trials counted after). Drops were left on the ground in
`drown_flowing_noblock` only: in one trial before, in two after (3 and 2 drops), where the walk
back was unsettled 2 and walk 3 before, unsettled 4 and walk 1 after. In the sweep on
`2ed2e91c…` a plan was cut twice, and no job ended `no progress` or `too many replans`.

**Open**:

- `did not land` (a wait of 2 s after a dig down or a pillar) was logged in 3 of the 5 runs on
  `2ed2e91c…`, at the same cells; not looked into.
- Read from the code and not seen on the server: a path breaks by hand when the tool is in the
  pack and not the hotbar (a `mine` step brings its tool out of the pack; a path does not), and
  the planner's price for a block still comes out about three times too high when the bot holds
  something that is no tool for it (the held item's progress scaled by the speeds alone: about 37
  ticks for stone with an ingot in hand and a stone pickaxe in the hotbar, against about 11).
- One trial of `drown_flowing_bare` on `2ed2e91c…` was still running when the case ended, after
  `no path` to a block under the water; not looked into.
- The step for the ore took 18 to 45 s in the five runs on `2ed2e91c…` (32 to 39 s and once 101 s
  on `ce2edaa6…`); what makes the difference was not read.
- The eight logs take 39 to 46 s, about as long as before: places to stand are not planned for a
  whole tree, and a log is broken by hand (61 ticks, logged once).
- The generated world was run at one place, peaceful, by day. Nobody has watched these builds
  from a client.

## 2026-12-04: digging with a way back, one gather for the steps ahead, drops gone for where they land

What was changed after the numbers below (the entry after this one), and what the same cases gave
then. Nobody watched from a client: everything here is from the server log and the decision log.

Build `9c5253ed6fe69b2b9d796f1348780fb33e32b1942672c8ea32d0ba7a5b424485`, 5 trials each, no deaths,
nobody hurt, every job done. "Before" is the build named in each row's note, or the table below.
The other builds named: `51a6d02f39794a6100aaf9b3d8d5dacb9d07790731f55ad4ed953a047b0e6522` (all
but the last four changes) and `1a3d0f8789095d7ba6d81cf1cfef5a3e369b670c340d9b5f1832d2fa20089eb4`
(all but the walk back up at the end of an obtain).

| case | before | on this build |
|---|---|---|
| `gather_dirt` | 14.2 to 15.6 s, 13 to 14 broken, walk back: none 5 | 12.9 to 14.6 s, 12 broken, level -3 to -2, walk 5 |
| `gather_stone` | 13.7 to 17.7 s, none 3, walk 2 | 12.9 to 13.2 s, 16 broken, level -3, walk 5 |
| `gather_cave` | 28.1 to 76.6 s, three bots on the room's floor, two hurt, two gave up short | 21.4 to 27.0 s, 24 of 24 in all five, level -2 to -1, walk 5 |
| `gather_deep` (16 stone under two of dirt; on `9d4bbeb6…`: 17.6 to 19.4 s, level -5, none 5) | | 20.4 to 24.1 s, 19 to 20 broken (4 to 5 by paths), 4 placed, level 0, walk 5 |
| `gather_logs` | 30.1 to 31.9 s | 30.2 to 31.6 s |
| `gather_tall` | 43.5 to 47.9 s, 7 to 8 dirt placed, one bot left six up with no way down | 40.8 to 43.8 s, nothing placed, walk 5 |
| `obtain_stone_pickaxe` | 22.2 to 24.4 s, 4 steps | 21.4 to 23.3 s, 4 steps |
| `obtain_iron_pickaxe` | 101.0 to 124.7 s, 12 to 13 steps, six or seven gathers | 91.2 to 96.7 s, 9 steps, three gathers (8 logs, 13 stone, 3 ore) |
| `obtain_far_table` (new; on `51a6d02f…`: 95.9 to 107.5 s, 10 steps, logs twice) | | 93.1 to 95.2 s, 9 steps |
| `obtain_deep` (new; on `51a6d02f…`: 3 steps in three trials of five, `gather 8` then `gather 1`, 4 to 5 placed, none 3) | | 19.9 to 20.9 s, 2 steps in all five, 3 to 4 placed, walk 5 |
| `obtain_furnace_pit` (new; on `1a3d0f87…`: level -2, none 5) | | 14.1 to 14.3 s, level -1, walk 5 (`pillar 1` after the smelt) |
| `gather_stray` (new; on `51a6d02f…`: 14.2 to 24.8 s, the sapling fetched in four trials of five, in one of them with 4 cobblestone placed and the dirt under it dug) | | 10.1 to 12.0 s, the sapling left, nothing placed |

Guards on the same build: `gather_edge` 28.9 to 30.2 s, `gather_pack_tool` 6.4 to 6.9 s,
`obtain_stone_tool` 37.4 to 41.9 s in 3 steps, `drown_mining` 45.5 to 58.5 s with 40 of 40 in all
five and nobody in water at the end, `gather_pond` 92.2 to 105.2 s with 4 of 4 (way back
`unsettled`: the bot ends in the water).

**In the generated world** (the world reset to its template, one bot at -40.5 69 6.5 with
nothing, peaceful, `obtain iron_pickaxe`; one run per build):

| build | steps | time | broken (by paths) | placed | level | walk back |
|---|---|---|---|---|---|---|
| `9d4bbeb6…` (before any of this) | 12 | 156 s | 42 (18) | 8 cobblestone, 4 dirt | +1 | walk |
| `51a6d02f…` (the dig, the look ahead, the drops; arenas all passing) | 13 | 188 s | 53 (19) | 9 cobblestone, 6 dirt | -3 | none |
| `9c5253ed…` | 9 | 143 s | 45 (21) | 6 dirt | -4 | walk |

The run on `51a6d02f…` is why the last four changes exist: the arenas passed and the world did not.
Read from its log: `gather 4 *_log` and four more after the furnace (a crafting table stood near
the spawn, was counted on, and a new one was made out of a log twenty blocks off); `gather 13
stone`, then `gather 2`, `2` and `1` (each walk out of the dig was a pillar of the cobblestone
just dug); two walks of seven blocks up during the dig for stone, three and two of them pillared,
to items that were not its drops (which ones was not logged; the inventory ended with four
saplings); and the pickaxe made beside the furnace in the ore's hole. Each got a case above.

What was changed, in the order it was built:

- **Where a gather digs**: a block under the level the job started at is taken only
  if the bot can still walk back up from where its drop will lie, a block over an open drop of more
  than three, water or lava is not taken, and a gather that ends with no way back paths out.
- **What an obtain gathers**: a gather takes what the steps after it need of the same blocks; the
  fire is planned on logs and coal, not on the planks and sticks of the tools; a gather sent for an
  item breaks a few more blocks when a path used some.
- **Drops**: a collect goes to where an item comes to rest. The tall tree's 7 to 9 placed blocks
  were all walks to drops still in the air over a branch; every log was in reach from the ground
  (the plans' goals are in the log line now, which is how that was read).
- **After the run in the world**: a station beside the start is not counted on after the first
  gather; what an obtain's gathers are for is held back from its paths; a gather's collect goes
  for its own drops only; an obtain walks back up at its end.

**Open**:

- The generated world was run at one place, peaceful, by day: once on each earlier build, three
  times on the last. The blocks its walks break (17 to 23) are the way down to the ore and to
  the drops there, and the blocks placed are the way back out (read from the plans of the run on
  `9c5253ed…`: `pillar 6` out of the first ore's hole toward the next). Its time is not shorter
  than before. Nobody has watched these builds from a client.
- A drop was left on the ground in two trials of the last sweep (one of the five of `gather_dirt`,
  one of `gather_stray`: `1 drop left on the ground`), which the sweeps before a gather went for
  its own drops only did not show in those cases. A drop one collect missed was outside every
  later one; the last collect now looks around every block the job broke (the entry's last
  paragraph).
- The first `obtain` of a server's run takes about 30 ms of a tick to rank the recipes (on the
  builds before the last, every obtain did: 24 to 42 ms).
- The walk out at the end of an `obtain` was seen in `obtain_furnace_pit` only, one block of
  pillar. On a furnace it stood on, a bot could not pillar at all (`placing failed`: the click
  opens the furnace); the case was changed to put the furnace in the wall.
- Places to stand are still not planned for a whole tree or seam, a drop on leaves still costs a
  climb, and walking is not counted (it is from the entry above on).

**The build after the sweep**, `81ccf77f5a4da770bfc947b7fba0369de9f63c973a8bc20b44d8ca46dae4db11`:
the last collect of a gather looks around every block the job broke,
`bot_status` counts what a job holds back, and the tool text of `obtain` says what it does at its
end. On it, 15 trials each: `gather_dirt` 12.8 to 19.0 s, no drop left, 12 dirt in hand in 14
trials and 10 in one (2 placed on the walk out), walk back 15; `gather_stray` 10.2 to 22.0 s, no
drop left, 12 cobblestone in 14 and 11 in one (1 placed), walk back 15, nothing placed toward the
sapling, which was in the inventory at the end of two trials (where it lay then was not looked
at). 5 trials each: `obtain_deep` 2 steps in all five, walk 5; `obtain_furnace_pit` level -1,
walk 5. The table above was not run again on this build.

**The last build**, `ce2edaa6936d1b11a95994231832594410aa303729eb1f1a6ffbd8f842f31a8b`, adds two
of the open points below: a plain `gather` holds back from its paths what its blocks give, and
the recipes are ranked once for the server's run. Every case above was run again on it, 5 trials
each, no deaths, nobody hurt, every job done, walk back 5 of 5 where the bot does not end in
water:

| case | on `ce2edaa6…` |
|---|---|
| `gather_dirt` | 12.9 to 17.3 s, 12 dirt in hand in all five |
| `gather_stone` | 13.0 to 16.2 s, 16 cobblestone in all five |
| `gather_cave` | 21.4 to 24.4 s, 24 of 24 |
| `gather_deep` | 20.8 to 25.1 s, 3 dirt placed and no cobblestone, 16 or 17 cobblestone in hand (before: 15 or 16, one pillared with) |
| `gather_logs` / `gather_tall` / `gather_edge` | 29.9 to 32.1 s / 40.7 to 44.5 s, nothing placed / 28.4 to 29.8 s |
| `gather_pack_tool` / `gather_stray` | 6.3 to 6.6 s / 10.2 to 18.1 s, nothing placed |
| `obtain_stone_pickaxe` / `obtain_stone_tool` | 21.7 to 25.7 s / 35.1 to 41.9 s |
| `obtain_iron_pickaxe` / `obtain_far_table` | 93.9 to 101.2 s / 93.3 to 99.4 s, 9 steps in all ten |
| `obtain_deep` / `obtain_furnace_pit` | 20.0 to 20.9 s, 2 steps / 14.1 to 14.3 s, level -1 |
| `drown_mining` / `gather_pond` | 43.0 to 51.6 s, 40 of 40 (way back unsettled 2, walk 3) / 92.8 to 103.4 s, one drop left in one trial |

`choosing the next step took` was logged once in the server's run (31 ms, the first obtain), not
once a job. The generated world on this build, three runs, each after a reset to the template:
9 steps in all three; 149, 164 and 164 s; 40, 47 and 45 blocks broken (17, 23 and 21 by paths);
3, 9 and 9 blocks placed (dirt, and 2 granite in one), no cobblestone; ended 1, 2 and 2 blocks
over where it started; walk back in all three. Against the one run before any of this (12 steps,
156 s) the steps and the cobblestone are fewer and the time is not: the dig to the ore and the
30 s of the smelt are most of it.

## 2026-12-04: what a job costs and where it leaves the bot (the numbers before a plan)

A player who watched `gather` and `obtain` from a client said each job ends but is not done the
way a player would do it (the entry below). DESIGN.md 5.2 now says what is missing (a plan for the
set of blocks; amounts added up across an `obtain`). Before any of that is built, the cost is
counted: a job that broke or placed a block reports `blocks_broken`, `path_broke`, `level` and
`way_out` (DESIGN.md 5.4), and `tools/scenario.py` prints them. Nothing a bot does was changed.

Build `9d4bbeb6527f7fcbe7c4ef572015c7cb28993c3b58dea6754d80e926976894a3`, 5 trials each, no
deaths, every job ended. "Level" is the bot's height at the end against the start; "walk back" is
whether it can get to the starting height on foot with nothing broken or placed.

| case | time | blocks broken (by its paths) | placed | level | walk back |
|---|---|---|---|---|---|
| `gather_dirt` (12 dirt by hand) | 14.2 to 15.6 s | 13 to 14 (2 to 3) | 0 | -3 | none 5 |
| `gather_stone` (16 stone under the bot) | 13.7 to 17.7 s | 16 (0) | 0 to 1 | -2 to -1 | none 3, walk 2 |
| `gather_cave` (new: 24 stone, a room six high under a roof of three) | 28.1 to 76.6 s | 23 to 29 (0 to 6) | 0 to 13 | -9 in three, -2 in two | none 4, walk 1 |
| `gather_logs` (two trunks of four) | 30.1 to 31.9 s | 8 (0) | 0 | 0 | walk 5 |
| `gather_tall` (new: a trunk of seven with a branch of three, 10 logs) | 43.5 to 47.9 s | 10 to 11 (0 to 1) | 7 to 8 dirt | 0 in four, +6 in one | walk 4, none 1 |
| `obtain_stone_pickaxe` | 22.2 to 24.4 s | 7 (0) | 0 | 0 | walk 5 |
| `obtain_iron_pickaxe` | 101.0 to 124.7 s | 24 to 29 (0 to 3) | 0 to 2 | 0 to 1 | walk 5 |

- **Dirt and stone from the ground**: the bot ends one to three blocks down in what it dug. From
  the dirt pit it cannot walk out, every time; from the stone it can in two of five.
- **A cave under the stone**: three of five bots ended on the floor of the room (y 92), two of
  them hurt once, two giving up short (`broke 20 of 24` and `21 of 24: gave up after 4 blocks it
  could not break: moved out of reach`). The two that stayed in the roof ended two blocks down,
  one with a way back.
- **A tall tree**: 7 or 8 blocks placed for ten logs (a pillar beside the trunk up to the branch
  would be about four: an estimate, not run). One bot ended on top, six blocks up, with no way
  down on foot.
- **`obtain iron_pickaxe`**: 12 steps in four trials and 13 in one, six or seven of them
  gathers: logs, 8 stone, then two or three more gathers of 2 or 3 stone each (furnace, sword,
  pickaxe), ore, logs again. A stone pickaxe takes one gather of each.

On `3de6fd95b4956d01a9a8c133a86296687e0dcaaeed1091feb1a5d8a31ea80015`, the first build with
these counts, the same cases gave the same picture (dirt: none 5; tall tree: 8 to 14 placed; iron
pickaxe: 12 steps in four trials, 14 in one). Two things were wrong with it and are why the table
is from the build after: a bot standing at the edge of its cell over a dug one got `unsettled`
(one of five in `gather_stone`; the cell that holds the bot up is now looked for), and
`gather_cave` stopped at 90 s with two jobs still running (150 s now).

**Open**: all of it; these are the numbers a plan for the set of blocks and an `obtain` that adds
its amounts up are to be compared with. Not counted: how far the bot walks, and the time spent
walking against the time spent breaking. The cases are arenas: `obtain` in the generated world
was watched from a client only (the entry below), and the look for a way out, which runs on the
server thread when a job ends, was timed only here (never over 10 ms, the mark at which it is
logged); on a hillside it looks at up to 6000 cells.

## 2026-12-03: the menu, follow and give with a real player

Build: `Karakuri.dll` SHA-256 `b7e45ecf8d10411120cd46d83dd58046b2c7b0416a9647a4ba3e6a1b9174ea83`.
One player joined the test server with a Bedrock client on the same machine (the client's exact
version was not recorded), peaceful, daytime, the generated world. A bot (`vex`) with 8 bread
stood at the spawn. The player drove it from `/kr menu` only and reported what they saw; the times
are from the server log.

| Check | Seen by the player | In the server log |
|---|---|---|
| `/kr menu` | The form opened: the list of bots, then `vex` and its buttons, which did what they say | |
| "Come to me" | (among the buttons that worked) | `goto (-62,69,22)` started 22 s after the player joined, `done: 0 replans` 26.6 s later: the player had walked about 65 blocks from the spawn |
| "Follow me", the player walking around | The bot came along | `follow <player>` started; it ran 35 s, until the give replaced it |
| "Give me an item…", bread, 3 | Three loaves reached the player | `give 3 bread to <player> done: dropped 3 bread in front of <player>; <player> picked up 3`, 2.4 s |

The first time these jobs ran beside a real player, and the first time the forms were opened.
Then the other buttons, one by one:

| Button | Seen by the player | In the server log |
|---|---|---|
| "Stop", during a follow | The follow ended, `vex: stopped` in chat | |
| "Get an item…" and "Gather blocks…", dirt | The dirt was gathered, but slowly to watch: a block broken, the bot turning to face ahead again, a wait, the next block | `obtain 13 dirt` done in 25 s, `gather 12 dirt` in 17 s: 1.4 to 1.9 s a block, where breaking dirt by hand takes 0.75 s. After every block the gather walks to its drop and waits half a second |
| "Craft…", torch | `vex: crafting 1 torch` in chat and nothing made; the chat did not say why | `craft 1 torch failed: cannot make torch: short of 2 bamboo, 1 charcoal`, at once |
| "Eat" | It ate | `eat done: hunger 20` |
| "Sleep" | `vex: going to sleep`, then the bot only faced ahead; the chat did not say why | `sleep failed: beds only work at night` |
| "Take shelter" | It walled itself in and left one side open, and stopped there | `shelter started`, and no end for 79 s, until the sleep replaced it. The job clicked at a cell that took no block for as long as it ran |

What that led to, on `9ed22e8e5d27b708b1ee154acb085beb42ec3d48f561ecfa53e151420005494a` (the
commits "Tell the player in chat how a job from the menu ended" and "End a shelter that cannot
close a cell, naming the cell"):

- A job started from the menu tells the player how it ends (`vex: failed craft 1 torch: cannot
  make torch: …`, `vex: done …`); a job that was stopped or replaced says nothing more. Seen by
  the player on that build, in white in the chat: `vex: done goto (-64,70,22): 0 replans` after
  "Come to me", `vex: failed craft 1 torch: cannot make torch: short of 2 bamboo, 1 charcoal`
  after "Craft…", `vex: failed sleep: beds only work at night` after "Sleep" by day.
- A shelter gives a cell six clicks and then ends, naming it. `shelter_blocked` (a second bot
  standing in the cell east of the bot, 20 dirt, `shelter`), 5 trials each: on `b7e45ecf…` 5 still
  running at 40 s; on `9ed22e8e…` 5 `failed` after 5.0 to 5.5 s with `4 gaps left open at …: no
  block could be placed at (1001,101,1000) (is somebody standing there?)`. With nobody in the
  way, one run on that build: `shelter done: sheltered at (1000,101,1000)`.

- The gather's walk to every drop, on `12af020f931d816114e81acf218ede5ae6f1573ecd5ee3218683d0dde030bfe1`
  (the commit "Pick a gather's drops up once for a run of blocks"): the drops are gone for after
  eight blocks, before the next block is more than four blocks from the bot, and at the end.
  5 trials each, against the counts on `9ed22e8e…` (dirt) and `b7e45ecf…` (the others, 10 trials):

  | Case | Before | `12af020f…` |
  |---|---|---|
  | `gather_stone` (16 stone, a stone pickaxe) | 22.6 to 28.6 s | 13.7 to 15.6 s |
  | `gather_logs` (two trunks of four, four blocks east and west) | 39.6 to 45.5 s | 29.9 to 31.8 s, `broke 8 of 8`, `+8 oak_log` in all five |
  | `gather_edge` (a trunk 20 blocks off) | 29.4 to 31.4 s | 28.9 to 30.1 s |
  | `gather_dirt` (12 dirt by hand, new case) | 19.6 to 21.9 s | **20.2 to 23.1 s: no faster.** The first eight blocks go in 7 s from where the bot stands, with no turn or wait between them; then the drops lie in the holes, and the walks to them dig (`2 blocks to break`, 16 to 18 dirt in the pack for 12 asked) |
  | `drown_mining` (40 stone, 90 s) | 3 of 5 done in 83 to 85 s | 3 of 5 done in 72.5 to 83.3 s |
  | `gather_pond` (180 s) | 10 done in 98.0 to 105.8 s | 5 done in 96.6 to 103.8 s, a drop left in two |
  | `obtain_iron_pickaxe` | 10 done in 121 to 142 s | 5 done in 104.2 to 116.2 s, 12 or 13 steps |
  | `obtain_stone_pickaxe` | 5 done in 25.8 to 29.8 s | 5 done in 22.6 to 26.6 s |

  On the way: with the collect's radius left at 6 blocks, `gather_logs` ended `broke 8 of 8; 2
  drops left on the ground` (3 in one) in 5 of 5: the walk to the drops under one trunk took the
  bot out of range of the other's. The radius of a run's collect is 10.

- The three points that were left open, on `06153de66d2c2aec4b1e7b8453275a42a48ccaab2f2c7ecb35c9153b4418401d`
  (the commits "Take the blocks whose drops a gather can get at first" and "Name what can be
  gathered when a craft is short") and on `3e5b39aca0b0f36af2cadeae57055cc81035369e3a9d4513fca6f841c852238f`
  ("Build a shelter beside a cell somebody stands in"; the gather and the plan are the same in
  both). Nobody watched: the counts are from scenarios, 5 trials each unless said.

  - **Dirt.** On `12af020f…` every `gather_dirt` broke `dirt` only, through the grass over it, and
    ended with 16 to 18 dirt for 12 asked: each drop lay in a cell closed in under the grass, and
    the way to it was a block of grass dug. A gather now takes a block with a face open to where
    the bot is before one without (within a shell, as before), and goes for the drop of one it
    broke through its cover at once; that puts the bot in the hole, where the blocks around it
    drop at its feet.

    | Case | `12af020f…` | `06153de6…` |
    |---|---|---|
    | `gather_dirt` (12 dirt by hand) | 20.2 to 23.1 s, 16 to 18 dirt | **14.2 to 16.2 s**, 13 or 14 dirt (breaking 12 by hand is 9 s); on `3e5b39ac…` 14.3 to 16.1 s |
    | `gather_stone` | 13.7 to 15.6 s | 13.7 to 16.1 s |
    | `gather_logs` | 29.9 to 31.8 s, `+8 oak_log` in five | 29.9 to 31.5 s, `+8 oak_log` in five |
    | `gather_edge` | 28.9 to 30.1 s | 28.5 to 30.3 s |
    | `gather_pond` | 5 done in 96.6 to 103.8 s, a drop left in two | 5 done in 92.8 to 104.2 s, a drop left in three |
    | `drown_mining` (90 s) | 3 of 5 done in 72.5 to 83.3 s | 6 of 15 done in 77.2 to 87.8 s, 8 still running, 1 stopped by the surface reflex after 85 s; 15 alive and unhurt. The case ends around its time limit, and these counts do not tell the two builds apart |
    | `obtain_iron_pickaxe` | 5 done in 104.2 to 116.2 s | 5 done in 107.8 to 121.2 s, 11 to 13 steps |
    | `obtain_stone_pickaxe` | 5 done in 22.6 to 26.6 s | 5 done in 21.8 to 23.1 s |
    | `obtain_stone_tool`, `gather_pack_tool` | (not run on that build) | 5 done in 40.2 to 47.8 s, 4 or 5 steps; 5 done in 6.3 to 7.0 s |

  - **Torch.** `craft` plans with the recipes in the order `obtain` uses: what leads back to
    something that can be gathered first, and of a slot's alternatives one that is gathered before
    one out of a furnace. What is missing is listed with what else would do. `craft_torch` (new
    case: `kr craft <bot> torch`, nothing in the inventory), 5 of 5: `missing ingredients; torch
    needs 1 coal (or similar), 1 stick; even with ingredients=true it is short of 1 acacia_log (one
    way of several), 1 coal (or charcoal)` (on `3e5b39ac…`; `06153de6…` said `(or another kind)`,
    which is not true of every material named that way). The menu's craft runs with ingredients
    on and ends `cannot make torch: short of …` with the same list; that line was not read. The
    plan takes about twice as long as it did (`craft plan for 1 stone_pickaxe: 3 steps`, 9.6 to
    12.5 ms; 5.3 to 6.1 ms for a wooden pickaxe from logs before), a quarter of a tick.
  - **Shelter.** Before the first block the job looks for a mob or a player in the cells it has to
    close, and builds in the nearest cell where there is none; if a cell takes no block later, it
    moves once more, then ends naming the cell as before. `shelter_blocked` (a second bot in the
    cell east of the bot) on `3e5b39ac…`, 5 of 5: `shelter done: sheltered at (999,101,1000), out
    of the way of somebody who stood beside it` after 5.9 to 6.3 s, one step west (`plan found: 1
    steps` 0.1 s after the start), the bot closed in, the other 1.9 blocks from it and outside. On
    `9ed22e8e…` it was 5 `failed` with four gaps left. `shelter_alone` (new case, nobody beside
    it), 5 of 5: `sheltered at (1000,101,1000)` after 5.5 to 5.8 s, 10 dirt, where it stood.
    On `06153de6…` the other bot was not found at the start (it was looked for among the entities
    of a box, which did not hold it; players are now asked for as well): the job closed what it
    could for 5 s, then moved, and ended closed in on the diagonal after 10.3 to 10.6 s.
  - **Shelter at a ledge.** From a client on `3e5b39ac…`: "Take shelter" with the bot at the edge
    of a step (the ground a block lower on its east side) put up three sides and left the east
    one and the roof open; after 15 s `shelter failed: 4 gaps had nothing to place against at
    (-43,69,3); inventory -6 dirt`. The wall cell there had air under it and the bot's own cell
    beside it. The job now closes the ground under the four sides first (it has the block the
    bot stands on beside it). On `146d31b988029fc6cfd69c563692ae148c03df6094818639a7e4893c7b6de9f1`,
    `shelter_ledge` (new case: the ground a block lower along the east side), 5 of 5:
    `sheltered at (1000,101,1000); inventory -11 dirt` after 6.0 to 6.3 s, the bot closed in.
    `shelter_alone` 5 of 5 after 5.5 to 5.8 s with 10 dirt and `shelter_blocked` 5 of 5 after 5.9
    to 6.4 s, as before. The case was not run on the build before. At the ledge itself, from the
    console, with the three sides of the failed try still standing: `sheltered at (-43,69,3);
    inventory -5 dirt`, the bot closed in.

  - **From a client on `146d31b9…`.** The shelter at the ledge closed, and again after its walls
    were broken (`sheltered at (-43,69,3); inventory -14 dirt`, 7.5 s for 14 blocks: about twice
    as long a block as in the scenarios, not looked into). With the player a block beside the bot
    it moved a cell and closed. With the player stepping into a wall cell while it built, the
    other sides were closed and it ended `out of blocks with 1 gaps left; inventory -10 dirt`: it
    had ten, and the count was only of the gaps up to the first it had no block for. Every
    shelter after that, with no block at all, said the same. The torch line in chat was as
    above. `gather 12 dirt` took 16 s and left the bot two blocks down in the pit it had dug
    (`pos -43.5, 67.0`).
  - **Short of blocks.** The job counts the gaps before the first block and does not begin with
    fewer blocks than gaps. On `12f664d2920dda5d2661e818ef5203acdf17e2372f3e26ddc1018402cc352772`,
    `shelter_short` (new case, 4 dirt), 5 of 5: `shelter failed: needs 10 blocks at
    (1000,101,1000) and has 4 in the hotbar (dirt, cobblestone and the like)`, the 4 kept.
    `shelter_ledge`, `shelter_alone` and `shelter_blocked` 5 of 5 done, as before.
  - **`obtain 1 iron_pickaxe` watched from a client** on `146d31b9…` (done after 8 steps, 114 s):
    for logs higher up the bot pillared, then placed blocks sideways and walked along them to
    another part of the tree; for stone it dug straight down, with nothing looked at under it.
    Each step ends, but the way they are done is not how a player would do the whole task.

**Open**: a gather digs where the blocks are nearest and ends where that leaves it (in a pit, or
at the bottom of a shaft): nothing weighs what the place is like for the next job or what is
under a shaft. Somebody stepping into a wall while a shelter is built costs the blocks already
placed (the job moves and begins again, or says what it is short of): not seen on the new build.
Not run: a shelter with a monster in a wall cell, over a drop deeper than a block, or with the
bot on a slab. A missing log is named as one kind (`acacia_log (one way of several)`).

**Not seen**: a name or a count typed wrong into a form; how close the bot stays in a follow,
measured; a second player; a client on another machine.

## 2026-12-03: a gather that keeps out of water under the ground, and what it counts

Builds: `8478ff6789ad56826512174ab72ca9a2101d56e8b59d5d082c474dbecace2ee7` (the commit "Keep a
gather from breaking into water under the ground") and
`b7e45ecf8d10411120cd46d83dd58046b2c7b0416a9647a4ba3e6a1b9174ea83` (with "Count the blocks a
gather's own path broke" on top).

A `gather` no longer takes a block that has water or lava over it, or beside it with something
solid over the block (`core/Niche.h`, `letsLiquidIn`); when only such blocks are left it ends
saying so. On open ground (sand on a beach) water beside a block is left alone.

| What | Before (`fa340504…`, the section below) | `8478ff67…` |
|---|---|---|
| `obtain cobblestone 128` from nothing at the spawn, the world reset, peaceful, by day; one trial | The job stopped under water at (37,56,24), twice; the bot drowned the first time | **`done: has 140 cobblestone after 5 steps`** (`gather 4 *_log; craft 1 wooden_pickaxe; gather 128 stone,cobblestone; craft 1 stone_pickaxe; gather 96 stone,cobblestone`), 6.8 min, no reflex, 20 health, the bot at (33,54,16) |
| `drown_mining`, 5 trials (40 stone around a column of water, 90 s) | 5 alive, the gather still running at the end | 5 alive and unhurt; 3 `done` with `broke 40 of 40` in 83 to 85 s, 2 still running |
| `drown_flowing`, `_noblock`, `_bare`, 5 trials each | 5 alive and unhurt, enclosed, the gather stopped by the reflex | The same: the water of these cases falls on the bot's own column as the case starts |
| `gather_stone`, `gather_edge`, 5 trials each | 10 of 10 `done` | 5 of 5 `done` (25 to 28 s; 30 to 31 s) |

`gather_pond` with the case's time raised from 120 s to 180 s: 10 of 10 `done` in 98.0 to 105.8 s
(and 5 of 5 in 92 to 105 s under the old limit on the same build). The two lanes "still running at
120 s" of the section below were slow, not stuck: in the lane read, the time goes into breaking
logs from the water and into searches that end `no path` (1.3 to 1.6 s each).

**The count.** `gather_logs` on `8478ff67…`: 3 of 5 ended `broke 7 of 8: no more *_log …` with
`inventory +8 oak_log`: the path to the top of a trunk broke a log on its way (`1 blocks to
break`), and only blocks the job mined itself were counted. A block of the kind that was beside
the bot when the last one was chosen and is gone now counts too. On `b7e45ecf…`, 10 trials each:

| Case | Result |
|---|---|
| `gather_logs` | 10 `done` in 39.6 to 45.5 s: 9 `broke 8 of 8`, **1 still `broke 7 of 8`** (not looked into) |
| `gather_edge` | 10 `done`, `broke 4 of 4`, 29.4 to 31.4 s |
| `gather_stone` | 10 `done`, `broke 16 of 16`, 22.6 to 28.6 s |
| `obtain_iron_pickaxe` | 10 `done` in 121 to 142 s, 12 to 14 steps |

**Not seen**: a second place in the generated world; lava; a gather that ends because only blocks
beside water are left; task C by an agent on these builds.

## 2026-12-03: an agent with clear, fill, farm, follow and give

Build: `Karakuri.dll` SHA-256 `fa340504d20b65f8f3f2f2f571a47aa346e96c826973aad778e1df9d228dd179`.
One agent run with [`tools/help_run.py`](../tools/help_run.py) (new; prompt in
`tools/help_prompt.txt`), peaceful, daytime. The script builds a flat pad over the spawn area with
a block of stone on it, a pit in it and grass for a field beside a block of water, and puts a
stand-in player (a second bot, ann) on it. When the agent's bot is in the world it is given a
wooden pickaxe, a hoe, 9 seeds, 8 dirt and 4 bread, and ann asks in chat, one message each: clear
the stone, fill the pit, tend the field, follow her and hand her 2 bread when she says she has
stopped. She walks 15 blocks and back when the follow starts. The prompt does not say what she asks.

`PASS: clear yes, fill yes, farm yes, follow yes, give yes, deaths 0, spawns 1, jobs started 5 (0 failed)`

From the decision log and the agent's report: `clear_area` broke 8 stone, `left 0`; `fill_area`
placed 4 dirt, `left 0`; `farm` tilled 9, planted 9, `growing 9`, `bare 0`; `follow` ran 32 s and
was replaced by the `give`, which reported 2 bread gone and 2 received by ann. About 22 tool
calls. The first use of these five tools by an agent.

| Feedback | Status |
|---|---|
| `follow` says nothing about how it goes: no distance in `bot_status`, no event when the bot falls behind | Open. The script does not measure the distance either: "follow yes" is the job having started |
| `wait_for_event` without a bot filter returns the other bot's `job_finished` too, and chat matches any filter | Open |
| `after: 0` on the first wait may return events from before the spawn | Open |
| The scaffold policy counts the dirt given for the pit as placeable: on rough ground a `goto` could spend it | Open (`set_scaffold keep` is the way to hold it back) |

**Also on this build**, with no agent:

- `obtain cobblestone 128` from nothing at the spawn, a third time (world reset; the same place,
  so the same water): `craft 1 wooden_pickaxe`, `gather 128`, `craft 1 stone_pickaxe`, `gather 89`,
  and 2.2 min into that gather the surface reflex stopped the job under water at the same spot.
  This time `closed the water off over its head at (37,56,24)` 1 s later and the reflex was over
  in 2 s: **alive at 20 health, the order stopped** (`the job took it under, so it is not
  resumed`). The 128 in one order have still not been seen; the order was not given again.
- `gather_pond`, 10 trials: 10 alive and unhurt, **8 `done` in 91.5 to 102.5 s, 2 still running at
  120 s** (10 of 10 on `7b590247…`). Not looked into.

**Not seen**: these jobs beside a real player; a second run; `follow` measured.

## 2026-12-03: tasks A, C and B with an agent, on the builds with `obtain`

Build: `Karakuri.dll` SHA-256 `81b9e270051694cdab53e1afa0dbc1520f5d2380f998ab8e8b9f1f6c34be8c62`
(the commit "Wait twice as long after each stop before a job is taken up again"). One agent run
each with `tools/iron_run.py` and `tools/chest_run.py`, the prompts unchanged, world reset before
each, peaceful, daytime. The agent is a headless Claude Code with the karakuri tools only.

| Task | Result (the script's line, from the decision log) | What the agent called |
|---|---|---|
| A, an iron pickaxe from nothing | `PASS: iron pickaxe after 4350 ticks (3.6 min of game time), deaths 0, spawns 1, jobs started 1 (0 failed)` | One `obtain iron_pickaxe`: 12 steps (logs, wooden pickaxe, stone, furnace, stone, stone pickaxe, stone, stone sword, iron ore, smelt 3, 4 more logs, iron pickaxe). About 11 tool calls; the three runs before took 9 or 10 jobs each, and the fourth 19 calls |
| C, 128 cobblestone to the chest a player asks for in chat | `PASS: chest at 4,61,0 holds 128 of 128 cobblestone (8.1 min of game time after the request), deaths 0, spawns 1, jobs started 4 (1 failed), chat replies 2` | `obtain cobblestone 128` (**failed with 91** after 6.2 min), `obtain stone_pickaxe` (one craft), `obtain cobblestone 128` again (one gather of 40, 73 s), `chest_put`. About 22 tool calls |

No reflex fired in either run and the bots stayed at 20 health.

What failed in task C, from the server log: the obtain made a wooden pickaxe and dug until it wore
out, three times over (`gather 128`, `craft 1 wooden_pickaxe`, `gather 86`, `gather 4 *_log`,
`craft 1 wooden_pickaxe`, `gather 37`, `gather 37`), never a stone one with up to 91 cobblestone in
hand; and the third wooden pickaxe went into the pack (slot 9), where the gather did not look:
`minecraft:stone needs a better tool to drop anything; none in the hotbar`, twice, and the order
ended. The agent got out of it by asking for a stone pickaxe itself.

Feedback from the two agents:

| Feedback | Status |
|---|---|
| `obtain` makes wooden pickaxes one after another with stone in hand | Fixed in the next build (below) |
| A crafted pickaxe outside the hotbar is not used, and the failure says "none in the hotbar" | Fixed in the next build (below) |
| No sign of progress while a long `obtain` runs: `wait_for_event` on `job_finished` is quiet for minutes | `bot_status` shows the step now (below). Still no event per step |
| The first four logs were not enough: a second walk to a tree after the smelt | Open |
| A sword is made on peaceful too | Open: the rule does not look at the difficulty |
| The furnace stays under the ground (y 47) and the table at the surface; path blocks (8 dirt, 4 diorite; 28 dirt in task C) stay in the world | Open (known); the result says where they are |
| The failure lists `gather 37` twice and does not say how much each step brought | Open |
| No tool only reads what a chest holds | Open |

**After those runs**, build `1d259b63476b13be53a4e6d2c06dec9fb6d5c257557a707862cd618af8ba9a4b`
(the commits "Make a stone pickaxe when the stone for it is in hand", "Take a tool out of the pack
when the hotbar has none for the block", "Show the step an obtain is at in bot_status"). The rule
(`core/Obtain.h`): with three cobblestone in hand and no stone pickaxe, the pickaxe to make is a
stone one when the bot has none, or when 32 blocks or more are still to dig. 5 trials each:

| Case | `81b9e270…` | `1d259b63…` |
|---|---|---|
| `obtain_stone_tool`: 3 cobblestone in hand, no pickaxe, `obtain cobblestone 20` | 5 done, each with `craft 1 wooden_pickaxe` | 5 done: 4 with `craft 1 stone_pickaxe`, 1 with a wooden one (its path to the logs had placed one of the three cobblestone) |
| `gather_pack_tool`: the hotbar full of dirt, a wooden pickaxe in the pack, `gather stone 3` | 0 done: `needs a better tool …; none in the hotbar` after 0.2 to 0.5 s | 5 done in 7.0 to 9.1 s |
| `obtain_stone_pickaxe` | (5 done in 26 to 30 s, above) | 5 done in 25.8 to 29.8 s, 4 steps |
| `obtain_iron_pickaxe` | (5 done in 107 to 125 s, 12 steps) | 5 done in 100.0 to 131.4 s, 11 to 13 steps |

Over MCP on that build: `bot_status` during `obtain stone_pickaxe` read `"step": "1: gather 4 *_log"`
2 s and 12 s in and `"3: gather 3 stone,cobblestone"` 22 s in; `set_resume` with `enabled` true and
false changed `resume` in `bot_status` (the first call of that tool; with `on` for the argument it
answers `enabled must be true or false`).

**Task B on that build** (`1d259b63…`; `tools/night_run.py`, the prompt unchanged, world reset,
normal difficulty, the bot spawned at dusk with nothing; night run 20):

`PASS: deaths 0, spawns 1, day seen, logs mined after day 4`

From the agent's report: 5 logs and a wooden sword before dark; night fell 40 s after the spawn,
with a second gather running. A zombie hit the bot three times (20 to 11 health) and the fight
reflex killed it; a creeper came within 4 blocks, the flee dug the bot in and stopped the gather.
It sat the night out in the hole and came back to 16 health. After the day event the agent waited
30 s and sent a gather for 4 logs; a zombie alive in the shade hit the bot on the way and set it on
fire (16 to 12), the fight reflex killed it, and the gather finished. The agent used neither
`obtain` nor `set_resume`.

| Feedback (task B) | Status |
|---|---|
| Night fell 40 s after the spawn, and nothing says how long until night: the dusk event came before the bot existed | Open |
| `nearby_entities` does not say whether a monster is burning, in the shade or in a cave below | Open |
| A gather left 2 of its drops on the ground and only counted them | Open (known) |
| `wait_for_event` ends at 45 s: about 10 calls for one night | Open (known) |
| Nothing suggests getting food before night | Open |

**The order that failed, on that build**, with no agent: the world reset, peaceful, daytime, a bot
with nothing at the spawn, `obtain cobblestone 128`. `gather 4 *_log`, `craft 1 wooden_pickaxe`,
`gather 128 stone,cobblestone` (2.4 min, until the pickaxe wore out), then `craft 1 stone_pickaxe`
and `gather 89`: the rule did what it is for. 1.9 min into that gather the bot was under water at
(36,56,25), under the ground: the surface reflex stopped the job, and `not rising at y 56.2:
minecraft:dirt is over the bot`, every 2 s for 34 s, until **the bot drowned** with the stone
pickaxe in its hand. So the 128 were not reached in this trial either, for another reason: a
gather that digs into water under the ground, and a reflex that has no answer to a block over the
bot's own column (both in the list of DESIGN.md 7 since the task C runs; this is the first death
from the second).

**A block over the bot's own column**, after that death: build
`fa340504d20b65f8f3f2f2f571a47aa346e96c826973aad778e1df9d228dd179` (the commit "Break the block
over a bot's head when it is under water with no way up"). Where the surface reflex said `… is
over the bot` and gave up, it now breaks that block, standing on the floor when there is one, and
goes on up (eight blocks at most on one way up). 5 trials each:

| Case | `1d259b63…` | `fa340504…` |
|---|---|---|
| `drown_roofed`: a flooded room in stone, two high, two blocks of dirt over the bot and air above them | **0 of 5 alive** (drowned) | 5 of 5 alive and unhurt. In the lane read: the reflex 5 s in, `is under minecraft:dirt … breaks it to get up` 1 s later, `broke the block over its head in 79 ticks`, the reflex over 1 s after that with 126 of 300 air left |
| `drown_mining`, `drown_flowing`, `drown_flowing_noblock`, `drown_flowing_bare`, `drown_ledge` | (10 of 10 alive and unhurt in each, the section of the older cases below) | 5 of 5 alive and unhurt in each |
| `shaft_goto`, `shaft_mine`, `swim_across` | (10 of 10 `done`) | 5 of 5 `done` |
| `gather_pond` | (10 of 10 `done` in 92 to 105 s of the 120; 101.5 to 109.5 s since the pillar change) | 3 of 5 `done`, 2 still running at 120 s; no reflex fired in it, so this change was not on its way. The case has had 10 s to spare since the pillar change |

**Not seen**: the generated world's flooded cave again (the room of the scenario has one block of
dirt to break and air over it; what was over the dirt at y 58 is not known); stone overhead with no
pickaxe (by hand it takes longer than the air lasts); 128 cobblestone in one `obtain`; a second run
of any of the three tasks on these builds; an agent using
`clear_area`, `fill_area`, `farm`, `follow`, `give` or `set_resume`.

## 2026-12-03: a stopped job taken up again by day

Build: `Karakuri.dll` SHA-256 `87465964e9788f6639817177aa9f194067893da2aa17c1a427df9714f8e59ccd`
(the commit "Add a standing order that takes a job a flee stopped up again by day").

A standing order for one bot, off by default: `/kr resume <bot> on|off`, MCP `set_resume`. When a
flee ends with the bot dug in and stops its job, a job that can start over from what the bot holds
(`obtain`, the only one so far) is kept and started again 30 s after daybreak, or 30 s after the
stop by day, three times at most for one order as first built (`core/Job.h`, `resumeNow`; see the
end of this section for what it is now). The stopped job's
result says so (`resumes: true`), and `bot_status` shows the wait.

| What | Result |
|---|---|
| `resume_obtain`, 5 trials: a hurt bot at night with a skeleton 7 blocks off, `resume on`, `obtain stone_pickaxe`, the day set 20 s in | 5 done in 80 to 89 s. In the lane read: `dug in` 3 s in, `stopped: … it is taken up again by day (resume is on)`, `day broke`, 30 s later `takes obtain 1 stone_pickaxe up again (1 of 3)`, done 30 s after that |
| The generated world, normal difficulty, night from the start (13000), `resume on`, `obtain iron_pickaxe`; one trial | The bot fled a creeper 44 s in and `dug in` at 75 s; it sat out the night, 7.5 min. 30 s after daybreak it took the job up again: the table in a gap, stone, a furnace, a stone pickaxe, then a creeper by day and `dug in` again; 30 s later the second time: 3 raw iron out of a cave at y 48, and as the smelt began three zombies there: eight hits in 12 s and **the bot died, the raw iron in its hands. FAIL** (`deaths 1`) |

After that trial two more changes, and the trial again:

- `bac82e8af3fd14a558f0d877c8502420ba637a8a9c65c58034519446ea504b99` (the commit "Have an obtain
  make a sword before it goes for ore"): `obtain_iron_pickaxe` 5 done in 107 to 125 s, 12 steps
  (`… craft 1 stone_pickaxe; gather 2 stone,cobblestone; craft 1 stone_sword; gather 3 iron_ore …`),
  `obtain_stone_pickaxe` 5 done in 26 to 30 s as before.
- The same build in the generated world, night from the start, `resume on`: `dug in` 35 s in with
  three logs, the night sat out. After daybreak the job was taken up three times, 30 s apart, and
  each time a flee put the bot back in a hole within 1 to 27 s; the third stop was the order's
  last (`send it again when it is safe`). **Alive at 13 health, nothing obtained: FAIL**. What
  waited outside by day was not looked up.
- So the wait doubles after every stop now (30 s, then 1, 2, 4 and 8 min) and the order holds for
  five times (the commit "Wait twice as long after each stop before a job is taken up again",
  `81b9e270051694cdab53e1afa0dbc1520f5d2380f998ab8e8b9f1f6c34be8c62`).
- The trial once more, on `1d259b63476b13be53a4e6d2c06dec9fb6d5c257557a707862cd618af8ba9a4b` (that
  build with the stone pickaxe and pack tool changes of the section above), the world reset, night
  from the start, `resume on`: a flee 25 s in, `dug in` at (-35,61,48) 40 s in, the job stopped
  with `it is taken up again by day (resume is on)`. The night sat out, 7.9 min. 30 s after `day
  broke`: `takes obtain 1 iron_pickaxe up again (1 of 5)`, and 2 min 55 s later `done: has 1
  iron_pickaxe after 13 steps`, the stone sword among them. **PASS: the pickaxe after a night, no
  death, 20 health at the end**; the only damage in the run was a point from the fall at the spawn.
  No monster came near it after daybreak, so the longer waits and the sword were not put to use.

**Not seen**: a second trial that ends so (one of the three with the order did, and the two before it were on other
builds); a bot with a sword in a cave with monsters; the longer waits; the order giving up after
five; a second bot. `set_resume` was called over MCP once (the section above).

**Open**: what killed it is the cave, not the night. Nothing looks into the dark a gather digs
its way to, the bot goes down unarmed, and a flee under the ground has no room (11 points of
health in a fall in the fourth task C run, the same place in the list of DESIGN.md 7).

## 2026-12-03: an iron pickaxe in the generated world, without an agent

Task A's world and scoring ([`tools/iron_run.py`](../tools/iron_run.py) with `--setup-only` and
`--check-only`: the reset world, no stations within 64 blocks of the spawn), and in place of the
agent one command, `kr obtain smith iron_pickaxe`, sent again by hand when it stopped. One trial
per row; nobody watched.

Builds (`Karakuri.dll` SHA-256):

- `399c4b01d517e8e0365c1cebd5a4174408de7e32f4044ffbde1989ac08286653` (the commit "Add /kr menu,
  forms that drive a bot without typing coordinates").
- `b9f304e7cb877751bfca93f3589d180d061cb4fedd810a05e2e029803696f7ed`: a station goes into a gap
  broken into the wall when the bot has no free cell beside it (`core/Niche.h`).
- `58ad3425e51355a1a8a77b45769d3f5c4fe07ed6351cec838f3952ff6405169b`: an `obtain` passes on where
  its steps put the table and the furnace.
- `21f012cfb640e5bf27509ddd9f54c53ab6be5865b2f10dd8c2193dfc97672f87`: a path steps to the middle of
  its cell before a pillar jump.
- `50c2eb7687294302e9dda601c20655852b37c439d477797960a2506718d399af` (the commit "Leave monsters
  that shoot out of the room a flee waits for to dig in").
- `9f0dc440b627ee239b28ea3729afd85d06e4bc0737d2668a5d0ac87943abf543` (the commit "Pick a station's
  spot clear of the bot's body, and on leaves too"): where a station goes is `spotBeside` in
  `core/Niche.h`.
- `9195da0e1064a68c974b634e80a03d3501288e3dec08eac53943cfe41d44900c`: that tree with the one line of
  the flee change taken out again, for the counts before it.

| Build | World | What happened |
|---|---|---|
| `399c4b01` | Peaceful, day, the daylight cycle off (task A's setup) | **PASS: the iron pickaxe after 5259 ticks (4.4 min), no death, one job.** 10 steps: `gather 4 *_log; craft 1 wooden_pickaxe; gather 8 stone,cobblestone; craft 1 furnace; gather 3 stone,cobblestone; craft 1 stone_pickaxe; gather 3 iron_ore,deepslate_iron_ore; smelt 3 raw_iron; gather 4 *_log; craft 1 iron_pickaxe`. Every material was within the gather's 48 blocks of the spawn |
| `399c4b01` | Normal, night from the start | 48 s in, a flee from a skeleton and a zombie: 56 s of running, seven hits, health 20 to 1, then `dug in`; the `obtain` ended `stopped: the bot dug in while fleeing; send it again when it is safe`. Sent again after `time set 500`: `failed` in 0.4 s, `craft 1 wooden_pickaxe failed twice: no free spot to place a crafting_table` (the bot in its hole) |
| `58ad3425` | The same | A flee from a creeper and a skeleton, `dug in` at health 18, the `obtain` stopped. Sent again at once, in the hole, at night: the table went into a gap (`table at (-45,66,0), in a gap it broke into the wall`), then stone, a furnace and a stone pickaxe from under the ground, and `gather 3 iron_ore` `failed twice`: `pillar jump did not rise` at every replan, the bot 0.2 off the middle of its cell in a tunnel with dirt over the next column |
| `21f012cf` | The same | A spider killed with the fists (15 hits, health 20 to 16), 2.5 min of work, then a flee from three monsters: five arrows in 30 s of running and **the bot died** |
| `50c2eb76` | Peaceful, day, three bots at once from (135,63,-5), (-154,64,-114) and (5,64,166) | **None of the three.** One after 42 s: `craft 1 wooden_pickaxe failed twice: no free spot to place a crafting_table`, the bot on a leaf of the tree it had cut, with air beside it and leaves a level up. Two after 9 steps, the raw iron in hand, 1.4 and 2.5 min in: `smelt 3 raw_iron failed twice: could not reach a furnace: nothing was placed (something may be in the way)`, each bot in its tunnel 0.3 off the middle of its cell |
| `9f0dc440` | The same three places | **All three: the iron pickaxe after 2.0, 4.0 and 4.0 min**, 9 or 10 steps, no death; tables and furnaces where the bots stood (`furnace at (139,47,-17)`, 16 blocks under the ground) |
| `50c2eb76` | Normal, night from the start | Two arrows, the flee at health 12, `dug in` 4.6 s later at health 9. Sent again after `time set 500`: 34 s of gathering, then a witch: `dug in` 6 s into the flee, poisoned down to health 1. Sent again a minute later: the table in a gap, 4 s of digging for stone, the witch still there, `dug in` again. **Alive at health 1 and hunger 16 with no food, no pickaxe: FAIL** (never obtained; no death) |

**Scenarios for what was changed** (5 trials each unless said):

| Case | Before | After |
|---|---|---|
| `craft_in_hole`: three logs, the bot in a hole one block wide, `obtain wooden_pickaxe` | not run (the failure above is the same case) | 5 done in 1.4 to 1.6 s (`b9f304e7`, and again on `21f012cf`) |
| `craft_dug_in`: the same after `digin` | not run | 5 done (`b9f304e7`, `21f012cf`) |
| `pillar_offcentre`: a `goto` three blocks straight up from 0.28 off the middle of the cell, stone over the next column | 0 done: `no progress after 3 replans (3.0 blocks left)` (`58ad3425`) | 5 done in 4.5 to 4.8 s, `0 replans` (`21f012cf`) |
| `pack_unarmed`: a skeleton 9 blocks off and two zombies 8 and 9 off, 20 trials | 20 alive, 10 unhurt, health at the end 4, 11, 12, 15, 18, 19 in six (`21f012cf` and `9195da0e`, 10 each) | 20 alive, 14 unhurt, health at the end 13 and 18 in two (`50c2eb76`, twice 10) |
| `skeleton_close`: a skeleton 5 blocks from a bot at 12 health, so that the hole is dug under fire, 10 trials | 10 alive, 6 unhurt, 4 hit once or twice while they ran (`9195da0e`) | 10 alive, 10 unhurt (`50c2eb76`) |
| `smelt_offcentre`: a furnace to place from 0.3 off the middle of a cell in a corridor one block wide | 0 done: `nothing was placed (something may be in the way)` (`50c2eb76`) | 5 done in 10.5 s (`9f0dc440`) |
| `craft_in_tree`: three logs, the bot on a leaf with leaves a level up beside it | 0 done: `no free spot to place a crafting_table` (`50c2eb76`) | 5 done in 0.5 s (`9f0dc440`) |
| `skeleton_unarmed`, `zombies3_unarmed`, 10 trials | 10 alive in each, 10 and 9 unhurt (`7b590247`) | The same (`50c2eb76`) |

After the pillar change (`21f012cf`, 5 trials each): `shaft_goto`, `shaft_mine`, `swim_across`,
`gather_stone`, `gather_logs`, `gather_edge`, `clear_pit`, `fill_pit`, `fill_floor`,
`obtain_iron_pickaxe` 5 done in each, at the times of the section below; the `drown_*` cases 5
alive and unhurt in each; `zombie_cave` and `digin_zombie_3` 5 alive in each. `gather_pond` is
slower: 4 done in 101 to 105 s and one still running at its 120 s, then 10 of 10 done in 101.5 to
109.5 s on `50c2eb76`, against 92 to 105 s before. The pillars out of the pond now wait for the
bot to reach the middle of its cell.

`craft_in_hole` and `craft_dug_in` again on `9f0dc440`: 5 done in each.

A fault in the tool, found on the way: a lane was cleared up to five blocks over the grass and
the obtain cases build a pillar of six logs, so a log stayed and the next case's bot gathered it
(`+1 birch_log` in three `gather_logs` trials of the section below). The lane is cleared seven
high now. For one run (`9f0dc440`, the first of two) it was eight high, more than a `fill` takes,
so nothing was cleared: that run's `craft_in_hole`, `craft_dug_in` and `obtain_iron_pickaxe` found
the stations of the cases before them (7 steps in 68 to 74 s) and are not counted here.

**What this says**: by day and with nothing hostile the chain reached the pickaxe from four
places on land within 170 blocks of the spawn, one trial each, after the first try from three of
them had failed on where a station goes. That is four places in one world, each with trees, stone
and iron ore within the gather's 48 blocks. At night `obtain` did not finish in any of four
trials: every flee that ends in a hole stops it, which is the rule (the agent is told to send it
again), and nothing sends it again. The bot died in one of the four; each was one trial on a
different build, so they do not measure the changes. The scenarios above do.

**Not seen, or open**: a place with no tree, stone or ore within 48 blocks (the job fails there:
nothing explores; three bots moved into chunks that were not loaded yet failed at once with `no
more *_log within 48 blocks`, which was the setup's fault and says nothing about the sea they were
over); a witch (it does not burn by day and its poison reaches a fleeing bot; the
bot can neither fight it nor wait it out without food); `obtain` or any job taken up again by the
mod itself when the danger is over; a night trial that ends with the pickaxe; more than one trial a
row; the niche where the wall is something a player built (the rule only keeps away from liquids,
falling blocks and unloaded cells); `/kr menu` from a client (from the console it answers `the menu
is a form: run it as a player`, which is all that was seen of it).

## 2026-12-03: getting an item from nothing

Builds (`Karakuri.dll` SHA-256):

- `4261d02468a0f764616fa81f9b856bdcbbbc6362264792e3f9d2ddc3bacb20b7`: the first `obtain`.
- `370d969032586040a61f338ea42aac4f36a67359bf185658f65c662f051ab254`: recipes and alternatives that lead
  back to something with a known source come first.
- `0fbef38485808c1cbea782c577a0e2b29c3c3789b5a8bf0370ed5eb1798fc371` (built from the working tree
  that became the commit "Add an obtain job that works toward an item from nothing", before the
  text the MCP server describes its tools with was extended): a smelt adds another kind of fuel
  when the fire goes out with input left, and gives unsmelted input back.

New job, a command and an MCP tool: `obtain <item> [count]`. After every skill it asks
`core/Obtain.h` for the next one from the inventory as it is then (craft, gather, smelt), and runs
it; it holds no plan. It fails when the same step fails twice, or after 60 steps.

**Scenarios** (an empty inventory on a floating arena with a pillar of 12 oak logs, 45 stone and,
for the iron case, 4 iron ore; nothing else):

| Case | `4261d024` (5) | `370d9690` (5) | `0fbef384` (10) |
|---|---|---|---|
| `obtain_stone_pickaxe` | 0 done: `no recipe makes minecraft:bamboo`, 0 steps | 5 done in 26 to 32 s, 4 steps | 10 done in 26 to 35 s, 4 steps: `gather 4 *_log; craft 1 wooden_pickaxe; gather 3 stone,cobblestone; craft 1 stone_pickaxe` |
| `obtain_iron_pickaxe` | not run | 0 done: failed after 11 steps | 10 done in 114 to 132 s, 10 or 11 steps: `gather 4 *_log; craft 1 wooden_pickaxe; gather 8 stone,cobblestone; craft 1 furnace; gather 2 stone,cobblestone; craft 1 stone_pickaxe; gather 3 iron_ore,deepslate_iron_ore; smelt 3 raw_iron; gather 4 *_log; craft 1 iron_pickaxe` |

No bot was hurt in any trial.

**What the failures were**:

- The craft plan takes an item's first recipe and a slot's first alternative when the inventory
  gives it nothing to go on, and the server's first recipe for sticks is from bamboo. `obtain` now
  sorts recipes and alternatives so that what leads to a known source comes first.
- The smelt put one log in as fuel (the furnace takes one kind at a time, and the rest of the wood
  was planks and sticks by then), made 1 ingot and ended with 2 raw iron left in the furnace; the
  next gather found no ore left on the arena. The smelt now adds what else burns when the fire is
  out, and takes back what it could not smelt.

**Seen besides**: a gather for stone that came back one or two short (11 steps instead of 10); the
job asked for the rest and went on.

**Not seen**: `obtain` in the generated world (a tree, stone and ore that have to be found, at
night, with monsters); an item whose way needs more than the table has (anything from a mob, a
plant or a chest); a count above 1; a tool breaking or a death on the way; coal as fuel; an agent
using the tool (the tool itself was called once: the next section). On the arena every material is within 8 blocks.

## 2026-12-03: the older cases on the build with the new jobs

Build: `Karakuri.dll` SHA-256 `7b590247ce5abbf9876055a3029ae59759cd3a788db3f5809cb98e92b5512105`
(the commit "Add an obtain job that works toward an item from nothing"). The jobs of this day
changed code the older ones share (`place` clicks again and can name its item, `smelt` adds fuel
and gives input back, the hotbar helpers moved), so the 24 older cases were run again, 10 trials
each, and compared with the last counts in the sections below.

| Cases | Result | Before |
|---|---|---|
| `spider_armed`, `spider_unarmed`, `zombie_unarmed`, `zombies3_unarmed`, `skeleton_unarmed`, `creeper`, `zombie_cave`, `digin_zombie_3` / `_6` / `_9` | 10 of 10 alive in each, no deaths | The same or better (`zombie_cave` 19 of 20, `dig_in` at 3 blocks 9 or 10 of 10) |
| `camped` | 9 of 10 alive, 1 death | 26 of 30, 6 deaths |
| `enderman_angry` | 4 of 10 alive | 7 of 20 |
| `drown_mining`, `drown_flowing`, `drown_flowing_noblock`, `drown_flowing_bare`, `drown_ledge` | 10 of 10 alive and unhurt in each | The same |
| `shaft_goto`, `shaft_mine`, `swim_across`, `gather_stone`, `gather_logs`, `gather_edge`, `gather_pond` | 10 of 10 `done` in each (`gather_logs` 45 to 53 s with `broke 7 of 8` once; `gather_pond` 92 to 105 s, one drop left on the ground in two) | The same |

Also on this build: `obtain_birch` (the iron pickaxe arena with birch logs for the tree), 5 of 5
done in 116 to 123 s, 10 steps: nothing on the way asks for oak by name. And the two tools called
once over MCP on a flat arena: `farm` over a field with three ripe wheat returned `done` with
`harvested 3, tilled 0, planted 4` and `inventory_change {wheat: 3}`; `obtain stone_pickaxe`
returned `done` after 4 steps with the same steps as the command, `done` after 0 steps when asked
again, and `failed` with `no recipe makes minecraft:dragon_egg, and no block or furnace is known to
give it` for something it cannot get.

## 2026-12-03: tending a field

Build: `Karakuri.dll` SHA-256 `4261d02468a0f764616fa81f9b856bdcbbbc6362264792e3f9d2ddc3bacb20b7`,
built from the working tree that became the commit "Add a farm job that harvests, replants and
tills a field" with the first version of `obtain` (below) in it as well.

New job, a command and an MCP tool: `farm`, over the dirt, grass and farmland of a box. Ripe crops
are broken, their drops picked up and the cell planted again; bare farmland is planted; dirt and
grass are tilled with a hoe and planted, as far as there are seeds. What a cell needs is
`core/Farm.h`. The hoe and the seeds are used on the block's top with
`simulateUseItemInSlotOnBlock`, and the job waits for the world to show farmland, or the crop.

**Scenarios** (5 trials each; a field 3 x 3 beside the bot: a row of ripe wheat on farmland, a row
of bare farmland, a row of grass with a tuft of short grass on one block):

| Case | Result |
|---|---|
| `farm_field`: a wooden hoe and 9 seeds | 5 done in 11 to 14 s: `harvested 3, tilled 3, planted 9; the field has 9 growing`, the inventory +3 wheat and 3 to 5 seeds fewer (the harvest gave 4 to 6 back). One trial said `tilled 4` |
| `farm_harvest`: nothing in the inventory | 5 done in 6 to 9 s: `harvested 3, tilled 0, planted 4` or `5` (the seeds the harvest gave), and the rest named: `1` or `2 farmland bare, 3` or `4 dirt or grass not tilled (nothing left to plant)` |

So a hoe tills and a seed plants through the same call that places a block, and both showed in the
world within the two seconds the job clicks for.

**Seen besides**: `tilled 4` on a field with three blocks to till, and `4 dirt or grass not tilled`
in one `farm_harvest` trial where there were three: a block of farmland had turned back to dirt
during the job. Not looked into (a bot that jumps or drops onto farmland tramples it, as a player
does).

**Not seen**: a crop growing ripe on its own and a second visit to the field; farmland with and
without water over more than a minute; carrots, potatoes and beetroot (the table has them, only
wheat was run); a field of more than 9 blocks; an agent using the tool.

## 2026-12-03: clearing and filling a box, following a player, handing over items

Builds (`Karakuri.dll` SHA-256):

- `e7cf1d0ad80afa34d195a1f487c1789b2f17cd54e61308405115ec31d9da5a38`: the first `clear` and `fill`.
- `529bf4041a42d8f17c2a26e6160a7399dbf118dcc42d6252b4cc86fd3d041da8`: `place` clicks again when a
  click placed nothing, `clear` looks at the box again after collecting; `follow` and `give` added.
- `5a2df00d2aba785aed4c7e0e4612b0a64ee2cbcca8767b0e386b2a48f75ef74b`: a `fill` gives the cells it
  gave up on another turn, and sends the bot two columns off when it stands in the cells left.
- After: `0ed9fe5eea7f955086657e2ca483b526920c011bcb036c61b34720bb18588169` (built from the working
  tree that became the commit "Keep a fill from placing into cells the bot's body reaches into"):
  the cells a body reaches into count as the bot's own.

New jobs, each a command and an MCP tool: `clear` / `clear_area` (break every block of a box, top
layer first), `fill` / `fill_area` (fill its empty cells with a block from the inventory, bottom
layer first), `follow` (stay near a player) and `give` (drop items in front of a player). The
order of the cells is `core/Area.h`.

**Scenarios** (`tools/scenario.py`, no agent, no monsters; jobs sent from the console). The job's
result is read from the world when it ends (`left` counts the cells still not air, or still empty).

| Case | `e7cf1d0a…` (5 trials) | `529bf404…` (5) | `5a2df00d…` (5) | After, `0ed9fe5e…` (10) |
|---|---|---|---|---|
| `clear_pit`: a pit 4 x 4 x 2 dug into grass by hand | 3 done, 2 failed with 1 block left (`path placed 1 dirt`) | 5 done | | 10 done, 34 to 43 s; in 5 a path placed 1 or 2 dirt that the job then broke too (`cleared 33`, `34`) |
| `clear_block`: 27 stone on the grass, a stone pickaxe | 5 done, 26 to 29 s | | | 10 done, 23 to 30 s |
| `fill_pit`: the same pit filled with 32 dirt | 0: placed 2, then `nothing was placed` six times | 0: placed 31 of 32 | 5 done, 19 s | 10 done, 18 s |
| `fill_pit_inside`: the bot standing in the pit | 0: placed 2 | 0: placed 31 of 32 | 5 done, 18 s | 10 done, 17 s |
| `fill_wall`: 5 x 3 of cobblestone on the grass | 0: placed 2 | 5 done, 7 s | | 10 done, 7 s |
| `fill_floor`: 3 x 5 over a trench four deep | 0: placed 2 | 5 done, 7 s | | 10 done, 7 s |
| `fill_beside`: 2 x 3 on the bot's level, the bot 0.2 from the cells' edge | | | | 10 done, 3 s |
| `give_bread`: 3 of 5 loaves to a second bot 8 blocks off | | 5 done: `dropped 3 … picked up 3` | | 10 done, 4 s |
| `follow_walk`: the other bot walks 25 blocks off and back past | | 5 within 2.8 blocks at the end, job running | | 10 within 2.8 |

What the failures were:

- **Two blocks, then nothing** (`e7cf1d0a…`): of blocks placed tick after tick only the first two
  appeared; the click reports success either way. `place` now clicks again for up to a second.
  A filled pit takes about 0.55 s a block.
- **A block of the bot's own in a cleared pit**: the walk to the drops bridged with a dirt block.
  `clear` looks at the box again after collecting and breaks what is there.
- **The last cell of a pit** (`529bf404…`, 10 of 10): the cell the bot had just stepped out of,
  onto the column next to it, stayed empty. The same with a box on the bot's own level right
  beside it, over MCP on `5a2df00d…` (`placed 5 … 1 cell still empty: nothing was placed`). Where
  the body was at that moment was not logged; a body is 0.6 wide, and both ended once `fill` took
  the columns it reaches into as the bot's own and stepped two columns away from them
  (`fill_beside` puts the bot 0.2 from the cells' edge for this).

**Checked from the console** on `5a2df00d…`, after `fill_pit_inside`: `fill … stone replace air`
over the pit's box changed 0 blocks, `fill … stone replace dirt` 32.

**Over MCP** (JSON-RPC by hand, `5a2df00d…`): `clear_area` (6 grass blocks, `cleared: 6, left: 0`),
`fill_area` (6 cobblestone; a box of 17 cubed refused with `the box is more than 4096 cells`),
`give` (`gave: 2, received: 2, to: m2`; `no player named nobody in the world`; `only 2 bread in the
inventory` for 9) and `follow` (running; 2.8 blocks from the other bot after it had walked 11).

**Not seen**: any of these with a real player (the player was a second bot each time) or driven by
an agent; a reflex taking the body in the middle of one; a box in or beside water (`fill` leaves
cells of water as they are and says how many); a box larger than 32 cells; `follow` over anything
but flat grass.

## 2026-11-30: what a job result says (the bot's place, the stations, the drops left)

Builds (`Karakuri.dll` SHA-256):

- `800781f4abef4427851d03d55dc65046b57a6656bc84638c05cf2befacd46b47`: the first version of all
  three, for one task A run.
- `7511993d947a03c21cb0d9b219047cb127584d28cb2b0d180554a44e77c9adf7` and
  `34f80900dba475083e3887d88542bee50807abfa197c93cca71ca557feb0a644`: two versions of the count of
  drops left behind, not committed as built.
- After: `0bb4ed3fa58729728374af331a59d463fdc58cff84d61607c78f17f62d3ed2df`, built from the working
  tree that became `4601705` (the next commit only rewords a tool description).

Asked for by the agents of nearly every run since 2026-11-29:

- **`bot_at`**: every `job_finished` carries where the job left the bot, as `x,y,z`.
- **`table`, `furnace`**: `craft` and `smelt` say which station they used or placed
  (`placed the crafting_table at (-33,70,-39)`, `used the furnace at (-34,53,-65)`), with
  `table_placed` / `furnace_placed` when they put it down.
- **`left_behind`**: a `gather` says how many of its drops were left on the ground
  (`1 drop left on the ground (could not be picked up)`).

**Seen in the task A run** (on `800781f4…`; `PASS: iron pickaxe after 8591 ticks (7.2 min of game
time), deaths 0, spawns 1, jobs started 21 (6 failed)`): `bot_at` in all 21 job results, each
matching the bot's position in the decision log's snapshot; `table` in the three crafts that used
a table, `table_placed` in the one that placed it; `furnace` in the smelt. `left_behind` was
wrong there: `gather 6 *_log` said `6 drops left` and gained 7 logs. That version counted every
item the collect after each block could not reach, saplings and sticks included, and the same
ones again after every block.

**The count of drops left behind**, compared trial by trial with the blocks broken and the items
gained, in `gather_logs`, `gather_pond` and `gather_stone`:

| Version | Wrong (said left, all gained) | Missed (gained fewer, none said) | Right when said |
|---|---|---|---|
| Items under the block after its collect, one block around (`7511993d…`, 40 trials) | 0 | 2 | 1 |
| The same, two blocks around (`34f80900…`, 20 trials) | 2: a drop one collect missed was picked up by the next | 0 | 2 |
| After: those, counted when the gather ends if they are still there (`0bb4ed3f…`, 46 trials and 20 more of `gather_logs`) | 0 | 2 (both in `gather_pond`) | 3 |

So `left_behind` is a lower bound: what it names was left, and a drop that floated or rolled
farther than two blocks from its block is not counted.

**Seen besides**

- `broke 7 of 8: no more *_log …` with 8 logs gained, in 5 of 20 `gather_logs` trials: a path broke
  the eighth log on the way and the bot picked it up, and the gather does not count what its paths
  break (open, as in the fifth task C run).
- In one batch on the after build four of five `gather_logs` trials were still running at 75 s (collects
  that searched 20000 nodes for drops on top of the trees); in 20 trials more on the same build all
  20 were done. Not looked into.

**Not changed, from the task A run's feedback**: `craft` and `smelt` could not place their station
in tight places (on a stump: `no free spot to place a crafting_table`; in a cave tunnel: `nothing was
placed (something may be in the way)`, twice, and `place` by hand the same beside the furnace), and
the agent spent about 9 calls placing them by hand; a failed `craft` with its ingredients keeps the
planks and sticks it made; a `gather` for ore beyond 16 blocks sees only ore that touches air.

## 2026-11-30: night run 19

Build: `Karakuri.dll` SHA-256 `60ce0beead6aac8b11dea14d99bb8761c4a007060138772c9463d383f209dc8b`
(the after build of the next section). One agent night run with `tools/night_run.py`, the prompt
unchanged, world reset.

`PASS: deaths 0, spawns 1, day seen, logs mined after day 4`

| When | What |
|---|---|
| 2 s | `gather 5 *_log` |
| 10 s | `flee (2 monsters near)`: two zombies were at the spawn before night; the gather waited behind it. One hit (hp 17); the flee hit back once (server log) |
| 26 s | The flee dug the bot in at (19,65,6); the gather ended `stopped: the bot dug in while fleeing` with no log broken |
| 41 to 587 s | Night, in that hole; no event |
| 752 to 797 s | The morning gather: a zombie hit the bot as it came out; `fight` for 45 s, the gather waiting, then resumed |
| 814 s | `flee (creeper 1 blocks away)` for 1.6 s, the gather waiting, then resumed |
| 839 s | `broke 4 of 4`; then `craft wooden_sword` |

Three `hurt` events (the fall at the spawn and two zombie hits). No death.

This night went differently from 17 and 18: the bot never reached the trees before night, and the
flee's own dig-in carried it through. It did not die, so the camped respawn point was not met; the
flee hit back once. Night runs since 2026-11-30: 17 failed, 18 and 19 passed.

Feedback from the agent, open unless said: monsters at the spawn before night left an unarmed bot
nothing but fleeing; a bot the flee dug in, with nothing to work with, can only wait, and nothing
says when it is safe to come out; zombies did not burn for 2.5 minutes after day and no tool tells
the weather; the `day` event does not say what is still around; `nearby_entities` gave 1.4 blocks for
a zombie 2.4 blocks off by the coordinates it printed (distances are measured from the eyes, not
the feet: not checked further); `craft` with its ingredients spent half the logs on a table and
planks.

## 2026-11-30: a camped respawn point, and hitting back while fleeing

Builds (`Karakuri.dll` SHA-256):

- Before: `ad00cd01bc7c4c304641a385acda4a52b05505bf55680599d355f65cf4db405e` (the working tree on
  `main` at `f6607d1`, the scenario script aside) and `88aaafaf50eca637b81521ea675bed6a87bb0b08735478b8c90c667052b616c7`
  (`main` at `f6607d1`, built again in a side checkout).
- After: `60ce0beead6aac8b11dea14d99bb8761c4a007060138772c9463d383f209dc8b`, built from `13c2d7c`.

**What night run 17 showed** (read from its decision log). At each of the three respawns that
ended in death there were 5 to 7 monsters within 1 to 4 blocks (five zombies and two spiders),
nearly all with the bot as their target; hits came every 0.5 to 1 s, and the bot was dead 5 to 10 s
later, a few blocks from the respawn point and up a slope. The flee ran; nothing hit back.

**The scenario.** `camped` in `tools/scenario.py`: five zombies and two spiders 2 to 3 blocks around
a bot at full health with nothing in its hands, made to target it at once (`damage … entity_attack
entity <bot>`; summoned without it, they took a second to pick a target and 10 of 10 bots got away,
8 unhurt). It respawns in the same place, so a trial can hold several deaths; every scenario line
now counts them all (`deaths in all`). 60 s. On flat ground it is milder than night run 17's slope.

| Scenario | Before | After |
|---|---|---|
| `camped` | **26 of 30 alive, 6 deaths in all** (7 of 10 and 3 deaths on `ad00cd01…`; 19 of 20 and 3 deaths on `88aaafaf…`, the three in one trial, one after another), 7 unhurt of 30 | **30 of 30 alive, no death**, 17 unhurt (20 trials and 10 more) |
| `zombie_cave`, 20 trials each | 19 of 20 alive, 12 unhurt (`88aaafaf…`) | 19 of 20 alive, 10 unhurt (in the ten-trial sweep: 10 alive, none unhurt) |

The other fight scenarios on the after build, ten trials each, beside the last sweep (`607f77a7…`
and `8ab71815…`, 2026-11-30, "out of a flooded shaft"):

| Scenario | Last sweep | After |
|---|---|---|
| A spider, armed / unarmed | 10 / 10 alive | 10 / 10 alive (7 unhurt unarmed) |
| A zombie / three zombies | 10 / 9 alive | 10 / **10 alive, 10 unhurt** |
| A skeleton, a creeper | 10, 10 alive, unhurt | The same |
| An angry enderman | 3 alive | 5 alive |
| `dig_in`, a zombie 3 / 6 / 9 blocks off | 9 / 10 / 10 alive | 10 / 10 / 10 alive |

No row lost a trial in who lived. The flee hit back 28 times in the first 20 `camped` trials and 47
times in the sweep.

**The change.** While it flees (and is not digging in), the bot swings at the nearest monster
within 3 blocks whenever its attack is ready (every 10 ticks), with its best weapon, without
stopping: `strike` in `FleeJob`, `mod/Jobs.cpp`. The knockback opens the gap the run needs, and the
damage stays on the monster if the bot dies and comes back.

**Not covered, and not seen**

- Night run 17's case itself: a pack on a slope, the bot climbing. No night run on this build.
- Sprint-jumping while fleeing, suggested with this, was not tried: `camped` no longer told a
  difference to measure it by.
- Whether the bot's head turned toward what it hits slows its run: by `zombie_cave` (12 against 10
  unhurt of 20) not much, if at all; not read otherwise.
- How much damage the packs took, and whether a bot that dies again and again wears them down.

## 2026-11-30: night run 18

Build: `Karakuri.dll` SHA-256 `22b33bb49797e4dd847dd6f550879553a08a6bf0977572caa9e96bf9799e5b2e`
(the after build of the next section). One agent night run with `tools/night_run.py`, the prompt
unchanged, world reset.

`PASS: deaths 0, spawns 1, day seen, logs mined after day 4`

| When | What |
|---|---|
| 4 to 67 s | `gather 4 *_log`: `broke 4 of 4` at the trees 43 blocks west of the spawn; night fell at 40 s, during it |
| 70 s | `craft wooden_sword` (a crafting table placed on the way) |
| 76 to 80 s | `dig_in`: `dug in at (-44,63,36)` |
| 80 to 586 s | In the hole; no event until `day broke` |
| 625 to 649 s | `gather 4 *_log`: `broke 4 of 4`; `craft wooden_pickaxe` |

One `hurt` event, the fall at the spawn. No reflex fired.

**This run did not try the pond.** Its first gather went to the trees in the west, as in runs 14
and 15, not to the tree over the pond where night run 17's went; what decides between them was
not read. So it is a night like 14 to 16, on this build, and says nothing about the change of the
next section. Runs on this build and the one before: 17 failed (four deaths), 18 passed.

Feedback from the agent, open unless said: the 51 s between `dusk` and night are not enough for
four logs and a sword, and nothing says how long a job will take; a job's result does not say where
the bot ended (the first gather took it 43 blocks off); `craft` does not say where it put the table;
waiting out the night took about 11 calls of `wait_for_event` (45 s at most each) and nothing says
how long until day; the morning gather placed the bot's only dirt; nothing summarizes the monsters
near a dug-in bot at daybreak.

## 2026-11-30: logs over a pond

Builds (`Karakuri.dll` SHA-256):

- Before: `d134250505a7ecee91e508d23dbe5637120c3ed332fe10ada00d3c71b1482346`, `main` at `af0dd4f`,
  built again.
- On the way: `c0e6a677365e8ee2e262384b0ae24cc659c96771a05bdf1d2fc552c365566933` (`b4dc15d`, the
  planner change alone) and `6e356c126de06d4b2dcd26d41a0a6015a5cc1dc73e94d2d1717b30502cc4b6b4` (the
  same with a gather kept afloat, as a one-line trial).
- After: `22b33bb49797e4dd847dd6f550879553a08a6bf0977572caa9e96bf9799e5b2e`, built from `e379d01`
  (the MCP server's instructions were reworded after it to say a working bot is kept afloat;
  nothing else in the mod changed).

**The scenario.** `gather_pond` in `tools/scenario.py`, from where the first gather of night run 17
(next section) went: a column of four logs over the middle of a pond 11 wide and 5 deep, its top
level with the grass, the logs out of reach from the bank. `gather "*_log" 4`, 120 s, ten trials.

| Scenario | Before | The planner change alone | After |
|---|---|---|---|
| `gather_pond` | **0 of 10**: `no path (20000 nodes searched …)` four times, the bot never left the bank | **0 of 10**: into the pond and across, then sunk under it while it broke the first log; `no path (1 nodes searched …)`, the surface reflex once each | **10 of 10 `done`, `broke 4 of 4`**, in 99.8 to 111.2 s; no reflex |
| `drown_mining` | (10 of 10 alive; `gather` stopped by the surface reflex 6.2 to 6.7 s in) | not run | **10 of 10 alive, unhurt; the `gather` no longer stopped** in nine: still running after 90 s, the bot afloat at y 98.4 to 100.9 with 10 to 35 cobblestone. In one the reflex stopped it after 82 s |
| `drown_flowing`, `drown_flowing_noblock`, `drown_flowing_bare`, `drown_ledge` | (10 of 10 alive, unhurt) | not run | The same |
| `shaft_goto`, `shaft_mine`, `swim_across` | (10 of 10 `done`) | `shaft_goto` and `swim_across` the same | The same |
| `gather_stone`, `gather_logs`, `gather_edge` | (10 of 10 `done`) | not run | The same |

**Two changes**, both needed:

- **Into a pond** (`core/Pathfinder.cpp`, tested in `tests/PathfinderTests.cpp`). The planner
  entered water by swimming at the feet's level or by falling into it. A pond's top is level with
  the ground, a block under the feet: there was no move off the bank into it. It is a step down
  into the water now.
- **A gather kept afloat** like any other job (`mod/BotManager.cpp`; the `digsOn` trait is gone).
  Left to sink, the bot went under while it broke the first log, and from there it had no path:
  night run 17's first gather ended that way. A gather was left out on 2026-11-30 ("out of a
  flooded shaft") because, kept afloat, it dug on under a flooded pit and out through the bottom of
  the scenario's stone. With the blocks taken around where it started it did not: in
  `drown_mining` the bots stayed at the water's top and worked around the rim.

**What changed for an agent.** A `gather` that opens water under the bot is no longer stopped 6 s
later with `stopped_by: surface`: the bot floats and goes on. In `drown_flowing` it is still
stopped (falling water holds the bot, and the reflex closes it off).

**Not covered, and not seen**

- Why the pond takes so long: about 25 s a log, with 22 replans `partial path done` in the ten
  trials of the trial build and searches that used all 20000 nodes. Not looked into.
- `drown_mining` running on: 10 to 35 cobblestone in 90 s, against 40 asked for. Where the bot
  was digging was not read.
- A night run or a task run on this build.
- The fight scenarios: the change keeps the head up for one more kind of job, and no fight
  scenario runs a `gather` in water.

## 2026-11-30: night run 17, four deaths

Build: `Karakuri.dll` SHA-256 `2a7d5056df5a049a8e37036f47f61bcad7a7675a5cd8e39ab051ecc360157fa1`
(`main` at `af0dd4f`). One agent night run with `tools/night_run.py`, the prompt in
`tools/night_prompt.txt` unchanged, world reset. The first night run since runs 14 to 16, which all
passed on `215892f4…` (2026-11-29, before the reflex for drowning and the changes to `gather`).

`FAIL: deaths 4, spawns 1, day seen, logs mined after day 6`

Times are from the bot's spawn; night fell 42 s in.

| When | What | Seen |
|---|---|---|
| 2 to 43 s | `gather 5 *_log`, at a tree by a pond 30 blocks from the spawn | `broke 3 of 5: gave up after 4 blocks it could not break: could not get within reach: no path (1 nodes searched …)`, the bot under water at y 59.3 (air 276). Five plans in a row with one node: it had sunk in the pond. The gathers of runs 14 and 15 ended at trees 50 blocks off, `4 of 4` |
| 45 to 61 s | `craft wooden_sword` in the water; a `goto` onto the bank; `dig_in` | `dig in: water, lava, falling blocks or unloaded chunks next to (-20,62,21)`: refused beside the pond |
| 63 to 98 s | A zombie hit the bot; the agent sent `goto (0,67,0)`, the spawn's coordinates, a cell in the air | The fight reflex held the `goto` twice (`job_paused`, `job_resumed`); zombies and a spider took the bot to hp 12; the `goto` ended `no path (20000 nodes searched, search limit reached …)` two blocks from the place |
| 101 to 110 s | `dig_in` at the spawn, with three monsters near | Held behind `fight`, then `flee` (`low_health`), `fight`, `flee` (`outnumbered`) within five seconds, a fall of three points among them; **dead** at hp 0, the `dig_in` still waiting |
| 111 to 136 s | Three respawns at the spawn point, with 3, then 2, then 7 monsters near | **Dead** after 10, 8 and 5 s. `flee` began at once each time; a `dig_in` and a `goto` sent meanwhile waited behind it until the bot died |
| 137 to 150 s | The fifth life: `flee` (4 monsters near) took the bot 16 blocks off; the agent switched the reflexes off (by its report) and sent `dig_in` | `dug in at (-10,64,12)` 4 s later, one spider hit on the way |
| 150 to 588 s | In the hole | No event until `day broke` |
| 793 to 909 s | The morning: a `goto` to a tree | `flee` (2 monsters near) took the bot the same way and dug it in; the `goto` ended `stopped: the bot dug in while fleeing`. Then `gather 6 *_log`: `broke 6 of 6`, and the score's logs after day |

31 `hurt` events, 14 `reflex` events, 9 `job_paused`, 2 `job_resumed`. The surface reflex did not
fire.

**What this is, and what it is not.** One run against three, and the difference began with where
the first gather went: to a tree whose logs are over a pond, where the bot sank between its paths
(the same pond and the same end as in the fourth task C run, on a build before the order of a
gather changed). Nightfall found it in the water with three logs. Nothing in the run points at one
of the changes since run 16; whether nights go worse on this build would take more runs to say.
What it does show are three things that were open already:

- A `gather` that swims is not kept afloat (it is the one job left to sink, so that it is stopped
  when it digs into water), and from more than two blocks under the surface it has no path.
- A respawn point with monsters around it: three lives of 5 to 10 s. The flee holds a `dig_in`
  back until the nearest monster is 11 blocks off, which it never was; the bot respawns with
  nothing, in the same place.
- `dig_in` refuses a place beside water, and says so only when asked.

Feedback from the agent:

| Feedback | Status |
|---|---|
| A respawn death loop: each respawn in the middle of the same pack, `dig_in` held behind the flee until death, and nothing says the bot is in such a loop. Switching the reflexes off was the way out | Open (the camped respawn point of DESIGN.md's "Next"); seen four deaths long here |
| `craft` left the bot swimming after dark, and its result does not say where the bot is | The bot was in the water before the craft (the gather left it there); a job's result does not carry the bot's place, which `bot_status` does |
| `goto (0,67,0)`: `no path` after 20000 nodes, two blocks from the place | The cell is in the air over the spawn (the bot is spawned at y 67 and lands at 63). Open: an unreachable goal costs the whole search and the message does not say that the goal is the trouble (known since 2026-11-28) |
| `gather`: `no path (1 nodes searched)` | Open, as above: the bot had sunk |
| The sword may not have been in hand while fighting: every `died` event shows `held=-` | Not shown by that: the inventory is dropped before the event is written. Whether the fight reflex held the sword was not read |
| Zombies near the hole did not burn for three minutes after day broke, and no tool tells the weather | Open: no weather in `bot_status` |
| `craft` does not say where it put the crafting table | Open (known) |

Not seen: a second night on this build; the same night with the first gather at another tree.

## 2026-11-30: task A a fourth time, on the build with the radius around the bot

Build: `Karakuri.dll` SHA-256 `2a7d5056df5a049a8e37036f47f61bcad7a7675a5cd8e39ab051ecc360157fa1`
(the after build of the next section). One agent run with `tools/iron_run.py`, the same prompt,
world reset, peaceful, daytime.

`PASS: iron pickaxe after 5368 ticks (4.5 min of game time), deaths 0, spawns 1, jobs started 9 (0 failed)`

The three runs since `gather` and `craft` with its ingredients exist, from the decision log:

| What | Second run (before `gather` changed) | Third (`ce282106…`, the radius around the start) | Fourth (this build) |
|---|---|---|---|
| Logs | `gather 6`: 6 of 6 in 67.5 s, 57 blocks from the start | `gather 8`: **1 of 8** in 24.3 s; then a `collect_items` and a second `gather 8` (64.5 s) | `gather 8`: **8 of 8** in 95.5 s, 40 blocks from the start |
| Stone | `gather 12`: 32.6 s | `gather 14`: 78.3 s | `gather 12`: 33.8 s, five blocks under its start |
| Iron ore | `gather 3`: 21.6 s | `gather 3`: 71.0 s | `gather 3`: 27.1 s, from y 58 to y 47 |
| Coal | none | none | `gather 2 *coal_ore`, queued behind the iron: 53.8 s |
| Total | 3.0 min, 9 jobs | 5.3 min, 10 jobs | 4.5 min, 9 jobs |

- The first gather brought all eight logs from a tree 40 blocks from where it started, beyond the
  radius around the start and within it around the bot: what the change of the next section is
  for. No gather ended `no more …`.
- Stone and ore took about as long as before `gather` changed. The third run's two to three times
  as long did not come back; one run each, in other places (this bot went east, the others west),
  so that says no more than that.
- This agent fetched coal for the furnace, which the others did not (they burned logs): 54 s of
  the total are that.

No job took the bot under water and no reflex fired; the only `hurt` event is the fall at the
spawn. The agent counted 19 tool calls.

Feedback from the agent:

| Feedback | Status |
|---|---|
| The log gather said `broke 8 of 8` and seven logs reached the inventory | Open (seen in the third run and the fourth task C run too) |
| The bot is spawned in the air at the height asked for and takes a point of fall damage | Open: `spawn_bot` does not look at what is under the place |
| 22 diorite and other things picked up on the way fill the hotbar; nothing throws away or caps what is picked up | Open |
| `craft` and `smelt` do not say where they put the crafting table and the furnace; the furnace craft walked back to the table and placed 3 cobblestone on the way | Open (known) |
| `wait_seconds` ends at 45 s | Open (known) |

Not seen: a second run on this build.

## 2026-11-30: a gather's radius, around the bot again

Builds (`Karakuri.dll` SHA-256):

- Before: `5c1b7e7adcb124f0822652f40aa5a250aa10aa425cc01279a3ad833b18a7c8c3`, `main` at `48c9e0b`,
  built again.
- `56fc2a4d2e4011a41f0627a0a411bad64d115c4480f1be2d8cbe3a58936d344f`, built from `6425a34`: a block
  counts when it is within the radius of the bot. All seven rows of the table were run on it.
- After: `2a7d5056df5a049a8e37036f47f61bcad7a7675a5cd8e39ab051ecc360157fa1`, built from `49f1ced`: or
  within the radius of where the job started. The three `gather_*` rows were run again on it and
  are the ones in the table; in the four `drown_*` rows the bot never leaves its start, where the
  two builds do the same.

**What was wrong** is in the next section: since a `gather` takes its blocks around where it
started, its radius was a fence around that place, and the nearest tree of task A stood at the
fence.

**The scenario.** `gather_edge` in `tools/scenario.py`: four logs in a row away from the bot, the
first 31 blocks off (inside the default radius of 32), the others 32.5, 33.9 and 35.4 off, and
`gather "*_log" 4`. Ten trials each.

| Scenario | Before | After |
|---|---|---|
| `gather_edge` | **`broke 1 of 4: no more *_log within 32 blocks of where it started`** in all ten, 16.4 to 18.1 s | **`broke 4 of 4`** in all ten, 29.6 to 31.1 s (29.4 to 31.4 s on `56fc2a4d…`) |
| `gather_stone` | (y 98 to 100, 24 to 29 s) | 10 of 10 `done` in 23.6 to 28.1 s, at y 99 (8) or 100 (2); `path placed 1 cobblestone` in two (three on `56fc2a4d…`, where one bot ended at y 101 and one at 98) |
| `gather_logs` | (10 `done`, 40 to 46 s) | 10 `done` in 40.5 to 47.2 s; `broke 7 of 8` in three, and one log short in the inventory in two more (one trial on `56fc2a4d…` gained 6 logs for 8 broken) |
| `drown_mining`, `drown_flowing`, `drown_flowing_noblock`, `drown_flowing_bare` | (10 of 10 alive, unhurt) | The same, on `56fc2a4d…`; ten blocks broken out of the wall in all |

**The change.** The order is as it was: shells around where the job started, and within a shell the
block nearest to the bot. The reach is the bot's again: a block counts when it is within `radius`
of where the bot is now, or of where the job started (so a bot that a flee has taken away from its
pit walks back to it, as it did before this change). The search around the start is made wide
enough for that
(`gatherSearchRadius` in `core/BlockMatch.h`), and no block farther than 64 from the start is taken
whatever the bot's place, so the job cannot wander off without end as the search around the bot
could (57 blocks from its start in the second task A run). Up and down the search still ends 16
from the start.

**Not covered, and not seen**

- A second task A run on this build. The one that was made (section above) brought eight logs of
  eight with its first gather, from a tree 40 blocks from its start.
- A bot taken far from the start of its gather (a flee that ends without digging in): by the
  tests the blocks near the start stay in reach and it goes back to them; no scenario has it. On
  `56fc2a4d…` such a gather would have ended `no more … within 32 blocks of the bot`.
- The fight scenarios, the shaft scenarios, `drown_ledge` and `swim_across`: none of them runs a
  `gather`, and the change is inside it.
- What the wider search costs: up to 64 blocks around the start for every block of a kind that is
  scarce. The one reading there is (4.5 ms for 41 rings, next section) was `find_blocks`.

## 2026-11-30: task A again, on the build whose gather stays where it started

Build: `Karakuri.dll` SHA-256 `ce282106f7d161c7bf114d341649717a5e09f3eb6c596d0f79ff9101511aca25`
(`main` at `48c9e0b`; the after build of the next section). One agent run with `tools/iron_run.py`,
the prompt in `tools/iron_prompt.txt`, world reset, peaceful, daytime. Run to see what the new
order of a `gather` does where the blocks are few: logs, then iron ore.

`PASS: iron pickaxe after 6307 ticks (5.3 min of game time), deaths 0, spawns 1, jobs started 10 (0 failed)`

The run before it (2026-11-29, the build before `gather` changed) passed in 3.0 min and 9 jobs. The
jobs of the two, from the decision log:

| What | The run before | This run |
|---|---|---|
| Logs | `gather 6 *_log`: `broke 6 of 6` in 67.5 s, the bot 57 blocks from where it started | `gather 8 *_log`: **`broke 1 of 8: no more *_log within 32 blocks of where it started`** in 24.3 s, the bot 31 blocks from its start; a `collect_items` for the log it left; then `gather 8 *_log` again (with radius 48, by the agent's report): `broke 8 of 8` in 64.5 s |
| Stone | `gather 12 stone,cobblestone`: 32.6 s, at the height it started at, 9 blocks away | `gather 14 stone`: 78.3 s, five blocks under its start; `path placed 6 cobblestone` |
| Iron ore | `gather 3 *iron_ore`: 21.6 s, from y 66 to y 56 | `gather 3 *iron_ore`: 71.0 s, from y 65 to y 53, other ore than the run before took |
| The rest | `craft` 5, `smelt` 1 | `craft` 4, `smelt` 1 |

**The first gather is a step back, and the change of `gather` made it.** The search used to be
around the bot, so its radius moved with it: a bot that walked 30 blocks to a tree found the rest
of the tree, and the next one. It is now around where the job started, so `radius` is a fence
around that place. The nearest tree stands at the fence (the bot was 31 blocks from its start when
it broke the one log inside), and the agent found two more logs two blocks from the bot. The
message says what happened (`within 32 blocks of where it started`); the result is still one log
of eight where the same call used to bring six.

**Stone and ore took two to three times as long.** One run each, in different places, so what the
new order costs there is not known from this: on the flat stone of `gather_stone` it is 24 to 29 s
against 22, and the 130 stone of the fifth task C run took 2.3 s a block. The server log has 14
replans in this run (`partial path done` 12, `did not land` 2).

No job took the bot under water and no reflex fired; the only `hurt` event is the fall at the
spawn. The agent counted about 20 tool calls.

Feedback from the agent:

| Feedback | Status |
|---|---|
| The first gather said `no more *_log within 32 blocks` with two logs two blocks from the bot | Fixed on `56fc2a4d…` as far as the scenario goes ("a gather's radius", above): the radius is the bot's again. In the fourth run (at the top) the first gather brought 8 of 8 |
| That gather left its one log on the ground: `broke 1 of 8` with an empty inventory change | Open (seen in the fourth task C run too) |
| Paths spent material the next recipe needed: 6 cobblestone placed while gathering stone, 2 more and 5 dirt on the walk back to the crafting table, 11 cobblestone left for a pickaxe and a furnace | Open: nothing holds blocks back for a recipe unless the agent sets `set_scaffold keep` beforehand |
| `craft` and `smelt` leave their stations standing and do not say where; the next `craft` walked back to the table | Open (known) |
| `made on the way: 12 acacia_planks` counts planks that were used up again | Open |

What the block search costs was read once in this run: `find_blocks *_log: 31 found within 41 of 64
(4.5 ms)`.

Not seen: a second run on this build, or one on the build with the radius around the bot; the same
task with the nearest tree well inside the radius.

## 2026-11-30: falling water and no block to close it off with

Builds (`Karakuri.dll` SHA-256):

- Before: `4338c5adc8ba82c486d6a92fe84d024ea5af23a92ef00f3073a0b194650b2854`, `main` at `197ce3c`,
  built again.
- On the way: `f8d43c2057a5f61d75ad5aaee00f835ed2363753ae8a606a852d7a1ff660f038`, not committed as
  built: the same change without the move down to the floor.
- `dddb4b1dd0a3f3ea31d83bd3b8392f0909ba3b05b7b9779419800655bee47f41`, built from `05860f2`: the
  wall block chosen where the try at swimming up left the bot, which then went down. All ten rows
  of the table were run on it.
- After: `ce282106f7d161c7bf114d341649717a5e09f3eb6c596d0f79ff9101511aca25`, built from `cbedc12`:
  down to the floor first, the wall block chosen from there, and not broken from out of reach. The
  three falling-water rows were run again on it, with the same counts; the other seven rows never
  logged a dig on `dddb4b1d…`, and what changed since is inside the dig.

**The scenario.** `drown_flowing_bare` in `tools/scenario.py` is `drown_flowing_noblock` (a `gather`
opens falling water under the bot; stone walls, a stone pickaxe) with the bot's cobblestone taken
away 5.6 s after the gather starts, just before the reflex begins: it has no block for certain,
where `drown_flowing_noblock` has none in about two trials of ten. A first try at this, with glass
that drops nothing, did not do it: the gather's path broke a stone block on the way and the bot
had its drop. Ten trials each.

| Scenario | Before | After |
|---|---|---|
| `drown_flowing_bare` | **0 of 10 alive.** `not rising …, and no block in the hotbar to close the water off with` until the bot drowned; each then respawned over the column, dropped in and drowned again | **10 of 10 alive, unhurt**, closed in at y 96.0 |
| `drown_flowing_noblock` | 8 of 10 alive (`79d352f7…`, the section on where a gather takes its blocks) | **10 of 10 alive, unhurt**, on both builds. On `dddb4b1d…` four of the ten bots broke a block out of the wall; on the after build none had to |
| `drown_flowing` (four cobblestone given) | 10 of 10 alive, unhurt | The same |
| `drown_mining`, `drown_ledge` | 10 of 10 alive, unhurt | The same |
| `shaft_goto`, `shaft_mine` | 10 of 10 `done` | The same (15.7 to 16.0 s and two replans; 3.6 to 3.9 s) |
| `gather_stone`, `gather_logs` | 10 of 10 `done` | The same (y 99 or 100; `broke 7 of 8` in three trials of the logs) |
| `swim_across` | 10 of 10 `done` | The same |

**The change.** When the bot does not rise, the water is over its head and the hotbar has no block,
the reflex breaks one out of the wall: a cell beside the head before one beside the feet, only one
that the tool at hand makes drop something, not one with lava behind it (`wallCellToBreak` in
`core/Reflex.h`, tested there). It stands on the floor while it breaks it, and then goes on as
before: the block over its head, and the column under it runs dry. One lane of the after build:
`has no block to close the water off with: breaks minecraft:stone at (1001,97,1000) for one (feet
at y 96.0, on the ground: true)` 1.2 s after the reflex began; `has a block from the wall: 58 ticks
to break it (feet at y 96.0, on the ground: true), 11 more to pick it up`; `closed the water off
over its head at (1000,98,1000)` and `surface -> none` 5.4 s after the reflex began, air 142 of
300. A wall block was broken 24 times on the two builds, counted between each scenario's marks (10
and 4 on `dddb4b1d…`, 10 on the after build): every time the one beside the head, 58 or 59 ticks,
and the drop in the hotbar 11 ticks later.

**What the game does**

| What | Seen |
|---|---|
| Breaking the wall block from where the try at swimming up leaves the bot (`f8d43c20…`) | 14 s for stone with a stone pickaxe (one lane), about 25 times the 0.56 s it takes on dry ground. By the game's rule that is five times for the head under water and five for the feet off the floor; that build did not log where the feet were. 10 of 10 alive, none unhurt: seven `hurt (Drowning)` each, the reflex over at hp 7 in all ten |
| Moving straight down in the falling water (both later builds) | `on the ground: true`, feet at y 96.0, and the block broke in 58 or 59 ticks: falling water lets a simulated player down to the floor, though nothing takes it up. The floor was one block under where the bot floated |
| The drop of a wall block beside the head | In the hotbar 11 ticks after the block broke, 14 times of 14. The falling water did not run into that hole (by the rule that falling water spreads only where it lands; the hole itself was not read) |

**Not covered, and not seen**

- A wall the tool at hand gets nothing from: stone by hand drops nothing, so a bot without a
  pickaxe in stone still drowns. By the code it reports `… nor one in the wall that it can break
  for one`; not run.
- Slower breaks. Stone with a stone pickaxe is 3 s; a wooden one would be about 6 s and dirt by
  hand about 4 s by the same factors, neither run. The air lasts 10 s from the start of the
  reflex.
- A bot that respawns over the open column (the second deaths of the before row): it is held under
  the single source at the top with air over it, the reflex reports `not rising …: minecraft:air is
  over the bot`, and it drowns with or without blocks. Not touched by this change; it did not
  happen after it only because no bot died.
- A full hotbar (the drop then goes to a slot the reflex does not look at), lava behind the wall,
  a wall that is not whole blocks, falling water in the open with no wall at all.
- A deep column of falling water, the floor far under the bot. By the code it goes down until it
  stands or stops sinking (3 s at most), chooses the wall block there, and chooses again if it is
  carried out of reach. Nothing built has such a column.
- The fight scenarios on this build: the change is inside the surface reflex's own job, which runs
  in none of them. The task C run was not repeated.

## 2026-11-30: task C a fifth time, on the build whose gather stays where it started

Build: `Karakuri.dll` SHA-256 `79d352f78a8b45d3c38cd640cc00e5a03892c228d9ba7f2db2396e73f61998a3`
(the after build of the next section). One agent run with `tools/chest_run.py`, the same prompt and
request as the four before, world reset, peaceful, daytime.

`PASS: chest at 4,61,0 holds 128 of 128 cobblestone (7.0 min of game time after the request), deaths 0,
spawns 1, jobs started 6 (0 failed), chat replies 2`

| Run | Build | Chest | Deaths | Game time | Jobs (failed) |
|---|---|---|---|---|---|
| First | `892b8e4f…`, no surface reflex | 151 of 128 | 1, drowned | 13.7 min | 16 (2) |
| Second | `d4b58797…`, the surface reflex | 128 of 128 | 2, drowned | 17.5 min | 35 (7) |
| Third | `0db3df3b…`, the reflex swims clear of a ledge | 133 of 128 | 0 | 12.4 min | 23 (9) |
| Fourth | `8ab71815…`, a way out of a flooded shaft | 128 of 128 | 0 | 18.4 min | 10 (0) |
| Fifth | `79d352f7…`, a gather stays where it started | 128 of 128 | 0 | 7.0 min | 6 (0) |

One run each. This one is the first with no failed job, and the agent counted about 25 tool calls
(45 to 85 before).

**The gather for stone**, the same request as in the fourth run (`gather 130 stone,cobblestone`):

| | Fourth run | Fifth run |
|---|---|---|
| Where it started and ended | y 66, and y 1 when the agent stopped it | y 59.0, and y 56.0 when it was done, 5 blocks away sideways |
| How it ended | `cancelled` by the agent after 244 s | `done: broke 130 of 130` after 294 s |
| Damage on the way | `hurt hp 9 (Fall)`, 11 points | none |
| The way to the chest afterwards | 12.1 min (two `goto`) | 21 s (inside `chest_put`, `path placed 5 dirt`) |

A job sends no event while it runs, so where the bot was in between is known only from the eight
replans inside the gather: between y 55 and y 59 at each of them. It ended three blocks under its
start.

No job took the bot under water, the surface reflex did not fire, and the only `hurt` event is the
fall at the spawn. So the run says nothing about water. Jobs: `gather` 3, `craft` 2, `chest_put` 1.
The server log has 11 replans (`pillar jump did not rise` 5, `did not land` 3, `partial path done`
2, `not where the step starts` 1): eight in the gather for stone, two in the one for logs, one on
the way to the chest.

Feedback from the agent:

| Feedback | Status |
|---|---|
| The gather's counts do not add up: `broke 130 of 130`, and the inventory gained 155 cobblestone, 3 diorite, 1 granite and 7 raw copper | Open. `count` is the blocks of the kind asked for that the job broke itself; the blocks its paths broke on the way are picked up and not counted (their plans had 51 blocks to break in this run), and the result does not say so |
| The wooden pickaxe was used up during the gather with the stone one in the hotbar, and nothing said it broke | Open (seen in the second run too) |
| Paths can spend the cargo; `set_scaffold keep=128` is the only guard and stops pillaring too. After it was set the bot still placed 5 dirt | Open, as before. The 5 dirt are as built: with 155 cobblestone and some dirt, `keep=128` leaves the rest to place, cheapest first |
| The long gather sent no progress for five minutes | Open |
| `craft` leaves its crafting table standing, and the result does not say where | Open (known) |

Not seen: a second run on this build; a gather that meets water or a cave; a request from a real
player.

## 2026-11-30: where a gather takes its blocks

Builds (`Karakuri.dll` SHA-256):

- Before: `fd9431b9a4d6c6029d204a4931235e3ea004423a18a0c397397b63d84d9f786e` and
  `05b0075f754236e49af02025e90fd51fa505c4025e02c33c03ffc037ade58ea4`, both `main` at `f15631e`,
  built twice (the first for `gather_stone`, the second for the other rows).
- On the way: `5b19a51e389ae01ae59deee23771086f8c8e35c0a244b7629ac6e3aa1ea8b090`, not committed as
  built: the blocks nearest to where the job started, in that order and nothing else.
- After: `79d352f78a8b45d3c38cd640cc00e5a03892c228d9ba7f2db2396e73f61998a3`, built from `f6c5a98`.

**What was wrong.** A `gather` looked for the block nearest to the bot each time. The block under
a bot's feet is always at distance 1, so it took that one, dropped into the hole, and took the next
one down: in the fourth task C run (next section) 130 stone asked for at the surface had the bot at
y 1.

**The scenarios**, in `tools/scenario.py`, ten trials each:

- `gather_stone`: a mass of stone under the bot, 22 deep, and `gather stone 16`. The height the bot
  ends at is the measure; it starts at y 101.
- `gather_logs`: two columns of four logs, four blocks east and west of the bot, and
  `gather "*_log" 8`.
- `drown_flowing` now gives the bot four cobblestone. As it was (no blocks but what the `gather`
  picks up) it is `drown_flowing_noblock`.

| Scenario | Before | Nearest to the start only (`5b19a51e…`) | After |
|---|---|---|---|
| `gather_stone` | 10 of 10 `done` in 21.6 to 21.9 s, **every bot at y 86.0**: a shaft 15 blocks down | 10 `done` in 28.8 to 34.8 s, at y 99 (8) or 100 (2) | 10 of 10 `done` in 23.9 to 28.5 s, **at y 98 (1), 99 (7) or 100 (2)** |
| `gather_logs` | 10 `done` in 40.8 to 47.1 s | **3 `done`** (55.1 to 59.0 s), 7 still running after 75 s | 10 of 10 `done` in 39.9 to 46.1 s |
| `drown_mining` | (10 of 10 alive, unhurt, `gather` stopped 6.2 to 6.5 s in) | The same | The same (6.2 to 6.7 s) |
| `drown_flowing`, four cobblestone given | 10 of 10 alive, unhurt, closed in at y 95.0 | not run | 10 of 10 alive, unhurt, closed in at y 96.0 |
| `drown_flowing_noblock` | 10 of 10 alive, unhurt, closed in at y 95.0 | 8 of 10 alive (run as `drown_flowing`, before the split) | **8 of 10 alive.** Two bots: `not rising …, and no block in the hotbar to close the water off with`, drowned, and twice more after respawning over the column |

**The change.** A `gather` keeps the cell it started in. The blocks come in shells around that
cell: of the blocks no more than 1.5 farther from it than the nearest one left, the bot takes the
one nearest to itself (`nextToGather` in `core/BlockMatch.h`, tested there on a floor of stone and
on two trees). Blocks as near are listed the higher one first, then by x and z, also for
`find_blocks`, whose order among equals was not fixed before.

- The shells are what keeps the bot near where it was sent. In the tests, with the bot dropping
  into every hole it makes, 16 blocks of stone are three deep at most, 128 six, 256 seven.
- The bot's own distance within a shell is for blocks in clumps. Nearest to the start alone
  (`5b19a51e…`), two trees as far away were taken a log at a time: in the lane that was read, the
  bot's plans were a walk of 4 to 6 steps before every log, where `main` and the after build have
  one walk between the trees (3, 1, 4, 3, 1 steps on `main`).

**`drown_flowing_noblock` lost two of ten, and that is this change.** The scenario's first block is
the one under the bot's feet in both orders, and the bot falls into the shaft of falling water with
it. The old order then took the pit's floor, and the bot had two cobblestone when the reflex
needed one (it ended a block lower, y 95.0). The new order's next blocks are up at the rim, so all
the bot can have is the drop of the first block, and twice it did not. A bot with no block to place
could not close falling water off before either (the surface reflex section's "not covered" list);
it is now a row that can be counted (and 10 of 10 again from `dddb4b1d…` on, where the reflex
breaks a block out of the wall: the section at the top). With four cobblestone given, 10 of 10. The cobblestone each
bot held when the reflex began, from the decision log: before, 2 (seven bots) or 1 (three), feet at
y 95.0; after, 1 (eight bots) or 0 (two), feet at y 96.0. The two with none are the two that
drowned.

**Not covered, and not seen**

- A second task C run on this build. The one that was made (section above) had the same request
  for 130 stone as the run before it, and ended three blocks under its start where that one was 65
  down.
- The fight scenarios on this build. The change is inside `gather` and in the order `find_blocks`
  lists blocks as near in; no fight scenario runs either.
- Real ground: dirt over the stone, caves under it, trees of different heights at different
  distances, ore in veins. Task A was run on it afterwards (2026-11-30, at the top): the nearest
  tree stood at the edge of the radius, which was a fence around where the job started, and the
  gather brought one log of eight. From `56fc2a4d…` on the radius is around the bot again. The floor it digs is no longer a shaft, but nothing looks at what is
  under it: the fall of the fourth task C run (11 points) is not addressed.
- `gather_logs` ends `broke 7 of 8` now and then (once before, twice after) and one log short in
  the inventory a few times, on both builds: not looked into.
- One `gather_stone` trial on the after build ended `path placed 1 cobblestone; inventory +15
  cobblestone`: moving about its pit, a gather can place what it gathers. The scaffold order
  (`set_scaffold`) is what holds blocks back, and it was at its default.
- What the search costs. A gather asks for the 96 nearest blocks now, not 8, so that a whole shell
  is among them. For a kind of block with fewer than that in reach (logs, ore) the search goes to
  the full radius either way; for stone it reads more than before. Not measured.
- A `gather` that is paused by a reflex far from where it started walks back there. Not run.

## 2026-11-30: task C a fourth time, and how deep a gather goes

Build: `Karakuri.dll` SHA-256 `8ab71815cb7fd15211d909b6f116415b3bb724132d310ce8cff2db57026b918b`
(the after build of the next section). One agent run with `tools/chest_run.py`, the same prompt and
request as the three before, world reset, peaceful, daytime.

`PASS: chest at 4,61,0 holds 128 of 128 cobblestone (18.4 min of game time after the request), deaths 0,
spawns 1, jobs started 10 (0 failed), chat replies 2`

| Run | Build | Chest | Deaths | Game time | Jobs (failed) |
|---|---|---|---|---|---|
| First | `892b8e4f…`, no surface reflex | 151 of 128 | 1, drowned | 13.7 min | 16 (2) |
| Second | `d4b58797…`, the surface reflex | 128 of 128 | 2, drowned | 17.5 min | 35 (7) |
| Third | `0db3df3b…`, the reflex swims clear of a ledge | 133 of 128 | 0 | 12.4 min | 23 (9) |
| Fourth | `8ab71815…`, a way out of a flooded shaft | 128 of 128 | 0 | 18.4 min | 10 (0) |

**This run says nothing about the way out of a flooded shaft.** No `gather` for stone dug into
water, the surface reflex never fired, and no bot floated in a shaft.

**What it shows is how deep a `gather` goes.** `gather 130 stone,cobblestone` started at y 66 and
had the bot at y 1 when the agent stopped it 244 s later, 65 blocks down and through deepslate (9
cobbled deepslate in the final inventory).

- 29 s into it: `hurt hp 9 (Fall)` at y 46, eleven points of damage in one fall. Nothing reacts to a
  long drop that opens under a digging bot (DESIGN 5.2, L0). Health was back at 20 by the end.
- The way back took 12.1 minutes of the 18.4: a `goto` to the chest from y 1 ran 245 s to y 25
  (sent again there, after the agent let paths place blocks), then 482 s more. `done: 5 replans;
  path placed 27 cobblestone, 5 dirt`. Over the whole run the server log has 15 replans: `partial
  path done` 9 times and `pillar jump did not rise` 6 times.

**Water, once.** `gather 4 *_log` crossed a pond (a plan with `swim 2`), and ended `done: broke 2
of 4: gave up after 4 blocks it could not break: could not get within reach: no path (1 nodes
searched …)`, the bot under water at y 59.7 with air 237 of 300. Four plans in a row had one node:
a `gather` is not kept afloat, it sank between its paths, and from more than two blocks under the
surface a plan has no move. The bot floated up once it was idle (air 300 five seconds later), and
`collect_items` sent to the floating bot went through: `plan found: … ascend 2 … swim 3`, on the
bank 7 s later. The build before this branch would have done the same there, by the code; that was
not run.

Jobs: `gather` 4, `goto` 2, `craft` 2, `collect_items` 1, `chest_put` 1. The agent counted about
45 tool calls.

Feedback from the agent:

| Feedback | Status |
|---|---|
| `gather` dove to y 1 for stone that was asked for at the surface: 60 blocks under the chest, through deepslate, with lava and caves down there, and a very long way back. A limit on the depth, or nearer blocks first, is wanted | Fixed on `79d352f7…` as far as the scenarios go ("where a gather takes its blocks", at the top): the blocks come in shells around where the job started, and 16 stone leave the bot one to three blocks down, not 15. There is no limit the agent can set. In the fifth run (at the top) the same gather ended three blocks under its start |
| `gather 4 *_log` broke 2 logs and 1 reached the inventory; the job did not say so, and reported `no path (1 nodes searched)` with the bot floating in water | As above: the bot had sunk. The result's `broke 2 of 4` and inventory change were there; a drop left behind is not named |
| `set_scaffold keep=64` left `placeable: 65`, against "keep 64 or more means paths place nothing" in its description: the bot had more than a stack of blocks | Open: the description is wrong for a bot with more than 64 blocks to place |
| With `keep=256` the climb back made 4 blocks in 90 s | Open: without blocks to place the way up is dug as stairs |
| A running `goto` does not take a changed scaffold order; it had to be sent again | Open: by the code the order is read at every plan, so it should; not looked into |
| Long jobs send no event for minutes | Open |
| A tool that wears out sends no event | Open (known) |

Not seen: a bot floating in a shaft on this build with an agent; a second run on this build; a
request from a real player.

## 2026-11-30: out of a flooded shaft

Builds (`Karakuri.dll` SHA-256):

- Before: `eb0d971082fba4ecd9e534514485bb9f1f34990af0182e68e074642ed4191a29`, `main` at `7c135ce`.
- After: `8ab71815cb7fd15211d909b6f116415b3bb724132d310ce8cff2db57026b918b`, built from `5a7e9c1`
  (one code comment was reworded after it; nothing else in the mod changed).
- On the way: `5b4f1e501235cb3223a0da6afa69c08d2595e09eae63af74dc4b2a3d56126fb1` (the planner change
  and the head kept up, `291f2f3`), `607f77a7e9e12e5821596269c63487b74e4b2e06c3f85ba6049a0ae5527c6338`
  (`f29c617`: the same with a path step's waits counted from the end of its digging).

**The scenarios.** Two in `tools/scenario.py`, from where the third task C run (next section) lost
five minutes: a 1x1 shaft in stone, water three deep at its bottom, the walls five blocks higher
than the water. The bot drops in and floats. `shaft_goto` gives it a stone pickaxe and 32
cobblestone and sends it, 4 s later, to a place on the grass six blocks away. `shaft_mine` gives it
the pickaxe and has it `mine` the block of the wall over the water's edge. Ten trials each.

| Scenario | Before | After |
|---|---|---|
| `shaft_goto` | **0 of 10 `done`.** In the lane that was read, every plan began with pillar steps out of the water (`pillar 5`, nothing to break) and ended `did not land` or `pillar jump did not rise`. 4 trials: `no progress after 4` (or 5) `replans`; 6: `stopped_by: surface`. The reflex fired in 9 trials. All ten bots floated in the shaft at the end | **10 of 10 `done`**, 15.7 to 16.0 s after the `goto`, on the grass, unhurt; the reflex fired in none. The first plan: `ascend 2, bridge 1, pillar 4; 3 blocks to break`. Two replans in every trial (below) |
| `shaft_mine` | 6 `done`, 4 `failed` with `stopped_by: surface`; the reflex fired in 9 trials. Five of the six took 5.2 to 5.5 s, as long as the four that were stopped (one took 3.2 s, with no reflex): a race with the reflex's 5 s | **10 of 10 `done`** after 3.6 to 3.9 s; the reflex fired in none; the bot floated at the end, air 298 or more |
| `drown_mining` | (10 of 10 alive, unhurt; `gather` stopped 6.2 to 6.5 s in) | The same: 10 of 10, `gather` `failed` with `stopped_by: surface` 6.2 to 6.5 s in, one reflex a trial |
| `drown_flowing` | (10 of 10 alive, unhurt, closed in) | The same: 10 of 10, closed in at y 95.0 |
| `drown_ledge` | (10 of 10 alive, unhurt) | The same |
| `swim_across` | (10 of 10 `done` after 16.1 s, one replan) | 10 of 10 `done` after 15.1 to 15.3 s, no replan; the reflex did not fire |

The fight scenarios on the after build, ten trials each, beside the last sweep (`8619232b…`, in the
surface reflex section below). The planner and the per-tick driver changed, and all of them run both.

| Scenario | `8619232b…` | After |
|---|---|---|
| A spider, the bot armed | 10 alive | 10 alive |
| A spider, unarmed | 10 alive, 8 unhurt | 10 alive, 8 unhurt |
| A zombie | 10 alive, 10 unhurt | 10 alive, 10 unhurt |
| Three zombies | 9 alive, 6 unhurt | 9 alive, 8 unhurt |
| A skeleton | 10 alive, 10 unhurt | 10 alive, 10 unhurt |
| A creeper | 10 alive, 10 unhurt | 10 alive, 10 unhurt |
| An angry enderman | 3 alive | 3 alive |
| A zombie and one sealed under the floor | 9 alive, 5 unhurt | 10 alive, 8 unhurt |
| `dig_in`, a zombie 3 blocks off | 9 alive, 8 unhurt | 9 alive, 3 unhurt |
| The same, 6 blocks off | 8 alive, 8 unhurt | 10 alive, 10 unhurt |
| The same, 9 blocks off | 10 alive, 9 unhurt | 10 alive, 10 unhurt |

Read as: no row moved by more than a trial or two in who lived. `dig_in` at 3 blocks has fewer
unhurt bots (3, and 3 on `607f77a7…`; it was 5, 5 and 8 on the three builds of the earlier sweep).
In that scenario a bot is unhurt when its `dig_in` ends `done` before the zombie reaches it. Run
again alone, twenty trials each: on `main` (`8d2211d56d3f07118d7c46b1ddf78e4142f7f21d088abeb6bde9fd8067977487`,
`7c135ce` built again) 18 of 20 alive and 12 unhurt; on the after build 20 of 20 alive and 9 unhurt.
Twenty trials do not tell 12 from 9. Over every run so far it is 30 of 50 unhurt before and 15 of
40 after, which is more than nothing. But the scenario has no water, and no plan in either
twenty-trial run had a block to break (76 and 87 plans in the server logs, all `0 blocks to
break`), so neither the head kept up nor the step's waits ran there; what is left is one more cell
read per planned node. Open.

**What was wrong**, from the third task C run's server log and from the before rows:

- A `goto` from a floating bot planned to pillar up the shaft. A jump does not lift a body in water,
  and the path executor takes the water under the bot for the block it was to place, so the step
  waited two seconds and ended `did not land`. The bot sank while it waited; from more than two
  blocks under the surface the next plan had no move at all (`no path (1 nodes searched …)`).
- Only an idle bot's head was kept up. A job that does not move the body (`mine`, `shelter`, a path
  step that breaks blocks first) let the bot sink, and after 5 s under water the reflex stopped it.

**The changes**

- The planner makes no pillar step from a cell of water (`core/Pathfinder.cpp`, tested on a flooded
  shaft in `tests/PathfinderTests.cpp`). From water the ways out are a bank, or the wall: two
  blocks dug over the water's edge and a climb onto it.
- The head is kept above water while a job or a reflex has the body too, before the job's own step,
  so a job that moves the body that tick still decides.
- Not for `gather` (a job trait, `digsOn`). On `607f77a7…`, where a `gather` was kept up as well,
  `drown_mining` gave 10 of 10 alive and unhurt but the `gather` was never stopped: it went on
  digging under the flooded pit for 72 to 84 s, ended `done` with `broke 21` (to 26) `of 40: gave up
  after 4 blocks it could not break`, and the bot was at y 61 at the end, in the sea under the
  arena, having dug out through the bottom of the scenario's stone 20 blocks down. And
  `drown_flowing` gave 9 of 10: one bot had no block (`not rising at y 97.0, and no block in the
  hotbar to close the water off with`) and drowned three times, twice more after respawning over
  the column; the other nine ended a block higher than before (y 96.0, not 95.0). Why was not
  looked into. With a `gather` left to sink, both rows are back to what they were.
- A path step's waits (a pillar jump, a swim, a walk) count from the end of its digging. On
  `5b4f1e50…` the climb out of the water ended `swim step timed out` 7 s after the plan, the two
  blocks' breaking included, and was planned again: three replans a trial, two since. That is all
  the change was seen to do: `pillar jump did not rise` still comes in every trial, after a plan
  with nothing to break.

**Seen besides, on the after build**

| Case | Seen |
|---|---|
| The way out, one lane read | `replan #1 at (x+1,97): placing failed` 10.7 s after the first plan: the bot was out of the water by then, on the wall's side. The next plan had `bridge 1`. `replan #2 at (x,97): pillar jump did not rise` 1.4 s later, the bot over the shaft's column; the third plan (`pillar 3`) went through. Which step failed to place, and what the bot stood on over the shaft, was not read. Two replans in all ten trials |
| `mine` from a floating bot, one lane read | `done: broke minecraft:stone` 3.6 s after it started; no `reflex` line |

**Not covered, and not seen**

- An agent's bot in a flooded shaft on this build. Task C was run once on it (section above), and
  no `gather` dug into water there.
- A shaft into a lake or a cave (the scenario's water is a 1x1 column in whole stone), walls that
  cannot be broken, a bot without a pickaxe (the two blocks are then broken by hand, from water).
- A bot more than two blocks under the surface when a plan is made: its start is still a cell with
  no moves. With the head kept up a `goto` no longer gets there by itself.
- The two replans a trial (`placing failed`, `pillar jump did not rise`): open; the way out costs
  16 s where the plan's steps would take about half.
- `place` still refuses a cell with water in it. A `gather` still digs down into water, and is
  stopped there as before. Nothing takes the bot to dry ground by itself: the agent sends the `goto`.
- A job that needs the bot on the bottom of deep water: it is lifted off it now. None exists.

## 2026-11-30: task C a third time, on the build that swims clear of a ledge

Build: `Karakuri.dll` SHA-256 `0db3df3be036c0c56fcf7c2f1046c9839798549d977b1bfc93c637c7032a46af`
(the after build of the next section). One agent run with `tools/chest_run.py`, the same prompt and
request as the two before, world reset, peaceful, daytime.

`PASS: chest at 4,61,0 holds 133 of 128 cobblestone (12.4 min of game time after the request), deaths 0,
spawns 1, jobs started 23 (9 failed), chat replies 2`

| Run | Build | Chest | Deaths | Game time | Jobs (failed) |
|---|---|---|---|---|---|
| First | `892b8e4f…`, no surface reflex | 151 of 128 | 1, drowned | 13.7 min | 16 (2) |
| Second | `d4b58797…`, the surface reflex | 128 of 128 | 2, drowned | 17.5 min | 35 (7) |
| Third | `0db3df3b…`, the reflex swims clear of a ledge | 133 of 128 | 0 | 12.4 min | 23 (9) |

One run each: the three differ in where the agent sent the bot to dig as much as in the build.

**The surface reflex fired nine times and got the bot's eyes out nine times**, 1.0 to 2.5 s after it
began. The only `hurt` event of the run is the fall at the spawn; the least air logged with the
reflex on was 200 of 300. All nine were in one place: `gather 135 stone` dug down from y 61 into
water and was stopped at (-29,46,21), 92 s in; the other eight came while the agent tried to get the
bot out of that shaft. In six of the nine the server log has `moves clear of a block over the next
column at y 46.2`. Whether the bot would have stayed under without that move is not known: the
blocks there were not read, and the move also runs in `drown_mining`, which passed before it
existed.

**Getting out took 5.4 minutes and the reflexes switched off.** From the first reflex (225 s after
the spawn) to the bot standing on stone (548 s):

| What the agent sent to the floating bot | Seen |
|---|---|
| `goto` to the chest, and to the trees | Both `no path (1 nodes searched, 55 scaffold blocks to place; …)` after 4 s, the bot under water by then; the reflex brought it up again |
| `goto` to the cell beside it, `mine` of a block in the shaft's wall (twice), `shelter` | Each `failed`, `stopped_by: surface`, 5 to 7 s after it started: the bot sinks while a job has its body, and the reflex stops the job |
| `place` of a block under the bot | `occupied by minecraft:water` |
| `mine (-28,50,21)` and `mine (-28,51,21)` with the reflexes off (by the agent's report; the log has the first `done` after 9.4 s with air 120, and the reflex starting at air 118 as soon as it was on again) | Both `done`; a `goto (-28,50,21)` then put the bot on the step, out of the water |
| `goto` to the trees from the step | `no path (1 nodes searched, …)`, and the bot back in the shaft's water 6 s later; up by the reflex, onto the step again, and a `goto` to the chest then went through (`4 replans; path placed 12 dirt`) |

Jobs: `goto` 7, `gather` 5, `mine` 4, `craft` 2, `chest_put` 2, `collect_items`, `place`, `shelter`
1 each. The agent counted about 65 tool calls, about 25 of them to get out of the shaft. One of the
five `gather` jobs dug into water.

Feedback from the agent:

| Feedback | Status |
|---|---|
| No way out of a flooded shaft with the reflexes on: any job takes the body from the swimming up, the bot sinks, and the reflex stops the job before it is done. The way out was to switch the reflexes off | Fixed on `8ab71815…` as far as the scenarios go ("out of a flooded shaft", at the top): the head is kept up while a job the agent aimed has the body, and a `goto` leaves by the wall. Nothing takes the bot to dry ground by itself. The fourth run (at the top) had no flooded shaft |
| `gather` digs straight down into water; the result says only `stopped_by: surface`, and the job queued behind it is cancelled | Open, as in the second run |
| `place` refuses a cell with water in it | Open |
| `goto` from water fails with `no path, 1 nodes searched`, which does not say that the start is the problem | A floating bot's `goto` goes through on `8ab71815…` (it had sunk under the surface while a pillar step waited). The message for a start with no moves is as it was |
| A `goto` said `done` while the bot was still in the water in the next column | Not found in the log: the two `goto (-28,50,21)` that ended `done` have the bot at (-27.9,50.0) and (-27.8,50.0), in that cell. The first `goto` from there did end with the bot back in the water |
| `gather 3 stone` left its three cobblestone lying a few blocks down | Open: `broke 3 of 3` with no cobblestone in the inventory change; `collect_items` fetched them |
| Paths can spend the cargo: one cobblestone placed on the way to the chest | Open, as before (6, 1, 15, 10 and 5 in the second run) |
| `wait_seconds` is capped at 45 s | Open (known) |

Not seen: a run in which the bot's head is held under the edge of a block as in the second run (the
blocks at this run's shaft were not read); a second run on this build; a request from a real player.

## 2026-11-30: a block over the next column (the surface reflex)

Builds (`Karakuri.dll` SHA-256):

- Before: `d4b5879787a25d0bb3ffe92b57ec6793635a904b5076c22a5bfe35a39c9fde7a`, `main` at `dda865a` (the
  build of the second task C run, below).
- After: `0db3df3be036c0c56fcf7c2f1046c9839798549d977b1bfc93c637c7032a46af`, built from `4ac21e1`.

**The scenario.** `drown_ledge` in `tools/scenario.py` builds the place of the two deaths in the
second task C run (below): two columns of water three deep in stone, side by side; the one under the
bot open to the sky, the other with stone over it. The bot drops into the open one, and 2 s later is
put 0.2 from the edge toward the other column (`tp`), so that 0.1 of its body is under that column's
stone. It has no job. Ten trials, five at a time, 60 s.

| Scenario | Before | After |
|---|---|---|
| `drown_ledge` | **0 of 10 alive.** The reflex fired once in each and never ended: `reflex surface failed: not rising at y 97.2: minecraft:air is over the bot`, 100 times in the ten trials; 11 `hurt` events each, dead 21 s after the reflex began (read in two lanes). y 97.2 is 1.8 under the stone over the other column | **10 of 10 alive, unhurt.** The reflex fired once in each: `moves clear of a block over the next column at y 97.2`, and `surface -> none` 0.95 s after it began (read in one lane of each batch). At the end the bot floated in the open column at y 97.4, air 299 or 300 |
| `drown_mining` | (10 of 10 alive, unhurt, on `8619232b…`) | 10 of 10 alive, unhurt; `gather` stopped 6.2 to 6.5 s in, as before. The new move ran here too: `moves clear … at y 96.0` in every trial. By the rule that takes an open cell beside the bot with stone over it, which the `gather` would have dug; it was not read from the world. The reflex was over 2.5 s after it began (read in one lane of each batch; 2.4 s before) |
| `drown_flowing` | (10 of 10 alive, unhurt, on `8619232b…`) | 10 of 10 alive, unhurt; `closed the water off over its head` 1.1 s after the reflex began, as before; closed in at the end |
| `swim_across` | (10 of 10 `done` after 16 s) | 10 of 10 `done` after 16 s, unhurt; the reflex did not fire |

The before row is the task C deaths again, in a place that was built for it: the same message, the
same height under the next column's block, and death. With the bot put in the middle instead (the
respawned bots of the before trials dropped into the same column from above and ended at x .5, y
97.4, air 299 or 300), it floats with its eyes out. So the reading of that run holds: the head stops under the edge of a block over
the column next to the bot's own.

**The change.** While it rises, the reflex looks at the columns the bot's body reaches into (within
0.35 of an edge of its cell). Where one has a solid block at the height the head comes up to, with
room under it, the bot swims toward the middle of its own cell as it goes up, for 2 s at most; then
it moves straight up as before. A wall does not count (no room under it), so by the code a bot in a shaft
with whole walls is not moved (in `drown_flowing` the move ran in no trial).

**Not covered, and not seen**

- Whether the move made the difference in task C. The run on this build (section above) had no
  death and the move ran six times in it, but nothing shows the bot would have been held without it.
- The fight scenarios on this build. Nothing they run was changed (the reflex's own job only), and
  the reflex fired in none of them on the build before.
- A block over the bot's own column (a real roof): still not passed.
- A bot that cannot get to the middle of its cell in 2 s (a current, something in the way): by the
  code it then reports `its head is under a block over the next column, and it did not get clear of
  it`, and tries again a second later; not seen.
- The idle bot's own swimming up (no reflex, the first 5 s under water) still moves straight up; the
  reflex takes over when the air is down by a third, as in the scenario.
- A body that reaches into two columns at once, or into a corner: in the tests of the pure function,
  not in a scenario.

## 2026-11-30: task C again, with the surface reflex

Build: `Karakuri.dll` SHA-256 `d4b5879787a25d0bb3ffe92b57ec6793635a904b5076c22a5bfe35a39c9fde7a`,
built from `main` at `dda865a`: the mod sources of the surface reflex section's after build
(`8619232b…`), built again. One agent run with `tools/chest_run.py`, the same prompt and request as
the first run (128 cobblestone), world reset, peaceful, daytime.

`PASS: chest at 4,61,0 holds 128 of 128 cobblestone (17.5 min of game time after the request), deaths 2,
spawns 1, jobs started 35 (7 failed), chat replies 2`

The delivery was made, in two batches (50, then 78), and **the bot drowned twice, with the reflex
on**. The first run took 13.7 min and 16 jobs with one death.

**The surface reflex fired six times.** Times are from the bot's spawn.

| When | What took the bot under | Seen |
|---|---|---|
| 128 s | `gather 128 stone`, digging down at (-41,56,36) | Job `failed`, `stopped_by: surface`; eyes out 1.5 s later (air 200, then 240) |
| 139 s | A `goto` to the chest sent to the floating bot: it sank while the job ran | The same: job stopped, eyes out 1.5 s later |
| 166 s | A `goto` to a cell 2 blocks off had just failed (`no progress after 3 replans`), the bot under water again | Eyes out 0.7 s later. A `goto` to a dry cell next to the bot then got it out, 62 s after the first reflex |
| 369 s | `gather 82 stone`, digging down next to the chest, at (6,48,1) | Job stopped. The bot rose from y 48.0 to 50.2 and stayed there, eyes under water: `reflex surface failed: not rising at y 50.2: minecraft:air is over the bot` 16 times, 2 s apart. Drowning damage from 11 s after the reflex began (24 `hurt` events, air -19); **dead 34 s after it began**, the reflex still `surface` |
| 425 s | A `goto (6,52,1)` started 0.4 s after the respawn walked the bot back into the same water; cancelled with the bot under at (5,49,0) | The same in the column diagonal to the first: `not rising at y 50.2: minecraft:air is over the bot` 14 times, a `goto` waiting behind the reflex the whole time; **dead 34 s after it began** |
| 903 s | `gather 40 stone`, digging down at (20,46,-1) | Job stopped, eyes out 1.4 s later. A `goto` out failed (`no progress after 3 replans`); the agent mined two blocks beside the column and sent a `goto` there: out 37 s after the reflex |

**Where it did not rise.** The bot's positions are from the decision log; the blocks were read from
the world after the run (`get_block`, the server started again on the world as the run left it):

| Death | The bot | Its column | The next column |
|---|---|---|---|
| First | feet at (6.2, 50.2, 1.5) | (6,50,1) and (6,51,1) water, (6,52,1) air | (5,52,1) stone |
| Second | feet at (5.2, 50.2, 0.5) | (5,50,0) and (5,51,0) water, (5,52,0) air | (4,52,0) andesite |

Both times the bot stood 0.2 from the edge of its cell, so its body (0.6 wide) reached 0.1 into the
next column, and the top of its head (50.2 + 1.8) was at y 52.0, the underside of the block there.
Its eyes (y 51.8) were in the water cell at y 51, a block under open air. So the reading is that its
head caught the edge of that block. That is what the positions, the blocks and the reflex's message
fit; nobody watched it, and no collision was traced. The reflex of this build looks only at the cell
over the bot's own column, found air, and neither moved sideways nor broke anything; with air there
it does not try to place a block either. The drowning scenarios of that build did not have this
case (their shaft has flush walls and open air over it). `drown_ledge` was built from it afterwards,
gave the same message and the same death, and passes on a later build (section above).

Jobs: `gather` 12, `goto` 15, `craft` 4, `chest_put` 2, `mine` 2. The agent counted about 85 tool
calls. Three of the twelve `gather` jobs dug down into water; each was stopped 5 s under it.

Feedback from the agent:

| Feedback | Status |
|---|---|
| The surface reflex can stay stuck and let the bot drown | Fixed on `0db3df3b…` as far as the scenario goes (section above). By the positions and the blocks read afterwards, the bot's head was under the edge of a block over the next column; the reflex now swims clear of one. The third run (at the top) had no death |
| `stopped_by: surface` reads as if the bot were safe; twice afterwards it was still in water, once with no air left | Open. The result is written when the reflex starts, before anything is known about how it ends |
| `gather stone` digs down under the water level, next to known water, and cannot be told to stay above a height | Open |
| `goto` takes the bot under water: one from a floating bot was stopped by the reflex, and one sent before a death walked the respawned bot back into the pit | Open. Getting out of each water hole took the agent a `goto` to a dry cell right next to the bot, once after mining a step by hand |
| Paths placed 6, 1, 15, 10 and 5 of the cobblestone being delivered | Open, as in the first run; the agent ended with `set_scaffold keep=80` |
| `gather` wore out a wooden pickaxe while the bot had a stone one (twice in the log) | Open; which slot was held was not read |
| `craft` walked 11 blocks to a crafting table it had placed earlier, out of sight | As built (a table within 16 blocks is used); the result does not say where it went |

Not seen: a run in which no `gather` digs into water; a request from a real player.

## 2026-11-29: getting to air (the surface reflex)

Builds (`Karakuri.dll` SHA-256):

- Before: `873fc43c2f14b74e935b22a990be23456022abfb0bcdf05a34bf519fb99d0e83`, `main` at `05fc364` (the
  build of the task C section's last table; nothing in the mod changed after it).
- After: `8619232b2c89421ec4c597b5140073dd63c77105c5e1f480ce93d625d48ccd03`, built from `62b1efa`, the
  commit that adds the reflex.
- On the way, none of them committed as built: `84ff5682…` (the reflex with the job paused and
  resumed, and the position trace printing the game's own under-water tests), `c8be5b27…` (the job
  stopped; swimming up only), `06e1ee34…` (the same with two more rise probes), `38d04c5c…` (closing
  falling water off; differs from the after build in tool descriptions and in `air_seconds` never going
  below zero).

**The scenarios.** Three cases without monsters, in `tools/scenario.py`. Under the arena's center a
block of stone 9 by 9 wide, 21 deep, with a 1x1 column of water four deep in it, under the stone the
bot stands on. The bot gets a stone pickaxe and `gather stone 40`: the nearest stone is the one
under its feet, so it opens the column itself and goes on gathering at the bottom, as in the task C
run. `drown_mining` fills the column with water sources; `drown_flowing` has one source at the top
and the water falling from it, as it does into a pit dug under a lake. `swim_across` is the case
that must not change: a moat six blocks wide and four deep around the bot, its surface one block
under the grass, and a `goto` to the far side. Ten trials each, five at a time, 90 s (the crossing
40 s).

| Scenario | Before | After |
|---|---|---|
| `drown_mining` | **0 of 10 alive.** Every bot died with `gather` still running, 27 s in: under water from about 2 s, drowning damage from 17 s (11 `hurt` events a second apart, 2 HP each), dead 5 blocks further down its own pit | **10 of 10 alive, unhurt.** The reflex fired once in each, 6.2 to 6.5 s in; `gather` ended `failed` with the reason below; the bot was up 2.4 s later and floated in the column for the 80 s left (hp 20, air 299 or 300 at the end) |
| `drown_flowing` | **0 of 10 alive.** The same death, 27 s in, deeper in its own pit; each bot then respawned over the open column twice more, fell in with no job and drowned again | **10 of 10 alive, unhurt.** The reflex fired once in each, 6.2 to 6.4 s in; `gather` ended the same way; the bot closed the water off over its head and stood in a dry pit at the end (`enclosed: true`, air 300) |
| `swim_across` | 10 of 10 `done` after 16 s, unhurt | 10 of 10 `done` after 16 s, unhurt; the reflex did not fire |

The scenarios that were there before, on the same two builds and on `c8be5b27…` between them
(ten trials each; "unhurt" counts trials with no damage at all). None has water, and the surface
reflex fired in none of them on the after build.

| Scenario | Before | `c8be5b27…` | After |
|---|---|---|---|
| A spider 3 blocks from a bot at 12 HP with a wooden sword | 10 of 10 alive | 10 alive | 10 alive |
| The same, unarmed | 10 alive, 10 unhurt | 9 alive, 8 unhurt | 10 alive, 8 unhurt |
| A zombie 3 blocks from an unarmed bot at 12 HP | 10 alive, 10 unhurt | 10 alive, 10 unhurt | 10 alive, 10 unhurt |
| Three zombies 3 to 4 blocks from an unarmed bot at 20 HP | 9 alive, 8 unhurt | 9 alive, 6 unhurt | 9 alive, 6 unhurt |
| A skeleton 12 blocks from an unarmed bot at 12 HP | 10 alive, 10 unhurt | 10 alive, 10 unhurt | 10 alive, 10 unhurt |
| A creeper 6 blocks from an idle bot at 20 HP | 10 alive, 10 unhurt | 10 alive, 10 unhurt | 10 alive, 10 unhurt |
| An enderman 8 blocks off, angered at the bot | 4 alive | 5 alive | 3 alive |
| A zombie 3 blocks off and a second one sealed in a cell under the floor | 9 alive, 3 unhurt | 10 alive, 3 unhurt | 9 alive, 5 unhurt |
| An unarmed bot at 12 HP sent `dig_in` with a zombie 3 blocks off | 9 alive, 5 unhurt | 9 alive, 5 unhurt | 9 alive, 8 unhurt |
| The same, the zombie 6 blocks off | 10 alive, 10 unhurt | 9 alive, 9 unhurt | 8 alive, 8 unhurt |
| The same, the zombie 9 blocks off | 10 alive, 10 unhurt | 10 alive, 10 unhurt | 10 alive, 9 unhurt |

Read as: the two drowning rows changed for certain, and the crossing did not change. The others
move by a trial or two between the two later builds as well, which differ in nothing these
scenarios run (closing falling water off, and tool descriptions). `dig_in` with the zombie 6 blocks
off went 10, 9, 8: both deaths on the after build were read, and in both the zombie stayed on the
running bot until it died on open grass (in one it hit the bot 27 blocks from the start, 6 s after
the flee began; in the other the flee ended with the zombie beside the bot, and the resumed `dig_in`
refused with `a monster is right next to the bot`). No water in either. Whether that row moved
would take more than ten trials to say.

**What the game does**, read from the position trace (`kr debug trace`) on `84ff5682…`:

| What | Seen |
|---|---|
| The air supply (the synched `AirSupply` value, read from the data items: the SDK's `getShort` has no symbol in 26.60) | 300 with the head out; one less every tick with the eyes under water; four more every tick with them out. It runs on below zero: the `hurt (Drowning)` events, a second apart and about 2 HP each, all carried `air: -19`. From 20 HP that is 10 s |
| The eyes under water: the block at the eyes is a liquid, with the bot in water (what the idle bot's swimming up always used) against the game's `isUnderLiquid` | The same on every trace line read (one every 10 ticks, through four dives). `isImmersedInWater`, which the decision log's `submerged` came from, lagged at the surface, and was false in some `hurt (Drowning)` events of the before runs; `submerged` is now the eye test |
| Moving straight up from the floor of the column | 96.0 to 98.8 in 2 s, eyes out; about 1.4 blocks a second |

So the reflex starts with the eyes under water and 200 of 300 ticks of air left (5 s under), which
leaves 10 s of air and 10 s of damage to get up, and ends once the eyes have been out for 10 ticks.

**What happens to the job.** Paused and resumed like under any other reflex (`84ff5682…`),
`drown_mining` gave 9 of 10 alive, but the reflex fired 86 times in the ten trials: each resumed
`gather` let the bot sink again, and 5 s later it swam up again, every 9.5 s, with `job_paused` and
`job_resumed` each time and the job still running at the end. The one that died had moved one block
sideways at the bottom on its fifth resume, under the stone: there the reflex did not lift it (the
server log said `not rising … something is over the bot` every 3 s) and it drowned 21 s later. So
the job is stopped when the reflex takes the body: `job_finished`, `failed`, `gather 40 stone:
stopped: the bot was running out of air under water and gets its head out first; the job took it
under, so it is not resumed`, with `stopped_by: surface` in its data. On `c8be5b27…` that gave 10 of
10 alive and unhurt, one reflex per trial, 6.2 s in.

**Falling water.** On `c8be5b27…`, which only swims up, `drown_flowing` gave **0 of 10**: the job
was stopped at 6.2 s as above, and the bot then rose from y 95.0 to 95.6 in the 21 s it had left.
Each respawned bot fell back into the column with no job and drowned there too (three deaths a
trial): the idle bot's swimming up does not lift it either. With water breathing and the reflexes
off (`06e1ee34…`), a bot in a ten-deep column of falling water rose 0.03 blocks in every 10 ticks
whatever it did: moving up, moving up and jumping, moving up at three times the speed, and nothing
at all (`kr debug risemove`, `riseboth`, `risefast`, `risenothing`, 3 s each; by the time jumping
alone and the local move had their turn its head was out at the top). Falling water holds a
simulated player where it is. So when the bot does not gain a quarter of a block in a second with
its eyes under water, the reflex places a block from the hotbar in the first cell over its head
(against the shaft's wall), and the water under that block runs off. Seen in all ten trials of the
after column: `closed the water off over its head at (1000,97,1000)` 1.1 s after the reflex started,
and the reflex over 0.6 s later, with the bot standing on the floor of a dry pit, closed in. The
block was one of the two cobblestone the `gather` had picked up.

**Seen besides**

| Case | Seen |
|---|---|
| A flee that takes the bot under water (`digin_zombie_3` on `c8be5b27…`: one bot ran off the arena's edge and fell into water 40 blocks below, a zombie after it) | `flee -> surface` after 5 s under water at y 59 (air 200), up at y 62.1 2.3 s later, `surface -> flee` with rule `low_health`: the flee went on. Alive at 6 HP at the end |
| A `goto` sent while the bot swam up (`c8be5b27…`) | `job_paused … waiting behind the surface reflex`, `job_resumed` 1 s later when the reflex ended |
| That `goto`, and a second one sent to the floating bot: out of the 1x1 column to the grass 6 blocks away (`c8be5b27…`) | Both failed (`no progress after 3 replans`, `no path`). The plan was `pillar 1, ascend 1, walk 5`, and a pillar jump out of water does not land. While the `goto` ran the bot sank, and the reflex brought it up again, both times |
| `shelter` on the after build (its block placing moved into a helper the reflex shares) | `done: sheltered at (1000,101,1000); inventory -10 dirt`, `enclosed: true` |

**Not covered, and not seen**

- Something solid over the bot's head (a ledge, a cave roof, ice): the reflex does not get past
  it. Seen once here, in the resume variant above; with the job stopped at the first sign the
  scenario no longer gets a bot there. In the second task C run (2026-11-30, above) it killed the
  bot twice, and the block was not even over the bot's own column: by its position and the blocks
  read afterwards its head was under the edge of a block over the next one, and the reflex, which
  looks only at its own column, reported `not rising at y 50.2: minecraft:air is over the bot`.
  From `0db3df3b…` on it swims clear of such a block (2026-11-30, at the top); a block over its own
  column still stops it.
- Falling water with no block in the hotbar to place, or nothing solid next to the cell over the
  head to place it against (an open waterfall): by the code the reflex gives up and tries again a
  second later; not run here. The scenario's bot always had cobblestone. Without a block the bot
  drowned (0 of 10 in a scenario built for it); from `dddb4b1d…` on the reflex breaks one out of
  the wall first (2026-11-30, at the top).
- A bot held in the middle of a falling column when it is closed off (it drops with the water); a
  current that carries the bot sideways; water deeper than 10 s of swimming (about 14 blocks, then
  another 14 while taking damage); bubble columns; lava (the test is for water).
- A job that was waiting behind a flee when the flee took the bot under water: it is stopped like
  any other, with a reason that is wrong there (`the job took it under`). In the one flee seen under
  water the bot had no job.
- Longer swims. `swim_across` is one crossing of six blocks, and only the air at its end was read
  (300): how close a `goto` over wider water comes to the 5 s is not known.
- The standing order for scaffold blocks: closing the water off uses any scaffold block in the
  hotbar, whatever `set_scaffold` holds back; only cobblestone was seen placed.
- What the bot does next. It is left floating in the column (10 of 10 still there after 80 s, hp
  20, air 299 or 300), or standing in the pit it closed, and a `goto` out of the column failed. In
  the third task C run (2026-11-30, above) getting a floating bot out took the agent 5.4 minutes
  and the reflexes switched off: every job sent to it sank it, and the reflex stopped the job. From
  `8ab71815…` on a `goto` or a `mine` sent to a floating bot goes through ("out of a flooded shaft",
  at the top).
- Nobody watched from a client. The task C run was repeated with an agent on a later build of the
  same sources (2026-11-30, above): the reflex got the bot's head out four times of six.

## 2026-11-29: first look from a client

Build: `Karakuri.dll` SHA-256 `97683996e421b56bed96939432fc613f40b59952bf03ef54ee7e17305ec34eb4`. One
player joined the test server with a Bedrock client on the same machine (the client's exact version
was not recorded), peaceful, daytime. The bot was driven over MCP and from the console while the
player watched and answered; the last row is the player's own command.

| Check | Seen by the player |
|---|---|
| A bot spawned 3 blocks in front of the player | Visible as a player, default skin, its name over its head, and listed among the players |
| Held item: a wooden sword given and selected, then `hold` to a slot with dirt | The sword in its hand, then the dirt |
| `goto` 6 blocks | Walked naturally, facing the way it went |
| `mine` on dirt and a grass block by hand | The arm swung, the block cracked, the head faced the block |
| `place` dirt, twice | The blocks appeared; **the arm did not swing** |
| Killed with `kill`, respawned a second later | Fell over and dropped its items; visible again at the respawn point. Given a sword and sent walking, it showed the sword and walked: not invisible after its first death |
| `/kr ` and `/kr status ` typed in the chat box | The subcommands were offered, then the bot's name |
| The player's own `/kr goto vex ~ ~ ~` from a few blocks away | The bot walked to the player (`goto (-56,69,19) done` in the log) |
| The player hit the bot | It flashed red and was knocked back, like a player |
| The player dug out the block under the bot | It fell, naturally |

The held item shows without sending an equipment packet by hand, and the bot stays visible after
dying: neither of the two problems CFSP works around or reports was seen here.

**The command list.** With `/kr` typed, the chat box listed one usage line per subcommand, 26 in all
(a screenshot from the player). Bot arguments read `<bot: string>`, small enums show their values
(`<off|on>`, `<take|put>`, `<east|west|north|south>`), and positions `<pos: x y z>`. Two lines read
badly: `/kr debug <op: karakuri::dbg::DebugOp> <bot: string>` (an enum with 14 values shows its C++
type name instead), and `/kr gather <bot: string> <item: string> [count: int]` (it takes blocks). The
debug probes are listed to every operator.

Changed after the look, on `26fef1cfd77f4225702a9ae7a18fdb4913dfd38b021f3621f5251ac882233769`: the
gather argument is named `block`, and the debug enum is named `KarakuriDebugOp`. Not seen in a
client. From the console on that build: `kr debug jump` and `kr debug stare` ran, `kr scaffold t 2 on`
answered `t keeps 2 scaffold blocks back; planks may be placed`, and `kr gather` took a plain name
or a quoted pattern or list (`kr gather t "*_log" 1` started, `kr gather t "dirt,grass_block" 1` ended
`broke 1 of 1`); unquoted, `*_log` and `dirt,grass_block` are syntax errors.

Not looked at: fighting, eating, sleeping, swimming and digging in as they look from a client; a
second player; the bot in the player's chat; anything at night.

## 2026-11-29: task C, a delivery asked for in chat

Builds (`Karakuri.dll` SHA-256): the agent run on
`892b8e4f06eaa7bcdbccf484808003e2818b1ba1e708f9e3bbf263543efe198e` (the commit that adds chat events);
the last table's `gather` row on `873fc43c2f14b74e935b22a990be23456022abfb0bcdf05a34bf519fb99d0e83`.

**The pieces**, over MCP and from the console, with two bots (`ann`, `vex`) in the world:

| Case | Seen |
|---|---|
| `kr say ann vex, please put 5 cobblestone in the chest next to me` | A `chat` event: `<ann> vex, please put 5 …`, `data: {from: ann, message: …, x: 3, y: 61, z: 0, bot: true}`. The game's chat event fires for a simulated player's chat |
| `say` as `vex`, the second bot | First build: the event named `ann` as the speaker (simulated players share one network identity, and the event picked the first). Fixed: `<vex> On my way.` with vex's position |
| `chest_put` 5 cobblestone at the chest, then 3 more at the nearest chest | `data: {chest: "4,61,0", holds:minecraft:cobblestone: "5", moved: "5"}`, then `holds: 8` |
| `tools/chest_run.py --setup-only`, then a bot delivering 4 of 6 by hand, then the other 2 | `FAIL: the bot never spawned`; `FAIL: chest at 4,61,0 holds 4 of 6 cobblestone (never complete) …`; `PASS: chest at 4,61,0 holds 6 of 6 cobblestone …, chat replies 1` |

A real player's chat has not been seen arriving (no client was connected for this).

**The agent run** (`tools/chest_run.py`, prompt in `tools/chest_prompt.txt`; world reset; peaceful,
daytime). The prompt does not say what will be asked. Once the agent's bot had spawned, the stand-in
said `vex, please bring 128 cobblestone and put it in the chest next to me`.

`PASS: chest at 4,61,0 holds 151 of 128 cobblestone (13.7 min of game time after the request), deaths 1,
spawns 1, jobs started 16 (2 failed), chat replies 2`

- The bot answered within 3 s (`On it, ann: 128 cobblestone into the chest next to you. I start with
  nothing, so I need wood and a pickaxe first.`) and at the end (`Done, ann: the chest next to you at
  4,61,0 now holds 151 cobblestone …`). It found the chest from the speaker's position in the event.
- **It died once, by drowning.** `gather stone` with radius 32 dug down from y 63; at y 42 the bot was
  under water in the pit and kept mining, losing 1 HP a second (24 `hurt` events, each with
  `in_water: true, submerged: true` in its state) until it died at y 36, with two stone pickaxes and
  about 66 cobblestone on it. Nothing reacted to drowning then (DESIGN 5.2, L0). It started over from the
  respawn point with a smaller radius and delivered in two batches.
- The scorer first counted the death as a failure. DESIGN 8.3 asks only that the chest holds the
  amount, so the scorer now passes on that and prints the deaths beside it. By either reading the
  delivery was made and the bot died once.
- Jobs: `gather` 8, `craft` 4, `goto` 2, `chest_put` 2. The agent counted about 45 tool calls.

Feedback from the agent:

| Feedback | Status |
|---|---|
| Nothing reacts to drowning: the job ran straight to death | Partly. On `8619232b…` the scenarios pass ("getting to air", above): a `gather` that mines into water is stopped after 5 s under it and the bot gets its head out. In the second run (2026-11-30, at the top) that happened four times of six, and the bot drowned the other two |
| `gather` with `count: 128` ran as `gather 64`, cut without a word | Fixed on `873fc43c…`: counts up to 256 run as asked, more is refused (seen: `count is 1 to 256; send the rest as another gather` for 300, and 128 accepted) |
| `gather` with a large radius digs down without limit (y 63 to y 36) | Open; the tool's description now says a large radius can lead far underground |
| Paths placed 11, 3 and 7 of the cobblestone being delivered; `set_scaffold keep` would stop that but also the climb out | Open: the policy cannot say "anything but this item" |
| A tool about to break gives no warning; it shows only in the next `inventory_change` | Open |
| `craft` with `ingredients` makes a new crafting table whenever none is within 16 blocks: three stand in the world | Open |
| `goto` to an unreachable cell fails after 20000 nodes without saying why | Open (known since 2026-11-28) |

Not seen: a request from a real player; a request that needs judgment ("some wood", "enough for a
house") or a second speaker.

## 2026-11-29: scenario runs, and what they changed

Builds (`Karakuri.dll` SHA-256):

- Before: `e3b0eecbbdcf11a99f6094947eaa3f821d03e1a3ad2affd617868bf113dcb1dc`, built from `72844cf`. It behaves
  like `f10d7fe` (night runs 11 to 13) and adds only the decision log and `kr mark`.
- After: `215892f4553caa62e7e65b24ffd336096cc9de0da2ab1a4d3a249e3dda7d7eb4`, built from `67907fd`, for the
  scenario table. The closed-in table is on `bfc9f4b2…` (`72c9f49`) and the MCP table on `ea705a86…`
  (`c2858aa`) unless a row names another; both are earlier builds of the same branch, and what
  changed after them is in "Tried on the way".

**Scenario runs.** `tools/scenario.py` builds a grass arena floating at y 100 for each of five lanes,
200 blocks apart, rebuilds it before every trial, and puts one bot and its monsters on it the same
way each time. Night, natural spawning off, normal difficulty, clear weather held; no agent, only
reflexes and console commands. Ten trials each, five at a time. "Unhurt" counts trials with no damage
at all.

| Scenario | Before | After |
|---|---|---|
| A spider 3 blocks from a bot at 12 HP with a wooden sword | 10 of 10 alive | 10 of 10 alive (4 of 5 in a shorter run on `ea705a86…`) |
| The same, unarmed | 10 alive, 8 unhurt | 10 alive, 8 unhurt |
| A zombie 3 blocks from an unarmed bot at 12 HP | 9 alive, 8 unhurt | 10 alive, 10 unhurt |
| Three zombies 3 to 4 blocks from an unarmed bot at 20 HP | **4 alive**, 3 unhurt | **9 alive**, 9 unhurt |
| A skeleton 12 blocks from an unarmed bot at 12 HP | 10 alive, 10 unhurt | 10 alive, 10 unhurt |
| A creeper 6 blocks from an idle bot at 20 HP | 10 alive, **0 unhurt** (all blown up, ending at 12 HP) | 10 alive, **10 unhurt** |
| An enderman 8 blocks off, angered at the bot | 8 of 20 alive | 3 of 10 alive (7 of 20 on `34a97e0c…`) |
| A zombie 3 blocks off and a second one sealed in a cell under the floor, 4 blocks to the side | not run | 9 alive, 4 unhurt |
| An unarmed bot at 12 HP sent `dig_in` with a zombie 3 blocks off | 8 alive; done after 10 s | 10 alive; done after 6.5 s (3 digs failed and the flee dug in instead) |
| The same, the zombie 6 blocks off | 10 alive; done after 11 s | 9 alive; done after 11 s |
| The same, the zombie 9 blocks off | 10 alive; done after 12.5 s | 10 alive, 10 unhurt; done after 8 to 12 s |

Read as: three zombies and the creeper changed for certain; the rest are within what ten trials can
tell apart. The enderman is as bad as before.

What the "before" runs showed, read from the decision log of the first sweep (same source, build
`e1ccdcae79e8b482ae3cc7a2102e08a4955c079a2cfb693e2904a064e2b1326a`, weather not held; its counts were
within one trial of the table's, except for the enderman):

| Seen | Changed |
|---|---|
| Creeper, 10 of 10: the flee ran about 24 blocks and started to dig in, and ended with the bot two blocks down the hole (y 99.2 in all ten; a creeper counts only while it sees the bot). The dig stopped there. The creeper walked up to a bot standing in an open pit and blew up (20 to 6 HP in the trial read in full) | A reflex that is closing the bot in finishes that first |
| Three zombies, 6 deaths: three on the ground and three at the bottom of an uncapped hole. In the one of the first kind read in full, the flee ended once fewer than two zombies had been within 6 blocks for 5 s, with all three still walking up; the bot stood still, was hit by two at once and fled again at 14 HP, too late | Once fleeing, the bot keeps fleeing while a monster is within 16 blocks |
| One zombie, both deaths: at the bottom of the hole (y 98). The flee dug in with the zombie 7 blocks behind; in the one read in full the zombie arrived before the cap, and the bot was hit five times in the open hole until it died | The flee digs in with 2.6 blocks of room for every second the dig takes (about 11 for dirt by hand) |
| `dig_in` sent with a zombie 3 blocks off: the job waited behind the flee for 10 s, and nothing said so | A flee leaves the body to `dig_in`, `shelter` or `sleep` once there is that room; a job waiting behind a reflex reports `paused` |

Tried on the way and dropped, each because of a count:

| Tried | Seen |
|---|---|
| A `dig_in` that was already running keeps the body when a flee starts | Zombie 6 blocks off: 0 of 10 alive, each killed in its hole (10 of 10 before). Zombie 9 blocks off: 10 of 10 unhurt in 3.8 s. Dropped: it is held back like any job until there is room |
| A paused `dig_in` resumes the column it had started | With the flee yielding to it, the job walked back to its old hole, toward the zombie: zombie 9 blocks off, 5 of 10 alive and no dig finished. Now it starts over where the bot stands |
| The enderman flee waits for 11 blocks of room like the others | 4 of 10 alive (weather not held). An enderman is not outrun, so the flee digs where the bot stands, as before |
| Every monster within 16 blocks counts as a pursuer and for the room a dig-in needs (`bfc9f4b2…`) | Three zombies 10 of 10 alive, one zombie 9 of 10. But it counts a monster in a cave under the bot, which never comes; not run with one |
| Only monsters whose target is the bot count (`8855ad55…` for pursuit, `c43c58f4…` for the room too) | A summoned zombie takes about a second to pick its target (14 of 76 logged sightings were not flagged; all 44 at a hit were). A dig-in started in that second lost: one zombie 6 of 10 alive and none unhurt, three zombies 7 of 10, the cave case 7 of 10 |
| A monster counts when the bot is its target or it sees the bot (the "after" build) | The table above; the cave case 9 of 10 against 7 |

**Weather.** The enderman counts differed by server run on the same source: 10 of 10 alive in the
first sweep (5 angered, all dug in unhurt), 7 of 10 in a second run, 20 of 20 unhurt in a third. With
clear weather then held, that third run gave 8 of 20. In rain an enderman keeps teleporting and
hardly attacks (the game's rule; the weather itself was not logged in those runs). Earlier enderman
rows in this file did not record the weather.
With clear weather the enderman reaches a digging bot about 2 s after it is angered and kills it in 2
more; three blocks of dirt and a cap take about 4.

One zombie that kept up with a sprinting bot and hit for 1 (20 ticks apart, 1.5 blocks behind for 30 s)
looked like a baby zombie; the bot ended at 3 HP after falling off the arena. Not counted separately.

**The closed-in check** (now a search for a sealed pocket), seen over MCP:

| Case | Seen |
|---|---|
| `dig_in` on grass | `enclosed: true` |
| A block mined out of the wall at head height from inside, then one at the feet, then one more beyond it (runs 4 and 11) | `enclosed: true` after each (the column check called the first one open) |
| A zombie summoned on the cap of that widened hole | `enclosed: true`, no reflex, `threats: 0`, HP 20 |
| The cap mined from inside | `enclosed: false`, `threats: 1` |

Not tried on this build: a shelter with zombies pressed against its walls (run 10), a monster inside
the pocket (run 9). Both are unit tested on ASCII maps only.

**Over MCP** (a minimal JSON-RPC client; the bot on an arena):

| Case | Seen |
|---|---|
| `tools/list` | 25 tools, `gather` among them |
| `mine`, then `mine`, `collect_items`, `craft diamond_pickaxe` and `eat` with `queue: true` (on `50f083e0…`) | The four returned `state: queued`; `bot_status` listed them. Each started when the one before it ended `done` (`inventory +2 dirt` from the collect). The craft failed (`needs 3 diamond, 2 stick`), and `eat` ended `cancelled`: `not started (the job before it failed)` |
| `gather grass_block,dirt` 3, radius 8 | First build (`1b6b977a…`): 2 blocks in about 70 s, then stopped by hand. Each drop lay in the hole its block left, and `collect_items` walked up to it again and again without picking it up (the hang recorded on 2026-11-28). After making the collect step into the item's cell: `done` within 45 s, `broke 3 of 3; inventory +3 dirt, +1 string`, `data: {"broke:minecraft:grass_block": "3"}` |
| `craft wooden_pickaxe` with 3 oak logs | `failed: missing ingredients; wooden_pickaxe needs 3 any planks, 2 stick; ingredients=true would craft them from the inventory first` |
| `craft iron_pickaxe`, `ingredients: true` | `failed: cannot make iron_pickaxe: short of 3 iron_ingot` (not the blocks or nuggets an ingot could be made from) |
| `craft wooden_pickaxe`, `ingredients: true`, no crafting table near | `done: crafted 1; made on the way: 1 crafting_table, 12 oak_planks, 4 stick`; a crafting table stood next to the bot; inventory -3 oak_log, +3 oak_planks, +2 stick, +1 wooden_pickaxe |
| A bot at 7 HP, a zombie summoned 5 blocks off, then `goto` | `state: paused`, `paused_by: flee`; `bot_status` showed the job with `paused_by: flee`; a `job_paused` event with `data: {"by": "flee"}` |
| Then `dig_in` | Started at once (the flee had made room), `done: dug in` 75 ticks later, `enclosed: true` |

**The tools.** `tools/night_run.py --setup-only` wrote its mark; with a bot spawned after it that
gathered one block, `--check-only` printed `FAIL: deaths 0, spawns 1, day not seen, logs mined after
day 0`, and before the mark `FAIL: no setup mark in the decision log`. `tools/world_reset.py` saved
the world as a template before the first run of the day and put it back after the last (5.0 MB of
arenas gone; the folders compared equal).

**Agent night runs 14 to 16** (the "after" build `215892f4…`; `tools/night_prompt.txt` unchanged; the
world reset from the template before each; scored by `tools/night_run.py` from the decision log):

| Run | Score | What happened |
|---|---|---|
| 14 | **PASS** (`deaths 0, spawns 1, day seen, logs mined after day 3`) | `gather` 4 logs at dusk. A creeper 4 blocks off started the flee and blew up anyway (20 to 19 HP); the gather resumed and finished (4 broken, 3 picked up). Sword crafted with `ingredients`. At night, with a zombie 6 blocks off, the agent's `dig_in` ran at once. No hurt or reflex event until the `day` event. In the morning 3 logs; a burning zombie villager hit it (17 HP), the fight reflex won |
| 15 | **PASS** (`… logs mined after day 4`) | 8 logs, a sword and a pickaxe by early night. `dig_in` failed (`could not close the top: no solid block next to the target`): the bot stood on the crafting table its craft had placed, so the hole went two blocks into the ground and the cap's cell was above it. The agent mined one block deeper and placed dirt overhead by hand (`enclosed: true`). No damage all night. In the morning 4 logs |
| 16 | **PASS** (`… logs mined after day 4`) | 2 logs at dusk, then two zombies within 5 blocks (more in a cave below) started the flee; the agent's `dig_in`, sent during the flee, finished. Sword crafted in the hole after mining a side block for the table. No damage all night. In the morning two zombies and a creeper stood 2.6 blocks away at the bot's depth on a slope; the agent waited for the zombies to burn, then 4 logs (one creeper flee of 5 ticks on the way) |

Task B: 3 of 3 on this build, against 1 of 3 on `ff8835cd…` (runs 11 to 13). Three runs do not
settle a rate; no run met the cases that killed bots before (a spider on an unarmed bot, a camped
respawn point), and in all three the bot was dug in before it was hit.

Feedback from the three agents:

| Feedback | Status |
|---|---|
| `dig_in` from on top of a block (the crafting table) leaves an open hole two deep (run 15) | Fixed on `044e05ea80d3aee0e081cef9acb1193d13ef5b50061d32846559d515b43109bf`: the dig starts higher and still ends three blocks into the ground. Seen: from on top of a crafting table at y 102 the bot dug in at y 98, took the table along, `enclosed: true`. On that build the `dig_in` scenario with a zombie 9 blocks off gave 10 of 10 alive, a zombie on an unarmed bot 9 of 10 |
| After `gather` the bot holds an empty slot, the sword put away (runs 14, 16) | Fixed on the same build: `gather` selects the slot it started with (seen: slot 0 with a sword before and after) |
| `gather`, like `goto`, spends planks and dirt as scaffold, also the dirt a `dig_in` needs for its cap (runs 14, 15, 16) | Fixed on `97683996…`: paths do not place planks unless `set_scaffold` allows it, `set_scaffold keep` holds blocks back, and a job's result says what its paths placed (see "What paths may place") |
| The creeper flee starts at 4 blocks and the creeper still blows up (run 14) | Open. In the creeper scenario (6 blocks, open grass) 10 of 10 were unhurt |
| `craft` does not say that it placed a crafting table, or where (runs 14, 15) | Open |
| `craft` in a 1x1 hole fails with `nothing was placed (something may be in the way)` (run 16; run 8) | Open |
| `dig_in` accepts a spot with open ground one block away at the hole's depth (a slope) (run 16) | Open |
| Enclosed, `threats` is 0 with a creeper 3 blocks outside; nothing warns before leaving the hole (run 16) | Open |
| `nearby_entities` lists cave monsters like surface ones (run 15) | Open. The observation now knows which ones see or target the bot; the tool does not report it |
| Waits stop at 45 s: a night takes 10 to 12 polls (runs 14, 16) | Open |
| The fight reflex hits a burning zombie and catches fire (run 14) | Open |
| `gather` reports 4 broken when 3 were picked up (run 14) | Open |

**Task A: an iron pickaxe from nothing** (`044e05ea…`, the build with the two fixes above;
`tools/iron_run.py` with the prompt in `tools/iron_prompt.txt`; the world reset from the template;
peaceful, daytime with the daylight cycle off, as on 2026-11-28). The setup removed 7 crafting tables,
furnaces and chests that earlier runs had left within 64 blocks of the spawn, then wrote its mark.

| | 2026-11-28 (`f68b6fe`) | This run |
|---|---|---|
| Score | Succeeded, no deaths (read from the log by hand) | `PASS: iron pickaxe after 3648 ticks (3.0 min of game time), deaths 0, spawns 1, jobs started 9 (0 failed)` |
| Jobs | 68 | 9: `gather` 3 (6 logs, 12 stone, 3 iron ore), `craft` 5 (wooden pickaxe with `ingredients`, stone pickaxe, furnace, sticks, iron pickaxe), `smelt` 1 |
| Game time | About 12.5 min | 3.0 min |
| Tool calls by the agent's count | Not recorded | 17, of them 11 that drove the bot |

One run. The iron ore lay 20 s of `gather` from where the stone was; a world without ore that near
has not been tried. No job was queued: each returned within `wait_seconds` except the first gather.
The scorer sees the inventory, deaths, spawns and jobs; it does not see how many tool calls the agent
made (the count above is the agent's own) or what the bot spent on the way.

Feedback from the agent:

| Feedback | Status |
|---|---|
| The furnace craft reported -11 cobblestone and -3 planks for a recipe of 8 cobblestone | The agent guessed path building, and the server log agrees: the walk back to the crafting table planned `ascend 4, pillar 6`, which placed six blocks. Fixed on `97683996…`: the result now says `path placed …`, and planks are not placed by default |
| `craft` and `smelt` do not say where they placed the crafting table or furnace | Open (also night runs 14 and 15) |
| `smelt` picks its fuel without saying how much it needs (it took 2 logs for 3 iron; the agent crafted its sticks first so the wood was not burned) | Open |
| `gather` lists what it mined on the way to the target (7 cobblestone, dirt, gravel) only in `inventory_change`, not under `broke:` | Open |

**What paths may place** (`Karakuri.dll` SHA-256
`97683996e421b56bed96939432fc613f40b59952bf03ef54ee7e17305ec34eb4`, the commit that adds `set_scaffold`).
Over MCP, a bot on an arena, each `goto` to a cell straight above it:

| Case | Seen |
|---|---|
| 8 planks in the hotbar, nothing else; `goto` 3 up | `bot_status`: `scaffold: {keep: 0, planks: false, placeable: 0}`. `failed: no path (20000 nodes searched, search limit reached, 0 scaffold blocks to place; 8 more are held back: planks, or kept by set_scaffold)`; the planks untouched |
| `set_scaffold planks: true`, the same `goto` | `done: 0 replans; path placed 3 oak_planks; inventory -3 oak_planks`, `data: {"placed:minecraft:oak_planks": "3"}` |
| 5 dirt added, `set_scaffold keep: 3, planks: false`; `goto` 3 up | `placeable: 2`. It pillared two up, then `failed: no path (… 0 scaffold blocks to place; 8 more are held back …); path placed 2 dirt`; 3 dirt and the 5 planks left |
| `set_scaffold keep: 2`, the same `goto` | `done: path placed 1 dirt`; 2 dirt left |
| `set_scaffold` with neither argument | `give keep, planks or both` |

The flee does not follow the policy. On this build: three zombies on an unarmed bot 10 of 10 alive,
one zombie 10 of 10 unhurt.

Task A again on this build: `PASS: iron pickaxe after 3650 ticks (3.0 min of game time), deaths 0,
spawns 1, jobs started 9 (0 failed)`. The walk back to the crafting table again pillared out of the
pit, now without planks, and said so: `craft 1 iron_pickaxe: crafted 1; path placed 5 cobblestone, 1
dirt; inventory -5 cobblestone, -1 dirt, -3 iron_ingot, +1 iron_pickaxe, -2 stick`. The agent's
report named it ("the result reported those placed blocks"). New in its feedback: `smelt` takes the
furnace out of the inventory to place it and leaves it standing, without saying so; a path that fails
partway has already placed blocks (the third row above).

Not seen: an agent using `set_scaffold` (none had a reason to in task A); a night run on this build;
`kr scaffold` from the console (seen later, see "first look from a client").

**Not seen on a server**: task A in another place; night runs on the build with the two fixes above; the cases that killed
bots in runs 12 and 13; the `rule` field of reflex events and
`decision_log: false` (the log itself was written); `job_resumed` after a reflex lets go of
a waiting job; `missed` in `wait_for_event`; the shared planning budget when several bots plan in the
same tick (five fled at once in every scenario batch, but plan times were not read); the new tools listed by an MCP client that connected before the server was
updated (the session's client kept its old list, so `gather` and `craft` with `ingredients` were
called with a plain JSON-RPC client).


## 2026-11-28: the gaze guard's timing, spiders, the night-run setup

Build: `Karakuri.dll` SHA-256 `1f6232aa2a574584f643758fc7a0f28e50417b870c4cc2e02a5e8f07dff56acb`. The
rows were seen on development builds of the same branch just before it; the last one,
`a9b5ff5dacf7c22dfda7f7920add21871370f709b9e24376bde9504dc5b38b24`, differs only in the server
instructions' text.

| Case | Seen |
|---|---|
| A probe calls `simulateLookAt` and reads `getViewVector` right after | The view still pointed where it was (26.8 degrees off the target on the first tick); the look shows the tick after |
| `staresafe` (looks at the head every tick, guard on), the guard checking the current view only (`33e72f95…`) | Stayed calm, but the view was within 10 degrees of its head on 98 of 300 ticks, twice |
| Same, the guard also checking the pending look intent | 0 of 300 ticks, 4 times at 3 to 10 blocks |
| `tools/night_run.py --setup-only` with monsters left at the spawn while no player was near | `Killed Zombie, Drowned, ...`; afterwards no monster within 48 blocks of the spawn, the animals left |

A spider against the bot at 12 HP, night, grass (more trials on the experiment builds; reverted):

| Build | Trials |
|---|---|
| `be937982…`, unarmed: dig in at once when the nearest monster is a spider 3+ blocks off (dig-in stepping back over its column after a knock) | 7 valid: 5 alive (dug in, or got away), 2 died (one knocked 2.4 blocks off the hole, one `moved out of reach`) |
| `0979aca7…` (the merged code), a wooden sword | 2 died: the fight reflex hit it, then at 8 and 7 HP the armed flee turned away and the spider hit it to death |
| `a9b5ff5d…`, a wooden sword, keep fighting a spider at low health | 4 of 4 won (4 hits each but one of 2), at 6 to 15 HP left; in 5 more trials the spider never engaged |

## 2026-11-28: a spider against an unarmed bot (not fixed)

Night set by command, daylight cycle off, natural spawning off, normal difficulty, grass, empty
inventory, the bot at 12 HP (`damage`) with a spider summoned 1 to 3 blocks away. Spiders hit for 2
about once a second and keep up with a sprinting bot. Each line is one trial; the changes tried
were reverted, and none is in a commit.

| Build | What it did | Trials |
|---|---|---|
| `06f6952c…` (committed flee) | Flee, digs in once it has a gap | Dug in after 2 hits; caught and hit 5 times (12 to 0), died. A third, at 20 HP, ended alive at 12 |
| `09169483…` (lone spider: fight instead of flee) | Fight reflex from the first hit | 3 of 4 died (from 10 to 12 HP); one won with 4 HP left after 14 hits |
| `9fca64ac…` (hit twice in 3 s while fleeing: dig in where it stands; dig-in steps back over its column after a knock) | Flee, then dig in when caught | 10 trials, 7 never caught (fled or dug in, alive). Of the 3 caught: one on sand could not dig and got away at 14 HP; two died, caught at 7 to 8 HP, the 4 s dig losing to 2 a second (once `digging: moved out of reach`) |

An open 1x1 shaft three deep held: with the cap removed, a provoked spider stayed at the rim
(1.5 to 2.8 blocks away, `hostile: true`) for 30 s and never hurt the bot. So the hole works once
dug; digging it with a spider already on the bot does not. With a weapon the fight reflex runs until
8 HP, and a wooden sword kills a spider in about 4 hits (not measured here).

## 2026-11-28: wider find_blocks

Build: `Karakuri.dll` SHA-256 `06f6952c78ce96a37749f206c0f8b3abd8f31e1cd686a1b016c562aac9db0a2a`. Day, at the run 6 spawn (0,63,0).

| Query | Seen |
|---|---|
| `*_log`, radius 16 | None (as in run 6, where the agent tried oak, birch and spruce one at a time) |
| `*_log`, radius 64, limit 5 | An acacia tree 16.6 to 18.7 blocks away; the search stopped at 18; 0.9 ms |
| `oak_log,birch_log`, radius 64, limit 3 | Oak logs at 62.5 blocks; 10.8 ms |
| `*iron_ore`, radius 64 | Two, at 48.9 and 62.2 blocks (exposed ones only past 16); 11.4 ms |
| `stone`, radius 64, limit 5 | Stopped at 5 blocks with 477 seen; 0.2 ms |
| `diamond_ore`, radius 64 | None; 12.6 ms for the full search |

## 2026-11-28: endermen

Build: `Karakuri.dll` SHA-256 `a2711394d2bf88ef904547a29b6e47fc4c85bc24ec9e7dfae6f97a23a8a4a4a2`
for the last table and the cap-on-top row; it differs from the commit's build
(`3d9c371b966ddd2097fe8dcdf13663d49ac3ce54133ebec7c6f1b33118784269`) only in tool descriptions
and a comment. The rest was seen on development builds of the same branch just before it,
which differed in temporary logging and tool descriptions. Day, normal difficulty, an empty
inventory; the flat stone platform at y 100 unless grass is named.

Endermen, reflexes off (the debug `stare` probes look at a point every tick, bypassing the guard):

| Case | Seen |
|---|---|
| Looking at its head from 10 blocks | Angry after 7 ticks; hits of 7 at 1.6 s, then one a second: 20, 13, 6, 0 (seen 4 times) |
| Looking at a point 1.5 blocks east of its head (bearing not logged) | Angry at 128 ticks, when it had walked to 5.5 blocks |
| Looking at its body or feet from about 10 blocks, or at the ground, 15 s each | Stayed calm |
| `tp ... facing` its head every 0.25 s for 15 s, and 8 `goto`s past one | Stayed calm (`tp` facing does not seem to turn the head the way `simulateLookAt` does) |
| Angered with `damage`, the bot dug in (`dig_in`) | No damage and the cap stayed for 60 s; it lost interest and wandered off (its distance was not logged) |
| Same, the enderman summoned on the cap and then angered | It teleported 23 to 31 blocks off at once and stayed there, hostile for about 20 s; HP 20, cap in place, `enclosed: true` for 60 s |

Run 5's death (three hits of 7 in about 2 s on a `goto` at dusk) matches an angry enderman.

With the gaze guard and the hostility change:

| Case | Seen |
|---|---|
| `staresafe` (looks at the head every tick, guard on), 3 times at 4 to 12 blocks | Stayed calm for 15 s each; the log shows `looked away from an enderman` |
| An enderman held in a minecart 4 blocks behind a dirt block; `mine` the block | `done: broke minecraft:dirt`, the enderman calm |
| Same, `attack` a husk standing in front of it | `target down after 21 hits`; the enderman calm at 40 HP |
| Same, `goto` past it and back | Both `done`, the enderman calm |
| Reflexes on, a calm enderman and one husk | `threats 1`: the enderman is not counted (before: `threats 2`, an outnumbered flee at 20 HP, and the fight reflex could pick the enderman) |
| `hurt` events | `EntityAttack by enderman`, `EntityAttack by husk`, `FireTick` |

An angry enderman, reflexes on:

| Case | Seen |
|---|---|
| Before the deadly flee, stone | Fled at 13 HP after the first hit, sprinting; died 12 s later |
| Deadly flee, 16-block radius, grass (twice) | Fled at 20 HP. Once dug in but walked out of the finished hole 2 ticks later; the likely cause is that `enclosed` rounded the feet of a bot still dropping in up a block and found no cap (not seen directly; fixed together with the radius below). Once the enderman teleported 24 blocks off, the flee let go and the dig was cancelled halfway. Both died |
| Fixed (`enclosed` while falling, 64-block radius), grass, twice | Fled at 19 and 13 HP (fall damage), dug in after 3.7 s each, no hit; the enderman stayed angry at about 21 blocks for 25 s, then calmed |
| Same, stone (no quick dig by hand) | Fled at 20 HP, sprinting; died 9 s later |

On `a2711394…`:

| Case | Seen |
|---|---|
| `staresafe` at 10 blocks | Stayed calm for 15 s |
| A messy run (a stray husk killed the bot twice, a `tp`) after a `staresafe` | An enderman was angry at the bot with no probe and no `damage` (`none -> flee (... deadly ...)` before any command). Likely the guard's timing (see "the gaze guard's timing"): it let the head point at the enderman every other tick |
| An enderman held in a minecart 8 blocks due south of the respawn point; the bot killed 6 times | Stayed calm after every respawn |
| A zombie pigman 4 blocks away | `hostile: false`; after `damage ... entity vex`, `hostile: true` |
| Angry enderman, reflexes on, grass | `none -> flee (hp 20, ... deadly ...)`, `dug in at (-100,69,61)` after 7 s, HP 20, `enclosed: true` |

## 2026-11-28: keeping away from creepers

Build: `Karakuri.dll` SHA-256 `14bb58fe1d4335f76a93f3bff9010b4d82eadfe1a323beb6819032c469939784`
(the commit that sizes the flee's dig-in gap to creepers), for the last table. The rest was seen
on development builds of the same branch just before it: the measurements and most rows on
builds that also logged the creeper's distance every 5 ticks, and the row marked `ecee6f24…` on
`ecee6f2474f1e181e76b6da7949a36e436d9eceba58ec7f6de9f205543c4b194`, which still let the flee dig in
only with no creeper within 16 blocks. Day, normal difficulty, a flat stone platform at y 100.

Creepers, measured with reflexes off:

| Case | Seen |
|---|---|
| A creeper walks up to a standing bot | Its fuse flag (`ActorFlags::Ignited`) went on at 2.9 blocks; it exploded about 1.5 s later (20 to 6 HP) |
| The bot walks away (`goto`) | The creeper is slower than a walking bot; the gap grew faster from 16 blocks. Walking at a standing bot it closed about 2.6 blocks a second |
| The bot stops at 16 blocks | The creeper stood still for about 2 s, then came back at it |
| `attack` with an iron sword (creepers allowed, a test build) | Killed it in 3 hits, no damage taken |
| `attack` with a wooden sword (same) | The creeper exploded mid-fight and killed the bot from 20 HP; the job reported `target down after 3 hits` |

With the creeper reflex:

| Case | Seen |
|---|---|
| A creeper walks up to an idle bot | `reflex none -> flee (... creeper 3.9 ...)`, `flee -> none (... creeper 16.1 ...)`; no fuse, HP stayed 20. The creeper then came back, and the cycle repeated every 15 s or so |
| A creeper 3 blocks from a walled-in bot (stone on all sides and above) | No reflex; the creeper wandered as close as 3.3 blocks over about 35 s and never lit its fuse; HP 20 |
| A `goto` whose straight line passed a creeper | Fled at 3.7 blocks, came back to the job at 16; the `goto` ended `done`, HP 20 |
| `ecee6f24…`: the same `goto`, then `attack` with a wooden sword | Fled at 3.8, stopped at 16.2, HP 20; `attack` failed `no monster nearby (creepers are not attacked: the bot keeps away from them)` |

Night set by command, daylight cycle off, natural spawning off, on grass:

| Case | Seen |
|---|---|
| Unarmed, 12 HP, empty inventory: a zombie at 4 blocks, a creeper summoned 9 blocks away | Fled, dug in with 9.9 blocks to the nearest monster: `dug in at (-54,64,43)`. 75 s later HP 18, `enclosed: true`, the creeper 6.2 blocks off and the zombie 10.6, no explosion |

Agent night run 4 (the prompt of runs 1 to 3, on the build above): 3 deaths, no log gathered.
Five zombies were within 6 blocks of the spawn at dusk; the bot died there once, the flee reflex
then dug it in 30 blocks away, and the agent widened the hole sideways for dirt, which made it a
sealed pocket that `enclosed` (a 1x1 column check) does not count. Before dawn a creeper on the
surface 3.8 blocks away, with dirt between, started the creeper flee: the bot climbed out among
zombies and died (17 to 0 HP in 5 s), then died again at the respawn point, which was in the same
group of monsters. Alive at the `day` event, dug in by the flee at 3 HP.

Fixed on `c10bb894c4fe1e1abe7f63a8d410733e5838609be8f69c50023a383b0a875e38` (the commit that
counts only creepers that can see the bot), day, flat stone:

| Case | Seen |
|---|---|
| Bot in a sealed 3x1 stone pocket (`enclosed: false`), a creeper summoned 2.5 blocks away outside the wall | No reflex in 30 s, HP 20 |
| Open ground, a creeper summoned 6 blocks away | `none -> flee (... creeper 3.9 ...)`, `flee -> none (... creeper 16.1 ...)`, HP 20 |

A creeper that keeps coming back still costs an idle or working bot most of its time (see DESIGN
step 2, Next).

Outnumbered flee, on `a38653f914d09b4f6247df00e1615967e437fb4c8a7bd169dbc70951f471d19f`, which differs
from the commit that adds it (`61330e42d564d17dc3dec7fc1bb7dc9b69eba8ce3820b443f3af4fa1ffd8b72d`)
only in the `set_reflexes` description; night set by command, daylight cycle off, natural spawning off, on grass, unarmed with an
empty inventory:

| Case | Seen |
|---|---|
| Three zombies summoned 3 to 4 blocks away | `none -> flee (hp 20, ... threats 2 ...)` before any hit; dug in at (-41,65,23) at 20 HP |
| Killed with three zombies 1 to 3 blocks from the respawn point (twice) | Both times `respawned: ...; 3 monsters near` and `none -> flee (hp 20, ... threats 3 ...)` at once. First: the flee went down into a pit with the zombies on it; capping a hole and pillaring both failed with the zombies in the way, and it died. Second: fled about 30 blocks and dug in at 17 HP |

## 2026-11-28: digging in, and fleeing with somewhere to go

Build: `Karakuri.dll` SHA-256 `573d2c216a3ba49ad43c0f49628b353246179f0f89310141802487bb3401f465`
(the commit that adds `dig_in`); the first two tables were seen on development builds of the
same branch just before it.

| Case | Seen |
|---|---|
| `dig_in` on grass with an empty inventory | Dug three blocks, dropped in, closed the top with the dug dirt: `dug in at (-20,64,10)`; `bot_status` `enclosed: true` |
| Two zombies summoned over the hole (normal difficulty) | No reflex for 15 s, HP stayed 20 |
| `goto` out of the hole | Broke the cap and pillared out with the dirt: `done` |
| `dig_in` on cobblestone by hand | Dug, but nothing dropped, so the top stayed open (an early build); it now refuses up front naming the blocks |
| Walking speed | A hilly 20-block route took 8.9 s; after walking through straight runs without stopping, a flat 30-block run takes 7.0 s (a player's walking speed) |
| Unarmed flee at 12 HP from one zombie (early build) | Flickered flee/none every tick at the threshold and stood still, then ran but the zombie kept up. Fixed: flee now stops 2 HP above where it starts (unit tested) |

Night set by command, daylight cycle off, natural spawning off:

| Case | Seen |
|---|---|
| Unarmed, 12 HP, a zombie at 3 blocks | Fled, then dug in once the zombie was 7 blocks behind; health came back |
| Unarmed, 12 HP, empty inventory: a zombie at 3 blocks east, three at 10 west, a creeper 9 north | Fled about 14 blocks between them, dug in: `dug in at (-40,65,4)`, HP back to 17 |
| Unarmed, 12 HP, a skeleton 12 blocks away, while a `goto` ran | The skeleton counted as a threat (ranged monsters count from 14 blocks), the bot fled and dug in at once; the `goto` ended `failed: stopped: the bot dug in while fleeing; send it again when it is safe` |

**Agent runs: through a night on normal difficulty** (same prompt as the run below, bot spawned at
dusk with an empty inventory, natural spawning on):

| Run | Deaths | What happened |
|---|---|---|
| 1 | - | Not a night test: the daylight cycle was still off from an earlier run. Before that was noticed, the flee reflex dug the bot in after a creeper took it to 7 HP, and it recovered; it died once when `mine` walked it into water next to a drowned |
| 2 | 2 | A skeleton shot it while it wandered looking for trees (it stopped counting as a threat beyond 6 blocks), and an agent `dig_in` that the flee reflex had paused resumed after the flee dug in, and broke its own cap. Both fixed (ranged threats; `dig_in` ends once enclosed; a job paused by a flee that ended in a hole is stopped). Survived the rest of the night dug in |
| 3 | 1 | A creeper walked up during dusk work and exploded (20 to 6 HP); the bot died fleeing among other monsters. After respawning it walled in with `shelter` and took no damage until the `day` event |
| 4 | 3 | With the creeper reflex; see "keeping away from creepers" |
| 5 | 1 | On `61330e42…` (the outnumbered flee). No logs within 16 blocks of the spawn; at dusk, before the `night` event, a `goto` 34 blocks off to look for trees took three hits of 7 in about 2 s (20, 13, 6, 0). The low-health flee started at 13 HP with 2 monsters near, the nearest 1.2 blocks, and replanned once before the death. The killer was not logged; 7 per hit fits an enderman, which the agent saw 10 blocks away after the respawn. Respawned with `1 monsters near`, the fight reflex killed it (14 bare-handed hits, 17 to 19 HP). The agent's `dig_in` at the respawn point refused stone, it walked 5 blocks to grass and dug in about 30 s after nightfall, then stayed enclosed until the `day` event at 20 HP. No wood gathered |
| 6 | 0 | On `3d9c371b…` (the enderman handling). A zombie at the spawn at dusk took the bot to 16 HP; the fight reflex killed it bare-handed (22 hits) and HP came back. No logs within 16 blocks; an 18-block `goto` east (to y 64, three below the surface) dug down to it, and the agent's `dig_in` there only had to close the top: dug in about 30 s after dark, no hurt or reflex event until the `day` event, HP 20. No enderman came near (the gaze guard never turned the head). No wood gathered |
| 7 | 0 | On `06f6952c…` (wider `find_blocks`). The agent searched `*_log` (radius 32: an acacia 23 blocks off) and `oak_log` (64: 62 blocks off) at once, and sent `mine` to the acacia. Within 9 s of the spawn, before dark, 5 monsters were near: the setup's `kill @e` does not reach unloaded chunks, and run 6 had left two zombies and a spider at the spawn. The outnumbered flee ran it about 50 blocks east at 20 HP; a creeper flickered the flee on and off 4 times in 3 s at 3.1 to 3.7 blocks. A second group: an arrow, a drowned, and a spider that kept up with the sprinting bot for 5 hits (20 to 3 HP); the flee's dig-in failed (`moved out of reach`) and it dug in later, at 5 HP. Sealed underground until the `day` event, at 5 HP with no food. No wood gathered |
| 8 | 0 | On `1f6232aa…`, set up by `tools/night_run.py` (no monster left at the spawn). `oak_log` found nothing within 64 blocks (savanna); `*_log` found the acacia 25 blocks off, and the bot mined 3 logs before dark. `collect_items` ran 40 s without finishing (reflex and then the agent's `dig_in` replaced it; the logs had been picked up). A skeleton shot it twice (20 to 13), the fight reflex turned to flee, which dug in at once. Inside the hole: 12 planks, sticks, a crafting table (the first sword failed with `no free spot to place a crafting_table` until the agent mined a niche), a wooden sword and a wooden pickaxe. Sealed until the `day` event, 18 HP (hunger 16, no food). Final: sword, pickaxe, 3 dirt, 1 plank, 1 stick |
| 9 | 3 | On `bac79d2c…` (the `dusk` event; the prompt now asks for 3 logs after the `day` event; `tools/night_run.py` checks it). FAIL. The setup killed 24 monsters, but the restarted server was at night and kept spawning while it cleared: 12 monsters around the spawn within 40 s. Died to that crowd, then to a spider while unarmed, then to a zombie that the agent's `dig_in` closed into a pit with the bot. Dug in by the flee after the third respawn; in the morning a witch's poison took it to 2 HP, it mined 4 logs. Fixes: the setup sets day before clearing and clears again at dusk; `dig_in` refuses with a monster next to the bot and fails if one is in the hole |
| 10 | 1 | On `a2e4ad24…`. FAIL. Mined 6 logs and crafted a sword around dusk; `shelter` (planks) closed it in at 13 HP. Then the flee fired 4 times with 3 to 4 monsters near while it stood in the shelter and finally walked it out into arrows: the new check for a monster in the hole looked one block around the bot, so zombies pressed against the shelter walls counted as inside and `enclosed` went false. Fixed: only the bot's own column counts (a shelter with 4 zombies against its walls stayed `enclosed: true`, no reflex, 15 s). After respawning, dug in by the flee; 4 logs in the morning |
| 11 | 0 | On `ff8835cd…`. **PASS** (`deaths 0, day seen, logs mined after day 4`). 2 acacia logs at dusk; outnumbered at nightfall, the flee dug it in (the craft it was running ended `stopped: the bot dug in while fleeing`). In the hole: sticks, a crafting table placed in a niche the agent dug, a wooden sword. No hurt or reflex event until the `day` event. About 2 minutes after daybreak, with monsters still near, it walked 23 blocks to an acacia, mined 4 logs, picked them up and made a wooden pickaxe. HP 20 throughout the night |
| 12 | 15 | On `ff8835cd…`. FAIL (`deaths 15, spawns 3`). A creeper chased it 40 blocks off course at dusk. Armed with a wooden sword, it was outnumbered (3 monsters) and fled, and a spider killed it; again after respawning. Then a witch, zombies and skeletons camped the respawn point (0,63,0) and killed it every 10 to 20 s; with reflexes off, `dig_in` refused the stone there. The agent removed the bot and spawned it again twice, which the first checker missed (it counted from the last spawn; now from the run's setup, and a second spawn fails). In the morning it mined 5 logs, then died again |
| 13 | 1 | On `ff8835cd…`. FAIL (`deaths 1`). 2 log drops caught in the tree out of reach. At nightfall a zombie hit it at the foot of the tree: fight, then flee at 14 HP, but the zombie stayed within 1.3 blocks and hit it every second until it died (the agent's `dig_in` waited behind the flee). After respawning among 9 monsters the flee dug it in at 11 HP; no hurt until the `day` event. In the morning 8 logs, a sword and a pickaxe |

Representative task B passed once, in run 11 (no death, 4 logs mined after the `day` event, checked
by `tools/night_run.py`). On the same build runs 12 and 13 failed on deaths: 1 pass in 3. Every run
from 9 on did the morning work; what fails is the night: a monster that keeps hitting a fleeing bot
(a spider in run 12, a zombie at the foot of a tree in run 13) and a respawn point camped by monsters. Run 8 had no
death and gathered wood and crafted through the night, but the prompt did not ask for morning work. Runs 6 and 7 had
no death, but the bot did no work
(run 6: no trees within the 16 blocks `find_blocks` then saw; run 7: it found a tree at once but was
chased off by monsters left from run 6) and no agent went back to work in the morning. Open from these runs:

| Feedback | Status |
|---|---|
| An approaching creeper triggers nothing until it explodes | Fixed: the bot keeps away (see "keeping away from creepers"). In run 4 it pulled the bot out of a sealed pocket; fixed with a line-of-sight check. No creeper came near in run 5 |
| The respawn point sits among the monsters that killed the bot; no tool to move it | By design: only a bed moves it (same rules). The `respawned` event now names how many monsters are near, and the outnumbered flee starts at once; one of two respawns among three zombies still died (a pit) |
| Bare-handed against several zombies the bot fights first and flees only after losing half its health | Fixed: outnumbered, it flees at any health. Not triggered in run 5 (one threat counted at the death) |
| A monster hitting for 7 (likely an enderman) kills a 20 HP bot in about 2 s; the low-health flee starts after the first hit and is too late | Fixed for endermen (see "endermen"): bots no longer look at their heads, and flee and dig in at any health from an angry one. On stone without a pickaxe it still dies. Not yet tried in a night run |
| `goto` walks past monsters at night with no detour or warning | Open (run 5) |
| `spawn_bot` keeps the given y: 4 blocks above the ground meant fall damage | Open (run 5) |
| The flee can run into a pit where the monsters follow and nothing can be placed | Open. Seen again 2026-11-29: a bot hit at the bottom of its own uncapped hole neither fights nor climbs out |
| `enclosed` only checks the 1x1 column: a hole widened sideways is still sealed but not counted | Fixed 2026-11-29: a sealed pocket counts (run 4) |
| `inventory_change` is empty for `mine` and `collect_items` when the pickup lands after the job ends | Open (run 4) |
| `find_blocks` limited to 16 blocks, one block type (no "any log") | Fixed: 64 blocks, lists and `*` patterns (see "wider find_blocks"). In run 7 the agent used `*_log` and found a tree at once |
| `dig_in` fails without suggesting where it would work (a cave under spawn, sand) | Open; the failure now names the blocks |
| `goto` to a target with no floor searches 20000 nodes, or spends blocks building up to it | Open |
| `collect_items` sometimes hangs next to an item; `mine` leaves drops on the ground | The hang: fixed 2026-11-29 for a drop lying in a hole (the collect steps into its cell, then gives it up). `gather` mines and collects in one job |
| `eat` picks the food (ate rotten flesh with an apple available) | Open |
| `wait_for_event` from cursor 0 replays old events | By design (use the returned cursor) |
| `goto` to a target below the surface digs down to it, saying so only in `inventory_change` | Open (run 6) |
| `dig_in` in an existing pit only closes the top, and its result does not say so | Open (run 6) |
| Waits stop at 45 s: sitting out a night takes many polls | Open (runs 6, 8) |
| `craft` needing a table in a closed hole fails without saying how to make room, and leaves the table in the wall | Open (run 8) |
| No warning that dusk is near | Fixed: a `dusk` world event about 75 s before night (run 9 on) |
| `enclosed` turns false while a niche is dug in the hole's wall, though the pocket is still sealed | Fixed 2026-11-29 (run 11) |
| A fleeing bot hit every second by a monster that stays next to it (spider, or a zombie where the way out is blocked) | Open (runs 12, 13) |
| Monsters camp the respawn point; the bot dies on every respawn | Open (run 12); only a bed moves the point (same rules) |
| `attack` never targets animals, so a bot cannot hunt for food | Open (run 8) |
| A spider keeps up with a fleeing bot and hits it again and again; the flee never fights back | Armed: fixed, the bot keeps fighting (4 of 4 won with a wooden sword). Unarmed: open; every tried strategy lost some trials, and the server instructions now tell agents to make a sword. Run 7's first group was left over from run 6 |
| An agent's `dig_in` waits silently behind a running flee | Fixed 2026-11-29: the flee yields to it with room, and a waiting job reports `paused` (run 7) |
| A creeper at about 3 blocks flickers the creeper flee on and off | Open (run 7) |
| Test setup: `kill @e` before a run misses monsters in unloaded chunks, so runs start with the previous run's monsters | Fixed: `tools/night_run.py` loads the spawn area with a ticking area before killing monsters |

## 2026-11-28: surviving the night

Build: `c7440a3`, `Karakuri.dll` SHA-256 `86936a03ab42cf4e291c5b3e6aad4dcbc5ed03493870c0c7fd6bdb83a08569cd`
(some rows were seen on development builds just before it, as noted); the last table is on the
next commit's build (SHA-256 `627decc8c4abb71d75c21550b098fe1620174fcbb7446259cf9a7a008f1dfbe4`).

| Case | Seen |
|---|---|
| `mine` iron ore with only a wooden pickaxe | `failed: minecraft:iron_ore needs a better tool to drop anything`; with a stone pickaxe `done`, and `collect_items` got the raw iron |
| Fight reflex with a pickaxe held and a sword in the hotbar | Switched to the sword, killed a husk in 3 hits |
| Flee reflex (development build) | At 6 HP with two husks, fled about 40 blocks while health recovered. Died twice: once to hits during knockback, once in deep water (a husk followed it in, then drowning) |
| Rising in deep water (`/kr debug rise*`) | Jumping bobs and sinks; moving straight up rises about 1.5 blocks per second |
| Idle in deep water | Surfaced from y=55 and floated 20 s without damage |
| `goto` out of deep water to the shore | 11 swim steps, out over the bank, `done`, no damage |
| `sleep` by day | `failed: beds only work at night` |
| `sleep` at night | Walked 19 steps to a bed and slept; the `day` event followed. With a bed only in the inventory it placed one and slept |
| `shelter` at night, then a zombie summoned next to it | 10 cobblestone walls and roof; the bot stayed at 20 HP for 15 s |
| `night` / `day` events | Arrive as world events (empty bot) and match any bot filter |

**Agent run: through a night on normal difficulty.** A headless Claude Code (karakuri tools only)
spawned a bot at dusk with an empty inventory and was told to keep it working and alive until
daybreak. The bot was alive at 20 HP when day broke, but **it died three times** during the night,
so representative task B is not passed yet:

1. A creeper and a witch caught it while `shelter` stalled; the flee reflex ran it about 50 blocks
   into more monsters and a second creeper killed it.
2. Right after respawning at spawn, among zombies, with reflexes turned off by the agent.
3. An arrow while walking away from zombies.

The bot survived the last third of the night in a 1x1 hole the agent dug and capped by hand.
Its feedback, and what was done:

| Feedback | Status |
|---|---|
| A job sent just before death ran on the respawned bot | Fixed: jobs are refused while the bot is dead (seen) |
| The fight reflex engaged zombies bare-handed | Fixed: without a weapon, the bot flees from 14 HP instead of 6 (unit tested) |
| `shelter` stalled silently | Fixed: it centers the bot first and finishes `done` when closed, or fails naming the gaps (seen: `sheltered at (12,68,12)`) |
| Some hurt events were missing (throttled to one per second) | Changed to two per second, and every damage cause is now named |
| Flee runs away from the nearest attacker into other monsters, with no notion of safe ground | Open |
| No "dig in and hold safe ground" job (what worked) | Open; candidate for the next round |
| `mine` walks far on its own and spends blocks while pathing | Open |
| `collect_items` sometimes stops 1.5 blocks short | Open |
| `find_blocks` limited to 16 blocks; no "any log" search | Open |
| Reading events from cursor 0 replays old night/day events | By design (use the returned cursor) |

## 2026-11-28: crafting, smelting and chests

Build: `f68b6fe`, `Karakuri.dll` SHA-256 `99d04bb0cfb2c5adde3b7c3e6347b201a3469897b5d734c8bf42e1a2e1be5712`,
except the last table, which is on the next commit's build (SHA-256
`77a8de8cd3adf67517371282e81368cafa1f38dfcfb3e722f17dbaccd453b3df`).

**Skills over MCP** (items given with console commands first):

| Case | Seen |
|---|---|
| `craft` oak_planks 8, stick 4, crafting_table | `done`; `inventory_change` -2 oak_log +8 oak_planks, -2 oak_planks +4 stick, -4 oak_planks +1 crafting_table |
| `craft` wooden_pickaxe with 2 planks | `failed: missing ingredients` (needs 3) |
| `craft` furnace (a 3x3 recipe) with no table nearby | Placed the crafting table from the hotbar, then crafted: -8 cobblestone, -1 crafting_table, +1 furnace |
| `smelt` raw_iron 3 | Placed the furnace from the hotbar, loaded 1 coal, took 3 iron ingots after about 32 s |
| `craft` iron_pickaxe | -3 iron_ingot, -2 stick, +1 iron_pickaxe |
| `chest_put` / `chest_take` | Put 2 planks into a chest and took 1 back; taking diamonds failed with `the chest has none` |

**Agent run: from nothing to an iron pickaxe.** A headless Claude Code (karakuri tools only,
peaceful, daylight cycle off, leftover stations near the origin removed first) was asked to spawn a
bot with an empty inventory and get an iron pickaxe. It succeeded in about 12.5 minutes of game
time with 68 jobs and no deaths: logs, planks, a crafting table, a wooden pickaxe, a shaft dug down
with `goto` to y=55, cobblestone, a stone pickaxe, coal ore, iron ore at y=44-45, a furnace, `smelt`,
and the iron pickaxe. Its feedback, and what was done about it:

| Feedback | Status |
|---|---|
| A furnace crafted with a full hotbar landed in slot 9 and could not be placed; working around it took about 15 calls | Fixed: station items are moved into the hotbar before placing (seen: a furnace in slot 9 was placed and used to smelt) |
| Stations were searched only 4 blocks up and down, though the tool says 16 | Fixed: a full 16-block cube |
| `wait_seconds` over the client's request timeout returned "operation timed out" with no job id | Fixed: waits are capped at 45 s, and the description points to `wait_for_event` |
| `place` said "nothing was placed" when the bot stood in the spot | Fixed: `the bot is standing in that spot` (seen) |
| `collect_items` timed out "after 145 items" while picking up one | Fixed wording: it counts pickup attempts |
| Two iron ores broke with no drop | Not resolved: possibly the wrong tool tier, possibly lost in nearby water. `mine` should report the tool and refuse blocks the tool cannot harvest |
| `goto` gave up on long digs through an aquifer with only "search limit reached" | Open: the search does not say water was the obstacle |
| Scaffolding silently uses planks and dirt the agent wanted to keep | Open |
| No "any log" search | Open |

## 2026-11-28: MCP server

Build: the commit that adds this section, `Karakuri.dll` SHA-256
`78b60de79a7446f96557baeb9dfb4bc5c5cf0936ebbca96dd0ba6ca6e58d669a`. Driven with a minimal JSON-RPC client over HTTP (the same requests an MCP client sends).

| Case | Seen |
|---|---|
| Start | `MCP server listening on http://127.0.0.1:47821/mcp`; `config/config.json` written with the defaults |
| `initialize`, `tools/list` | Protocol version `2025-06-18` negotiated; 17 tools listed with input schemas |
| Observation | `find_blocks` found oak logs 11.4 blocks away; `nearby_entities` listed an item and a sheep; `get_block` classified grass as solid; an unknown bot returned `isError` with `no bot named nobody` |
| Jobs with `wait_seconds` | `mine` on a log 11 blocks away walked within reach and returned `state: done` in the same call (about 6 s) |
| Jobs without waiting, then `wait_for_event` | `mine` returned `running` with a job id; `wait_for_event` returned its `job_finished` event; with nothing new it returned an empty list after the timeout |
| `collect_items` | Picked up dropped oak logs, a sapling, a stick and dirt (inventory checked with `bot_status`) |
| Shutdown | `stop` on the console shut the server down cleanly with the MCP server running (`Quit correctly`) |

**Agent run (same build).** A headless Claude Code (`claude -p` with this repository's `.mcp.json`,
only the karakuri tools allowed) was asked to spawn a bot, mine two oak logs, collect the drops and
report the log count. It called `spawn_bot`, `find_blocks`, `mine` twice and `collect_items` (all
with `wait_seconds`), then `bot_status`, and reported 2 oak logs; the server log matches (every job
`done`, no replans). It picked a tree trunk reachable from the ground over a nearer single log.
Its feedback on the tools:

- `collect_items` and `mine` do not say what was picked up; it needed `bot_status` to find out.
- `find_blocks` sorts by distance only and does not group logs into trees.
- Right after `spawn_bot` the bot is still falling into place (`on_ground: false`).

**Follow-up (next commit, `Karakuri.dll` tested: SHA-256 `613403b95988677b9bec03ef112c1f51a9b1e219ee86a315c1bebfa1040a4eaa`;
the commit only adds a sentence to the `mine` tool description).** Job results and `job_finished`
events now carry `inventory_change`. Seen over MCP: `collect_items` returned
`{"minecraft:oak_log": 1}` and its detail `inventory +1 oak_log`; `mine` returned an empty change
because the drop was still on the ground, which its description now says.

While collecting items in an earlier run, the bot dug through blocks to reach drops (the pathfinder
may break blocks on the way).

## 2026-11-28: pathfinder

Build: `8d00003`, `Karakuri.dll` SHA-256 `c339582e87c820ed8d8605cf7041a921e458ee2af549a485d97d985ea91d64c8`.
Test structures were rebuilt before the run (a stone strip at y=99, a 4-block gap, a sealed stone
box, a 3-high stone pillar).

| Case | Seen |
|---|---|
| Flat strip, 20 and 40 blocks (the engine's navigation failed beyond 16) | `done`, 0 replans; plans of 22 and 42 steps took 0.2 and 0.4 ms |
| 4-block gap on the strip, 16 cobblestone in the hotbar | Plan with 4 bridge steps; `done`, 0 replans; four cobblestone used |
| Top of the pillar (6,70,6) from the ground | Plan: walk 5, ascend 1, pillar 2; `done`, 0 replans |
| Inside the sealed box (1,67,-7) | Plan: pillar 1, 2 blocks broken, 1184 nodes in 20 ms; `done`, 0 replans |
| From the origin to (12,68,12) (the engine found no path from there) | `done`, 0 replans |
| Across the area where a bot once fell into a hole, to (0,67,27) | `done`, health stayed 20 |
| `mine` on a block 8 blocks away | Walked within reach (11 steps), then broke it |
| A husk attack during a `goto` | The fight reflex took over and killed it; the job replanned from where the bot stood and finished |

Limits seen in this run:

- On an earlier development build, a target in mid-air over a lake ((0,67,30)) used up the scaffold
  blocks on a partial path and then failed with `no path`; a plan that hit that build's 40000-node
  limit took about 1.6 s of server time, at up to 3000 nodes per tick. `8d00003` caps plans at 20000
  nodes and 800 nodes per tick; a long failing plan was not timed on it.
- The fight reflex fights with whatever is in hand (it killed the husk with a wooden pickaxe in 7
  hits while a sword was in the hotbar).
- `attack` still chases with the engine's navigation (16-block limit, does not avoid drops).
- Water is avoided, not swum through.

## 2026-11-28: bot manager, first skills and reflexes

Builds:

- `e1c56b7`, `Karakuri.dll` SHA-256 `3b1a84850239c4b2442b0973de2ce7e5f8cc0155c787ab5c5a82b8ea8884c848`: everything below except the last two rows.
- `1bb21b8`, `Karakuri.dll` SHA-256 `59fb36085f4a86bb6a966608ff45dfdaa520135b02c1490875384ba0528df81f`: disable and enable, navigation range, and a smoke test (spawn, `mine`, `goto`).

| Area | Seen | Not seen / limits |
|---|---|---|
| Spawn, list, remove | Two named bots spawned; a second `spawn` with an existing bot name was refused; `list` showed both and updated after `remove`. | Refusing the name of an online real player was not tried (no player was online). |
| Respawn | A bot spawned at y=120 died on landing, got its respawn point pinned at the landing spot (0,67,0), and respawned there instead of falling again. Bots spawned on the ground get the respawn point at their feet. | Respawning right into a fight with the killer is prevented in code but was not reproduced. |
| `goto` | Walked to targets up to 16 blocks away and reported `done`. Unreachable targets fail with a reason (`target unreachable on foot; stopped 2.3 blocks away`, `no path to target`). `stop` mid-walk cancelled it (`cancelled`). | See "Navigation range" below. |
| `mine` | Broke stone with a wooden pickaxe (`done: broke minecraft:stone`). Refused a block out of reach and an air block. `stop` mid-break (stone by hand) cancelled it and the stone stayed. | Tool choice is up to the caller (`hold`). |
| `place` | Placed cobblestone and confirmed it in the world. Refused an occupied spot and a spot with nothing to place against. | |
| `eat` | Explicit `eat` at hunger 0 ate one bread (`done: hunger 5`). With full hunger it failed (`did not finish eating`), since food cannot be eaten then. | |
| Eat reflex | Logged `none -> eat` at hunger 6 and ate bread until `eat -> none` at hunger 20. Another time it stopped at hunger 10 because the bread ran out. | |
| `attack` | With reflexes off, `attack` killed a husk in 3 hits with an iron sword. | |
| Fight reflex | When a husk hit the bot (`hurt 1 ticks ago`, threat near), the reflex took over, killed the husk in 3 hits, and ended after the calm period. | `stop` during a reflex was not observed: the fight ended before the command arrived. |
| Pause and resume | A `goto` was interrupted by the fight reflex, resumed after the fight, and finished (`done`). Seen on two builds. | |
| `hold`, `reflexes on/off`, `status` | Work as described in the README. | |
| Disable and enable (`1bb21b8`) | `ll disable Karakuri` removed the live bot (0 players online). While disabled, `/kr` answers `Command version mismatch`. After `ll enable Karakuri`, `/kr` works again and new bots spawn. | |
| Navigation range (`1bb21b8`) | On a flat stone strip, from two start points, `goto` succeeded at 8, 12 and 16 blocks and failed with `no path to target` at 17, 18, 19, 20, 24, 32 and 40 blocks. | Earlier, on natural terrain, some shorter trips also failed from particular start points; the cause is unknown. |

Also seen during development: chasing a mob, a bot walked into a hole and fell to 3 HP. The
engine's navigation does not avoid drops, and there is no low-health reflex yet.

**Not checked on these builds** (needs a real client): whether bots are visible and look right,
whether the held item shows correctly after `hold`, whether a bot is invisible after its first death
(an open CFSP issue), and whether bot names complete in the chat box. All four were looked at on
2026-11-29 ("first look from a client").
