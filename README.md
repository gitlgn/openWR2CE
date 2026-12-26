# openWR2CE

*World Racing 2 - Champion Edition* (Synetic) with a new engine: its six sceneries, cars, career and menu, a modern picture beside the original one, and as options the tracks,
cars, weapons and careers of its forerunners *N.I.C.E. 2* and *N.I.C.E. 1*. For Windows and Linux (there tried with a software renderer only).

**No game is included.** The program reads the files of your own installation of World Racing 2 (that of Steam works, with the free Synetic Pack too). N.I.C.E. 2 and N.I.C.E. 1 are optional.

Status: for one player, everything of the original is there. Several can race in the LAN (new, not yet tried on two computers). No release yet.

## Original and modern

The same place in both looks; one key (G) changes between them.

| Original look | Modern look |
|---|---|
| <img src="docs/img/village-original.jpg" alt="Village in Italy, original look"> | <img src="docs/img/village-modern.jpg" alt="Village in Italy, modern look"> |
| <img src="docs/img/road-original.jpg" alt="Road in Italy, original look"> | <img src="docs/img/road-modern.jpg" alt="Road in Italy, modern look"> |
| <img src="docs/img/miami-original.jpg" alt="Crossing in Miami, original look"> | <img src="docs/img/miami-modern.jpg" alt="Crossing in Miami, modern look"> |

Both are pictures of openWR2CE. The left one is the original's way of drawing its scenery, rebuilt here, not a picture of the game itself.

### Night and rain

| Miami by night | Rain in Italy |
|---|---|
| <img src="docs/img/night.jpg" alt="Miami by night under street lamps"> | <img src="docs/img/rain.jpg" alt="Rain in Italy, puddles that mirror"> |

| Sparks on a wet road | N.I.C.E. 1's red night sky |
|---|---|
| <img src="docs/img/sparks.jpg" alt="Sparks light up a wet road"> | <img src="docs/img/redsky.jpg" alt="Red night sky over the family wagon"> |

### Hidden content

| The camper of N.I.C.E. 2 | School bus on Hawaii |
|---|---|
| <img src="docs/img/camper.jpg" alt="The camper"> | <img src="docs/img/schoolbus.jpg" alt="School bus on Hawaii"> |

The fourth track of Austria:

<img src="docs/img/austria4.jpg" alt="The fourth track of Austria" width="60%">

## Best of

### Found in the files, never to be had in the games
* **Four lost cars of N.I.C.E. 2:** delivery van, ambulance, highway police and an off-road van. Their figures were still in its tables.
* **A camper and a family wagon** that only stood beside the road in two of its levels, cut out and given what they need to drive.
* **All 31 vehicles of World Racing 2's street traffic**, school bus, coach and lorry with trailer included. Drive one, and your opponents are ambulances, taxis and buses too.
* **A fourth track in N.I.C.E. 2's Austria**, 4.35 km, left unfinished in the archive: finished here with racing line, trees, rails, tunnels and a pit lane.
* **Traffic on Hockenheim and the test centre.** The streets for it were there, the original never used them (a switch, off at first).
* **N.I.C.E. 1's red night skies**, and two grey ones that no part of the game shows.

### The picture
* The original look stays as it was; one key changes to the modern one. Every effect has its own switch.
* Light in HDR, shadows, haze with beams of light, relief on rock and walls, finer pictures of the scenery, blades of grass, natural green. Eyes that get used to a tunnel.
* Ray tracing on cards that can: soft shadows, light from other things, true mirror images in paint, glass and water.
* **Night**, which World Racing 2 never had: moon, stars, street lamps, lit windows, headlights with shadows and a high beam that dips by itself.
* **Weather** that changes during a race: rain, puddles that mirror and splash, a road that dries, drops on the glass. One wind for trees, grass and waves.
* Photo mode; replays with television cameras and slow motion.

### Driving
* World Racing 2's physics rebuilt from the original and compared with it piece by piece. Cars of N.I.C.E. keep theirs.
* Up to seven opponents without rubber band and extra grip, unless you want the original's.
* Crashes: dents, scratches, doors and bonnets that swing and fall off, breaking windows and trees, smoke, fire, cars that float and sink. As in the original, stronger, or off.
* Set-up for each car, ghost car, gears by hand, steering wheel, aids as switches.
* Street traffic with right of way, indicators, sirens, and engines you can hear.

### Things to do
* All 73 missions of the career, with the right cars: races that need a second version of a car get it.
* 31 tracks of N.I.C.E. 2 and 25 of N.I.C.E. 1, loops and jumps included, for the cars of all three games.
* The careers of N.I.C.E. 2 and N.I.C.E. 1 and the arcade game.
* Knock-out, fox hunt, death match, rush hour, a championship of your own over the tracks of all games.
* N.I.C.E. 2's weapons for every car, against racers or street traffic.
* Menu in the style of any of the three games, with their films and music.

## Where the switches are

| What | Where |
|---|---|
| street and lost cars; traffic on race circuits; N.I.C.E. 1's night sky; style, language, films, tips | Options, Extras |
| original or modern picture, single effects | Options, Graphics (key G) |
| tracks of N.I.C.E. | the track menu, behind World Racing 2's |
| hidden cars | the car menu, groups "Lost cars" and "Street vehicles" |
| older careers, arcade game | main menu, "N.I.C.E. games" |

## More to read

* `docs/steps.md`: what has been built, step by step, with the files it lies in.
* `docs/formats.md`: the games' files and rules, and where we differ from them.
* `docs/improvements.md`: what players of the original dislike and what we want to do better.

Open: more test drives by people, above all in the LAN. Ideas, not planned: telemetry, rewinding.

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

The program starts with the original look, later with the one used last: G or the options change it. Which effect is which number: `src/draw.h`.

GPL-3.0-or-later. World Racing 2 and N.I.C.E. are trademarks of their owners; this project has nothing to do with them.
