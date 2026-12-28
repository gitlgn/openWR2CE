# SPDX-License-Identifier: GPL-3.0-or-later
# Puts the compiled shaders of build\ into src\shader_spv.h.
$out = [Text.StringBuilder]::new(8000000)
[void]$out.Append("/* made by build.cmd from shader.hlsl; do not edit */`n#include <stdint.h>`n")
foreach ($n in 'ground_vs', 'ground_ps', 'object_vs', 'object_ps', 'glass_ps', 'fx_vs', 'fx_ps', 'sky_vs', 'sky_ps', 'rotor_ps', 'cast_vs', 'dark_vs', 'dark_ps', 'plant_vs', 'plant_ps', 'menu_vs', 'menu_ps', 'stage_vs', 'stage_ps',
    'ground2_vs', 'hole_ps', 'ground2_ps', 'object2_vs', 'object_hole_ps', 'object2_ps', 'rotor2_ps', 'grass_vs', 'grass_ps', 'around_ground_vs', 'around_ground_ps', 'around_object_vs', 'around_object_ps', 'around_sky_vs', 'around_sky_ps', 'car_ps', 'fx2_vs', 'fx2_ps', 'sky2_vs', 'sky2_ps', 'water_ps', 'wet_ps', 'fx_behind_ps', 'rain_vs', 'rain_ps', 'drops_vs', 'drops_ps', 'beams_ps', 'moves_ps', 'moved_vs', 'moved_ps', 'effects_cs', 'smooth_cs', 'down_cs', 'up_cs', 'merge_cs', 'steady_cs', 'tiles_cs', 'blur_cs', 'lens_cs', 'eyes_cs', 'final_ps',
    'ground_ray_ps', 'car_ray_ps', 'water_ray_ps', 'wet_ray_ps', 'sun_trace_cs', 'sun_calm_cs', 'sun_smooth_cs', 'light_trace_cs', 'light_calm_cs', 'light_smooth_cs', 'grow_cs', 'sharpen_cs', 'keep_cs') {
    $b = [IO.File]::ReadAllBytes("$PSScriptRoot\..\build\$n.spv")
    [void]$out.Append("static const uint32_t $n[] = {`n"); $words = [uint32[]]::new($b.Length / 4); [Buffer]::BlockCopy($b, 0, $words, 0, $b.Length); $k = 0
    foreach ($w in $words) { [void]$out.Append('0x').Append($w.ToString('x')).Append(','); if (++$k % 12 -eq 0) { [void]$out.Append("`n") } }
    if ($k % 12) { [void]$out.Append("`n") }
    [void]$out.Append("};`n")
}
[IO.File]::WriteAllText("$PSScriptRoot\..\src\shader_spv.h", $out.ToString())
