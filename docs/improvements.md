# What players dislike in World Racing 2, and what we could do better

Collected on 2026-12-23: 249 Steam reviews (212 positive), 26 of 28 GOG reviews (3.9 of 5), threads of the Steam forum, press tests of 2005/06.
Not readable: GameSpot, GamesRadar, ModDB, PCGamingWiki.

## Which version

* 2005: 1.1.1 on the disc, 1.3.3 (Dec 2005), 1.4.3 (Nov 2009, no copy protection). No list of their changes found.
* Champion Edition (Dec 2022): patches 2022-12-11, 2022-12-23, 2023-10-25, 2023-11-09, 2025-03-11, 2025-03-16.
* The copy we compare with was built on 2025-02-05: newer than the patch of 2023-11, so probably the one of 2025-03-11, which improved the collision with
  thin objects and cured the stutter from damage. The last patch only concerns mods with long texture names.
* No patch note mentions the opponents. Their makers say their behaviour is that of 2005.

## The opponents: what the original really does

Its makers write that there is no factor for a rubber band. There is one, only not in the engine power. Each opponent has a strength from 0.4 to 1:

| | |
|---|---|
| what it does | below 1 it uses less throttle and dares less in corners |
| behind the player | gains gap^2 / 15000 (gap in metres, less 25 m for each car between): 55 m = +0.2 |
| ahead of the player | loses the same, at most 0.2 below the basic strength |
| how fast | 0.05 a second; up to 1, in the last 500 m only up to the basic strength |
| basic strength | starts at 0.4 to 1 and is adapted from what the opponents needed |
| when | in the career, except in races with a strength of their own (how many is not counted yet); elsewhere a setting decides |

And, always, whatever is set: **computer cars have 1.2 times the grip of the player's car.** In return the slipstream helps them only half as much.
So "they take corners as if on rails" is true as well.

## Open improvements, most wanted first

Rows 1 to 4 are built since the opponents came (2026-12-23), outside a career; the rest does not exist yet. S = seen in the original's code, R = only from reviews.

| | what | complaint | ours |
|---|---|---|---|
| 1 | rubber band (S) | most frequent by far: 24 reviews name it, 11 of the 37 negative ones | off as standard, "as in the original" as a choice, in the career too |
| 2 | grip of opponents (S) | corners as if on rails, no mistakes | the same physics as the player; 1.2 only with "as in the original" |
| 3 | difficulty (R) | too hard even on the easiest setting; no slider in the career | strength 40 - 100 % everywhere |
| 4 | contact between cars (R) | a nudge spins the player, the opponent drives on | looked up: the bounce itself is the same for both, the opponent only has more grip. With equal grip it is fair |
| 5 | penalties (R) | points lost though the other car was at fault; short cuts punished and rewarded at once | only for one's own fault; can be switched off |
| 6 | career (R) | stuck at 29, 33, 71 %, jumps to 100 %; first place and points both needed; strict order | clear conditions on screen, several races to choose from |
| 7 | endless wait (R) | "No Escape": opponents start up to 20 minutes later, the race does not end | end the race when it is decided |
| 8 | oncoming traffic (R) | appears right behind bends | density to choose, none in blind bends |
| 9 | keyboard (R) | full lock at once, scrubs off speed | three kinds of steering for keys, in between at the start (done) |
| 10 | automatic gearbox (R) | shifts to and fro | gears by hand as a choice (done); our own automatic later |
| 11 | controls (R) | pad not found, keys hard to change, wheels | keys, pads and wheels set in the game (done) |
| 12 | playing together (R) | online and LAN are missing in the Champion Edition | done: LAN, `src/lan.c` |
| 13 | view (R) | no cockpit | driver, bonnet, bumper (done) |
| 14 | sound (R) | music and crash sounds | own music folder |

Already better here: runs on Linux without extra software, any picture size, modern look, cars no longer hang on or slip through guard rails.
To be kept, because it is praised: how the cars drive, the open landscapes, the many tracks and cars.
