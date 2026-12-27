/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - a car on its own in the menu: a dark room with lamps, the car turns. Results are multiplied with their alpha. */
struct turn { float4 view /* sine and cosine of its turn, height looked at, distance */, lens /* tan x, tan y, sine and cosine of the look down */, colour /* a = how solid */; uint picture, surface, cut, special; float3 premix /* the paint already in the picture where it is clear; -1 = none */; };
[[vk::push_constant]] turn Q;
[[vk::binding(0, 0)]] SamplerState smp;
[[vk::binding(1, 0)]] Texture2D<float4> pictures[];
struct vin { [[vk::location(0)]] float3 p : P; [[vk::location(1)]] float3 n : N; [[vk::location(2)]] float2 uv : UV; [[vk::location(4)]] float4 col : COL; };
struct vout { float4 pos : SV_Position; float3 p : P; float3 n : N; float2 uv : UV; float4 col : COL; };
float3 spin(float3 v) { return float3(v.x * Q.view.y + v.z * Q.view.x, v.y, v.z * Q.view.y - v.x * Q.view.x); }
vout stage_vs(vin i)
{
    vout o; float3 p = spin(i.p); float y = p.y - Q.view.z, up = y * Q.lens.w + p.z * Q.lens.z, away = p.z * Q.lens.w - y * Q.lens.z + Q.view.w;
    o.pos = float4(p.x / Q.lens.x, up / Q.lens.y, 2, away), o.p = p, o.n = spin(i.n), o.uv = i.uv, o.col = i.col;
    return o;
}
enum { DULL, GLOSS, PAINT, GLASS, LAMP, TYRE, SHADOW = 9 };
float lamp(float2 p, float2 half_, float soft) { float2 e = smoothstep(half_ + soft, half_ - soft, abs(p)); return e.x * e.y; }
float3 room(float3 d, float soft)                         /* what the car mirrors */
{
    float3 c = lerp(float3(.006, .008, .011), float3(.05, .075, .12), saturate(d.y * .6 + .4)); float2 q;
    if (d.y > .02) { q = d.xz / d.y; c += 1.5 * lamp(q - float2(0, -.3), float2(1.1, .28), .05 + soft) + 1.1 * lamp(q - float2(0, .8), float2(1.1, .2), .05 + soft); }
    q = float2(d.x, d.y) / max(abs(d.z), .05); if (d.z < 0) c += float3(.55, .65, .8) * lamp(q - float2(-1.6, .45), float2(.5, .3), .06 + soft) + float3(.6, .55, .5) * lamp(q - float2(1.8, .4), float2(.4, .25), .06 + soft);
    return c;
}
float4 stage_ps(vout i, bool front : SV_IsFrontFace) : SV_Target
{
    if (Q.surface == SHADOW) { float a = .75 * smoothstep(1, .35, length(i.uv * 2 - 1)); return float4(0, 0, 0, a); }
    float4 x = pictures[Q.picture].SampleGrad(smp, frac(i.uv), ddx(i.uv), ddy(i.uv));      /* repeated beyond the edge, as on the road (the sampler of the menu does not): the bus of N.I.C.E. 2 */
    if (Q.special) {      /* a special paint: its colour by the angle to the key lamp and to the eye */
        float3 e = normalize(float3(0, Q.view.z + Q.view.w * Q.lens.z, -Q.view.w * Q.lens.w) - i.p), s = normalize(i.n); if (dot(s, e) < 0) s = -s;
        float3 P = pictures[Q.special].SampleLevel(smp, clamp(float2(.5 + .5 * dot(reflect(-e, s), normalize(float3(-.45, .75, -.6))), 1 - max(dot(s, e), 0)), .5 / 64, 1 - .5 / 64), 0).rgb;
        x.rgb = Q.premix.x >= 0 ? saturate(x.rgb + (1 - x.a) * (P - Q.premix)) : P;
    }
    float a = 1, f, soft = 0; float3 eye = float3(0, Q.view.z + Q.view.w * Q.lens.z, -Q.view.w * Q.lens.w), v = normalize(i.p - eye), n = normalize(i.n), c = pow(saturate(x.rgb * Q.colour.rgb), 2.2), l, m;
    if (Q.cut) { a = saturate((x.a - .5) / max(fwidth(x.a), .001) + .5); if (a <= 0) discard; }
    { float back = dot(n, v); if (back > .25) n = -n; else if (back > 0) n = normalize(n - v * back * 1.02); }
    l = lerp(float3(.10, .11, .13), float3(.38, .43, .5), n.y * .5 + .5) + float3(1.5, 1.45, 1.35) * saturate(dot(n, normalize(float3(-.45, .75, -.6)))) + float3(.3, .4, .55) * saturate(dot(n, normalize(float3(.8, .3, -.4))));
    l *= saturate(i.p.y * .06 + .45);                     /* darker towards the floor */
    m = reflect(v, n), f = pow(1 - saturate(-dot(n, v)), 5);
    if (Q.surface == GLASS) c = float3(.004, .007, .008), a = saturate(Q.colour.a + f);
    if (Q.surface == TYRE) c *= .8;
    c *= l;
    if (Q.surface >= PAINT && Q.surface <= LAMP) f = .05 + .7 * f; else f = Q.surface == GLOSS ? .04 + .3 * f : .01 + .06 * f, soft = .5;
    if (Q.surface == LAMP) f += .15;
    c = c * (1 - f) + room(m, soft) * f * (Q.surface == PAINT ? 1.6 : 1);
    c = pow(saturate(1 - exp(-c * 1.35)), 1 / 2.2);
    return Q.surface == GLASS ? float4(saturate(c * a + room(m, 0) * .06), a) : float4(Q.cut ? c : c, a);
}
