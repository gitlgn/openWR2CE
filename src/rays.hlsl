/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what needs a card that can follow rays: shadows that grow soft with distance, light from other things and the open
 * sky, mirror images of what is not in the picture. The modern look does without all of it on other cards. */
#define RAYS
#define car_ps car_ray_ps
#define water_ps water_ray_ps
#define wet_ps wet_ray_ps
#define ground2_ps ground_ray_ps
#include "modern.hlsl"

/* ---- shadows of the sun: one ray for each pixel to a spot on its disc. x: open, y: distance, z: how many frames, w: how far the nearest thing in between is */
float2 dice(uint2 px, uint k) { uint h = mixed(px.x * 1973u + px.y * 9277u + k * 26699u), n = spare; float2 r = float2(h & 65535, h >> 16) / 65536.; return frac(r + n * float2(.7548776662, .5698402910)); }
float3 around_axis(float3 a, float2 u, float wide)       /* within so wide a disc at distance 1 */
{
    float3 x = normalize(cross(a, abs(a.y) < .9 ? float3(0, 1, 0) : float3(1, 0, 0))), y = cross(a, x); float r = sqrt(u.x) * wide, t = u.y * 6.2832;
    return normalize(a + x * r * cos(t) + y * r * sin(t));
}
float3 spot(int2 px, int step, out float z)              /* the place that a pixel shows */
{
    float2 uv = (px * step + .5 * step) * screen.zw - jitter.xy; int2 at = min(px * step, int2(screen.xy) - 1); z = NEAR / max(depth_map[at], 1e-6);
    if (step > 1) uv = (at + .5) * screen.zw - jitter.xy;
    return (fwd.xyz + right.xyz * (uv.x * 2 - 1) + up.xyz * (1 - uv.y * 2)) * z;       /* from the eye */
}
float3 facing(int2 px, int step, float3 p, float z)      /* the side of a surface, out of its neighbours */
{
    int2 top = int2(screen.xy) / step - 1; float za, zb; float3 a = spot(min(px + int2(1, 0), top), step, za) - p, b = p - spot(max(px - int2(1, 0), 0), step, zb), c, d, n;
    a = abs(za - z) < abs(zb - z) ? a : b;
    c = spot(min(px + int2(0, 1), top), step, za) - p, d = p - spot(max(px - int2(0, 1), 0), step, zb), c = abs(za - z) < abs(zb - z) ? c : d;
    n = normalize(cross(a, c)); return dot(n, p) > 0 ? -n : n;
}
[numthreads(8, 8, 1)] void sun_trace_cs(uint3 id : SV_DispatchThreadID)
{
    int2 px = id.xy; float z, away = 0, open = 1; float3 p, n;
    if (any(px >= int2(screen.xy))) return;
    p = spot(px, 1, z);
    if (z < 7000) {
        n = facing(px, 1, p, z);
        if (dot(n, S) <= 0 && z < 1500) n = -n * .2;     /* blades, leaves: seen against the light */
        away = blocked(p + eye.xyz + n * (.12 + z * .0012) + S * (.1 + z * .001), around_axis(S, dice(px, 0), lerp(.009, .09, rain.z)), 12000, 1 + z * .002), open = away < 0;
    }
    sun_raw_out[px] = float4(open, min(z, 6e4), 0, open ? 0 : away);
}
/* over the frames */
[numthreads(8, 8, 1)] void sun_calm_cs(uint3 id : SV_DispatchThreadID)
{
    int2 px = id.xy, top = int2(screen.xy) - 1; float4 c, v, h = 0; float m = 0, q = 0, w = 0, n = 1, dev, r; int x, y; float2 uv;
    if (any(px > top)) return;
    c = sun_raw[px], v = moves_map[px], uv = (px + .5) * screen.zw - v.xy;
    for (y = -2; y <= 2; y++) for (x = -2; x <= 2; x++) { float4 s = sun_raw[clamp(px + int2(x, y), 0, top)]; float k = abs(s.y - c.y) < c.y * .03 + 1; m += s.x * k, q += s.x * s.x * k, w += k; }
    m /= w, dev = sqrt(max(q / w - m * m, 0)), r = m;
    if (draw.a && was_at.w > 0 && all(uv > 0) && all(uv < 1)) {
        float2 at = uv * screen.xy - .5, f = frac(at); int2 b = int2(floor(at)); float sum = 0;
        for (x = 0; x < 4; x++) { int2 o = int2(x & 1, x >> 1); float4 s = sun_past[clamp(b + o, 0, top)]; float k = (o.x ? f.x : 1 - f.x) * (o.y ? f.y : 1 - f.y) * (abs(s.y - v.w) < v.w * .05 + 2); h += s * k, sum += k; }
        if (sum > .05) h /= sum, n = min(h.z + 1, 14), r = lerp(clamp(h.x, m - dev * .75 - .02, m + dev * .75 + .02), c.x, 1 / n);
    }
    if (n < 2) r = m;
    sun_acc_out[px] = float4(r, c.y, n, dev);
}
/* and over the neighbours, where there is half shadow only */
[numthreads(8, 8, 1)] void sun_smooth_cs(uint3 id : SV_DispatchThreadID)
{
    int2 px = id.xy, top = int2(screen.xy) - 1; float4 c; float s = 0, w = 0; int x, y;
    if (any(px > top)) return;
    c = sun_acc[px];
    if (c.w < .01 && abs(c.x - .5) > .49) { sun_out[px] = float4(c.xy, 0, 0); return; }      /* all sun or all shadow, as most is */
    for (y = -2; y <= 2; y++) for (x = -2; x <= 2; x++) { float4 q = sun_acc[clamp(px + int2(x, y), 0, top)]; float k = exp(-(x * x + y * y) * .35 - abs(q.y - c.y) / (c.y * .01 + .3)); s += q.x * k, w += k; }
    sun_out[px] = float4(s / w, c.y, 0, 0);
}

/* ---- light from everywhere else: one ray for four pixels, anywhere into the half room before the surface */
[numthreads(8, 8, 1)] void light_trace_cs(uint3 id : SV_DispatchThreadID)
{
    int2 px = id.xy, top = int2(screen.xy) / 2 - 1; float z, l; float3 p, n, d, c; float2 u;
    if (any(px > top)) return;
    p = spot(px, 2, z);
    if (z > 9000) { light_raw_out[px] = float4(sky_light(float3(0, 1, 0)), min(z, 6e4)); return; }
    n = facing(px, 2, p, z), u = dice(px, 1);
    { float3 x = normalize(cross(n, abs(n.y) < .9 ? float3(0, 1, 0) : float3(1, 0, 0))), y = cross(n, x); float r = sqrt(u.x), t = u.y * 6.2832; d = normalize(x * r * cos(t) + y * r * sin(t) + n * sqrt(max(1 - u.x, 0)) + n * 1e-3); }
    c = seen_along(p + eye.xyz + n * (.15 + z * .002), d, z < 2500 ? 4000 : 1200, SOLID, .08, false);
    l = luma(c), c *= min(1, 5 / max(l, 1e-3));
    light_raw_out[px] = float4(c, min(z, 6e4));
}
[numthreads(8, 8, 1)] void light_calm_cs(uint3 id : SV_DispatchThreadID)
{
    int2 px = id.xy, top = int2(screen.xy) / 2 - 1, full = min(px * 2, int2(screen.xy) - 1); float4 c, v, h = 0; float n = 1; float2 uv; int x; float3 r;
    if (any(px > top)) return;
    c = light_raw[px], v = moves_map[full], uv = (full + .5) * screen.zw - v.xy, r = c.rgb;
    if (draw.a && was_at.w > 0 && all(uv > 0) && all(uv < 1)) {
        float2 at = uv * screen.xy * .5 - .25 - .5 + .25, f = frac(at); int2 b = int2(floor(at)); float sum = 0;
        for (x = 0; x < 4; x++) { int2 o = int2(x & 1, x >> 1), q = clamp(b + o, 0, top); float k = (o.x ? f.x : 1 - f.x) * (o.y ? f.y : 1 - f.y) * (abs(was_moves[min(q * 2, int2(screen.xy) - 1)].z - v.w) < v.w * .06 + 2); h += light_past[q] * k, sum += k; }
        if (sum > .05) h /= sum, n = min(h.a + 1, 32), r = lerp(h.rgb, c.rgb, 1 / n);
    }
    light_acc_out[px] = float4(r, n);
}
/* wider and wider over neighbours that lie in the same plane; draw.a = step, draw.b: 0 = from the frames, 1 = from pong, the last */
[numthreads(8, 8, 1)] void light_smooth_cs(uint3 id : SV_DispatchThreadID)
{
    static const float K[3] = {.375, .25, .0625}; int2 px = id.xy, top = int2(screen.xy) / 2 - 1; float z, w = 0; float3 p, n; float4 s = 0; int x, y;
    if (any(px > top)) return;
    p = spot(px, 2, z), n = facing(px, 2, p, z);
    for (y = -2; y <= 2; y++) for (x = -2; x <= 2; x++) {
        int2 q = clamp(px + int2(x, y) * int(draw.a), 0, top); float zq; float3 o = spot(q, 2, zq) - p; float4 c = draw.b ? light_pong[q] : light_acc[q];
        float k = K[abs(x)] * K[abs(y)] * exp(-abs(dot(o, n)) / (.25 + z * .004)) + 1e-6; s += c * k, w += k;
    }
    s /= w, s.a = draw.b == 0 ? light_acc[px].a : s.a;
    if (draw.b == 1) s.a = z;                            /* the last one goes by the distance, as effects does */
    if (draw.b == 1) light_out[px] = s; else light_pong_out[px] = s;
}
