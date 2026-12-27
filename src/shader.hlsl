/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the original look. The mixing of the ground follows the original (docs/formats.md "Materials"). */
#include "scene.hlsli"

float3 haze(float3 c, float3 p) { float d = length(p - eye.xyz) * eye.w; return lerp(fog_col.rgb, c, exp(-d * d)); }

struct gout { float4 pos : SV_Position; float3 p : P; float3 n : N; float2 uv : UV; float4 blend : BLEND; float3 light : L; };
gout ground_vs(gin i)
{
    gout o; o.p = i.p, o.pos = mul(float4(i.p, 1), view_proj), o.n = i.n.zyx * 2 - 1, o.uv = i.uv, o.blend = i.blend, o.light = i.light.zyx;
    return o;
}
float4 ground_ps(gout i) : SV_Target
{
    float3 n = normalize(i.n), l; float shade = edge(i.blend.w), second = edge(i.blend.z), alpha = 1; float4 x, r;
    float3 sight = normalize(i.p - eye.xyz);
    if (M.mode == 224) {                                   /* water: the picture is a normal map */
        float2 a = float2(dot(float4(i.p, 1), M.u1), dot(float4(i.p, 1), M.v1)); float t = right.w; float3 m = pictures[M.t1].Sample(smp, a + t * .02).xyz + pictures[M.t1].Sample(smp, a * 1.7 - t * .015).xyz - 1;
        n = normalize(float3(m.x * .35, 1, m.y * .35));
        float3 e = reflect(sight, n); float f = .05 + .95 * pow(1 - saturate(-dot(sight, n)), 5);
        float3 sky = lerp(fog_col.rgb, float3(.32, .47, .66), saturate(e.y * 1.6));
        float3 deep = float3(.05, .13, .15) * (sun_col.rgb * (1 - shade) + i.light * 2 + .3);
        l = lerp(deep, sky, f) + sun_col.rgb * pow(saturate(dot(e, sun_dir.xyz)), 200) * (1 - shade);
        return float4(haze(l, i.p), saturate(.6 + f) * second);
    }
    r = ground_mix(i.p, i.uv, i.blend), x.a = r.a;
    if (M.mode == 208) { alpha = saturate((x.a - .5) / max(fwidth(x.a), .001) + .5); if (alpha <= 0) discard; }
    if (M.mode == 240) alpha = x.a;
    l = sun_col.rgb * saturate(dot(n, sun_dir.xyz)) * (1 - shade) + i.light;
    r.rgb *= 2 * l;
    if (M.mode == 112) {                                   /* windows */
        float3 e = reflect(sight, n); float f = x.a * (.15 + .6 * pow(1 - saturate(abs(dot(sight, n))), 3));
        r.rgb = lerp(r.rgb, lerp(fog_col.rgb, float3(.35, .5, .7), saturate(e.y)) * (1 - .5 * shade), f);
    }
    if (M.mode == 128 || M.mode == 192 || M.mode == 144) r.rgb += x.a * .5 * sun_col.rgb * (1 - shade) * pow(saturate(dot(n, normalize(sun_dir.xyz - sight))), 32);
    return float4(haze(r.rgb, i.p), alpha);
}

/* smoke, dust, sparks, tyre marks: draw.material = the picture, draw.a = what it is (EFFECT_). Colours come out multiplied with their alpha */
struct xin { [[vk::location(0)]] float3 p : POSITION; [[vk::location(1)]] float2 uv : TEXCOORD; [[vk::location(2)]] float4 col : COLOR; };
struct xout { float4 pos : SV_Position; float3 p : P; float2 uv : UV; float4 col : COLOR; };
xout fx_vs(xin i) { xout o; o.p = i.p, o.pos = mul(float4(i.p, 1), view_proj), o.uv = i.uv, o.col = i.col; return o; }
float4 fx_ps(xout i) : SV_Target
{
    float4 x = i.col; float d = length(i.p - eye.xyz) * eye.w;
    if (draw.a != 1) x *= pictures[draw.material].Sample(smp, i.uv);
    if (draw.a >= 4) return float4(x.rgb * x.a * exp(-d * d), 0);                        /* gives light */
    return float4(haze(x.rgb, i.p) * x.a, x.a);
}

struct oout { float4 pos : SV_Position; float3 p : P; float3 n : N; float2 uv : UV; float4 col : COLOR; };
oout object_vs(oin i)
{
    oout o; float3 at = float3(i.m0.w, i.m1.w, i.m2.w), p, n;
    if (M.leaves) {                                        /* a leaf bundle stands across the sight, around its centre */
        float3 c = float3(dot(i.centre, i.m0.xyz), dot(i.centre, i.m1.xyz), dot(i.centre, i.m2.xyz)) + at, f = normalize(c - eye.xyz), r = normalize(cross(float3(0, 1, 0), f)), u = cross(f, r);
        float s = length(float3(i.m0.x, i.m1.x, i.m2.x)), wind = sin(right.w * 1.7 + i.centre.x * .2 + at.x) * .03;
        p = c + ((r + u * wind) * i.p.x + (u - r * wind) * i.p.y + f * i.p.z) * s;
        n = r * i.n.x + u * i.n.y + f * i.n.z;
    } else {
        p = float3(dot(i.p, i.m0.xyz), dot(i.p, i.m1.xyz), dot(i.p, i.m2.xyz)) + at;
        n = float3(dot(i.n, i.m0.xyz), dot(i.n, i.m1.xyz), dot(i.n, i.m2.xyz));
    }
    o.p = p, o.pos = mul(float4(p, 1), view_proj), o.n = n, o.uv = i.uv, o.col = float4(i.col.rgb, i.shade);
    return o;
}
float4 object_ps(oout i, bool front : SV_IsFrontFace) : SV_Target
{
    float4 x = pictures[M.t1].Sample(smp, i.uv); float a = 1; float3 n = normalize(i.n);
    if (M.cut) { a = saturate((x.a - .5) / max(fwidth(x.a), .001) + .5); if (a <= 0) discard; }
    if (M.t2) { float4 q = pictures[M.t2].Sample(smp, i.uv); x.rgb = lerp(x.rgb, q.rgb, q.a * saturate(i.col.r)); }          /* a car's scratches */
    float d = dot(n, sun_dir.xyz); d = M.leaves ? .35 + .65 * saturate(d) : saturate(d);
    float3 l = sun_col.rgb * d * (1 - i.col.w) + ambient.rgb * (1 + .4 * n.y);
    return float4(haze(x.rgb * M.diffuse.rgb * 2 * M.gain * l, i.p), a);
}
float4 glass_ps(oout i, bool front : SV_IsFrontFace) : SV_Target { return float4(object_ps(i, front).rgb, M.diffuse.a); }     /* windows of cars */

/* the shadow a car throws (the original's rule): first its shape as the sun sees it, how near to the sun it is; then the ground once more */
float4 cast_vs(oin i) : SV_Position
{
    float4 p = float4(dot(i.p, i.m0.xyz) + i.m0.w, dot(i.p, i.m1.xyz) + i.m1.w, dot(i.p, i.m2.xyz) + i.m2.w, 1); uint k = draw.material * 3;
    return float4(dot(p, cast[k]) * 2 - 1, dot(p, cast[k + 1]) * 2 - 1, dot(p, cast[k + 2]), 1);
}
struct dout { float4 pos : SV_Position; float3 p : P; };
dout dark_vs(gin i) { dout o; o.p = i.p, o.pos = mul(float4(i.p, 1), view_proj); return o; }
float4 dark_ps(dout i) : SV_Target
{
    float4 p = float4(i.p, 1); float most = 0; uint k; int c;
    for (k = 0; k < cast_info.x; k++) {
        float2 at = float2(dot(p, cast[3 * k]), dot(p, cast[3 * k + 1])); float z = dot(p, cast[3 * k + 2]), v[4];
        if (any(abs(i.p.xz - cast_at[k].xz) > 100) || any(at <= .004) || any(at >= .996)) continue;
        at = at * 256 - .5; int2 q = int2(floor(at)), tile = int2(k & 3, k >> 2) * 256; float2 f = frac(at);
        for (c = 0; c < 4; c++) { float d = pictures[cast_info.y].Load(int3(tile + q + int2(c & 1, c >> 1), 0)).r; v[c] = d > z ? d : 0; }      /* smoother edges: ours */
        most = max(most, lerp(lerp(v[0], v[1], f.x), lerp(v[2], v[3], f.x), f.y) * cast_at[k].w);
    }
    most *= cast_colour.a;
    if (most <= 0) discard;
    return float4(haze(cast_colour.rgb, i.p) * most, most);
}

/* small plants (the original's rule): an upright picture each that turns to the eye, no light on it; draw.a, draw.b: from where they shrink, where they are gone */
struct pin { [[vk::location(0)]] float3 p : POSITION; [[vk::location(1)]] uint look : TEXCOORD; };
struct pout { float4 pos : SV_Position; float3 p : P; float2 uv : UV; float3 col : COLOR; };
pout plant_vs(pin i, uint vid : SV_VertexID)
{
    static const float2 corner[6] = {float2(0, 0), float2(1, 0), float2(0, 1), float2(0, 1), float2(1, 0), float2(1, 1)};
    uint k = i.look & 3; float2 q = corner[vid], size = plant_size[k].xy; pout o;
    float h = (.75 + .05 * (i.look >> 2 & 15)) * saturate((draw.b - distance(i.p, eye.xyz)) / (float)(draw.b - draw.a));
    float2 side = float2(i.p.z - eye.z, eye.x - i.p.x); side /= max(length(side), 1e-4);
    o.p = i.p; o.p.xz += side * (q.x - .5) * size.x * h; o.p.y += q.y * size.y * h;
    if (q.y > 0) { float a = right.w + .3926991 * floor(16 * frac((i.p.x + i.p.z) / 628.32)); o.p.xz += float2(cos(a), sin(a)) * .05 * size.y * h; }      /* sway */
    o.pos = mul(float4(o.p, 1), view_proj), o.uv = float2(lerp(plant_uv[k].x, plant_uv[k].z, q.x), lerp(plant_uv[k].w, plant_uv[k].y, q.y));
    o.col = float3(i.look >> 14 & 15, i.look >> 10 & 15, i.look >> 6 & 15) / 15.;
    return o;
}
float4 plant_ps(pout i) : SV_Target
{
    float4 x = pictures[draw.material].Sample(smp, i.uv);
    if (x.a < .5) discard;
    return float4(haze(x.rgb * i.col, i.p), 1);
}

struct sout { float4 pos : SV_Position; float3 d : D; };
sout sky_vs(uint id : SV_VertexID)
{
    sout o; float2 c = float2(id == 1 ? 3 : -1, id == 2 ? 3 : -1);
    o.pos = float4(c, 0, 1), o.d = fwd.xyz + right.xyz * c.x + up.xyz * c.y;      /* depth 0 = far away */
    return o;
}
float4 sky_ps(sout i) : SV_Target
{
    float3 d = normalize(i.d); float h = saturate(d.y); float3 c = lerp(fog_col.rgb, float3(.30, .45, .68), saturate(h * 1.8));
    float2 at = d.xz / (h + .12) * .16;
    float4 cloud = pictures[M.t1].SampleGrad(smp, at + .5, ddx(at), ddy(at));
    c = lerp(c, cloud.rgb, cloud.a * smoothstep(.02, .22, d.y));
    c += sun_col.rgb * (pow(saturate(dot(d, sun_dir.xyz)), 900) * 1.5 + pow(saturate(dot(d, sun_dir.xyz)), 24) * .15);
    return float4(c, 1);
}
