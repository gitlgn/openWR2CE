/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - flat pictures and letters over the finished frame. */
struct quad { float4 at, uv, top, bottom; uint picture; };
[[vk::push_constant]] quad Q;
[[vk::binding(0, 0)]] SamplerState smp;
[[vk::binding(1, 0)]] Texture2D<float4> pictures[];
struct vout { float4 pos : SV_Position; float2 uv : UV; float4 colour : COLOUR; };
vout menu_vs(uint n : SV_VertexID)
{
    float2 c = float2(n == 1 || n == 2 || n == 4, n == 2 || n == 4 || n == 5); vout o;
    o.pos = float4(lerp(Q.at.xy, Q.at.zw, c), 0, 1), o.uv = lerp(Q.uv.xy, Q.uv.zw, c), o.colour = lerp(Q.top, Q.bottom, c.y);
    return o;
}
float4 menu_ps(vout i) : SV_Target { float4 c = saturate(pictures[Q.picture].Sample(smp, i.uv) * i.colour); return Q.picture == 1 ? c : float4(c.rgb * c.a, c.a); }      /* 1 = the car on its stage, multiplied already */
