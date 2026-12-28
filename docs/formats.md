# Files of World Racing 2 - Champion Edition

Little-endian. 1 unit = 1 dm, Y up, left-handed, row vectors. Facts first described by Krom's Scenery ToolKit 2 (read, no code
taken); checked here against all 18 maps (6 sceneries x 3 weathers): no byte is left over.

`Scenarios/<name>/V1..V3/` = weather (each with its own mesh and baked light), `All/` = what they share.

## <name>.qad - the map

Head, 64 bytes: i32 width, length, blocks x, blocks z, blocks, parts; u16 textures, bump textures; i32 kinds of objects, triangles,
materials, objects, ground types, size of the collision data; u16 lights, 3 unknown; i32 sounds. Then:

| | bytes each | |
|---|---|---|
| texture names, kinds of objects | 32 | text |
| properties of the kinds | 116 | u16 behaviour (3, 8 turns to the eye, 4 floats, 7 turns, 16 tree), shape, weight; at 20 the name of the sound when a car hits it, at 68 when it falls |
| blocks (102.4 m square) | 48 | u16 x, z; i32 first triangle, count, first part, count; f32 centre, radius; i16 first object, count, first light, count, page of vertices, 0 |
| collision data | | 16 i32 offsets for each block, counted from the table's start, then u16. **The size in the head includes the table** |
| parts | 12 | i32 first triangle, count, material |
| materials | 116 | u16 texture 1, 2, 3, mode; 3 layers x 2 x 4 f32 (place -> u, v); 3 x u32 check sum |
| objects | 100 | name; i32 kind; f32 place, angle, size, 3x3 matrix; u16 ?, in the shade; f32 ? |
| lights | 88 | where a lamp shines; kind 8 = the amber light on traffic lights, on for half of each second (src/night.c) |
| ground types | 156 | name, 64 bytes; i16 dust %, grip in front %, at the rear %, rolling resistance %, kind of particles, sound; at 140 i16 1 = cannot be hit, class of sound |
| texture -> ground type | 2 | 256 of them |
| sounds | 68 | f32 place; name of a file in `Sounds/`, 32 bytes; i16 loudness %, pitch %, radius m, flags (1 = again and again with a pause, 2 = pitch varies by 5 %), shortest and longest pause in 0.1 s |

`.vtx`: 64 i32 vertices in each page, then 32 bytes each: f32 place; u8 normal **z, y, x**, 0; f32 u, v; u8 blend 3, -, 2; u8 shade
(high = the sun does not get there); u8 baked light b, g, r, 0. `.idx`: i32 number of indices, then u16 within the block's page.
`.lvl`: 16 f32, the last four: towards the sun. `.sky`: text, several skies with picture, colours of haze, sun and shade.

## Materials

mode & 0xf0; the lowest bits are unknown. Colour = 2 x mix x (sun x max(0, n.l) x (1 - shade) + baked light). The blend values and the
shade get sharp borders: (v - 0.4375) x 8, cut to 0 .. 1. "Place" = by the world place, "picture" = by u, v (layer 2: turned by its matrix).

| mode | layer 1 | layer 2, weight | layer 3, weight |
|---|---|---|---|
| 0 ground | place | place, blend 2 x alpha 1 x alpha 2 | place, blend 3 x alpha 3 |
| 16 road border | picture | picture, blend 2 x alpha 2 | place, blend 3 x alpha 1 x alpha 3 |
| 48, 64, 144 | picture | picture, blend 2 | |
| 96, 176 | picture | picture, blend 2 x alpha 2 | |
| 80, 160 | picture | place, blend 2 x alpha 2 | |
| 32, 128, 192 | picture | (128, 192: gloss by alpha) | |
| 112 windows | picture, mirrors by alpha | | |
| 208 | picture with holes | | |
| 224 water | place, normal map | (seen as strong as blend 2) | |

Modes 0 and 16 were read off the game's shaders; the rest follows the tool kit and looks right in the pictures.

## Others

* `.ptx` picture: 16 bytes head (u8 version, bits; u16; i32 width, height; u32), then each step: i32 size, packed size (0 = plain), data.
  BC1, BC3 or BGRA by the size. Packing: LZSS, window 4096, start 0xfee, pairs of 12 bit place and 4 bit length - 3.
* `.mox` model: "!XOM", version, i32 vertices, triangles, chunks, materials, parts, blinkers; 40 bytes a vertex (place, normal, uv, uv2),
  3 u16 a triangle. Version 0x02..: 24 bytes a chunk (?, material, first, count, ..), 336 a material, 196 a part with matrix and parent.
  Version 0x0001 (from World Racing 1, still used for signs and flowers): 12 bytes a chunk (?, material, first, count as u16), no parts.
* `.mtl`: text beside it, one section for each material. Three old models (`Kuhl1`, `Boot1` twice) name a number that is not there; their only section is taken (ours: how the original finds it was not looked up).
* Only the front of a face is drawn (`D3DRS_CULLMODE` 3 from the start of a frame, 0x4dc32d), but for trees: boards, signs, fences and railings are two faces in one plane, each with its own picture or light.
* `.tree`: "EERT", i32 vertices, leaf vertices, indices; 2 x 64 text (bark, leaves); 3 steps of the trunk (first vertex, count, first
  index, triangles); 3 steps of the leaves (the same and the number of indices, four times in a row: four orders of drawing);
  32 bytes a vertex; for each leaf vertex 16 bytes: the bundle's centre and colour (grey 108-255: light and dark bundles of the crown). Leaf bundles face the eye.
* `.trk` track, always a closed loop: i32 points (the last is the first again), 12 bytes, then 76 each: place, way so far along the middle (dm), curve radius
  (m, more than 0 = to the right, 0 = straight), matrix (columns right, up, forward), ideal line (dm to the right of the place), way so far along the ideal line,
  borders left and right (i16, cm), tunnel, half the width of an island in the middle (i16, cm), u8 speed at most and at least for computer cars (m/s; 0 and 255 = none), 2 bytes.
  * After the points, the light arrows: 4 x i32 (0x10000, bends, boards, 0); 12 bytes a bend (u16 first point, last point, first board, how many; u32 0x11 to 0x22, not used);
    56 bytes a board: f32 place, matrix (columns right, up, forward), f32 wave (0, 0.1, 0.2 .. along the bend), u32 look (1, 2 = the side it is seen from, 0x10 = size 4, 0x20 = size 2).
    No byte is left over in any track file of the game copy checked.

* `.ro1`-`.ro4` small plants in four densities (Italy: 0.4 to 3.5 million): i32 version, 1, number of kinds, cells x, cells z, cells,
  tufts, largest cell; 32 text (picture with the kinds side by side); 32 bytes a kind (u0, v0, u1, v1, 1, width, height in dm, 0); 8 bytes a
  cell of 25.6 m (first tuft, count); 16 bytes a tuft: f32 place on the ground, u8 kind (2 = with orange flowers), u8 size (0-15), u16 colour
  (4 bits each, from the top: 0, r, g, b). Checked: no byte left over in the lowest and the highest density of all six sceneries, first weather.

Kinds of objects, first number: 3, 5, 8 flat pictures, 6 palm, 16 tree, 0 anything else; second: 4 flies away (signs, boxes), 2 plastic beacons,
3 can be pushed (bins, containers, parked cars), 0 stands fast. The names of the classes are guesses from what belongs to them.

### Things of a track and what moves (src/wr2extra.c, src/movers.c; check: `tools/extra.c`)

Lengths in dm. Both kinds become objects of the scenery when a drive begins (`movers_add`), so all that draws, lights or hears objects knows them.

`V<w>/Tracks/<S>_NN.tob` (not for Hockenheim and the test centre): u32 count, 12 bytes 0, then 112 bytes each: char name[32], i16 kind (into the kinds of the `.qad`), i16 the layout it belongs to alone or -2, f32 place[3],
f32 axes[9] (rows), f32 angle, 8 bytes not understood, u16 twice the same bits: the layouts it is in (bit n = tracks n + 1 and n + 17), f32 size (0 = 1), 8 bytes 0. Banners, beacons, barriers. Two kinds of race of the original leave them out; which is not known.
Here: in races, not when just driving about, as they block roads; switch "Track objects".

`V<w>/<S>.sni`: u32 movers, u32 points, 8 bytes 0; 48 bytes a mover: u16 points, u16 kind, u16 first point, u16 how (0 stays level, 1 nose along the way, 2 leans into bends too, 3 turns about itself, 4 like 2 but half as much), char sound[32],
u16 loudness %, u16 pitch %, u16 radius / 4 m, u16 0; 20 bytes a point: f32 place[3], f32 km/h, f32 hundredths of a turn a second. The way is closed, a cubic curve through the points; all start at the first one. Nothing meets them.
The original's exact formula for the lean is not known: ours leans by at most .8 rad.

`stdstuff/schlussel`, `nitro`, `hahn` (`signs_of` in src/main.c): a wrench, a bottle and a tap that turn over the zones 7, 8 and 15 below, 1 rad/s, never gone; the last two only if the race has nitro. That they are 1.5 times as large is a guess.

### Trigger zones: `RaceDat/<S>.trl`

Records to the end of the file, all read, nothing left over: u16 kind, the kind once more as i16, f32 place of a corner[3] (dm), f32 size[3] (metres!), 6 bytes of -1, f32 axes[9] (columns), 70 bytes in all;
kinds 4, 8 and 13 have one f32 more, 5 and 11 another 18 bytes (a place, a number, a u16). A car is inside if its middle lies between 0 and the size along each axis. Each step starts with everything back to normal, then all zones it is in take effect.

| kind | what it does in the original | here |
|---|---|---|
| 2, 3 | the faster fall in the air on, off (3: over the long jumps on Hawaii and in Egypt) | yes |
| 4 | gravity times the value (0 in Italy, -0.1 in Miami) | yes |
| 7 | the pits: of the parts worse than 0.1 % the two worst get better by 20 % a second; once none is left, the car is as new (only then a burst tyre is whole) | yes |
| 8 | a bottle of nitro: fills up to value %, half a tank a second; only in races with nitro | yes |
| 10 | steep bends (Italy, Testcenter): wheels 5 cm lower, springs 2.5 times as hard; not while a car that was put back is protected | yes |
| 15 | nitro: a fifth of a tank a second, up to what the race gives | yes |
| 5, 6 | set and clear a place that the points for jumps look at | no |
| 11 | puts a car that hardly moves elsewhere; hidden places off the tracks | no |
| 14 | washes the car | yes |
| 9 | a jump comes: warns when driven against the zone's z axis; 0 and 1 (the same in both directions, off) are in none of the files | yes |
| 16 | sees 15 km far instead of 4.5 | no |
| 12, 13 (breaks a part, sets the speed) are in none of the files | no |

A race of the original can switch off 7 and 15; ours always has them.

## Traffic (src/wr2streets.c, src/wr2drive/traffic.c)

### `Traffic/Streets/<S>.slt` - which cars
Text. First line: cars in the scenery, how far they are seen (m), how many models follow, radius in which they appear, radius in which they are solid, 1 = a town (both lanes are equally fast).
Then a line for each model: folder, times the speed of the street, how much faster it must be to overtake (.2 = 20 %), unused, horn, siren (`keinSample` = lights only), how long it runs (s). HHeimRing and Testcenter have no such file and no traffic.

### `Traffic/Streets/<S>.str` - the net of streets
Head of 18 bytes: `NRTS`, u16 0x102, u16, five u16 with the numbers of the tables below. The tables follow one after the other, nothing is left. All u16 unless said otherwise, 0xffff = none.

| table | size | what |
|---|---|---|
| lanes | 12 | float: how far lane 1 and lane 2 are to the right of the line (dm); flags, 0x2000 = lane 2 is that of the oncoming cars; number of lanes |
| nodes | 24 | float place, float direction |
| streets | 36 | one direction from node to node: from, to, first part, parts; float length of the tangent there and here, float length; weight for choosing by chance; flags (1 = a way across a junction); the opposite street, the one before, first of those after it, how many; first yield, how many |
| parts | 8 | lanes, speed (mm/s), float from where (0 .. 1) |
| yields | 6 | the street to watch; u32 a bit for each track on which this counts |

A street is a cubic curve through its two nodes with these tangents.

### `Traffic/<name>/_<name>.txt` - a car
Keys `"#XXXX"` in one line, their values in the next. `REIF` half track front and rear, axles, radius, travel of the springs, name of the wheel's model; `NMKU` torque each 1000 revs; `GETR` most revs, gears, their ratios;
`GRIP` grip, drag, mass; `LITS` lamps; `SOUN` sound of the engine and its revs. The body is `<name>.mox`, one wheel serves for all four, `<name>_colli.cob` is the simple body (up to 68 corners).

### How they drive, as in the original
* 10 cars; the menu takes 0, 40, 70 or 100 % of them, a career race has its own number (`Traffic` in MissionRacesDB). One that is more than 220 m from all players appears again at a free place 201 to 220 m away. Only those nearer than 201 m meet walls and cars.
* Each knows its next ten streets. It drives as fast as street and bends allow, keeps its distance, lets those pass who have the right of way (4 s must lie between them), overtakes on a second lane, and sounds its horn if a player stands in its way or comes towards it.
* Simple physics of its own: four springs, one engine, automatic gears. Crashes with the players' cars are the same as between those.
* For the first 10 s of a race the streets around the start are closed.
* **Indicators**, half a second on, half off: before and while it changes lanes, seen max(20 m, 3 s) ahead; all of them after it has stood for more than 5 s without waiting for anybody.
* **Sirens**: whoever has one in the list turns it on when a player runs into it, for as long as the list says. Lamps of kind 9 then turn twice a second, their second size is where they begin (degrees); those of kind 8 are on while the part of the second,
  less their second size, is below the third number.

### Ours
* A car looks at the rear car in the other lane before it changes. The original has the comparison the wrong way round and changes just when somebody comes.
* It moves over before the road gets narrow, not after that.
* Whoever has waited 12 s for others goes on. How its place on the road is found, and when it counts as stuck, is ours too.
* Opponents drive around the traffic, past oncoming cars always on the right, and go through it for the seconds after they were put back.
* N.I.C.E. 2 cars meet the traffic as a box.
* The original reads bits 16 (right) and 32 (left) of a street's flags for indicators in bends; no map has them set. We take the shape of the way across a junction instead. Cars without indicators in the model get some beside their lamps.
* No flashing with the headlights (the original's do so when a car is in the way within 100 m), they do not knock things over. What breaks on them: see "Traffic gets hurt".
* `tools/traffic.c` lets the traffic drive without a window and counts what goes wrong.

## Shadows under cars, original look (`car_shadow`, `blob_under` in src/main.c, `under_cars`, `draw_casts` in src/draw_vulkan.c, `dark_ps` in src/shader.hlsl)

As in the original:

* A blob (`stdstuff/carshdw.ptx`) on the ground under every car: a quad in the plane of the four points where the wheels touch, its four sides at the ends of the body's box. None while a wheel does not touch or the car blinks. Street traffic has the blob only, at 216/255.
* Race cars also throw a shadow along the sun on the ground, in the colour and strength of `CarShd` (AARRGGBB) of the weather's `.sky` file (strength 192/255 if the line is missing).
* `V<n>/extra/ShdwMap.smp` says where the scenery lies in shade: 68 bytes (width, height, then for three axes start and step, then a 3 x 3 matrix whose columns are the axes), then width x height floats of depth. A point deeper than the map is shaded. The car's own shadow fades out and its blob fades in as it drives into shade, within 0.6 s, quicker when fast (down to 0.2 s).
* In rain (weather 3) there is no sun: blob only, at 0.85. Otherwise the blob is 0.85 times the share of shade.

Ours: the shadow's edge is smoothed with 4 samples of a 256 x 256 depth picture per car; a car farther than 800 from the eye has the blob only; the contact points are the wheels' middles less their radius; the unit of the speed in the fading time is guessed; tracks without `ShdwMap.smp` (those of N.I.C.E.) count as sunny. The modern look has its own shadows and none of this.

## Small plants, original look (`draw_plants` in src/draw_vulkan.c, `plant_vs` in src/shader.hlsl)

As in the original: each tuft of `.ro4` is one upright picture of its kind from `All/Textures/RandObj.ptx` (name and the four kinds' rectangle, width and height in the file's head: 32 bytes of name at 32, then 32 bytes a kind, `u v` from, `u v` to, width, height from byte 68), turned about the upright axis towards the eye. Its height factor is 0.75 + 0.75 x size / 15; from 940 away it shrinks, at 1280 it is gone (in the driving mirror 256 and 383). The top sways on a circle of 0.05 of the height. Colour = picture x the tuft's colour, no light, haze as on the ground, points under half alpha are left out.

Ours: the original also presses plants down under a car and removes them for good when hit hard; not built. The modern look keeps its own grass.

## Paint, glass and chrome, original look (`coat` in src/shader.hlsl, `build` in src/wr2car.c)

As in the original, for World Racing 2's cars (body, wheels, traffic, drivers). `MatClass` of a material = [?, shader class, blend, flags]: class 0 notx, 1 bdy, 2 bdy2, 3 ovl, 4 ovl1, 5 ovl2; flags bit 3 = the reflection is constant. With N normal, V to the eye, R = V mirrored at N, S towards the sun:

* diffuse D = 0.9 x SunCol x max(N.S, 0), gloss G = 0.9 x SunCol x max(R.S, 0)^3; in rain (weather 3, no sun) D x 0.33 and G x 0.33 x 0.33;
* g = 1 - 0.7 s (0.4 s in rain), s = how much the car is in the scenery's shade (`ShdwMap.smp`, eased as for the shadow);
* L = D g + AmbCol, E = G g + AmbCol, base = Diffuse x L + Ambient + Specular2 x E, spec = m x Specular x g^6, with m the alpha of `Env_Cube` at R;
* F = 0.08 + 0.6 x (1 - N.V)^3; 0 if Reflect is 0; with flags bit 3 Reflect's red. mirrored = F x Env_Cube at R;
* notx 2(base + spec) + mirrored; bdy 2(base tex + spec) + mirrored, alpha x tex.a; bdy2 from base x tex to 2(base x tex + spec) + mirrored by tex.a; ovl 2((1-a) base + a L tex / 2 + spec) + mirrored; ovl1 from 2(base + spec) + mirrored to L tex by a; ovl2 2((1-a) base + a tex base + spec) + mirrored (a = tex.a). Haze as on the ground.

`Env_Cube.tga` is `V<n>/extra/` of the scenery, else `stdstuff/`: 192 x 256, a standing cross of squares of 64: +Y on top, then -X +Z +X, then -Y, then -Z turned by 180 degrees. The sun's spot in its alpha lies where the scenery's sun is.

Ours: our painted pictures already hold the paint where the car's picture is clear, so the shader takes it out again (their alpha is kept for that); the scratch picture covers the paint; tracks of N.I.C.E. use `stdstuff`'s cube and count as sunny. Not built: the three special paints of the original (tables `LiquidSilver`, `DaytonaP`, `AvusGalaxy`, chosen by colour numbers 15 and up; which paints of the menu have these is not known) and its live cube (`EnvMode`). Guess: a second light constant in the original's vertex shader is taken as 0. N.I.C.E.'s cars, the menu's showroom and the scenery stay as they were.

## Sky, haze and sun, original look (`roofed` in src/shader.hlsl; sceneries of World Racing 2)

As in the original: the sky is a flat roof at height 2048. Where the sight from the eye meets it: the cloud picture (`SkyTex`) at (place x, z) x 0.0001, fixed to the ground; `Clouds/<FogTab>.ptx` (else `stdstuff/rangefogtable.ptx`) at (distance from under the eye x, z) / 100000 + 0.5, which goes with the eye; colour = FogCol to (cloud to FogTab by FogTab's alpha) by the cloud's alpha. Haze: exp(-(0.00014 x distance)^2), so 63 % is gone at 7143 (the original's farthest view; the modern look keeps its own). `All/extra/sun1.ptx`: a square across the sight, half-size 7000 at 30000 towards the sun, its colour added without haze, not in rain, only while the sun is ahead.

Guesses: below the horizon and beyond 200000 along the sight there is FogCol alone (the original treats these apart, how was not read); the special fog of some weathers (density 0.001) is not built. Tracks of N.I.C.E. keep the plain gradient.

## Rotors, both looks (`rotor_ps` in src/shader.hlsl, `rotor2_ps` in src/modern.hlsl)

As in the original: the picture `rotor` of the flying things' models is turned about its middle at 10 rad/s, its corners clamped, and blended by its alpha over what is behind. Here the turning is done while sampling, not by drawing a turned copy of the picture first.

Guesses: the direction of turning. Ours: the disc is drawn after all solid things and hides nothing; shadows, rays and mirrorings on cars take it as before (a solid picture with holes, not turning).

## The 18 paints of a World Racing 2 car

The original's paint page is a strip of 18 (`BGround/CarColors.tga`, slider of 18 steps, no names); the choice 0 .. 17 is `ColorID` (read from the strip: its first 15 swatches are the 15 columns of the cars' `.mtl`, the last three are the odd ones; `ColorsDB` is the list of the profile's favourite colour, not this). `ColorID` 0 .. 14 takes that column of the `.mtl`. 15, 16, 17 take column 6 (white) and, for materials of the body whose class is not 1 or 2, with flags bit 0 and a blue of `Reflect` >= 8, the shaders `Metallic_*_EL`: a 64 x 64 table `stdstuff/LiquidSilver.ptx`, `DaytonaP.ptx`, `AvusGalaxy.ptx` at (0.5 + 0.5 mirrored sight . sun, 1 - normal . sight). With L = sun and shade on the paint and P = the table: class 0 is L P, classes 3 and 5 are L P + Ambient under the car's picture, class 4 puts the picture over everything else; specular and surroundings as for other paints. Nothing that locks the three was found (their rows in the texts are just "custom paint job 1 .. 3"), so all 18 are free here. Some cars' files have named columns at 15 and beyond ("Michel-gruen" and others): the original's strip cannot reach them, and nor can this one.

Ours: in the modern look and in the menu the three take their colour from the same tables by the same two angles, lit like any paint there; the dust, sparks and map take the table's mean colour. The menu counts 1 to 18 as before.

## Smoke and dust lit, original look (`puff_light` in src/shader.hlsl; sceneries of World Racing 2)

As the original draws its little clouds (`ps_Woelkchen`, blended source alpha over one minus it, no depth written): colour = 2 x puff x `particle1` x (`WlkAmb` + `WlkSun` x a), the two from the weather's `.sky`. a = 0.9 x mean of `SunCol` x max(N . sun, 0), a third of it in weather without sun. N is a ball's: at each corner the corner's direction from the middle (length root 2 across the sight) less 0.75 towards the eye, so the side turned to the sun is the bright one. Sparks, flames, stones and bits stay as they were.

Ours: N is found again for each pixel from the picture's coordinates (the same values as between the original's corners). The modern look and the tracks of N.I.C.E. are as before.

Guesses: how far N leans to the eye (0.75), and that `particle1` is the picture used here.

## Cars

`Autos/<name>/`: `<name>.mox` and `.mtl` = the body, `<name>_r_vl`, `_r_vr`, `_r_hl`, `_r_hr` = the wheels (front/rear, left/right), `<name>_colli.cob` =
the hull for collisions, `textures_PC/*.ptx`. `.mox` as for the objects of a scenery; a part (196 bytes) also has its name at the start, its matrix at +64, parent (i16) at +128,
first chunk (i16) at +136, number of chunks at +138. A part's hinge: vector from the hinge to its middle at +140, radius +152, kind (u16) +162: 0 fixed, 1 a lid that turns about x only, 3 free, 4 exhaust, 5 suspension; lowest and highest angle of each axis from +164 (z counts the other way); flags +188: 1 = is never dented, 2 = never comes off. Parts `nplate_us_*` lie on top of `nplate_eu_*`: only one of the two is to be shown.

* `.mtl`: the line `ColSetInf` names the paints, "Fensterglass" at the end is the windows and no paint. Each colour line of a material has a value for every paint, or one for all.
  `TexScale`, `TexAngle`, `TexOffset` (0x42e2a0): u' = (u cos + v sin) x scale u + offset u, v' = (v cos - u sin) x scale v + offset v, about the picture's corner; a scale of 0 counts as 1.
  `TexFlags`, first number (0x535333): low four bits across, high four down: 0 = border, 1 = repeated, 2 = every other copy mirrored. Only the yellow small car of the traffic has a 2; ours turns the triangles in such a copy.
  `MatClass` = four numbers: the second >= 3 means the picture's alpha 0 lets the paint through, the third not 0 = see-through (`Transparency` = how much).
* Paint colour as drawn here: 2 x `Diffuse` + 0.7 x `Specular2` (own approximation). `Reflect` above about a quarter = chrome.
* Wheels come in a few standard sizes and are stretched to the radius, width and rim of the table. `ReifenYPOS` = middle of the wheel above the body's origin.

## FrontEnd/WR2.ds - the tables

A database. A table starts with `NDTBVAEn`, a column with `NDCOVAEn`; the name follows after `VALb` + u32 length. The rows follow after `VASC` + u32 length + text + 0;
a cell = a type byte: 1 = i32, 2 = f32, 0x10 = u32 length + Latin-1 text. A name may stand there twice, only one of the two is in use.

| Table | Rows | |
|---|---|---|
| `CarsDB` | 104 | one for each car: weight, springs, dampers, grip, drive, brakes, listed top speed and 0 - 100 |
| `_3DCarsDB` | 101 | folder, places and sizes of the wheels |
| `MotorenDB` | 91 | engines, torque at every 500 revolutions |
| `GetriebeDB` | 53 | gears |
| `ReifenFelgenDB` | 161 | tyres and rims |

`tools/wr2cars.c` prints what the program reads of it.

## Autos/<car>/<car>_colli.cob - the simple body

i32 corners, triangles; 3 old pointers; box as f32 low, high for x, y, z; corners as 3 f32; all triangles as 3 u16; then all their normals as 3 f32.
At most 28 corners and 42 triangles, not always closed.

## How a car drives

Checked by running single functions of the original beside `src/wr2drive/physics.c`. One step for each picture up to 1/30 s, inside it 24 for the
tyres. The numbers of `WR2.ds` do not go in as they are: the game's slider between simulation and arcade (`SliderDriveModel` in `GameOptions`: it starts at 100 % = arcade, here too)
changes inertia, grip, slip and torque; see `wr2_phys_setup`. The grip of a ground type counts squared. A tyre pulls with slip^0.3 up to the
slip in the table, which gets smaller the faster it turns. Gears change where the next one pulls 5 % better. In the air a car falls twice as fast. Trigger zones of kind 3 switch that off (see "Trigger zones"), such as over the 130 m jump on Hawaii: with 49 m/s at the ramp, the speed marked in the track, a car lands on the other side; slower ones fall short.
The listed 0-100 times hold with the slider at simulation (median 0.99 of the list); in the middle the cars need 0.87 of it, at arcade 0.73. The top speed
hardly depends on it. Some cars (33tt12c, golf1_twinjet, zonda ..) cannot reach their listed speed with their own engine and air drag.
Water: see "Water: floating and sinking". Left out: traction control as a choice (it is there, but off). 
How the body meets walls and things (`wr2_phys_inside`, `wr2_phys_collide`; checked the same way, equal to the last digits): every triangle near the car is
cut off at all faces of the simple body. What is left inside, weighted by its area, gives one point, one direction (triangles that face the car
count up to double) and the way out. If anything is inside after the car has moved, the step is halved five times to find when it touched; there it bounces
once, does the step again with its new speed, and is pushed out of what is still in it. Triangles count with their winding: seen from outside, corner 1 to 2 to 3
gives the outward normal. Ground types with the i16 at 140 set ("NoKoli") are left out for the body and the wheels.

Car against car (`wr2_phys_overlap`, `wr2_phys_crash`; checked the same way): the two simple bodies are cut at each other, the bounce acts at the middle of what they share, for both alike.

What is solid, as in the original: the wheels stand on the ground of the scenery only, never on objects. Of a tree the middle step of its trunk without leaves counts,
of other objects all parts of the finest step except materials whose third class number is not 0 (you drive through them).
Our own: models of more than 120 triangles stay solid too (boats, aircraft, scaffolds); the original leaves them out.

Things that give way (`src/loose.c`), after the rules and numbers of the original: kind 1 cones, 2 beacons (both with a fixed shape and weight), 3 can be pushed, 4 fly away; shape from
`All/Colli/<name>.cob` (format as for cars) or a box. They give way at any touch, get 1.4 times the difference in speed shared by weight, have friction 0.85 and fall asleep after 4 s.
Things do not touch each other. Our own: they lie on their real foot (the original's box reaches half a dm lower), what stood on a pushed thing falls too, creeping things
fall asleep, and they stay where they lie (the original puts the oldest back). Not compared number by number.

## Damage (`damage.txt`; src/wr2drive/damage.c, `wr2_phys_wear`, src/dents.c)

Compared with the original: wear, damaged driving and 3000 blows, all equal but for rounding.

* **Parts**, each 0 .. 100 %: engine, gearbox, springs, body, brakes, four tyres. Felt from 50 % on: ((x - 50) / 50) squared.
* **The whole** = 1 - (product of what is left of the six) ^ (1/6), rounded down, the tyres by the worst one; all but engine and tyres count 0.98 times. Engine 100 % = car lost.
* **A blow** counts by the change of speed in dm/s, d: against walls 10 times, or 50 times if the change is at most 0.2 of the speed; cars force by mass; things 4 times. Above 40: x = (d - 40) / 80, times the factors
  of the file: body and brakes in full, engine and gearbox by the share along the car, springs by the share upwards.
* **Wear:** tyres by the metre, in drifts and on two wheels, more when hot; brakes and engine by heat (engine only after 10 s of driving); springs when they bottom, less for cars of RaceClass > 2; the gearbox when shifting.
* **What it does:** less power and stutter, lost gears and long shifting, a pull to one side, softer dampers, weaker brakes, less grip, burst tyres that rattle, more drag.
* `damage.txt` names the factors; the original mixes up two: `CRASH_ANIM` is used for the gearbox, `CRASH_GEAR` for the flaps. Kept. Some lines of the file are never used.
* **Dents:** above 40, all corners nearer than d / 120 (4 .. 10 dm) move along the blow, with a ripple, at most 1.1 dm between the axles, 1.5 dm outside. **Scratches:** `Scratch.ptx` beside each car's pictures, laid out like its
  own; how much of it shows grows with d and the speed along the wall.
* **Race display** (as in the original; option "Dials": Original, Large = our earlier big figures with one dial in every view, Off = no dial). All cut from `Font1_big.ptx` (256 x 256):
  * Name plate: the bar 2, 138 to 142, 149, 160 x 14, coloured 346581; value plate the same bar, 70 x 22, 022641, 15 further down, 7 from the edge; the next pair 24 below that. The lap (or waypoint) stands at the top right with the bar turned round, all others down the left: position, lap time, best, last, limits, average speed, top speeds, drift, tricks. Values green when what is asked is reached.
  * Letters: three rows of 14 from line 91 on, `!` to `^`, a gap between any two; each one's width is found in the picture, 2 between letters, 6 for a space. Capitals only: foreign letters come apart (ours). Figures: line 70 to 86, 13 each, in the order 0 to 9 : / N R . , the step after colon and dot is 7.
  * Views from the bonnet and the bumper: two dials beside each other at the bottom. Left `tachol1` to `7` (as `tachorpm`), middle 67, 71; right `tachokmh01` to `09` (to 140, 160, 180, 220, 240, 280, 320, 360, 440) or `tachomph01` to `07` (to 140, 160, 180, 220, 240, 280, 100), cut from 111 on, 145 wide, middle 60, 71 of the cut. Which one: `CarsDB`, `TachoKmh`, `TachoMPH`. Needle: revs x 5.171 / end - 2.6, m/s x 18.55 / end - 2.55, never over 2.55. The nitro's arc is on the left of the same picture (middle 69.5, 63.5, 55 to 70 from it, from 0.881 below the left over 2.082).
  * View from the seat: `tachokmh0` / `tachomph0`, 128 x 64, its bow fills white with the revs (shape from `Font1_big`, middle 56.5, 234.5).
  * At the top right of each dial how much is broken altogether, green or red where a race sets a limit.
  * List of the drivers, right, 180 below the top, 15 a line: place, three letters, distance in time or laps. All of them for ten seconds, then twenty seconds only the player and who is beside them. Our times are taken every 50 m, and they grow while the one behind stands.
  * Replay: a strip of film (`filmstreifen`), an eighth of the height at the top and the bottom, ten pictures wide, ten pictures a second, and a camera (`InstRepLogo`). The original's word under it is left out.
  * Ours: cars of N.I.C.E. have no speedometer of their own (320 for cars, 180 for buses and the like); the gap to the best lap and the thirds of a lap; the size on the screen.
* **Sounds of breaking:** `rd_platz` when a tyre bursts (text 536 with it), `fg_motor` when the engine is gone.
* **Display:** `d_symbol.ptx`, 24 x 24 each: brakes, axle, body, heat, tyre, traction control, engine, gearbox. Grey = not felt, yellow to red, blinking above 90 %, black = gone (cars of N.I.C.E. have one wear for all tyres; a tyre cut by a weapon shows all the same). They stand on the rev counter (24 each, from its top left corner): body 120, 20; brakes 128, 36; axle 133, 54; tyre 131, 73; engine 126, 89; gearbox 115, 103;
  inside the dial the heat 81, 66 (red and blinking from 0.5) and traction control 40, 67 (yellow and black twice a second while it takes gas away). Without the dial ours stand down the left side.
* **Ours:** damage from the start of a race on; R repairs when no race is on; the pits repair as in the original; The dice that shake the sheet's normals depend on the place, not on chance.

### Damage of N.I.C.E. 2's cars (`parts_in`, `parts_out`, `blow` in src/nice2drive/drive_nice2.c)

That game's own rules, which opennice's physics holds already (car +0x514, twelve numbers, 1 = 100 %; six are in use: engine, tyres, brakes, body, springs, gearbox):

* **A blow** counts above 4 m/s, v = its change of speed: x = 0.3 * (v / 100)^2 for the body; engine up to 0.29 x, springs 0.49 x, brakes and tyres 0.09 x, gearbox 0.39 x, by chance.
* **Wear:** brakes by braking, tyres by sliding, the gearbox when the clutch slips and at too many revs, the engine at too many revs and hotter than 0.8 (nitro).
* **Felt** from 50 % on: less power, grip and braking, more drag, softer springs; the engine misfires from 80 % on. At 100 %: tyres burst; engine, body or gearbox = out of the race.
* **Ours:** the numbers are shown to the rest of the program as those of a World Racing 2 car, so dents, windows, smoke, fire, display, pits and repair serve both; long edges of the body are cut to 2.5 dm, or nothing would bend.
  Blows by things count 0.4 times as for the other cars, those by cars in full. Nitro no longer stops at 0.8 for the player, as there. With damage "strong" they bounce off, too, but only back and about the upright axis. No parts fall off: the models have none.
* Options, "N.I.C.E. damage", `--frail 0`: they do not break, and drive to the bit as before. It counts from the next start on. Replays keep it (bit 3 of `things`; older ones have it unset).

### Loose parts (src/crash.c)

As in the original:

* A blow adds to each part it bends: how far it bent x 0.75 (`CRASH_GEAR`) / root of its radius. Above 0.5, or with the body at 100 %, the part swings on its hinge; above 2 it falls off, with all that hangs on it.
* Swinging: a spring (60) and a damper (2) against what the car does, thrown back by 0.8 at its lowest and highest angle; free parts feel their weight.
* A lost part is a box with the mass 8 x root of (50 x volume). A lamp goes out when its place moved by more than 0.2 dm or its part swings.

Ours, with the option "damage" at strong (`crashes=2`, the start value; 1 = as in the original, 0 = off):

* Parts take three times the hurt, spring open and hang more loosely (12 instead of 60); the wind lifts a bonnet and tears off what stands open. Dents reach further (up to 1.5 m) and go deeper (1.6 dm between the axles, 2.6 dm outside).
* Windows break, with splinters and a sound (`ko_glas`). A car bounces off walls and turns; in the original it stops dead. This changes how it drives after a crash, nothing else.
* At most 96 lost parts lie about; cars, the traffic too, push them. The original has 64.

## Slipstream (`wr2_phys_wake`)

* Behind every other car that goes at least 1 m/s the air goes along: right behind it half as fast as the car, less with the distance, nothing after the way it goes in two seconds. The wake is 1 m wide to each side and grows by an eighth of the distance, thinner towards its edge. It works only with a wheel on the ground; air drag is reckoned against this air.
* `tow` = the part of the air that goes the car's own way. The engine's torque curve reaches up to 15 % higher (15 % * tow / speed); engine and brakes cool less: (1 - tow / speed), brakes (1 - half of it).
* The original's computer cars have half of it. Checked: 1200 steps behind two cars, the same.

## Nitro (`boost` in physics.c, `wr2_rival_boost`, `drive_nitro`)

* A full tank burns for 13.3 s (0.075 a second). The race says how full it is: column `Nitro` of `MissionRacesDB` in %, 0 = none; single races take it from the options. Each new lap but the last fills it up again, half a tank a second, for two seconds.
* While it burns: full throttle whatever the pedal says; the engine's torque times 3, reaching to 1.2 times the revs; the clutch holds and the flywheel weighs three times as much; no traction control; above the first gear all wheels are driven, in every car. The engine heats up (`DAM_TEMP_NITRO` times). A stuttering engine puts it out.
* Computer drivers: 2 to 10 s at a time, above the first gear, with full throttle and little steering, when the next 50 m leave a tenth of the grip to spare and the engine is not hot; at most 15 times with a filling. Then they wait 1 to 3 s and one more for each car behind them.
* Compared with the original: 4600 steps of cars with every kind of drive, the same. Ours: the bar over the dials, keys. Cars of N.I.C.E. 2 have none.

## Drift points (src/drift.c)

* While the car slides it earns, each step: metres along the track * |angle between nose and way, rad| * sideways acceleration / (9.81 * grip of car and ground). The acceleration must point against the slide.
* A drift begins when angle * acceleration share is over 0.25, faster than 7 m/s, at most 12 m from the track's middle. Below 0.25 it pauses: within half a second it can go on, after one second it is counted.
* It is lost by touching a wall or a car (also up to one second before it began), below 7 m/s, further than 12 m from the middle, going back along the track, or with the nose against the track's direction during the pause.
* Fewer than 10 points are none. A mission's `Drifts` asks for the sum of the race; every point above it is a bonus (see "The career"). Checked against the original's routine: 41,000 random steps, 94 drifts, the same sums.
* Not there yet: the original's other tricks (two wheels, jumps, combinations of them), which no mission asks for. Ours: where the points stand on the screen; no drifts where there is no track.

## Tricks (src/tricks.c, `does_tricks` in src/main.c)
Overtaking, two wheels, jumps and drifts each stand in a list of eight. One that has ended can still be lost for a moment, then it counts.
* Overtaking: places gained within 3 s of each other belong together, 10 points each. It counts when the 3 s are over and no car was touched in the last 4 s.
* Two wheels: one whole side off the ground, a tenth of a second = one point, at least 1 s. Void if a wall or car was touched meanwhile or in the second before, if the body touches something or it is slower than 2.5 m/s.
* Jump: no wheel on the ground, measured level from where it left the ground, at least 5 m. Void more than 25 m beside the track, more than 60 degrees across it, or after more than 5 s. Touching a wall or car does not matter.
* Several at once: as many as wait or have counted, at most five; it closes when nothing has run for 5 s. They multiply nothing, and neither money nor the career asks for them.
* In the original one void trick takes everything that waits with it, and all combinations so far. Ours by default (`Tricks: Forgiving`): it loses only itself. `Original` = the original's rule, `Off` = none.
* Ours too: tricks count while just driving about, not only in a race. The original's praise and its sounds are missing.

## The driving mirror (`draw_mirror`, `look_back` in src/main.c)
Top centre, looking straight back, turned over as in the original (there a quarter of the width and an eighth of the height). Off by default. Always drawn in the simple way: no shadows, no rain, at night just darker.

## Sound (src/noise.c, src/sound.c)

`Motoren2/` engines, `Sounds/` all else, plain .wav. `SampleVolumes.ini` holds the loudness of the groups in %. The numbers of a car's samples are in MotorenDB: MotorID, AuspuffID, SauggeraeuschID, LastgeraeuschID; Lautstaerke %,
SampleRate = half of the revs at which the first sample was taken.

* **Engine** (`m_ms_N_2000/4000/6000`) and **exhaust** (`m_ap_N_..`, 1.5 times as loud): up to 2000 revs the first, then over to the second until 4000, from there the third alone. Loudness 0.5 + 0.5 throttle. Computer cars play only the third sample.
* **Intake** (`m_saug_N`): ((1 - throttle) * revs - 0.5) / 0.5, squared. **Load** (`m_last_N`): (revs - 0.3) / 0.7 times the torque, both as shares of the most, to the power of 0.3.
* **Gears:** `ge_ausf` at once, half a second later `ge_scht` upwards, `ge_schd` downwards, `ge_schr` reverse.
* **Tyres**, only of one's own car: `rb_` = how much each slides (see Damage), `ru_` = its share of the weight times speed / 32 m/s (off the asphalt 12), by the ground's kind of sound; `rd_eier` with a burst one. `fa_wind`: (speed / 80)^2, at most 0.5.
* **Blows** against walls from 4 m/s: (v - 3.5) / 30, from 16 m/s the harder sample, by the ground's class (stone, metal, earth), trees wood. Cars from 0.6 m/s: v / 30, at most 0.5, from 12 m/s the harder one, two of each by chance.
  Things from 6 m/s: root of (v - 5) / 50, falling ones from 9 m/s: root of (v - 6) / 100.
* **Distance:** (n / (d + n))^2, n = 75 m for cars, 15 radii for sounds of the scenery. Left and right: roots of 1/2 -+ angle / 180 degrees.
* **Ours:** the pitch of what comes or goes is reckoned from the speeds; blows of one car at least 0.15 s apart; The traffic is as loud as the opponents. A lost part and broken glass sound; damaged engines are not to be heard yet.

### Engines of N.I.C.E. 2 and 1 (`nice_engine` in src/noise.c)

N.I.C.E. 2: one sample a car, `Autos/<car>/Motor.wav`, played with revs / `#SOUN` * 22050 Hz whatever rate the file names; loudness 0.5 + 0.4 throttle. The player's car crackles on the overrun above 3000 revs (`Sounds/fzund2.wav`,
5 times the drag of the engine as a share of 1.5 times its most torque). No sound of changing gears. The horn, `Autos/<car>/Hupe.wav`, sounds once each time. The engine would take a second sample `Motor2.wav` for high revs; no car has one.
N.I.C.E. 1: `SOUNDS/MOTOR2.WAV` for every car, 5.1 Hz for each rev a minute; horn `SOUNDS/HUPE.WAV`.
Ours: the switch "N.I.C.E. engines" (`--engines 0` = the engines of World Racing 2, borrowed); loudness measured so that they are as loud as World Racing 2's; cars without a horn (formula, kart) borrow one;
tyres, wind, blows stay World Racing 2's; what is played much faster than recorded is averaged, so no false tones come up (`passed` in src/sound.c). Its skid (`Brems`), hard blow (`krach1`, in N.I.C.E. 1 `Rempler`, chosen by its name), blow against a car (`Rempler2`) and burst tyre (`Platzer`) are heard while the player sits in such a car; when and how loud follows World Racing 2 (ours). Radio messages (`FunkFX`, `noise_radio`): alone in front for 10 and 30 s (`funkfx09`, `10`), behind all others of more than two likewise (`07`, `08`); engine, springs or body at 80 % (`06`), 95 % (`02`), wrecked (`03`). `11` belongs to a distance that is not understood; left out.

## Music (src/music.c)

In the original:

* `Music/*.wma` (WMA 2, 44.1 kHz stereo, 128 kbit/s, no copy protection), their titles in the table `TitleMusicDB` of `WR2.ds`. The player's own pieces: `MyMusic` and the folders in it.
* A list played at random, one after another, in the menu and in the race; a piece that was played is put back behind half of the others at the earliest. Loudness = setting x 0.66.

Ours:

* The soundtracks of N.I.C.E. 2 (its `Music` folder, else Steam's soundtrack 1286440) and of N.I.C.E. 1 (Steam's 1285980) can be chosen too. The option "Soundtracks": World Racing 2, N.I.C.E. 2,
  N.I.C.E. 1, MyMusic or all of them, only what is found. The pieces are read where they lie.
* Read by Media Foundation on Windows, elsewhere by an installed `ffmpeg` (without it only .wav plays). At most 256 pieces; folders in `MyMusic` one deep.
* The loudness is the setting squared (as our other sound) x 0.66, apart from that of the sounds. The original's playlist editor is not there. When the program restarts for another scenery, the music starts anew.
* `openwr2ce.ini`: `music=` (%, 0 = off, 50 at first), `tunes=` (1 World Racing 2, 2 N.I.C.E. 2, 4 N.I.C.E. 1, 8 MyMusic, added up). Command line: `--music`, `--tunes`; a quiet test has music only with `--music`.
* `tools/music.c` reads every piece that is found, without a sound card.

## Smoke, dust, sparks (src/effects.c)

* **Pieces of smoke and dust** (`particle1.ptx`, at most 2048): they start at any angle and turn up to 0.63 rad/s; they slow down: way = ln(1 + 5 t) / 5 * speed. With f = age / life: size = (sqrt(f) * growth + 1) * size, opacity = 0.66 (1 - f^2), fading out closer than 3 m to the eye. Size, growth and life at most 15.
* **A tyre smokes** on hard ground while it spins or is locked and its strength, min(0.7, (slide - 0.4) * 1.67), is over 0.65. It has a clock of 0 to 4 s that runs on while it smokes and back when not; the pieces grow and last with it.
* **Dust**: each kind of ground has a share in % (`u16` at +64 of its record: sand 100, earth 80, grass 20 to 50, asphalt 0). Pieces a second = m/s the tyre slides over the ground * share * 3, in the mean colour of the ground's picture there. Rolling alone raises none. Ground that sounds like gravel (kind 2) throws stones as well, from 2 m/s on.
* **Marks**: `u16` at +74, 2 bits: 1 = hard, black when slide is over 0.5; 2 = soft, always a quarter of the ground's colour halved. A strip of up to 4096 pieces of at most 8 dm. Only hard ground heats tyres.
* **Scraping**: sparks a second = |change of speed along the wall's normal| * speed along the wall, from 0.5 m/s, and half as many bits in the car's colour.
* **An engine over 90 % broken** smokes the more the worse it is, from the exhaust while driving, else from the bonnet. A tyre that bursts throws ten black bits.
* **Flames**: `flame.MOX`, its first part burns with nitro (grows 2/s, then flickers between 0.75 and 1; dies 4/s), its second pops at each change of gear from half the revs on (8/s up, 16/s down). An exhaust's two sizes are the most it is wide and its length; 0 = no flame. Added light, clear at the rim. `nitro.MOX` is not this flame but the bottle that marks a place to fill up.
  Ours, in the modern look only (`effects_jet`, setting "Exhaust flames"): a flame painted by the shader at the same places and at the same times, with light on what is near: like a real car's (the start value: short, blue at the root, orange tongues; at a change of gear only a small puff, and only from 75 % of the revs on), a long orange jet after the clip of N.I.C.E. 1, or an arcade racer's blue cone. "Original" = the model.
* **Where lamps and exhausts are**: behind the parts of a `.mox` (their number is the 7th in its head), 88 bytes each: `i32` kind (1 exhaust, 2 headlight, 3 tail and brake light, 4 reversing light, 5 left and 6 right indicator, 8 flashes, 9 a lamp that turns, 16 engine), `f32` two sizes and the share of a second that kind 8 is on, `i16` at +22 the part it sits on, colour b g r a at +16, `i32` flags, a 4x4 matrix at +24.
* **Ours**: soft edges, light and shadow on smoke in the modern look; a spark is one drawn-out dot instead of eight; the wheels of N.I.C.E. 2 cars leave the same traces, their places taken from the body's box.
* **Lamps** (`lensflare.ptx`, added light, turned to the eye, in the lamp's colour): they show by the cosine between the lamp's forward axis and the way to the eye, stand 1 m nearer to the eye than the lamp, and far away grow with the square root of the distance, paling as much. Tail lights: from the first size to the second with the brake; is the first 0, they glow only while braking. Headlights: always the first size (0 = off by day), the second while flashing. Reversing lights in reverse. Ours: the brake's glow rises in an eighth of a second; the zoom in the growth is assumed to be the picture's; no flashing. A lost car shows all indicators.
* **Lamps in the modern look** (`src/lamps.c`, `LOOK_LAMPS`), all ours; place, direction, colour and size come from the models, the original has only the glow. The glass lights up, headlights throw a beam with a cut upper edge on road, walls, cars, rain, spray and haze, tail lights, indicators and sirens colour what is near; wet ground mirrors them. The two headlights of a car count as one beam. The six nearest cars throw shadows by their headlights. At most 96 lamps at once, the nearest. On a dry day headlights reach 45 % less far, the other lamps light only what is right beside them, and there are no beams in the air: nobody sees it in the sun, and it saves 3 ms (3440x1440, eight cars). At night and in the rain nothing changes.

## Water: floating and sinking (src/water.c, `swim` in src/drive.c)

As in the original:

* A triangle of the ground with material mode 224 that touches the car's box tells it the level. The highest one counts, until all eight corners of the box are above it. So a tunnel below a lake stays dry.
* While the car's middle is h below the level (dm; the level swells by 2.5 sin(t / 2)), it is pulled with -9.81 (1 - h / 2) m/s² up to 2 dm, with (h - 2) / 4 up to 10 dm, with 2 below that.
* The seas of Miami and Hawaii end where the map ends, yet Miami's freighters sail up to 120 m beyond (paths in `miami.sni`): the original's nearer haze hides it. Ours, modern look: the sea goes on for 6 km (`sea_beyond` in src/draw_vulkan.c); only drawn, nothing can float there.
* It has 30 s of reserve; under water they run down, outside they come back at a quarter of the speed. Below 10 s the lift fades to -2 m/s²: the car floats for about 20 s and then goes down. Nothing fetches it out, the engine goes on.
* Each of the six sides whose middle is under water brakes with 0.25 of its speed (full from 1 m of depth on).
* Drops spring from the line where the surface cuts the hull: one per 16 / (speed along / 8 + 2 x speed up or down) dm and second. The camera stays 3 dm above the water. Dirt comes off from 2 dm of depth on.

Ours: on a slope (rivers) the new level replaces the old one. With crashes set to "strong" the car bobs up at once instead of diving for metres, rights itself, goes down after 6 to 12 s, sooner if it is battered, nose first;
the engine is dead meanwhile, and 2.5 s after it has gone under it is put back on the road, opponents too. At the bottom of a ford (Testcenter 15 and 31 have one, 1.2 m deep) it can crawl out. A splash with white water,
bubbles, rings, steam and a sound; loose things float (`loose_level`), heavy ones barely. Check: `tools/water.c`.

## Trees and posts that give way (src/fell.c)

In the original they stand fast forever, whatever hits them. Ours, only while crashes are "strong":

* A trunk up to 8 dm thick (posts, masts: 4 dm) and at least four times as high as that breaks if a car comes at 4.7 m/s per dm of thickness (1300 kg; heavier ones less). It costs the car speed as its wood is worth, and leaves a dent.
  The trunk falls the way it was hit, bounces, lies where the ground lets it, and is no obstacle any more. A new start puts all back.
* Thicker ones hold, but shake; leaves come down. Boats, buildings, scaffolds, fences never move. Lamp posts and railings belong to the mesh of the ground and stand fast.
* Loose things knock over others (`knock` in src/loose.c); in the original they go through each other.

Check: `tools/fell.c`.

## Dirt (src/effects.c, `car_ps` in src/modern.hlsl)

`Autos/<car>/textures_PC/dirt.ptx`, in 86 of the 90 cars, is laid out like the car's own picture. Its alpha says in which order it gets dirty, the arcs of the wipers stay clean. One number for each car, 0 .. 1.

As in the original: it grows with each wheel that throws up dust, by its slip x (dust + .01) x (1 - sqrt(dirt)) x 1e-4 a second; water and zones of kind 14 wash it off. Ours (`drive_wheel.dirty`, owner's wish): rolling on soft ground is enough, grass less than sand, earth and gravel, most of it after two minutes there, but never more than a quarter: patches and streaks, no car covered all over. A clean road, stone, wood and metal take it off again, half in two or three minutes at speed. Hawaii's beach (`RASSE_UB`) counts as sand though the game takes it for a road. Slides on tarmac no longer make a car dirty. A thin film at first that thickens;
rain washes slowly on hard ground; the glass and, without a picture of their own, the wheels get dirty too. Seen in the modern look only. Switch: `LOOK_DIRT`.

## Smoke, fire, sparks with light (src/effects.c, switch `LOOK_CRASH`)

Ours, the modern look only. Blows throw sparks, glass, and dust in the colour of the ground there. From 72 % of damage the engine steams, then smokes ever darker; when it is broken there is a flash and it burns for 45 s, unless it is under water. The smoke is drawn as balls of noise
that the sun lights from its side. Fires, flashes and showers of sparks are lamps too: up to eight of them light up road, cars and walls.

## Traffic gets hurt (src/wr2drive/traffic.c, src/main.c)

In the original traffic cars never change. Ours, only while crashes are "strong": each has a damage of its own after the rules for the players' cars, dents, broken windows and lamps. As their models have few corners, long edges are halved when they are read (`dents_split`).
A blow above 220 and the car stays where it is, with hazard lights; two such and it burns. Dents are creased at random for all cars.

## Wind, water, rain (src/weather.c, src/modern.hlsl, src/effects.c)

**The shore.** In Miami and Hawaii the game paints surf (picture `wellen`) and a turquoise bottom (`wasser1`, `wasser2`, `wasser3`, `See`) onto the ground itself, far up the slope and standing still. The original look keeps that.
The modern look (`LOOK_SURF`, ours, "Surf on beaches" in the graphics options; off = painted as before) lets the sand or rock beside it go on instead. The height of the sea is that of the water (mode 224) whose second layer is `wellen`.
Over it a wave runs up every 7 s, at each place at another time, higher in stronger wind; it leaves wet sand and threads of foam, and in front of it a line of foam comes in over the water (`swash`, `lace`, `shore_mix` in `modern.hlsl`; `shores` in `draw_vulkan.c`). It is only drawn: nothing gets wet or floats by it. No cost to be measured at 3440x1440.

In the original:

* **Rain** is a weather of its own (the fourth, number 3): 7000 lines, each with its own place, speed and length, in a box of 120 x 29 x 120 m around the eye; they fall and are drawn towards the eye with a third of the car's speed. Haze is about five times
  as dense, sun and shadows are off. Tyres on hard ground leave no marks and make no skid noise; they throw spray instead. **The grip is that of a dry road.** The game has no sound of rain.
* **Wind** moves only the bundles of leaves of the trees: a sine of time and place, always equally strong, without a direction. Water and grass know nothing of it.
* **Water** (mode 224) is the wave picture laid over itself three times, each moving at its own pace.

Ours, in the modern look only; the original look stays as it was, without rain:

* Rain is a choice of its own (dry, light, heavy) for each of the three lights, key N. It comes within seconds; the road takes a minute and a half to dry. As in the original it changes neither grip nor the computer drivers, unless "Wet, icy road" says so (below); no marks, no smoke and no skid noise on wet asphalt.
* **Weather that changes during a race** (rain "Changing", "Coming", "Clearing"; `weather_plan`; check: `tools/weather.c`). The original has one weather for a race: each is a folder with its own mesh and light. Ours: when it changes is reckoned at the start for every
  second of an hour, from one number and the time the race will take about (its length at 35 m/s), so a replay has the same weather; the number, the kind and the switch below stand in the replay (`film_start.weather`, bits 4 - 23; older replays: 0 = nobody said). "Coming": dry, rain after 25 to 45 % of the race, light first.
  "Clearing": the other way round after 20 to 35 %. "Changing": by lot, the first time after 20 to 45 %. Cloud comes up to 40 s before the rain, and takes sun and colours with it; the wind freshens. Key N changes it at any time.
* **"Wet, icy road": "Slippery"** (switch, off at the start = as in the original; `drive_holds`, `--wet 1`): a soaked road holds .75 of a dry one with road tyres (rain tyres: see "Set-up"), soft ground .85, less wet in proportion; in a puddle from 50 km/h on up to 45 % less again, on level road only. Under a roof it is dry. For the cars of N.I.C.E. it is the average of the four wheels.
  The computer drivers and the brake assist reckon with .75 and brake earlier; street traffic reckons with the grip of road tyres on the wet road (`traffic_wet`): it brakes earlier and holds less. Not in the career, whose goals are made for a dry road, and not in the original look, which shows no rain. Changed during a drive, the replay ends there.
* **One wind** for everything: a direction that turns slowly, a strength that rises with the rain, gusts that travel over the land. Trees, bushes, grass, waves, falling rain and spray follow it. Loose things and cars do not.
* **Water**: five waves that run with the wind, small ones from the game's own picture; lower where it is shallow, so that a pond stays calm. It mirrors the surroundings, swallows red first, foams at the shore and, in a strong wind, on the crests; drops make rings on it. It cannot be driven in.
* **Wet ground**: darker, mirrors sky, surroundings and lamps. Puddles stand where a pattern over the land says so (`weather_puddle`, the same sums as `puddle` in modern.hlsl: change both) and only on flat ground. What has a roof stays dry: a view from above, 240 m wide, says what lies under the sky.
* **Water of N.I.C.E. 2** is the ground picture `CAUSTIC` (Austral1, Austral2, Hawaii2, Hawaii3), left out by its ray to the ground: cars drive on the bottom; here they do so with the damage option "Original" only, else they float, sink and are fetched out as in the other sceneries (ours). The modern look draws the flat faces as water with World Racing 2's `wasserbump` (`lake` in `draw_vulkan.c`, `LAKE` in `modern.hlsl`); falls of water and the original look keep the picture. N.I.C.E. 2's physics lets each wheel in the air fall 1.8 times as fast; the lift takes that into account.
* **Water of N.I.C.E. 1** (ours): only Malta has any, a strip in the picture of its houses (rows from .9 of its height, a painted bank from about .975 on). `bay` in `n2track.c` gives those faces a picture named `CAUSTIC~` + name, so everything of the line above holds for them too; the ground under open water goes 4 m down; `bank` in `modern.hlsl` leaves the painted bank dry. The original look keeps the picture.
* **Ground under the houses of N.I.C.E. 1** (ours): that game has land at height 0 only and houses beside a raised road stand in the air. `highland` in `nice1/n1track.c` lifts the land near a road to the lowest foot of the walls there, never above a foot or a road, fills pits of one cell, and puts a wall under what still hangs.
* **Driving through a puddle** throws a sheet of water to both sides, the harder the faster, makes rings in the puddle and a splash to be heard. Behind each car hangs a plume of spray.
* **Under a roof** (tunnels, bridges) the ground's faint sheen of the sky at flat angles goes away, and spray, smoke and dust get only .15 of the sky's light. On N.I.C.E. tracks the picture from above that tells it is drawn in dry weather as well.
* **Drops on the glass** (switch "Lens drops", key B): they stick until the pull is stronger than what holds them, then run, swallow others and leave small ones behind. Weight pulls down, the air stream up and outwards, braking, throttle and bends to where they would push. Spray that reaches the eye lands there too; under a roof none come. In heavy rain about 400 of them lie there while one stands, about 80 at 100 km/h and above: the air stream dries them, faster with the square of the speed.
* The sounds of rain, wet tyres and splashes are made by the program (`make_water` in noise.c).

## Set-up
World Racing 2 has none. N.I.C.E. 2 has one (F12, in training and in the pits; driver words +0x58, +0x5a, +0x5c, used by 0x4253c0): each of the first two from -2 to 2 with n =
* dampers x (1 + 0.4 n) and springs x (1 + 0.25 n), both with one slider; all ratios / (1 + 0.125 n); tyres for a dry or a wet road, the wrong ones hold 0.7. At the start all drivers have those for the weather.

Ours (`src/setup.c`; check: `tools/setup.c`; tests: `--tune gears:springs:dampers:bars:lock:brakes:tyres`): from -5 to 5 with the same ends, for the cars of all games:
* gears, springs (+-50 %) and dampers (+-80 %), these two apart. Only World Racing 2's physics knows the rest: the bars against leaning (+-90 %), how much of the torque goes to the wheel that bears more
  (`lock`, +-0.6 within 0 .. 1), and up to 30 % of the braking moved to the front or the rear (`brakes_front`, the one number in `physics.c` that is ours; 0 = as in the original). N.I.C.E. 2's physics brakes the car as a whole.
* **Tyres** count only while "Wet, icy road" is "Slippery". Rain tyres hold .92 on a dry road and .83 on a soaked one (road tyres 1 and .75), on soft ground 1 and .93 (1 and .85), and lose 20 % in a puddle instead of 45 %. "By weather" (the start value,
  also that of all opponents) = rain tyres if the road is more than half wet at the start or whenever the car is in the pits.
* The set-up is kept for each car in `openwr2ce-setups.txt` and counts from the next start on. The career drives its cars as built; the opponents too. Best laps and ghosts with a set-up of one's own are kept apart (an `s` in the file's name).
* Snow tyres are ours, N.I.C.E. 2 puts its wet ones on for snow too. "By weather" takes them when it snows. Hard ground dry / soaked / under snow: road 1 / .75 / .50, rain .92 / .83 / .58, snow .88 / .79 / .72; soft ground 1 / .85 / .55, 1 / .93 / .62, 1 / .92 / .78 (`tyres_hold`, `tyres_for`).
* One can see which are on (modern look; `tread` in `src/modern.hlsl`, painted onto the tyre by angle and width, for every car's wheels): road = slick, rain = grooves around it and a V, snow = blocks with fine cuts and snow in them.
* In a replay it stands above bit 0 of `there`; 0 there = from before there were set-ups: all cars on road tyres.
* Measured on level ground (Zonda, WR2's physics): gears -5 / 0 / 5: 0 - 100 in 2.97 / 3.23 / 3.25 s, top 262 / 316 / 314 km/h. Brakes at either end: 44 to 47 m instead of 40 m from 150 km/h: as built it stops shortest.


## Fog, grass and full trees on the old tracks (src/weather.c, src/n2grass.c, src/n2trees.c)
* **Fog** of N.I.C.E. 2 (0x42ec60, 0x40b1a9): only light, the grip stays dry; what is left of a thing = (1 - (distance - 15) x 0.0008)^3 in its units, half at 27 m, nothing beyond 126 m; the whole sky is grey. Ours: a weather for every scenery (`WEATHER_FOG`, menu "Weather", modern look), exp(-d / 39.5 m), so that far things fade instead of ending; the beams of headlights fade there and back. The careers of N.I.C.E. 2 use it where the original has fog.
* **Grass** (ours; both older games have none): tufts where the ground's picture is one of grass, leaves or grassy rock and its texel there is green to straw, in the picture's colour; not on steep ground, not where another surface lies over it (N.I.C.E. 1's meadows run on below its roads). Short on Deutschl, Belgien, AustKang. Switch "Grass".
* **Shadows of flat plants** (ours, modern look): a flat plant turns to the eye, so its shadow wandered and shrank to a line when one drove by. For the shadow it faces the sun now: in the shadow maps, and for rays as a second instance that only the sun's rays meet (`SHADES`). The plant itself is lit from beyond that second one, else it would shade itself.
* **Sea round the coasts** (ours, `src/n2sea.c`; `draw_view.scenic`, menu Graphics "Water, cows and crowds", `--extra 23 1` = off; modern look only): the land of Korse1 to 3 and Hawaii1 to 3 is a strip along the road that ends in the air. Water now lies round it, 6 km far, at a height set for each track (`g_coast`): under Corsica's lowest road or at the foot of its viaducts, at Hawaii at the edge of the sand. Rock (the track's own picture `FELS`) grows from every free edge of the land down below the water; not from houses, bridges and tunnels. Hawaii's painted strip of water (picture `MAUER`, its top rows) is left out then. A valley or tunnel lower than the sea has the water below it. For the eye alone: the ground cars drive on is as before, so replays and races between computers do not depend on it, and who falls off is put back as before. Rock that would reach into the room above a road is left out (`in_the_way`): it had closed the mouths of a tunnel on each Hawaii track. All of the painted strip goes, tilted pieces too.
* **Rivers, ice and falls** (ours, `src/n2river.c`, same switch): the water of N.I.C.E. 2 is a strip at the top of the picture `MAUER` (v 0 to .16, u .15 to .85 = bank, water, bank), always lengthwise along v. So two corners of a face with the same v lie across the stream; joined over all faces they are its rungs, and the water goes from rung to rung downhill, or, where all is level, as the picture lies. New triangles on the same places carry the way along the stream, the speed and the direction; the painted face stays below, its picture says where the banks are (blue less red). Austria 1, 3 and 4 have an ice cold river with drifting plates, Egypt 2 and 3 slow murky canals, Germany 3 a lake. Austria's lake and its two falls (Austria 1 and 3) are frozen. No sound of its own (owner's word). For the eye alone.
* **Valley below the dam** (ours, `src/n2valley.c`, same switch): beside Austria 1's ice lake the road runs over a dam, and on its other side the land ended in the air. A valley with mountains lies there now: heights over a grid, with the track's own pictures `BERG1` and, as rows of forest, `TANNE`. Near the game's own land it stays below it and rises from it slowly, so nothing of it comes near the road. The dam is found by its concrete; on the mirrored ways x is turned round.
* **Lamps in the tunnels** (ours, `night_lens` in `src/night.c`; menu "Tunnel lights", `--extra 21 1` = off; modern look only): under the roofs of the tunnels of Korse1 to 3, Austria1 to 4, Hawaii1 to 3, Arizona1 to 3 and Kanada3 hang boxes, alone or in pairs, that the game never lights. Their under side is the glass, known by its place in the picture (`MOBEL` 148 98 to 156 100 of 256, `ASPHALT` 126 156 to 128 164, 126 238 to 128 246 and, in Arizona, 124 138 to 124 148) or by its material of one colour (`#efcf`, `#ff90`). The glass shines and lights what is around it, by day and by night, in the colour it has there. Egypt's temple, the bridges of Germany and the rock gates of Austral2 have no lamps. The street lamps in the town of Kanada1 (`LEINKRAM` 236 10 to 242 38) burn by night ("City lights").
* **Cows and bystanders** (ours, `src/n2folk.c`; the same switch): the flat cows `kuh2d` and `&aust_rind` become World Racing 2's `Kuhl1`, as high as they were. That game has no people who stand by a road, only five flat pictures of people with a flag, from the hips up (`Zus_f1` to `Zus_f5` of Hockenheim: Japan, America, Germany, Mexico, Australia). So the bystanders `zusch...` stay, and one with a flag stands behind each group of at least two; at home most flags are the land's own.
* **Grass on very wide meadows** (`src/n2grass.c`): N.I.C.E. 1's ground goes on to the horizon under the whole map. Where the meadows would need more than 2.5 million tufts (N.I.C.E. 1's green tracks, Austria 4), grass grows only where it is seen from the track: as thick as can be up to 20 m beside it, thinner further out, none beyond 120 m. Before, the number ran out and part of the lap had none.
* **Rain on soft ground** (`wet_at`): what the older games' own table calls soft (`wr2_surface.marks` 2: grass, sand, earth) takes the rain in like World Racing 2's meadows: hardly a film, few puddles. It used to shine like a road, so that meadows looked like a lake.
* **Full trees** (ours): the flat plant is replaced by one of World Racing 2's trees of similar growth, scaled to the plant's height and width, its leaves tinted by the ratio of the two pictures' mean colours. Firs and trees painted with snow, which that game has not, are built from pieces of their own picture around the trunk. Palms, bushes, cacti and people stay flat; what a car hits stays the same. Switch "Full trees"; the original look has the flat ones.

## Snow (src/weather.c, src/modern.hlsl)
N.I.C.E. 2 has snow as a weather (0x485724 = 2; 256 flakes, 5 to 17.6 units deep a second x 10, haze 2.7 times as dense as in rain, light as by day without gloss, the grip of rain) but keeps its ground green; none in Austral, Egypt, Hawaii, Arizona, AustKang (0x407240). World Racing 2 has none. Built on that, all ours:
* A sixth choice of "Rain" (key N, `--rain 6`), never by lot; the careers of the older games use it where they had snow. Only in the modern look. In a course the fourth value says how much of what falls and lies is snow, so it turns into rain and back over seconds.
* Flakes sink and tumble with the wind and are drawn out by the car's speed; none under a roof. A few land on the glass ("Lens drops"), melt within three seconds, sooner at speed, and leave a small drop.
* White lies on what faces up: ground, roofs, crowns, flat pictures of plants (told by their green), grass. Roads are worn through in places; every wheel leaves its track. Mirrors and reflections show it too.
* The wind drives snow in below what is narrow or stands on posts (palms, towers, signs: `in_snow` in modern.hlsl looks 2.4 and 4.6 m around); under bridges and in tunnels the ground stays bare. Grass beside the road is not worn through as the road is.
* Where puddles stand in rain there is ice (`weather_ice`, `ice` in `modern.hlsl`: keep both alike): 25 % less grip with snow tyres, 40 % with others. Computer drivers reckon with 8 % less than their tyres hold.
* Snow on plants goes by the place in their picture, not in the world: flat plants and bunches of leaves turn to the eye. Ice is uneven but stands still.
* Cars: the wheels throw snow onto the back and the lower sides (`effects_snowed`), most of it after a minute or so; it melts when none lies any more, sooner in rain, and a car wash takes it off. Covered ground makes a car a tenth as dirty. On the tracks of the older games snow sticks also without snow in the weather, where the ground's picture is white (`drive_wheel.snow`: SCHNEE, HALT_EIS, ground_schweiz, ground_ice), twice as fast as such stretches are short; beyond them it melts. With the switch for dirt.

## The steady picture and motion blur (src/modern.hlsl, `draw_moves`, `remember_frame`)

Ours, in the modern look only; the original has neither. `LOOK_STEADY` and `LOOK_BLUR` in `draw.h`.

* **Motion of each pixel** since the last frame, with its distance now and then: everything that stands still from its depth and the two views, things that drive from where they were (`draw_thing.id`: the same number in every frame; 0 = stands still). Grass and trees in the wind and what is knocked over have no motion of their own.
* **Steady picture**: every frame is moved by another part of a pixel (64 places) and added to up to 16 before it. What no neighbour looks like, and what was hidden a frame ago (told by the distance), is left out. A fast pixel takes more of the new frame. Then a little sharpness comes back. A jump of more than 10 m, a sharp turn or another size begins anew.
* **Smaller frames** (menu "Resolution", `--inner 40..100`, `inner=` in the ini): the modern look can be reckoned in 77, 67 or 50 % of the width and height; dials, menu, motion blur and the last step stay in the full size. `steady_cs` puts the
  full picture together: each frame has its points elsewhere (the shift, 64 places), what lies near a pixel counts by its distance (`sure`), up to 24 frames. Pictures are looked at as finely as in the full size (`mipLodBias`), `crisp` sharpens a
  little more. Needs `LOOK_STEADY`, without it the full size is taken. 3440x1440, eight cars, rain: 26.3 ms full, 19.6 / 17.0 / 13.5 ms.
* **Switches** (menu "Graphics", `--off <LOOK_ bits>`, `off=` in the ini): car lamps, grass, fine textures with relief, smoke and fire.
* **Motion blur** (menu "Motion blur", `--blur 0|1|2`): the shutter is open for 0, 5 or 10 ms, whatever the frame rate. Smoke, rain and glass move with what is behind them. Dials and menu stay sharp.
* A picture without a window draws up to 24 frames before it, so that it looks like one while driving.

## Finer pictures, relief, natural colours (src/fine.hlsl, src/modern.hlsl)

All ours, the modern look only. The game's pictures are coarse: walls 10 to 20 points a metre, ground 25 to 80, rock 15, all of a scenery together 16 MB.

* **Finer** (`LOOK_FINE`): while a scenery is loaded the card makes its pictures of 16 to 512 points 4 times as fine (up to 256 a side) or twice (`make_finer`): the old points weighed in an oval along the edge, edges made steep again, grain where the
  picture is rough and has no clear edge. Then what is off from the old point's mean is taken back, so the colours stay; from the old size down the old sizes are used, so from afar nothing changes. Nothing is written to the disk. About 0.8 to 1 GB
  on the card, at most an eighth of its memory; what has no room stays coarse. Not done on a processor that plays graphics card.
* Close up three layers of grain (3 cm, 1.4 cm, 6 mm) that no picture has. Pictures spread over more than about 11 m (rock) get their own structure once more, 7 times as fine.
* Ground pictures are laid on along one direction; on walls that run along it the original shows streaks. There the picture comes from the side (`placed`).
* **Relief** (`LOOK_RELIEF`): up to 30 m, on ground, rock and walls, not on roads: what is bright stands out by up to 5 cm and moves against what lies deep.
* **Natural colours** (`LOOK_NATURAL`): the green of leaves, grass and flat trees is pulled towards that of real leaves (some red and blue in it, darker); what is yellow, red, brown or grey stays. The whole picture is a little less colourful.

Cost at 3440x1440: 1 ms.

## Ray tracing (src/rays.hlsl, `ray_trees`, `ray_scene`, `draw_rays`)

Ours, in the modern look only; the original has nothing like it. `LOOK_RAY_SHADOWS`, `LOOK_RAY_LIGHT`, `LOOK_RAY_MIRROR` in `draw.h`; menu "Ray tracing" (off, light and shadows, full), `--rays 0|1|2`. Needs a card with `VK_KHR_ray_query`; without it (or with `OPENWR2CE_NO_RAYS` set) everything else is drawn as before.

* **What the rays see**: one tree of triangles for the solid ground, one for water and what is seen through, one for each kind of object (its nearest form), and for each car one per hinged part, glass apart. A dented car's trees are made anew. A tree of all these is built in every frame. Bunches of leaves turn to whoever looks, so for rays each stands there twice, crosswise. Trees lean in the wind as a whole. The arrows and the ideal line are not of this world and are left out. Grass is left out too.
* **Shadows**: one ray per pixel to a spot on the sun's disc (a little wider than the real one, much wider under rain cloud), gathered over up to 14 frames, smoothed over neighbours only where there is half shadow. Leaves, haze and what lies beyond 650 m keep the shadow maps.
* **Light**: one ray for four pixels anywhere into the half room before the surface; what it meets is lit by the sun (with a shadow ray of its own) and the sky. Up to 32 frames, then two rounds over neighbours in the same plane. It takes the place of the light painted into the ground's corners.
* **Mirrors**: one ray per pixel for paint, glass, lamps and wheels up to 120 m, windows of houses, water and puddles. Water and puddles take what is in the picture first and ask a ray for the rest.
* A car's corners must be given by the address of the first one: with `firstVertex` alone the driver tried here built the tree from wrong corners, without a word from the validation layer.
* Cost on a Radeon RX 9070 XT, eight cars, one of them close before the eye: 1920x1080 8.4 ms without, 14.1 full; 3440x1440 13.1 ms without, 15.1 shadows alone, 15.8 light alone, about 18 both, 22 full.

## Night (src/night.c, `LOOK_NIGHT`, `starlight`, `window_light`)

Ours, in the modern look only; the original has morning, day and evening. Light "Night" in the menu, key V, `--weather 4`. It takes the files of the day; the original look shows that day unchanged.

* **Moon** (full): stands where the scenery's sun stands, so that the shadows painted into the ground stay right. Brighter than a real one, or nobody could drive by it. What was painted into the ground keeps about 7 % of its light, bluish.
* **Stars**: on the six sides of a cube that is turned as the sky is at 23 h, 42 degrees north (`night_sky`), many faint and few bright, more of them in the milky way. Clouds and rain hide them.
* **Lamps of the scenery**: the game says only where the traffic lights are (light records of the .qad). All others are found in the mesh by the name of their picture (table `RULE`); colour, reach and opening are our choice. The nearest 56 light something up, those within 900 m glow. What is knocked over goes out. They throw no shadows.
* **Windows**: materials of mode 112 say in their picture's alpha where the glass is. Pieces that hang together are one window (`night_windows`); a third of them is lit, chosen by their place in the world, and mirrors show the same ones. Egypt and the test centre have none.
* **High beam**: at night the player's car has it, 270 m instead of 90; it is dipped by itself while an opponent or somebody of the traffic is ahead within 160 m. Other cars always drive dipped.
* Cost at 3440x1440: Miami 7.5 to 11.2 ms without rays, 13.2 to 17.1 ms with full rays; Italy the same as by day.

## Controls (src/controls.c, src/feel.c)
The original: dead zone 10 %, keys reach full lock within an eighth of a second at any speed; pad and keys are squared, a joystick is s^1.2, a steering wheel
(.3 s + .6 s |s|) / (1 + (v / 30 m/s)^2) without any help. Gas and brake are squared. A gamepad's heavy motor follows bumps and hits (dies away by 1.5 a second), the light one the
tyres' slip (2 a second). A wheel gets the front tyres' aligning force through the curve of the tyres (t^0.3, less beyond the grip), minus .1 x the yaw rate, and a sine of 10 Hz for bumps.
Ours: everything can be bound anew for keys (two sets), gamepad and wheel, kept in openwr2ce.ini (a key = its scancode; 0x1000 | button, 0x2000 | axis << 2 | whole range << 1 | lower end, 0x3000 | hat << 4 | bit).
Keys (Options, Aids, steering; check: `tools/steer.c`): "Original" as above; "Medium", the start value: as quick at low speed, at 200 km/h a third of a second, and evenly, so that a tap counts at once but throws the car less far; "Gentle": much slower the faster the car goes, a tap does next to nothing. Gamepad ("Pad stick: Original"), steering wheel ("Wheel steering: Original") and pedals follow the rules above, gas and brake at once too; `tools/steer.c` holds them against it with SDL's virtual devices. Ours: "Medium" and "Fine" for the stick; "Helped" for a wheel: the front wheels turn only as far as the tyres hold and the car helps in a slide. N.I.C.E. 2's cars use that game's own curve; how fast its keys turned the wheel is not known.
With gamepad and wheel both connected the one moved last steers (stick beyond a quarter, wheel by 13 degrees); the wheel is only pulled while it steers.
Rumble also reaches the triggers (sliding under the brake, spinning under gas); the wheel gets a force that grows with the front tyres' angle, is greatest at 5 degrees and falls when they slide.

## Gears by hand (`wr2_phys_shift`, `hand` in drive_wr2.c)
The original: two switches, the gearbox and "the brake becomes reverse". By hand the engine's part of `gearbox()` stays the same, only the choice of the gear is left out. A change cuts the drive for a quarter of a second,
not so into first from below or among first, neutral and reverse downwards; lost gears are skipped. Nothing is refused. Ours: a gear that would turn the engine 8 % over its limit, and reverse above walking pace, do not go in.
N.I.C.E. 2's cars: that game's own rule (gear at 0x220, clutch 0, cut .5; not while its launch control holds), with the same two limits.

## Aids, horn, lamps (`aid` in drive_wr2.c, `wr2_rival_aid`, `driver` in src/main.c)

* Brake assist, as in the original: the computer's look ahead at the player's place. First level: no more gas than it would give; second: also .95 of its brake. Steering is left alone. Ours: only on the road and the right way round.
* Traction control (`traction` in physics.c): less gas while the driven wheels spin, from .8 of the most grip on; not with nitro, not with all wheels driven. The player's can be switched off, the computer drivers always have it.
* "All wheels driven" is the original's Arcade Plus: from the second gear on (and in the first after it, above 2.5 m/s) all wheels are driven. The original starts with it on, so does this.
* Horn (`Sounds/fz_hup2`, heard 30 m, .8) and headlights while held; indicators and warning lights on and off with the same key. Nobody answers them, in the original neither. A replay shows them.
  Which bit is left and which right in the original is a guess. How much brighter flashing headlights are is ours.

## Views (src/camera.c)
The original (one key goes round): bumper, chase 1, chase 2, driver, bonnet; looking back is held. Places in WR2.ds, `_3DCarsDB`, dm from the car: `CockpitKameraXpos` / `Hoehe` / `Entfernung`, `MhaubenKameraHoehe` / `Entfernung`,
`InnenKameraHoehe` (that is the bumper, above the front axle), `VerfolgerKameraEntfernung` / `Hoehe`. About half of the cars have no driver's place (all 0): there it comes from the windows, .62 of their height, 11 dm behind the front end of
the glass, and no place may be higher than .68 of the windows. Zoom .9, for the driver .7 (= wider). At speed and with nitro the picture widens by up to a quarter.
Lens: half the picture's height / distance = .75 / zoom (driver .47 / zoom), so 80 degrees from top to bottom; the width follows the screen. Chase: the car draws the camera on a rope of 25 dm, only its direction trails; distance x 1.25 and height x 1.35 for the second one, .15 and .22 rad down.
Built that way (`roped`; Options, Display, "Camera: Original"), with ours: it keeps out of ground, walls and water, looking back is from the same height, places for N.I.C.E.'s cars. "Calm" is ours: far and near stand further away with a narrower lens, follow a little behind and look into a drift; the driver's head holds half against nodding and rolling and looks slightly into the bend; right stick or mouse look around.
"Calm" widens the picture with speed only in the modern look. The near plane is 1.2 dm there, 2 dm in the original look.

## Replays (src/film.c, `film_play` in src/main.c)
The original writes down where everything was, ten times a second, half an hour at most (`ReplayRec`, `Replays/Replay<n>.rpy`), and shows it with cameras at the nodes of the track, 16 dm up, left, right or on
the middle, one of three by the node's number. Its files are not read.
Ours: what the driver did in each of the 60 steps a second (10 bytes: steering, pedal, buttons, arcade slider, strength, damage, one byte to check where all cars were, aids and signals), and what the drive began with. A replay reckons the whole
drive again, so every view, every car and slow motion have the full precision, dents, smoke and traffic included; a minute takes .1 to 1.1 s to reckon, winding back begins at the start.
This asks that a drive gives the same result each time: the traffic throws its dice anew from the scenery's name at each start, and nothing may depend on time, on an address or on what an earlier drive has left behind.
If a saved replay goes another way (another version of the program, a changed car file), the line at the foot says so. A race of the career is kept with its rules, so it starts and ends as it did. Files of versions 1 and 2 are refused: the cars had no traction control then. Changing nitro in the middle of a drive ends the recording, as no step can say that.
File: "WR2F", version, size of the start, the start (`film_start`), number of steps, the steps.
Television (`camera_tv`): looks for a place ahead of the car, whatever way it takes, from which ground, objects and leaves (`fell_leaves`) leave the car in sight; a new one when the car is hidden for .4 s or far past.
Test: `--pilot 60 --again <file>` writes the drive down and reckons it again, `--replay <file> --film <s>` plays a file; both print "as recorded" or "NOT as recorded".

## The ghost car (src/film.c, `ghosts` in src/main.c)
Ours, the original has none. The best lap on a closed track is kept for each scenery, track, car, arcade slider and with or without nitro, 20 places a second, 28 bytes each: place, two axes, steering, turn of the wheels ("WR2G", version, time, number).
It drives along as a pale see-through car that nothing touches, gone when it is close to the eye; the time beside the clock is how far one is behind it (red) or ahead (green). Options, Display: off, when alone (start value), always.
Modern look only; in the original look there is only the time.

### Gap to the best lap, thirds of a lap (`ghosts`, `third` in src/main.c)
Ours. The gap is shown with opponents and without the ghost car too (Options, Display, "Gap to best lap"; `--gap 0`). It is reckoned in every step, for the search goes on from the last place found.
At each third of the lap: its time for 4 s, below it what this third alone won or lost = gap now less gap at the third before; the last one from the two lap times. Without a best lap only the time. Shown only: it never reaches the drive. Not on ways of gates, not in replays.

## Photo mode (src/photo.c, `photo_open`, `photo_view` in src/main.c)
Ours. F8 or the pause, in a drive or a replay: the world stands still, a free camera that ground and walls stop. Left and right choose zoom, blur, focus, light, tilt; up and down change them.
Blur = `lens_cs`: 64 looks per frame on the disc a lens of this width makes of a point, added up over the frames; what is sharp and near does not run into what is behind it. Only in the modern look. The picture goes to `pictures` as PNG (BMP where SDL is older than 3.4), without the text.
Tests: `--photo <lens dm> <tan of half the height's angle, 0 = as is> <focus dm, 0 = car>`.

## Eyes that adapt (`eyes_cs`, `LOOK_EYES`)
Ours. The picture's mean brightness (log2, from bloom's fifth step) against a threshold: -4 by day, -4.8 under rain, -7 by night. Only what is darker is made brighter, by .8 of what it lacks, at most 1.1 stops; open scenery stays as it was, so night stays night.
Going dark takes about a second, going bright half of it: a tunnel's exit dazzles for a moment. Measured: Italien 1 open x 1.00, its tunnel x 1.8 to 2.1, by night x 1.46.

The page Records (ours) reads the fastest lap on each track out of these files; Enter drives there again with the same car.

## Computer drivers

`src/wr2drive/rival.c`, after the original's rules and numbers, read in its code; not compared number by number. A car finds its place on the track; looks ahead point by point for as long as it
would need to stop, and gets from each bend's radius, slope and bank the speed there and how hard to brake; steers to the ideal line, with the tyres' slip and the turn of the road added
beforehand; and a strength from 0.4 to 1 scales the grip it reckons with. After 5 s without 10 m of progress or without the ground it is put back on the ideal line; for 4 s it then touches no one and blinks.
The grid: the first car 12 m before the line, on the right, each next one 4 m behind, 2.5 m to right and left in turn.

Our own:

* Opponents have the player's grip, not 1.2 times it, and reckon with that. They have the full slipstream, not half of it. The rubber band is off. The original's grip, half slipstream and rubber band come with the strength "as in the original".
* "Opponents adapt: In the race" in the Extras (off at the start; "Race to race": see "The career") gives the opponents the rubber band alone, by the rule of the game a track comes from. World Racing 2 (0x4efaa0): with d = metres of the race between the two, less 25 for each car between them, a driver behind the player gets d^2 / 15000 stronger, up to 1, one ahead as much weaker, down to 0.2 below its own strength and never below 0.4, changing by 0.05 a second at most; on the player's last 500 m nobody gets stronger than its own. N.I.C.E. 2 (its option "opponents wait", 0x427520, read after opennice): only while the player is the very last and the next car is more than 600 m ahead, no opponent plans to go faster than 200 km/h, evenly down to 40 km/h at 1500 m. Ours: N.I.C.E. 1's tracks have N.I.C.E. 2's rule too; it is there in laps and knock-out races, also in the careers, not between computers.
* Getting past others is simpler: each car ahead takes a strip of the road, the driver keeps to the nearest free place, else behind.
* The opponents are the cars closest to the player's in 0-100 time and top speed. They start when the player does.
* On tracks of TracksDB's `TrackType` 4 (off the road: Italy and Hawaii 15, 16, 31, 32, test centre 16, 31, 32) only off-road cars (RaceClass 4) are chosen, whatever the player drives: road cars do not get up the rock steps. The career keeps its own choice.
  `TrackType`: 1 road, 3 partly unpaved, 4 off the road; 2 stands at four tracks only (Egypt 9 and 25, Hawaii 14 and 30), its meaning is unknown.
* The ideal line and the border for overtaking go around things of 300 kg and more that do not give way (`around_things` in src/drive.c): on six ways of Egypt three parked buses of 8.5 t stand up to 0.9 m in the way of a car on the line.
  Tracks without an ideal line in the file (off the road) take the middle; there it keeps 1.5 m from the borders, which leave out trees and rocks.
* Islands in the road are passed on the side where the ideal line passes them, and looked for further ahead (3 s and 2 m). By where the car was at that moment it turned back in front of the island.
* Over a long jump the points of the track hang in the air. Who falls short of it is put down behind the gap, the player's reset too. Hawaii 1 asks for about 175 km/h at the ramp, more than some cars reach at all.
  Tracks 17 to 32 are 1 to 16 the other way round, in the original's table too; there some jumps go up (Egypt 25, 32) and no car makes them.
* Who is put back at the same place again comes down 20 m further, then 40 m and so on.

## Showing the way (src/guide.c)

After the original's rules. In the options: arrows off / arcade (light arrows in the scenery) / classic (a picture at the top), map, ideal line. `tools/guide.c` checks it on all tracks.

* Bends: the radius at a point is that of the circle through it and the points two before and after, smoothed twice. A bend is where the curve is tightest: at most 350 m, turning by about 11 degrees or more.
* Its kind, 1 to 3 = wide to tight: by the root of the radius of the mean curvature (of this one and the track file's), limits at about 120 and 22 m.
  Double bend: the next one turns the other way, both under 100 m, less than 40 m and 1.5 radii apart.
* Colour: how fast one is for what lies ahead (green, yellow = just right, red), looking ahead as the computer drivers do, with a reaction time of 0.6 s.
* Classic arrow: `stdstuff/Pfeile.ptx`, 128 x 60 a tile (wide, medium, tight, turn round, double bend, fork, jump), mirrored to the left. It shows when the bend is within what is looked ahead plus a second's way, 100 m at least.
  Wrong way = red "turn round", whatever the option says.
* Light arrows: `stdstuff/Leuchtpfeil.MOX`, added light, 2.5 m above the board's place, a wave a second runs along them. Light blue; for bends of at most 100 m they take the colour of the speed when near.
  Those of the next bend, and of the one after if it starts within 60 degrees of where this one ends; seen up to 1536 m. Of a bend that begins in a tunnel they stand 1.5 m to the side they are seen from, off the wall.
* Map: 128 x 128 pixels at the top right, the car in the middle and looking up, 3.6 m a pixel: streets of the traffic net grey, track white with a black shadow, start line, the next gates (a pointer at the edge
  if farther away), dots for traffic, opponents and the own car; icons from `stdstuff/Font1_big.ptx`. Of tracks of more than 520 points only 260 ahead and behind, fading.
* Ideal line: `stdstuff/IDEALOBP.MOX` on the next 48 points.

Ours:

* **Ideal line in colours** (`guide_strip`; options, Display: off / where to brake / full, coloured / original = the markers above). A strip of arrowheads on the road, 1.2 m wide, up to 5 s ahead (80 to 260 m). Its colour compares the speed now
  with the fastest one from which every bend ahead can still be reached at its own speed, braking with nine tenths of the grip the car has (so it comes earlier in the wet where the grip counts): green, yellow within a tenth, red above. "Where to brake" hides what is green. It is drawn in both looks, not in a photo.
* **Way back to the track** (`guide_off`; a switch, on at the start): from 8 m beside the road until 2 m, in races of laps, the distance and an arrow to the ideal line 20 m further on. The place in a race follows the track from where the car left it, as in the original, which has no checkpoints there:
  who comes back at another part of it, more than 100 m along the track away, is not counted there. Then the line says so. The check drives 40 times straight across the map on each track: the place either follows or the message comes.
* The original shows the ideal line in one game mode only, we in every drive on a track. Arrows, map and line are there when just driving about too; they follow the chosen track.
* The jump tile blinks red, half a second on, half off, in the zones of kind 9, as in the original; here only if arrows are on. The fork tile is never shown, in the original neither.
* The ways of gates across country have no arrows and no track on the map.
* For N.I.C.E. 2 cars the look-ahead takes the grip their physics reports, which is 1 g throughout.

## The menu

`FrontEnd/runtime.fxp` is the script of all pages, in plain text: `Dialog`, `Image`, `Text`, `Box`, `Slider` with place, size, colour (texts: 128 = white), bitmap, letter scale, alignment
(0 left or top, 1 middle, 2 right or bottom) and `UID(table:column:row)`, a cell of `WR2.ds`; plus small scripts. The sheet is 848 x 480; places of 100000 and more = put aside.
`Bitmap <name>` with `Pfad( ".\\TrackMaps\\Italy01.tga" )` names a picture below `FrontEnd/Daten`.

* Pictures: `.tga`, not packed, 24 or 32 bits, or 8 bits = how solid a white picture is; bottom line first.
* `Daten/Fonts/Font28.tga`: 224 letters of 32 x 28, one below the other, from the space on in Windows-1252.
* `Texte` in `WR2.ds`: row = number of the text, a column for each language; "---leer---" = not translated. `WR2-Configs/Language/Language.wr2`: the last number is the language: 1 English, 3 German, 4 French, 5 Spanish, 6 Italian (read off the menu's script; `src/wr2front.c`, `src/wr2rest.c`).
* `TracksDB`: `SceneryID` (1 Italy, 2 Egypt, 3 Hawaii, 4 Miami, 5 test centre, 6 Hockenheim), `TrackNo` = number of the `.trk`, `mDistance`, `Direction` (1 clockwise, 2 against it), `TrackMaps` = name of the bitmap, `FlagWaypoint` 1 = no closed track.
  17 to 32 are 1 to 16 the other way round. `CarsDB` with `MotorenDB` has what the page of a car shows; some numbers are texts ("5.461").

* The car in 3D: an `Image` of 480 x 380 at (60, 99) into which the engine draws (`ExecEngine` with `InitViewer`, `LoadCar`, `SpinOff`, `ExitViewer`).

* Sounds: `FrontEnd/Daten/Sfx`, plain .wav. The script plays `Click` when a page opens and `SelectMain` when a game is loaded; `StartRace` is there, but no script plays it. Ours: `src/sound.c`, `StartRace` when the race is chosen.
  The game's music: see Music.

The car in our menu (`src/stage.hlsl`, `draw_stage`) is our own: smaller, so that the car's figures stay beside it; a dark room with lamps; it turns once in 18 seconds; its colours are the paints in the car's folder.

`src/wr2front.c` reads the tables, `src/menu.c` has the pages at the script's places. Our own: fewer pages, put together from the original's; how wide a letter is, is taken from its picture (the original's
spacing was not looked up); long texts get narrower; what a wide window shows beside the sheet is its mirror image; behind the pause the race shows through; "Light" (morning, day, evening = V1, V2, V3, named
by their colours: the game's own words for its weathers are not tied to a folder in its data), "Driving" and "Graphics" are our words, in English only.

**The filter of the car and the track page.** The original has three signs below the head of the list (`Navigation/Filter1..3.tga` at 574, 598, 622 / 128, 16 x 16, a box of 20 x 20 behind
the one in force): all, bought (`FlagRelease` > 0), available (not owned, `Score` or `mDistance` < money x 10). One that would show nothing is marked with `NoFilter.tga` and passed over. Ours: the same signs
and places; "available" = not owned and payable at our prices; our lists stay grouped by maker and scenery (not sorted by price) and show 10 lines so that the signs have room; F or the gamepad's west button
turns it, a click too, and its word (`Texte` 29, 31, 30) stands between the two buttons. Kept in the settings (`EXTRA_CARS`, `EXTRA_TRACKS`). The original's altitude profile and road surface on the track page
are never shown by its script and are left out.

**Pictures of the pages.** The head of a page has a picture of 140 x 140 at 168, 50 (`Daten/Logos`, `Daten/RaceModes`). Ours follow the original where it has the page: `Profile.tga` (player), `HUD.tga`
(display), `Car.tga` (cars), on the career page what the chosen mission pays (`MissionsDB.ResultType`: 1 `M_GSB`, 2 `M_STest`, 3 `M_SBucks`), on the race and mission page the kind of race (the rows of
`RaceModeDB`: 1 single, 2 alone, 3 to 5 gates, 7 knock-out; a mission race names its row in `RaceMode`; missions of `EventCode` 11 and 12 get `MissionTime`, `MissionMetre`, read off the names and numbers, the script's own
rule was not traced). The player's page: the driver's portrait (`drivers/Driver01..10.tga`, chosen there as in the original; the order is `InitGameplayDB.DriverImages`, 4 and 5 are swapped; kept in the profile's
`body`) and the plate (`Plates`) with its text. Ours: their places and sizes (the original's portrait fills the middle of its sheet, where our values stand). The cups (`Cup_Gold`, `_Silver`, `_Bronze`) stand on the
original's overview of the career with how many of each were won; we have no such page and show the cup just won on the page after the race.

**Makers of rims and vinyls.** While the original's pages of rims and vinyls are open, the engine draws the maker's sign into the head's box (`LogoRim`, `LogoVinyl`; 280 x 280 `.tga` in the folder
`Logos` of the game, not below `FrontEnd`): a rim's by its name, else `DefRim.tga`; a vinyl's as `Logos/VinylsLogoList.txt` says (lines `vinyl,maker`), else `DefVinyl.tga`. Ours: on the rim and vinyl
lines of the race page, for cars of World Racing 2; with nothing put on, `Rims.tga` or `Vinyls.tga`. The car page keeps `Car.tga` (what `LogoCar` draws for the empty maker names of `CarsDB` was not
looked up).

## A race

`src/race.c`, after the original where it was looked up:

* Countdown: the seconds left before the player may go, rounded up, are shown from 3 on (with a head start for others from 8 on); `Sounds/cd_three`, `cd_two`, `cd_one`, `cd_go`. Whoever has a head start leaves so much earlier.
* Until then the original's computer drivers brake; N.I.C.E. 2 takes the engine from the wheels (flag 0x40000, 0x431a80) and brakes by half. **Ours:** every car is kept in its place (`drive_hold`): the player's one of N.I.C.E. rolled up to 5.5 m down a slope. Replays from before it (version 5 and older) are reckoned without.
* Its numbers and the "GO!" (0x4e8884): letters of `stdstuff/BigFont.vef`, white with 192/255, black behind them a tenth of the size to the right and down; in one second they shrink from 262 to 37 lines of 600 and fade; the middle of the screen, the line at 100 above it plus half the size. Lines of messages (0x4e7bc0) use the same letters at 24; ours are still those of the menu.
* `.vef` = "FCEV", letters (224, from the space on), corners, triangles (u32); each letter: first corner, first triangle, corners, triangles (u16), space before, width, space behind (float, 1 = the size); corners x, y (float, y down, 0 = the line); triangles three u16, counted through the file. `src/bigfont.c` makes a picture of them when the race is loaded. `SmFont.vef` is empty (23 bytes).
* `stdstuff/tachos/tachorpm1..7.ptx`, 256 x 128: left 100 the needle (hub at 28.5, 107.5), then the dial (middle at 171.5, 72.5; from 145.6 degrees left of the top to 145.6 right), up to 6, 7, 8, 10, 12, 13 and 9 thousand;
  small box = gear, wide box = speed. The blue arc in the picture's left part (middle at 67.5, 68.5, 55 to 70 out) lies in front of the grey one as far as the nitro tank is full: 2.39 rad for a full one, from 0.459 below the left end on.
  The red lamp (5, 5, 12 wide) at 4, 105 shines when the next gear would pull harder than this one (`wr2_phys_up`); for N.I.C.E.'s cars, ours: from 0.93 of the highest revs on. Red arc = ours: too hot for nitro. `tachokmh`, `tachomph` are the same for the speed, `tachol` smaller ones.

Our own: one quiet second before the three; the dial of N.I.C.E.'s cars, the smallest that holds the engine's highest revs (World Racing 2's have theirs in `MotorenDB`, `Drehzahlmesser`, 1 to 7); a car that has not arrived when the result is shown has no time (the original estimates one);
after the finish a car of World Racing 2 drives on by itself; the result comes four seconds later.

### Penalties and messages (src/judge.c, `judging` in src/main.c; check: tools/judge.c)

In every race (not while just driving about) the original takes points off the player's skill, nothing else: no time, no money. The numbers are its own:

* Driving error: blows against walls and cars of the traffic above 7 m/s are summed; 2 s after the last one a sum v above 20 m/s costs 1 + (v - 20) / 8 points, 4 at most. Races through gates count the traffic only.
* Short cut: more than 2.5 m outside of the border; back on the road the time the road would have taken (each piece at the player's own average speed, in bends no faster than the root of radius x 9.81) less the time used = t; floor(1.33 t + .25) points, 10 at most. The original takes 1 point at least; ours takes none if no time was won, and none after being put back.
* Unfair: contacts of more than .6 m/s with cars of the race. To blame is the one behind; head on the one that drives against the track; side by side the one that leans over (the last two only above 8.3 m/s). For each victim, 2 s after the last contact and if it did not do the same in the last 4 s: floor(log2(v) - 2) points from v = 8 on, 4 at most; v falls by 1 a second.
* Texts 553 .. 555, 563 .. 565, 566 .. 568; praise for a drift 556 .. 561 by floor(points / 5) - 1; overtaking 562. They run through a bar at the foot, 320 x 18, 50 a second, 100 until they have come in.
* The sums are the rows Misfortune, Fairness and Cheating of the driver's page.

### Great moments (src/moment.c, `again_...` in src/main.c; check: tools/moment.c)

One second after the event, at least 5 s after the last one, the original shows the last 5 s again (a switch, on at first):

* a drift of 20 points or more and not worse than the average, two wheels for more than 2 s or a jump of more than 25 m, both of at least .9 of the average;
* a crash: from a blow of more than 20 m/s on, for 3.15 s: time with wheels in the air (a quarter for each, two at least, times 2), blows above 8 m/s in 20 m/s, angle turned in rad. Each gives a star at 2 and another at 4; three are needed. A further trigger there has a counter that nothing fills, and the clock of a mission that has run out: we leave both out.

**Ours, stricter** (the owner: too often for nothing special): 30 s between two; a drift of 40 points; drift, two wheels and jump only when better than all before in this drive; a crash needs four stars and must beat the one before. By the original's bars one car in two or three minutes was shown spinning after a bump, and a tail-happy car for nearly every slide.

Ours: poses are kept, the drive only waits, so replays and physics know nothing of it. Dents, smoke and what was knocked over look as they do now. Any key goes on. Not in the LAN and not in the race to watch.

### Fox hunt (`race_kind`, `judge` in src/race.c)

N.I.C.E. 2's rule: the car on the first place of the grid is the fox, the hunters start 15 s later. While the fox is not the first a clock runs, back to 0 with the lead; at 30 s
it is caught. The fox wins if it is the first over the line for the last time. A player who hunts starts from the second place.
Our own: a fox that is a wreck is caught, so is one whose hunter finishes first; the choice of the role in the menu ("Race type"), texts for both clocks, the fox in gold on the map.
Option `--knock 2` = the player is the fox, 3 = hunts.

### Death match, rush hour (`race_wreck`, `judge` in src/race.c, `weapons` in src/main.c)

Death match by N.I.C.E. 2's rule: no laps count, who is a wreck is out and takes the place it has then (the player too, prizes go by it), the last one that drives wins; weapons work from 8 s on. A computer driver far ahead of all others waits for them.
Rush hour is our own: three minutes, a car of the street traffic that is stopped is a point, for whoever hit it with a weapon within the last ten seconds, else for the nearest racer within 15 m. Traffic is at
least "normal" (70 %) in it. In both, weapons are there and cars break whatever the options say. `--knock 4`, `--knock 5`.
The menu offers rush hour only where there is traffic: not on tracks of N.I.C.E., on Hockenheim and the test centre with "Traffic on race circuits" only.

### Knock-out (`knock` in src/race.c)

As in the original: whoever is last drops out when crossing the line, for the first time after one lap; so L laps cost L cars. Who is out stands still, has no time and is placed behind all others, the first one out last.
The player's end is the race's end. Races of the career have mode 7 for it. Ours: the same in a single race ("Race type"), as many laps as opponents.

## Races in the LAN (src/lan.c, src/lobby.c, `lan_...` in src/main.c, `drive_told` in src/drive.c; check: tools/lan.c)

What the original does (read from the program, not tried in a running game): up to 6 players, a star around one host, all of a race over TCP; UDP only to look for games (54321, 54322). Its lobby on the internet was a program of its own on GameSpy's servers, which are gone. Each computer sends its own car at most every 20 ms: time, place, speeds, how it stands, gear, pedals, flags. A foreign car runs along in the local physics with those pedals and speeds, what it is off by goes away with 5 per second, and after 1.5 s of silence it lets go of the pedals. Everybody reports ready, then the host sets the start half a second ahead.

Ours, the same idea with our own messages (they are not compatible with the original's):

* Up to 8 cars, computer drivers among them; those are reckoned by the host. UDP, ports 52120 .. 52123, about 30 messages a second, a car is 72 bytes. Every message says how things are, none says what changed: nothing has to be sent again.
* A foreign car is driven by the same physics with its driver's pedals and drawn to where its own computer says it is, 18 % of the way a step; further off than 6 m, or put back there, it jumps. Two programs on one computer: a few cm apart, below 1 m in crashes, also with 40 .. 70 ms of delay and every tenth message lost.
* What breaks, when a car is put back, its laps and times are the word of its own computer. Collisions are reckoned by each for itself. Dents, felled trees and what was knocked over are each computer's own: they can differ.
* The steps since the start come from a clock that all share (the host's; the quickest answers say how far off it is). Who was held up catches up.
* The host's rules count for all: track, light, rain and how it goes (`seed`), wet road, laps, computer drivers and their strength (none is favoured), damage, nitro, driving help, things on the track. Everybody's own settings are back afterwards.
* No street traffic, weapons, other kinds of race, set-up during the race, photo mode or replay. The menu does not stop the race.
* A player who is silent for 10 s is out, a computer driver takes the car over. If the host goes, everybody drives on alone. After the race all come back into the same lobby (the program starts anew between races: `--lan` with what `lan_way_back` says).
* A car that is not installed is shown as one's own model; a track that is not there keeps the player from being ready.
* Only private addresses are answered (10, 172.16, 192.168, 169.254, 100.64 for VPNs, this computer). Every number that comes in is checked. No password and no encryption: for the own house only.
* Menu: "Multiplayer" with the game's own words; the lobby leads to the original's pages for track, car, race and options (`menu_visit`).
* Tests: `--lan host:0 --lan-players 2 --pilot 20 --shot a.bmp` and `--lan 127.0.0.1 --pilot 20 --shot b.bmp`; `OPENWR2CE_LAN_BAD=ms:ms:%` = a bad line, `OPENWR2CE_LAN_LOG=1` = where each car is. With `OPENWR2CE_QUIET` it stays inside the computer.

## Number plates (`stdstuff/Plate01..12.tga`, `platefont1.TGA`; src/plate.c)
* 256 x 64. The font is 32 high, 59 letters from `!` to `[` (drawn as "..."), without cells: each run of columns with ink is one. A space is 8 wide. The text is centred in a field of the plate, squeezed if it is longer; its ink darkens towards black.
* It takes the place of the picture `noplate.tga`. A car has parts `nplate_eu_*` and `nplate_us_*` in the same place, the plate decides which is drawn (1, 5, 6, 9 are European). 86 of the 90 cars have one.
* The 15 opponents (`DriversDB`: name, colour, plate, its text) wear their own. Which one drives in which race is ours: it follows from the track. Their colours are not used yet.
* Ours: umlauts are written out, accents dropped (the original shows `?`).

## Opponents of N.I.C.E. 2 (src/nice2drive/drive_nice2.c, main.c)
All of this is ours; in the original the two games know nothing of each other.
* Race page, "Number of Opponents": 3 or 7 of World Racing 2, of N.I.C.E. 2, or mixed (by turns); `--others 0..2`, kept in `openwr2ce.ini`. A car of N.I.C.E. 2 has opponents now too. The career keeps its own.
* Each car drives with the physics of its own game. That of N.I.C.E. 2 works on fixed addresses, so each of its cars gets a block of memory of its own in which it is the only car.
* The driver is that of World Racing 2 (`rival.c`): it is shown a car with the place, speed and wheels of the N.I.C.E. 2 car, and what it wants becomes pedals. N.I.C.E. 2's own drivers know only its tracks.
* The driver reckons with 1.8 times the grip of ordinary tyres. With 1 they were 25 % slower than World Racing 2's cars on the same track, with 2.3 a tenth faster on some.
* Which cars: those that reach 100 km/h about as soon as the player's. N.I.C.E. 2's files have no such number, so each car is tried out on a level plain while loading.
* Two cars of which at least one is of N.I.C.E. 2 meet as boxes (`src/wr2drive/box.h`), by the rule of World Racing 2's crash. Two of World Racing 2 meet as before.
* **Nitro**: N.I.C.E. 2 has its own ("launch control"): three times the engine's and the clutch's force, just as much as World Racing 2's. There it lasts as long as the engine stands the heat; above 0.8 it breaks. Here both limits hold: the tank of the race (World Racing 2's, 13 s a filling), and at a heat of 0.8 it goes out and waits until 0.5, where that game's drivers begin again. The bar is red meanwhile. Computer drivers follow World Racing 2's rule.
* They drag no air along. Their files do not say where the exhausts are; ours (`exhausts` in `src/nice2.c`): most pipes are loose pieces of the body with 7 faces in the picture of the tyres, the truck's are the bent ends of its two stacks, six cars with painted pipes or pipes at the side are in a small table, cars without any to be seen get two under the rear edge, the karts none.

## Opponents of the same class (`class_of`, `find_rivals` in src/main.c)

The game's `RaceClass` (CarsDB) is 1 for race cars, 2 road, 3 rally and old ones, 4 off-road; N.I.C.E. 2 has `#KLAS` in the car's text (1 premium, 2 classic, 3 small, 4 formula, 5 to 9 vans, lorries, off-road, karts, special).
Ours, with a switch ("Opponents' cars"): first cars of the same class, those nearest in 0-100 km/h; only when there are no more of them any others. Between the games: racing, road, off-road, the rest. The career keeps its own choice. `--class 0` = as before.

## Weapons (src/arms.c, src/armshape.c, `weapons` in src/main.c; check: tools/arms.c)

N.I.C.E. 2's weapons by its rules, for the cars of all three games, against racers and street traffic. A switch, off at the start; never in the career. They work from 15 s of a race on (death match, rush hour: 8 s), at once when just driving about.
No refill in a race. Gatling and nail gun 200 shots, 6 a second, 300 m/s, 0.4 s; oil 5 (90 s, a tenth of the grip), nails 5 (30 s) and mines 10 lie on the road; missiles 8 and EMP missiles 4 follow a target ahead; grenades 30;
slicer (5 s, cuts the tyres of whoever is touched), tyre repair, on rails (5 s, no sliding), ground effect (5 s, twice the grip); by remote on a target: shrink (15 s, half as large, half the pedal), bungee (a tug), steering swapped (7 s),
engine 10 % (10 s), brakes 10 % (15 s), nitro forced (5 s); missile control turns away what follows. ACDC, remote and dark night have names there but never worked; they are not handed out.
Files of that game used if it is installed: `Sounds/` Explo1, GUNTREFF, Plumps, Emp, klock, Schlitz, MissCont, Rocket2, Granat, OEL, NAGEL `.wav`; else made here.

Ours, not the original's:
* Cars are boxes for shots, there they are meshes. A missile's sideways speed dies away faster (4/s for 1/s): else it circles round a target.
* An EMP slows a car down with 12 m/s2, there it stands at once. World Racing 2's cars take part through `drive_hexed` (pedals, grip, nitro) and `drive_struck` (a blow, damage, tyres); the engine takes 60 % of what the body takes.
* The traffic: a missile, a mine or a flat tyre stops a car for good, with its hazard lights on; `traffic_struck`.
* Computer drivers drop mines and oil less often than there, and in rush hour shoot at the traffic as well.
* Names, the sight, the shapes where the originals have none or the switch says so, "Missile behind you". Keys Z (Y on a German keyboard) fire, X next, C the one before; pad: right stick pressed, d-pad right and left.
Shots and spells are reckoned in steps with a dice of their own: replays are the same.

**Faces of the ground on the tracks of N.I.C.E. 1 and 2** show their front only (the game goes by the stored normal, `src/n2track.c` winds them by it, `ground_sided` in `src/draw_vulkan.c` hides the rest): barriers and boards lie back to back in one plane, each with another picture. Shadows, rays and the mirrorings on cars take both sides.

### Weapons as the originals show them (src/armlook.c; Extras "Weapon shapes": Original / Own)

Read from the installed game while the race is loaded. N.I.C.E. 1's tracks take N.I.C.E. 1's models, all others N.I.C.E. 2's; a model one game lacks or a missing game is filled by the other, then by our shapes.

**N.I.C.E. 2** (`Div/Objects`, pictures `Div/Textures`), drawn static and unscaled, no blinking (0x411a10 patches, 0x411ab0 shot, 0x411b10 rocket, 0x411b70 mine, 0x411bd0 grenade): `oelfleck` and `nagfleck` (flat, 16 dm to each side), `shot` (two crossed planes with a streak of `flare`, added as light), `rakete1` (missile and EMP missile, nose +z), `mine1`, `granate1`. Its cars carry nothing that can be seen.

**N.I.C.E. 1** (`OBJECTS/*.TBO`: u16 corners, u16 faces, u32 0, corners f32 x y z; a face: u16 corners, u16 colour 565, u32 flags (0x20 textured, 0x2000 keyed, 0x800 translucent), f32 normal x y z, then u16 vertex, u, v, 0 per corner, u and v in 1/16 pixel). Table of names at 0x465aec; flat things take `TXPAGES/sprites.tga`, the others `tunteile1.tga`; 1/12 dm a unit.
* On the road `OEL_LACHE`, `KUCHELN`, `NAEGEL` (0x409a80), in flight `RAKETE` (0x409232). `RAKW`, a launcher, is loaded but nothing draws it.
* On the car (0x40b2f4 ..): `MGUN` while the car has the machine gun; `MINES1` and `MINES2` while it has magnetic mines. Places for Impala, Mustang, Hellcat: gun (-47,42,179), (-47,42,136), (-69,24,143) (0x40b55e); rear (0,-38,-338), (0,1,-303), (0,-18,-329) (0x40b3fc).
* It has no mine that lies on the road, no grenade and no bullet to be seen: N.I.C.E. 2's are taken.

**Ours**, or guesses:
* N.I.C.E. 1's oil and nails are three times as large as what these rules hit: scaled to 16 dm to each side. The bearings keep their size.
* Flat things are centred and laid 0.2 dm over the road. Oil is a dark, glossy cut-out (there translucent), nails and bearings are cut-outs.
* A car of another game carries gun and mines on its front and behind its rear, by its own size.
* The modern look draws a shot at 0.35 of the light, as it makes all light five times as bright.
* The originals' lightning on a car hit by remote (`brutz`) and the EMP's beams (`bcoll`) are not built; blue sparks stay.
* Slicer, gatling on the car, and what else has no model in either game keep our shape or nothing.

## N.I.C.E. 1 (src/nice1/, src/drive.c)
Formats: opennice's documentation. `src/nice1/` turns its files into those of N.I.C.E. 2 while reading, so nothing else needs to know them. The folder: `nice1=` in `openwr2ce.ini`, `--nice1`, on Windows else the installed GOG game. Tracks `n2_N1Egypt1` .. `n2_N1Bonus1` (25, each four ways), cars `N1Impala`, `N1Mustang`, `N1Hellcat`.
* **Wheels of its cars** (ours, `n1car.c`): the painted wheels on the sides are made dark and the turning ones stand in front of the body, also where it bulges (Impala); the physics keep their track.
* **Flags** (ours, `src/flags.c`): the track page shows World Racing 2's five flags where the land has one, else one drawn in their shape: also the city's for Chicago, the state's for Cactus (Arizona), France's for Corsica, Mexico's for Maya, Russia's for Moscow, our own for Arctic and Sci-Fi, a finish flag for the bonus track.
Loops and gaps cannot be driven by the laws of either physics; the original bends them too. From opennice (`ride` in `src/drive.c`), for all cars of all games:
* In a loop gravity only acts along the car's way (4.69 m/s2). Upside down below 80 km/h the car falls. A player on the gas is pushed up to 120 km/h, a computer driver is never slower than 104.
* Over a gap a car faster than 54 km/h is carried far enough to land behind it.
* Whoever falls is put back before the place with a run-up, the third time behind it; not on the very edge of a landing, 6 points on. **Ours:** a computer driver turns back along the road while it flies, or the little it still turned at the take-off brought it down sideways (on Sci-Fi 1 34 cars put back in two races, now 3).
* **Ours, their looks:** windows and lamps of the three cars are painted on. `g_n1look` in `src/nice2.c` says where, measured on the paints (all of a car are laid out alike) and on the body seen straight on. Lamps shine from there and light up the painted lens; the panes are marked in the paint's alpha and mirror like glass in the modern look, the original look is as it was.
* **Ours:** a loop is made of few flat pieces. A car turns with the smooth line of the road points and is held down to the road under it (which leans up to 38 degrees against the axes of the points), its body does not meet the edges between the pieces (the wheels do), computer drivers keep to the middle and the player is stopped before the side. A wreck in a loop or a gap costs time but not the race: after two seconds the car is mended and put back. The views from behind go over the head with the car (`over_head` in `src/camera.c`). On Swiss 2 a corner of rock with holes in its picture hangs across the road twice and would stop every car that comes from the other side; it is left out (`open_road` in `src/n2track.c`), N.I.C.E. 1's cars drive through it.

* **Night:** many pages of houses have a second picture for the night, `<page>N.TGA`, with lit windows and lamps. In the modern look what it shows shines by itself at night (`damp` 3 in `draw_scenery`, `ground_ps`, also in mirrors); posters and road signs without one keep their picture of the day, as there.
* **Ours, the Sci-Fi city by night** (`LOOK_CITY`, menu "City lights", modern look only): what is bright in the second pictures `SifiN` and `Sifi1N` shines up to eleven times as strong; signs and posters stay as they are. The tunnels' page `Sifi2` has no second picture: its yellow lamps are taken out of the one by day (`night_tunnel`). The same bright spots are found on the walls when loading (`from_city` in `src/night.c`), put together in cells of 16 m, and light up road and cars as soft lamps without shadows, in their own colour, reach 36 m, the nearest 40; only those at most 35 m beside and 30 m above the track, about 800 and 500 on the two tracks. Costs about 1.7 ms at 1920 x 1080 on a Radeon RX 9070 XT.
* **Ours, the other cities by night** (the same switch): Malta, Moscow, China and Chicago in the same way, from their pages `Malta`, `Malta1`, `Malta2`, `Moskau`, `Moskau1`, `Moskau2`, `China`, `China1` and `haus1c`; the tunnels of China and Chicago (`China2`, `ami`) have no second picture, so their lamps are taken out of the one by day as well. In addition street lamps (`NIGHT_POST`): the heads of those that Chicago has are known by their place in `haus1c` and light up the road, reach 60 m. Moscow and China have none and Chicago has long gaps, so posts of ours stand there (`from_posts` in `src/night.c`, shape `arms_post`): every 34 m or more, from side to side in turn, 1.5 m behind the edge of the road, only where the ground is free, not in tunnels, on jumps or on another piece of road; about 125 to 195 on the tracks of Moscow and China, 40 on those of Chicago. By day, with the switch off and in the original look they are not there; nothing can bump into them. At 3840 x 2160 on a Radeon RX 9070 XT it all costs about 1 ms in Moscow, 2.4 ms in Chicago's tunnel and 6.5 ms in Malta, where most lamps reach the road.
* **N.I.C.E. 1 by day** (`DAY_...` in `draw.h`, modern look only, three switches in the menu; `--extra 21 n` switches off: 1 tunnels, 2 rock, 4 horizon):
  * *Tunnel lights*: the tunnels' pages (`DAYS` in `src/night.c`) show lamps that burn by day, too; Malta's and Moscow's have panes in the roof, Scotland's windows. As by night they are taken out of the picture (`night_day`), shine, and light up road and cars (`from_city`). Their warmth is ours, a little calmer than painted; Moscow's glass is less green. About 4 ms at 3840 x 2160 on a Radeon RX 9070 XT inside a tunnel.
  * *Horizon*: the original's sky by day (`back`, four times round, from 10 below the horizon to 48.5 above at 100) has land at its foot, another for each place. `night_horizon` cuts it out (sky = bluer than the land; Swiss clouds are told from snow by being smooth), `land_far` in `modern.hlsl` puts it under our sky, 8.5 of 100 higher, for our horizon hid it. Reflections show it, the driving mirror does not. The Sci-Fi city has none. With it goes a mood (ours): clouds in Scotland, haze in China, warm sun in Egypt and Cactus, cold air in Arctic and Swiss.
  * *Light on dark rock* (ours): steep dark ground in the shade gets more of the sky's light; not roads, not what is under a roof.
  * *Cinema colours* (ours; menu Off / Subtle / Strong, `--extra 22`: 0 subtle, 1 strong, 2 off): the finished picture of each place gets a little contrast, a tint in the dark and another in the bright, and more or less colour (`FILTER` in `draw_vulkan.c`, end of `final_ps`); black and white stay, half as much under clouds. Not by night, not the dials, map and menu. Costs nothing that can be measured.
* **Ours, sand and boats** (`LOOK_ALIVE`, menu "Sand and boats", modern look only): on the Egypt and Cactus tracks sand blows over the road with the game's own wind (`drift` on the ground, `sanded` in the haze, grains as draw 5 of `rain_vs`), less when it is wet, snowed in or foggy; it changes nothing in the driving. Malta's boats (told by their place in the picture `Malta`, `boats` in `n2track.c` marks their corners) rise and fall with a long swell, 3 dm deeper than in the game; what cars bump into there stays still. The sand costs about 0.45 ms at 3840 x 2160 on a Radeon RX 9070 XT.
* On its tracks two weapons of N.I.C.E. 1, ball bearings and a deflector that works by itself, come on top of N.I.C.E. 2's (`arms_n1`, after opennice's n1arms.c).

## N.I.C.E. 1's races (src/n1race.h, src/drive.c; check: tools/n1race.c)
From its program (the English `nice1.exe`); addresses are those. 256 units are a metre for speeds, our tracks have 12 units to a decimetre.

### Pit lane
* Every road file has road faces far to the right at its last five points (+3648 units, the TRACK PACK's +3952, against about 1270 elsewhere). It is paved in another picture than the road.
* Car step (0x41131a): between 5.5 and 0.5 road points before the line, more than 1700 units right of the middle and slower than 100 units/s (0.4 m/s), a car that is not wrecked: flat tyres whole at once, damage 10 % a second less. Nothing is filled up, there is no time limit and no speed limit; the display shows a panel with the damage.
* Computer drivers (0x4123c5), from 50 % damage or a flat tyre on and not in the last lap: 50 km/h in the last 15 points, from 8 points on 2880 units to the right; stopped there until nothing is left to mend; 30 km/h elsewhere in the lane, then 50 and back to the middle. Who is not far enough to the side at the window gives up.
* **Ours:** the other way round the lane lies left of the road behind the line, mirrored on the other side. Each part of our damage (engine, gearbox, springs, body, brakes, tyres) sinks by 10 % a second. World Racing 2's cars are mended there by their own rule. Their drivers go in like N.I.C.E.'s. No panel: our display shows the damage anyway.

### The Hellcat's turbine
* The key is "Gear up (Nitrobooster)", held (0x40e24b). The turbine takes hold 0.3 s later (timer +0x10e); a display spools up at 7 a second to 8, falls back to 4 and rises again. Let go, it falls 10 a second.
* While it drives (0x40f757): no gear, 7000 units/s2 (27 m/s2) up to 28444 units/s (400 km/h), above that 7000 / ((v - 28444) * 0.002), on the ground only; the steering keeps a tenth of 1.1 (0x413a05). No tank, no heat, no damage, no limit of time. Afterwards the gearbox is in fifth.
* Computer drivers (0x40ed57) use it where they are flat out (road flag 7, ended by the speeds 1 .. 6) in a turbine stretch (flag 10 on, 11 off), and wait the whole second of rest before it takes hold. The player needs no stretch.
* Sound `turbine.wav`, looping, instead of the engine (0x40e413). No flame was found in the program.
* **Ours:** on every track, on the nitro key (the display is the nitro gauge); its flame fills the mouth of the model's nozzle (radius 2.6, 7.3 above the road) and is long, broad and orange, the mouth aglow, as in the game's film HELLCAT.AVI; with the blue style chosen it is blue; the engine's own rpm runs down in our physics instead of falling 32 % a second. Replays from before it (version 4 and older) are reckoned without it and without the pit lane. In a LAN race the nitro bit says that it drives.

### The repair set
* Item 11. A driver may use it from 20 % damage on or with a flat tyre (0x406710): one load goes, a timer of 20 starts.
* Each step (0x41e13a) timer and damage both sink by 4 a second: 5 s and 20 % at most. It ends when either is used up, and only then the flat tyres are whole. One drives on meanwhile; `repair.wav` loops.
* Computer drivers (0x412516): above 50 % or with a flat tyre, 20 s between two. One that has sets left takes them and not the pit lane (0x41246f).
* No repair by hand in a race: "Manuelle Reparatur" (0x43de18) is a page of the garage.
* **Ours:** for cars of N.I.C.E. 1 anywhere and for all cars on its tracks (elsewhere N.I.C.E. 2's rule: flat tyres only). Each part of our damage sinks by the 4 %.

### Sounds (`SOUNDS`, 39 files; table 0x465b78, played at 0x405394, stopped at 0x405420)
Heard when the player's car is of N.I.C.E. 1 and "N.I.C.E. engines: Own" is on. That game has one buffer of each, so a sound that still plays is not begun again.

| File | When |
| --- | --- |
| `Motor2`, `Hupe`, `Turbine` | engine, horn, the Hellcat's turbine |
| `Rempler`, `Rempler2`, `Platzer` | hits a wall, a car; a tyre bursts |
| `Brems` / `Bremst` | braking (brake over 200 of 255, on the ground) / in a tunnel |
| `Quietsch`, `Schleif` | the wheels slide; scraping along |
| `Aufsetz1`, `Aufsetz2` | comes down faster than 1000 units a second: on a slope / on the flat, louder the harder |
| `Saug1` | a gear change |
| `Erstaunt` | two wheels are down again after more than 0.05 s with at most one on the ground (0x410dd1, timer +0x18e from 0.5 down, bar 0.45). **Ours: 0.5 s**, as World Racing 2's roads are bumpy: 9 to 15 times in three minutes by the original's bar, 1 to 5 by ours |
| `Kaputt2`, `Kaputt` | damage over 85 %, over 92 %, once each |
| `Anlass`, `Orgel` | 2 s into the start; finishing first to third |
| `Motor2t` | added in a tunnel |
| `Tab`, `Leer` | the next weapon; nothing left or no target |
| `Hmgun`, `Guntreff`, `Gtreffin` | the gun fires (loop); one's shot hits; one is hit |
| `Oel`, `Nagel`, `Rakete2`, `Explo1` | oil, nails or bearings dropped; rocket or EMP fired; an explosion |
| `Empmisn`, `Lpmodul` | the EMP strikes; the barrier module works |
| `Gsucker`, `Schlitze`, `Suckteil`, `Repair`, `Platten` | loops of the ground effect and the knife; the knife cuts; repair set (loop); flat tyre above 1000 units a second (loop) |
| `Anlasser`, `MineWarn`, `MineAtta`, `Jubel1` | **not played**: the engine never has to be restarted here; N.I.C.E. 1's mine is stuck onto another car by ramming (0x412060), ours is N.I.C.E. 2's, laid on the road |

**Ours:** a tunnel is what lies under a roof for the rain (there: road flag 12); scraping is told by a wall just hit; `Lpmodul` once at each deflection (there a loop while the module is on); `Guntreff` and the weapons' sounds only for a car of N.I.C.E. 1.

## Tracks of N.I.C.E. 2 (src/n2track.c, src/world.c)
Formats: opennice's documentation. A scenery whose name begins with `n2_` is one of these (`--scenery n2_Austria1`); track 1 as it is, 2 reversed, 3 mirrored, 4 both. Check: `tools/n2track.c`.
* 1 unit = 1 dm in both games. The road points become the nodes of a `.trk`, so opponents, laps, arrows and map work as on WR2's tracks.
* The file has one light value for each corner, sun included. It is split into WR2's two (share of the sun, rest); added up in the original look it is the file's again.
* Things have no back (a banner is two faces in one place); plants (name with `&`) are one flat picture that turns to the eye, lit as if they faced upwards.
* A plant that reaches further than 50 dm is solid, as in the original: in its place stands `Div/Objects/bcoll.OIF`, made for a reach of 320 dm and scaled. Unlike WR2's trees they do not break.
* **Ours:** WR2's clouds stand in for the ball of sky; for the modern look sun and horizon are brought to the brightness of WR2's; warmer light in the morning and evening, while the shadows painted into the ground stay; plants do not shade themselves.
* Not there: street traffic, zones for nitro, signs before bends.
* **The pit lane** (src/n2pits.c; check: tools/n2pits.c): `#TANK` in `<level>.txt`. The stretch where cars are mended becomes zones of kind 7 with one sign over it. A car of N.I.C.E. is mended only while it stands, a tenth of what is above 30 % each second and never below 30 %; a burst tyre is whole after 2 s (`n2pits_mend`, after opennice). In WR2's own pits the rule for these cars is the same, and bottles and pipes of nitro on its tracks fill their tank too.
* **Sounds of the surroundings** (src/n2ambient.c; check: tools/n2ambient.c): `Sounds.txt`, `<level>.SND`: at a spot, along a stretch of the road, or now and then. Rules and numbers are opennice's; N.I.C.E. 1's tracks have none.

### The fourth track of Austria (src/alps4.c, from opennice: change both)
`Austria.SYN` holds a level more than `Strecken.txt` names: `austria4`, 1300 road points, 4.35 km, unfinished. There are a road, ground, light, houses and a petrol station; there are not: a level for the way back, a racing line, a pit lane and tunnels (no `.txt`), sounds (an empty `.SND`), land under the mountain road; only 105 things stand there, and the last four road points lie beyond the start line. It is finished while it is read, always the same way, and shown as a fourth line of Austria's group (`--scenery n2_Austria4`), only if the archive holds it. Check: `tools/n2track.c`, `tools/n2pits.c`, `tools/n2ambient.c`.
* **All of this is ours** (thought out for opennice): the round closed; the racing line = the rod that bends least between the kerbs; 660 trees, bushes, cows and spectators by lot, always the same; rails with posts on the outer side of curves, boards with arrows behind them; the pit lane at the petrol station; three tunnels; wind, echo, birds, a farm. The arch at the start is the first track's.
* The land below: a grid of 6.4 m, 1.4 m under the lowest face of the mesh, stretched like a cloth where there is none. A level's file has room for 65535 faces, so beyond the mesh only every fourth line of the grid is used. Unlike in opennice it is solid, as are posts, boards and arch.
* A level for the way back (`R...`) has the same road points, point 0 first and then backwards; right and forward of the frame negated, distances summed anew, the number of the racing line unchanged: whoever reads it turns its sign.

## Hidden cars (src/guests.c, `wr2_car_twins` in src/wr2car.c; check: tools/guests.c)
**Second versions.** Four rows of CarsDB share their folder in `Autos` (`_3DCarID`) with an earlier one, but have figures of their own: Haase Type IV Turbo, R4-I Pro, Windplow R, Sieben Roadster. Their code here is the folder and a `+` (`Golf_R32+`); the driving values are those of the second row with that `_3DCarID` in the file of values. Nine races of the career use one of them.

**Vehicles of the street.** All 31 of `Traffic/` can be driven, code `~` and the folder's name. Four are more than traffic: N.I.C.E. 2's table AutoDB still has figures for the delivery van, the ambulance, the highway police and the off-road van, none of which can be had there. The original never lets anybody drive any of them. **Ours:** the names, and that they drive with the physics of N.I.C.E. 2, for which `text()` in guests.c writes a file of values: mass, gears, torque, springs, wheels and drag from the list of the vehicle; grip and brakes from AutoDB where it has the car, else WR2's grip times 40 and brakes as most cars have; the three numbers of WR2's `#GRIP` become six. `#SOUN` of that list has one or two numbers before the name of the engine.

**Camper and family wagon.** Both only stand about in levels of N.I.C.E. 2, fused with the ground there: 75 faces with the picture `bus` in Kanada, 77 with `kombi` in Hawaii. They are cut out while reading. The camper has no wheels: it gets those of `panth`, and arches painted into its picture; the wagon's own turn. Their figures are borrowed (delivery van; blue saloon with 1900 kg). All of this is ours.

**Lamps of cars that have them as numbers** (`nice2_lamps`): `#LITS` of N.I.C.E. 2 = tail lights (x, y above the middle of the wheel, z), then headlights, on both sides. The original lets them glow; that they light up the road at night, and the indicators beside them, are ours.

**The view from behind** (ours): for bodies higher than 1.7 m or longer behind than 2.8 m further away and higher up.

**Traffic on Hockenheim and the test centre.** `Traffic/Streets` has their nets (`.str`), but no list of vehicles (`.slt`); the original has no traffic there. As a switch, off at first, they get Italy's list.

**N.I.C.E. 1's skies by night.** Beside each picture of `BACKDROPS` lies one with an `N` (before a `_` at the end, if there is one): the red night of the original. China and Cactus have a second one, `N2`, grey, which nothing uses. The switch offers stars (ours, at first), the red ones and the grey ones; where there is no grey one the red one is taken.

**What is not hidden:** four races of MissionRacesDB have MissionIndex 0 ("No Break", "No Repair", "On the Road to Success", "Head First"). They are what the endless missions go on with: a race's EventCode above 20 is the row of the next race.

## Drivers, rims, vinyls (src/wr2car.c)
* `Autos/<car>/Driver/<car>_dr01_1..3.MOX`: body, arms and steering wheel in the car's coordinates, the same corners in three poses: straight, left, right. Blend = steering / 0.3 rad, up to 1.5. `<car>_hd01.MOX`: the head about its neck, which belongs at `KopfXpos`, `KopfYpos`, `KopfZpos` of `_3DCarsDB`. `_dr00_1` is a steering wheel without anybody.
* Ours: in one's own seat the head is left out and arms and wheel are drawn. 65 cars have no camera for that seat (`CockpitKamera...` are 0): then it looks from the driver's head. A parked car is empty.
* `3DFelgen/Style_NN`: whole wheels with tyres, fitted to each axle like the car's own. `Autos/<car>/textures_PC/Vinyls/*.ptx` takes the place of the painted picture; nine cars have some.
* **The free "Synetic Pack" of Steam** (since March 2025) lies in `DLC1` beside the other folders: `DLC1/Autos` with nine cars, `DLC1/3DFelgen` with `Style_26` to `Style_35`, laid out like the game's own. `FrontEnd/WR2.ds` knows the cars and their driving values already; `DLC1/DLC1.ds` holds only a column `CarClassID` for them, which is not used here. What is not found in `Autos` or `3DFelgen` is looked for in `DLC1` (`open_pack` in src/wr2.c, `folders_of` in src/folders.h); without the pack nothing changes.

## The player (src/profile.c, `openwr2ce-player.txt` beside the program)
* As in the original: score rows (place 30/24/18/12/6/3 in single races, lead, best lap, drifts, overtaking, two wheels 100 a second, jumps 1 a metre, combinations), all but the experience is money too. Prices: car `Score` / 10, track metres / 10, rims and vinyls 100. A race that was given up brings nothing. Driving alone: no points for the place, but 1 a lap; on a way of gates, with T = the makers' time and t = one's own, T / 10 s and 1 for each second below T, or (2 T - t) / 10 s when slower.
* Ours: everything is free at the start, "Cars, tracks: To be bought" switches the original's shop on. N.I.C.E. 2 cars and ways of gates cost nothing. The lead (share of the race in first place, %) and the best lap (12, 10, 8, 4, 2, 0 by its rank) are inferred from the ranges, not read.
* Not built: what is taken off for driving errors, fair play and discipline; renting; titles.

## Start light (`stdstuff/startampel/`)

`Ampel`, `traeger_l`, `traeger_m`, `traeger_r`, each `.MOX` and `.MTL`, their textures there too. In the original:

* It stands at the track's first node, in every mode but number 6. The posts `traeger_l/r` stand upright at the road's left and right edge (the node's borders). The beam `traeger_m` is 8 m wide in the file,
  stretched to the road's width, 4.5 m up, in the middle. Two `Ampel`, 4.5 m up, each in the middle of one half of the road.
* Each `Ampel` has six points of kind 7 (red, 0.5 m) that look towards the grid: two shine with 3, two more with 2, the last two with 1; all go out at the start.
* For tracks that are not closed it would put one light at the first node from 48 m on and one 100 m before the end. All tracks of the game are closed, so it never does.

Ours: it is there on a closed track when there are opponents or laps to drive; the posts cannot be hit (whether they can in the original was not looked at).
* **Ours:** options, Display, "Start: Lights" (`--retro 1`) shows a light with two lamps instead of the numbers. Its times are those of N.I.C.E. 1: red for three seconds, green for one and a half. The picture is our own; how the light looked there has not been decoded.

## Gates (Scenarios/<S>/All/Tracks/<S>_NN.wtr, RaceDat/<S>_NN.wpt and .cpt)

* `.wtr`, a way across country: i32 count, 12 bytes 0, then 52 bytes a gate: i32, float position[3], float matrix[9] (columns right, up, forward). Many look the wrong way; the original turns each so that it looks to the next one, the last away from the one before.
* `.wpt`, `.cpt`: text. First line: the time the makers needed (= gold). Then a line for each gate: node of the track (`.cpt` only), time there, time to the next gate.
* Passed = the car's middle changes the side of the gate, either way, within 7 m of it; in order. On a way across country the car starts on the first gate, which counts at once. `.cpt` gates stand on a closed track; their reach is half the road + 1 m.
  There the first gate is the line: it is reached some seconds after the start (the times in `.cpt` fit that) and counts when it is crossed.
* Race modes: 3 = a way of gates with a time limit; 4 = the same, but each gate gives the seconds to the next, and at 0 it is over; 5 = like 4 on a closed track, with opponents.
* Ours: the career's ways across country can be driven outside it as well, against the makers' time; they are in the list of tracks ("G" and a number).
* The models are the game's, all of them there all the time, those behind too. Across country `stdstuff/CHECKPOINT_start.MOX` for the first gate and `CHECKPOINT_finish.MOX` for the last, two posts each, 8 m apart; between them one `CHECKPOINT1.MOX` in the way. On a track `CHECKPOINT1.MOX` twice for each gate, just inside of the borders. (`CHECKPOINT.MOX` is not named in the program.) `Pfeil2.mox`, 0.4 times as large, turns with 2 rad/s over the gate to come, 3 m above the posts and 2.5 m up and down (sin 4t). `Pfeil1.mox` hangs before the eye, not over the car (0x4dce36): 2 dm ahead and 0.8 dm above the line of sight, 0.005 times as large as the model, upright, lit like any object. It points along (gate - car) + 30 dm of the car's own direction, the height difference times distance / 150 dm when nearer than that; so near a gate it turns to straight ahead. Its place in the picture depends on the height of the window alone, a wide one changes nothing. Ours: twice as far and as large (the same picture; nothing is drawn so near here), the same place in the picture with the calm camera's narrower lens, none in replays, no shadow, not in the driving mirror (`hang` in main.c, `draw_hang`).

## A championship of one's own (src/series.c, `page_series`, `page_table` in src/menu.c; check: tools/series.c)

World Racing 2 has the words for it (race schedule, championship, end of season) and a race mode of that name, but no page in its single player menu; its career has championships. From there: points 30 24 18 12 6 3, the next grid is the last
result; equal points: the player is ahead (so in N.I.C.E. 2 too).
Ours: up to 12 races, each with a track of any of the games and its own number of laps (0 = left out); 3 or 7 opponents, the same ones all season; light and rain fixed or changing; points as above or N.I.C.E. 2's 10 6 4 3 2 1; the start
by the last result, with the leader last, or by lot. First race: the player last, as in a single race, but by lot if so chosen. "All by lot" takes tracks out of the games the opponents come from, never the same scenery twice running.
A race one leaves does not count and can be driven again. Each race pays as a single one; strength, damage, weapons and traffic are the usual settings. What the championship sets (`g_cups`) never gets into `openwr2ce.ini`.
Kept in `openwr2ce-series.txt` beside the program. Lots are numbers made of the season's own seed, so a new start of the program changes nothing. A replay has the start places in `film_start.things` from bit 6 on.
For tests: `--menu championship|table --cup n[:start[:1]]` = race n of a season by lot, 1 = drive it.

## The career (MissionsDB, MissionRacesDB; src/career.c)

* **Open:** points = prizes + all bonuses ever got. A mission opens at `Score` points, or, with `ReleaseMission`, when that mission is won with gold. The points are meant to need repeating some missions.
* **Goals of a race**, all must be met: place, lead over the next car, total time, best lap, times at top speed (all wheels down for half a second, then five seconds pause), average speed, damage, drift points. Times in 1/10 s, rounded up. Bonus: place 10 each, lead 1 per 1/10 s, times 1 per s, top speed 10 each, average 1 per km/h, damage 1 per % below the limit, drift points 1 each above the goal. Bonuses count every time, also when a race is driven again or not passed.
* **Ways of gates** (modes 3, 4, 5): `TimeTotal` of TracksDB, the makers' time, is the limit; with a `RaceTimeTotal` as well that one is bronze, the makers' gold, silver half way between. In 4 and 5 it has to be kept besides the clock that is filled up.
* **Prize:** gold all of `DefCash`, silver half, bronze a quarter, only if better than before; "as many as you can" missions pay `DefCash` for each point of the bonus of one goal, the row `BonusIndex` of the last races (2 place, 3 lead, 6 best lap, 7 top speed, 8 average, 10 the makers' time, 11 drift points), nothing for a goal just met. How a mission is judged is `EventCode` (see `finish` in career.c); above 20 in a race = this race again and again.
* **Series:** `InitCShip` cars, points 30 24 18 12 6 3; the next grid is the last result. The medal is the place in the table; the last race need not be passed unless its event says so (6 to 8).
* **Carried over** by `InitCode`: start place, seconds left as head start or as time limit, the lead at the finish as head start (3, 4, 5, 7, 10), the damage left under the limit as the next limit (16). 1 and 16: the opponents drive at the player's strength less 10, 15 or 20 % of it (a choice in the original's mission options, 15 at the start; ours always 15), never below 40; the 99 % in the table is a stand-in.
* **Head start:** with `LeadPositions` all from that place on start `LeadTime` later, else each place that much after the one before; `LeadMetre` puts the first car so far ahead.
* **The opponents' strength follows the player** (0x4efaa0, 0x509664 to 0x50a190; `src/adapt.h`, check: `tools/adapt.c`). Extras, "Opponents adapt: Race to race", off at the start. In the race the rubber band pulls at a value that moves as well: the mean of the root mean square of what the opponents drive at now and of what they drove at so far (each starts with 10 s at the strength set). Over the line, the latter is what the race gave, 40 to 100 %. The last five are kept; while there are fewer they are made up round the first, 16 and 8 either way. Without the best and the worst, the strength moves by the mean difference of the other three / 1.414. The original also knows a rule for a race alone with a reference time (40 + 60 x (1 - x^0.527), x = (best lap / reference - 1) / 0.36), but its reference (0x42b270) is always "none": driving alone changes nothing. A race whose table names a strength is left as it is, during and after. Ours: one strength for free races and the career, where the original keeps two (`FreeModeKI`, `CareerModeKI`); setting it by hand forgets the last five; on for laps and knock-out races on all tracks, not between computers and not in the careers of the older games, which have strengths of their own.
* **Weather, ours:** MissionRacesDB names none and World Racing 2 has only dry roads, so a race of its career is dry whatever the player has chosen for single races; "Weather in the career" in the Extras takes the player's own. The grip stays dry either way.
* **Ours, or not there yet:** "Similar cars" as opponents are chosen as in a single race. The list is sorted by the points needed; a closed mission shows the points one has beside them. A prize or a mission's bonuses end at 10,000,000. The light is that of the last single race. The career is kept in `openwr2ce-career.txt` beside the program, not in the game's own saves.

## Pages that are lists (src/pages.c, `page_sheet` in src/menu.c)
Films, music and the older games' careers have pages of one kind: rows on the right, a car or track and facts on the left. They lie on a pile; Back takes the top one away. A module fills a `menu_sheet` and says what a row does; it knows nothing of how it looks.
The menus of N.I.C.E. 1 and 2 are **not** copied: which page leads where is ours, keys, mouse and gamepad work as everywhere else.

## The careers of the older games (src/campaign.c, "N.I.C.E. games" in the main menu)
All three make one `campaign_race` (track, light, cars with parts, weapons, strength, wear); `camp_take` in src/main.c drives it instead of the player's settings, and it goes into a replay whole. Nothing of the games' words is in the source. Files beside the program: `openwr2ce-nice2.txt`, `-arcade.txt`, `-nice1.txt`, `-campaigns.txt`; a damaged one is put aside as `.damaged`.
Fog is fog (see "Fog"). Snow is snow ("Snow" below "Set-up").

**Films in the careers** (switch "Films in the career"; a missing file is skipped). N.I.C.E. 1's program names its films by number in `nr2.txt` and takes one by lot from a range of the pilot's 55: after a league race by place (1: 1-7, 2: 8-12, 3: 13-16, 4-7: 17-20, 8: 21-27), 43-48 after a wreck, 53-55 after giving up; when a season ends 28-30, 31-33, 34-36 for the first three (49-52 for the Hellcat champion), 37-39 for staying, 38-39 for declining the qualification, 40-42 for trying it. `impala.avi` and `hellcat.avi` play on leaving that league, `extro.avi` and `drunken.avi` at the end of the career, `a/*.fli` for what the shop sells, `repair.fli` at the repair. Ours: the shop's film plays once when a part is bought (there it turns beside the chosen part). N.I.C.E. 2: by group (`EddiDB`), question (`Requester`), driver (`FahrerDB`), sponsor and part. Ours: a rival's film from the standings, `gameover.avi` for a lost arcade game. No film before each race for its transport costs, none while the menu idles.

### N.I.C.E. 2 (src/n2career.c; check: tools/n2career.c)
The original's rules as opennice read them: three championships with four leagues, prizes, dealer, used cars, five parts with levels, repairs, weapons, a sponsor, special races, race series, twelve keys, films. All prices and prizes come from the player's `nice_2.dat` (src/tables.c). The cheats are typed on the home page.
**Ours:** a list instead of the calendar, every second race a new special offer (as opennice); repairs that cost money and opponents that adapt are switches, both off; only installed cars take part; the sponsor pays once a season.

### The arcade game (src/arcade.c; check: tools/arcade.c)
Four levels, points, the grid from the race before, a new car for places one to three, weapons for the last class. **Ours:** opponents drive at 80 %, a Hall of Fame with names of our own, rain tyres only when it rains.

### N.I.C.E. 1 (src/n1career.c; check: tools/n1career.c)
Three leagues of up to twelve races, points and money, a shop, repairs, duels for money or points, a lap against the clock to move up, the puzzle. Prices, prizes, times and drivers are read from the installed program. What a part does is given to the car as factors (`drive_nice2_times`).
**Ours:** the puzzle pays when its last piece is won, nobody has to lay it; no bet is higher than what is there; computer drivers keep to the rule that the Hellcat takes no nitro; without a known time to beat, the first place counts.
**Ours, too:** the original's times to beat fit its own physics, no car here comes near them (2.2 to 2.5 times quicker). So the lap to beat was measured here on all 24 tracks; the steps between the strengths are the original's, `to_beat`. The display shows it. As laps last about twice as long, a season starts with 3 laps, a qualification has at most 3, a duel 3 to 20. What the page after the race tells lies in `openwr2ce-nice1news.txt`, as the program starts anew in between. A race that was given up leads back to the career's first page.
* **Nitro** there: five shots are a full tank (13.3 s, 20 % a shot; a shot in the original lasts 3 s). Each car starts with what it has fitted, and no lap fills it up (`once` and `tank` in `campaign.h`); a shot begun is a shot used. Replays of careers from before this are refused.

### Pictures and texts on the career pages (src/art.c, `sheet_art` in src/menu.c; check: `tools/art.c`)
Read from the installed games when a page wants them; where a file is missing the page stays as without it. Which page shows what follows the original's pages; the places in our layout are ours.
* **N.I.C.E. 2** (TGA in the folder's `.SYN`; names from the tables of `nice_2.dat`): drivers `MSchaft/Fahrer_g/<FahrerDB.Bildindex>` (312x435) and, for the standings, `Gegner/gru_foto/<ProfilOben>` over `<ProfilUnten>` (140x170 each, 16 bits, white = see-through); words `FahrerDB.Spruchindex`. Sponsors `Sponsor/<Sponsoren.TruckGrafik>` and `<LogoGrafik>`. Weapons `Tune_upS/Stillpic/<Tuningteile.Bildindex>` with `Funktionsbeschreibung`. Dealer `FahrKauf/Fzeuge_h/<AutoDB.Bildindex>`. Ours: a page with a driver's profile, opened from the standings, the rival's film behind a row of it.
* **N.I.C.E. 1** (`P/`, plain TGA): faces `FACE_01` .. `FACE_20` (the drivers are made up; driver `who` has face `who / 2`), tracks `EGYPT1.TGA` .. `malta2.tga` (night: `N` / `n` behind, `CHICAG1N`), goods the pictures of the advertisements (`BLEIFUSS` nitro, `OEL`, `NAGEL`, `MINE`, `GUN`, `EMP`, `RAKETE`, `LEITPL` barrier, `SAUGER`, `RMESSER`, `AID`; the ball bearings have none, which picture stands for which is our reading of them).
* **The puzzle** of N.I.C.E. 1: the back `P_RUECKS.TGA` (414x468), the pieces in a strip `I_PTEILE` / `M_PTEILE` / `H_PTEILE.TGA` (93 wide), one below the other in the order of a table in the program (64 records of x, y, width, height; the first is the "?"; found by its shape: it starts in the corner and the heights add up to the strip's; code at 0x446b8c of the English `nice1.exe`, table 0x46efdc). Green (74, 165, 24) is between the pieces. **Ours:** we keep only how many pieces are found, so which ones is an order by lot of the career; the page itself.
* Not shown: the advertisements of N.I.C.E. 1's shop other than those above (jokes we do not sell), `BUFFY.TGA` (shows a real person), anything of the credits.

#### Lap records of N.I.C.E. 1
One place for each league and track, one table for the test drives and one for the league's races (English `nice1.exe`: 36 records of 168 bytes at 0x46bff4, `.REC` file at 0x4286b0; name and ms of the test drive, then of the race; German `niceaio.exe` builds them in code with names from `nr2.txt`). The game's own are there from the beginning. In a race the bar is the standing record; a lap of anybody lowers it, only the player's is written (0x40b1ed). Duels and the qualification set none (their bar is 0). Ours: the file `openwr2ce-nice1records.txt` (only what has been driven here, a new career keeps it), the page, the fact on the race and test-drive pages, and the record is written the moment the lap ends. The test drive counts its 20 laps, as the original's does. **Ours:** the times of the game are for its own speeds, laps take twice as long here; so the names stay and the time is that of a strong computer driver here (as for the qualification), the one of the test drives as much less as there.

## Films (src/video.c, src/films.c, src/media.c; check: tools/video.c)
AVI (Cinepak, PCM) and FLI of N.I.C.E. are read here, `.wmv` of World Racing 2 by Windows, elsewhere by an installed ffmpeg. FLI are shown at 15 pictures a second, as opennice does. Space pauses, left and right jump 10 s. Music makes room for the film's sound. The credits are the game's own `Videos/Credits.txt`.
Music can be chosen piece by piece; what is switched off lies in `openwr2ce-music.txt`.

## What else World Racing 2 has around its races (src/wr2rest.c, src/more.c; check: tools/wr2rest.c)
* Ranking: ten drivers with fixed points (`InitGameplayDB`), the player ahead on a tie. From the page of the statistics.
* A car that is not one's own can be bought, hired for a race (its price / 10) or tried on one of three tracks for the same money. A try leaves the chosen track, opponents and laps as they were and leads back to the choice of cars.
* The demo race: a knock-out on a fixed track in a fixed car, as many laps as opponents. It is in "Films, music".
* 23 tips, one for each loading, in order. Films: the maker's and the opening one, the champion's once when every mission has a medal.
* **Ours:** the languages can be changed in the menu; the opening film is shown once only (a switch); after a minute without a touch in the main menu the computer drives a race to watch (a switch), any key ends it and nothing of it is kept.

## While it loads, and the way back (src/main.c `loads`, `stays`; `menu_loading`; `skin_loading`)
Each game's own loading picture for its own tracks, whatever style the menu wears: World Racing 2 `FrontEnd/Daten/BGround/TitleCover.tga`, N.I.C.E. 2 `Arcade/Backs/loading.tga`, N.I.C.E. 1 one of `DIV/LOADING1..3.TGA` with its slogan. **Ours:** which of the three (in turn), the dark sides on a wide screen, the bar that shows how far it is; the picture is drawn again and again so that Windows does not take the window for dead.
Another scenery and the menu start the program anew. The old window stays with a picture until the new one, hidden until its pictures are read, has something to show (a clear window instead does not work: Windows takes no pictures for it and drawing waits for ever): the file `openwr2ce-leaving.tmp` beside the program says so and goes with the new one's first picture (or after 10 s, or when the new one ends).
Tests: `--loads` draws the loading pictures without a window too and says how many and the longest pause; `--picks t0`, `t1`, `t2` with `--menu main` writes the picture itself.

## Styles of the menu (src/skin.c, `menu_style` in src/menu.c; check: tools/skin.c)
Options, "Menu, films": pictures, letters, bars, colours and clicks of N.I.C.E. 2's or 1's menu, read from the installed game. Pages and controls stay ours, the display while driving as well. **Ours:** which picture stands behind which page, the widening to 16:9, a veil so that text can be read, N.I.C.E. 1's bar and colours, World Racing 2's letters where a font lacks one.
