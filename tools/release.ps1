# SPDX-License-Identifier: GPL-3.0-or-later
# openWR2CE - packs local\release\openwr2ce-<version>.zip: the program, its map (tells where a crash was), SDL3.dll, read-me files and licences.
# Nothing of the games. -NoBuild takes build\release.exe as it is. The player's own build\openwr2ce.exe is not touched.
param([switch]$NoBuild)
$ErrorActionPreference = 'Stop'
$r = Split-Path $PSScriptRoot
$v = (Select-String -Path "$r\src\version.h" -Pattern '#define VERSION "(.+)"').Matches[0].Groups[1].Value
if (!$NoBuild) {
    $env:EXE = 'build\release.exe'
    cmd /c "$r\build.cmd" | Select-String 'error|fatal'
    if ($LASTEXITCODE) { throw 'build failed' }
}
$out = "$r\local\release"; $name = "openwr2ce-$v"; $dir = "$out\$name"; $zip = "$out\$name.zip"
if (Test-Path $dir) { Remove-Item $dir -Recurse -Force }
New-Item -ItemType Directory -Force $dir | Out-Null
Copy-Item "$r\build\release.exe" "$dir\openwr2ce.exe"
Copy-Item "$r\build\release.map" "$dir\openwr2ce.map"
Copy-Item "$r\deps\SDL3\lib\x64\SDL3.dll" $dir
Copy-Item "$r\deps\SDL3\LICENSE.txt" "$dir\LICENSE-SDL3.txt"
Copy-Item "$r\LICENSE" "$dir\LICENSE.txt"
foreach ($f in 'README.txt', 'LIESMICH.txt') {           # with a BOM and Windows' line ends, for every editor
    $t = [IO.File]::ReadAllText("$r\release\$f").Replace('@VERSION@', $v) -replace "`r?`n", "`r`n"
    [IO.File]::WriteAllText("$dir\$f", $t, (New-Object Text.UTF8Encoding $true))
}
if (Test-Path $zip) { Remove-Item $zip -Force }
& "$env:SystemRoot\System32\tar.exe" -a -c -f $zip -C $out $name
if ($LASTEXITCODE) { throw 'zip failed' }
Get-Item $zip | Select-Object Name, Length
