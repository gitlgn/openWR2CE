@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem Builds build\openwr2ce.exe (64-bit) with Visual Studio 2022. Needs the Vulkan SDK (VULKAN_SDK, or the newest in C:\VulkanSDK)
rem and SDL3's package for Visual Studio unpacked as deps\SDL3.
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d %~dp0
if not defined VULKAN_SDK for /d %%d in (C:\VulkanSDK\*) do set VULKAN_SDK=%%d
rem EXE = another name for the program, for a build while the viewer is open
if not defined EXE set EXE=build\openwr2ce.exe
if not exist build mkdir build
rem the shaders end up in src\shader_spv.h, which is kept in the repository so that Linux needs no shader compiler
for %%e in (ground_vs ground_ps object_vs object_ps glass_ps fx_vs fx_ps sky_vs sky_ps rotor_ps cast_vs dark_vs dark_ps plant_vs plant_ps) do call :shader shader %%e || exit /b 1
for %%e in (ground2_vs hole_ps ground2_ps object2_vs object_hole_ps object2_ps rotor2_ps grass_vs grass_ps around_ground_vs around_ground_ps around_object_vs around_object_ps around_sky_vs around_sky_ps car_ps fx2_vs fx2_ps sky2_vs sky2_ps water_ps wet_ps fx_behind_ps rain_vs rain_ps drops_vs drops_ps beams_ps moves_ps moved_vs moved_ps effects_cs smooth_cs down_cs up_cs merge_cs steady_cs tiles_cs blur_cs lens_cs eyes_cs final_ps) do call :shader modern %%e || exit /b 1
for %%e in (ground_ray_ps car_ray_ps water_ray_ps wet_ray_ps sun_trace_cs sun_calm_cs sun_smooth_cs light_trace_cs light_calm_cs light_smooth_cs) do call :shader rays %%e 6_5 || exit /b 1
for %%e in (grow_cs sharpen_cs keep_cs) do call :shader fine %%e || exit /b 1
for %%e in (menu_vs menu_ps) do call :shader menu %%e || exit /b 1
for %%e in (stage_vs stage_ps) do call :shader stage %%e || exit /b 1
powershell -NoProfile -ExecutionPolicy Bypass -File tools\spv.ps1 || exit /b 1
cl /nologo /MP /O2 /W3 /I"%VULKAN_SDK%\Include" /Ideps\SDL3\include /Fobuild\ src\wr2.c src\log.c src\find.c src\nice2.c src\guests.c src\wr2car.c src\world.c src\n2track.c src\alps4.c src\nice1\nice1.c src\nice1\n1track.c src\nice1\n1car.c src\plate.c src\profile.c src\wr2front.c src\menu.c src\lan.c src\lobby.c src\pages.c src\campaign.c src\art.c src\bigfont.c src\media.c src\tables.c src\n2career.c src\arcade.c src\video.c src\films.c src\n1career.c src\wr2rest.c src\skin.c src\flags.c src\more.c src\n2pits.c src\n2grass.c src\n2trees.c src\n2sea.c src\n2river.c src\n2valley.c src\n2folk.c src\n2ambient.c src\sound.c src\music.c src\noise.c src\drift.c src\movers.c src\wr2extra.c src\tricks.c src\judge.c src\moment.c src\controls.c src\feel.c src\camera.c src\film.c src\setup.c src\photo.c src\effects.c src\fell.c src\water.c src\weather.c src\lamps.c src\night.c src\crash.c src\race.c src\arms.c src\armshape.c src\armlook.c src\career.c src\series.c src\gates.c src\guide.c src\wr2drive\physics.c src\wr2drive\damage.c src\wr2drive\drive_wr2.c src\wr2drive\rival.c src\wr2drive\traffic.c src\wr2streets.c src\finer.c src\dents.c src\drive.c src\ground.c src\loose.c src\nice2drive\drive_nice2.c src\nice2drive\nmath.c src\nice2drive\phys_step.c src\nice2drive\phys_wheel.c src\nice2drive\phys_contact.c src\draw_vulkan.c src\main.c /Fe%EXE% /Fm%EXE:.exe=.map% /link /SUBSYSTEM:WINDOWS deps\SDL3\lib\x64\SDL3.lib shell32.lib || exit /b 1
copy /y deps\SDL3\lib\x64\SDL3.dll build >nul
exit /b 0
:shader
set name=%2
set level=%3
if not defined level set level=6_1
"%VULKAN_SDK%\Bin\dxc.exe" -spirv -fspv-target-env=vulkan1.3 -O3 -fspv-entrypoint-name=main -T %name:~-2%_%level% -E %2 -Fo build\%2.spv src\%1.hlsl || exit /b 1
exit /b 0
