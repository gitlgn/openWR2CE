/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - pictures of the scenery. The mixing of the ground follows the original (docs/formats.md "Materials"). */
[[vk::binding(0)]] cbuffer frame {
    row_major float4x4 view_proj;
    float4 eye;              /* w: 1 / distance at which the haze has taken 63 % */
    float4 sun_dir, sun_col, ambient, fog_col;
    float4 right, up, fwd;   /* right, up: half picture size at distance 1; w of right: seconds */
};
struct material {
    float4 u1, v1, u2, v2, u3, v3;                       /* world or picture place -> place in layer 1, 2, 3 */
    int mode, leaves, cut; float gain;
    float4 diffuse;
    uint t1, t2, t3, pad;                                /* numbers of the pictures */
};
[[vk::binding(1)]] StructuredBuffer<material> materials;
[[vk::binding(2)]] SamplerState smp;
[[vk::binding(3)]] Texture2D pictures[];
struct draw_call { uint material; };
[[vk::push_constant]] draw_call draw;
#define M materials[draw.material]

float3 haze(float3 c, float3 p) { float d = length(p - eye.xyz) * eye.w; return lerp(fog_col.rgb, c, exp(-d * d)); }
float edge(float x) { return saturate((x - .4375) * 8); }                    /* borders between layers are sharp, whatever the vertices say */

struct gin { [[vk::location(0)]] float3 p : POSITION; [[vk::location(1)]] float4 n : NORMAL; [[vk::location(2)]] float2 uv : TEXCOORD; [[vk::location(3)]] float4 blend : BLEND; [[vk::location(4)]] float4 light : COLOR; };
struct gout { float4 pos : SV_Position; float3 p : P; float3 n : N; float2 uv : UV; float4 blend : BLEND; float3 light : L; };
gout ground_vs(gin i)
{
    gout o; o.p = i.p, o.pos = mul(float4(i.p, 1), view_proj), o.n = i.n.zyx * 2 - 1, o.uv = i.uv, o.blend = i.blend, o.light = i.light.zyx;
    return o;
}
float4 ground_ps(gout i) : SV_Target
{
    float4 w = float4(i.p, 1), q = float4(i.uv, 0, 1);
    float2 a = float2(dot(w, M.u1), dot(w, M.v1)), c = float2(dot(w, M.u3), dot(w, M.v3)), b, bw = float2(dot(w, M.u2), dot(w, M.v2)), bq = float2(dot(q, M.u2), dot(q, M.v2));
    float3 n = normalize(i.n), l; float shade = edge(i.blend.w), second = edge(i.blend.z), third = edge(i.blend.x), shine = 0; float4 x, y, z, r; float alpha = 1;
    float3 sight = normalize(i.p - eye.xyz);
    if (M.mode == 224) {                                   /* water: the picture is a normal map */
        float t = right.w; float3 m = pictures[M.t1].Sample(smp, a + t * .02).xyz + pictures[M.t1].Sample(smp, a * 1.7 - t * .015).xyz - 1;
        n = normalize(float3(m.x * .35, 1, m.y * .35));
        float3 e = reflect(sight, n); float f = .05 + .95 * pow(1 - saturate(-dot(sight, n)), 5);
        float3 sky = lerp(fog_col.rgb, float3(.32, .47, .66), saturate(e.y * 1.6));
        float3 deep = float3(.05, .13, .15) * (sun_col.rgb * (1 - shade) + i.light * 2 + .3);
        l = lerp(deep, sky, f) + sun_col.rgb * pow(saturate(dot(e, sun_dir.xyz)), 200) * (1 - shade);
        return float4(haze(l, i.p), saturate(.6 + f) * second);
    }
    x = pictures[M.t1].Sample(smp, M.mode == 0 ? a : i.uv);
    if (M.mode == 0) {
        y = pictures[M.t2].Sample(smp, bw), z = pictures[M.t3].Sample(smp, c);
        r.rgb = lerp(x.rgb, y.rgb, second * x.a * y.a), r.rgb = lerp(r.rgb, z.rgb, third * z.a);
    } else if (M.mode == 16) {
        y = pictures[M.t2].Sample(smp, bq), z = pictures[M.t3].Sample(smp, c);
        r.rgb = lerp(x.rgb, y.rgb, second * y.a), r.rgb = lerp(r.rgb, z.rgb, third * x.a * z.a);
    } else if (M.mode == 48 || M.mode == 64 || M.mode == 144) { y = pictures[M.t2].Sample(smp, bq), r.rgb = lerp(x.rgb, y.rgb, second); shine = M.mode == 144 ? x.a * .5 : 0; }
    else if (M.mode == 96 || M.mode == 176) { y = pictures[M.t2].Sample(smp, bq), r.rgb = lerp(x.rgb, y.rgb, second * y.a); }
    else if (M.mode == 80 || M.mode == 160) { y = pictures[M.t2].Sample(smp, bw), r.rgb = lerp(x.rgb, y.rgb, second * y.a); }
    else r.rgb = x.rgb;
    if (M.mode == 208) { alpha = saturate((x.a - .5) / max(fwidth(x.a), .001) + .5); if (alpha <= 0) discard; }
    if (M.mode == 240) alpha = x.a;
    l = sun_col.rgb * saturate(dot(n, sun_dir.xyz)) * (1 - shade) + i.light;
    r.rgb *= 2 * l;
    if (M.mode == 112) {                                   /* windows */
        float3 e = reflect(sight, n); float f = x.a * (.15 + .6 * pow(1 - saturate(abs(dot(sight, n))), 3));
        r.rgb = lerp(r.rgb, lerp(fog_col.rgb, float3(.35, .5, .7), saturate(e.y)) * (1 - .5 * shade), f);
    }
    if (M.mode == 128 || M.mode == 192 || M.mode == 144) r.rgb += (M.mode == 144 ? shine : x.a * .5) * sun_col.rgb * (1 - shade) * pow(saturate(dot(n, normalize(sun_dir.xyz - sight))), 32);
    return float4(haze(r.rgb, i.p), alpha);
}

struct oin { [[vk::location(0)]] float3 p : POSITION; [[vk::location(1)]] float3 n : NORMAL; [[vk::location(2)]] float2 uv : TEXCOORD; [[vk::location(3)]] float3 centre : CENTRE; [[vk::location(4)]] float4 col : COLOR;
             [[vk::location(5)]] float4 m0 : M0; [[vk::location(6)]] float4 m1 : M1; [[vk::location(7)]] float4 m2 : M2; [[vk::location(8)]] float shade : SHADE; };         /* columns of local -> world; m0.. .w = place */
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
    float d = dot(n, sun_dir.xyz); d = M.leaves ? .35 + .65 * saturate(d) : saturate(d);
    float3 l = sun_col.rgb * d * (1 - i.col.w) + ambient.rgb * (1 + .4 * n.y);
    return float4(haze(x.rgb * M.diffuse.rgb * 2 * M.gain * l, i.p), a);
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
