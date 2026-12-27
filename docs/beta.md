# On the way to the first beta: what the three games have and we do not

One line for each gap that was found by going through the games' files and rules (2026-12-27). A beta needs every line to be **done**, **no** (decided: we leave it out, with the reason) or **dead** (the original does not use it either). **open** = to be built, **decide** = the owner chooses, **look** = not certain yet.

## World Racing 2

| what | state | note |
|---|---|---|
| Gates: a model each for the start, the middle and the end | done | as many posts and where as there |
| Shadow under the cars in the original look | done | original look only; the modern look has real shadows |
| Small plants in the original look | done | original look only; the modern look has its own grass |
| Reflections in paint, glass and chrome in the original look | done | original look only |
| Sky by the fog table, haze, shade map for cars in the original look | done | original look only, sceneries of World Racing 2 |
| Smoke and dust in the light of the sky file | done | original look only |
| Three special paints (the colours 16 to 18 of a car) | done | both looks; in the modern one lit our way |
| Thick fog | dead | belongs to the weather "foggy", which a single race cannot have (see below) |
| Reflections of the living surroundings in the paint (its option) | no | the modern look has true ones |
| Rotor of the helicopter turns, sun picture | done | the rotor in both looks; the sun: original look only |
| Penalties: driving errors, short cuts, unfair driving | done | numbers of the original |
| Praise for drifts and tricks | done | line at the foot, "Messages while racing" in the extras |
| Rows Misfortune, Fairness, Cheating of the driver's page | done | |
| Filters for cars and tracks: all, bought, available | done | key F |
| Portraits, logos of rims and vinyls, icons of the race modes, cups | done | the cup stands on the result of a mission: there is no page with counts |
| Surface and heights on the track's page | dead | texts without a place on any page |
| Weather of single races: cloudy, foggy, changeable | dead | the choice does nothing there in a single race (only between computers); ours has rain and changing weather |
| News page, joker race | dead | leftover tables, no page |
| Second arrow over the gate to come | done | |
| Instant replay after a great drift, jump or crash | done | "Replay of great moments" in the extras; not between computers |
| Volume of the surroundings on its own | done | options, "Surroundings" |
| List of the pieces of music | done | the player has it: each piece on or off |
| Steering wheel alone (view without a driver) | no | the driver's hands hold ours |
| 27 sounds, 9 sounds of traffic, two cloud pictures, `CHECKPOINT.MOX`, `diamant` | dead | in no list and not named in the program |
| Split screen | no | owner's word |

## N.I.C.E. 2

| what | state | note |
|---|---|---|
| Radio messages (8 sounds) | done | 7 of 8 by the original's rule, in its cars, with "Messages while racing"; when the eighth is spoken is not certain |
| Its own sounds for skidding, blows, tyres | done | with "N.I.C.E. engines: Own", while driving one of its cars; N.I.C.E. 1's cars likewise |
| "Opponents wait": over 600 m ahead they slow down | done | "Rubberband (original)" in the extras, off at the start; on the tracks of World Racing 2 it gives that game's own rule |
| Warm-up laps, race by distance, gravity and grip as options | no | not for the beta |
| Pictures in the career: drivers, sponsors, weapons, cars | done | `src/art.c` |
| Profiles of the drivers, descriptions of the weapons | done | on the same pages |
| Its own models of the weapons | done | `src/armlook.c`, switch in Extras; not the lightning on a car hit by the EMP |
| Its real sky | no | not for the beta, World Racing 2's sky looks better |
| Snow | yes | a choice of "Rain", with cover, ice and snow tyres |
| Race cheats, three of seven career cheats | no | owner's word |
| Its own replays and ghosts | no | another format and another physics |
| Number plates with own text on its cars | no | their models have no plate; World Racing 2's cars have it |
| 71 films that no moment of the career plays | no | most were never played there; the player shows them |

## N.I.C.E. 1

| what | state | note |
|---|---|---|
| Nitro: each car its own, no filling up by laps | done | |
| 35 of 39 sounds | done | for its cars; not the starter (our engines do not restart) and the three of its magnetic mine, as ours is that of N.I.C.E. 2 |
| False start | no | there only with gears by hand, when one is put in at red; ours holds the cars until the start, and gas only revs the engine |
| Pit lane | done | also for World Racing 2's cars there |
| Turbine of the Hellcat | done | nitro key |
| Repair set mends more than tyres, repairs by hand | done | the repair by hand is a page of its garage, not something in a race |
| Pictures: drivers, puzzle, tracks, advertisements | done | `src/art.c`, without the pictures of real people |
| Cockpits | no | not for the beta |
| Its own models of the weapons | done | with those of N.I.C.E. 2; `RAKW` is drawn nowhere in the program |
| Cheats, lap records of each league | done | lap records, their times fitted to our speeds; no cheats |
