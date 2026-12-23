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
| properties of the kinds | 116 | u16 behaviour (3, 8 turns to the eye, 4 floats, 7 turns, 16 tree), shape, weight; at 20 and 68 sounds |
| blocks (102.4 m square) | 48 | u16 x, z; i32 first triangle, count, first part, count; f32 centre, radius; i16 first object, count, first light, count, page of vertices, 0 |
| collision data | | 16 i32 offsets for each block, counted from the table's start, then u16. **The size in the head includes the table** |
| parts | 12 | i32 first triangle, count, material |
| materials | 116 | u16 texture 1, 2, 3, mode; 3 layers x 2 x 4 f32 (place -> u, v); 3 x u32 check sum |
| objects | 100 | name; i32 kind; f32 place, angle, size, 3x3 matrix; u16 ?, in the shade; f32 ? |
| lights | 88 | not used yet |
| ground types | 156 | name, 64 bytes; i16 dust %, grip in front %, at the rear %, rolling resistance %, kind of particles, sound; at 140 i16 1 = cannot be hit, class of sound |
| texture -> ground type | 2 | 256 of them |
| sounds | 68 | not used yet |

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
* `.mtl`: text beside it, one section for each material.
* `.tree`: "EERT", i32 vertices, leaf vertices, indices; 2 x 64 text (bark, leaves); 3 steps of the trunk (first vertex, count, first
  index, triangles); 3 steps of the leaves (the same and the number of indices, four times in a row: four orders of drawing);
  32 bytes a vertex; for each leaf vertex 16 bytes: the bundle's centre and colour (grey 108-255: light and dark bundles of the crown). Leaf bundles face the eye.
* `.trk` track: i32 points, 12 bytes, then 76 each: place, step, curve radius, matrix (columns right, up, forward), ideal line (to the right of the place), borders left and right.

* `.ro1`-`.ro4` small plants in four densities (Italy: 0.4 to 3.5 million): i32 version, 1, number of kinds, cells x, cells z, cells,
  tufts, largest cell; 32 text (picture with the kinds side by side); 32 bytes a kind (u0, v0, u1, v1, 1, width, height in dm, 0); 8 bytes a
  cell of 25.6 m (first tuft, count); 16 bytes a tuft: f32 place on the ground, u8 kind (2 = with orange flowers), u8 turn (0-15), u16 colour
  (4 bits each, from the top: 0, r, g, b). Checked: no byte left over in the lowest and the highest density of all six sceneries, first weather.

Kinds of objects, first number: 3, 5, 8 flat pictures, 6 palm, 16 tree, 0 anything else; second: 4 flies away (signs, boxes), 2 plastic beacons,
3 can be pushed (bins, containers, parked cars), 0 stands fast. The names of the classes are guesses from what belongs to them.

Not read yet: `.tob` (objects of a track), `.wtr`, `.sni` (moving things), `.cob`, traffic streets.

## Cars

`Autos/<name>/`: `<name>.mox` and `.mtl` = the body, `<name>_r_vl`, `_r_vr`, `_r_hl`, `_r_hr` = the wheels (front/rear, left/right), `<name>_colli.cob` =
the hull for collisions, `textures_PC/*.ptx`. `.mox` as for the objects of a scenery; a part (196 bytes) also has its name at the start, its matrix at +64, parent (i16) at +128,
first chunk (i16) at +136, number of chunks at +138. Parts `nplate_us_*` lie on top of `nplate_eu_*`: only one of the two is to be shown.

* `.mtl`: the line `ColSetInf` names the paints, "Fensterglass" at the end is the windows and no paint. Each colour line of a material has a value for every paint, or one for all.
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
tyres. The numbers of `WR2.ds` do not go in as they are: the game's slider between simulation and arcade (here in the middle, 50 %)
changes inertia, grip, slip and torque; see `wr2_phys_setup`. The grip of a ground type counts squared. A tyre pulls with slip^0.3 up to the
slip in the table, which gets smaller the faster it turns. Gears change where the next one pulls 5 % better. In the air a car falls twice as fast.
The listed 0-100 times hold with the slider at simulation (median 0.99 of the list); in the middle the cars need 0.87 of it, at arcade 0.73. The top speed
hardly depends on it. Some cars (33tt12c, golf1_twinjet, zonda ..) cannot reach their listed speed with their own engine and air drag.
Left out: damage, water, slipstream, traction control as a choice (it is there, but off). 
How the body meets walls and things (`wr2_phys_inside`, `wr2_phys_collide`; checked the same way, equal to the last digits): every triangle near the car is
cut off at all faces of the simple body. What is left inside, weighted by its area, gives one point, one direction (triangles that face the car
count up to double) and the way out. If anything is inside after the car has moved, the step is halved five times to find when it touched; there it bounces
once, does the step again with its new speed, and is pushed out of what is still in it. Triangles count with their winding: seen from outside, corner 1 to 2 to 3
gives the outward normal. Ground types with the i16 at 140 set ("NoKoli") are left out for the body and the wheels.

Still our own guess, to be looked up in the original: the trunks of trees (it has its own simple shapes for them), which parts of an object are solid, when a car is put back.
Things that give way (`src/loose.c`): kinds with shape 2 (beacons), 3 (can be pushed) or 4 (fly away); the weight is taken as kg. In our own model each is a box; how the original moves them has not been looked at.
