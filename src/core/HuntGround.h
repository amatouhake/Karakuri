// When a hunt of monsters gives ground and when it takes it back (no game types).
#pragma once

namespace karakuri {

// At a fortress the bots that died had nearly all fought in the open down to the flee reflex's 8 and
// run from there with a hit to spare (a fireball and its burn take about 7 through iron), often
// alight or withering: 18 of 23 deaths came after such a flee. The bots that got all their rods had
// gone to ground at 13 to 20. So a hunt digs in while it still has more than a hit left, and comes
// out only with most of its health back.
inline constexpr float kHuntGroundAt   = 12; // dug in at or below this, with one of the hunted near
inline constexpr float kHuntResumeAt   = 18; // ...and out again from here
inline constexpr int   kHuntWaitTicks  = 20 * 90; // at most this long in the hole
// ...and not back into one for this long after the wait ran out short of health: with a blaze near it
// dug in again the next tick, and the hole it stood in counted as dug, so it never left.
inline constexpr int   kHuntOutTicks   = 20 * 30;

// Whether a hunt goes to ground now: at `health`, with `near` of the monsters it hunts close by.
inline bool huntGoesToGround(float health, int near) { return near > 0 && health <= kHuntGroundAt; }

// Whether a hunt sent while the bot is in a hole (the flee dug it, and the hunt was stopped for it)
// stays there first: under 18 it would walk out to what drove it in short of a hit or two.
inline bool huntWaitsInHole(float health, bool enclosed) { return enclosed && health < kHuntResumeAt; }

// Whether a hunt in its hole comes out: health back, or it has waited long enough (no food, say).
inline bool huntComesOut(float health, int waited) { return health >= kHuntResumeAt || waited >= kHuntWaitTicks; }

} // namespace karakuri
