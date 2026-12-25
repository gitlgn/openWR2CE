# openWR2CE (proof of concept)

A new racing game on the sceneries of *World Racing 2 - Champion Edition* (Synetic), with its own engine. Not a copy of the
original's program: only its files are read. **The game itself is not included**; you need your own installation.

Status: a viewer for the sceneries, with the original and a modern look, cars of *N.I.C.E. 2* (also Synetic, also your own installation) and the game's own cars to drive in them.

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
| 4 | decide whether it becomes a game (races, LAN) | open |

What players of the original dislike and what we want to do better: `docs/improvements.md`.

Ideas, not planned: telemetry (tyres, springs and forces while driving, a lap compared with the best one); too far from the original game for now.

## Build and start

Needs a graphics card with Vulkan 1.3.

* Windows: Visual Studio 2022, the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home) and SDL3's package for Visual Studio
  (`SDL3-devel-...-VC.zip` from [its releases](https://github.com/libsdl-org/SDL/releases)) unpacked as `deps\SDL3`; then `build.cmd`
  makes `build\openwr2ce.exe`.
* Linux: gcc, SDL3 and the Vulkan headers (Debian: `libsdl3-dev libvulkan-dev`); then `./build.sh` makes `build-linux/openwr2ce`. For music other than .wav an installed `ffmpeg` is needed.

It asks once for the folder of the game, and with the first car once for that of N.I.C.E. 2.

It starts with the menu: arrows, Enter and Backspace, mouse or gamepad; L (gamepad: upper button) or a click on the car = its next colour. While driving, Esc (gamepad: Start) = pause, with restart, options and the way back. The options also switch the arrows before bends (classic, light arrows in the scenery = arcade, or off; classic at first), the map (on at first) and the ideal line (off at first), and the music's loudness and which soundtracks play (World Racing 2's at first). The last choice is kept in `openwr2ce.ini`, the career in `openwr2ce-career.txt`.

Without the menu, by keys: Enter = get into the car and out again. Drive with the arrows or W A S D, Space handbrake, left Ctrl nitro (if the race gives any: options or career), R back on the road (and, when no race is on, a car as new), mouse button held = look around.
Tab = next view (far, near, driver, bonnet, bumper), F looks back while held, E and Q = gears up and down (Options, Gearbox: automatic, by hand, or by hand with reverse as a gear of its own).
Gamepad: left stick, triggers, A handbrake, X nitro, Y back on the road, RB and LB gears, B looks back, Back = next view, right stick looks around; it shakes with blows, sliding tyres and rough ground.
Steering wheel (tested without one so far): set up as Logitech's G920, it pulls with the front tyres. All of this can be changed under Options, Controls and Steering; if the wheel pulls the wrong way, take a negative force.

Replays: from the pause and after a race, kept ones in the main menu. Space pauses, left and right wind by 10 s, up and down change the speed, Tab the view (television, round the car, or as when driving), C the car, Esc ends. They lie in `replays`, the best laps for the ghost car in `ghosts`, both beside the program.
The gap to the best lap and the time of each third of a lap stand beside the clock (Options, Display).

Photo mode: F8 or the pause, also in a replay. W A S D, Q E move, Shift is faster, mouse button held looks, left and right choose zoom, blur, focus, light or tilt, up and down change it, F focuses on the car, Enter keeps the picture in `pictures`, H hides the text, Esc ends.

Fly with W A S D, Q E; look with a mouse button held; wheel = speed, Shift = fast. 1 - 6 scenery, V light, N rain (off, light, heavy, changing, coming, clearing; modern graphics only), B drops on the glass, H sky, G original / modern graphics, T next
track, C next car of N.I.C.E. 2, X next car of World Racing 2, M its cars as in a simulation / in the middle / arcade (kept in `openwr2ce.ini`), O 3, 7 or no opponents (they start when you do), K how good they are: 60, 80, 100 % or as in the original (with rubber band and more grip), L next paint, P picture. `--music 0..100` sets the music's loudness, `--tunes` which soundtracks play (1 World Racing 2, 2 N.I.C.E. 2, 4 N.I.C.E. 1, 8 MyMusic, added up). `--damage 0..2`: off, as in the original, strong (the start value); `--frail 0`: the cars of N.I.C.E. do not break. Options stand at the top of `src/main.c`; `--shot file.bmp` makes a picture without a window, `--bench 600`
with it measures the graphics card.

The program starts with the original look, later with the one used last. `--look modern`, the options or G: light in HDR, real shadows, ambient occlusion, haze with beams of
light, mirroring water and windows, blades of grass where the game has its tufts, relief, bloom, damp instead of black sand on Hawaii's beaches. Cars mirror their surroundings. Wind moves trees, grass and waves; it can rain, with puddles that mirror and splash and drops on the glass. Car lamps light the road and throw shadows. The frames add up to a steady picture, and what moves fast is blurred (options). The eye gets used to a tunnel and is dazzled at its exit. Each can be had alone, see `src/draw.h`.

GPL-3.0-or-later. World Racing 2 is a trademark of its owners; this project has nothing to do with them.
