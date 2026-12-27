# SPDX-License-Identifier: GPL-3.0-or-later
# Puts the compiled shaders of build\ into src\shader_spv.h.
$out = @("/* made by build.cmd from shader.hlsl; do not edit */", "#include <stdint.h>")
foreach ($n in 'ground_vs', 'ground_ps', 'object_vs', 'object_ps', 'glass_ps', 'fx_vs', 'fx_ps', 'sky_vs', 'sky_ps', 'rotor_ps', 'cast_vs', 'dark_vs', 'dark_ps', 'plant_vs', 'plant_ps', 'menu_vs', 'menu_ps', 'stage_vs', 'stage_ps',
    'ground2_vs', 'hole_ps', 'ground2_ps', 'object2_vs', 'object_hole_ps', 'object2_ps', 'rotor2_ps', 'grass_vs', 'grass_ps', 'around_ground_vs', 'around_ground_ps', 'around_object_vs', 'around_object_ps', 'around_sky_vs', 'around_sky_ps', 'car_ps', 'fx2_vs', 'fx2_ps', 'sky2_vs', 'sky2_ps', 'water_ps', 'wet_ps', 'fx_behind_ps', 'rain_vs', 'rain_ps', 'drops_vs', 'drops_ps', 'beams_ps', 'moves_ps', 'moved_vs', 'moved_ps', 'effects_cs', 'smooth_cs', 'down_cs', 'up_cs', 'merge_cs', 'steady_cs', 'tiles_cs', 'blur_cs', 'lens_cs', 'eyes_cs', 'final_ps',
    'ground_ray_ps', 'car_ray_ps', 'water_ray_ps', 'wet_ray_ps', 'sun_trace_cs', 'sun_calm_cs', 'sun_smooth_cs', 'light_trace_cs', 'light_calm_cs', 'light_smooth_cs', 'grow_cs', 'sharpen_cs', 'keep_cs') {
    $b = [IO.File]::ReadAllBytes("$PSScriptRoot\..\build\$n.spv")
    $out += "static const uint32_t $n[] = {"
    for ($i = 0; $i -lt $b.Length; $i += 48) {
        $line = for ($k = $i; $k -lt [Math]::Min($i + 48, $b.Length); $k += 4) { '0x{0:x},' -f [BitConverter]::ToUInt32($b, $k) }
        $out += -join $line
    }
    $out += "};"
}
[IO.File]::WriteAllText("$PSScriptRoot\..\src\shader_spv.h", ($out -join "`n") + "`n")
