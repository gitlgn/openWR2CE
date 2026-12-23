@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem Builds build\openwr2ce.exe (64-bit) with Visual Studio 2022. Needs the Vulkan SDK (VULKAN_SDK, or the newest in C:\VulkanSDK)
rem and SDL3's package for Visual Studio unpacked as deps\SDL3.
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d %~dp0
if not defined VULKAN_SDK for /d %%d in (C:\VulkanSDK\*) do set VULKAN_SDK=%%d
if not exist build mkdir build
rem the shaders end up in src\shader_spv.h, which is kept in the repository so that Linux needs no shader compiler
for %%s in (ground object sky) do for %%k in (vs ps) do (
  "%VULKAN_SDK%\Bin\dxc.exe" -spirv -fspv-target-env=vulkan1.3 -O3 -T %%k_6_0 -E %%s_%%k -fspv-entrypoint-name=main -Fo build\%%s_%%k.spv src\shader.hlsl || exit /b 1
)
powershell -NoProfile -ExecutionPolicy Bypass -File tools\spv.ps1 || exit /b 1
cl /nologo /O2 /W3 /I"%VULKAN_SDK%\Include" /Ideps\SDL3\include /Fobuild\ src\wr2.c src\draw_vulkan.c src\main.c /Febuild\openwr2ce.exe /link /SUBSYSTEM:WINDOWS deps\SDL3\lib\x64\SDL3.lib shell32.lib || exit /b 1
copy /y deps\SDL3\lib\x64\SDL3.dll build >nul
