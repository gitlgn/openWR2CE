/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - what both looks share: the data, and how the ground is mixed from its layers. */
struct lamp { float4 at /* w: reach */, dir /* w: > 0 = a pair of headlights, so far to each side of at; < 0 = a cone, its cosine - 1.001 */, side /* its right; w: shadow map, -1 = none */, col /* w: radius of the lens */; };
[[vk::binding(0)]] cbuffer frame {
    row_major float4x4 view_proj;
    float4 eye;              /* w: 1 / distance at which the haze has taken 63 % */
    float4 sun_dir, sun_col, ambient, fog_col;
    float4 right, up, fwd;   /* right, up: half picture size at distance 1; w of right: seconds */
    /* from here on only for the modern look */
    row_major float4x4 cascade[4];                       /* place -> shadow map, nearest first */
    float4 cascade_end;                                  /* distance at which each ends */
    float4 cascade_texel;                                /* size of a texel in dm */
    float4 screen;           /* width, height, 1 / them */
    uint sky_picture, look, grass_picture, spare;
    float4 around_at;                                    /* where the surroundings are taken that a car mirrors */
    float4 wind;             /* x, y: where it blows to in x and z, z: force 0 .. 1, w: how far the air has moved, dm */
    float4 rain;             /* x falling, y how wet the ground is, z how overcast, w drops on the glass; all 0 .. 1 */
    float4 moves;            /* of the eye, dm/s */
    row_major float4x4 roof;                             /* place -> what lies open to the sky, seen from above */
    float4 roof_y;           /* x: height of the whole picture, y: its middle */
    float4 rings[24];        /* x, z, age, strength: a wheel has gone through a puddle there */
    lamp lamps[128];
    uint4 lamp_tiles[576];                               /* 32 x 18 parts of the picture: a bit for each lamp that may shine there */
    row_major float4x4 lamp_views[6];
    float4 was_at, was_right, was_up, was_fwd;           /* the frame before: from its eye to this one (w: 1 = there was one), its axes, right and up divided by half the picture's size */
    float4 jitter;           /* x, y: the picture is moved by this part of itself, z: share of a frame's motion that is blurred */
    float4 night;            /* x: 0 day, 1 night, y: 0, or the number of N.I.C.E. 1's picture of the sky by night, z: 0, or that of the land far away by day, w: DAY_TUNNELS and DAY_ROCK of draw.h */
    float4 stars[3];         /* the axes of the turning sky */
    float4 whole;            /* as screen, but of the finished picture: the frames may be smaller */
    float4 eyes;             /* x: a picture darker than this lets the eye open, log2, y: s since the last frame, < 0 = look anew, z: so many times brighter, w: 1 = the eye adapts */
    float4 lens;             /* x: sharp at this distance, y: radius of a far point's disc x that, pixels, z: the largest one */
    /* the original look's own, behind all that is the modern look's */
    float4 cast[24];         /* three a car's shadow: place -> across, down (0 .. 1 of its tile), and towards the sun (1 = the car's nearest, 0 = its farthest) */
    float4 cast_at[8];       /* its middle; w: how strong */
    float4 cast_colour;      /* CarShd of the sky */
    uint4 cast_info;         /* x: how many, y: the number of the picture the shapes are drawn into */
    float4 plant_uv[4];      /* the four kinds of small plants: u v from, u v to */
    float4 plant_size[4];    /* x, y: width, height, dm */
    float4 snow;             /* the modern look: x falling, y how much lies, z fog, w blowing sand, 0 .. 1 */
    float4 tint_low;         /* the colours of the finished picture, the modern look: added to what is dark, w: contrast, 0 = all stays as it is */
    float4 tint_high;        /* to what is bright, w: so much more colour */
};
struct material {
    float4 u1, v1, u2, v2, u3, v3;                       /* world or picture place -> place in layer 1, 2, 3 */
    int mode, leaves, cut; float gain;
    float4 diffuse;
    uint t1, t2, t3, damp;                               /* numbers of the pictures; damp: 1 = layer 1 is the dark sand of the shore, + 4 = layer 1 is painted water, + 8 = layer 2 is painted water or surf, (the ground's diffuse then: height of the sea, 1 = there is one with surf, number and scale of the picture of its sand); 3 = t3 is the place by night (N.I.C.E. 1), diffuse.w 1 = of the Sci-Fi city, 2 = its tunnels, by day but the lamps */
};
[[vk::binding(1)]] StructuredBuffer<material> materials;
[[vk::binding(2)]] SamplerState smp;
[[vk::binding(3)]] Texture2D pictures[];
struct draw_call { uint material, pass, a, b; };            /* the original look only uses the first */
[[vk::push_constant]] draw_call draw;
#define M materials[draw.material]

float edge(float x) { return saturate((x - .4375) * 8); }                    /* borders between layers are sharp, whatever the vertices say */
struct gin { [[vk::location(0)]] float3 p : POSITION; [[vk::location(1)]] float4 n : NORMAL; [[vk::location(2)]] float2 uv : TEXCOORD; [[vk::location(3)]] float4 blend : BLEND; [[vk::location(4)]] float4 light : COLOR; };
struct oin { [[vk::location(0)]] float3 p : POSITION; [[vk::location(1)]] float3 n : NORMAL; [[vk::location(2)]] float2 uv : TEXCOORD; [[vk::location(3)]] float3 centre : CENTRE; [[vk::location(4)]] float4 col : COLOR;
             [[vk::location(5)]] float4 m0 : M0; [[vk::location(6)]] float4 m1 : M1; [[vk::location(7)]] float4 m2 : M2; [[vk::location(8)]] float shade : SHADE; };         /* columns of local -> world; m0.. .w = place */

#ifndef PICTURE
#define PICTURE(n) pictures[n]
#endif
#ifndef PLACED
#define PLACED(n, at, u, v) PICTURE(n).Sample(smp, at)
#endif
/* rgb = mixed colour, a = alpha of the first layer */
float4 ground_mix(float3 p, float2 uv, float4 blend)
{
    float4 w = float4(p, 1), q = float4(uv, 0, 1), x, y, z; float3 r; int mode = M.mode;
    float2 a = float2(dot(w, M.u1), dot(w, M.v1)), c = float2(dot(w, M.u3), dot(w, M.v3)), bw = float2(dot(w, M.u2), dot(w, M.v2)), bq = float2(dot(q, M.u2), dot(q, M.v2));
    float second = edge(blend.z), third = edge(blend.x);
    if (mode == 0) x = PLACED(M.t1, a, M.u1, M.v1); else x = PICTURE(M.t1).Sample(smp, uv);
    r = x.rgb;
    if (mode == 0) {
        y = PLACED(M.t2, bw, M.u2, M.v2), z = PLACED(M.t3, c, M.u3, M.v3);
        r = lerp(x.rgb, y.rgb, second * x.a * y.a), r = lerp(r, z.rgb, third * z.a);
    } else if (mode == 16) {
        y = PICTURE(M.t2).Sample(smp, bq), z = PLACED(M.t3, c, M.u3, M.v3);
        r = lerp(x.rgb, y.rgb, second * y.a), r = lerp(r, z.rgb, third * x.a * z.a);
    } else if (mode == 48 || mode == 64 || mode == 144) r = lerp(x.rgb, PICTURE(M.t2).Sample(smp, bq).rgb, second);
    else if (mode == 96 || mode == 176) y = PICTURE(M.t2).Sample(smp, bq), r = lerp(x.rgb, y.rgb, second * y.a);
    else if (mode == 80 || mode == 160) y = PLACED(M.t2, bw, M.u2, M.v2), r = lerp(x.rgb, y.rgb, second * y.a);
    return float4(r, x.a);
}
