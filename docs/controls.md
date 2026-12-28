# Controls and options

It starts with the menu: arrows, Enter and Backspace, mouse or gamepad; L (gamepad: upper button) or a click on the car = its next colour. While driving, Esc (gamepad: Start) = pause, with restart, options and the way back. The options also switch the arrows before bends (classic, light arrows in the scenery = arcade, or off; classic at first), the map (on at first) and the ideal line (off at first), and the music's loudness and which soundtracks play (World Racing 2's at first). The last choice is kept in `openwr2ce.ini`, the career in `openwr2ce-career.txt`. `openwr2ce.log` tells what happened since the last start, for reports (`.old`: the start before).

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
