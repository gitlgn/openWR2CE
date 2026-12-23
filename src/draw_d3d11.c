/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the scenery with Direct3D 11. Depth runs backwards (1 near, 0 far away). */
#define _CRT_SECURE_NO_WARNINGS
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"
#include "ground_vs.h"
#include "ground_ps.h"
#include "object_vs.h"
#include "object_ps.h"
#include "sky_vs.h"
#include "sky_ps.h"
#define SAMPLES 4
#define DROP(p) ((p) ? (void)IUnknown_Release((IUnknown *)(p)) : (void)0, (p) = NULL)

typedef struct { float view_proj[16], eye[4], sun_dir[4], sun_col[4], ambient[4], fog_col[4], right[4], up[4], fwd[4]; } frame_cb;
typedef struct { float layer[6][4]; int mode, leaves, cut; float gain, diffuse[4]; } material_cb;
typedef struct { float m[3][4], shade; } instance;
typedef struct { ID3D11Buffer *vert, *index; int nparts; wr2_mesh_part *part; ID3D11ShaderResourceView **tex; float radius; } mesh;
typedef struct { int first, count, mat; } run;

static ID3D11Device *g_dev;
static ID3D11DeviceContext *g_c;
static IDXGISwapChain *g_swap;
static ID3D11Texture2D *g_color, *g_flat;
static ID3D11RenderTargetView *g_rtv;
static ID3D11DepthStencilView *g_dsv;
static ID3D11VertexShader *g_vs[3];
static ID3D11PixelShader *g_ps[3];
static ID3D11InputLayout *g_il[2];
static ID3D11Buffer *g_frame, *g_mat, *g_inst;
static ID3D11SamplerState *g_smp;
static ID3D11RasterizerState *g_solid;
static ID3D11DepthStencilState *g_ds[2];
static ID3D11BlendState *g_bs[2];                        /* leaves by coverage; see-through */
static ID3D11ShaderResourceView *g_white, *g_sky[32], **g_tex;
static int g_w, g_h, g_ntex;

static wr2_scenery g_s;                                  /* objects, materials, light; not the vertices */
static ID3D11Buffer *g_vert, *g_index;
static run *g_run; static int g_nrun;
static mesh *g_mesh;
static instance *g_list; static int *g_first;

static ID3D11Buffer *buffer(const void *p, UINT size, UINT bind)
{
    D3D11_BUFFER_DESC d = {0}; D3D11_SUBRESOURCE_DATA s = {0}; ID3D11Buffer *b = NULL;
    d.ByteWidth = size, d.BindFlags = bind, d.Usage = p ? D3D11_USAGE_IMMUTABLE : D3D11_USAGE_DYNAMIC, d.CPUAccessFlags = p ? 0 : D3D11_CPU_ACCESS_WRITE, s.pSysMem = p;
    ID3D11Device_CreateBuffer(g_dev, &d, p ? &s : NULL, &b);
    return b;
}
static void fill(ID3D11Buffer *b, const void *p, size_t n)
{
    D3D11_MAPPED_SUBRESOURCE m;
    if (SUCCEEDED(ID3D11DeviceContext_Map(g_c, (ID3D11Resource *)b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) memcpy(m.pData, p, n), ID3D11DeviceContext_Unmap(g_c, (ID3D11Resource *)b, 0);
}
static ID3D11ShaderResourceView *texture(const char *path)
{
    wr2_picture p; D3D11_TEXTURE2D_DESC d = {0}; D3D11_SUBRESOURCE_DATA s[14] = {0}; ID3D11Texture2D *t = NULL; ID3D11ShaderResourceView *v = NULL; int i;
    if (!wr2_load_picture(path, &p)) return NULL;
    d.Width = p.w, d.Height = p.h, d.MipLevels = p.levels, d.ArraySize = 1, d.SampleDesc.Count = 1, d.BindFlags = D3D11_BIND_SHADER_RESOURCE, d.Usage = D3D11_USAGE_IMMUTABLE;
    d.Format = p.kind == 1 ? DXGI_FORMAT_BC1_UNORM : p.kind == 3 ? DXGI_FORMAT_BC3_UNORM : DXGI_FORMAT_B8G8R8A8_UNORM;
    for (i = 0; i < p.levels; i++) { int w = max(p.w >> i, 1); s[i].pSysMem = p.data[i], s[i].SysMemPitch = p.kind == 4 ? w * 4 : (w + 3) / 4 * (p.kind == 1 ? 8 : 16); }
    if (SUCCEEDED(ID3D11Device_CreateTexture2D(g_dev, &d, s, &t))) ID3D11Device_CreateShaderResourceView(g_dev, (ID3D11Resource *)t, NULL, &v), DROP(t);
    wr2_free_picture(&p);
    return v;
}

static int targets(void)
{
    D3D11_TEXTURE2D_DESC d = {0}; ID3D11Texture2D *z = NULL;
    DROP(g_color); DROP(g_flat); DROP(g_rtv); DROP(g_dsv);
    d.Width = g_w, d.Height = g_h, d.MipLevels = d.ArraySize = 1, d.Format = DXGI_FORMAT_R8G8B8A8_UNORM, d.SampleDesc.Count = SAMPLES, d.BindFlags = D3D11_BIND_RENDER_TARGET;
    ID3D11Device_CreateTexture2D(g_dev, &d, NULL, &g_color);
    d.SampleDesc.Count = 1, ID3D11Device_CreateTexture2D(g_dev, &d, NULL, &g_flat);
    d.SampleDesc.Count = SAMPLES, d.Format = DXGI_FORMAT_D32_FLOAT, d.BindFlags = D3D11_BIND_DEPTH_STENCIL, ID3D11Device_CreateTexture2D(g_dev, &d, NULL, &z);
    if (!g_color || !g_flat || !z) { DROP(z); return 0; }
    ID3D11Device_CreateRenderTargetView(g_dev, (ID3D11Resource *)g_color, NULL, &g_rtv), ID3D11Device_CreateDepthStencilView(g_dev, (ID3D11Resource *)z, NULL, &g_dsv);
    DROP(z);
    return g_rtv && g_dsv;
}

int draw_init(void *hwnd, int w, int h, char *why, int nwhy)
{
    static const D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0;
    static const D3D11_INPUT_ELEMENT_DESC ground[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0}, {"NORMAL", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 12}, {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16},
        {"BLEND", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 24}, {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 28}};
    static const D3D11_INPUT_ELEMENT_DESC object[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0}, {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12}, {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24},
        {"CENTRE", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 32}, {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 44},
        {"M", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1}, {"M", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"M", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 32, D3D11_INPUT_PER_INSTANCE_DATA, 1}, {"SHADE", 0, DXGI_FORMAT_R32_FLOAT, 1, 48, D3D11_INPUT_PER_INSTANCE_DATA, 1}};
    D3D11_SAMPLER_DESC sd = {0}; D3D11_RASTERIZER_DESC rd = {0}; D3D11_DEPTH_STENCIL_DESC dd = {0}; D3D11_BLEND_DESC bd = {0}; HRESULT hr; int i;
    static const uint32_t white = ~0u; D3D11_TEXTURE2D_DESC td = {0}; D3D11_SUBRESOURCE_DATA s = {&white, 4}; ID3D11Texture2D *t = NULL;
    g_w = w, g_h = h;
    if (hwnd) {
        DXGI_SWAP_CHAIN_DESC c = {0};
        c.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM, c.SampleDesc.Count = 1, c.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT, c.BufferCount = 2, c.OutputWindow = hwnd, c.Windowed = TRUE, c.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        hr = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, &fl, 1, D3D11_SDK_VERSION, &c, &g_swap, &g_dev, NULL, &g_c);
    } else hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, &fl, 1, D3D11_SDK_VERSION, &g_dev, NULL, &g_c);
    if (FAILED(hr)) { snprintf(why, nwhy, "no graphics card with Direct3D 11 (%08lx)", hr); return 0; }
#define SHADERS(i, n) ID3D11Device_CreateVertexShader(g_dev, n##_vs, sizeof n##_vs, NULL, &g_vs[i]), ID3D11Device_CreatePixelShader(g_dev, n##_ps, sizeof n##_ps, NULL, &g_ps[i])
    SHADERS(0, ground), SHADERS(1, object), SHADERS(2, sky);
    ID3D11Device_CreateInputLayout(g_dev, ground, ARRAYSIZE(ground), ground_vs, sizeof ground_vs, &g_il[0]);
    ID3D11Device_CreateInputLayout(g_dev, object, ARRAYSIZE(object), object_vs, sizeof object_vs, &g_il[1]);
    g_frame = buffer(NULL, sizeof(frame_cb), D3D11_BIND_CONSTANT_BUFFER), g_mat = buffer(NULL, sizeof(material_cb), D3D11_BIND_CONSTANT_BUFFER);
    sd.Filter = D3D11_FILTER_ANISOTROPIC, sd.MaxAnisotropy = 16, sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP, sd.MaxLOD = D3D11_FLOAT32_MAX;
    ID3D11Device_CreateSamplerState(g_dev, &sd, &g_smp);
    rd.FillMode = D3D11_FILL_SOLID, rd.CullMode = D3D11_CULL_NONE, rd.DepthClipEnable = TRUE, rd.MultisampleEnable = TRUE;
    ID3D11Device_CreateRasterizerState(g_dev, &rd, &g_solid);
    dd.DepthEnable = TRUE, dd.DepthFunc = D3D11_COMPARISON_GREATER_EQUAL;
    for (i = 0; i < 2; i++) dd.DepthWriteMask = i ? D3D11_DEPTH_WRITE_MASK_ZERO : D3D11_DEPTH_WRITE_MASK_ALL, ID3D11Device_CreateDepthStencilState(g_dev, &dd, &g_ds[i]);
    bd.AlphaToCoverageEnable = TRUE, bd.RenderTarget[0].RenderTargetWriteMask = 15, ID3D11Device_CreateBlendState(g_dev, &bd, &g_bs[0]);
    bd.AlphaToCoverageEnable = FALSE, bd.RenderTarget[0].BlendEnable = TRUE, bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA, bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO, bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE, bd.RenderTarget[0].BlendOp = bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD, ID3D11Device_CreateBlendState(g_dev, &bd, &g_bs[1]);
    td.Width = td.Height = td.MipLevels = td.ArraySize = 1, td.Format = DXGI_FORMAT_R8G8B8A8_UNORM, td.SampleDesc.Count = 1, td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (SUCCEEDED(ID3D11Device_CreateTexture2D(g_dev, &td, &s, &t))) ID3D11Device_CreateShaderResourceView(g_dev, (ID3D11Resource *)t, NULL, &g_white), DROP(t);
    if (!g_ps[2] || !g_vs[2] || !g_il[0] || !g_il[1] || !g_bs[1] || !g_white || !targets()) { snprintf(why, nwhy, "the graphics card refuses a part of the drawing"); return 0; }
    return 1;
}
void draw_resize(int w, int h)
{
    if (!g_swap || w < 8 || h < 8 || (w == g_w && h == g_h)) return;
    g_w = w, g_h = h, ID3D11DeviceContext_ClearState(g_c), IDXGISwapChain_ResizeBuffers(g_swap, 0, 0, 0, DXGI_FORMAT_UNKNOWN, 0), targets();
}

static const wr2_part *g_parts; static const wr2_material *g_mats;
static int water(int mat) { int m = g_mats[mat].mode & 0xf0; return m == 224 || m == 240; }
static int by_material(const void *a, const void *b)
{
    const wr2_part *p = &g_parts[*(const int *)a], *q = &g_parts[*(const int *)b]; int w = water(p->mat) - water(q->mat);
    return w ? w : p->mat != q->mat ? p->mat - q->mat : p->poly - q->poly;
}

int draw_scenery(const char *game, const wr2_scenery *s, int *missing)
{
    char path[400]; int i, k, n = 0, *order = malloc((size_t)s->nparts * sizeof *order + 1); uint32_t *x = malloc((size_t)s->npolys * 12 + 1);
    *missing = 0;
    if (!order || !x) return 0;
    g_s = *s, g_ntex = s->ntex, g_tex = calloc(s->ntex + 1, sizeof *g_tex), g_run = calloc(s->nmats + 1, sizeof *g_run), g_mesh = calloc(s->nkinds + 1, sizeof *g_mesh);
    g_list = calloc((size_t)s->nobjs * 2 + 1, sizeof *g_list), g_first = calloc(s->nkinds * 4 + 4, sizeof *g_first), g_inst = buffer(NULL, (s->nobjs + 1) * sizeof(instance), D3D11_BIND_VERTEX_BUFFER);
    /* all triangles of a material together: a few hundred calls for the whole scenery */
    g_parts = s->part, g_mats = s->mat;
    for (i = 0; i < s->nparts; i++) order[i] = i;
    qsort(order, s->nparts, sizeof *order, by_material);
    for (i = 0; i < s->nparts; i++) {
        const wr2_part *p = &s->part[order[i]];
        if (n + 3 * p->npoly > 3 * s->npolys) break;
        if (!g_nrun || g_run[g_nrun - 1].mat != p->mat) g_run[g_nrun].first = n, g_run[g_nrun].mat = p->mat, g_run[g_nrun++].count = 0;
        memcpy(x + n, s->index + 3 * p->poly, (size_t)p->npoly * 12), n += 3 * p->npoly, g_run[g_nrun - 1].count += 3 * p->npoly;
    }
    g_vert = buffer(s->vert, s->nverts * sizeof(wr2_vertex), D3D11_BIND_VERTEX_BUFFER), g_index = buffer(x, n * 4, D3D11_BIND_INDEX_BUFFER);
    free(order), free(x);
    for (i = 0; i < s->ntex; i++) { snprintf(path, sizeof path, "%s/All/Textures/%s.ptx", s->folder, s->tex[i]); if (!(g_tex[i] = texture(path))) ++*missing, fprintf(stderr, "missing %s\n", path); }
    for (i = 0; i < s->nskies; i++) snprintf(path, sizeof path, "%s/Clouds/%s.ptx", game, s->sky[i].sky), g_sky[i] = texture(path);
    for (i = 0; i < s->nkinds; i++) {
        wr2_mesh m; mesh *d = &g_mesh[i]; int used = 0;
        for (k = 0; k < s->nobjs; k++) used |= s->obj[k].kind == i;
        if (!used) continue;
        if (!wr2_load_object(s, i, &m)) { ++*missing, fprintf(stderr, "missing object %s\n", s->kind[i]); continue; }
        if (m.nverts && m.nindex) d->vert = buffer(m.vert, m.nverts * sizeof *m.vert, D3D11_BIND_VERTEX_BUFFER), d->index = buffer(m.index, m.nindex * 4, D3D11_BIND_INDEX_BUFFER);
        d->part = m.part, d->nparts = d->vert && d->index ? m.nparts : 0, d->tex = calloc(m.nparts + 1, sizeof *d->tex);
        for (k = 0; k < m.nverts; k++) { float *p = m.vert[k].pos, *c = m.vert[k].centre, r = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]) + sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]); d->radius = max(d->radius, r); }
        for (k = 0; k < d->nparts; k++) if (m.part[k].tex[0]) {
            char *dot = strrchr(m.part[k].tex, '.'); int j;
            if (dot) *dot = 0;
            for (j = 0; j < k && _stricmp(m.part[j].tex, m.part[k].tex); j++) ;
            if (j < k) d->tex[k] = d->tex[j];
            else { snprintf(path, sizeof path, "%s/All/Objects/Textures/%s.ptx", s->folder, m.part[k].tex); if (!(d->tex[k] = texture(path))) ++*missing, fprintf(stderr, "missing %s\n", path); }
        }
        free(m.vert), free(m.index);
    }
    return g_vert && g_index && g_inst;
}

static void bind(const material_cb *m, ID3D11ShaderResourceView *a, ID3D11ShaderResourceView *b, ID3D11ShaderResourceView *c)
{
    ID3D11ShaderResourceView *t[3]; t[0] = a ? a : g_white, t[1] = b ? b : g_white, t[2] = c ? c : g_white;
    fill(g_mat, m, sizeof *m), ID3D11DeviceContext_PSSetShaderResources(g_c, 0, 3, t);
}
static void use(int k, ID3D11Buffer *vert, UINT stride)
{
    UINT st[2], of[2] = {0}; ID3D11Buffer *b[2]; st[0] = stride, st[1] = sizeof(instance), b[0] = vert, b[1] = g_inst;
    ID3D11DeviceContext_IASetInputLayout(g_c, k < 2 ? g_il[k] : NULL), ID3D11DeviceContext_VSSetShader(g_c, g_vs[k], NULL, 0), ID3D11DeviceContext_PSSetShader(g_c, g_ps[k], NULL, 0);
    ID3D11DeviceContext_IASetVertexBuffers(g_c, 0, 2, b, st, of);
}
static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* objects in sight, sorted by kind and step of detail; g_first[4 * kind + step] = where they begin */
static int gather(const draw_view *v, float tan_x)
{
    int i, k, r, c, n = 0, count = g_s.nkinds * 4 + 1; static instance *tmp; static int *slot; float sx = sqrtf(1 + tan_x * tan_x), sy = sqrtf(1 + v->tan_y * v->tan_y);
    if (!slot) slot = malloc((size_t)g_s.nobjs * sizeof *slot + 1);
    tmp = g_list + g_s.nobjs;
    memset(g_first, 0, count * sizeof *g_first);
    for (i = 0; i < g_s.nobjs; i++) {
        const wr2_object *o = &g_s.obj[i]; float d[3], z, rad, far_; int lod;
        slot[i] = -1;
        if (o->kind < 0 || o->kind >= g_s.nkinds || !g_mesh[o->kind].nparts) continue;
        for (k = 0; k < 3; k++) d[k] = o->pos[k] - v->eye[k];
        rad = g_mesh[o->kind].radius * o->size, z = dot(d, v->fwd), far_ = sqrtf(dot(d, d));
        if (z < -rad || fabsf(dot(d, v->right)) > tan_x * z + rad * sx || fabsf(dot(d, v->up)) > v->tan_y * z + rad * sy) continue;
        if (far_ > 400 * rad) continue;                  /* less than two pixels */
        lod = far_ < 25 * rad ? 0 : far_ < 80 * rad ? 1 : 2;
        slot[i] = 4 * o->kind + lod, g_first[slot[i]]++;
    }
    for (k = 0; k < count; k++) i = g_first[k], g_first[k] = n, n += i;
    for (i = 0; i < g_s.nobjs; i++) if (slot[i] >= 0) {
        const wr2_object *o = &g_s.obj[i]; instance *t = &g_list[g_first[slot[i]]++]; float turn[9];
        memcpy(turn, o->m, sizeof turn);
        if (g_s.prop[o->kind][0] == 3 || g_s.prop[o->kind][0] == 8) {                                          /* turns to the eye */
            float a = v->eye[0] - o->pos[0], b = v->eye[2] - o->pos[2], l = sqrtf(a * a + b * b) + 1e-6f;
            memset(turn, 0, sizeof turn), turn[4] = 1, turn[0] = -b / l, turn[2] = a / l, turn[6] = -a / l, turn[8] = -b / l;
        }
        for (c = 0; c < 3; c++) { for (r = 0; r < 3; r++) t->m[c][r] = turn[3 * r + c] * o->size; t->m[c][3] = o->pos[c]; }
        t->shade = (float)o->shade;
    }
    for (k = count - 1; k > 0; k--) g_first[k] = g_first[k - 1];
    g_first[0] = 0;
    (void)tmp;
    return n;
}

void draw_frame(const draw_view *v, int sky, draw_count *n)
{
    frame_cb f = {0}; material_cb m; const wr2_sky *k = &g_s.sky[sky]; float tan_x = v->tan_y * g_w / g_h, znear = 2, back[4]; int i, j, l, count; D3D11_VIEWPORT vp = {0};
    static const float none[4]; LARGE_INTEGER t0, t1, tf;
    QueryPerformanceCounter(&t0), QueryPerformanceFrequency(&tf), memset(n, 0, sizeof *n);
    vp.Width = (float)g_w, vp.Height = (float)g_h, vp.MaxDepth = 1;
    for (i = 0; i < 3; i++) {                            /* row vectors; z' = near, w' = distance */
        f.view_proj[4 * i] = v->right[i] / tan_x, f.view_proj[4 * i + 1] = v->up[i] / v->tan_y, f.view_proj[4 * i + 3] = v->fwd[i];
        f.eye[i] = v->eye[i], f.sun_dir[i] = g_s.sun[i], f.sun_col[i] = k->sun[i], f.ambient[i] = k->ambient[i], f.fog_col[i] = k->fog[i];
        f.right[i] = v->right[i] * tan_x, f.up[i] = v->up[i] * v->tan_y, f.fwd[i] = v->fwd[i];
    }
    f.view_proj[12] = -dot(v->eye, v->right) / tan_x, f.view_proj[13] = -dot(v->eye, v->up) / v->tan_y, f.view_proj[14] = znear, f.view_proj[15] = -dot(v->eye, v->fwd);
    f.eye[3] = 1 / v->reach, f.right[3] = v->time, fill(g_frame, &f, sizeof f);
    memcpy(back, f.fog_col, 12), back[3] = 1;
    ID3D11DeviceContext_ClearRenderTargetView(g_c, g_rtv, back), ID3D11DeviceContext_ClearDepthStencilView(g_c, g_dsv, D3D11_CLEAR_DEPTH, 0, 0);
    ID3D11DeviceContext_OMSetRenderTargets(g_c, 1, &g_rtv, g_dsv), ID3D11DeviceContext_RSSetViewports(g_c, 1, &vp), ID3D11DeviceContext_RSSetState(g_c, g_solid);
    ID3D11DeviceContext_VSSetConstantBuffers(g_c, 0, 1, &g_frame), ID3D11DeviceContext_PSSetConstantBuffers(g_c, 0, 1, &g_frame);
    ID3D11DeviceContext_VSSetConstantBuffers(g_c, 1, 1, &g_mat), ID3D11DeviceContext_PSSetConstantBuffers(g_c, 1, 1, &g_mat);
    ID3D11DeviceContext_PSSetSamplers(g_c, 0, 1, &g_smp), ID3D11DeviceContext_IASetPrimitiveTopology(g_c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_OMSetBlendState(g_c, g_bs[0], none, ~0u), ID3D11DeviceContext_OMSetDepthStencilState(g_c, g_ds[0], 0);
    /* objects */
    if ((count = gather(v, tan_x))) {
        fill(g_inst, g_list, count * sizeof(instance)), n->objects = count;
        for (i = 0; i < g_s.nkinds; i++) for (l = 0; l < 4; l++) {
            mesh *q = &g_mesh[i]; int a = g_first[4 * i + l], b = (4 * i + l + 1 < 4 * g_s.nkinds + 1 ? g_first[4 * i + l + 1] : count) - a;
            if (b <= 0) continue;
            use(1, q->vert, sizeof(wr2_mesh_vertex)), ID3D11DeviceContext_IASetIndexBuffer(g_c, q->index, DXGI_FORMAT_R32_UINT, 0);
            for (j = 0; j < q->nparts; j++) if (q->part[j].lod < 0 || q->part[j].lod == l) {
                memset(&m, 0, sizeof m), m.leaves = q->part[j].leaves, m.cut = q->part[j].cut, m.gain = 1, memcpy(m.diffuse, q->part[j].diffuse, 12), m.diffuse[3] = 1;
                if (q->part[j].lod >= 0) m.gain = 1.7f;                                      /* trees carry no colour of their own */
                bind(&m, q->tex[j], NULL, NULL), ID3D11DeviceContext_DrawIndexedInstanced(g_c, q->part[j].count, b, q->part[j].first, 0, a), n->calls++, n->triangles += q->part[j].count / 3 * b;
            }
        }
    }
    /* ground and buildings, then the sky, then water */
    for (j = 0; j < 2; j++) {
        use(0, g_vert, sizeof(wr2_vertex)), ID3D11DeviceContext_IASetIndexBuffer(g_c, g_index, DXGI_FORMAT_R32_UINT, 0);
        if (j) ID3D11DeviceContext_OMSetBlendState(g_c, g_bs[1], none, ~0u), ID3D11DeviceContext_OMSetDepthStencilState(g_c, g_ds[1], 0);
        for (i = 0; i < g_nrun; i++) {
            const wr2_material *q = &g_s.mat[g_run[i].mat];
            if (water(g_run[i].mat) != j) continue;
            memset(&m, 0, sizeof m), memcpy(m.layer, q->m, sizeof m.layer), m.mode = q->mode & 0xf0;
            bind(&m, q->tex[0] < g_ntex ? g_tex[q->tex[0]] : NULL, q->tex[1] < g_ntex ? g_tex[q->tex[1]] : NULL, q->tex[2] < g_ntex ? g_tex[q->tex[2]] : NULL);
            ID3D11DeviceContext_DrawIndexed(g_c, g_run[i].count, g_run[i].first, 0), n->calls++, n->triangles += g_run[i].count / 3;
        }
        if (!j) memset(&m, 0, sizeof m), bind(&m, g_sky[sky], NULL, NULL), ID3D11DeviceContext_OMSetDepthStencilState(g_c, g_ds[1], 0), use(2, NULL, 0), ID3D11DeviceContext_Draw(g_c, 3, 0);
    }
    ID3D11DeviceContext_ResolveSubresource(g_c, (ID3D11Resource *)g_flat, 0, (ID3D11Resource *)g_color, 0, DXGI_FORMAT_R8G8B8A8_UNORM);
    QueryPerformanceCounter(&t1), n->ms = (t1.QuadPart - t0.QuadPart) * 1000. / tf.QuadPart;
}

int draw_picture(const char *path)
{
    D3D11_TEXTURE2D_DESC d; ID3D11Texture2D *t = NULL; D3D11_MAPPED_SUBRESOURCE m; FILE *f; int x, y, ok = 0, row = (g_w * 3 + 3) & ~3; uint8_t *l = calloc(row, 1);
    BITMAPFILEHEADER h = {0x4d42}; BITMAPINFOHEADER b = {sizeof b};
    ID3D11Texture2D_GetDesc(g_flat, &d), d.BindFlags = 0, d.Usage = D3D11_USAGE_STAGING, d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (!l || FAILED(ID3D11Device_CreateTexture2D(g_dev, &d, NULL, &t))) { free(l); return 0; }
    ID3D11DeviceContext_CopyResource(g_c, (ID3D11Resource *)t, (ID3D11Resource *)g_flat);
    if (SUCCEEDED(ID3D11DeviceContext_Map(g_c, (ID3D11Resource *)t, 0, D3D11_MAP_READ, 0, &m)) && (f = fopen(path, "wb"))) {
        h.bfOffBits = sizeof h + sizeof b, h.bfSize = h.bfOffBits + row * g_h, b.biWidth = g_w, b.biHeight = g_h, b.biPlanes = 1, b.biBitCount = 24;
        fwrite(&h, sizeof h, 1, f), fwrite(&b, sizeof b, 1, f);
        for (y = g_h - 1; y >= 0; y--) { const uint8_t *p = (uint8_t *)m.pData + y * m.RowPitch; for (x = 0; x < g_w; x++) l[3 * x] = p[4 * x + 2], l[3 * x + 1] = p[4 * x + 1], l[3 * x + 2] = p[4 * x]; fwrite(l, row, 1, f); }
        ok = !ferror(f), fclose(f);
    }
    DROP(t), free(l);
    return ok;
}
void draw_show(int vsync)
{
    ID3D11Texture2D *b = NULL;
    if (SUCCEEDED(IDXGISwapChain_GetBuffer(g_swap, 0, &IID_ID3D11Texture2D, &b))) ID3D11DeviceContext_CopyResource(g_c, (ID3D11Resource *)b, (ID3D11Resource *)g_flat), DROP(b);
    IDXGISwapChain_Present(g_swap, vsync, 0);
}
