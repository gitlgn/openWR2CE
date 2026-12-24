/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - makes the scenery's pictures 2 or 4 times as fine while they are loaded. Three steps for the largest size (grow, sharpen, keep the
 * mean of each old point), then the smaller ones; from the old size down they are the old ones, so from afar nothing changes. */
[[vk::binding(0)]] Texture2D<float4> old;
[[vk::binding(1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> raw;       /* grown */
[[vk::binding(2)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> about;     /* x: how clear an edge runs here, y: how rough it is */
[[vk::binding(3)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> crisp;     /* sharpened, with grain */
[[vk::binding(4)]] [[vk::image_format("rgba8")]] RWTexture2D<float4> made[14];
struct job { int w, h, times, level; };                  /* w, h: of the old picture */
[[vk::push_constant]] job j;

float luma(float3 c) { return dot(c, float3(.3, .59, .11)); }
int2 around(int2 p, int2 n) { return (p % n + n) % n; }                             /* pictures repeat */
float4 point_(int2 p) { return old.Load(int3(around(p, int2(j.w, j.h)), 0)); }
float cubic(float r) { return r < 1 ? (1.5 * r - 2.5) * r * r + 1 : r < 2 ? ((-.5 * r + 2.5) * r - 4) * r + 2 : 0; }

/* the old points are weighed in an oval that lies along the edge */
[numthreads(8, 8, 1)] void grow_cs(uint3 id : SV_DispatchThreadID)
{
    if (any(int2(id.xy) >= int2(j.w, j.h) * j.times)) return;
    float2 at = (id.xy + .5) / j.times - .5, f = frac(at); int2 i = int2(floor(at)); float4 c[6][6], sum = 0, lo = 9, hi = -9; float l[6][6], xx = 0, xy = 0, yy = 0, all_ = 0, m = 0, mm = 0, w; int x, y;
    for (y = 0; y < 6; y++) for (x = 0; x < 6; x++) c[y][x] = point_(i + int2(x, y) - 2), l[y][x] = luma(c[y][x].rgb) + c[y][x].a * .5;
    for (y = 1; y < 5; y++) for (x = 1; x < 5; x++) {
        float2 d = float2(x, y) - 2 - f, g = float2(l[y][x + 1] - l[y][x - 1], l[y + 1][x] - l[y - 1][x]) * .5;
        w = exp(-dot(d, d) * .7), xx += g.x * g.x * w, xy += g.x * g.y * w, yy += g.y * g.y * w, m += l[y][x] * w, mm += l[y][x] * l[y][x] * w, all_ += w;
    }
    xx /= all_, xy /= all_, yy /= all_, m /= all_, mm /= all_;
    float much = sqrt((xx - yy) * (xx - yy) + 4 * xy * xy), clear_ = much / (xx + yy + .0006), turn = .5 * atan2(2 * xy, xx - yy); float2 across = float2(cos(turn), sin(turn)); clear_ *= clear_, all_ = 0;
    for (y = 0; y < 6; y++) for (x = 0; x < 6; x++) {
        float2 d = float2(x, y) - 2 - f; float u = dot(d, across), v = dot(d, float2(-across.y, across.x)) * lerp(1, .5, clear_);
        w = cubic(sqrt(u * u + v * v)), sum += c[y][x] * w, all_ += w;
        if (x > 1 && x < 4 && y > 1 && y < 4) lo = min(lo, c[y][x]), hi = max(hi, c[y][x]);
    }
    float4 slack = (hi - lo) * .12;
    raw[id.xy] = saturate(clamp(sum / all_, lo - slack, hi + slack)), about[id.xy] = float4(clear_, sqrt(max(mm - m * m, 0)), 0, 0);
}
float hash(int2 p, int2 n) { p = around(p, n); uint h = (uint)p.x * 73856093u ^ (uint)p.y * 19349663u ^ (uint)n.x * 83492791u; h = (h ^ h >> 15) * 2246822519u, h = (h ^ h >> 13) * 3266489917u; return ((h ^ h >> 16) & 65535) / 65535.; }
float grain(float2 p, int2 n) { int2 i = int2(floor(p)); float2 f = frac(p); f = f * f * (3 - 2 * f); return lerp(lerp(hash(i, n), hash(i + int2(1, 0), n), f.x), lerp(hash(i + int2(0, 1), n), hash(i + int2(1, 1), n), f.x), f.y) - .5; }

/* edges get steep again; what is rough gets the finer grain that is missing in it */
[numthreads(8, 8, 1)] void sharpen_cs(uint3 id : SV_DispatchThreadID)
{
    const int2 n = int2(j.w, j.h) * j.times; if (any(int2(id.xy) >= n)) return;
    float4 c = raw[id.xy], lo = c, hi = c, t; float2 a = about[id.xy].xy, p = (id.xy + .5) / j.times; int x, y;
    for (y = -2; y <= 2; y++) for (x = -2; x <= 2; x++) { float4 q = raw[around(int2(id.xy) + int2(x, y) * (j.times / 2), n)]; if (x * x + y * y <= 5) lo = min(lo, q), hi = max(hi, q); }
    t = saturate((c - lo) / max(hi - lo, .002)), t = lerp(t, smoothstep(.12, .88, t), saturate(a.x * 1.3) * .85), c = lerp(lo, hi, t);
    float g = (grain(p * 2, int2(j.w, j.h) * 2) * 1.1 + (j.times > 2 ? grain(p * 4, int2(j.w, j.h) * 4) * .9 : 0)) * a.y * (1 - a.x), y_ = luma(c.rgb);
    c.rgb *= 1 + clamp(g * 1.5 / max(y_, .1), -.6, .6);
    crisp[id.xy] = saturate(c);
}
float4 off_by(int2 p) { p = around(p, int2(j.w, j.h)); float4 s = 0; int x, y; for (y = 0; y < j.times; y++) for (x = 0; x < j.times; x++) s += crisp[p * j.times + int2(x, y)]; return point_(p) - s / (j.times * j.times); }
[numthreads(8, 8, 1)] void keep_cs(uint3 id : SV_DispatchThreadID)
{
    int shift = j.times > 2 ? 2 : 1; int2 n = max(int2(j.w, j.h) * j.times >> j.level, 1), p = int2(id.xy); if (any(p >= n)) return;
    if (!j.level) {
        float2 at = (p + .5) / j.times - .5, f = frac(at); int2 i = int2(floor(at));
        made[0][p] = saturate(crisp[p] + lerp(lerp(off_by(i), off_by(i + int2(1, 0)), f.x), lerp(off_by(i + int2(0, 1)), off_by(i + int2(1, 1)), f.x), f.y));
    } else if (j.level < shift) made[j.level][p] = (made[j.level - 1][p * 2] + made[j.level - 1][p * 2 + int2(1, 0)] + made[j.level - 1][p * 2 + int2(0, 1)] + made[j.level - 1][p * 2 + 1]) / 4;
    else made[j.level][p] = old.Load(int3(p, j.level - shift));
}
