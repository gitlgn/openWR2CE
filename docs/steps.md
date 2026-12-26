# What has been built, step by step

| Step | | |
|---|---|---|
| 1 | read and show all six sceneries, free camera | done |
| 2a | Vulkan and SDL3 instead of Direct3D, so that it also runs on Linux | done; on Linux checked with pictures of Mesa's software renderer, not yet on a real card |
| 2b | modern picture, before / after | done for all sceneries; fine tuning later, together with weather effects |
| 3a | a N.I.C.E. 2 car on the road, with light, shadow and mirroring paint | done, all 47 cars |
| 3b | drive it, with the physics of [opennice](https://github.com/gitlgn/opennice) | done, usable for now |
| 3c 1 | WR2's own cars on the road, with their paints and all their driving values | done, all 90 cars |
| 3c 2 | WR2's own physics for its cars, compared with the original piece by piece | done; N.I.C.E. 2 cars keep opennice's |
| 3c 3 | automatic drives of all WR2 cars against their listed top speed and acceleration (`tools/wr2speed.c`) | done: the list holds for the game's slider at simulation; 67 of 89 cars within 4 % and 8 %, the others miss it in the original too |
| 3c 4 | things to knock over or push away: signs, beacons, crates, parked cars (`src/loose.c`, `tools/loosetest.c`) | done |
| 3c 5 | the car's body meets walls and things as in the original (`wr2_phys_collide`, `tools/railtest.c`) | done |
| 3c 6 | cars push each other as in the original | done |
| 3c 7 | up to 7 opponents that drive the tracks after the original's rules, without rubber band and extra grip (`src/wr2drive/rival.c`) | done: laps, place and strength |
| 3d | the menu, after WR2's own: its pictures, letters and texts are read from the installed game | done: race or free drive, track, car, opponents, options, pause, the car in 3D with its colours, sounds. |
| 3e | a race: countdown, laps, times, places, finish, result; rev counter | done |
| 3f | the career: all 73 missions with the original's rules, ways of gates, championships, head starts | done, drift points included |
| 3g | damage: wear, crashes, what they do to the driving, dents, scratches, symbols; can be switched off (`src/wr2drive/damage.c`, `src/dents.c`) | done, pits included |
| 3g 2 | crashes: doors, bonnets and bumpers swing and fall off, windows break; as in the original or stronger, a choice in the options (`src/crash.c`) | done |
| 3h | sound while driving: engines, gears, tyres, wind, blows, things, the scenery's birds, bells and springs (`src/noise.c`, `src/sound.c`) | done; N.I.C.E. 2 cars borrow an engine |
| 3i | smoke, dust, stones, sparks, marks of the tyres, flames from the exhaust (`src/effects.c`) | done |
| 3j | street traffic with right of way, overtaking and horns; its amount is set in the menu (`src/wr2drive/traffic.c`, `tools/traffic.c`) | done, with indicators and sirens |
| 3j 2 | replays of whole drives with television cameras, slow motion and every view, to be kept; ghost car of the best lap (`src/film.c`) | done |
| 3k | showing the way: arrows before bends or light arrows beside them, map, ideal line, each with its switch (`src/guide.c`, `tools/guide.c`) | done |
| 3l | the start light over the line; the grid before it (`src/main.c`, `src/drive.c`) | done |
| 3m | music: WR2's, the soundtracks of N.I.C.E. 2 and N.I.C.E. 1 (game folder or Steam) and one's own (`MyMusic`), chosen in the options (`src/music.c`, `tools/music.c`) | done |
| 3n | car lamps in the modern look: glowing glass, beams, shadows, mirrored on wet ground (`src/lamps.c`) | done |
| 3o | the modern look adds up its frames: quiet edges, less glitter in fences and grass; motion blur, off, light or strong | done |
| 3p | ray tracing: shadows that grow soft with distance, light from other things, true mirror images in paint, glass and water; off, light and shadows, or full; only on cards that can | done |
| 3q | the whole screen: Alt+Enter, F11 or the menu | done |
| 3r | night: moon and stars, street lamps, floodlights, lit windows, high beam that dips by itself (`src/night.c`, `tools/night.c`) | done |
| 3s | crashes, part two: smoke, fire and sparks that give light, dirt, cars that float and sink (`src/water.c`), trees that break (`src/fell.c`), traffic that gets dented | done |
| 3t | the scenery's pictures made finer while loading, relief on rock and walls, natural green (`src/fine.hlsl`) | done |
| 3u | smaller frames put together to a full picture, switches for the graphics in the menu | done |
| 3v | tricks with points: overtaking, two wheels, jumps, several at once (`src/tricks.c`, `tools/tricks.c`); driving mirror; mph | done |
| 3w | banners and beacons of each track, aircraft, balloons, ships and tractors that move (`src/movers.c`, `src/wr2extra.c`, `tools/extra.c`); knock-out races; ways of gates outside the career; signs over pits and nitro; warning before jumps | done |
| 3x | brake assist, traction control, all wheels driven as switches; horn, flashing headlights, indicators, warning lights | done |
| 3y | number plates with own text, player's name, opponents with their names and plates (`src/plate.c`, `tools/plate.c`); statistics, money, cars and tracks to be bought as a switch, off at the start (`src/profile.c`, `tools/profile.c`) | done |
| 3z | drivers in all cars whose hands turn the wheel, seen from the seat too; 25 kinds of rims, vinyls | done |
| 3za | fox hunt; N.I.C.E. 2's weapons for all cars, against racers and street traffic, with a switch (`src/arms.c`, `tools/arms.c`); death match and rush hour; opponents of the same class | done |
| 3zb | cars of N.I.C.E. 2 and 1 with their own engines and horns, with a switch (`src/noise.c`) | done |
| 3zc | a championship of one's own: tracks of all games, points, starting order (`src/series.c`) | done |
| 5a | the 30 tracks of N.I.C.E. 2 as sceneries: also reversed and mirrored, with opponents, night and rain; in the track menu behind WR2's (`src/n2track.c`, `src/world.c`) | done |
| 5b | cars of N.I.C.E. 2 as opponents, alone or mixed with World Racing 2's, on the tracks of both; opponents for N.I.C.E. 2's cars too (`src/nice2drive/drive_nice2.c`) | done |
| 5c | the 25 tracks of N.I.C.E. 1 with loops and jumps and its three cars, as an option (`src/nice1/`, `src/drive.c`); nitro for the cars of both; start light as a switch; "Drive now" and "Surprise me" in the main menu | done |
| 5d | weather that changes during a race: rain comes, clears or changes by lot, cloud before it, a road that gets wet and dries; slippery when wet as a switch (`src/weather.c`, `src/drive.c`) | done |
| 5e | set-up of the car, kept for each car: gears, springs, dampers, roll bars, differential, brakes, tyres; from the race page, the championship and the pause (`src/setup.c`) | done |
| 6a | the careers of N.I.C.E. 2 and N.I.C.E. 1 and N.I.C.E. 2's arcade game, with pages of our own (`src/campaign.c`, `src/n2career.c`, `src/n1career.c`, `src/arcade.c`) | done |
| 6b | films and music of all three games in the menu (`src/media.c`, `src/video.c`) | done; `.wmv` needs ffmpeg on Linux |
| 6c | ranking, hired cars, test drives, demo race, tips, five languages, pit lanes and sounds of N.I.C.E. 2's tracks, N.I.C.E. 1's houses by night | done |
| 6d | the menu in the style of N.I.C.E. 2 or N.I.C.E. 1, as an option (`src/skin.c`) | done |
| 4 | decide whether it becomes a game (races, LAN) | done, see 8 |
| 7 | hidden content: four cars of World Racing 2 the menu did not have, all 31 vehicles of the street, a camper and a wagon out of N.I.C.E. 2's levels, the fourth track of Austria, street traffic on the circuits and N.I.C.E. 1's own night skies as switches; lights for all cars of N.I.C.E. (`src/guests.c`, `src/alps4.c`, `tools/guests.c`) | done |
| 8 | races in the LAN for up to 8, with computer drivers (`src/lan.c`, `src/lobby.c`, `tools/lan.c`) | done; tested with several programs on one computer, not yet on two |
