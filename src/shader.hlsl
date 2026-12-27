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
/* smoke and dust (the original's ps_Woelkchen): 2 (WlkAmb + WlkSun a), a = how the sun meets a ball whose side at each corner points out and towards the eye */
float3 puff_light(xout i)
{
    float2 a = ddx(i.uv), b = ddy(i.uv); float3 px = ddx(i.p), py = ddy(i.p); float det = a.x * b.y - a.y * b.x, one = det < 0 ? -1 : 1;
    float3 along = normalize(px * b.y - py * a.y) * one, up_ = normalize(py * a.x - px * b.x) * one;      /* the picture's two sides in the world */
    float3 n = normalize(along * (2 * i.uv.x - 1) + up_ * (2 * i.uv.y - 1) - .75 * normalize(fwd.xyz));
    float sun = .9 * dot(sun_col.rgb, 1. / 3) * max(dot(n, sun_dir.xyz), 0) * (cast_info.w ? .33 : 1);
    float3 amb = float3(draw.pass >> 16 & 255, draw.pass >> 8 & 255, draw.pass & 255) / 255, lit = float3(draw.b >> 16 & 255, draw.b >> 8 & 255, draw.b & 255) / 255;
    return 2 * (amb + lit * sun);
}
/* a piece of the ideal line: arrowheads on the road, uv.x 4 .. 5 across, uv.y one for each */
float strip_part(float2 uv)
{
    float x = abs(uv.x * 2 - 9), y = frac(uv.y + x * .30), w = max(fwidth(uv.y) * 1.5, .02), k = smoothstep(0, w, y) * (1 - smoothstep(.62, .62 + w, y));
    return lerp(k, .85, saturate(fwidth(uv.y) * 2 - .3)) * (1 - smoothstep(.86, 1, x));
}
float4 fx_ps(xout i) : SV_Target
{
    if (draw.a == 7 && i.uv.x >= 3.5) { float k = strip_part(i.uv) * i.col.a * .85; return float4(haze(i.col.rgb, i.p) * k, k); }
    float4 x = i.col; float d = length(i.p - eye.xyz) * eye.w;
    if (draw.a != 1) x *= pictures[draw.material].Sample(smp, i.uv);
    if (draw.a == 3 && draw.pass) x.rgb *= puff_light(i);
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
/* World Racing 2's paint, glass and chrome (the original's formulas, docs/formats.md). Env_Cube: a standing cross, 3 x 4 squares of 64 */
float4 around(float3 r)
{
    float3 a = abs(r); float2 at, st;
    if (a.x >= a.y && a.x >= a.z) at = float2(r.x > 0 ? 2 : 0, 1), st = float2(r.x > 0 ? -r.z : r.z, -r.y) / a.x;
    else if (a.y >= a.z) at = float2(1, r.y > 0 ? 0 : 2), st = float2(r.x, r.y > 0 ? r.z : -r.z) / a.y;
    else at = float2(1, r.z > 0 ? 1 : 3), st = float2(r.x, r.z > 0 ? -r.y : r.y) / a.z;
    return pictures[cast_info.z].SampleLevel(smp, (at + clamp(st * .5 + .5, .5 / 64, 1 - .5 / 64)) / float2(3, 4), 0);
}
float4 coat(oout i)
{
    int kind = (int)M.u1.w - 1; float3 n = normalize(i.n), v = normalize(eye.xyz - i.p), r = reflect(-v, n); float g = 1 - (cast_info.w ? .4 : .7) * (draw.pass / 65535.);
    float3 D = .9 * sun_col.rgb * saturate(dot(n, sun_dir.xyz)), G = .9 * sun_col.rgb * pow(saturate(dot(r, sun_dir.xyz)), 3); if (cast_info.w) D *= .33, G *= .1089;
    float3 L = D * g + ambient.rgb, E = G * g + ambient.rgb, base = M.v2.rgb * L + M.u1.rgb + M.u2.rgb * E, c; float4 env = around(r), x = 1;
    float3 spec = env.a * M.v1.rgb * pow(g, 6); float f = M.v2.w < 0 ? .08 + .6 * pow(1 - saturate(dot(n, v)), 3) : M.v2.w, a = M.diffuse.a; uint skin = (uint)M.u3.x;
    if (kind && skin) x = pictures[skin].Sample(smp, i.uv);
    if (M.cut) { float cover = saturate((x.a - .5) / max(fwidth(x.a), .001) + .5); if (cover <= 0) discard; a *= cover; }
    float3 mirrored = f * env.rgb, own = x.rgb;
    if (kind >= 3 && M.v3.x >= 0) own = max(x.rgb - M.v3.xyz * (1 - x.a), 0);       /* the paint was mixed into the picture already: take it out again */
    else if (kind >= 3) own = x.rgb * x.a;
    uint special = (uint)M.u3.y; float3 lp = 0;      /* a special paint (Metallic_*_EL): the sun and shade times the table, in place of diffuse and the second specular */
    if (special) lp = L * pictures[special].SampleLevel(smp, clamp(float2(.5 + .5 * dot(r, sun_dir.xyz), 1 - max(dot(n, v), 0)), .5 / 64, 1 - .5 / 64), 0).rgb;
    float3 q = skin && M.t2 ? pictures[M.t2].Sample(smp, i.uv).rgb : 0; float scratch = M.t2 ? pictures[M.t2].Sample(smp, i.uv).a * saturate(i.col.r) : 0;
    if (special && kind == 4) c = lerp(lp + 2 * spec + mirrored, L * x.rgb, x.a);
    else if (special && kind == 5) { float3 b = lp + M.u1.rgb; c = (1 - x.a) * b + b * own + 2 * spec + mirrored; }
    else if (special && kind == 3) c = (1 - x.a) * (lp + M.u1.rgb) + L * own / 2 + 2 * spec + mirrored;
    else if (special) c = lp + 2 * spec + mirrored;
    else if (kind == 1) c = 2 * (base * x.rgb + spec) + mirrored;
    else if (kind == 2) { float3 b = base * x.rgb; c = lerp(b, 2 * (b + spec) + mirrored, x.a); }
    else if (kind == 3) c = 2 * ((1 - x.a) * base + L * own / 2 + spec) + mirrored;
    else if (kind == 4) c = (1 - x.a) * (2 * (base + spec) + mirrored) + L * own;
    else if (kind == 5) c = 2 * ((1 - x.a) * base + own * base + spec) + mirrored;
    else c = 2 * (base + spec) + mirrored;
    if (kind == 1 && !M.cut) a *= x.a;
    c = lerp(c, 2 * L * q, scratch);
    return float4(haze(c, i.p), a);
}
float4 object_ps(oout i, bool front : SV_IsFrontFace) : SV_Target
{
    if (M.u1.w > 0 && cast_info.z) return coat(i);
    float4 x = pictures[M.t1].Sample(smp, i.uv); float a = 1; float3 n = normalize(i.n);
    if (M.cut) { a = saturate((x.a - .5) / max(fwidth(x.a), .001) + .5); if (a <= 0) discard; }
    if (M.t2) { float4 q = pictures[M.t2].Sample(smp, i.uv); x.rgb = lerp(x.rgb, q.rgb, q.a * saturate(i.col.r)); }          /* a car's scratches */
    float d = dot(n, sun_dir.xyz); d = M.leaves ? .35 + .65 * saturate(d) : saturate(d);
    float3 l = sun_col.rgb * d * (1 - i.col.w) + ambient.rgb * (1 + .4 * n.y);
    return float4(haze(x.rgb * M.diffuse.rgb * 2 * M.gain * l, i.p), a);
}
float4 glass_ps(oout i, bool front : SV_IsFrontFace) : SV_Target { return float4(object_ps(i, front).rgb, M.diffuse.a); }     /* windows of cars */

/* a rotor (the original's rule): its picture turns about its middle, 10 rad/s, and is blended */
float2 spun(float2 uv) { float a = right.w * 10, s = sin(a), k = cos(a); float2 q = uv - .5; return clamp(float2(q.x * k - q.y * s, q.x * s + q.y * k) + .5, .5 / 128, 1 - .5 / 128); }
float4 rotor_ps(oout i) : SV_Target
{
    float4 x = pictures[M.t1].Sample(smp, spun(i.uv)); float3 n = normalize(i.n), l = sun_col.rgb * saturate(dot(n, sun_dir.xyz)) * (1 - i.col.w) + ambient.rgb * (1 + .4 * n.y);
    return float4(haze(x.rgb * M.diffuse.rgb * 2 * M.gain * l, i.p), x.a);
}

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
/* World Racing 2's sky: a flat roof at height 2048, the clouds fixed to the ground, the colour of its FogTab fixed to the eye, fog colour where there is neither;
 * the sun's picture, a square across the sight, added where the weather has a sun */
float3 roofed(float3 d)
{
    float t = (2048 - eye.y) / max(d.y, 1e-6); float2 off = d.xz * t, at = (eye.xz + off) * .0001; float3 c = fog_col.rgb;
    float4 cloud = pictures[M.t1].SampleGrad(smp, at, ddx(at), ddy(at)), tab = pictures[M.t2].SampleLevel(smp, clamp(off / 100000 + .5, .5 / 256, 1 - .5 / 256), 0);
    if (d.y > 0 && t < 200000) c = lerp(c, lerp(cloud.rgb, tab.rgb, tab.a), cloud.a);
    if (M.t3 && dot(fwd.xyz, sun_dir.xyz) > .1 && dot(fwd.xyz, d) > 0) {
        float3 s = sun_dir.xyz * 30000, p = d * (dot(s, fwd.xyz) / dot(d, fwd.xyz)) - s; float2 q = float2(dot(p, normalize(right.xyz)), -dot(p, normalize(up.xyz))) / 14000 + .5;
        float3 glow = pictures[M.t3].SampleLevel(smp, clamp(q, .5 / 128, 1 - .5 / 128), 0).rgb; if (all(q > 0) && all(q < 1)) c += glow;
    }
    return c;
}
float4 sky_ps(sout i) : SV_Target
{
    if (M.t2) return float4(roofed(normalize(i.d)), 1);
    float3 d = normalize(i.d); float h = saturate(d.y); float3 c = lerp(fog_col.rgb, float3(.30, .45, .68), saturate(h * 1.8));
    float2 at = d.xz / (h + .12) * .16;
    float4 cloud = pictures[M.t1].SampleGrad(smp, at + .5, ddx(at), ddy(at));
    c = lerp(c, cloud.rgb, cloud.a * smoothstep(.02, .22, d.y));
    c += sun_col.rgb * (pow(saturate(dot(d, sun_dir.xyz)), 900) * 1.5 + pow(saturate(dot(d, sun_dir.xyz)), 24) * .15);
    return float4(c, 1);
}
