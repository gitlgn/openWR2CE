# openWR2CE

*World Racing 2 - Champion Edition* (Synetic) with a new engine: its six sceneries, cars, career and menu, a modern picture beside the original one, and as options the tracks,
cars, weapons and careers of its forerunners *N.I.C.E. 2* and *N.I.C.E. 1*. For Windows and Linux (there tried with a software renderer only).

**No game is included.** The program reads the files of your own installation of World Racing 2 (that of Steam works, with the free Synetic Pack too). N.I.C.E. 2 and N.I.C.E. 1 are optional.

Status: **first beta, 0.9.0**. Everything the original has for one player is there, and races in the LAN (new, still experimental).

## Download and start (Windows)

You need Windows 10 or 11 (64 bit), a graphics card with Vulkan 1.3 and a current driver, and World Racing 2 - Champion Edition ([Steam](https://store.steampowered.com/app/1301010/)).

1. Get the ZIP from the [releases](https://github.com/gitlgn/openWR2CE/releases) and unpack it to a folder you can write to, not "C:\Program Files".
2. Start `openwr2ce.exe`. Windows may warn, as the program is not signed: "More info", "Run anyway".
3. World Racing 2 is found by itself if it comes from Steam or GOG. Otherwise the program asks for its folder (the one with `Scenarios` in it).

N.I.C.E. 2 and N.I.C.E. 1 are found the same way; for any other copy choose the folder in the main menu, "N.I.C.E. games". The games are only read, never changed. Your saves in the original are not touched: openWR2CE keeps its own career beside the program.

Something wrong? [Report it](https://github.com/gitlgn/openWR2CE/issues/new/choose) with `openwr2ce.log` from the program's folder.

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

### The tracks of N.I.C.E. 2

| As it was, with modern light | With what we added |
|---|---|
| <img src="docs/img/river-before.jpg" alt="Austria, painted river"> | <img src="docs/img/river-after.jpg" alt="Austria, flowing river with drift ice"> |
| <img src="docs/img/valley-before.jpg" alt="Austria's dam, the land ends in the air"> | <img src="docs/img/valley-after.jpg" alt="Austria's dam, a valley below it"> |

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
* **Weather** that changes during a race: rain, puddles that mirror and splash, a road that dries, snow, drops on the glass. One wind for trees, grass and waves.
* **The older games' tracks finished:** rivers that flow, ice and frozen falls, a sea round Corsica and Hawaii, lamps that light the tunnels, grass, cinema colours for each place of N.I.C.E. 1.
* Dirt and snow that build up on the cars and wear off again.
* Photo mode; replays with television cameras and slow motion.

### Driving
* World Racing 2's physics rebuilt from the original and compared with it piece by piece. Cars of N.I.C.E. keep theirs.
* Up to seven opponents without rubber band and extra grip, unless you want the original's. As an option they adapt to you from race to race, by the original's own rule.
* Crashes: dents, scratches, doors and bonnets that swing and fall off, breaking windows and trees, smoke, fire, cars that float and sink. As in the original, stronger, or off.
* Set-up for each car, ghost car, ideal line in colours with braking points, a pointer back to the track, gears by hand, steering wheel, aids as switches.
* Street traffic with right of way, indicators, sirens, and engines you can hear.

### Things to do
* All 73 missions of the career, with the right cars: races that need a second version of a car get it.
* 31 tracks of N.I.C.E. 2 and 25 of N.I.C.E. 1, loops and jumps included, for the cars of all three games.
* The careers of N.I.C.E. 2 and N.I.C.E. 1 and the arcade game.
* [Knock-out, fox hunt, death match, rush hour](docs/modes.md), a championship of your own over the tracks of all games.
* N.I.C.E. 2's weapons for every car, against racers or street traffic.
* Menu in the style of any of the three games, with their films and music.

## Play in the LAN

Up to eight cars, computer drivers fill the grid. Everybody needs openWR2CE and the game.

1. One player: main menu, Multiplayer, "Open a game". Pick track, car and race. If Windows asks, allow the network.
2. The others: Multiplayer, pick the game from the list, or type the host's address. Then "Ready".
3. The host starts. Afterwards all are back in the lobby.

The host's rules count for all. Only lap races, without street traffic and weapons. No password: only for networks you trust. **Experimental:** tried with several programs on one computer, not yet on two.

## Where the switches are

| What | Where |
|---|---|
| street and lost cars; traffic on race circuits; N.I.C.E. 1's night sky; style, language, films, tips | Options, Extras |
| opponents that adapt to you | Options, Extras, "Opponents adapt" |
| original or modern picture, single effects | Options, Graphics (key G) |
| tracks of N.I.C.E. | the track menu, behind World Racing 2's |
| hidden cars | the car menu, groups "Lost cars" and "Street vehicles" |
| older careers, arcade game, folders of the older games | main menu, "N.I.C.E. games" |
| races in the LAN | main menu, "Multiplayer" |

## More to read

* `docs/modes.md`: every kind of race and its rules.
* `docs/controls.md`: all keys, gamepad, wheel, replays, photo mode, options for the command line.
* `docs/steps.md`: what has been built, step by step, with the files it lies in.
* `docs/formats.md`: the games' files and rules, and where we differ from them.
* `docs/improvements.md`: what players of the original dislike and what we want to do better.

Open: more test drives by people, above all in the LAN. Ideas, not planned: telemetry, rewinding.

## Build it yourself

* Windows: Visual Studio 2022, the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home) and SDL3's package for Visual Studio
  (`SDL3-devel-...-VC.zip` from [its releases](https://github.com/libsdl-org/SDL/releases)) unpacked as `deps\SDL3`; then `build.cmd`
  makes `build\openwr2ce.exe`.
* Linux: gcc, SDL3 and the Vulkan headers (Debian: `libsdl3-dev libvulkan-dev`); then `./build.sh` makes `build-linux/openwr2ce`. For music other than .wav an installed `ffmpeg` is needed.

## Keys

| | Keys | Gamepad |
|---|---|---|
| menu | arrows, Enter, Backspace, mouse | stick, A, B |
| drive | arrows or W A S D | left stick, triggers |
| handbrake, nitro | Space, left Ctrl | A, X |
| back on the road | R | Y |
| next view, look back | Tab, F | Back, B |
| pause | Esc | Start |
| original / modern picture | G | |
| photo mode | F8 | |

The driving controls can be changed under Options, Controls. The rest: `docs/controls.md`.

GPL-3.0-or-later. World Racing 2 and N.I.C.E. are trademarks of their owners; this project has nothing to do with them.
