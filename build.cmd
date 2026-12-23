@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem Builds build\openwr2ce.exe (64-bit) with Visual Studio 2022. Needs nothing but the Windows SDK.
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d %~dp0
if not exist build mkdir build
for %%s in (ground object sky) do (
  fxc /nologo /O3 /T vs_5_0 /E %%s_vs /Vn %%s_vs /Fh build\%%s_vs.h src\shader.hlsl >nul || exit /b 1
  fxc /nologo /O3 /T ps_5_0 /E %%s_ps /Vn %%s_ps /Fh build\%%s_ps.h src\shader.hlsl >nul || exit /b 1
)
cl /nologo /O2 /W3 /Ibuild /Fobuild\ src\wr2.c src\draw_d3d11.c src\main.c /Febuild\openwr2ce.exe /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup d3d11.lib dxguid.lib user32.lib shell32.lib ole32.lib || exit /b 1
