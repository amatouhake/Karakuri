# Spike 1: what the way to the Ender Dragon needs from the body

The first check toward the far goal of DESIGN.md 8.3 (an agent kills the Ender Dragon). Before
building skills for the Nether and the End, it looks at whether a `SimulatedPlayer` can do the things
that way is made of. Only what was seen in the server log is written here.

- **Date**: 2026-12-06
- **Environment**: LeviLamina 26.60.7 / BDS 1.26.60.6, the `karakuri-spike` world (normal difficulty,
  mob spawning off for the checks). No real player connected.
- **Builds**: the Karakuri mod with the `/kr debug use|useon|interact <bot> <pos> <ticks>` probes
  (`src/mod/Debug.cpp`). The probes ran on DLL `fd9eb954…` (SHA-256 prefix). The fixes below were
  checked on `a48ee319…` (credits), `2646ec18…` (respawn) and `552afefe…` (exit portal).
- **Method**: console commands through `tools/bds_driver.py`. Items were set up with `/give`,
  `/replaceitem`, `/fill`, `/setblock` and `/tp`; those are the test setup, not the bot.

## Results

| Check | Result | What was seen |
|---|---|---|
| Bow | Works | Bow in hand, `simulateUseItem()`, 25 ticks, `simulateStopUsingItem()`: an arrow flew about 11 blocks toward the point looked at and one arrow was gone from the inventory. While held, the item use duration read 72000 (the bow's). |
| Water bucket | Works both ways | Used on a block's top face: the bucket became empty and water stood there. Used again with the empty bucket on the same face, the water was picked up. |
| Flint and steel on obsidian | Works | A 4x5 obsidian frame set with `/fill`, flint and steel used on the top of a bottom block: the inside became `minecraft:portal`. |
| Nether portal | Works both ways | The bot stepped into the portal (with a jump onto the frame) and, a few seconds later, was in the Nether (dim 1) at a portal vanilla made there. Back through that portal it came out in the Overworld. Vanilla made a new Overworld portal 160 blocks from the first, because the Nether portal had been placed away from the first one's coordinates divided by 8. Plain vanilla linking, nothing simulated-player-specific. |
| Pathfinder in the Nether | Works | `goto` planned in the Nether and walked, breaking netherrack by hand. |
| End portal | Works | Walking onto `end_portal` blocks set with `/fill` took the bot to the End's obsidian platform (dim 2). |
| Ender eye | Works | Thrown with `simulateUseItem()`: an `eye_of_ender_signal` rose and hovered about 12 blocks away. Its direction (dx 7.2, dz -9.5) was within a few degrees of `locate structure stronghold` (dx 1711, dz -2555; 3079 blocks away). One eye was used up. |
| Eye into a portal frame | Works | `end_portal_frame` set with `/setblock`, the eye used on its top face: `end_portal_eye_bit` was true and one eye was used up. |
| Armor | Works | `/damage 8 entity_attack`: 8 health with no armor, 4 with a full iron set. |
| The dragon | Present, and it attacks the bot | Seen in two Ends that had never been entered before. With the bot on the main island it hit the bot with its breath (`Magic by ender_dragon`, 3 a second), and the flee reflex started. |
| End crystals | None found here; found later | In both fresh Ends of this spike the ten obsidian pillars stood (checked at y 70), but no `ender_crystal` entity was within 200 blocks of the centre, with a ticking area over the centre. Every fresh End loaded on 2026-12-07 with a ticking area of 4 chunks' radius over the middle before a bot arrived had all ten, two of them caged (VALIDATION.md); what differed here was not recorded. |
| Bed in the End | Explodes | Placed with `simulateUseItemInSlotOnBlock`, then used with `simulateInteract(pos, Up)`: it exploded and took the bot from 20 to 4 health 5 blocks away, with a diamond chestplate on. The sleep job refuses ("beds only work at night"), and using the block with an empty hand through `simulateUseItemInSlotOnBlock` did nothing. |
| Exit portal | Broken, now handled by the mod | After `/kill` of the dragon the exit portal and the egg appeared. Walking in, the bot first dropped out of the level for good: the server waits for the client to end the credits, `/kr status` said "not in world", and `/list` still counted it. With `Player::mHasSeenCredits` set on spawn it was not dropped, but it stayed in the End at its respawn point's coordinates (in the bedrock under the portal, suffocating, or over the void). The mod now moves a bot that stands in an `end_portal` block in the End to its respawn point in the Overworld: seen once, it arrived there. |
| Respawn after death outside the Overworld | Broken, now handled by the mod | The mod pinned the respawn point wherever the bot first stood, the End's platform included, and the bot respawned there. Pinned only in the Overworld, `simulateRespawn` brought it back at the Overworld point's coordinates but still in the End, inside end stone, and it died again. The mod now moves a bot that comes back in another dimension than its point's to that point: seen once, it was back in the Overworld. |

## What this means for the way to the dragon

- Nothing on the way is ruled out by the body: portals both ways, the bow, buckets, flint and steel,
  eyes of ender, beds and armor all work for a simulated player.
- Two vanilla flows wait on a client (the credits, a respawn into another dimension). The mod has to
  finish them, and any other flow that ends in a client message will need the same.
- Not seen yet: bed damage to the dragon, crystals in a world a real player made (a bot killing the
  dragon and the dragon perching were seen on 2026-12-07, VALIDATION.md), chunk loading on a trip of thousands of blocks (the stronghold here is
  3079 blocks out, 385 in the Nether), blazes and ghasts against the bot, lava, and respawning when
  the Overworld point is far from where the bot died.
