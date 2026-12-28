/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the modern look: linear light in HDR, shadow maps, ambient occlusion, light in the haze, reflections, grass blades.
 * Order: shadow maps, depth, effects (half size), opaque things and sky, water, bloom, final. */
#define PICTURE(n) pictures[(n) + (look >> 24 & 1) * 4096]        /* FINE: the finer ones stand behind the others */
#define PLACED(n, at, u, v) placed(n, at, u, v, p)
float4 placed(uint n, float2 at, float4 u, float4 v, float3 p);
#include "scene.hlsli"
#define NEAR 1.2                                         /* dm, as znear in draw_vulkan.c: a driver sits close to the windscreen */
#define SHADOWS 1
#define OCCLUSION 2
#define HAZE 4
#define REFLECTIONS 8
#define SURFACE 32
#define BLOOM 64
#define BEACH 256
#define RAIN 1024
#define GLASS_DROPS 2048
#define WAVES 4096
#define WIND 8192
#define LAMPLIGHT 16384
#define STEADY 32768
#define NATURAL 8388608
#define FINE 16777216
#define RELIEF 33554432
#define EYES 67108864
#define SURF 134217728
#define CITY 536870912
#define ALIVE 1073741824
#define ON(x) ((look & (x)) != 0)

[[vk::binding(0, 1)]] Texture2DArray<float> shadow_map;          /* the fifth: seen from above, for the rain */
[[vk::binding(1, 1)]] SamplerComparisonState shadow_smp;
[[vk::binding(2, 1)]] SamplerState clamp_smp;
[[vk::binding(3, 1)]] Texture2D<float> depth_map;
[[vk::binding(4, 1)]] Texture2D<float4> effects;         /* half size: occlusion, share of the sight line in the sun, distance */
[[vk::binding(5, 1)]] Texture2D<float4> behind;          /* the opaque picture, for water */
struct tuft { float3 p; uint w; };
[[vk::binding(6, 1)]] StructuredBuffer<tuft> tufts;
[[vk::binding(7, 1)]] Texture2D<float4> bloom;
[[vk::binding(8, 1)]] Texture2DMS<float4> hdr;
[[vk::binding(9, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> raw_out;
[[vk::binding(10, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> effects_out;
[[vk::binding(11, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> bloom_out[6];
[[vk::binding(14, 1)]] TextureCube<float4> around;       /* what a car mirrors */
[[vk::binding(12, 1)]] Texture2D<float4> picture;        /* the finished picture before bloom, one sample */

float3 lin(float3 c) { return pow(max(c, 0), 2.2); }
float luma(float3 c) { return dot(c, float3(.2126, .7152, .0722)); }
/* what grows: real leaves give back about 7 % of red, 11 % of green, 4 % of blue. The pictures' lime green is pulled there, what is yellow or red stays */
float3 living(float3 c, float much)
{
    if (!ON(NATURAL)) return c;
    float g = max(c.g, 1e-4), y = luma(c), lime = smoothstep(.12, .45, (g - c.b) / g) * smoothstep(1.03, .88, c.r / g) * much; float3 o = float3(clamp(c.r, g * .72, g * .90), g, max(c.b, g * .32));        /* grey and brown have as much red as green */
    o *= y / max(luma(o), 1e-4) * lerp(1, .54, smoothstep(.03, .28, y));
    return lerp(c, o, lime);
}
static const float3 S = sun_dir.xyz;
static const float3 SUN = lerp(luma(lin(2 * sun_col.rgb)), lin(2 * sun_col.rgb), .45) * 1.85;    /* the original adds light in display values: 2 x picture x light */
static const float3 AIR = lin(fog_col.rgb);
static const float3 DAY = lerp(1, float3(.062, .079, .115), night.x);      /* what is left of the sky's light */
#define NIGHT 1048576

/* ---- the weather (weather.c) */
[[vk::binding(15, 1)]] Texture2D<float4> drops;          /* the glass before the eye: shape of the drops, the same times their size */
uint mixed(uint x) { x ^= x >> 16, x *= 0x7feb352d, x ^= x >> 15, x *= 0x846ca68b; return x ^ x >> 16; }
float corner(int2 c) { return (mixed((uint)c.x * 73856093u ^ (uint)c.y * 19349663u) & 65535) / 65535.; }
float vnoise(float2 q)
{
    float2 i = floor(q), f = q - i; int2 c = int2(i); f = f * f * (3 - 2 * f);
    return lerp(lerp(corner(c), corner(c + int2(1, 0)), f.x), lerp(corner(c + int2(0, 1)), corner(c + int2(1, 1)), f.x), f.y);
}
/* gusts travel with the wind over everything it moves: 0 .. 1. Repeats after 60000 dm, as weather.c counts */
float gust(float2 q)
{
    float along = dot(q, wind.xy) - wind.w, across = dot(q, float2(-wind.y, wind.x));
    return saturate(.5 + .32 * sin(along * .010471976 + sin(across * .006) * 1.5) + .22 * sin(along * .02356194 + across * .013 + 1.3));
}
/* how far something that stands there is bent over at this height */
float3 bent(float3 p, float3 foot)
{
    float h = max(p.y - foot.y, 0), b = min(wind.z * (.2 + gust(foot.xz) + .18 * sin(right.w * 2.1 + foot.x * .1)) * .0011 * h * h, h * .25);
    return float3(p.x + wind.x * b, p.y - b * b / (2 * h + 1), p.z + wind.y * b);
}
/* the highest solid thing above a place, seen from the sky; leaves are not in it */
bool roof_over(float2 q, out float y)
{
    float4 a = mul(float4(q.x, 0, q.y, 1), roof); float2 t = float2(.5 + .5 * a.x, .5 - .5 * a.y); float d;
    y = -1e6;
    if (roof_y.x <= 0) return false;                     /* not drawn */
    if (any(t <= 0) || any(t >= 1)) return false;
    d = shadow_map.Load(int4(int2(t * 2048), 4, 0));
    if (d <= 0) return false;
    y = (d - .5) * roof_y.x + roof_y.y;
    return true;
}
float in_rain(float3 p)                                  /* 0 = under a bridge .. 1 = in the open; a car is too low to count */
{
    float r = 0, y; int k;
    for (k = 0; k < 5; k++) { float2 o = k == 4 ? 0 : float2(k & 1 ? 1 : -1, k & 2 ? 1 : -1) * 3.5; r += roof_over(p.xz + o, y) && y > p.y + 22 ? 0 : .2; }
    return r;
}
/* how much snow comes there: the wind drives it in below what is narrow or stands high on posts, not under a bridge or into a tunnel */
float in_snow(float3 p)
{
    float r = in_rain(p), y, s = 0; int k;
    if (r >= 1) return 1;
    for (k = 0; k < 12; k++) { float a = k * 2.0944 + (k / 3) * .5236, o = k < 6 ? 24 : 46; s += roof_over(p.xz + float2(cos(a), sin(a)) * o, y) && y > p.y + 22 ? 0 : k < 6 ? .07 : .12; }
    return max(r, saturate(s));
}
float puddle(float2 q)                                   /* as weather_puddle() */
{
    float from = .80 - .13 * rain.y;
    return smoothstep(from, from + .10, vnoise(q / 85) * .66 + vnoise(q / 27 + float2(7, 3)) * .34);
}
/* rings of falling drops, as a slope; d = how far away */
float2 drop_rings(float2 q, float d)
{
    float2 s = 0; int k; float near_ = saturate(1 - d / 700);
    if (near_ <= 0 || rain.x <= 0) return 0;
    for (k = 0; k < 3; k++) {
        float2 g = q / 4.6 + k * float2(.37, .61); int2 c = int2(floor(g)); uint h = mixed((uint)c.x * 73856093u ^ (uint)c.y * 19349663u ^ (uint)k * 83492791u);
        float t = right.w * 1.5 + (h & 255) / 255., f = frac(t), l, w; uint h2 = mixed(h + (uint)floor(t)); float2 o;
        if ((h2 & 255) / 255. > .25 + .75 * rain.x) continue;
        o = (g - floor(g) - (.3 + .4 * float2(h2 >> 8 & 255, h2 >> 16 & 255) / 255)) * 4.6, l = length(o) + 1e-3, w = l - f * 1.5;
        s += o / l * sin(w * 9) * exp(-w * w * 14) * (1 - f) * (1 - f);
    }
    return s * near_ * near_ * .32;
}
/* the waves a wheel sends through a puddle */
float2 wheel_rings(float2 q)
{
    float2 s = 0; int k;
    for (k = 0; k < 24; k++) if (rings[k].w > 0) {
        float2 o = q - rings[k].xy; float l = length(o) + 1e-3, t = rings[k].z, w = l - t * 13;
        if (l < 60) s += o / l * sin(w * 1.5) * exp(-w * w * .10) * exp(-t * 1.7) * rings[k].w;
    }
    return s * .5;
}
/* where puddles would stand there is ice under snow, as weather_ice() */
float ice(float3 p, float3 n) { return snow.y * smoothstep(.975, .995, n.y) * smoothstep(.67, .77, vnoise(p.xz / 85) * .66 + vnoise(p.xz / 27 + float2(7, 3)) * .34); }
float leafy(float3 c) { return smoothstep(-.03, .04, c.g - max(c.r * .92, c.b)); }        /* a flat picture of something that grows, not a mast or a fence */
static const float3 SNOW = float3(.80, .84, .90);
/* how much snow lies on something that faces there. worn: a road, where wheels have thinned it out */
float grassy(float3 c) { return smoothstep(.012, .05, c.g - max(c.r * .92, c.b)); }      /* beside the road nobody drives it thin */
float snow_on(float3 p, float3 n, float worn)
{
    float k, a, b;
    if (!ON(RAIN) || snow.y <= 0) return 0;
    k = snow.y * smoothstep(.38, .72, n.y);
    if (k <= 0) return 0;
    a = vnoise(p.xz / 43) * .5 + vnoise(p.xz / 11 + 5) * .3 + vnoise(p.xz / 2.7 + 9) * .2;
    b = smoothstep(0, .25, a + k * 1.6 - 1);
    if (n.y > .96) b = lerp(b, lerp(.18, .92, smoothstep(.30, .62, a)), worn);
    return k * b * in_snow(p);
}
/* x = how wet the ground is, y = how much of a puddle. A slope carries none */
float2 wet_at(float3 p, float3 n)
{
    float w, soft = M.mode == 0 || M.gain > 1.5 ? .35 : 1;               /* meadow and sand swallow it; gain: those of the older games */
    if (ON(RAIN) && snow.y > 0 && M.mode != 112 && soft == 1) { w = ice(p, n) * in_rain(p); if (rain.y <= 0) return float2(.2, .62) * w; } else w = 0;
    if (!ON(RAIN) || rain.y <= 0 || M.mode == 112) return 0;
    w = rain.y * in_rain(p) * saturate(n.y * 2 - .6);
    return float2(w * soft, saturate(w * 2 - .6) * smoothstep(.975, .995, n.y) * saturate(puddle(p.xz) * 1.6 - (1 - soft) * 1.1));
}

/* ---- sky */
#define HEAVEN .22                                        /* as in draw_vulkan.c */
float3 old_sky(float3 d, float lod)                       /* N.I.C.E. 1's picture of its night: four times round, from 10 below the horizon to 48.5 above at 100 */
{
    const float up = (d.y / max(length(d.xz), .01) * 100 + 10) / 58.5; const float2 at = float2(atan2(d.x, d.z) * (4 / 6.2831853), 1 - clamp(up, .02, .98));
    const uint k = uint(night.y); const float3 c = lin(pictures[k].SampleLevel(smp, at, lod).rgb), all = lin(pictures[k].SampleLevel(smp, float2(at.x, .2), 7).rgb);
    return lerp(c, all * .5, smoothstep(.75, 1.6, up)) * HEAVEN;
}
float3 sky_mix(float3 d, float4 cloud)
{
    float h = saturate(d.y), s = saturate(dot(d, S)); float warm = saturate(sun_col.r - sun_col.b);
    float3 c = lerp(AIR * 1.15, lerp(float3(.06, .19, .56), float3(.09, .125, .17), saturate(warm * 2)) * DAY, pow(h, .55));
    float3 k = lin(cloud.rgb) * lin(cloud.rgb) * lerp(2.1 + 1.6 * pow(s, 6), 1.3 + 1.5 * pow(s, 90), night.x) * lerp(1, SUN / max(luma(SUN), .01), .25) * DAY;
    c = night.y > 0 ? old_sky(d, 0) : lerp(c, k, cloud.a * smoothstep(.0, .25, d.y));
    if (rain.z > 0) {                                    /* a closed cover of cloud, darker and lighter, that drifts with the wind */
        float2 q = d.xz / (h + .16) * 2.2 + wind.w / 6000 * float2(wind.x, wind.y); float g = vnoise(q + 50) * .6 + vnoise(q * 2.7 + 90) * .28 + vnoise(q * 6.1 + 20) * .12;
        c = lerp(c, AIR * lerp(1.05, lerp(.55, 1.15, smoothstep(.25, .75, g)), smoothstep(0, .3, h)), rain.z);
    }
    return c + SUN * (pow(s, 6) * .035 + pow(s, 60) * .14) * (1 - rain.z);            /* without the sun itself: mirrors bring their own glint, which knows the shadow */
}
float2 cloud_at(float3 d) { return d.xz / (saturate(d.y) + .12) * .16 + .5; }
float3 land_far(float3 c, float3 d, float lod)            /* N.I.C.E. 1 by day: the land in the picture of its sky, a little higher than there, for our horizon is higher. Its foot is lost in the haze */
{
    if (night.z <= 0 || lod > 4.5 || d.y > .65 * length(d.xz)) return c;
    const float up = (d.y / max(length(d.xz), .01) * 100 + 1.5) / 58.5; const float4 q = pictures[uint(night.z)].SampleLevel(smp, float2(atan2(d.x, d.z) * (4 / 6.2831853), 1 - clamp(up, .02, .98)), lod);
    return lerp(c, lerp(lin(q.rgb) * (SUN * .34 + AIR * .55), AIR, .28 + .5 * exp(-max(d.y, 0) * 90)), q.a * step(up, .95));
}
float3 sky_seen(float3 d, float lod) { d.y = max(d.y, .01); return lerp(min(land_far(sky_mix(d, pictures[sky_picture].SampleLevel(smp, cloud_at(d), lod)), d, lod), 6), AIR * .85, snow.z * .92); }     /* in a mirror */
float3 sky_light(float3 n) { return lerp(AIR * .5 * (.4 + .6 * luma(SUN) / 3) * (1 + snow.y), lerp(AIR, float3(.16, .27, .50) * DAY, .45) * .95, n.y * .5 + .5); }           /* on something without baked light */

/* ---- shadows */
float shadow_tap(float2 uv, int c, float z) { return shadow_map.SampleCmpLevelZero(shadow_smp, float3(uv, c), z); }
float in_cascade(float3 p, float3 n, int c)
{
    float4 q = mul(float4(p + n * cascade_texel[c] * 1.5, 1), cascade[c]); float2 uv = float2(.5 + .5 * q.x, .5 - .5 * q.y); float r = 0, t = 1. / 2048; int x, y;
    for (y = -1; y <= 1; y++) for (x = -1; x <= 1; x++) r += shadow_tap(uv + float2(x, y) * t * 1.2, c, q.z);
    return r / 9;
}
/* 1 = in the sun; baked = what the original's makers calculated, used far away */
float sunlit(float3 p, float3 n, float baked)
{
    float z = dot(p - eye.xyz, fwd.xyz), r, f; int c = 0;
    if (!ON(SHADOWS)) return baked;
    while (c < 4 && z > cascade_end[c]) c++;
    if (c == 4) return baked;
    r = in_cascade(p, n, c), f = saturate((z / cascade_end[c] - .85) / .15);
    if (f > 0) r = lerp(r, c == 3 ? baked : in_cascade(p, n, c + 1), f);
    return r;
}

/* ---- effects at a pixel, taken from the half size with regard to the distance */
float2 effect(float4 pos, float z)
{
    float2 at = pos.xy * .5 - .5, f = frac(at); int2 b = int2(at), top = int2(screen.xy) / 2 - 1; float3 sum = 0; int k;
    for (k = 0; k < 4; k++) {
        int2 o = int2(k & 1, k >> 1); float4 e = effects[clamp(b + o, 0, top)];
        float w = (o.x ? f.x : 1 - f.x) * (o.y ? f.y : 1 - f.y) / (.02 + abs(e.z - z) / z) + 1e-5;
        sum += float3(e.xy, 1) * w;
    }
    return sum.xy / sum.z;
}
/* fog as thick as in N.I.C.E. 2: half of a thing is gone at 27 m, all but 4 % at 126 m */
#define FOG_AIR (AIR * .95 + SUN * .06)
float3 fogged(float3 c, float d) { return snow.z > 0 ? lerp(FOG_AIR, c, exp(-d * snow.z / 395)) : c; }
/* haze: thicker near the ground, shining towards the sun where the sun gets into it */
/* sand that the wind carries over the ground in the deserts of N.I.C.E. 1 */
static const float3 SAND = float3(.60, .43, .25);
float2 with_wind(float2 q) { return float2(dot(q, wind.xy) - right.w * 130, dot(q, float2(-wind.y, wind.x))); }
float veils(float2 q) { q = with_wind(q); return smoothstep(.30, .80, vnoise(float2(q.x / 330, q.y / 95 + sin(q.x * .008) * .5)) * .65 + vnoise(float2(q.x / 90 + 7, q.y / 38)) * .35); }
float3 sanded(float3 c, float3 p, float sun)
{
    float3 v = p - eye.xyz; float d = length(v), ground = min(eye.y - 13, p.y), a = max(eye.y - ground, 0), b = max(p.y - ground, 0), k = b - a, low, high, much;
    k = abs(k) < .5 ? .5 : k, b = a + k;
    low = (exp(-a / 11) - exp(-b / 11)) * 11 / k, high = (exp(-a / 130) - exp(-b / 130)) * 130 / k;
    much = low * min(d, 2500) * .0011 * (veils(eye.xz + v.xz * min(1, 1500 / d) * .35) * .6 + veils(eye.xz + v.xz * min(1, 1500 / d) * .8)) + high * d * .00011;
    return lerp(c, SAND * (SUN * .33 * (.35 + .65 * sun) + AIR * .8), (1 - exp(-much)) * snow.w * .8);
}
/* thin bands that snake over the road, and what has come to rest in its corners */
float drift(float2 q)
{
    float2 w = with_wind(q); float a = vnoise(float2(w.x / 120, w.y / 17 + sin(w.x * .021 + w.y * .01) * 1.1)), b = vnoise(float2(w.x / 46 + 3, w.y / 6.5 + a * 2));
    return saturate(smoothstep(.52, .86, a * .62 + b * .38) * .75 * (.45 + .55 * veils(q)) + smoothstep(.62, .86, vnoise(q / 60) * .7 + vnoise(q / 13) * .3) * .35);
}
float3 haze(float3 c, float3 p, float sun)
{
    if (snow.w > 0) c = sanded(c, p, sun);
    float3 v = p - eye.xyz; float d = length(v), s = saturate(dot(v / d, S)), low, t; float3 air;
    c = fogged(c, d);
    if (!ON(HAZE)) { d *= eye.w; return lerp(AIR, c, exp(-d * d)); }
    if (snow.z > .5) return c;                                /* nothing else is seen in it */
    low = saturate(exp(-max(max(p.y, eye.y) - sun_dir.w, 0) / 900));
    t = exp(-d * eye.w * (.10 + .22 * low) - pow(d * eye.w * .7, 2));
    air = AIR * (.62 + .2 * sun) + SUN * (.045 + .10 * pow(s, 4) + .22 * pow(s, 24)) * lerp(.15, 1, sun);
    c = c * t + air * (1 - t);
    return c + SUN * (.002 + .035 * pow(s, 5)) * saturate(d / 2500) * sun * sun;                    /* beams between trees and houses */
}

/* ---- surfaces */
float ggx_of(float3 s, float3 n, float3 v, float rough, float f0)      /* mirror image of a light that lies there, already with n.l */
{
    float3 h = normalize(s - v); float a = rough * rough, nh = saturate(dot(n, h)), nl = saturate(dot(n, s)), nv = saturate(-dot(n, v)) + 1e-3, d = nh * nh * (a * a - 1) + 1, k = a * .5;
    return a * a / (3.14 * d * d) * (f0 + (1 - f0) * pow(1 - saturate(dot(h, s)), 5)) / (4 * (nl * (1 - k) + k) * (nv * (1 - k) + k)) * nl;
}
float ggx(float3 n, float3 v, float rough, float f0) { return ggx_of(S, n, v, rough, f0); }      /* the sun */

/* ---- the lamps of the cars (lamps.c) */
uint4 lamps_near(float2 uv) { int2 t = clamp(int2(uv * float2(32, 18)), 0, int2(31, 17)); return ON(LAMPLIGHT) ? lamp_tiles[t.y * 32 + t.x] : 0; }
int next_lamp(inout uint4 m) { int k = m.x ? 0 : m.y ? 1 : m.z ? 2 : 3, b; if (!m[k]) return -1; b = firstbitlow(m[k]), m[k] &= m[k] - 1; return k * 32 + b; }
/* a dipped headlight: a bright spot that reaches far, a wide carpet before the car, and a sharp edge above which it is dark, rising to the outside */
float beam(float x, float y)
{
    float hot = exp(-x * x / .022 - (y + .045) * (y + .045) / .0016), carpet = .34 * exp(-x * x / .30) * exp(min(y, 0) / .22);
    return (hot + carpet) * smoothstep(.006, -.022, y - clamp(x, 0, .3) * .16) + .022 * exp(-(x * x + y * y) / .3);
}
/* how much of it gets there; to = the way to the lamp, not yet of length 1 */
float3 lamp_light(int k, float3 p, out float3 to)
{
    float4 a = lamps[k].at, f = lamps[k].dir, r = lamps[k].side; float d2, d, z, w;
    to = a.xyz - p, d2 = dot(to, to), d = sqrt(d2), w = saturate(1 - d2 * d2 / (a.w * a.w * a.w * a.w));
    if (w <= 0) return 0;
    z = -dot(to, f.xyz);
    if (f.w < 0) return lamps[k].col.rgb * smoothstep(f.w + 1.001, lerp(f.w + 1.001, 1, .45), z / d) * w * w / (d2 * .012 + .25);
    if (f.w > 0) { if (z <= .5) return 0; float x = -dot(to, r.xyz) / z, y = -dot(to, cross(f.xyz, r.xyz)) / z, high = saturate((a.w - 900) / 1800);          /* one that reaches farther than 90 m is on high beam */
        return lamps[k].col.rgb * (beam(x, y) + high * (1.6 * exp(-x * x / .035 - (y + .005) * (y + .005) / .0035) + .16 * exp(-x * x / .30 - y * y / .03))) * w * w / (d2 * lerp(.5e-4, .16e-4, max(high, night.x * .65)) + .22); }
    return lamps[k].col.rgb * saturate(z / d + .15) * w * w / (d2 * .012 + .25);
}
float lamp_open(int k, float3 p)                         /* 0 = something stands before it */
{
    int c = (int)lamps[k].side.w; float4 q; float2 uv; float r = 0; int i;
    if (c < 0 || !ON(SHADOWS)) return 1;
    q = mul(float4(p, 1), lamp_views[c]);
    if (q.w < 5) return 1;
    uv = float2(.5 + .5 * q.x / q.w, .5 - .5 * q.y / q.w);
    if (any(abs(uv - .5) > .498)) return 1;
    for (i = 0; i < 4; i++) r += shadow_tap(uv + (float2(i & 1, i >> 1) - .5) * 1.4 / 2048, 5 + c, q.z / q.w * 1.003);
    return r * .25;
}
float lamp_open1(int k, float3 p)                        /* the same with one look, for the air */
{
    int c = (int)lamps[k].side.w; float4 q; float2 uv;
    if (c < 0 || !ON(SHADOWS)) return 1;
    q = mul(float4(p, 1), lamp_views[c]), uv = float2(.5 + .5 * q.x / q.w, .5 - .5 * q.y / q.w);
    return q.w < 5 || any(abs(uv - .5) > .498) ? 1 : shadow_tap(uv, 5 + c, q.z / q.w);
}
/* on a surface: diffuse, and its mirror image */
float3 lamplight(float4 pos, float3 p, float3 g, float3 n, float3 v, float3 c, float rough, float f0)
{
    uint4 m = lamps_near(pos.xy * screen.zw); float3 sum = 0, l, e; int k;
    while ((k = next_lamp(m)) >= 0) {
        e = lamp_light(k, p, l); float d = length(l); l /= max(d, .01);
        if (max(e.r, max(e.g, e.b)) < .003 || dot(g, l) <= 0) continue;
        e *= lamp_open(k, p + g * (.25 + d * .0035));
        float nl = saturate(dot(n, l)), mirrored = 0, apart = lamps[k].dir.w;
        if (f0 > 0) {
            if (apart > 0 && d < 60 * apart) { float3 m = lamps[k].side.xyz * apart / max(d, 1); mirrored = .5 * (min(ggx_of(normalize(l + m), n, v, rough, f0), 30) + min(ggx_of(normalize(l - m), n, v, rough, f0), 30)); }
            else mirrored = min(ggx_of(l, n, v, rough, f0), 30);
        }
        sum += e * (c * (lamps[k].dir.w > 0 ? sqrt(nl) * .55 + nl * .1 : nl)          /* rough ground throws light that comes in flat back to where it came from */ + (f0 > 0 ? mirrored : 0));
    }
    return sum;
}
/* in the air: drops, spray, haze. ahead: how much is thrown on along its way */
float3 lamplit_air(float2 uv, float3 p, float3 v, float ahead)
{
    uint4 m = lamps_near(uv); float3 sum = 0, l, e; int k;
    while ((k = next_lamp(m)) >= 0) {
        if (lamps[k].dir.w == 0 && ahead == 1) continue;                      /* tail lamps make no beams */
        e = lamp_light(k, p, l);
        if (max(e.r, max(e.g, e.b)) < .003) continue;
        if (lamps[k].dir.w < 0) e *= .45;                /* there are many of them in a row */
        sum += min(e, 8) * lamp_open1(k, p) * lerp(1, .35 + 6 * pow(saturate(dot(normalize(l), v)), 8), ahead);
    }
    return sum;
}
/* relief out of the picture's brightness: dark = deep */
/* a picture laid on from above is drawn out to streaks on a steep wall: there it comes from the side */
/* the rocks' pictures are spread over 30 m: such ones get their own small structure once more, 7 times as fine, without its mean */
float4 taken(uint n, float2 at, float2 gx, float2 gy, float much)
{
    float4 c = PICTURE(n).SampleGrad(smp, at, gx, gy);
    if (much > 0) { float2 q = float2(at.x * .8 - at.y * .6, at.x * .6 + at.y * .8) * 7.3; float d = luma(PICTURE(n).SampleGrad(smp, q, gx * 7.3, gy * 7.3).rgb) / max(luma(PICTURE(n).SampleLevel(smp, q, 7).rgb), .04); c.rgb *= lerp(1, clamp(d, .45, 1.8), much); }
    return c;
}
static float3 wall = 0;                                  /* the normal; 0 = leave it as it is */
float4 placed(uint n, float2 at, float4 u, float4 v, float3 p)
{
    if (!any(wall)) return PICTURE(n).Sample(smp, at);
    float3 px = ddx(p), py = ddy(p), f = cross(u.xyz, v.xyz), w = wall * wall; float s = length(u.xyz), t = length(v.xyz), much = smoothstep(.72, .42, abs(dot(wall, f)) / max(length(f), 1e-9)), own = smoothstep(.009, .005, s) * .75; float2 gx = ddx(at), gy = ddy(at); float4 c = 0;
    if (much < 1) c = taken(n, at, gx, gy, own);
    if (much > 0) {
        float k = saturate((w.x / max(w.x + w.z, 1e-6) - .5) * 5 + .5); float4 a = 0, b = 0;
        if (k > 0) a = taken(n, float2(p.z * s, -p.y * t), float2(px.z * s, -px.y * t), float2(py.z * s, -py.y * t), own);
        if (k < 1) b = taken(n, float2(p.x * s, -p.y * t), float2(px.x * s, -px.y * t), float2(py.x * s, -py.y * t), own);
        c = lerp(c, lerp(b, a, k), much);
    }
    return c;
}
/* finer than any picture: 3 cm, 1.4 cm, 6 mm; each only where a pixel is small enough. -.5 .. .5 */
float grit(float3 p, float3 n)
{
    float3 a = abs(n); float2 q = a.y > .6 ? p.xz : a.x > a.z ? p.zy : p.xy; float size = max(length(ddx(p)), length(ddy(p))), h = 0; int k;
    static const float3 step_ = float3(3.1, 7.3, 17), part = float3(.40, .35, .35);
    [unroll] for (k = 0; k < 3; k++) { float much = part[k] * saturate(1.4 - size * step_[k] * 1.6); if (much > 0) h += (vnoise(q * step_[k] + k * 17.3) - .5) * much; }
    return h;
}
float3 relief(float3 p, float3 n, float h, float strength)
{
    float3 x = ddx(p), y = ddy(p), a = cross(y, n), b = cross(n, x); float det = dot(x, a), size = max(length(x), length(y));
    float2 g = float2(ddx_fine(h), ddy_fine(h)) * strength * saturate(1.2 - size * 1.5);
    return normalize(abs(det) * n - sign(det) * (g.x * a + g.y * b));
}

/* a house's window that is lit or not, as a whole: its picture says for each spot where the middle of its window is (night.c). wide: of a pixel, in parts of the picture */
/* N.I.C.E. 1: what its second picture of a house shows by night. In the Sci-Fi city the lamps in it really shine; what is dark there stays so */
/* the same by day: the lamps in its tunnels (2) and the panes in their roofs (3) */
/* 4 = glass of a tunnel's lamp of N.I.C.E. 2, 5 = of a street lamp there */
float3 by_day(float3 c, float kind) { if (kind > 3.5) return kind < 4.5 && (int(night.w) & 1) ? c * 3.5 : 0; c = kind > 2.5 ? c : lerp(c, luma(c) * float3(1.2, 1.0, .76), .6); return (int(night.w) & 1) && kind > 1.5 ? c * (kind > 2.5 ? 1 : 4) : 0; }
float3 by_night(float3 c, float city) { if (city > 3.5) return (city < 4.5 ? int(night.w) & 1 : ON(CITY)) ? c * 3.5 : 0; return c * night.x * (ON(CITY) && city > .5 ? .5 + 5 * smoothstep(.05, .5, max(c.r, max(c.g, c.b))) : city > 1.5 ? 0 : .5); }
float3 window_light(uint pic, float2 uv, float3 p, float3 along_u, float3 along_v, float bright, float wide)
{
    if (!pic || !ON(NIGHT)) return 0;
    uint w, h; float4 s; float2 tile = floor(uv), at = uv - tile; float3 mid; uint k; float lit;
    pictures[NonUniformResourceIndex(pic)].GetDimensions(w, h), s = pictures[NonUniformResourceIndex(pic)].Load(int3(min(int2(at * float2(w, h)), int2(w, h) - 1), 0));
    if (s.a < .5) return 0;
    mid = p + along_u * (s.x - at.x) + along_v * (s.y - at.y);                  /* the same for all of the window */
    k = mixed(uint(int(tile.x) * 7919 + int(tile.y) * 104729) ^ uint(s.x * 255 + .5) * 2654435u ^ uint(s.y * 255 + .5) * 40503u ^ uint(int(floor(mid.x / 190) * 31 + floor(mid.z / 190) * 1009)) * 97u);
    lit = (k & 1023) / 1023.;
    if (wide * w > 12) return float3(1, .66, .34) * .05 * night.x;               /* far away they flow together */
    if (lit > .34) return 0;
    { float t = (k >> 10 & 255) / 255., much = .25 + .75 * ((k >> 18 & 255) / 255.); float3 c = t < .72 ? lerp(float3(1, .56, .22), float3(1, .74, .44), t / .72) : t < .92 ? float3(1, .90, .72) : float3(.45, .62, 1); return c * much * (.45 + 1.1 * bright) * .85 * night.x; }
}
float3 far_haze(float3 c, float3 p) { float d = length(p - around_at.xyz) * eye.w; return lerp(AIR, fogged(c, d / eye.w), exp((-d * .2 - d * d * .5) * (1 - snow.z))); }

/* ---- rays (rays.hlsl). The list of parts says where a ray's triangle is found */
#define RAY_SHADOWS 131072
#define RAY_LIGHT 262144
#define RAY_MIRROR 524288
[[vk::binding(33, 1)]] Texture2D<float4> sun_map;        /* x: how much of the sun is seen, y: distance */
[[vk::binding(34, 1)]] Texture2D<float4> light_map;      /* half size: light from everywhere else, a: distance */
/* as sunlit(), out of the rays' picture; at an edge from the neighbour that is as far away */
float sun_at(float4 pos, float z, float3 p, float3 n, float baked)
{
    int2 px = int2(pos.xy), top = int2(screen.xy) - 1; float2 a; int k; float off;
    if (!ON(RAY_SHADOWS) || z > 6500) return sunlit(p, n, baked);
    a = sun_map[px].xy, off = abs(a.y - z);
    if (off > z * .01 + .5) for (k = 0; k < 4; k++) { float2 b = sun_map[clamp(px + (k < 2 ? int2(k * 2 - 1, 0) : int2(0, k * 2 - 5)), 0, top)].xy; if (abs(b.y - z) < off) off = abs(b.y - z), a = b; }
    if (off > z * .05 + 4) return sunlit(p, n, baked);
    return z > 5500 ? lerp(a.x, sunlit(p, n, baked), (z - 5500) / 1000) : a.x;
}
float3 light_at(float4 pos, float z)
{
    float2 at = pos.xy * .5 - .5, f = frac(at); int2 b = int2(at), top = int2(screen.xy) / 2 - 1; float4 sum = 0; int k;
    for (k = 0; k < 4; k++) { int2 o = int2(k & 1, k >> 1); float4 e = light_map[clamp(b + o, 0, top)]; sum += float4(e.rgb, 1) * ((o.x ? f.x : 1 - f.x) * (o.y ? f.y : 1 - f.y) / (.02 + abs(e.a - z) / z) + 1e-5); }
    return sum.rgb / sum.a;
}
#ifdef RAYS
struct ray_part { uint kind, first, base, mat; };
[[vk::binding(27, 1)]] StructuredBuffer<ray_part> ray_parts;
[[vk::binding(28, 1)]] ByteAddressBuffer ground_v;
[[vk::binding(29, 1)]] ByteAddressBuffer ground_i;
[[vk::binding(30, 1)]] ByteAddressBuffer thing_v;
[[vk::binding(31, 1)]] ByteAddressBuffer thing_i;
[[vk::binding(32, 1)]] ByteAddressBuffer car_v;
[[vk::binding(35, 1)]] Texture2D<float4> sun_raw;
[[vk::binding(36, 1)]] Texture2D<float4> sun_acc;
[[vk::binding(37, 1)]] Texture2D<float4> sun_past;
[[vk::binding(38, 1)]] Texture2D<float4> light_raw;
[[vk::binding(39, 1)]] Texture2D<float4> light_acc;
[[vk::binding(40, 1)]] Texture2D<float4> light_past;
[[vk::binding(41, 1)]] Texture2D<float4> light_pong;
[[vk::binding(42, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> sun_raw_out;
[[vk::binding(43, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> sun_acc_out;
[[vk::binding(44, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> sun_out;
[[vk::binding(45, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> light_raw_out;
[[vk::binding(46, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> light_acc_out;
[[vk::binding(47, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> light_pong_out;
[[vk::binding(48, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> light_out;
[[vk::binding(49, 1)]] RaytracingAccelerationStructure world;
#define SOLID 1
#define SEEN_THROUGH 2
#define SHADES 4
uint4 unpack4(uint x) { return uint4(x, x >> 8, x >> 16, x >> 24) & 255; }
struct corner3 { float3 p[3], n; float2 uv, t[3]; float4 blend, light; };
/* the three corners of a triangle, and what lies between them at the place that was hit */
corner3 find(ray_part r, uint tri, float2 b, bool all_)
{
    corner3 c; uint k; float w[3] = {1 - b.x - b.y, b.x, b.y}; c.n = 0, c.uv = 0, c.blend = 0, c.light = 0;
    for (k = 0; k < 3; k++) {
        uint at; float2 uv;
        if (r.kind == 0) {
            at = ground_i.Load((r.first + tri * 3 + k) * 4) * 32, uv = asfloat(ground_v.Load2(at + 16));
            if (all_) c.p[k] = asfloat(ground_v.Load3(at)), c.n += (unpack4(ground_v.Load(at + 12)).zyx / 127.5 - 1) * w[k], c.blend += unpack4(ground_v.Load(at + 24)) / 255. * w[k], c.light += unpack4(ground_v.Load(at + 28)).zyxw / 255. * w[k];
        } else if (r.kind == 1) {
            at = (r.base + thing_i.Load((r.first + tri * 3 + k) * 4)) * 60, uv = asfloat(thing_v.Load2(at + 24));
            if (all_) c.p[k] = asfloat(thing_v.Load3(at)), c.n += asfloat(thing_v.Load3(at + 12)) * w[k], c.light += asfloat(thing_v.Load4(at + 44)) * w[k];
        } else {
            at = (r.first + tri * 3 + k) * 60, uv = asfloat(car_v.Load2(at + 24));
            if (all_) c.p[k] = asfloat(car_v.Load3(at)), c.n += asfloat(car_v.Load3(at + 12)) * w[k];
        }
        c.uv += uv * w[k], c.t[k] = uv;
    }
    return c;
}
bool full(uint part, uint tri, float2 b, float lod)      /* or has the picture a hole there */
{
    ray_part r = ray_parts[part]; float a = pictures[NonUniformResourceIndex(materials[r.mat].t1)].SampleLevel(smp, find(r, tri, b, false).uv, lod).a;
    return a > .5;
}
#define FOLLOW(q, lod) while (q.Proceed()) if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE && full(q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics(), lod)) q.CommitNonOpaqueTriangleHit()
/* how far away something solid stands on this way, -1 = nothing */
float blocked(float3 p, float3 d, float far_, float lod)
{
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q; RayDesc r; r.Origin = p, r.Direction = d, r.TMin = 0, r.TMax = far_;
    q.TraceRayInline(world, 0, SHADES, r); FOLLOW(q, lod);
    return q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? q.CommittedRayT() : -1;
}
float4 layer(uint t, float2 uv, float size) { uint w, h; pictures[NonUniformResourceIndex(t)].GetDimensions(w, h); return pictures[NonUniformResourceIndex(t)].SampleLevel(smp, uv, max(log2(size * max(w, h)), 0)); }        /* size: how much of the picture the ray's width covers */
/* the light that comes from there. wide: how much the ray opens per dm; sharp = for a mirror, else for soft light */
float3 seen_along(float3 p, float3 d, float far_, uint mask, float wide, bool sharp)
{
    RayQuery<RAY_FLAG_NONE> q; RayDesc r; r.Origin = p, r.Direction = d, r.TMin = 0, r.TMax = far_;
    q.TraceRayInline(world, 0, mask, r); FOLLOW(q, sharp ? 0 : 3);
    if (q.CommittedStatus() != COMMITTED_TRIANGLE_HIT) return sharp ? far_haze(sky_seen(d, saturate(wide * 10) * 6), p + d * far_ * (d.y > 0 ? 0 : 1)) : sky_light(d) * lerp(.35, 1.12, smoothstep(-.12, .12, d.y));
    ray_part part = ray_parts[q.CommittedInstanceID() + q.CommittedGeometryIndex()]; material m = materials[part.mat]; corner3 c = find(part, q.CommittedPrimitiveIndex(), q.CommittedTriangleBarycentrics(), true);
    float t = q.CommittedRayT(), across = t * wide + .01, sun = 0, nl; float3 at = p + d * t, n, g, col, open, e1, e2; float3x4 to = q.CommittedObjectToWorld3x4();
    e1 = mul((float3x3)to, c.p[1] - c.p[0]), e2 = mul((float3x3)to, c.p[2] - c.p[0]), g = cross(e1, e2);
    float area = length(g), scale = sqrt(abs((c.t[1].x - c.t[0].x) * (c.t[2].y - c.t[0].y) - (c.t[1].y - c.t[0].y) * (c.t[2].x - c.t[0].x)) / max(area, 1e-6)) * across; g = g / max(area, 1e-9); if (dot(g, d) > 0) g = -g;
    n = mul((float3x3)to, c.n), n = dot(n, n) > 1e-6 ? normalize(n) : g; if (dot(n, g) < 0) n = -n;
    if (part.kind == 0) {
        const int sea_ = ON(SURF) && m.damp >= 4 && m.damp < 64 ? m.damp : 0;
        float4 w = float4(at, 1), x = layer(m.t1, m.mode == 0 || m.mode == 224 ? float2(dot(w, m.u1), dot(w, m.v1)) : c.uv, m.mode == 0 ? across * length(m.u1.xyz) : scale); float2 k = float2(edge(c.blend.z), edge(c.blend.x)); col = sea_ & 4 ? float3(.50, .43, .33) : x.rgb;
        if (m.mode == 224 || (m.damp == 64 && abs(n.y) > .8)) {                             /* water */
            col = float3(.012, .045, .05) * (SUN * .5 + .5), nl = .02 + .98 * pow(1 - saturate(-d.y), 5);
            return far_haze(lerp(col, sky_seen(reflect(d, float3(0, 1, 0)), 3), nl), at);
        }
        if (m.t2 && k.x > 0) { bool flat_ = m.mode == 0 || m.mode == 80 || m.mode == 160; float4 v = flat_ ? w : float4(c.uv, 0, 1), y = layer(m.t2, float2(dot(v, m.u2), dot(v, m.v2)), flat_ ? across * length(m.u2.xyz) : scale); if (sea_ & 8) y = float4(col, 1); col = lerp(col, y.rgb, k.x * (m.mode == 48 || m.mode == 64 || m.mode == 144 ? 1 : y.a)); }
        if (m.t3 && k.y > 0 && (m.mode == 0 || m.mode == 16)) { float4 y = layer(m.t3, float2(dot(w, m.u3), dot(w, m.v3)), across * length(m.u3.xyz)); col = lerp(col, y.rgb, k.y * y.a); }
        col = lerp(lin(col) * (1 - .35 * rain.y), SNOW, snow_on(at, n, m.mode != 0 ? 1 - grassy(col) : 0)), open = lin(2 * c.light.rgb) * 1.15 * DAY;
    } else if (part.kind == 1) {
        col = lin(layer(m.t1, c.uv, scale).rgb * m.diffuse.rgb * 2 * min(m.gain, 1.25)), open = sky_light(n) * .8;
        if (m.leaves) col = living(col * pow(c.light.rgb, 2.6) * .92, .9), n = normalize(n + S * .7);
        if (snow.y > 0) col = lerp(col, SNOW, snow_on(at, n, 0) * (m.leaves ? .5 : 1));
    } else col = lin(layer(m.t1, c.uv, scale).rgb * m.diffuse.rgb), open = sky_light(n) * .7;
    nl = saturate(dot(n, S));
    if (nl > 0 && t < 5000) sun = blocked(at + g * (.1 + t * .001) + S * (part.kind == 1 && (m.damp == 2 || m.damp == 5) ? 60 : 0) /* a flat plant: its shadow stands across it */, S, 6000, 2) < 0; else sun = nl > 0;
    if (part.kind == 1 && m.leaves) sun = lerp(sun, 1, .25);
    float3 l = SUN * nl * sun + open;
    if (sharp || night.x > 0) {                          /* what the lamps in the picture light up is lit in the mirror too */
        float4 s = mul(float4(at, 1), view_proj); float2 uv = float2(.5 + .5 * s.x / s.w, .5 - .5 * s.y / s.w);
        if (s.w > 2 && all(uv > 0) && all(uv < 1)) { uint4 some = lamps_near(uv); int k; float3 to_; while ((k = next_lamp(some)) >= 0) { float3 e = lamp_light(k, at, to_); l += e * saturate(dot(n, normalize(to_))); } }
    }
    col *= l;
    if (part.kind == 2 && m.mode == 2) { float f = .045 + .7 * pow(1 - saturate(-dot(d, n)), 5); col = lerp(col, sky_seen(reflect(d, n), 3) * (n.y * .5 + .5), f); }
    if (part.kind == 0 && m.damp == 3 && night.x == 0 && night.w > 0) col += by_day(lin(layer(m.t3, c.uv, scale).rgb), m.diffuse.w);
    if (part.kind == 0 && m.damp == 3 && night.x > 0) col += by_night(lin(layer(m.t3, c.uv, scale).rgb), m.diffuse.w);
    if (part.kind == 0 && m.mode == 112 && night.x > 0) { float2 u = c.t[1] - c.t[0], w = c.t[2] - c.t[0]; float q = u.x * w.y - u.y * w.x; q = abs(q) < 1e-9 ? 0 : 1 / q; col += window_light(m.t3, c.uv, at, (e1 * w.y - e2 * u.y) * q, (e2 * u.x - e1 * w.x) * q, luma(layer(m.t1, c.uv, scale).rgb), scale); }
    return sharp ? far_haze(col, at) : col;
}
#endif

struct gout { float4 pos : SV_Position; float3 p : P; float3 n : N; float2 uv : UV; float4 blend : BLEND; float3 light : L; };
float4 seen(float3 p) { return draw.pass > 6 ? mul(float4(p, 1), lamp_views[draw.pass - 7]) : draw.pass == 6 ? mul(float4(p, 1), roof) : draw.pass ? mul(float4(p, 1), cascade[draw.pass - 1]) : mul(float4(p, 1), view_proj); }
/* a boat of N.I.C.E. 1's Malta goes with the swell, which is longer than it: so it tilts, too. It lies a little deeper than there, else its bottom would come out */
void afloat(inout gin i)
{
    if (!ON(ALIVE) || M.damp != 3 || M.mode != 32 || i.blend.x < .5) return;
    const float force = .6 + .8 * wind.z, t = right.w;
    i.p.y += -3 + force * (1.5 * sin(dot(i.p.xz, float2(.0148, .0121)) - t * 1.31) + .9 * sin(dot(i.p.xz, float2(-.0132, .0237)) - t * 1.77 + 2));
}
gout ground2_vs(gin i)
{
    afloat(i);
    gout o; o.p = i.p, o.pos = seen(i.p), o.n = i.n.zyx * 2 - 1, o.uv = i.uv, o.blend = i.blend, o.light = i.light.zyx;
    return o;
}
void hole_ps(gout i) { clip(PICTURE(M.t1).Sample(smp, i.uv).a - .5); }
/* The game's dark sand is almost black and ends as if cut out. Here: wet sand, its colour taken from the dry one, that dries gradually. */
float4 beach_mix(float3 p, float4 blend)
{
    float4 w = float4(p, 1);
    float3 x = PICTURE(M.t1).Sample(smp, float2(dot(w, M.u1), dot(w, M.v1))).rgb, y = PICTURE(M.t2).Sample(smp, float2(dot(w, M.u2), dot(w, M.v2))).rgb, z = PICTURE(M.t3).Sample(smp, float2(dot(w, M.u3), dot(w, M.v3))).rgb;
    float rough = (sin(p.x * .021 + sin(p.z * .033) * 1.7) + sin(p.z * .027 + sin(p.x * .041) * 1.3)) * .06 + (luma(z) - .6) * .3;      /* no border is a straight line */
    x = float3(.50, .42, .31) * (.6 + .4 * min(x / float3(.161, .122, .090), 2.5));
    return float4(lerp(lerp(x, y, smoothstep(.05, .85, blend.z + rough * saturate(blend.z * 4) * saturate(4 - blend.z * 4))), z, smoothstep(.05, .85, blend.x + rough * saturate(blend.x * 4) * saturate(4 - blend.x * 4))), 1);
}
/* The surf the game paints onto the ground (picture "wellen") and its turquoise bottom of the sea: here the sand or rock beside it goes on, and the water over it gives the colour */
float4 shore_mix(float3 p, float4 blend)
{
    float4 w = float4(p, 1); float rough = (sin(p.x * .021 + sin(p.z * .033) * 1.7) + sin(p.z * .027 + sin(p.x * .041) * 1.3)) * .06, k;
    float3 x, y, z = PICTURE(M.t3).Sample(smp, float2(dot(w, M.u3), dot(w, M.v3))).rgb;
    if (M.damp & 4) x = PICTURE((uint)M.diffuse.z).Sample(smp, p.xz * M.diffuse.w).rgb; else x = PICTURE(M.t1).Sample(smp, float2(dot(w, M.u1), dot(w, M.v1))).rgb;
    if ((M.damp & 5) == 1) x = float3(.50, .42, .31) * (.6 + .4 * min(x / float3(.161, .122, .090), 2.5)), rough += (luma(z) - .6) * .3;    /* as in beach_mix */
    if (M.damp & 8) y = x; else y = PICTURE(M.t2).Sample(smp, float2(dot(w, M.u2), dot(w, M.v2))).rgb;
    k = blend.z + rough * saturate(blend.z * 4) * saturate(4 - blend.z * 4), x = lerp(x, y, smoothstep(.05, .85, k));
    k = blend.x + rough * saturate(blend.x * 4) * saturate(4 - blend.x * 4);
    return float4(lerp(x, z, smoothstep(.05, .85, k)), 1);
}
float4 land_mix(float3 p, float2 uv, float4 blend) { return ON(SURF) && M.damp >= 4 && M.damp < 64 ? shore_mix(p, blend) : ON(BEACH) && M.damp != 3 && M.damp & 1 ? beach_mix(p, blend) : ground_mix(p, uv, blend); }
/* A wave comes in every 7 s, everywhere at another time. x: how far it is, 0 .. 1 (0 = it breaks on the shore), y: how high above the sea it runs up now, z: how high at most, dm */
float3 swash(float2 q)
{
    float at = right.w / 7 + vnoise(q / 260) * 2.5 + vnoise(q / 60) * .35, w = frac(at), force = ON(WIND) ? wind.z : .3, most = (.5 + 2 * force) * (.6 + .5 * vnoise(q / 45 + floor(at) * 7.3)) + .25 * (vnoise(q * .33 + floor(at) * 3.1) - .5) + (.3 + 1.6 * force) * (vnoise(q * .11 + floor(at) * 5.7) - .5);
    return float3(w, most * (w < .3 ? 1 - pow(1 - w / .3, 2) : 1 - pow((w - .3) / .7, 1.4)), .5 + 2.2 * force);
}
float lace(float2 q, float t) { float a = vnoise(q * .5 + t * .15), b = vnoise(q * 1.5 - t * .2 + a * 2), c = vnoise(q * 4.1 + b * 2); return saturate(1 - abs(a * .5 + b * .33 + c * .17 - .5) * 6); }        /* threads of foam */
float4 ground2_ps(gout i) : SV_Target
{
    float3 v = i.p - eye.xyz, n = normalize(i.n), g = n, c, l; float z = dot(v, fwd.xyz), alpha = 1, sun, h, rough = .9, f0 = .03, wetness = 0; float4 r; float2 e = effect(i.pos, z); float3 at_ = i.p; float2 uv_ = i.uv; const bool soft_ = M.mode == 0 || M.mode == 48 || M.mode == 64 || M.mode == 80 || M.mode == 96 || M.mode == 160 || M.mode == 176;
    v = normalize(v), wall = ON(FINE) ? n : 0;
    if (ON(RELIEF) && soft_ && z < 300) {                /* what is bright stands out, what is dark lies deep: the sight goes on until it meets it */
        float3 px = ddx(i.p), py = ddy(i.p), t; float2 ux = ddx(i.uv), uy = ddy(i.uv); float xx = dot(px, px), xy = dot(px, py), yy = dot(py, py), det = xx * yy - xy * xy, deep = lerp(.9, .35, smoothstep(.75, .95, abs(n.y))) * (M.mode ? .6 : 1) * smoothstep(300, 180, z); int k;
        t = (v - n * dot(v, n)) / max(abs(dot(v, n)), .3);
        [unroll] for (k = 0; k < 3; k++) {
            float3 s = t * -clamp((luma(ground_mix(at_, uv_, i.blend).rgb) - .38) * 1.6, -.5, .5) * deep; float a = dot(s, px), b = dot(s, py);
            at_ = lerp(at_, i.p + s, k ? .6 : 1), uv_ = lerp(uv_, i.uv + (det > 1e-12 ? ((a * yy - b * xy) * ux + (b * xx - a * xy) * uy) / det : 0), k ? .6 : 1);
        }
    }
    r = land_mix(M.damp != 3 && ((ON(SURF) && M.damp >= 4 && M.damp < 64) || (ON(BEACH) && M.damp & 1)) ? i.p : at_, uv_, i.blend);
    if (M.mode == 208) { alpha = saturate((r.a - .5) / max(fwidth(r.a), .001) + .5); if (alpha <= 0) discard; }
    if (M.mode == 240) alpha = r.a;
    if (dot(g, v) > .2) g = -g;                          /* seen from behind */
    h = luma(r.rgb);
    if (ON(FINE) && M.mode != 208 && M.mode != 240 && z < 400) { float q = grit(at_, g) * (M.mode == 112 ? saturate(1 - r.a * 2) : 1); r.rgb *= 1 + q * .36, h += q * .07; }
    if (ON(SURFACE) && M.mode != 208 && M.mode != 112) {
        float2 at = M.mode == 0 ? float2(dot(float4(i.p, 1), M.u1), dot(float4(i.p, 1), M.v1)) : i.uv;                /* a picture that is blown up has no relief to give */
        n = relief(i.p, n, h, (M.mode == 0 ? .7 : .32) * (ON(RELIEF) ? soft_ ? 1.5 : 1.3 : 1) * saturate(PICTURE(M.t1).CalculateLevelOfDetailUnclamped(smp, at) * .6 + 1));
    }
    const bool solid_ = M.mode != 240;                   /* what is seen through is not in the rays' pictures */
    sun = solid_ ? sun_at(i.pos, z, i.p, g, 1 - edge(i.blend.w)) : sunlit(i.p, g, 1 - edge(i.blend.w));
    c = M.mode == 0 || M.mode == 16 || M.mode == 208 ? living(lin(r.rgb), M.mode == 208 ? .9 : .55) : lin(r.rgb), l = lin(2 * i.light) * DAY * (ON(OCCLUSION) ? e.x : 1) * (1 + .12 * dot(n - g, float3(0, 1, 0)));
    l = l * 1.15 + sky_light(n) * .10 * e.x;
    if (ON(RAY_LIGHT) && solid_) l = light_at(i.pos, z) * lerp(1, e.x, .4) * (1 + .12 * dot(n - g, float3(0, 1, 0)));
    if (int(night.w) & 2 && !M.leaves) {                              /* N.I.C.E. 1: steep dark ground in the shade gets more of the sky's light; not roads (M.leaves), and walls of houses are lighter */
        const float steep = smoothstep(.93, .75, abs(g.y)) * in_rain(i.p + g * 6), dark = 1 - smoothstep(.02, .10, luma(lin(PICTURE(M.t1).SampleBias(smp, i.uv, 3).rgb))); l += sky_light(n) * 1.7 * e.x * steep * (1 - sun) * dark, c *= 1 + 1.6 * steep * dark;
    }
    if (M.mode == 16 || M.mode == 32) rough = lerp(.85, .68, h), f0 = .035;
    if (M.mode == 128 || M.mode == 192 || M.mode == 144) rough = lerp(.85, .35, r.a);
    { float2 q = wet_at(i.p, g); float w = max(q.x, q.y); c *= lerp(1, lerp(.62, .88, luma(c)), w), c = lerp(c, c * float3(.75, .72, .66), q.y), n = normalize(lerp(n, g, max(q.x * .5, q.y))), rough = lerp(rough, lerp(.42, .08, q.y), w), wetness = w; }        /* water in the pores: darker and smoother */
    float lies = M.mode == 224 || M.mode == 240 || M.damp == 64 ? 0 : snow_on(i.p, g, M.mode != 0 ? 1 - grassy(r.rgb) : 0) * (1 - .8 * wetness);
    if (M.mode == 208) lies = (ON(RAIN) ? snow.y : 0) * smoothstep(.15, .75, vnoise(i.p.xz * .35 + i.p.y * .5)) * .8 * leafy(r.rgb) * in_snow(i.p);          /* woods and hedges that are pictures */
    if (lies > 0) r.rgb = lerp(r.rgb, .92, lies), c = lerp(c, SNOW * (.90 + .20 * vnoise(i.p.xz * .9) * vnoise(i.p.xz * .13)), lies), n = normalize(lerp(n, g, lies * .75)), rough = lerp(rough, .8, lies), wetness *= 1 - lies;
    if (snow.w > 0 && g.y > .85 && M.mode != 208 && M.mode != 240 && z < 4000) { float s = drift(i.p.xz) * snow.w * saturate(2 - z / 2000) * in_rain(i.p) * smoothstep(.85, .95, g.y); c = lerp(c, SAND, s), rough = lerp(rough, .9, s), n = normalize(lerp(n, g, s * .7)); }
    float foam = 0, film = 0;
    if (ON(SURF) && M.mode == 0 && M.diffuse.y > 0 && i.p.y > M.diffuse.x - 1.5 && i.p.y < M.diffuse.x + 7) {      /* waves run up here, and leave the sand wet */
        float up = i.p.y - M.diffuse.x, steep = sqrt(saturate(1 - g.y * g.y)), broad = .06 + 1.6 * steep, wet; float3 s = swash(i.p.xz); float back = saturate((s.x - .3) / .7) * saturate((1 - s.x) * 8), net = lace(i.p.xz, right.w);
        wet = 1 - smoothstep(s.z * .55, s.z * 1.15 + .4, up + (vnoise(i.p.xz * .2) - .5) * .8), film = smoothstep(0, broad * .5, s.y - up) * smoothstep(-2.5, -1, up);
        foam = film * saturate(exp(-(s.y - up) / broad) * (1.1 - .5 * back) * (.6 - .45 * saturate(steep * 2) + .75 * net) + net * .75 * (1 - back) * exp(-(s.y - up) / (broad * 5)));
        c *= lerp(1, .52, wet), rough = lerp(rough, .3, wet), n = normalize(lerp(n, g, wet * .7)), wetness = max(wetness, wet), c = lerp(c, c * float3(.72, .86, .88), film);
    }
    c = c * (SUN * saturate(dot(n, S)) * sun + l);
    if (ON(SURFACE)) c += SUN * sun * min(ggx(n, v, rough, f0), .35);
    c += lamplight(i.pos, i.p, g, n, v, lin(r.rgb) * lerp(1, .8, wetness), rough, f0);
    if (ON(REFLECTIONS)) {
        float3 m = reflect(v, n); float f = pow(1 - saturate(abs(dot(v, n))), 5);
#ifdef RAYS
        if (M.mode == 112 && ON(RAY_MIRROR)) { float much = r.a * (.12 + .75 * f); if (much > .01) c = lerp(c, seen_along(i.p + g * (.2 + z * .001), normalize(reflect(v, normalize(lerp(g, n, .15)))), 6000, SOLID | SEEN_THROUGH, .003, true), much); }
        else
#endif
        if (M.mode == 112) c = lerp(c, sky_seen(normalize(m), 2) * (.35 + .65 * saturate(luma(l) * 2)), r.a * (.12 + .75 * f));
        else c += sky_seen(normalize(m), 6) * f * (1 - rough) * .35 * e.x * (1 - wetness) * in_rain(i.p);          /* the wet one mirrors more than the sky, wet_ps */
    }
    if (film + foam > 0) {
        float3 m = reflect(v, g); m.y = abs(m.y);
        c = lerp(c, sky_seen(normalize(m), 3) * e.x, film * (.02 + .6 * pow(1 - saturate(-dot(v, g)), 5)));
        c = lerp(c, .75 * (SUN * .8 * sun * saturate(S.y) + sky_light(float3(0, 1, 0))), foam * .9);
    }
    if (M.damp == 3 && night.x == 0 && night.w > 0) c += by_day(lin(PICTURE(M.t3).Sample(smp, i.uv).rgb), M.diffuse.w);
    if (M.damp == 3 && night.x > 0) c += by_night(lin(PICTURE(M.t3).Sample(smp, i.uv).rgb), M.diffuse.w);    /* N.I.C.E. 1: its own picture of the place by night, lit windows and all */
    if (M.mode == 112 && night.x > 0) {                  /* somebody is at home */
        float3 px = ddx(i.p), py = ddy(i.p); float2 ux = ddx(i.uv), uy = ddy(i.uv); float q = ux.x * uy.y - ux.y * uy.x; q = abs(q) < 1e-12 ? 0 : 1 / q;
        c += window_light(M.t3, i.uv, i.p, (px * uy.y - py * ux.y) * q, (py * ux.x - px * uy.x) * q, h, max(length(ux), length(uy)));
    }
    return float4(haze(c, i.p, e.y), alpha);
}

/* ---- objects */
struct oout { float4 pos : SV_Position; float3 p : P; float3 n : N; float2 uv : UV; float4 col : COLOR; float size : SIZE; float3 own : OWN; /* before it was placed */ };
oout object_placed(oin i, float3 from, bool sun)       /* seen from there, or from the sun */
{
    oout o; float3 at = float3(i.m0.w, i.m1.w, i.m2.w), p, n; o.size = 0;
    if (M.leaves) {                                      /* across the sight, or across the sun's rays in the shadow map */
        float3 c = float3(dot(i.centre, i.m0.xyz), dot(i.centre, i.m1.xyz), dot(i.centre, i.m2.xyz)) + at, f = sun ? -S : normalize(c - from), r = normalize(cross(float3(0, 1, 0), f)), u = cross(f, r);
        float s = length(float3(i.m0.x, i.m1.x, i.m2.x)), sway = sin(right.w * 1.7 + i.centre.x * .2 + at.x) * .03;
        if (ON(WIND)) c = bent(c, at), sway = (sin(right.w * (1.7 + 2.2 * wind.z) + i.centre.x * .2 + at.x) + .4 * sin(right.w * 5.3 + i.centre.z * .5 + at.z)) * wind.z * (.05 + .13 * gust(c.xz));
        p = c + ((r + u * sway) * i.p.x + (u - r * sway) * i.p.y + f * i.p.z) * s;
        o.size = length(i.p.xy) * s;
        n = normalize(normalize(c - at - float3(0, i.centre.y * s * .6, 0)) + (r * i.p.x + u * i.p.y) * s * .05 + float3(0, .35, 0));       /* round like the crown */
    } else {
        p = float3(dot(i.p, i.m0.xyz), dot(i.p, i.m1.xyz), dot(i.p, i.m2.xyz)) + at;
        if (ON(WIND) && M.damp == 1) p = bent(p, at);         /* trunks and palms */
        n = float3(dot(i.n, i.m0.xyz), dot(i.n, i.m1.xyz), dot(i.n, i.m2.xyz));
        if (M.damp == 2 || M.damp == 5) o.size = dot(at.xz - p.xz, S.xz) / max(dot(S.xz, S.xz), .02);      /* how far towards the sun until one is past the plant as its shadow has it */
    }
    o.p = p, o.own = i.p, o.pos = 0, o.n = n, o.uv = i.uv, o.col = float4(i.col.rgb, i.shade);
    return o;
}
oout object2_vs(oin i) { oout o = object_placed(i, eye.xyz, draw.pass != 0); o.pos = draw.pass == 6 && M.leaves ? float4(0, 0, -1, 1) : seen(o.p); return o; }
void object_hole_ps(oout i) { if (M.cut) clip(PICTURE(M.t1).Sample(smp, i.uv).a - .5); }
float4 object2_ps(oout i) : SV_Target
{
    float4 x = PICTURE(M.t1).Sample(smp, i.uv); float a = 1, d, sun; float3 v = i.p - eye.xyz, n = normalize(i.n), c, l; float2 e = effect(i.pos, dot(v, fwd.xyz));
    if (M.cut) { a = saturate((x.a - .5) / max(fwidth(x.a), .001) + .5); if (a <= 0) discard; }
    v = normalize(v);
    if (!M.leaves && M.damp != 2 && dot(n, v) > .2) n = -n;
    if (M.leaves) n = -v;
    float3 lit = lamplight(i.pos, i.p, n, n, v, lin(x.rgb * M.diffuse.rgb * 2 * min(M.gain, 1.25)) * (M.leaves ? .7 : 1), .5, M.leaves || M.cut ? 0 : .04);
    if (M.leaves) n = normalize(i.n);
    sun = M.leaves ? sunlit(i.p + S * (i.size * 1.2 + 3), 0, 1 - i.col.w)          /* a bunch must not shade itself */ * .92 + .08 * (1 - i.col.w) : M.damp == 2 || M.damp == 5 ? sunlit(i.p + S * clamp(i.size + 25, 25, 500), 0, 1 - i.col.w)           /* nor a flat plant */ : sun_at(i.pos, dot(i.p - eye.xyz, fwd.xyz), i.p, n, 1 - i.col.w), c = lin(x.rgb * M.diffuse.rgb * 2 * min(M.gain, 1.25)), l = sky_light(n) * (ON(OCCLUSION) ? e.x : 1);
    if (ON(RAY_LIGHT) && !M.leaves) l = light_at(i.pos, dot(i.p - eye.xyz, fwd.xyz)) * lerp(1, e.x, .4);
    float lies = snow_on(i.p, M.leaves ? float3(0, saturate(n.y * .6 + .52), 0) : n, 0) * (M.leaves ? .30 + .55 * vnoise(i.own.xy * .45 + i.col.r * 40) : 1);      /* by its own place on the bunch: that turns to the eye, and the snow with it */
    if (M.cut && !M.leaves) lies = snow.y * (ON(RAIN) ? 1 : 0) * smoothstep(.28, .95, vnoise(float2(i.own.x + i.own.z, i.own.y) * .3 + 20) * .55 + luma(x.rgb) * 1.3) * .85 * leafy(x.rgb) * in_snow(i.p);
    if (M.leaves) {
        c = living(c * (ON(NATURAL) ? lerp(1, luma(i.col.rgb) * 1.02, .8) * pow(i.col.rgb, 1.4) : pow(i.col.rgb, 2.6)) * .92, .9);                  /* the tree's own light and dark bunches */
        c = lerp(c, SNOW, lies);
        float through = pow(saturate(dot(v, S)), 3) * .75 + .06;                                    /* sun shining through the leaves */
        c = c * (SUN * (saturate(dot(n, S) * .5 + .5) * .75) * sun + l * 1.1) + c * float3(1.05, 1.05, .5) * SUN * through * sun * .8;
    } else {
        if (M.cut) c = living(c, .9);                    /* cypresses, palms: flat pictures */
        c = lerp(c, SNOW, lies);
        d = saturate(dot(n, S)), c = c * (SUN * d * sun + l);
        if (ON(SURFACE) && M.gain == 1 && !M.cut) c += SUN * sun * ggx(n, v, .5, .04);
        if (ON(REFLECTIONS) && M.gain == 1 && !M.cut) c = c * (1 - .3 * rain.y * saturate(n.y + .4)) + sky_seen(reflect(v, n), 4) * (.02 + .04 * rain.y + .3 * pow(1 - saturate(-dot(v, n)), 5)) * e.x * in_rain(i.p);
    }
    return float4(haze(c + lit, i.p, e.y), a);
}

/* a rotor: its picture turns about its middle, 10 rad/s, and is blended (as spun() in shader.hlsl) */
float4 rotor2_ps(oout i) : SV_Target
{
    float a = right.w * 10, s = sin(a), k = cos(a); float2 q = i.uv - .5, uv = clamp(float2(q.x * k - q.y * s, q.x * s + q.y * k) + .5, .5 / 128, 1 - .5 / 128);
    float4 x = PICTURE(M.t1).Sample(smp, uv); float3 v = i.p - eye.xyz, n = normalize(i.n); float2 e = effect(i.pos, dot(v, fwd.xyz));
    return float4(haze(lin(x.rgb * M.diffuse.rgb) * (SUN * saturate(abs(dot(n, S))) + sky_light(n)), i.p, e.y), x.a);
}

/* ---- the surroundings of a car: all six sides of a cube in one go, simple light, no effects */
static const float3 SIDE[6] = {float3(1, 0, 0), float3(-1, 0, 0), float3(0, 1, 0), float3(0, -1, 0), float3(0, 0, 1), float3(0, 0, -1)};
static const float3 SIDE_R[6] = {float3(0, 0, -1), float3(0, 0, 1), float3(1, 0, 0), float3(1, 0, 0), float3(1, 0, 0), float3(-1, 0, 0)};
static const float3 SIDE_U[6] = {float3(0, 1, 0), float3(0, 1, 0), float3(0, 0, -1), float3(0, 0, 1), float3(0, 1, 0), float3(0, 1, 0)};
float4 on_side(float3 p, uint k) { p -= around_at.xyz; return float4(dot(p, SIDE_R[k]), dot(p, SIDE_U[k]), 1, dot(p, SIDE[k])); }
gout around_ground_vs(gin i, uint k : SV_ViewID)
{
    afloat(i);
    gout o; o.p = i.p, o.pos = on_side(i.p, k), o.n = i.n.zyx * 2 - 1, o.uv = i.uv, o.blend = i.blend, o.light = i.light.zyx;
    return o;
}
float river_bank_around(gout i) { float3 x = PICTURE(M.t1).SampleLevel(smp, float2(i.uv.x, .004 + i.blend.x * .15), 0).rgb; return smoothstep(.05, .13, x.b - x.r); }      /* as river_bank */
float4 around_ground_ps(gout i) : SV_Target
{
    float4 r = land_mix(i.p, i.uv, i.blend); float3 n = normalize(i.n), v = normalize(i.p - around_at.xyz), c; float sun = 1 - edge(i.blend.w);
    if (M.mode == 208) clip(r.a - .5);
    if (M.mode == 224 || (M.damp == 64 && abs(n.y) > .8)) { if (M.damp != 64) clip(edge(i.blend.z) - .5); if (M.damp == 64 && M.diffuse.w > 1.5) clip(river_bank_around(i) - .5); c = lerp(float3(.012, .045, .05) * (SUN * .5 * sun + .5), sky_seen(reflect(v, float3(0, 1, 0)), 2), .02 + .98 * pow(1 - saturate(-v.y), 5)); }
    else c = lerp(lin(r.rgb), SNOW * .95, snow_on(i.p, n, M.mode != 0 ? 1 - grassy(r.rgb) : 0)) * (SUN * saturate(dot(n, S)) * sun + lin(2 * i.light) * 1.15) * (1 - .35 * rain.y);
    return float4(far_haze(c, i.p), 1);
}
oout around_object_vs(oin i, uint k : SV_ViewID) { oout o = object_placed(i, around_at.xyz, false); o.pos = on_side(o.p, k); return o; }
float4 around_object_ps(oout i) : SV_Target
{
    float4 x = pictures[M.t1].Sample(smp, i.uv); float3 n = normalize(i.n), c = lin(x.rgb * M.diffuse.rgb * 2 * min(M.gain, 1.25)); float sun = 1 - i.col.w;
    if (M.cut) clip(x.a - .5);
    if (snow.y > 0) c = lerp(c, SNOW, snow_on(i.p, n, 0) * (M.leaves ? .5 : 1));
    if (M.leaves) c = living(c * pow(i.col.rgb, 2.6), .9) * (SUN * .5 * sun + sky_light(n)); else c *= SUN * saturate(abs(dot(n, S))) * sun + sky_light(n);
    return float4(far_haze(c, i.p), 1);
}
struct aout { float4 pos : SV_Position; float3 d : D; };
aout around_sky_vs(uint id : SV_VertexID, uint k : SV_ViewID)
{
    aout o; float2 c = float2(id == 1 ? 3 : -1, id == 2 ? 3 : -1);
    o.pos = float4(c, 0, 1), o.d = SIDE[k] + SIDE_R[k] * c.x + SIDE_U[k] * c.y;
    return o;
}
float4 around_sky_ps(aout i) : SV_Target { float3 d = normalize(i.d); float4 cloud = pictures[sky_picture].SampleLevel(smp, cloud_at(d), 1); return float4(min(d.y > 0 ? land_far(sky_mix(d, cloud), d, 1) : AIR, 40), 1); }

/* ---- cars. The material's mode is the surface (car.h) */
#define PAINT 2
#define GLASS 3
#define LAMP 4
#define TYRE 5
/* a tyre's tread: 1 slick, 2 grooves that let water out, 3 blocks for snow. own: around the wheel's middle, x = its axle. x how deep, y 1 = on the tread, z = snow in it */
float3 tread(float3 own, int kind)
{
    float3 g = normalize(cross(ddx(own), ddy(own))); float r = length(own.yz), on = smoothstep(.75, .5, abs(g.x)), arc = atan2(own.y, own.z) * 8, x = own.x, w = max(length(fwidth(own)), 1e-3), d = 0, a, b; float2 q;
    if (r < 1 || kind < 2) return float3(0, on, 0);
    if (kind == 2) {                                     /* three grooves around it, and a V that sweeps outwards */
        a = abs(frac(x / .62 + .5) - .5) * .62, d = 1 - smoothstep(.07, .07 + w, a);
        b = abs(frac(arc / .9 + abs(x) * .9) - .5) * .9, d = max(d, 1 - smoothstep(.055, .055 + w, .45 - b));
    } else {                                             /* rows of blocks, each row shifted, with fine cuts across */
        q = float2(x / .46 + .5, arc / .62), q.y += fmod(abs(floor(q.x)), 2) * .5;
        a = (.5 - abs(frac(q.x) - .5)) * .46, b = (.5 - abs(frac(q.y) - .5)) * .62, d = 1 - smoothstep(.075, .075 + w, min(a, b));
        d = max(d, .45 * (1 - smoothstep(.012, .012 + w, abs(frac(q.y * 4 + .12 * sin(x * 40)) - .5) * .155)));
    }
    return float3(d * saturate(1.4 - w * 3.2), 1, 0) * on;
}
float4 car_ps(oout i) : SV_Target
{
    if (draw.b & 1) {                                        /* the ghost: only its outline is dense, and close to the eye it is gone */
        float3 w = i.p - eye.xyz; float r = length(w), k = pow(1 - abs(dot(normalize(i.n), w / r)), 2);
        return float4((ambient.rgb * .6 + sun_col.rgb * .12 + .01) * lerp(float3(.5, .8, 1), 1.6, k), (.10 + .55 * k) * saturate((r - 25) / 50));
    }
    float4 x = pictures[M.t1].Sample(smp, i.uv); float a = 1, bare = 0;
    if (M.t2) { float4 q = pictures[M.t2].Sample(smp, i.uv); bare = q.a * saturate(i.col.r), x.rgb = lerp(x.rgb, q.rgb, bare); }       /* scratches: there is less coat to mirror anything */
    if (M.u3.y > 0 && M.mode == PAINT) {      /* a special paint of World Racing 2: its colour out of the original's table, by the angle to the sun and to the eye */
        float3 e = normalize(eye.xyz - i.p), s = normalize(i.n); if (dot(s, e) < 0) s = -s;
        float3 P = pictures[(uint)M.u3.y].SampleLevel(clamp_smp, clamp(float2(.5 + .5 * dot(reflect(-e, s), S), 1 - max(dot(s, e), 0)), .5 / 64, 1 - .5 / 64), 0).rgb;
        x.rgb = M.v3.x >= 0 ? saturate(x.rgb + (1 - x.a) * (P - M.v3.xyz)) : P;
    }
    float3 v = normalize(i.p - eye.xyz), n = normalize(i.n), c = lin(x.rgb * M.diffuse.rgb), m, l; float2 e = effect(i.pos, dot(i.p - eye.xyz, fwd.xyz)); int s = M.mode;
    if (M.cut) { a = saturate((x.a - .5) / max(fwidth(x.a), .001) + .5); if (a <= 0) discard; }
    if (!M.t2 && s == PAINT && i.col.r > 0) bare = saturate(vnoise(i.uv * 60) * .6 + vnoise(i.uv * 190) * .6 + i.col.r * 1.3 - 1.05), c = lerp(c, float3(.16, .155, .15), bare);          /* the traffic's cars have no picture of their scratches */
    float pane = M.damp == 1 && s == PAINT ? 1 - x.a : 0, grime = draw.a / 65535.;      /* N.I.C.E. 1: a window that is painted on */
    if (grime > 0 && s != LAMP) {                        /* dirt: the game's own picture of it, laid out like the car's; where that is thick it shows first. Wheels have none */
        float4 q = M.t3 ? pictures[M.t3].Sample(smp, i.uv) : float4(.60, .50, .38, .45 + .5 * vnoise(i.uv * 9) * vnoise(i.uv * 31 + 7) + .2 * vnoise(i.uv * 70)); float w = saturate((q.a + grime * 1.05 - 1) * (M.t3 ? 3 : 1.6)) * (M.t3 ? .92 : .8) * lerp(.3, 1, saturate(grime * 1.15));       /* a film at first, a crust later */
        c = lerp(c, lin(q.rgb) * .8, w), bare = max(bare, w), grime = w;
    } else grime = 0;
    if (draw.b >> 3 && !(draw.b >> 1 & 3) && s != LAMP) {      /* snow that the wheels have thrown up: low on the sides, high on the back, in lumps */
        float3 g = normalize(cross(ddx(i.own), ddy(i.own))); float much = (draw.b >> 3) / 255., back = i.own.z < 0 ? smoothstep(.35, .85, abs(g.z)) : 0, low = smoothstep(6.5, 1.5, i.own.y), q = i.own.y + i.own.x, k;
        k = vnoise(float2(i.own.z + i.own.x, q) * 1.1 + 40) * .5 + vnoise(float2(i.own.z - i.own.x, q) * 3.7 + 90) * .3 + vnoise(float2(i.own.z + i.own.x * 2, q) * 11 + 70) * .2;
        k = smoothstep(0, .22, k - 1 + much * (.25 + max(back * .70, low * .75)) * .95) * .94;
        c = lerp(c, SNOW * .9, k), bare = max(bare, k), grime = max(grime, k);
    }
    { float back = dot(n, v); if (back > .25) n = -n; else if (back > 0) n = normalize(n - v * back * 1.02); }          /* seen from behind; or only just turned away by the smooth normals */
    float far_ = dot(i.p - eye.xyz, fwd.xyz), sun = s == GLASS ? sunlit(i.p, n, 0) : sun_at(i.pos, far_, i.p, n, 0), nl = saturate(dot(n, S)), bend = pow(1 - saturate(-dot(n, v)), 5), low = saturate(n.y * .5 + .75), open = min(e.x, low), f, lod;
    l = around.SampleLevel(clamp_smp, n, 7).rgb * .5 + around.SampleLevel(clamp_smp, normalize(n + float3(0, .4, 0)), 5).rgb * .5;
    if (ON(RAY_LIGHT) && s != GLASS) l = light_at(i.pos, far_), open = lerp(1, e.x, .4);
    m = reflect(v, n);
    /* a picture grows coarser where the surface bends quickly, or the mirror image would glitter */
    lod = clamp(log2(length(fwidth(m)) * 300 + 1e-3), .6, 5);
    if (s == GLASS) c = lerp(float3(.004, .007, .008), c, grime), a = max(saturate(M.diffuse.a + bend), grime * .85);
    if (s == LAMP) c *= 1.3;
    if (s == TYRE) c *= .8;
    if (s == TYRE && draw.b >> 1 & 3) {
        const int kind = draw.b >> 1 & 3; float3 q = tread(i.own, kind); float white = ON(RAIN) ? snow.y : 0;
        c = lerp(c, kind == 1 ? .045 : .075, q.y), c = lerp(c, lerp(.006, SNOW * .7, white * (kind == 3 ? .32 : .2)), q.x);
        if (kind == 1) c += sky_seen(reflect(v, n), 5) * .05 * q.y * open * (.4 + bend);                          /* smooth and a little shiny */
    }
    if (pane > 0) c = lerp(c, lerp(c * .10 + float3(.003, .005, .006), c, grime), pane);      /* the painted sheen nearly goes, the real one comes below */
    float3 lit = lamplight(i.pos, i.p, n, n, v, s == GLASS ? c * grime : c, s == PAINT || s == GLASS ? lerp(.16, .6, bare) : .45, .045);
    if ((s != PAINT || M.damp == 1) && s != TYRE) {                       /* the lens before a lamp that is alight, with what its picture shows */
        uint4 m = lamps_near(i.pos.xy * screen.zw); int k;
        while ((k = next_lamp(m)) >= 0) {
            float3 q = i.p - lamps[k].at.xyz; q -= lamps[k].side.xyz * (dot(q, lamps[k].side.xyz) > 0 ? 1 : -1) * lamps[k].dir.w; float r = length(q) / lamps[k].col.w, to = saturate(-dot(v, lamps[k].dir.xyz)); bool head = lamps[k].dir.w > 0; float3 hue = lamps[k].col.rgb / (lamps[k].dir.w > 0 ? 14 : 1);
            if (r > 1.6) continue;
            float r0 = r; r = exp(-r * r * 2.2) * saturate(1.6 - r), lit += hue * r * (head ? (.12 + 5 * exp(-r0 * r0 * 7) + 2.2 * luma(x.rgb) * luma(x.rgb)) * (.3 + 1.5 * pow(to, 5)) : (.7 + 8 * luma(x.rgb) + 2 * exp(-r0 * r0 * 9)) * (.35 + .65 * to));
            if (s == GLASS) a = max(a, saturate(r * .5));
        }
    }
    c = c * (SUN * nl * sun + l * open);
    if (s == PAINT) c += (SUN * sun * min(ggx(n, v, .42, .05), 1) * .35 * (1 - bare) * (1 - pane)) * (.4 + .6 * lin(x.rgb));                       /* flakes under the coat */
    if (s == LAMP && !M.t1) c = c * .3 + around.SampleLevel(clamp_smp, normalize(n * .7 - v), 3).rgb * .35 + around.SampleLevel(clamp_smp, normalize(m + n * .6), 1).rgb * .15;      /* a headlight: clear glass before a bright bowl */
    if (s >= PAINT && s <= LAMP) {
        float3 seen_ = around.SampleLevel(clamp_smp, m, lod).rgb * saturate(open * 1.4 - .1);
#ifdef RAYS
        float wide = length(fwidth(m)) * .7;             /* a bent sheet mirrors a wide view in one pixel */
        if (ON(RAY_MIRROR) && lod < 4 && far_ < 1200) seen_ = lerp(seen_along(i.p + n * (.25 + far_ * .001), m, 6000, SOLID | SEEN_THROUGH, max(.0012 * exp2(lod), wide), true), seen_, saturate(max(lod - 3, far_ / 400 - 2)));
#endif
        f = lerp(.045 + .75 * bend, .07 + .93 * bend, s == GLASS ? 1 : pane) * (1 - .9 * bare);
        c = c * (1 - f) + seen_ * f + SUN * sun * min(ggx(n, v, .13, .045), 25) * (1 - .9 * bare);
    } else {
        f = s == 1 ? .04 + .3 * bend : .01 + .08 * bend;
        c = c * (1 - f) + around.SampleLevel(clamp_smp, m, 4.5).rgb * f * open + SUN * sun * min(ggx(n, v, s == 1 ? .4 : .7, .03), 1);
    }
    return float4(haze(c + lit, i.p, e.y), a);
}

/* ---- grass: every tuft the game has placed becomes a bunch of blades; draw.a = blades, draw.b = pieces of a blade */
struct bout { float4 pos : SV_Position; float3 p : P; float3 n : N; float3 col : COL; float up : UP; float3 ground : G; };
bout grass_vs(uint vid : SV_VertexID, uint id : SV_InstanceID)
{
    static const uint corner[6] = {0, 1, 2, 2, 1, 3};
    tuft t = tufts[id]; uint blade = vid / (6 * draw.b), k = vid % (6 * draw.b), q = corner[k % 6], h = mixed(id * 64 + blade), h2 = mixed(h), kind = t.w & 3; bout o;
    float r0 = (h & 1023) / 1023., r1 = (h >> 10 & 1023) / 1023., r2 = (h >> 20) / 4095., r3 = (h2 & 1023) / 1023., r4 = (h2 >> 10 & 1023) / 1023.;
    float3 g = float3((t.w >> 18 & 127) / 63. - 1, 0, (t.w >> 25 & 127) / 63. - 1); g.y = sqrt(saturate(1 - dot(g, g))) + .05;
    float d = distance(t.p, eye.xyz), many = clamp(40 * 160 / max(d, 160), 3, 40), alive = saturate(many - blade) * saturate((1150 - d) / 250);
    float up = ((k / 6) + (q >> 1)) / (float)draw.b, side = (q & 1) * 2. - 1, a = r0 * 6.2832, a2 = r3 * 6.2832;
    float tall = (kind == 0 ? 4.2 : kind == 1 ? 3.2 : kind == 2 ? 3.4 : 2.4) * (.45 + .75 * r1) * alive * (1 - .55 * snow.y), wide = .085 * sqrt(40 / many) * (1 + r4 * .6);
    float2 off = float2(cos(a), sin(a)) * sqrt(r2) * 7.5, lean = float2(cos(a2), sin(a2)) * (.25 + .5 * r4);
    float3 root = t.p + float3(off.x, -dot(off, g.xz) / g.y, off.y), dir = normalize(float3(lean.x, 1.6, lean.y)), p, n, across;
    float2 blow = float2(.35, .2) * (sin(right.w * 1.9 + root.x * .012 + root.z * .02) * .5 + sin(right.w * 4.3 + r0 * 9 + root.x * .1) * .16); bool flower = kind == 2 && blade % 9 == 4;
    if (d > 1150 || alive <= 0) { o = (bout)0; o.pos = float4(0, 0, -1, 0); return o; }
    if (ON(WIND)) blow = wind.xy * wind.z * (.12 + 1.15 * gust(root.xz)) * (1 + .3 * sin(right.w * (4 + 5 * wind.z) + r0 * 9 + root.x * .1));
    dir.xz += lean * up * .55 + blow * up * up;
    p = root + dir * up * tall;
    across = normalize(cross(dir, float3(cos(a), 0, sin(a)))); { float3 f = normalize(p - eye.xyz), b = normalize(cross(dir, f)); across = normalize(lerp(across * sign(dot(across, b) + 1e-4), b, .6)); }
    p += across * side * wide * (flower && up > .8 ? 3 : 1 - up * .9);
    n = normalize(cross(across, dir)); n *= sign(n.y + .001); n = normalize(n * .6 + g * 1.4 + across * side * .35);
    float3 c = float3(t.w >> 14 & 15, t.w >> 10 & 15, t.w >> 6 & 15) / 15.; c = lin(c * 1.45 + .05);
    c = living(c, .55), o.ground = c, c *= .7 + .7 * r4, c = lerp(c, c * float3(1.5, 1.25, .6), r3 * r3 * .8);
    if (flower && up > .8) c = float3(.75, .16, .02);
    if (snow.y > 0) { float s = snow.y * in_snow(root); c = lerp(c, SNOW, s * (.35 + .55 * r4)), o.ground = lerp(o.ground, SNOW, s * .9); }
    o.p = p, o.pos = seen(p), o.n = n, o.col = c, o.up = up;
    return o;
}
float4 grass_ps(bout i) : SV_Target
{
    float3 v = i.p - eye.xyz, n = normalize(i.n), c = lerp(i.ground * .55, i.col, saturate(i.up * 1.3)); float2 e = effect(i.pos, dot(v, fwd.xyz)); float sun = sun_at(i.pos, dot(v, fwd.xyz), i.p, float3(0, 1, 0), 1), dark = lerp(.4, 1, saturate(i.up * 1.5));
    v = normalize(v);
    c = c * (SUN * sun * (saturate(dot(n, S)) * .85 + (.12 + .7 * pow(saturate(dot(v, S)), 3)) * i.up) * dark + sky_light(n) * lerp(1, e.x, .6) * dark) + lamplight(i.pos, i.p, -v, normalize(n - v), v, c * dark, 1, 0);
    return float4(haze(c, i.p, e.y), 1);
}

/* ---- sky and water */
struct sout { float4 pos : SV_Position; float3 d : D; };
sout sky2_vs(uint id : SV_VertexID)
{
    sout o; float2 c = float2(id == 1 ? 3 : -1, id == 2 ? 3 : -1);
    o.pos = float4(c, 0, 1), o.d = fwd.xyz + right.xyz * c.x + up.xyz * c.y;
    return o;
}
/* stars on the six sides of a cube, one in some of its cells, few bright ones and many faint; the milky way; the moon with its seas */
float3 starlight(float3 d)
{
    float3 q = float3(dot(d, stars[0].xyz), dot(d, stars[1].xyz), dot(d, stars[2].xyz)), a = abs(q), c = 0, m = cross(S, float3(0, 1, 0)); float2 f; float side, r, band; int k;
    side = a.x > a.y && a.x > a.z ? (q.x > 0 ? 0 : 1) : a.y > a.z ? (q.y > 0 ? 2 : 3) : q.z > 0 ? 4 : 5, f = side < 2 ? q.yz / a.x : side < 4 ? q.xz / a.y : q.xy / a.z;
    band = exp(-pow(dot(q, normalize(float3(-.87, .46, .19))) / .16, 2));
    float pixel = max(up.w, length(up.xyz) * 2 * screen.w);          /* how much of the sky one covers */
    for (k = 0; k < 3; k++) {
        float n = k ? k > 1 ? 190 : 90 : 34; float2 g = f * n; int2 cell = int2(floor(g)); uint h = mixed((uint)(cell.x + 500) * 73856093u ^ (uint)(cell.y + 500) * 19349663u ^ (uint)(side * 7 + k + 1) * 83492791u);
        float2 at = .15 + .7 * float2(h & 255, h >> 8 & 255) / 255.; float much = (h >> 16 & 255) / 255., size = max(pixel * .75 * n, .0009 * n);
        if (much > (k > 1 ? .35 + .5 * band : .5)) continue;
        r = length(frac(g) - at) / size, much = pow((h >> 24) / 255., 6) * (k ? k > 1 ? .10 : .35 : 1.3) + (k ? k > 1 ? .012 : .03 : .07);
        c += exp(-r * r * 1.6) * much * lerp(1, .75 + .25 * sin(right.w * (3 + (h & 7)) + h % 63), saturate(1 - d.y)) * lerp(float3(1, .82, .62), float3(.72, .84, 1), (h >> 12 & 15) / 15.);
    }
    c += float3(.0060, .0066, .0085) * band * (.4 + 1.2 * vnoise(f * 14 + side * 40) * vnoise(f * 37 + side * 17));
    r = length(cross(d, S)) / .0085;
    if (dot(d, S) > 0) {
        if (r < 1.05) { m = normalize(m); float2 o = float2(dot(d, m), dot(d, cross(m, S))) / .0085; float seas = smoothstep(.35, .75, vnoise(o * 1.9 + 31) * .65 + vnoise(o * 4.7 + 77) * .35); c = lerp(c, float3(1, .96, .88) * 1.6 * (1 - .5 * seas) * (.7 + .3 * sqrt(saturate(1 - r * r))), smoothstep(1.03, .97, r)); }
        c += float3(.55, .65, .85) * (.020 * exp(-r * .35) + .006 * exp(-r * .07));
    }
    return c;
}
float4 sky2_ps(sout i) : SV_Target
{
    float3 d = normalize(i.d), c; float2 at = cloud_at(d), e = effect(i.pos, 1e6);
    float4 cloud = pictures[sky_picture].SampleGrad(smp, at, ddx(at), ddy(at));
    c = sky_mix(d, cloud);
    if (night.x > 0 && night.y == 0) c += starlight(d) * (1 - cloud.a * smoothstep(.0, .25, d.y) * (dot(d, S) > .9998 ? .55 : .9)) * (1 - rain.z) * smoothstep(.0, .22, d.y) * night.x;
    c += SUN * 24 * smoothstep(.99985, .99996, saturate(dot(d, S))) * (1 - .8 * cloud.a) * (1 - rain.z) * (1 - night.x);
    c = lerp(c, AIR * 1.1 + SUN * .05, exp(-max(d.y, 0) * 18) * (night.y > 0 ? .25 : .7));
    c = land_far(c, d, 0);
    if (ON(HAZE)) c += SUN * (.002 + .035 * pow(saturate(dot(d, S)), 5)) * e.y * e.y;
    if (snow.w > 0) c = lerp(c, SAND * (SUN * .33 + AIR * .8), snow.w * .62 * exp(-max(d.y, 0) * 13));
    c = lerp(c, FOG_AIR, snow.z * lerp(1, .88, saturate(d.y)));
    return float4(c, 1);
}
float reach_of(float2 uv) { return NEAR / max(depth_map.SampleLevel(clamp_smp, uv, 0), 1e-7); }                       /* distance along the sight */
float4 to_screen(float3 p) { float4 q = mul(float4(p, 1), view_proj); return float4(.5 + .5 * q.x / q.w, .5 - .5 * q.y / q.w, q.w, q.w); }

/* follow a mirrored sight through the picture: 1 = something is there. blur: how much it is drawn out up and down, as a rough surface does */
float follow(float3 p, float3 m, float d, float blur, out float3 c)
{
    float s = 6 + d * .01, last = 0; int k, j; c = 0;
    for (k = 0; k < 40; k++) {
        float4 q = to_screen(p + m * s); float r;
        if (q.w < 2 || any(q.xy < 0) || any(q.xy > 1)) break;
        r = reach_of(q.xy);
        if (r < q.z && q.z - r < (s - last) * 1.2 + 10) {
            float lo = last, hi = s; float2 b;
            for (j = 0; j < 5; j++) { float mid = (lo + hi) * .5; q = to_screen(p + m * mid); if (reach_of(q.xy) < q.z) hi = mid; else lo = mid; }
            b = abs(q.xy - .5) * 2;
            if (blur > 0) { float w = 0, spread = blur * hi / (hi + d) / length(up.xyz) * .25; for (j = -3; j <= 3; j++) { float g = exp(-j * j * .22); c += min(behind.SampleLevel(clamp_smp, q.xy + float2(j * .12, j) * spread / 3, 0).rgb, 20) * g, w += g; } c /= w; }
            else c = behind.SampleLevel(clamp_smp, q.xy, 0).rgb;
            return saturate((1 - max(b.x, b.y)) * 6);
        }
        last = s, s *= 1.17;
    }
    return 0;
}
/* water: long waves that run with the wind and short ones out of the game's own relief, stronger where a gust passes. What is too far to be seen as a wave makes the surface rougher */
float bank(float2 uv)                                    /* the bay of N.I.C.E. 1's Malta: where its picture shows the bank there is no water */
{
    float3 x;
    if (M.damp != 64 || M.diffuse.w < .5 || M.diffuse.w > 1.5 || uv.y < .975) return 1;
    x = PICTURE(M.t1).SampleLevel(smp, uv, 0).rgb;
    return smoothstep(0, .08, x.b - x.r);
}
/* The painted streams of N.I.C.E. 2 (n2river.h): the picture knows where the banks are, the corners where the water goes. Its pattern lies along the stream and moves with it;
 * a lake, whose speed is 0, moves with the wind */
#define RIVER (M.damp == 64 && M.diffuse.w > 1.5)
float river_bank(gout i) { float3 x = PICTURE(M.t1).SampleLevel(smp, float2(i.uv.x, .004 + i.blend.x * .15), 0).rgb; return smoothstep(.05, .13, x.b - x.r); }
/* cracked plates: how far it is to the next crack, and a number of the plate */
float2 plates(float2 q)
{
    float2 c = floor(q), best = 9, which = 0; int x, y;
    for (y = -1; y <= 1; y++) for (x = -1; x <= 1; x++) { float2 o = c + float2(x, y), h = frac(sin(float2(dot(o, float2(127.1, 311.7)), dot(o, float2(269.5, 183.3)))) * 43758.5453), w = o + .1 + .8 * h - q; float l = dot(w, w); if (l < best.x) best.y = best.x, best.x = l, which = h; else best.y = min(best.y, l); }
    return float2(sqrt(best.y) - sqrt(best.x), which.x);
}
/* the frozen lake and the frozen falls of the Alps */
float4 ice_ps(gout i)
{
    float3 g = normalize(i.n), v = i.p - eye.xyz, T, B, n, m, c, sky, there; if (g.y < 0) g = -g;
    float d = length(v), z = dot(v, fwd.xyz), f, hit, rough, sun, fall = step(.02, 1 - g.y), snow_, deep, crack = 0, near_ = saturate(1.5 - d / 1500); float2 e = effect(i.pos, z), slope = 0, q;
    v /= d, T = normalize(i.light * 2 - 1), T = normalize(T - g * dot(T, g)), B = cross(g, T);
    if (fall < .5) {                                     /* level: dark clear ice with cracks and bubbles in it, snow blown over it */
        q = i.p.xz; float2 bent = q + (float2(vnoise(q * .031), vnoise(q.yx * .031 + 9)) - .5) * 26, a = plates(bent * .011), b = plates(bent * .037 + 5);
        crack = (1 - smoothstep(0, .018 + d * .00002, a.x)) * .9 + (1 - smoothstep(0, .03 + d * .00004, b.x)) * .4 * near_;
        float drift = vnoise(q * float2(.006, .013)) * .55 + vnoise(q * float2(.021, .047) + 3) * .3 + vnoise(q * .19) * .15;
        snow_ = smoothstep(.50, .64, drift), deep = .45 + .4 * vnoise(q * .017 + 40) + .15 * a.y;
        slope = (float2(vnoise(q * .09), vnoise(q * .09 + 17)) - .5) * .03 + (float2(vnoise(q * .5), vnoise(q * .5 + 31)) - .5) * .05 * snow_;
        T = float3(1, 0, 0), B = float3(0, 0, 1);
    } else {                                             /* falling: icicle beside icicle, grown together; thick ones bright, between them blue depth */
        q = float2(i.uv.y, (i.blend.z - .5) * 255); float w = vnoise(float2(q.x * .012, q.y * .05)) * 5 + vnoise(float2(q.x * .035, q.y * .13) + 9) * 1.6, o = .3; float3 h; int k;
        #define ICICLES(y) (abs(frac((y) * .11 + w * .35) * 2 - 1) * .5 + abs(frac((y) * .27 + w * .9 + .3) * 2 - 1) * .3 + vnoise(float2(q.x * .05, (y) * .75)) * .3)
        h = float3(ICICLES(q.y), ICICLES(q.y - o), ICICLES(q.y + o));
        slope.y = clamp((h.y - h.z) / (2 * o) * -2.2, -1.1, 1.1) * saturate(1.4 - d / 2500), slope.x = (vnoise(float2(q.x * .09, q.y * .3)) - .5) * .5;
        deep = saturate(1.05 - h.x), snow_ = smoothstep(.66, .92, g.y + (vnoise(q * float2(.035, .08)) - .5) * .55) + smoothstep(.72, .9, vnoise(float2(q.x * .11, q.y * .16))) * .7, snow_ = saturate(snow_);
    }
    n = normalize(g - T * slope.x - B * slope.y), sun = sunlit(i.p, g, 1 - edge(i.blend.w)), rough = lerp(lerp(.16, .28, fall), .6, snow_);
    f = (.025 + .975 * pow(1 - saturate(-dot(v, n)), 5) * (1 - rough)) * (1 - snow_ * .9);
    m = reflect(v, n), m.y = abs(m.y) + .02, m = normalize(m), sky = sky_seen(m, rough * 6);
    if (ON(REFLECTIONS) && fall < .5 && f > .02) {
        hit = follow(i.p, m, d, rough * .6, there);
#ifdef RAYS
        if (ON(RAY_MIRROR) && hit < 1 && d < 6000) sky = lerp(seen_along(i.p + g * (.3 + d * .001), m, 8000, SOLID, .01 + rough * .2, true), sky, saturate(d / 1000 - 5));
#endif
        sky = lerp(sky, there, hit);
    }
    const float3 lit = SUN * sun * saturate(dot(n, S) * .7 + .3) + sky_light(n);
    c = lerp(float3(.52, .62, .69), float3(.13, .24, .31), smoothstep(.15, .95, deep)) * lit + float3(.02, .05, .07) * SUN * sun * pow(saturate(dot(v, S)), 3) * fall;
    c = lerp(c, float3(.72, .77, .81) * lit, saturate(crack) * .75), c = lerp(c, SNOW * lit, snow_);
    c = lerp(c, sky, f) + SUN * sun * min(ggx(n, v, max(rough, .12), .02), 10) * (1 - snow_) + lamplight(i.pos, i.p, g, n, v, float3(.4, .47, .52), rough, .03);
    return float4(haze(c, i.p, e.y), river_bank(i));
}
float4 river_ps(gout i)
{
    if (i.blend.y > .95) return ice_ps(i);
    const float speed = i.blend.y * 63.75, t = right.w, cross_ = (i.blend.z - .5) * 255; const bool lake = speed < .5;
    float3 g = normalize(i.n), v = i.p - eye.xyz, T, B, n, m, c, sky, there, x; if (g.y < 0) g = -g;
    float d = length(v), z = dot(v, fwd.xyz), f, hit, rough, white, sun, deep, force = ON(WIND) ? wind.z : .3, edge_; float2 q, uv = i.pos.xy * screen.zw, e = effect(i.pos, z), slope;
    v /= d; T = lake ? float3(1, 0, 0) : normalize(i.light * 2 - 1); T = normalize(T - g * dot(T, g)), B = cross(g, T);
    edge_ = river_bank(i);
    q = lake ? i.p.xz - wind.xy * t * (2 + 6 * force) : float2(i.uv.y - speed * t, cross_);                 /* dm, carried along */
    deep = 9 * smoothstep(.23, .36, i.uv.x) * smoothstep(.77, .64, i.uv.x) + 1.5 * edge_;
    { float2 a = q / 128; const uint w = M.t2; const float slow = lake ? t * .012 : speed * t / 128 * .35;
      x = pictures[w].Sample(smp, a * float2(.55, 1.1)).xyz + pictures[w].Sample(smp, float2(a.x + slow, a.y) * float2(1.3, 2.1) + .37).xyz - 1;
      x.xy += (pictures[w].Sample(smp, float2(a.x - slow * .5, a.y) * float2(3.1, 4.3) + .11).xy - .5) * 1.2; }
    { float busy = lake ? .35 + force * .6 : .55 + .9 * vnoise(float2(q.x * .012, q.y * .05)) + .5 * saturate(speed / 30);      /* smooth tongues and broken water beside each other */
      slope = x.xy * .16 * busy * saturate(1.3 - d / 4000); }
    if (ON(RAIN)) slope += drop_rings(i.p.xz, d);
    n = normalize(g - T * slope.x - B * slope.y), rough = clamp(sqrt(.006 + .02 * saturate(d / 2500)), .085, .5);
    sun = sunlit(i.p, g, 1 - edge(i.blend.w)), f = .02 + .98 * pow(1 - saturate(-dot(v, n)), 5) * (1 - rough * .9);
    m = reflect(v, n), m.y = abs(m.y) + rough * .12, m = normalize(m), sky = sky_seen(m, rough * 6);
    if (ON(REFLECTIONS)) {
        hit = follow(i.p, m, d, rough * .5, there);
#ifdef RAYS
        if (ON(RAY_MIRROR) && hit < 1 && f > .03 && d < 6000) sky = lerp(seen_along(i.p + g * (.3 + d * .001), m, 8000, SOLID, .01 + rough * .15, true), sky, saturate(d / 1000 - 5));
#endif
        sky = lerp(sky, there, hit);
    }
    const float3 light = SUN * sun * saturate(dot(g, S) * .8 + .2) + sky_light(g);
    { float2 b = i.p.xz + v.xz * deep * .8 / max(-v.y, .25) + slope * 12; float stones = vnoise(b * .22) * .5 + vnoise(b * .61 + 7) * .3 + vnoise(b * 1.7) * .2;     /* our own bed: the painted one is blue */
      float3 bed = lerp(float3(.055, .05, .042), float3(.21, .19, .16), smoothstep(.25, .75, stones)), left = exp(-deep * (1 + .5 / max(-v.y, .3)) * lerp(float3(.075, .034, .03), float3(.10, .07, .09), M.diffuse.x));
      c = bed * light * left + lerp(float3(.030, .058, .074), float3(.070, .072, .050), M.diffuse.x) * light * (1 - left); }
    c = lerp(c, sky, f) + SUN * sun * min(ggx(n, v, rough, .02), 12) + lamplight(i.pos, i.p, g, n, v, float3(.02, .03, .03), rough, .02);
    /* foam: along the banks, in broken water */
    { float net = lace(q * float2(.5, 1), t * .6), long_ = vnoise(float2(q.x * .018, q.y * .11)) * .6 + vnoise(float2(q.x * .05, q.y * .33) + 3) * .4;
      white = lake || M.diffuse.x > 0 ? 0 : saturate(smoothstep(.60, .80, long_ + .15 * saturate(speed / 20) - .1) * net * .8 + (1 - smoothstep(1.5, 4.5, deep)) * net * saturate(speed / 12) * .7);
      white *= saturate(1.6 - d / 9000); }
    if (M.diffuse.y > 0) {                               /* so cold that ice drifts on it, and a thin sheet grows from the banks */
        float2 w = q + (float2(vnoise(q * .05), vnoise(q * .05 + 11)) - .5) * 14, a = plates(w * float2(.05, .075)); float some = vnoise(q * float2(.006, .02) + 70), shelf = smoothstep(.31, .235, min(i.uv.x, 1 - i.uv.x) + (vnoise(float2(i.uv.y * .05, cross_ * .2)) - .5) * .07);
        float floe = smoothstep(.05, .11, a.x) * step(1.30 - some * .80, a.y + .25), rim = floe * (1 - smoothstep(.11, .24, a.x)); white *= 1 - floe;
        float3 lit = SUN * .85 * sun * saturate(dot(g, S) * .75 + .25) + sky_light(g), old = lerp(float3(.42, .52, .58), float3(.68, .74, .78), saturate(a.y * .5 + rim * .7 + (vnoise(w * .35) - .5) * .5 + (vnoise(w * 1.3) - .5) * .35));
        c = lerp(c, old * lit * (1 - f * .5) + sky * f * .5, floe * .93), c = lerp(c, float3(.50, .60, .66) * lit * .9 + sky * f * .6, shelf * (.45 + .4 * vnoise(float2(i.uv.y * .11, cross_ * .3)))), white *= 1 - shelf * .7;
    }
    c = lerp(c, .78 * (SUN * .8 * sun * saturate(dot(g, S) * .75 + .25) + sky_light(g) * lerp(1.25, .8, rain.z)) + lamplight(i.pos, i.p, g, n, v, .7, .6, .02), white * .92);
    return float4(haze(c, i.p, e.y), edge_);
}
#define LAKE (M.damp == 64)                              /* painted water of N.I.C.E. 2: its material has the waves as second picture */
float4 waves_ps(gout i)
{
    const uint relief_ = LAKE ? M.t2 : M.t1;
    static const float LONG[5] = {190, 110, 64, 37, 21}, ANGLE[5] = {.1, .55, -.45, 1, -.95};
    float4 w = float4(i.p, 1); float2 a = float2(dot(w, M.u1), dot(w, M.v1)), uv = i.pos.xy * screen.zw, slope = 0, q = i.p.xz, e; float3 blow = float3(wind.x, 0, wind.y), v = i.p - eye.xyz, n, m, c, sky, below, x, there;
    float d = length(v), t = right.w, f, z, sun, thick, deep, force = ON(WIND) ? wind.z : .3, g = ON(WIND) ? gust(q) : .5, foot, rest = 0, rough, white, hit, crest; int k;
    float2 run = float2(dot(blow, M.u1.xyz), dot(blow, M.v1.xyz)) * t;
    v /= d, z = dot(i.p - eye.xyz, fwd.xyz), e = effect(i.pos, z), thick = max(reach_of(uv) - z, 0) * d / z, deep = thick * max(-v.y, .02);
    foot = d * length(up.xyz) * 2 * screen.w / sqrt(max(-v.y, .02));
    for (k = 0; k < 5; k++) {
        float o = 6.2832 / LONG[k], s, h = sin(ANGLE[k]), l = cos(ANGLE[k]), much = (.012 + .085 * force) * (.55 + .7 * g) * saturate(.15 + deep * 3 / LONG[k]), seen = saturate(1.4 - foot * 4 / LONG[k]); float2 to = float2(wind.x * l - wind.y * h, wind.x * h + wind.y * l);
        s = o * dot(q, to) - sqrt(98.1 * o) * t + 1.6 * sin(dot(q, float2(-to.y, to.x)) * o * .37 + k * 2.1);
        slope += to * cos(s) * much * seen, rest += much * much * (1 - seen * seen) * .5;
    }
    crest = dot(slope, wind.xy);
    x = pictures[relief_].Sample(smp, a - run * 3).xyz + pictures[relief_].Sample(smp, a * 1.7 - run * 5.5 + .3).xyz + (pictures[relief_].Sample(smp, float2(a.y, -a.x) * .31 - run * 1.2).xyz - .5) * .5 - 1;
    x.xy += (pictures[relief_].Sample(smp, a * 3.7 - run * 9).xy + pictures[relief_].Sample(smp, float2(-a.y, a.x) * 5.9 + run * 7).xy - 1) * 1.1;
    slope += x.xy * (.35 + 1.1 * force) * (.55 + .9 * g) * .15 * (.45 + .55 * saturate(deep / 25)), rest += .004 * saturate(foot * .5) * (.4 + force);
    if (ON(RAIN)) slope += drop_rings(q, d) + (d < 1200 ? wheel_rings(q) : 0);
    n = normalize(float3(slope.x, 1, slope.y)), rough = clamp(sqrt(.007 + rest * 2.5), .085, .45);
    sun = sunlit(i.p, float3(0, 1, 0), 1 - edge(i.blend.w)), f = .02 + .98 * pow(1 - saturate(-dot(v, n)), 5) * (1 - rough * .9);
    m = reflect(v, n), m.y = abs(m.y) + rough * .12, m = normalize(m), sky = sky_seen(m, rough * 6);
    if (ON(REFLECTIONS)) {
        hit = follow(i.p, m, d, rough * .5, there);
#ifdef RAYS
        if (ON(RAY_MIRROR) && hit < 1 && f > .03 && d < 6000) sky = lerp(seen_along(i.p + float3(0, .3 + d * .001, 0), m, 8000, SOLID, .01 + rough * .15, true), sky, saturate(d / 1000 - 5));
#endif
        sky = lerp(sky, there, hit);
    }
    { float2 b = uv + n.xz * .03 * saturate(200 / d) * saturate(thick / 20); if (reach_of(b) < z) b = uv; else thick = max(reach_of(b) - z, 0) * d / z; below = behind.SampleLevel(clamp_smp, b, 0).rgb; }
    if (sun > 0 && thick < 120 && d < 1500) {            /* the sun's net of light on a shallow bottom */
        float3 o = i.p + v * thick; float4 h = float4(o.x + S.x * 6, o.y, o.z + S.z * 6, 1); float2 u = float2(dot(h, M.u1), dot(h, M.v1)) * 1.3; float r = pictures[relief_].Sample(smp, u - run * 4).x + pictures[relief_].Sample(smp, float2(-u.y, u.x) * .8 + run * 3).y;
        below *= 1 + 1.6 * pow(saturate(1 - abs(r - 1) * 2.2), 5) * sun * saturate(luma(SUN) * .4) * saturate(deep / 3) * exp(-thick * .04);
    }
    { float3 left = exp(-thick * float3(.30, .115, .085)); c = below * left + float3(.012, .045, .05) * (SUN * .5 * sun + sky_light(float3(0, 1, 0))) * (1 - left); }      /* water swallows red first */
    c += float3(.01, .055, .045) * SUN * sun * pow(saturate(dot(v, S) * .5 + .5), 4) * saturate(length(slope) * 3);                                        /* light through the crests */
    c = lerp(c, sky, f) + SUN * sun * min(ggx(n, v, rough, .02), 12) + lamplight(i.pos, i.p, float3(0, 1, 0), n, v, float3(.01, .02, .02), rough, .02);
    /* foam: where it runs up the shore, and on the crests in a strong wind */
    hit = vnoise(q * .55 + blow.xz * t * -2) * .5 + vnoise(q * 1.7 + x.xy * 2) * .5;
    white = smoothstep(.62, .95, (1 - saturate(deep / (2.5 + 6 * force))) * (.72 + .28 * sin(deep * 1.4 + t * 1.1 + hit * 4)) + (hit - .5) * .8) * saturate(.3 + force * 1.2) * saturate(2 - d / 2500);
    if (LAKE && M.diffuse.w > .5) white *= .55 * lace(q, t);             /* a harbour has no surf: a little lace along the bank, whose painted ground lies just below */
    if (ON(SURF) && M.diffuse.y > 0 && deep < 30) {      /* a wave comes nearer, breaks, and its foam is drawn back */
        float3 s = swash(q); float line_ = (1 - s.x) * (1 - s.x) * (6 + 14 * force), net = lace(q, t), near_ = saturate(1 - line_ / (6 + 14 * force)) * saturate((1 - s.x) * 8), w = .35 + .16 * line_, o = deep - line_;
        white = max(net * exp(-deep / (1.2 + 2.5 * force)) * (.75 + .25 * cos(6.2832 * s.x)) + .5 * exp(-deep / .9) * (.4 + hit), near_ * saturate(.35 + force) * exp(-o * o / (w * w) * (o < 0 ? 1.6 : .45)) * saturate(.35 + 1.1 * net + hit * .4)) * saturate(2 - d / 2500);
    }
    white = max(white, smoothstep(.62, .85, force * .34 + g * .24 + (hit - .5) * .9 - .12 + crest * 1.2) * saturate(force * 2 - .7) * saturate(deep / 30) * saturate(1.6 - d / 5000));
    c = lerp(c, .75 * (SUN * .8 * sun * saturate(S.y) + sky_light(float3(0, 1, 0)) * lerp(1.3, .8, rain.z)), white * .8);
    return float4(haze(c, i.p, e.y), bank(i.uv) * (LAKE ? 1 : edge(i.blend.z)) * saturate(ON(SURF) && M.diffuse.y > 0 ? deep * .8 + thick * .05 + white : thick * .4 + .35 + white));
}
/* what the wet ground mirrors, over the finished picture: a film of water shows it drawn out, a puddle like a mirror */
float4 wet_ps(gout i) : SV_Target
{
    float3 v = i.p - eye.xyz, g = normalize(i.n), n, m, sky, there; float d = length(v), f, rough, hit; float2 q, e;
    if (d > 9000) discard;
    v /= d, q = wet_at(i.p, g);
    if (max(q.x, q.y) < .02) discard;
    if (M.mode == 208 && pictures[M.t1].Sample(smp, i.uv).a < .5) discard;
    n = g, rough = lerp(.55, .02, q.y);
    if (q.y > 0 && rain.y <= 0) n = normalize(g + float3(vnoise(i.p.xz * .23) - .5, 0, vnoise(i.p.zx * .23 + 31) - .5) * .02 * saturate(1 - d / 1500)), rough = lerp(.55, .10, q.y);      /* ice: uneven, but it stands still */
    else if (q.y > 0) { float2 s = (drop_rings(i.p.xz, d) + (d < 900 ? wheel_rings(i.p.xz) : 0) + (float2(vnoise(i.p.xz * .35 + right.w * 1.3), vnoise(i.p.zx * .35 - right.w * 1.1)) - .5) * .03 * (ON(WIND) ? wind.z * 2 : 1) * saturate(1 - d / 1500)) * q.y; n = normalize(g + float3(s.x, 0, s.y)); }
    f = .02 + .98 * pow(1 - saturate(-dot(v, n)), 5), f *= lerp(q.x * .55, 1, q.y), e = effect(i.pos, dot(i.p - eye.xyz, fwd.xyz));
    m = reflect(v, n), m.y = max(m.y, .02), m = normalize(m), sky = sky_seen(m, rough * 6) * lerp(e.x, 1, q.y * .5);
    if (f > .004) {
        hit = follow(i.p, m, d, rough, there);
#ifdef RAYS
        if (ON(RAY_MIRROR) && hit < 1 && q.y > .15 && d < 2500) sky = lerp(sky, seen_along(i.p + g * (.3 + d * .001), m, 6000, SOLID, .004 + rough * .2, true), saturate(q.y * 3 - .45) * saturate(5 - d / 500));
#endif
        sky = lerp(sky, there, hit);
    }
    f *= saturate((9000 - d) / 3000);
    return float4(haze(sky, i.p, e.y) * f + lamplight(i.pos, i.p, g, n, v, 0, lerp(.34, .09, q.y), .03) * saturate(max(q.x, q.y)), f);
}

float4 water_ps(gout i) : SV_Target
{
    const uint relief_ = LAKE ? M.t2 : M.t1;
    float4 w = float4(i.p, 1); float2 a = float2(dot(w, M.u1), dot(w, M.v1)), uv = i.pos.xy * screen.zw; float3 v = i.p - eye.xyz, n, m, c, sky, below; float d = length(v), t = right.w, f, z, sun, thick; int k; float2 e;
    if (RIVER) return river_ps(i);
    if (M.mode == 240 || (LAKE && abs(i.n.y) < .8)) return ground2_ps(i);      /* a fall of water stays painted */
    if (ON(WAVES)) return waves_ps(i);
    v /= d, z = dot(i.p - eye.xyz, fwd.xyz), e = effect(i.pos, z);
    m = pictures[relief_].Sample(smp, a + t * .02).xyz + pictures[relief_].Sample(smp, a * 1.7 - t * .015).xyz + (pictures[relief_].Sample(smp, a * .31 + t * .006).xyz - .5) * .5 - 1;
    n = normalize(float3(m.x * .13, 1, m.y * .13));
    sun = sunlit(i.p, float3(0, 1, 0), 1 - edge(i.blend.w)), f = .02 + .98 * pow(1 - saturate(-dot(v, n)), 5);
    m = reflect(v, n), m.y = abs(m.y), sky = sky_seen(m, 0);
    if (ON(REFLECTIONS)) {                               /* follow the mirrored sight through the picture */
        float s = 6 + d * .01, last = 0;
        for (k = 0; k < 40; k++) {
            float4 q = to_screen(i.p + m * s); float r;
            if (q.w < 2 || any(q.xy < 0) || any(q.xy > 1)) break;
            r = reach_of(q.xy);
            if (r < q.z && q.z - r < (s - last) * 1.2 + 10) {
                float lo = last, hi = s; int j; float2 b;
                for (j = 0; j < 5; j++) { float mid = (lo + hi) * .5; q = to_screen(i.p + m * mid); if (reach_of(q.xy) < q.z) hi = mid; else lo = mid; }
                b = abs(q.xy - .5) * 2, sky = lerp(sky, behind.SampleLevel(clamp_smp, q.xy, 0).rgb, saturate((1 - max(b.x, b.y)) * 6));
                break;
            }
            last = s, s *= 1.17;
        }
    }
    { float2 b = uv + n.xz * .02 * saturate(200 / d); if (reach_of(b) < z) b = uv; thick = max(reach_of(b) - z, 0) * d / z, below = behind.SampleLevel(clamp_smp, b, 0).rgb; }
    { float3 left = exp(-thick * float3(.30, .115, .085)); c = below * left + float3(.012, .045, .05) * (SUN * .5 * sun + sky_light(float3(0, 1, 0))) * (1 - left); }      /* water swallows red first */
    c = lerp(c, sky, f) + SUN * sun * min(ggx(n, v, .12, .02), 12);
    return float4(haze(c, i.p, e.y), bank(i.uv) * (LAKE ? 1 : edge(i.blend.z)) * saturate(thick * .4 + .35));
}

/* ---- effects at half size */
float3 place_at(int2 px, out float z)
{
    float2 uv = (px * 2 + 1) * screen.zw; float d = depth_map[min(px * 2, int2(screen.xy) - 1)]; z = NEAR / max(d, 1e-6);
    return eye.xyz + (fwd.xyz + right.xyz * (uv.x * 2 - 1) + up.xyz * (1 - uv.y * 2)) * z;
}
[numthreads(8, 8, 1)] void effects_cs(uint3 id : SV_DispatchThreadID)
{
    static const float bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    int2 px = id.xy, top = int2(screen.xy) / 2 - 1; float z, za, zb, noise = (bayer[(px.x & 3) + (px.y & 3) * 4] + .5) / 16, ao = 0, sun = 0, rad = 16, size; float3 p, a, b, n; int k;
    if (any(px > top)) return;
    p = place_at(px, z);
    if (ON(OCCLUSION) && z < 6000) {
        a = place_at(min(px + int2(1, 0), top), za) - p, b = p - place_at(max(px - int2(1, 0), 0), zb); a = abs(za - z) < abs(zb - z) ? a : b;
        b = place_at(min(px + int2(0, 1), top), za) - p; { float3 c = p - place_at(max(px - int2(0, 1), 0), zb); b = abs(za - z) < abs(zb - z) ? b : c; }
        n = normalize(cross(a, b)); if (dot(n, p - eye.xyz) > 0) n = -n;
        size = min(rad / z / length(up.xyz) * screen.y * .25, 90);
        for (k = 0; k < 16; k++) {
            float r = (k + noise) / 16, t = k * 2.4 + noise * 6.2832; float3 s = place_at(clamp(px + int2(round(float2(cos(t), sin(t)) * max(r * size, 1.5))), 0, top), za) - p; float q = dot(s, s);
            ao += max(dot(s, n) - .15 - z * .0015, 0) / (q + 1.5) * saturate(1 - q / (rad * rad)) * max(1, sqrt(q));
        }
        ao = pow(saturate(1 - ao * .16), 1.4), ao = lerp(ao, 1, saturate(z / 6000));
    } else ao = 1;
    if (ON(HAZE)) {
        float3 v = p - eye.xyz; float d = length(v), far_ = min(d, 2500); v /= d;
        for (k = 0; k < 20; k++) {
            float s = (k + noise) / 20; float3 q = eye.xyz + v * far_ * s * s; float dz = dot(q - eye.xyz, fwd.xyz); int c = 0;
            while (c < 3 && dz > cascade_end[c]) c++;
            { float4 m = mul(float4(q, 1), cascade[c]); sun += (dz > cascade_end[3] || !ON(SHADOWS) ? 1 : shadow_tap(float2(.5 + .5 * m.x, .5 - .5 * m.y), c, m.z + .0005)) * s; }
        }
        sun /= 10;
    } else sun = 1;
    /* the beams of headlights in the haze; behind something that stands in them it is dark */
    float glow = 0; uint4 some = lamps_near((px * 2 + 1) * screen.zw);
    if (any(some) && night.x + rain.x + rain.z > 0) {        /* on a dry day nobody would see it */
        float3 v = p - eye.xyz; float d = length(v), far_ = min(d, 1400), was = 0; v /= d;
        for (k = 0; k < 12; k++) { float s = (k + noise) / 12, t = far_ * s * s; glow += luma(lamplit_air((px * 2 + 1) * screen.zw, eye.xyz + v * t, v, 1)) * (far_ * 2 * s / 12) * exp(-t * (eye.w + snow.z / 160)) /* in fog there and back */; }
        glow *= .00011 + .0006 * rain.x + .00025 * rain.z;
    }
    raw_out[px] = float4(ao, saturate(sun), min(z, 6e4) /* what it holds ends at 65504, and the sky is farther */, min(glow, 4));
}
[[vk::binding(13, 1)]] Texture2D<float4> raw;
[numthreads(8, 8, 1)] void smooth_cs(uint3 id : SV_DispatchThreadID)      /* over the 4 x 4 pattern of the noise */
{
    int2 px = id.xy, top = int2(screen.xy) / 2 - 1; float4 m, sum = 0; int x, y;
    if (any(px > top)) return;
    m = raw[px];
    for (y = -2; y < 2; y++) for (x = -2; x < 2; x++) { float4 q = raw[clamp(px + int2(x, y), 0, top)]; float w = exp(-abs(q.z - m.z) / m.z * 40) + 1e-4; sum += float4(q.xy, 1, q.w) * w; }
    effects_out[px] = float4(sum.xy / sum.z, m.z, sum.w / sum.z);
}
/* what the haze shows of the beams, over the finished picture */
float4 beams_ps(sout i) : SV_Target
{
    float2 at = i.pos.xy * .5 - .5, f = frac(at), s = 0; int2 b = int2(at), top = int2(screen.xy) / 2 - 1; float z = min(reach_of(i.pos.xy * screen.zw), 6e4); int k;
    for (k = 0; k < 4; k++) { int2 o = int2(k & 1, k >> 1); float4 e = effects[clamp(b + o, 0, top)]; s += float2(e.w, 1) * ((o.x ? f.x : 1 - f.x) * (o.y ? f.y : 1 - f.y) / (.02 + abs(e.z - z) / z) + 1e-5); }
    return float4(float3(1, .90, .76) * s.x / s.y, 0);
}

/* ---- motion: how far a pixel has come since the last frame, in parts of the picture; z, w: how far away it is and was */
[[vk::binding(16, 1)]] Texture2D<float4> moves_map;
[[vk::binding(26, 1)]] Texture2D<float4> was_moves;
[[vk::binding(17, 1)]] Texture2D<float4> now;            /* this frame alone */
[[vk::binding(18, 1)]] Texture2D<float4> steady;         /* with those before it; a: how many */
[[vk::binding(19, 1)]] Texture2D<float4> past;
[[vk::binding(20, 1)]] Texture2D<float4> tiles;
[[vk::binding(21, 1)]] Texture2D<float4> blurred;
[[vk::binding(22, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> now_out;
[[vk::binding(23, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> steady_out;
[[vk::binding(24, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> tiles_out;
[[vk::binding(25, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> blurred_out;
[[vk::binding(50, 1)]] StructuredBuffer<float4> eyes_now;             /* x: how far the eye is open, log2, y: so many times brighter, z: how bright the frame was, log2 */
[[vk::binding(50, 1)]] RWStructuredBuffer<float4> eyes_out;
/* a number that is none would stay in the frames added up, and spread */
bool sound(float3 c) { return all(c > -1e5) && all(c < 1e5); }
float3 tame(float3 c) { return c / (1 + luma(c)); }      /* bright spots count less */
float3 untame(float3 c) { return c / max(1 - luma(c), 1e-3); }
float2 onto(float3 q, float3 r, float3 u, float3 f) { float z = max(dot(q, f), .1); return float2(.5 + .5 * dot(q, r) / z, .5 - .5 * dot(q, u) / z); }
/* a place of the finished picture in a frame, which may be smaller */
int2 inside(int2 p) { return screen.x == whole.x ? p : min(int2((p + .5) * whole.zw * screen.xy), int2(screen.xy) - 1); }
/* the steady picture is a little soft while the camera moves: half of what it lost comes back, but nothing beyond the neighbours */
float3 crisp(int2 p)
{
    int2 top = int2(whole.xy) - 1; float3 c = tame(steady[p].rgb), a = tame(steady[clamp(p + int2(1, 0), 0, top)].rgb), b = tame(steady[clamp(p - int2(1, 0), 0, top)].rgb), d = tame(steady[clamp(p + int2(0, 1), 0, top)].rgb), e = tame(steady[clamp(p - int2(0, 1), 0, top)].rgb);
    if (!ON(STEADY)) return steady[p].rgb;
    return untame(clamp(c + (c - (a + b + d + e) * .25) * lerp(1.1, .6, screen.x * whole.z), min(c, min(min(a, b), min(d, e))), max(c, max(max(a, b), max(d, e)))));
}
float4 moves_ps(sout i) : SV_Target
{
    float2 uv = i.pos.xy * screen.zw - jitter.xy; float d = depth_map[int2(i.pos.xy)], z = NEAR / max(d, 1e-7); float3 q = (fwd.xyz + right.xyz * (uv.x * 2 - 1) + up.xyz * (1 - uv.y * 2)) * z + was_at.xyz * (d > 0);
    return float4(was_at.w > 0 && dot(q, was_fwd.xyz) > .1 ? uv - onto(q, was_right.xyz, was_up.xyz, was_fwd.xyz) : 0, min(z, 6e4), clamp(dot(q, was_fwd.xyz), 0, 6e4));
}
struct win { oin i; [[vk::location(9)]] float4 w0 : W0; [[vk::location(10)]] float4 w1 : W1; [[vk::location(11)]] float4 w2 : W2; };
struct wout { float4 pos : SV_Position; float3 p : P; float3 q : Q; float2 uv : UV; };        /* from the eye: now, and then */
wout moved_vs(win w)
{
    wout o; oout a = object_placed(w.i, eye.xyz, false); float4 l = float4(w.i.p, 1);
    o.pos = seen(a.p), o.p = a.p - eye.xyz, o.q = float3(dot(l, w.w0), dot(l, w.w1), dot(l, w.w2)) - eye.xyz + was_at.xyz, o.uv = w.i.uv;
    return o;
}
float4 moved_ps(wout i) : SV_Target
{
    float z = dot(i.p, fwd.xyz);
    clip(NEAR / max(depth_map[int2(i.pos.xy)], 1e-7) * 1.004 + .1 - z);
    if (M.cut) clip(PICTURE(M.t1).Sample(smp, i.uv).a - .5);
    return float4(dot(i.q, was_fwd.xyz) > .1 ? onto(i.p, right.xyz / dot(right.xyz, right.xyz), up.xyz / dot(up.xyz, up.xyz), fwd.xyz) - onto(i.q, was_right.xyz, was_up.xyz, was_fwd.xyz) : 0, z, max(dot(i.q, was_fwd.xyz), 0));
}
/* ---- the samples of a pixel, then the frames */
[numthreads(8, 8, 1)] void merge_cs(uint3 id : SV_DispatchThreadID)
{
    float3 c = 0; float w = 0, k; int s;
    if (any(id.xy >= uint2(screen.xy))) return;
    for (s = 0; s < 4; s++) { float3 x = hdr.Load(id.xy, s).rgb; k = 1 / (1 + luma(x)), c += x * k, w += k; }
    c /= w, now_out[id.xy] = float4(sound(c) ? c : 0, 1);
}
float3 past_at(float2 uv, out float n)                   /* a bicubic look in five: a plain one would blur the picture a little more each frame */
{
    float2 p = uv * whole.xy, m = floor(p - .5) + .5, f = p - m, a = f * (-.5 + f * (1 - .5 * f)), b = 1 + f * f * (-2.5 + 1.5 * f), c = f * (.5 + f * (2 - 1.5 * f)), d = f * f * (-.5 + .5 * f), k = b + c;
    float2 t0 = (m - 1) * whole.zw, t1 = (m + c / k) * whole.zw, t2 = (m + 2) * whole.zw; float4 mid = past.SampleLevel(clamp_smp, t1, 0); float3 s = tame(mid.rgb) * k.x * k.y; float w = k.x * k.y;
    n = past.SampleLevel(clamp_smp, uv, 0).a;
    s += tame(past.SampleLevel(clamp_smp, float2(t0.x, t1.y), 0).rgb) * a.x * k.y + tame(past.SampleLevel(clamp_smp, float2(t2.x, t1.y), 0).rgb) * d.x * k.y, w += (a.x + d.x) * k.y;
    s += tame(past.SampleLevel(clamp_smp, float2(t1.x, t0.y), 0).rgb) * a.y * k.x + tame(past.SampleLevel(clamp_smp, float2(t1.x, t2.y), 0).rgb) * d.y * k.x, w += (a.y + d.y) * k.x;
    return max(s / w, 0);
}
float3 ycc(float3 c) { return float3(dot(c, float3(.25, .5, .25)), .5 * (c.r - c.b), dot(c, float3(-.25, .5, -.25))); }
float3 rgb(float3 c) { return float3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }
[numthreads(8, 8, 1)] void steady_cs(uint3 id : SV_DispatchThreadID)
{
    int2 to = id.xy, px = inside(to), top = int2(screen.xy) - 1; const bool small = screen.x < whole.x; float sure = 1, all_ = 0; float3 c, m = 0, q = 0, h, dev; float4 near_ = float4(0, 0, 1e9, 0); float2 uv; float n, w, new_, k; int x, y;
    if (any(to >= int2(whole.xy))) return;
    c = now[px].rgb;
    if (small) {                                         /* fewer points than pixels: each frame has its points elsewhere. What lies near this pixel counts, and as much as it is near */
        for (sure = 0, c = 0, y = -1; y <= 1; y++) for (x = -1; x <= 1; x++) {
            int2 o = clamp(px + int2(x, y), 0, top); float2 d = ((px + int2(x, y) + .5) * screen.zw - jitter.xy - (to + .5) * whole.zw) * whole.xy; float g = exp(-dot(d, d) * 1.9);
            c += tame(now[o].rgb) * (g + 1e-4), all_ += g + 1e-4, sure = max(sure, g);
        }
        c = untame(c / all_);
    }
    if (!ON(STEADY) || was_at.w == 0) { steady_out[to] = float4(c, sure); return; }
    for (y = -1; y <= 1; y++) for (x = -1; x <= 1; x++) {
        int2 o = clamp(px + int2(x, y), 0, top); float3 s = ycc(tame(now[o].rgb)); float4 v = moves_map[o];
        m += s, q += s * s; if (v.z < near_.z) near_ = v;                                       /* the edge of a car moves with the car */
    }
    { float4 v = moves_map[px]; if (near_.z > v.z * .97 - 1) near_ = v; }                                    /* but a road is no edge: its nearer pixels move faster */
    uv = (to + .5) * whole.zw - near_.xy;
    if (any(uv < 0) || any(uv > 1)) { steady_out[to] = float4(c, sure); return; }
    {   /* something stood before it: what is there now was not seen yet */
        int2 a = int2(floor(uv * screen.xy - .5)); float off = 1e9; for (x = 0; x < 4; x++) off = min(off, abs(was_moves[clamp(a + int2(x & 1, x >> 1), 0, top)].z - near_.w));
        const float most = min(.6 + near_.w * (.01 + near_.w * length(up.xyz) * screen.w * .1), near_.w * .1 + 4);
        if (off > most) for (x = 0; x < 16; x++) off = min(off, abs(was_moves[clamp(a + int2(x & 3, x >> 2) - 1, 0, top)].z - near_.w));      /* the edge was looked for among the neighbours, so it may have been a pixel further away: leaves flickered without this */
        if (off > most) {          /* along a flat road the distance grows with its square from pixel to pixel */ steady_out[to] = float4(c, sure); return; }
    }
    m /= 9, dev = sqrt(max(q / 9 - m * m, 0)) * 1.25 + 1e-4, h = ycc(past_at(uv, n));
    h -= m, k = max(max(abs(h.x) / dev.x, abs(h.y) / dev.y), abs(h.z) / dev.z), h = m + h / max(k, 1);              /* what no neighbour looks like is no longer there */
    new_ = saturate(abs(luma(tame(picture[px].rgb)) - luma(tame(behind[px].rgb))) * 6 - .1) * .35;          /* smoke, rain, water: they have no motion of their own here */
    n = min(n + sure, small ? 24 : 16), w = max(sure / n, max(new_, .06 + .14 * saturate(length(near_.xy * screen.xy) / 16)) * (small ? sure : 1)), n = k > 3 ? min(n, 6) : n;
    h = untame(rgb(lerp(h, ycc(tame(c)), w))), steady_out[to] = sound(h) ? float4(h, n) : float4(c, sure);
}
/* ---- what moves fast is drawn out, as a camera's shutter does; draw.a = size of a tile. The longest way within a tile tells how far to look */
float2 way(int2 px) { float2 v = moves_map[px].xy * screen.xy * jitter.z; return v * min(1, 2 * draw.a / max(length(v), 1e-3)); }
[numthreads(8, 8, 1)] void tiles_cs(uint3 id : SV_DispatchThreadID)
{
    int2 from = id.xy * draw.a, px; float2 most = 0; float len = 0; uint x, y;
    if (any(from >= int2(screen.xy))) return;
    for (y = 0; y < draw.a; y++) for (x = 0; x < draw.a; x++) { px = from + int2(x, y); if (all(px < int2(screen.xy))) { float2 v = way(px); float l = dot(v, v); if (l > len) len = l, most = v; } }
    tiles_out[id.xy] = float4(most, 0, 0);
}
[numthreads(8, 8, 1)] void blur_cs(uint3 id : SV_DispatchThreadID)
{
    int2 px = id.xy, size = int2(whole.xy), t = inside(px) / int(draw.a), last = (int2(screen.xy) - 1) / int(draw.a); const float more = whole.x * screen.z; float2 far_ = 0, own; float len = 0, z, mine, w, all_, noise; float3 c, sum; int x, y, k;
    if (any(px >= size)) return;
    c = crisp(px);
    for (y = -1; y <= 1; y++) for (x = -1; x <= 1; x++) { float2 v = tiles[clamp(t + int2(x, y), 0, last)].xy; float l = dot(v, v); if (l > len) len = l, far_ = v; }
    len = sqrt(len) * more, far_ *= more;
    if (len < 1) { blurred_out[px] = float4(c, 1); return; }
    own = way(inside(px)) * more, mine = length(own), z = moves_map[inside(px)].z, noise = frac(52.9829 * frac(dot(float2(px), float2(.06711056, .00583715)))) - .5;
    all_ = 1 / max(mine, 1), sum = c * all_;
    for (k = 0; k < 14; k++) {
        float2 off = far_ * ((k + .5 + noise * .95) / 14 - .5); int2 q = clamp(px + int2(round(off)), 0, size - 1); float d = length(off), zq = moves_map[inside(q)].z, vq = length(way(inside(q))) * more * .5, soft = .06 * min(z, zq) + .5;
        float front = saturate(1 - (zq - z) / soft), back = saturate(1 - (z - zq) / soft), half_ = mine * .5;
        w = front * saturate(1 - d / max(vq, .5)) + back * saturate(1 - d / max(half_, .5)) + (1 - smoothstep(.95 * vq, 1.05 * vq + .01, d)) * (1 - smoothstep(.95 * half_, 1.05 * half_ + .01, d)) * 2;
        sum += min(steady[q].rgb, 30) * w, all_ += w;
    }
    blurred_out[px] = float4(sum / all_, 1);
}

/* ---- bloom: draw.a = step, + 256: out of the steady picture */
[numthreads(8, 8, 1)] void down_cs(uint3 id : SV_DispatchThreadID)
{
    uint w, h, step = draw.a & 255; bloom_out[step].GetDimensions(w, h); if (id.x >= w || id.y >= h) return;
    float2 t = 1 / float2(w, h), uv = (id.xy + .5) * t; float4 c = 0; int k;
    for (k = 0; k < 4; k++) { float2 q = uv + (float2(k & 1, k >> 1) - .5) * t; float4 x = step ? bloom.SampleLevel(clamp_smp, q, step - 1) : min(draw.a > 255 ? steady.SampleLevel(clamp_smp, q, 0) : picture.SampleLevel(clamp_smp, q, 0), 12); c += x; }
    bloom_out[step][id.xy] = c / 4;
}
[numthreads(8, 8, 1)] void up_cs(uint3 id : SV_DispatchThreadID)
{
    uint w, h; bloom_out[draw.a].GetDimensions(w, h); if (id.x >= w || id.y >= h) return;
    float2 t = 1 / float2(w, h), uv = (id.xy + .5) * t; float4 c = 0; int x, y;
    for (y = -1; y <= 1; y++) for (x = -1; x <= 1; x++) c += bloom.SampleLevel(clamp_smp, uv + float2(x, y) * t * 2, draw.a + 1) * (2 - abs(x)) * (2 - abs(y)) / 16;
    bloom_out[draw.a][id.xy] = lerp(bloom_out[draw.a][id.xy], c, .6);
}

/* ---- a photo: what is not at the lens's distance becomes a disc. draw.a = frames so far of this very view; each looks at other places */
float disc(float z) { return min(lens.y * abs(1 / lens.x - 1 / z), lens.z); }
[numthreads(8, 8, 1)] void lens_cs(uint3 id : SV_DispatchThreadID)
{
    int2 px = id.xy, size = int2(whole.xy); if (any(px >= size)) return;
    float z = NEAR / max(depth_map[inside(px)], 1e-7), own = disc(z), near_ = min(own + 1.5, lens.z), w = 1 / max(3.14159 * own * own, 1), all_ = w, turn_ = frac(52.9829 * frac(dot(float2(px), float2(.06711056, .00583715)))) + draw.a * .7548777, more = frac(corner(px) + draw.a * .5698403); float3 sum = crisp(px) * w; int k;
    for (k = 0; k < 64; k++) {                           /* half of them within its own disc, half around it, where nearer things may spread to here */
        bool in_ = k < 32; float a2 = in_ ? 0 : near_ * near_, b2 = in_ ? near_ * near_ : lens.z * lens.z; if (b2 <= a2) continue;
        float d = sqrt(lerp(a2, b2, ((k & 31) + more) / 32)), a = 6.2831853 * (turn_ + k * .61803399); int2 q = px + int2(round(float2(cos(a), sin(a)) * d)); if (any(q < 0) || any(q >= size)) continue;
        float zq = NEAR / max(depth_map[inside(q)], 1e-7), r = disc(zq); if (zq > z) r = min(r, own);
        float x = saturate(r - d + .5) / max(3.14159 * r * r, 1) * 3.14159 * (b2 - a2) / 32;
        sum += min(steady[q].rgb, 30) * x, all_ += x;
    }
    sum /= all_;
    blurred_out[px] = float4(draw.a ? lerp(blurred_out[px].rgb, sum, 1. / (draw.a + 1)) : sum, 1);
}
/* ---- the eye: in the open, by day and by night, it takes the picture as it is. Where it is much darker it opens within some seconds, in the light again it closes faster */
[numthreads(1, 1, 1)] void eyes_cs(uint3 id : SV_DispatchThreadID)
{
    float sum = 0, all_ = 0, was = eyes_out[0].x, now; int x, y;
    for (y = 0; y < 9; y++) for (x = 0; x < 16; x++) { float2 uv = (float2(x, y) + .5) / float2(16, 9), d = (uv - float2(.5, .55)) * 2; float w = exp(-dot(d, d) * 1.5); sum += log2(luma(bloom.SampleLevel(clamp_smp, uv, 5).rgb) + .002) * w, all_ += w; }
    sum /= all_, now = clamp((eyes.x - sum) * .8, 0, 1.1);
    if (!sound(sum)) now = 0; else if (eyes.y >= 0 && sound(was)) now = lerp(now, was, exp(-eyes.y * (now < was ? 1.7 : .9)));
    eyes_out[0] = float4(now, exp2(now), sum, 0);
}

/* ---- the light of the scene becomes a picture */
float3 film(float3 x) { x *= .72; return saturate(x * (2.51 * x + .03) / (x * (2.43 * x + .59) + .14)); }
float4 final_ps(sout i) : SV_Target
{
    int2 px = int2(i.pos.xy); float3 c = 0, b; float w = 0, k; int s;
    for (s = 0; s < 4 && !draw.a; s++) { float3 x = hdr.Load(px, s).rgb; k = 1 / (1 + luma(x)), c += x * k, w += k; }        /* bright samples must not outweigh an edge */
    c /= max(w, 1e-6), b = bloom.SampleLevel(clamp_smp, i.pos.xy * whole.zw, 0).rgb;
    if (draw.a) c = draw.a == 2 ? blurred[px].rgb : crisp(px);
    if (ON(GLASS_DROPS) && rain.w > 0) {                 /* a drop is a small lens: the world stands on its head in it */
        float4 d = drops[px]; float2 g; float r;
        if (d.x > .02) {
            r = d.y / d.x * whole.y, g = -float2(drops[px + int2(1, 0)].x - drops[px - int2(1, 0)].x, drops[px + int2(0, 1)].x - drops[px - int2(0, 1)].x) * .5 * r / 1.54;
            float l = length(g), m = smoothstep(.10, .32, d.x); float2 at; float3 x = 0;
            g *= min(1, 1.1 / max(l, 1e-3)), l = min(l, 1.1), at = i.pos.xy * whole.zw - g * float2(whole.y * whole.z, 1) * .20;
            for (s = 0; s < 4; s++) x += min(picture.SampleLevel(clamp_smp, at + (float2(s & 1, s >> 1) - .5) * 3 * whole.zw, 0).rgb, 12) * .25;
            x = x * (1.02 - .55 * pow(l / 1.1, 3)) + AIR * .30 * smoothstep(.45, 1, -g.y) * m;
            c = lerp(c, x, m * .95);
        }
        c = lerp(c, sky_light(float3(0, 1, 0)) * .9 + AIR * .35, saturate(d.z));
    }
    if (ON(BLOOM)) c = lerp(c, b, .06);
    c *= eyes.z * (ON(EYES) ? eyes_now[0].y : 1);
    c = film(c), c = lerp(luma(c), c, ON(NATURAL) ? .96 : 1.03), c = pow(saturate(c), 1 / 2.2);
    if (tint_low.w > 0) {                                /* a filter for each place of N.I.C.E. 1: black and white stay */
        const float y = luma(c); c += tint_low.w * (c * c * (3 - 2 * c) - c) + tint_low.rgb * 4 * y * (1 - y) * (1 - y) + tint_high.rgb * 6 * y * y * (1 - y), c = saturate(lerp(luma(c), c, 1 + tint_high.w));
    }
    return float4(c + (frac(52.9829 * frac(dot(i.pos.xy, float2(.06711056, .00583715)))) - .5) / 255, 1);
}

/* ---- smoke, dust, sparks, tyre marks: as in shader.hlsl, but lit, in the shadow or not, and without an edge where smoke meets the ground */
struct xin { [[vk::location(0)]] float3 p : POSITION; [[vk::location(1)]] float2 uv : TEXCOORD; [[vk::location(2)]] float4 col : COLOR; };
struct xout { float4 pos : SV_Position; float3 p : P; float2 uv : UV; float4 col : COLOR; float open : OPEN; /* .15 = in a tunnel, where no sky lights it .. 1 */ };
xout fx2_vs(xin i) { xout o; o.open = lerp(.15, 1, in_rain(i.p)), o.p = i.p, o.pos = mul(float4(i.p, 1), view_proj), o.uv = i.uv, o.col = i.col; return o; }
/* a piece of the ideal line: arrowheads on the road, uv.x 4 .. 5 across, uv.y one for each */
float strip_part(float2 uv)
{
    float x = abs(uv.x * 2 - 9), y = frac(uv.y + x * .30), w = max(fwidth(uv.y) * 1.5, .02), k = smoothstep(0, w, y) * (1 - smoothstep(.62, .62 + w, y));
    return lerp(k, .85, saturate(fwidth(uv.y) * 2 - .3)) * (1 - smoothstep(.86, 1, x));
}
float4 fx2_ps(xout i) : SV_Target
{
    if (draw.a == 7 && i.uv.x >= 3.5) {                  /* as bright by night as by day: it is no light, only a sign */
        float k = strip_part(i.uv) * i.col.a * .85;
        return float4(lin(i.col.rgb) * .9 / max(eyes.z * (ON(EYES) ? eyes_now[0].y : 1), 1e-3) * k, k);
    }
    if (draw.a == 8) {                                   /* water in the air: mist, and with v below 0 .. -1 drops drawn out along their way */
        float3 w = i.p - eye.xyz; float far_ = dot(w, fwd.xyz), k, r = length(frac(abs(i.uv)) * 2 - 1); float2 h = effect(i.pos, far_); bool mist = i.uv.y >= 0;
        k = mist ? pow(saturate(1 - r), 1.5) * (.55 + .45 * vnoise(i.uv * 5 + i.col.r * 60)) : saturate(1.6 - r * 1.6);
        k *= i.col.a * saturate((reach_of(i.pos.xy * screen.zw) - far_) / (mist ? 5 : 1)) * saturate((far_ - 6) / (mist ? 12 : 60));
        w = (SUN * sunlit(i.p, float3(0, 1, 0), 1) * (.3 + .9 * pow(saturate(dot(normalize(w), S)), 6)) + (sky_light(float3(0, 1, 0)) * 1.25 + AIR * .25) * i.open) * (mist ? .8 : 1.1) + min(lamplit_air(i.pos.xy * screen.zw, i.p, normalize(w), .6), 3) * (mist ? .45 : .8);
        return float4(haze(w, i.p, h.y) * k, k);
    }
    if (draw.a == 9) {                                   /* billows: a ball of noise, lit from the side the sun stands on; the hot ones glow, from white to a dark red */
        float2 kind = floor(i.uv * .5), q = (i.uv - kind * 2) * 2 - 1, s = q * 1.3 + kind.x * 7.31; float3 w = i.p - eye.xyz, d = normalize(w), n, c; float far_ = dot(w, fwd.xyz), r = length(q), heat = kind.y / 31, k, f, t = right.w; float2 h = effect(i.pos, far_);
        f = vnoise(s * 1.7 - float2(0, t * (.25 + 2 * heat))) * .52 + vnoise(s * 4.1 + float2(9, -t * (.4 + 4 * heat))) * .3 + vnoise(s * 9.3 + float2(t * .3, 31)) * .18;
        k = smoothstep(.05, .75, (1 - r) * (.45 + 1.75 * f)) * i.col.a * saturate((reach_of(i.pos.xy * screen.zw) - far_) / 9) * saturate((far_ - 5) / 18);
        if (k <= .002) discard;
        n = normalize(normalize(right.xyz) * (ddx(f) * 0 + q.x) + normalize(up.xyz) * -q.y - d * (.35 + sqrt(saturate(1 - r * r))) + (f - .5) * 1.4);
        c = lin(i.col.rgb) * (SUN * sunlit(i.p, float3(0, 1, 0), 1) * (.22 + .6 * saturate(dot(n, S)) + .35 * pow(saturate(dot(d, S)), 5)) + sky_light(n) * i.open + min(lamplit_air(i.pos.xy * screen.zw, i.p, d, .5), 4) * .8) * (.55 + .75 * f);
        heat = saturate(heat * 1.5 * (.35 + 1.1 * f) * (1.25 - r * .7) - .12);
        c = c * (1 - heat) + lerp(float3(1, .13, .015), float3(1, .55, .20), smoothstep(.15, .85, heat)) * heat * heat * 26;
        return float4(haze(c, i.p, h.y) * k, k * (1 - .75 * heat));
    }
    if (draw.a == 5 && i.uv.x >= 4) {                    /* flames of the exhaust, painted here: see jet() in effects.c */
        float kind = floor(i.uv.x / 4), u = i.uv.x - kind * 4, y = i.uv.y, power = i.col.r, seed = i.col.g * 91, t = right.w, r, k, n, m; bool disc = kind > 3; int style = (int)(disc ? kind - 3 : kind); float3 c = 0;
        float puff = style == 2 ? .3 : 1; if (i.col.b > .5) style = 4;           /* like a real car: a gear change only flashes a little */
        if (disc) {                                      /* the mouth glows */
            r = length(float2(u * 2 - 1, y)), k = exp(-r * r * 9) * saturate(1.4 - r * 1.4);
            c = (style == 1 ? float3(1, .16, .03) * 5 : style == 2 ? float3(.35, .5, 1) * 1.6 : style == 3 ? float3(.3, .45, 1) * 5 : float3(1, .45, .12) * 7 * puff) * k;
        } else {
            n = vnoise(float2(u * 5 - t * 23 + seed, y * 1.6 + seed)), m = vnoise(float2(u * 13 - t * 41 + seed, y * 4 - seed));
            if (style == 1) {                            /* a long orange streak in threads, wide at the mouth, frayed at the end */
                r = abs(y + (n - .5) * .5 * u) / lerp(.55, .95, u), k = saturate(1 - r * r) * pow(1 - u, 1.25) * saturate(u * 30);
                k *= .35 + 1.3 * vnoise(float2(u * 2.5 - t * 17 + seed, y * 7 + seed)) * lerp(.7, 1.1, m);
                c = lerp(float3(1, .5, .14), float3(1, .20, .03), saturate(u * 1.6 + r * .4)) * k * 5;
            } else if (style == 2) {                     /* blue and thin at the root, then yellow tongues that tear off */
                float reach_ = .5 + .5 * vnoise(float2(t * 19 + seed, seed)), f = u / reach_, w = lerp(.42, .85, smoothstep(0, .5, f)) * (1 - .75 * f);
                r = abs(y + (n - .5) * 1.1 * f) / max(w, .02), k = saturate(1 - r * r) * saturate(1.05 - f + (m - .5) * .9 * f);
                c = lerp(float3(.10, .25, 1) * 1.7, lerp(float3(1, .62, .22), float3(1, .25, .04), saturate(f * 1.2 - .2)) * 6, smoothstep(.10, .38, f)) * k;
            } else if (style == 3) {                     /* a clean cone of blue with bright knots */
                r = abs(y) / (.55 * (1 - u) + .06), k = saturate(1 - r * r) * (1 - u) * (.85 + .3 * m);
                c = lerp(float3(.16, .22, 1), float3(.75, .85, 1), pow(saturate(1 - r), 2) * (.45 + .55 * pow(.5 + .5 * cos(u * 26 - .6), 3)) * (1 - u)) * k * 6;
            } else {                                     /* a gear is changed: a short puff of fire */
                r = length(float2(u * 1.7 - .62, y * .9)) * 1.25 + (n - .5) * .6, k = saturate(1 - r) * (.6 + .8 * m);
                c = lerp(float3(1, .22, .03), float3(1, .7, .3), saturate(k * 1.4)) * k * 9 * puff;
            }
        }
        r = dot(i.p - eye.xyz, fwd.xyz);
        return float4(c * (.35 + .65 * power) * saturate((r - 2) / 4) * exp(-length(i.p - eye.xyz) * (eye.w + snow.z / 700)), 0);
    }
    float4 x = i.col; float3 v = i.p - eye.xyz, c, up = float3(0, 1, 0); float z = dot(v, fwd.xyz), sun; float2 e;
    if (draw.a != 1) x *= pictures[draw.material].Sample(smp, i.uv);
    c = lin(x.rgb);
    if (draw.a == 6) {                                   /* the glare of a lamp: a small core, a soft halo, thin rays; bloom does the rest */
        float2 q = i.uv * 2 - 1; float r = length(q), ray = pow(saturate(1 - r), 2) * (exp(-abs(q.y) * 46) + exp(-abs(q.x) * 60) * .5);
        return float4(lin(i.col.rgb) * i.col.a * saturate(1 - r) * (7 * exp(-r * r * 60) + .9 * exp(-r * r * 9) + .9 * ray) * exp(-length(v) * (eye.w + snow.z / 700)), 0);
    }
    if (draw.a >= 4) return float4(c * x.a * (draw.a == 4 ? 14 : 5) * exp(-length(v) * (eye.w + snow.z / 700)), 0);
    if (draw.a == 3) x.a *= saturate((reach_of(i.pos.xy * screen.zw) - z) / 6);
    e = effect(i.pos, z), sun = sunlit(i.p, up, 1);
    c *= SUN * sun * (draw.a == 3 ? .5 + .5 * pow(saturate(dot(normalize(v), S)), 4) : saturate(S.y)) + sky_light(up) * i.open * (draw.a ? 1 : e.x) + (draw.a == 3 ? min(lamplit_air(i.pos.xy * screen.zw, i.p, normalize(v), .3), 3) * .5 : 0);
    return float4(haze(c, i.p, e.y) * x.a, x.a);
}
/* the same into the picture that water and wet ground mirror, which has no depth of its own: lamps, flames, sparks */
float4 fx_behind_ps(xout i) : SV_Target { clip(reach_of(i.pos.xy * screen.zw) - dot(i.p - eye.xyz, fwd.xyz) + 1); return fx2_ps(i); }

/* ---- falling rain, without any list: draw.a = 0 near, 1 far, 2 where drops burst on what lies open to the sky */
struct rout { float4 pos : SV_Position; float2 uv : UV; float2 much : MUCH; float3 p : P; nointerpolation float3 lit : LIT; };
rout rain_vs(uint vid : SV_VertexID, uint id : SV_InstanceID)
{
    static const uint corner_[6] = {0, 1, 2, 2, 1, 3};
    static const float3 BOX[5] = {float3(240, 170, 240), float3(900, 420, 900), float3(420, 1, 420), float3(170, 130, 170), float3(620, 340, 620)};
    uint q = corner_[vid], h = mixed(id * 3 + draw.a * 77777 + 1), h2 = mixed(h), h3 = mixed(h2); float3 r = float3(h & 65535, h2 & 65535, h3 & 65535) / 65535., box = BOX[min(draw.a, 4)], p, l, side, v; float t = right.w, pixel = length(up.xyz) * 2 * screen.w, z, w, y; rout o = (rout)0;
    o.pos = float4(0, 0, -1, 1), o.uv = float2(q & 1 ? 1 : -1, q >> 1);
    if (draw.a == 5) {                                   /* grains of sand: they skim over the ground */
        const float s = .02 + .02 * r.y; box = float3(620, 1, 620);
        v = float3(wind.x, 0, wind.y) * (95 + 60 * r.y);
        p = eye.xyz + (frac(r + v * fmod(t, 3600) / box - (eye.xyz + fwd.xyz * box.x * .3) / box) - .5) * box + fwd.xyz * box.x * .3;
        if (!roof_over(p.xz, y) || y > eye.y + 40) return o;
        p.y = y + .15 + 13 * pow(h3 >> 16 & 255, 3) / 16581375. + .5 * sin(t * 3 + r.x * 40), z = dot(p - eye.xyz, fwd.xyz);
        if (z < 6) return o;
        l = (v - moves.xyz) * .006, side = normalize(cross(l, p - eye.xyz) + 1e-5), w = max(s, z * pixel * .6);
        o.much = float2(s / w * saturate((z - 6) / 12) * saturate((box.x * .8 - z) / (box.x * .3)) * veils(p.xz), 0), p += side * o.uv.x * w - l * o.uv.y;
    } else if (draw.a > 2) {                                    /* flakes: they sink slowly and tumble; what counts is how they pass the eye */
        const float s = .034 + .046 * r.z * r.z;
        v = float3(wind.x, 0, wind.y) * wind.z * (38 + 22 * r.y), v.y = -(9 + 6 * r.x);
        p = r + v * fmod(t, 3600) / box, p += float3(sin(t * (1.1 + r.x) + r.z * 40), .3 * sin(t * 1.7 + r.y * 40), cos(t * (1.3 + r.y) + r.x * 40)) * 3.5 / box;
        p = eye.xyz + (frac(p - (eye.xyz + fwd.xyz * box.x * .3) / box) - .5) * box + fwd.xyz * box.x * .3;
        z = dot(p - eye.xyz, fwd.xyz);
        if (z < 5 || (roof_over(p.xz, y) && y > p.y)) return o;
        l = (v - moves.xyz) * .0045; { float len = length(l); l = len > 1e-4 ? l / len : float3(0, 1, 0), w = max(s, z * pixel * .75), side = normalize(cross(l, p - eye.xyz) + 1e-5), y = w + len * .5; }
        o.uv = float2(o.uv.x, o.uv.y * 2 - 1), o.much = float2(min(1, s * s / (w * w)) * pow(w / y, .3) * saturate((z - 5) / 12) * saturate((box.x * .8 - z) / (box.x * .3)), 0), p += side * o.uv.x * w + l * o.uv.y * y;
    } else if (draw.a < 2) {
        v = float3(wind.x, 0, wind.y) * wind.z * (90 + 40 * r.y), v.y = -(72 + 26 * r.x);
        p = eye.xyz + (frac(r + v * fmod(t, 3600) / box - (eye.xyz + fwd.xyz * box.x * .3) / box) - .5) * box + fwd.xyz * box.x * .3;
        z = dot(p - eye.xyz, fwd.xyz);
        if (z < 5 || (roof_over(p.xz, y) && y > p.y)) return o;
        l = (v - moves.xyz) * (draw.a ? .026 : .013), side = normalize(cross(l, p - eye.xyz)), w = max(draw.a ? .035 : .016, z * pixel * .55);
        o.much = float2((draw.a ? .030 : .016) / w * (draw.a ? .55 : .8) * saturate((z - 5) / 15) * saturate((box.x * .8 - z) / (box.x * .3)), 0), p += side * o.uv.x * w - l * o.uv.y;
    } else {
        float life = .16 + .1 * r.z, k = t / life + r.z * 9, f = frac(k), s; uint n = mixed(h + (uint)floor(k)); float2 c = float2(n & 65535, n >> 16) / 65535.; float3 mid = eye.xyz + fwd.xyz * 170;
        p = mid, p.xz += (frac(c - mid.xz / box.xz) - .5) * box.xz;
        if (!roof_over(p.xz, y)) return o;
        p.y = y, z = dot(p - eye.xyz, fwd.xyz), s = .16 + .34 * f + .16 * r.x;
        if (z < 8) return o;
        o.much = float2((1 - f) * .42 * saturate((300 - z) / 200), f), p += normalize(float3(right.x, 0, right.z)) * o.uv.x * s + float3(0, o.uv.y * s, 0);
    }
    o.p = p, o.pos = mul(float4(p, 1), view_proj), o.lit = min(lamplit_air(float2(.5, -.5) * o.pos.xy / o.pos.w + .5, p, normalize(p - eye.xyz), .5), 4);
    return o;
}
float4 rain_ps(rout i) : SV_Target
{
    float a = i.much.x; float3 c = AIR * .85 + sky_light(float3(0, 1, 0)) * .5 + i.lit * 1.6;
    if (draw.a == 5) a *= (1 - i.uv.x * i.uv.x) * smoothstep(0, .25, i.uv.y) * smoothstep(1, .5, i.uv.y), c = SAND * 1.3 * (SUN * .5 + sky_light(float3(0, 1, 0)) + i.lit);
    else if (draw.a > 2) a *= saturate(1.25 * (1 - dot(i.uv, i.uv))), c = sky_light(float3(0, 1, 0)) * 1.25 + AIR * .35 + SUN * .3 + i.lit * 1.4;
    else if (draw.a < 2) a *= (1 - i.uv.x * i.uv.x) * smoothstep(0, .25, i.uv.y) * smoothstep(1, .5, i.uv.y);
    else { float r = length(float2(i.uv.x, i.uv.y * (1 + i.much.y))), w = .25 + .7 * i.much.y; a *= saturate(1 - abs(r - w) * 5) * (.4 + .6 * step(.45, frac(atan2(i.uv.y, i.uv.x) * 2.3 + i.much.y))); }
    return float4(c * a, a);
}

/* ---- drops on the glass before the eye. First their shape, added up so that neighbours flow together; final_ps looks through them */
struct dout { float4 pos : SV_Position; float2 uv : UV; float r : R; float white : WHITE; };
dout drops_vs(xin i) { dout o; o.pos = float4(i.p.xy, .5, 1), o.uv = i.uv * 2 - 1, o.r = i.p.z, o.white = i.col.a; return o; }
float4 drops_ps(dout i) : SV_Target
{
    if (i.white > 0) {                                   /* a flake: six blunt arms, soft at the edge, that shrinks as it melts */
        float l = length(i.uv), a = atan2(i.uv.y, i.uv.x) + i.r * 900, k = saturate((lerp(.35, .95, i.white) * (.88 + .12 * cos(a * 6)) - l) * 2.6);
        return float4(0, 0, k * (.45 + .4 * i.white), 0);
    }
    float f = saturate(1 - dot(i.uv, i.uv)); f *= f; return float4(f, f * i.r, 0, 0);
}
