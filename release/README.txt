openWR2CE @VERSION@
=================

A new engine for the racing game World Racing 2 - Champion Edition (Synetic): its sceneries,
cars, career and menu with a modern picture beside the original one, races in the LAN, and as
an option the tracks, cars and careers of N.I.C.E. 2 and N.I.C.E. 1.

The game itself is NOT included. You need your own installation of World Racing 2 - Champion
Edition: https://store.steampowered.com/app/1301010/

This is a beta: please expect faults, and tell us about them (see below).


Requirements
------------
* Windows 10 or 11, 64 bit
* a graphics card with Vulkan 1.3 and a current driver; ray tracing is optional
* World Racing 2 - Champion Edition, installed
* optional: N.I.C.E. 2 and N.I.C.E. 1 ("Have a N.I.C.E. day!"), for example from GOG.com


Start
-----
1. Unpack the folder to a place where you can write, not "C:\Program Files".
2. Start openwr2ce.exe. Windows may warn because it is not signed: "More info", "Run anyway".
3. World Racing 2 is found by itself if it comes from Steam or GOG. Otherwise the program asks
   for its folder: the one with "Scenarios" in it.

N.I.C.E. 2 and N.I.C.E. 1 are found the same way. For any other copy choose the folder in the
main menu, "N.I.C.E. games".
The games are only read, never changed. Your career in the original is not touched either.


Keys
----
menu            arrows, Enter, Backspace, mouse or gamepad
drive           arrows or W A S D; Space handbrake, left Ctrl nitro, R back on the road
Tab, F          next view, look back
G               original or modern picture
F8, Esc         photo mode, pause
Change them under Options, Controls. Gamepads and steering wheels work, too.


Files beside the program
------------------------
openwr2ce.ini             settings
openwr2ce-career.txt      career
openwr2ce-player.txt      your name, cars, money, plate
openwr2ce.log             log of the last start (.old: the one before)
replays, ghosts, pictures made while playing

Update: copy the new files over the old ones; all of the above stays.
Too slow? Options, Graphics: turn "Ray tracing" off first, then lower "Resolution".


Reporting a problem
-------------------
https://github.com/gitlgn/openWR2CE/issues
Please send what you did, what happened, and openwr2ce.log from right after it. The page is
public: the log holds your graphics card and settings, sometimes names of folders.


Licence
-------
openWR2CE: GNU General Public License, version 3 or later (LICENSE.txt), source on the page above.
SDL3.dll: zlib licence (LICENSE-SDL3.txt).
World Racing 2 and N.I.C.E. are trademarks of their owners; this project has nothing to do with them.
