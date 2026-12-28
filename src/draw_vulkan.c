/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the scenery with Vulkan 1.3. Depth runs backwards (1 near, 0 far away). All pictures lie in one array,
 * all materials in one buffer; a draw call only names its material. The original look is drawn straight into the picture;
 * the modern look (modern.hlsl) takes several steps, see draw_modern(). */
#define _CRT_SECURE_NO_WARNINGS
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "draw.h"
#include "world.h"
#include "n2trees.h"
#include "n2folk.h"
#include "n2sea.h"
#include "n2river.h"
#include "n2valley.h"
#include "night.h"
#include "shader_spv.h"
#define SAMPLES VK_SAMPLE_COUNT_4_BIT
#define PICTURES 4096
#define FINE PICTURES               /* behind them once more: each made finer, or the same again */
#define FORMAT VK_FORMAT_R8G8B8A8_UNORM
#define STAGES (VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT)
#define COUNT(a) (int)(sizeof(a) / sizeof *(a))
#define NEW(type, name, ...) type name = {__VA_ARGS__}

#define INSTANCE_CALLS(X) X(vkDestroyInstance) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceProperties2) X(vkGetPhysicalDeviceFeatures2) X(vkGetPhysicalDeviceMemoryProperties) \
    X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkEnumerateDeviceExtensionProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr)
#define SURFACE_CALLS(X) X(vkGetPhysicalDeviceSurfaceSupportKHR) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) X(vkGetPhysicalDeviceSurfaceFormatsKHR)
#define DEVICE_CALLS(X) X(vkGetDeviceQueue) X(vkCmdUpdateBuffer) X(vkCreateBuffer) X(vkDestroyBuffer) X(vkCreateImage) X(vkDestroyImage) X(vkCreateImageView) X(vkDestroyImageView) X(vkGetBufferMemoryRequirements) \
    X(vkGetImageMemoryRequirements) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory) X(vkBindBufferMemory) X(vkBindImageMemory) X(vkCreateSampler) X(vkCreateDescriptorSetLayout) \
    X(vkCreateDescriptorPool) X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCreatePipelineLayout) X(vkCreateShaderModule) X(vkDestroyShaderModule) X(vkCreateGraphicsPipelines) \
    X(vkCreateCommandPool) X(vkCmdSetCullMode) X(vkResetCommandPool) X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCreateFence) X(vkWaitForFences) X(vkResetFences) X(vkCreateSemaphore) \
    X(vkDestroySemaphore) X(vkQueueSubmit2) X(vkDeviceWaitIdle) X(vkCreateQueryPool) X(vkGetQueryPoolResults) X(vkCmdResetQueryPool) X(vkCmdWriteTimestamp2) X(vkCmdPipelineBarrier2) \
    X(vkCmdCopyBuffer) X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer) X(vkCmdBlitImage) X(vkCmdCopyImage) X(vkCmdBeginRendering) X(vkCmdEndRendering) X(vkCmdSetViewport) X(vkCmdSetScissor) \
    X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) X(vkCmdBindVertexBuffers) X(vkCmdBindIndexBuffer) X(vkCmdPushConstants) X(vkCmdDraw) X(vkCmdDrawIndexed) \
    X(vkCreateComputePipelines) X(vkCmdDispatch) X(vkDestroyPipeline) X(vkDestroyDescriptorPool) X(vkDestroyPipelineLayout) X(vkDestroySampler) X(vkDestroyDescriptorSetLayout)
#define SHOW_CALLS(X) X(vkCreateSwapchainKHR) X(vkDestroySwapchainKHR) X(vkGetSwapchainImagesKHR) X(vkAcquireNextImageKHR) X(vkQueuePresentKHR)
#define RAY_CALLS(X) X(vkCreateAccelerationStructureKHR) X(vkGetAccelerationStructureBuildSizesKHR) X(vkCmdBuildAccelerationStructuresKHR) X(vkGetAccelerationStructureDeviceAddressKHR) X(vkGetBufferDeviceAddress)
#define DECLARE(f) static PFN_##f f;
DECLARE(vkGetInstanceProcAddr) DECLARE(vkCreateInstance) DECLARE(vkEnumerateInstanceVersion)
INSTANCE_CALLS(DECLARE) SURFACE_CALLS(DECLARE) DEVICE_CALLS(DECLARE) SHOW_CALLS(DECLARE) RAY_CALLS(DECLARE)

#define TILES_X 32
#define TILES_Y 18
typedef struct { float view_proj[16], eye[4], sun_dir[4], sun_col[4], ambient[4], fog_col[4], right[4], up[4], fwd[4];
    float cascade[4][16], cascade_end[4], cascade_texel[4], screen[4]; uint32_t sky_picture, look, grass_picture, spare; float around_at[4], wind[4], rain[4], moves[4], roof[16], roof_y[4], rings[WEATHER_RINGS][4], lamps[LAMPS][4][4]; uint32_t tiles[TILES_X * TILES_Y][4]; float lamp_views[LAMP_VIEWS][16], was_at[4], was_right[4], was_up[4], was_fwd[4], jitter[4], night[4], stars[3][4], whole[4], eyes[4], lens[4];
    float cast[DRAW_CASTS][3][4], cast_at[DRAW_CASTS][4], cast_colour[4]; uint32_t cast_info[4]; float plant_uv[4][4], plant_size[4][4], snow[4], tint_low[4], tint_high[4]; } frame_data;
typedef struct { float layer[6][4]; int mode, leaves, cut; float gain, diffuse[4]; uint32_t tex[3], damp; } material;
typedef struct { float m[3][4], shade; } instance;
typedef struct { VkBuffer b; char *map; } buffer;
typedef struct { VkImage i; VkImageView v; VkDeviceMemory m; } target;
typedef struct { VkDeviceMemory m; VkDeviceSize size, used; uint32_t type; int image; char *map; } block;
typedef struct { int nparts, base, first, mat; wr2_mesh_part *part; float radius, high; int bends, *leafy /* for rays: where a part's leaves lie, turned to all sides */; } mesh;    /* base: its first vertex, first: its first index */
typedef struct { int first, count, mat, when /* 0 always, 1 only without draw_view.scenic, 2 only with it */; } run;
typedef struct { float n[3], d; } plane;                  /* inside: n . p + d > 0 */
typedef struct { VkCommandPool pool; VkCommandBuffer c; VkFence done; VkSemaphore got; buffer data, inst, shape, fx, drops, rays, blobs; VkDescriptorSet set; int timed; } frame;

static VkInstance g_vk;
static VkPhysicalDevice g_gpu;
static VkPhysicalDeviceProperties g_prop;
static VkPhysicalDeviceMemoryProperties g_memory;
static VkDevice g_dev;
static VkQueue g_queue; static uint32_t g_family;
static VkSurfaceKHR g_surface;
static VkSwapchainKHR g_swap; static VkImage g_shown[8]; static VkSemaphore g_drawn[8]; static uint32_t g_nshown; static VkExtent2D g_extent;
static block g_block[64]; static int g_nblocks;
static target g_color, g_flat, g_depth;                   /* g_depth serves both looks */
static VkSamplerCreateInfo g_how; static VkSampler g_smp;
static VkDescriptorSetLayout g_set; static VkPipelineLayout g_layout; static VkPipeline g_pipe[5];  /* ground, objects, sky, water, glass */
static frame g_frames[2], *g_f; static unsigned g_nframe;
static VkQueryPool g_query;
static int g_w, g_h, g_lost; static int g_rw, g_rh; static float g_inner = 1, g_bias;      /* the picture, and the size the modern look is reckoned in: g_inner of it */

static VkCommandPool g_up_pool; static VkCommandBuffer g_up; static VkFence g_up_done; static buffer g_stage; static VkDeviceSize g_staged; static int g_up_open;  /* uploads while loading */
#define STAGE (64u << 20)
static VkDescriptorPool g_pool;
static VkDescriptorImageInfo *g_pic; static int g_npic;

static wr2_scenery g_s;                                  /* objects, materials, light; not the vertices */
static buffer g_vert, g_index, g_mvert, g_mindex, g_mats;
static run *g_run; static int g_nrun; static run g_beyond[8]; static int g_nbeyond;      /* the sea outside of the map */
static mesh *g_mesh;                                     /* of each kind of object; behind them the fuller trees that stand in for flat ones, nparts 0 = none */
static int g_full;                                        /* those are drawn: LOOK_TREES */
static int g_scenic; static uint8_t *g_folk;                /* draw_view.scenic; for each kind of object: FOLK_, what the second shape is, if no tree */
static int full(int kind) { return (g_folk && g_folk[kind] ? g_scenic : g_full) && g_mesh[g_s.nkinds + kind].nparts > 0; }
static int boards(int kind) { return g_s.prop[kind][0] == 3 && (!full(kind) || g_folk[kind] == FOLK_PEOPLE); }          /* flat, and turned to the eye */
static const mesh *shape(int kind) { return &g_mesh[full(kind) ? g_s.nkinds + kind : kind]; }
static int turns(int kind) { return boards(kind) || (g_s.prop[kind][0] == 8 && !full(kind)); }
static int *g_first, *g_slot, g_skymat;                    /* g_first: one table for each of the five views */
static int is_there(int when) { return !when || when == 1 + g_scenic; }
static int shown(int i) { return is_there(g_run[i].when); }
static int g_nopaque, g_nholes /* corners of triangles that hide all; those with holes */, g_npainted, g_nrock /* behind the opaque ones: only without g_scenic, only with it */; static uint32_t g_skypic[32]; static struct { uint32_t picture; float haze[3]; } g_heaven[2]; static int g_nice1, g_filter /* place of FILTER + 1 */, g_horizon, g_mood /* 1 clouds, 2 haze, 3 warm, 4 cold */; static float g_low;
static wr2_cell *g_cell; static int g_ncells; static buffer g_tufts;
static int g_envpic, g_nosunpic; static VkPipeline g_spinpipe; static VkPipeline g_plantpipe; static int g_plantpic; static float g_plant_uv[4][4], g_plant_size[4][2]; static float g_plant_eye[3]; static plane g_plant_see[5]; static int g_plant_far;      /* small plants of the original look */

/* the modern look */
#define HDR VK_FORMAT_R16G16B16A16_SFLOAT
#define SHADOW 2048
#define STEPS 6                                          /* of the bloom */
enum { P_SHADOW_GROUND, P_SHADOW_HOLES, P_SHADOW_OBJECTS, P_DEPTH_GROUND, P_DEPTH_HOLES, P_DEPTH_OBJECTS, P_DEPTH_GRASS, P_GROUND, P_OBJECTS, P_GRASS, P_SKY, P_WATER, P_FINAL, P_CAR, P_GLASS, P_FX, P_AROUND_GROUND, P_AROUND_OBJECTS, P_AROUND_SKY, P_WET, P_FX_BEHIND, P_RAIN, P_DROPS, P_BEAMS, P_MOVES, P_MOVED, P_ROTOR, P_EFFECTS, P_SMOOTH, P_DOWN, P_UP, P_MERGE, P_STEADY, P_TILES, P_BLUR, P_LENS, P_EYES,
    P_RAY_GROUND, P_RAY_CAR, P_RAY_GLASS, P_RAY_WATER, P_RAY_WET, P_SUN_TRACE, P_SUN_CALM, P_SUN_SMOOTH, P_LIGHT_TRACE, P_LIGHT_CALM, P_LIGHT_SMOOTH /* from P_RAY_GROUND on only with g_rays */, P_COUNT };
static VkPipeline g_mod[P_COUNT]; static VkPipelineLayout g_mlayout; static VkDescriptorSetLayout g_mset; static VkDescriptorSet g_big; static VkSampler g_cmp, g_clamp;
#define VIEWS (8 + LAMP_VIEWS)                                          /* the eye, four shadow maps, the surroundings of the car, from above for the rain, from headlights, the driving mirror */
#define AROUND 512
#define THINGS 768
#define MIPS 9
typedef struct { int first, count, mat, nparts; car_part *part; const wr2_mesh_vertex *next /* its corners from now on */; float lo[3], hi[3]; } model;      /* first: its first corner in g_cvert */
static model g_model[192]; static int g_nmodels, g_nthings, g_ncorners; static wr2_mesh_vertex *g_corner; static draw_thing g_thing[THINGS]; static buffer g_cvert;
static target g_around, g_around_z; static VkImageView g_cube, g_sides;
/* shadows under cars, the original look: blobs, and the shapes as the sun sees them, one tile each */
#define TILE 256
#define BLOBS 32
static target g_casts; static int g_castpic, g_plain /* this frame is of the original look */, g_nblobs, g_ncasts, g_blobpic; static draw_blob g_blob[BLOBS]; static draw_cast g_cast[DRAW_CASTS]; static VkPipeline g_castpipe, g_darkpipe, g_blobpipe;
/* the menu */
#define FLAT 256
typedef struct { float at[4], uv[4], top[4], bottom[4], spin[4]; uint32_t picture; float wide; } flat;
static VkPipelineLayout g_flayout; static VkDescriptorSet g_fset[2]; static VkPipeline g_fpipe; static VkDescriptorImageInfo g_fpic[FLAT]; static int g_nfpic, g_fold[2] /* pictures each set knows */; static const draw_quad *g_quad; static int g_nquads;
/* a car alone in the menu. In g_fpic: 0 white, 1 the finished view, 2 .. its own pictures */
#define KEPT 35                                          /* the last: the driving mirror */
static target g_mview, g_mcolor, g_mdepth; static draw_view g_back; static int g_backs /* it is wanted */, g_mw, g_mh;
typedef struct { float view[4], lens[4], colour[4]; uint32_t picture, surface, cut, special; float premix[3]; } turned;
static target g_sview, g_scolor, g_sdepth, g_spic[KEPT]; static int g_sw, g_sh, g_nspart, g_scorners; static struct { int first, count; turned look; } g_spart[256]; static buffer g_svert; static int g_sroom; static float g_sfrom[2] = {35, 10}, g_slong, g_shigh; static VkPipeline g_spipe[2];
static target g_shadow, g_light, g_behind, g_picture, g_depth1, g_raw, g_effects, g_bloom, g_drops, g_moves, g_wasmoves, g_now, g_steady, g_past, g_tiles, g_blurred; static VkImageView g_layer[5 + LAMP_VIEWS], g_step[STEPS]; static int g_bigw, g_bigh, g_bigrw;
static buffer g_eyes; static int g_awake /* g_eyes holds something */, g_lensed /* frames of this very view in g_blurred */;
static int g_history /* frames in g_past, 0 = nothing of use */; static float g_waseye[3], g_wasaxis[3][3], g_wastan, g_wastime; static unsigned g_wobble;
static float g_old[DRAW_IDS][3][4]; static unsigned g_oldat[DRAW_IDS], g_drawings = 1; static uint8_t g_moved[THINGS];        /* where each thing was */

/* rays: a tree of all triangles for the ground (what is solid, what is seen through), each kind of object and each group of parts of a car; one tree of trees anew in every frame */
#define SOLID 1
#define CLEAR 2
#define SHADES 4                                         /* what the sun's rays meet: all that is solid, but flat plants the way they stand to the sun */
typedef struct { uint32_t kind /* 0 ground, 1 object, 2 car */, first, base, mat; } ray_part;             /* as in rays.hlsl */
typedef struct { VkAccelerationStructureKHR a; VkDeviceAddress at; buffer store; int first, nparts /* in g_rpart */, joint, mask; VkDeviceSize again; } ray_tree;
static int g_rays, g_ray_history; static uint32_t g_scratch_step; static ray_part *g_rpart; static int g_nrparts, g_rroom, g_ntrees, g_troom; static ray_tree *g_tree; static int *g_kind_tree, g_model_tree[96][2] /* first, how many */;
static buffer g_rparts, g_rscratch, g_top_store; static VkAccelerationStructureKHR g_top; static int g_rmost;
static int g_ground_trees; static uint8_t g_tree_when[6]; static uint8_t g_dented[128];     /* its trees are to be made anew */
static target g_sun_raw, g_sun_acc, g_sun_past, g_sun_map, g_light_raw, g_light_acc, g_light_past, g_light_pong, g_light_map;

static int fail(char *why, int n, const char *text) { snprintf(why, n, "%s", text); return 0; }

/* ---- memory: blocks that are filled from the front and kept until the end; pictures and buffers apart */
static int memory_type(uint32_t bits, VkMemoryPropertyFlags want)
{
    uint32_t i;
    for (i = 0; i < g_memory.memoryTypeCount; i++) if (bits >> i & 1 && (g_memory.memoryTypes[i].propertyFlags & want) == want) return (int)i;
    return -1;
}
static block *place(VkMemoryRequirements r, VkMemoryPropertyFlags want, int image, VkDeviceSize *at)
{
    int i, type = memory_type(r.memoryTypeBits, want); block *b;
    if (type < 0) return NULL;
    for (i = 0; i < g_nblocks; i++) {
        b = &g_block[i], *at = (b->used + r.alignment - 1) / r.alignment * r.alignment;
        if (b->type == (uint32_t)type && b->image == image && *at + r.size <= b->size) { b->used = *at + r.size; return b; }
    }
    if (g_nblocks == COUNT(g_block)) return NULL;
    b = &g_block[g_nblocks], b->type = type, b->image = image, b->size = SDL_max(r.size, 64u << 20);
    {
        NEW(VkMemoryAllocateInfo, a, VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO); NEW(VkMemoryAllocateFlagsInfo, af, VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO); a.allocationSize = b->size, a.memoryTypeIndex = type;
        if (g_rays && !image) af.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT, a.pNext = &af;
        if (vkAllocateMemory(g_dev, &a, NULL, &b->m)) return NULL;
    }
    /* where card and machine share their memory, the same block serves both: mapped whoever asked first */
    if (g_memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT && vkMapMemory(g_dev, b->m, 0, VK_WHOLE_SIZE, 0, (void **)&b->map)) return NULL;
    g_nblocks++, b->used = r.size, *at = 0;
    return b;
}
static buffer make_buffer(VkDeviceSize size, VkBufferUsageFlags use, int host)
{
    buffer r = {0}; VkMemoryRequirements q; VkDeviceSize at; block *b; NEW(VkBufferCreateInfo, c, VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO);
    c.size = SDL_max(size, 4), c.usage = use;
    if (vkCreateBuffer(g_dev, &c, NULL, &r.b)) { r.b = VK_NULL_HANDLE; return r; }
    vkGetBufferMemoryRequirements(g_dev, r.b, &q), q.alignment = SDL_max(q.alignment, 16);           /* the list of things for the rays must begin at a multiple of 16 */
    b = place(q, host ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, &at);
    if (!b || vkBindBufferMemory(g_dev, r.b, b->m, at)) { vkDestroyBuffer(g_dev, r.b, NULL), r.b = VK_NULL_HANDLE; return r; }
    if (host) r.map = b->map + at;
    return r;
}
static VkImageView make_view(VkImage i, VkFormat f, VkImageAspectFlags a, int levels)
{
    VkImageView v = VK_NULL_HANDLE; NEW(VkImageViewCreateInfo, c, VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO);
    c.image = i, c.viewType = VK_IMAGE_VIEW_TYPE_2D, c.format = f, c.subresourceRange.aspectMask = a, c.subresourceRange.levelCount = levels, c.subresourceRange.layerCount = 1;
    vkCreateImageView(g_dev, &c, NULL, &v);
    return v;
}
static VkImage make_image(int w, int h, int levels, VkFormat f, VkSampleCountFlagBits samples, VkImageUsageFlags use)
{
    VkImage i = VK_NULL_HANDLE; NEW(VkImageCreateInfo, c, VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO);
    c.imageType = VK_IMAGE_TYPE_2D, c.format = f, c.extent.width = w, c.extent.height = h, c.extent.depth = 1, c.mipLevels = levels, c.arrayLayers = 1, c.samples = samples, c.usage = use;
    return vkCreateImage(g_dev, &c, NULL, &i) ? VK_NULL_HANDLE : i;
}

static VkImageView view_part(VkImage i, VkFormat f, VkImageAspectFlags a, VkImageViewType type, int level, int levels, int layer, int layers)
{
    VkImageView v = VK_NULL_HANDLE; NEW(VkImageViewCreateInfo, c, VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO); VkImageSubresourceRange r;
    r.aspectMask = a, r.baseMipLevel = level, r.levelCount = levels, r.baseArrayLayer = layer, r.layerCount = layers, c.image = i, c.viewType = type, c.format = f, c.subresourceRange = r;
    vkCreateImageView(g_dev, &c, NULL, &v);
    return v;
}
static void barrier(VkCommandBuffer c, VkImage i, VkImageAspectFlags a, VkImageLayout from, VkImageLayout to, VkPipelineStageFlags2 s0, VkAccessFlags2 a0, VkPipelineStageFlags2 s1, VkAccessFlags2 a1)
{
    NEW(VkImageMemoryBarrier2, b, VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2); NEW(VkDependencyInfo, d, VK_STRUCTURE_TYPE_DEPENDENCY_INFO);
    b.srcStageMask = s0, b.srcAccessMask = a0, b.dstStageMask = s1, b.dstAccessMask = a1, b.oldLayout = from, b.newLayout = to, b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, b.image = i;
    b.subresourceRange.aspectMask = a, b.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS, b.subresourceRange.layerCount = VK_REMAINING_ARRAY_LAYERS, d.imageMemoryBarrierCount = 1, d.pImageMemoryBarriers = &b;
    vkCmdPipelineBarrier2(c, &d);
}
static int begin(VkCommandPool p, VkCommandBuffer c)
{
    NEW(VkCommandBufferBeginInfo, b, VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO); b.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vkResetCommandPool(g_dev, p, 0) || vkBeginCommandBuffer(c, &b)) return 0;
    vkCmdSetCullMode(c, VK_CULL_MODE_NONE);              /* only cars hide their back faces */
    return 1;
}
static int submit(VkCommandBuffer c, VkFence done, VkSemaphore wait, VkSemaphore signal)
{
    NEW(VkCommandBufferSubmitInfo, cb, VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO); NEW(VkSemaphoreSubmitInfo, w, VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO); NEW(VkSemaphoreSubmitInfo, s, VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO);
    NEW(VkSubmitInfo2, q, VK_STRUCTURE_TYPE_SUBMIT_INFO_2);
    cb.commandBuffer = c, w.semaphore = wait, w.stageMask = VK_PIPELINE_STAGE_2_BLIT_BIT, s.semaphore = signal, s.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    q.commandBufferInfoCount = 1, q.pCommandBufferInfos = &cb, q.waitSemaphoreInfoCount = wait != VK_NULL_HANDLE, q.pWaitSemaphoreInfos = &w, q.signalSemaphoreInfoCount = signal != VK_NULL_HANDLE, q.pSignalSemaphoreInfos = &s;
    if (vkEndCommandBuffer(c) || vkResetFences(g_dev, 1, &done) || vkQueueSubmit2(g_queue, 1, &q, done)) g_lost = 1;
    return !g_lost;
}

/* ---- uploads: gathered in the staging buffer, sent when it is full */
static int up_send(void)
{
    if (!g_up_open) return 1;
    g_up_open = 0, g_staged = 0;
    if (!submit(g_up, g_up_done, VK_NULL_HANDLE, VK_NULL_HANDLE) || vkWaitForFences(g_dev, 1, &g_up_done, VK_TRUE, UINT64_MAX)) g_lost = 1;
    return !g_lost;
}
static int up_room(VkDeviceSize n)                        /* n <= STAGE */
{
    g_staged = (g_staged + 15) & ~(VkDeviceSize)15;
    if (g_staged + n > STAGE && !up_send()) return 0;
    if (!g_up_open && !(g_up_open = begin(g_up_pool, g_up))) return 0;
    return 1;
}
static buffer upload(const void *p, size_t n, VkBufferUsageFlags use)
{
    buffer b = make_buffer(n, use | VK_BUFFER_USAGE_TRANSFER_DST_BIT, 0); size_t o = 0;
    while (b.b && o < n) {
        VkBufferCopy c; size_t k = SDL_min(n - o, STAGE);
        if (!up_room(k)) { b.b = VK_NULL_HANDLE; break; }
        memcpy(g_stage.map + g_staged, (const char *)p + o, k), c.srcOffset = g_staged, c.dstOffset = o, c.size = k;
        vkCmdCopyBuffer(g_up, g_stage.b, b.b, 1, &c), g_staged += k, o += k;
    }
    return b;
}
static void drop_target(target *t); static int make_target2(target *t, int w, int h, int levels, int layers, VkFormat f, VkSampleCountFlagBits samples, VkImageUsageFlags use, VkImageAspectFlags a);
static VkFormat format_of(const wr2_picture *p) { return p->kind == 1 ? VK_FORMAT_BC1_RGBA_UNORM_BLOCK : p->kind == 3 ? VK_FORMAT_BC3_UNORM_BLOCK : VK_FORMAT_B8G8R8A8_UNORM; }
static VkDeviceSize weight(const wr2_picture *p) { VkDeviceSize all = 0; int k; for (k = 0; k < p->levels; k++) all += (p->size[k] + 15) & ~15; return all; }
static void copy_in(VkImage i, const wr2_picture *p)     /* after up_room(weight(p)) */
{
    VkBufferImageCopy c[14]; int k;
    memset(c, 0, sizeof c);
    for (k = 0; k < p->levels; k++) {
        memcpy(g_stage.map + g_staged, p->data[k], p->size[k]), c[k].bufferOffset = g_staged, g_staged += (p->size[k] + 15) & ~15;
        c[k].imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, c[k].imageSubresource.mipLevel = k, c[k].imageSubresource.layerCount = 1, c[k].imageExtent.width = SDL_max(p->w >> k, 1), c[k].imageExtent.height = SDL_max(p->h >> k, 1), c[k].imageExtent.depth = 1;
    }
    barrier(g_up, i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    vkCmdCopyBufferToImage(g_up, g_stage.b, i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, p->levels, c);
    barrier(g_up, i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT);
}
/* number in the array of pictures; 0 = the white one, also for what is not there */
static int add_picture(const wr2_picture *p)
{
    const VkFormat f = format_of(p); const VkDeviceSize all = weight(p); VkImage i; VkMemoryRequirements r; VkDeviceSize at; block *b; VkImageView v;
    if (g_npic >= PICTURES || all > STAGE || !(i = make_image(p->w, p->h, p->levels, f, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT))) return 0;
    vkGetImageMemoryRequirements(g_dev, i, &r);
    if (!(b = place(r, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 1, &at)) || vkBindImageMemory(g_dev, i, b->m, at) || !up_room(all) || !(v = make_view(i, f, VK_IMAGE_ASPECT_COLOR_BIT, p->levels))) { vkDestroyImage(g_dev, i, NULL); return 0; }
    copy_in(i, p), g_pic[g_npic].imageView = v, g_pic[g_npic].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, g_pic[FINE + g_npic] = g_pic[g_npic];
    return g_npic++;
}
int draw_menu_picture(const wr2_picture *p)
{
    int i;
    if (g_nfpic >= FLAT || !(i = add_picture(p))) return 0;
    g_npic--, g_fpic[g_nfpic] = g_pic[i];                /* has its own array: that of the scenery is already with the card */
    return g_nfpic++;
}
/* one more than frames are under way: the one written is no longer looked at */
int draw_menu_film(int slot, const void *bgra, int w, int h)
{
    static struct film { target t[3]; int number[3], now, tw, th; } all[4]; struct film *f; wr2_picture p = {0}; int i;
    if (slot < 0 || slot >= (int)COUNT(all)) return 0;
    f = &all[slot];
    #define t f->t
    #define number f->number
    #define now f->now
    #define tw f->tw
    #define th f->th
    if (!bgra || w != tw || h != th) {
        if (t[0].i) up_send(), vkDeviceWaitIdle(g_dev);
        for (i = 0; i < 3; i++) { if (number[i]) g_fpic[number[i]] = g_fpic[0]; drop_target(&t[i]); }
        tw = th = 0, g_fold[0] = g_fold[1] = 0;
        if (!bgra || w < 1 || h < 1 || w > 4096 || h > 4096) return 0;
        for (i = 0; i < 3; i++) {
            if (!number[i]) { if (g_nfpic >= FLAT) return 0; number[i] = g_nfpic++, g_fpic[number[i]] = g_fpic[0]; }
            if (!make_target2(&t[i], w, h, 1, 1, VK_FORMAT_B8G8R8A8_UNORM, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT)) return 0;
        }
        tw = w, th = h;
    }
    now = (now + 1) % 3, p.w = w, p.h = h, p.levels = 1, p.kind = 4, p.data[0] = (uint8_t *)bgra, p.size[0] = w * h * 4;
    if ((VkDeviceSize)p.size[0] > STAGE || !up_room(p.size[0])) return 0;
    copy_in(t[now].i, &p);
    if (g_fpic[number[now]].imageView != t[now].v) g_fpic[number[now]].imageView = t[now].v, g_fpic[number[now]].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, g_fold[0] = g_fold[1] = 0;
    return number[now];
    #undef t
    #undef number
    #undef now
    #undef tw
    #undef th
}
/* pictures of the scenery that shall become finer */
static struct { int pic, w, h, levels; } g_coarse[1024]; static int g_ncoarse;
static int take_picture(wr2_picture q, int finer)       /* and frees it */
{
    wr2_picture p = q; int r = add_picture(&p);
    if (r && finer && g_ncoarse < COUNT(g_coarse) && p.w >= 16 && p.h >= 16 && p.w <= 512 && p.h <= 512) g_coarse[g_ncoarse].pic = r, g_coarse[g_ncoarse].w = p.w, g_coarse[g_ncoarse].h = p.h, g_coarse[g_ncoarse++].levels = p.levels;
    wr2_free_picture(&p);
    return r;
}
static int picture(const char *path, int finer) { wr2_picture p; return wr2_load_picture(path, &p) ? take_picture(p, finer) : 0; }

/* ---- start */
static void drop_target(target *t)
{
    if (t->v) vkDestroyImageView(g_dev, t->v, NULL);
    if (t->i) vkDestroyImage(g_dev, t->i, NULL);
    if (t->m) vkFreeMemory(g_dev, t->m, NULL);
    memset(t, 0, sizeof *t);
}
static int make_target2(target *t, int w, int h, int levels, int layers, VkFormat f, VkSampleCountFlagBits samples, VkImageUsageFlags use, VkImageAspectFlags a)
{
    VkMemoryRequirements r; NEW(VkMemoryAllocateInfo, m, VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO); int type; NEW(VkImageCreateInfo, c, VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO);
    drop_target(t);
    c.imageType = VK_IMAGE_TYPE_2D, c.format = f, c.extent.width = w, c.extent.height = h, c.extent.depth = 1, c.mipLevels = levels, c.arrayLayers = layers, c.samples = samples, c.usage = use, c.flags = layers == 6 ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
    if (vkCreateImage(g_dev, &c, NULL, &t->i)) { t->i = VK_NULL_HANDLE; return 0; }
    vkGetImageMemoryRequirements(g_dev, t->i, &r), m.allocationSize = r.size, type = memory_type(r.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT), m.memoryTypeIndex = type;
    if (type < 0 || vkAllocateMemory(g_dev, &m, NULL, &t->m) || vkBindImageMemory(g_dev, t->i, t->m, 0)) return 0;
    return (t->v = view_part(t->i, f, a, layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D, 0, levels, 0, layers)) != VK_NULL_HANDLE;
}
static int make_target(target *t, VkFormat f, VkSampleCountFlagBits samples, VkImageUsageFlags use, VkImageAspectFlags a) { return make_target2(t, g_w, g_h, 1, 1, f, samples, use, a); }
static int make_inner(target *t, VkFormat f, VkSampleCountFlagBits samples, VkImageUsageFlags use, VkImageAspectFlags a) { return make_target2(t, g_rw, g_rh, 1, 1, f, samples, use, a); }
static int targets(void)
{
    return make_target(&g_color, FORMAT, SAMPLES, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_ASPECT_COLOR_BIT)
        && make_target(&g_flat, FORMAT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT)
        && make_target(&g_depth, VK_FORMAT_D32_SFLOAT, SAMPLES, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
}
static int flat_layout(void)                             /* needs g_clamp */
{
    VkDescriptorSetLayoutBinding b[2] = {{0, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, &g_clamp}, {1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, FLAT, VK_SHADER_STAGE_FRAGMENT_BIT}}; VkDescriptorBindingFlags bf[2] = {0, VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT};
    VkDescriptorPoolSize size[2] = {{VK_DESCRIPTOR_TYPE_SAMPLER, 2}, {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 2 * FLAT}}; VkPushConstantRange push = {STAGES, 0, sizeof(flat)}; VkDescriptorSetLayout l[2]; VkDescriptorPool pool;
    NEW(VkDescriptorSetLayoutBindingFlagsCreateInfo, fl, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO); NEW(VkDescriptorSetLayoutCreateInfo, c, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO); NEW(VkPipelineLayoutCreateInfo, pl, VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
    NEW(VkDescriptorPoolCreateInfo, dp, VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO); NEW(VkDescriptorSetAllocateInfo, da, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO);
    fl.bindingCount = 2, fl.pBindingFlags = bf, c.pNext = &fl, c.bindingCount = 2, c.pBindings = b;
    if (vkCreateDescriptorSetLayout(g_dev, &c, NULL, &l[0])) return 0;
    l[1] = l[0], pl.setLayoutCount = 1, pl.pSetLayouts = l, pl.pushConstantRangeCount = 1, pl.pPushConstantRanges = &push, dp.maxSets = 2, dp.poolSizeCount = 2, dp.pPoolSizes = size;
    if (vkCreatePipelineLayout(g_dev, &pl, NULL, &g_flayout) || vkCreateDescriptorPool(g_dev, &dp, NULL, &pool)) return 0;
    da.descriptorPool = pool, da.descriptorSetCount = 2, da.pSetLayouts = l;
    return !vkAllocateDescriptorSets(g_dev, &da, g_fset);
}
/* pictures of the modern look, made when it is first asked for and when the size has changed; the card must be idle */
static int modern_layout(void)
{
    enum { MOST = 51 }; const int N = g_rays ? 51 : 50 /* 49 is the tree of all, 50 what the eye is used to */; VkDescriptorSetLayoutBinding b[MOST]; VkDescriptorBindingFlags bf[MOST]; VkDescriptorPoolSize size[5] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 26}, {VK_DESCRIPTOR_TYPE_SAMPLER, 2}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 13 + STEPS}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 8}, {VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1}}; int i; VkPushConstantRange push = {STAGES, 0, 16}; VkDescriptorSetLayout l[2]; VkDescriptorPool pool;
    NEW(VkDescriptorSetLayoutBindingFlagsCreateInfo, fl, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO); NEW(VkDescriptorSetLayoutCreateInfo, c, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO); NEW(VkPipelineLayoutCreateInfo, pl, VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
    NEW(VkDescriptorPoolCreateInfo, dp, VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO); NEW(VkDescriptorSetAllocateInfo, da, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO); NEW(VkSamplerCreateInfo, s, VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO);
    memset(b, 0, sizeof b);
    for (i = 0; i < N; i++) b[i].binding = i, b[i].descriptorCount = i == 11 ? STEPS : 1, b[i].stageFlags = STAGES, bf[i] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT,
        b[i].descriptorType = i == 49 ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR : i == 50 ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : i == 1 || i == 2 ? VK_DESCRIPTOR_TYPE_SAMPLER : i == 6 || (i >= 27 && i < 33) ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : (i >= 9 && i <= 11) || (i >= 22 && i < 26) || i >= 42 ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    if (!g_rays) b[49].binding = 50, b[49].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    fl.bindingCount = N, fl.pBindingFlags = bf, c.pNext = &fl, c.bindingCount = N, c.pBindings = b;
    if (vkCreateDescriptorSetLayout(g_dev, &c, NULL, &g_mset)) return 0;
    l[0] = g_set, l[1] = g_mset, pl.setLayoutCount = 2, pl.pSetLayouts = l, pl.pushConstantRangeCount = 1, pl.pPushConstantRanges = &push, dp.maxSets = 1, dp.poolSizeCount = g_rays ? 5 : 4, dp.pPoolSizes = size;
    s.magFilter = s.minFilter = VK_FILTER_LINEAR, s.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST, s.addressModeU = s.addressModeV = s.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, s.maxLod = VK_LOD_CLAMP_NONE;
    if (vkCreatePipelineLayout(g_dev, &pl, NULL, &g_mlayout) || vkCreateDescriptorPool(g_dev, &dp, NULL, &pool) || vkCreateSampler(g_dev, &s, NULL, &g_clamp)) return 0;
    s.compareEnable = VK_TRUE, s.compareOp = VK_COMPARE_OP_GREATER_OR_EQUAL, s.addressModeU = s.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER, s.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    da.descriptorPool = pool, da.descriptorSetCount = 1, da.pSetLayouts = &g_mset;
    return !vkCreateSampler(g_dev, &s, NULL, &g_cmp) && !vkAllocateDescriptorSets(g_dev, &da, &g_big);
}
static int modern_targets(void)
{
    const VkImageUsageFlags color = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, store = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT; const VkImageAspectFlags ca = VK_IMAGE_ASPECT_COLOR_BIT; int i, w = SDL_max(g_rw / 2, 64), h = SDL_max(g_rh / 2, 64);
    VkDescriptorImageInfo in[27], steps[STEPS]; VkWriteDescriptorSet q[27]; VkDescriptorBufferInfo b = {g_tufts.b, 0, VK_WHOLE_SIZE}; const VkImageLayout ro = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, ge = VK_IMAGE_LAYOUT_GENERAL;
    if (!g_shadow.v) {
        if (!make_target2(&g_shadow, SHADOW, SHADOW, 1, 5 + LAMP_VIEWS, VK_FORMAT_D32_SFLOAT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_DEPTH_BIT)) return 0;
        for (i = 0; i < 5 + LAMP_VIEWS; i++) if (!(g_layer[i] = view_part(g_shadow.i, VK_FORMAT_D32_SFLOAT, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_VIEW_TYPE_2D, 0, 1, i, 1))) return 0;
    }
    if (!g_around.v) {
        if (!make_target2(&g_around, AROUND, AROUND, MIPS, 6, HDR, VK_SAMPLE_COUNT_1_BIT, color | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, ca) || !make_target2(&g_around_z, AROUND, AROUND, 1, 6, VK_FORMAT_D32_SFLOAT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT)
            || !(g_cube = view_part(g_around.i, HDR, ca, VK_IMAGE_VIEW_TYPE_CUBE, 0, MIPS, 0, 6)) || !(g_sides = view_part(g_around.i, HDR, ca, VK_IMAGE_VIEW_TYPE_2D_ARRAY, 0, 1, 0, 6))) return 0;
    }
    for (i = 0; i < STEPS; i++) if (g_step[i]) vkDestroyImageView(g_dev, g_step[i], NULL), g_step[i] = VK_NULL_HANDLE;
    if (!make_inner(&g_light, HDR, SAMPLES, color, ca) || !make_inner(&g_behind, HDR, VK_SAMPLE_COUNT_1_BIT, color, ca) || !make_inner(&g_picture, HDR, VK_SAMPLE_COUNT_1_BIT, color, ca) || !make_target(&g_drops, HDR, VK_SAMPLE_COUNT_1_BIT, color, ca)
        || !make_inner(&g_depth1, VK_FORMAT_D32_SFLOAT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_DEPTH_BIT)
        || !make_target2(&g_raw, w, h, 1, 1, HDR, VK_SAMPLE_COUNT_1_BIT, store, ca) || !make_target2(&g_effects, w, h, 1, 1, HDR, VK_SAMPLE_COUNT_1_BIT, store, ca) || !make_target2(&g_bloom, w, h, STEPS, 1, HDR, VK_SAMPLE_COUNT_1_BIT, store, ca)
        || !make_inner(&g_moves, HDR, VK_SAMPLE_COUNT_1_BIT, color | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, ca) || !make_inner(&g_wasmoves, HDR, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, ca) || !make_inner(&g_now, HDR, VK_SAMPLE_COUNT_1_BIT, store, ca) || !make_target(&g_steady, HDR, VK_SAMPLE_COUNT_1_BIT, store | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, ca)
        || !make_target(&g_past, HDR, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, ca) || !make_target2(&g_tiles, g_rw / 8 + 1, g_rh / 8 + 1, 1, 1, HDR, VK_SAMPLE_COUNT_1_BIT, store, ca) || !make_target(&g_blurred, HDR, VK_SAMPLE_COUNT_1_BIT, store, ca)) return 0;
    if (g_rays) {
        target *full[4], *half[5]; full[0] = &g_sun_raw, full[1] = &g_sun_acc, full[2] = &g_sun_past, full[3] = &g_sun_map, half[0] = &g_light_raw, half[1] = &g_light_acc, half[2] = &g_light_past, half[3] = &g_light_pong, half[4] = &g_light_map;
        for (i = 0; i < 4; i++) if (!make_inner(full[i], HDR, VK_SAMPLE_COUNT_1_BIT, store | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, ca)) return 0;
        for (i = 0; i < 5; i++) if (!make_target2(half[i], w, h, 1, 1, HDR, VK_SAMPLE_COUNT_1_BIT, store | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, ca)) return 0;
    }
    g_history = g_ray_history = g_lensed = 0;
    for (i = 0; i < STEPS; i++) if (!(g_step[i] = view_part(g_bloom.i, HDR, ca, VK_IMAGE_VIEW_TYPE_2D, i, 1, 0, 1))) return 0;
    memset(q, 0, sizeof q), memset(in, 0, sizeof in), memset(steps, 0, sizeof steps);
    for (i = 0; i < STEPS; i++) steps[i].imageView = g_step[i], steps[i].imageLayout = ge;
#define SEEN(k, view, how) in[k].imageView = view, in[k].imageLayout = how
    SEEN(0, g_shadow.v, ro); in[1].sampler = g_cmp, in[2].sampler = g_clamp; SEEN(3, g_depth1.v, ro); SEEN(4, g_effects.v, ge); SEEN(5, g_behind.v, ro); SEEN(7, g_bloom.v, ge); SEEN(8, g_light.v, ro); SEEN(9, g_raw.v, ge); SEEN(10, g_effects.v, ge); SEEN(12, g_picture.v, ro); SEEN(13, g_raw.v, ge); SEEN(14, g_cube, ro); SEEN(15, g_drops.v, ro);
    SEEN(16, g_moves.v, ro); SEEN(17, g_now.v, ge); SEEN(18, g_steady.v, ge); SEEN(19, g_past.v, ge); SEEN(20, g_tiles.v, ge); SEEN(21, g_blurred.v, ge); SEEN(22, g_now.v, ge); SEEN(23, g_steady.v, ge); SEEN(24, g_tiles.v, ge); SEEN(25, g_blurred.v, ge); SEEN(26, g_wasmoves.v, ge);
    for (i = 0; i < 27; i++) q[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, q[i].dstSet = g_big, q[i].dstBinding = i, q[i].descriptorCount = i == 11 ? STEPS : 1, q[i].pImageInfo = i == 11 ? steps : &in[i], q[i].pBufferInfo = &b,
        q[i].descriptorType = i == 1 || i == 2 ? VK_DESCRIPTOR_TYPE_SAMPLER : i == 6 ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : (i >= 9 && i <= 11) || (i >= 22 && i < 26) ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    vkUpdateDescriptorSets(g_dev, 27, q, 0, NULL);
    if (!g_eyes.b) {
        VkDescriptorBufferInfo e = {0};
        if (!(g_eyes = make_buffer(16, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, 1)).b) return 0;
        memset(g_eyes.map, 0, 16), e.buffer = g_eyes.b, e.range = VK_WHOLE_SIZE, q[6].dstBinding = 50, q[6].pBufferInfo = &e, vkUpdateDescriptorSets(g_dev, 1, &q[6], 0, NULL);
    }
    if (g_rays) {
        const target *seen_[9]; const VkBuffer buf[6] = {g_rparts.b, g_vert.b, g_index.b, g_mvert.b, g_mindex.b, g_cvert.b}; VkDescriptorBufferInfo bi[6]; VkWriteDescriptorSet w[23]; VkDescriptorImageInfo im[16]; NEW(VkWriteDescriptorSetAccelerationStructureKHR, wa, VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR);
        seen_[0] = &g_sun_map, seen_[1] = &g_light_map, seen_[2] = &g_sun_raw, seen_[3] = &g_sun_acc, seen_[4] = &g_sun_past, seen_[5] = &g_light_raw, seen_[6] = &g_light_acc, seen_[7] = &g_light_past, seen_[8] = &g_light_pong;
        memset(w, 0, sizeof w), memset(im, 0, sizeof im);
        for (i = 0; i < 6; i++) bi[i].buffer = buf[i], bi[i].offset = 0, bi[i].range = VK_WHOLE_SIZE;
        for (i = 0; i < 16; i++) im[i].imageLayout = ge;
        for (i = 0; i < 9; i++) im[i].imageView = seen_[i]->v;
        im[9].imageView = g_sun_raw.v, im[10].imageView = g_sun_acc.v, im[11].imageView = g_sun_map.v, im[12].imageView = g_light_raw.v, im[13].imageView = g_light_acc.v, im[14].imageView = g_light_pong.v, im[15].imageView = g_light_map.v;
        for (i = 0; i < 23; i++) {
            w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, w[i].dstSet = g_big, w[i].dstBinding = 27 + i, w[i].descriptorCount = 1;
            if (i < 6) w[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, w[i].pBufferInfo = &bi[i];
            else if (i < 22) w[i].descriptorType = i < 15 ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, w[i].pImageInfo = &im[i - 6];
            else w[i].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, w[i].pNext = &wa, wa.accelerationStructureCount = 1, wa.pAccelerationStructures = &g_top;
        }
        vkUpdateDescriptorSets(g_dev, 23, w, 0, NULL);
    }
    g_bigw = g_w, g_bigh = g_h, g_bigrw = g_rw;
    return 1;
}
static int swapchain(void)
{
    VkSurfaceCapabilitiesKHR c; VkSurfaceFormatKHR f[64]; uint32_t n = COUNT(f), i, pick = 0; VkSwapchainKHR old = g_swap; NEW(VkSwapchainCreateInfoKHR, s, VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR); VkResult r;
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g_gpu, g_surface, &c) || vkGetPhysicalDeviceSurfaceFormatsKHR(g_gpu, g_surface, &n, f) < 0 || !n) return 0;
    for (i = 0; i < n; i++) if (f[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR && (f[i].format == VK_FORMAT_B8G8R8A8_UNORM || f[i].format == VK_FORMAT_R8G8B8A8_UNORM)) { pick = i; break; }
    if (c.currentExtent.width == UINT32_MAX) c.currentExtent.width = SDL_clamp((uint32_t)g_w, c.minImageExtent.width, c.maxImageExtent.width), c.currentExtent.height = SDL_clamp((uint32_t)g_h, c.minImageExtent.height, c.maxImageExtent.height);
    if (!c.currentExtent.width || !c.currentExtent.height) return 0;
    g_extent = c.currentExtent;
    s.surface = g_surface, s.minImageCount = c.minImageCount + 1, s.imageFormat = f[pick].format, s.imageColorSpace = f[pick].colorSpace, s.imageExtent = g_extent, s.imageArrayLayers = 1, s.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (c.maxImageCount) s.minImageCount = SDL_min(s.minImageCount, c.maxImageCount);
    s.preTransform = c.currentTransform, s.compositeAlpha = c.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, s.presentMode = VK_PRESENT_MODE_FIFO_KHR, s.clipped = VK_TRUE, s.oldSwapchain = old;
    vkDeviceWaitIdle(g_dev), r = vkCreateSwapchainKHR(g_dev, &s, NULL, &g_swap);
    if (old) vkDestroySwapchainKHR(g_dev, old, NULL);
    if (r) { g_swap = VK_NULL_HANDLE; return 0; }
    g_nshown = COUNT(g_shown);
    if (vkGetSwapchainImagesKHR(g_dev, g_swap, &g_nshown, g_shown)) return 0;
    for (i = 0; i < g_nshown; i++) { NEW(VkSemaphoreCreateInfo, q, VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO); if (g_drawn[i]) vkDestroySemaphore(g_dev, g_drawn[i], NULL); vkCreateSemaphore(g_dev, &q, NULL, &g_drawn[i]); }
    return 1;
}

typedef struct { const uint32_t *vs; size_t nvs; const uint32_t *ps; size_t nps; const VkPipelineVertexInputStateCreateInfo *input; int see_through /* 2 = colours multiplied with alpha */, depth_write, one_sample, no_depth; float push; VkFormat color; VkPipelineLayout layout; uint32_t views /* a bit for each layer drawn at once */; } pipe_kind;
#define ROTOR 2                                          /* a mesh part's cut: it is a rotor */
#define SHADERS(v, p) v, sizeof v, p, sizeof p
static VkPipeline pipeline(pipe_kind k)
{
    VkPipeline p = VK_NULL_HANDLE; VkShaderModule m[2] = {0}; VkPipelineShaderStageCreateInfo st[2]; VkFormat f = k.color; int i, stages = k.ps ? 2 : 1;
    static const VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE};
    NEW(VkPipelineInputAssemblyStateCreateInfo, ia, VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO); NEW(VkPipelineViewportStateCreateInfo, vp, VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO);
    NEW(VkPipelineRasterizationStateCreateInfo, rs, VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO); NEW(VkPipelineMultisampleStateCreateInfo, ms, VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO);
    NEW(VkPipelineDepthStencilStateCreateInfo, ds, VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO); NEW(VkPipelineColorBlendStateCreateInfo, cb, VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);
    NEW(VkPipelineDynamicStateCreateInfo, dy, VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO); NEW(VkPipelineRenderingCreateInfo, re, VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO);
    NEW(VkGraphicsPipelineCreateInfo, g, VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO); VkPipelineColorBlendAttachmentState at = {0};
    memset(st, 0, sizeof st);
    for (i = 0; i < stages; i++) {
        NEW(VkShaderModuleCreateInfo, c, VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO); c.codeSize = i ? k.nps : k.nvs, c.pCode = i ? k.ps : k.vs;
        if (vkCreateShaderModule(g_dev, &c, NULL, &m[i])) return p;
        st[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, st[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT, st[i].module = m[i], st[i].pName = "main";
    }
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, vp.viewportCount = vp.scissorCount = 1, rs.polygonMode = VK_POLYGON_MODE_FILL, rs.cullMode = VK_CULL_MODE_NONE, rs.lineWidth = 1, rs.depthBiasEnable = k.push != 0, rs.depthBiasSlopeFactor = k.push;
    ms.rasterizationSamples = k.one_sample ? VK_SAMPLE_COUNT_1_BIT : SAMPLES, ms.alphaToCoverageEnable = !k.see_through && f && !k.one_sample;                  /* leaves and fences by coverage */
    ds.depthTestEnable = !k.no_depth, ds.depthWriteEnable = k.depth_write, ds.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
    at.colorWriteMask = 15, at.blendEnable = k.see_through != 0, at.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA, at.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, at.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO, at.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    if (k.see_through == 2) at.srcColorBlendFactor = at.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE, at.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;       /* multiplied with their alpha already */
    cb.attachmentCount = f != 0, cb.pAttachments = &at, dy.dynamicStateCount = COUNT(dyn), dy.pDynamicStates = dyn, re.colorAttachmentCount = f != 0, re.pColorAttachmentFormats = &f, re.depthAttachmentFormat = k.no_depth ? VK_FORMAT_UNDEFINED : VK_FORMAT_D32_SFLOAT;
    re.viewMask = k.views, g.pNext = &re, g.stageCount = stages, g.pStages = st, g.pVertexInputState = k.input, g.pInputAssemblyState = &ia, g.pViewportState = &vp, g.pRasterizationState = &rs, g.pMultisampleState = &ms, g.pDepthStencilState = &ds, g.pColorBlendState = &cb, g.pDynamicState = &dy, g.layout = k.layout;
    if (vkCreateGraphicsPipelines(g_dev, VK_NULL_HANDLE, 1, &g, NULL, &p)) p = VK_NULL_HANDLE;
    for (i = 0; i < stages; i++) vkDestroyShaderModule(g_dev, m[i], NULL);
    return p;
}
static VkPipeline compute_with(const uint32_t *cs, size_t n, VkPipelineLayout layout)
{
    VkPipeline p = VK_NULL_HANDLE; NEW(VkShaderModuleCreateInfo, m, VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO); NEW(VkComputePipelineCreateInfo, c, VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO); VkShaderModule s;
    m.codeSize = n, m.pCode = cs;
    if (vkCreateShaderModule(g_dev, &m, NULL, &s)) return p;
    c.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, c.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT, c.stage.module = s, c.stage.pName = "main", c.layout = layout;
    if (vkCreateComputePipelines(g_dev, VK_NULL_HANDLE, 1, &c, NULL, &p)) p = VK_NULL_HANDLE;
    vkDestroyShaderModule(g_dev, s, NULL);
    return p;
}
static VkPipeline compute(const uint32_t *cs, size_t n) { return compute_with(cs, n, g_mlayout); }

/* the scenery's pictures 2 or 4 times as fine (fine.hlsl). What does not succeed or has no room stays as it is */
static void make_finer(void)
{
    enum { LEVELS = 14, SIDE = 1024 };
    VkDescriptorSetLayout sl = VK_NULL_HANDLE; VkPipelineLayout pl = VK_NULL_HANDLE; VkDescriptorPool pool = VK_NULL_HANDLE; VkPipeline pipe[3] = {0}; VkImage tmp[3] = {0}; VkImageView tv[3] = {0}, (*view)[LEVELS] = NULL; VkDeviceSize spent = 0, most = 0; int i, k, n = 0, ok = 1;
    if (!g_ncoarse || g_prop.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) { g_ncoarse = 0; return; }
    for (i = 0; i < (int)g_memory.memoryHeapCount; i++) if (g_memory.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) most = SDL_max(most, g_memory.memoryHeaps[i].size);
    most /= 8;
    {
        VkDescriptorSetLayoutBinding b[5] = {{0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1}, {1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1}, {2, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1}, {3, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1}, {4, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, LEVELS}};
        VkDescriptorPoolSize size[2] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, g_ncoarse}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, g_ncoarse * (3 + LEVELS)}}; VkPushConstantRange push = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 16};
        NEW(VkDescriptorSetLayoutCreateInfo, c, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO); NEW(VkPipelineLayoutCreateInfo, p, VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO); NEW(VkDescriptorPoolCreateInfo, d, VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO);
        for (k = 0; k < 5; k++) b[k].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        c.bindingCount = 5, c.pBindings = b, p.setLayoutCount = 1, p.pSetLayouts = &sl, p.pushConstantRangeCount = 1, p.pPushConstantRanges = &push, d.maxSets = g_ncoarse, d.poolSizeCount = 2, d.pPoolSizes = size;
        ok = !vkCreateDescriptorSetLayout(g_dev, &c, NULL, &sl) && !vkCreatePipelineLayout(g_dev, &p, NULL, &pl) && !vkCreateDescriptorPool(g_dev, &d, NULL, &pool);
    }
    if (ok) pipe[0] = compute_with(grow_cs, sizeof grow_cs, pl), pipe[1] = compute_with(sharpen_cs, sizeof sharpen_cs, pl), pipe[2] = compute_with(keep_cs, sizeof keep_cs, pl), ok = pipe[0] && pipe[1] && pipe[2] && (view = calloc(g_ncoarse, sizeof *view)) && up_room(0);
    for (k = 0; k < 3 && ok; k++) {
        VkMemoryRequirements r; VkDeviceSize at; block *b;
        if (!(ok = (tmp[k] = make_image(SIDE, SIDE, 1, VK_FORMAT_R16G16B16A16_SFLOAT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_STORAGE_BIT)) != VK_NULL_HANDLE)) break;
        vkGetImageMemoryRequirements(g_dev, tmp[k], &r);
        ok = (b = place(r, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 1, &at)) && !vkBindImageMemory(g_dev, tmp[k], b->m, at) && (tv[k] = make_view(tmp[k], VK_FORMAT_R16G16B16A16_SFLOAT, VK_IMAGE_ASPECT_COLOR_BIT, 1));
        if (ok) barrier(g_up, tmp[k], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, 0, 0, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT);
    }
    for (i = 0; i < g_ncoarse && ok; i++) {
        const int w = g_coarse[i].w, h = g_coarse[i].h, times = w <= SIDE / 4 && h <= SIDE / 4 ? 4 : 2, levels = SDL_min(g_coarse[i].levels + (times > 2 ? 2 : 1), LEVELS); struct { int w, h, times, level; } job = {w, h, times, 0};
        VkImage im; VkImageView v; VkMemoryRequirements r; VkDeviceSize at; block *b; VkDescriptorSet set; VkDescriptorImageInfo in = g_pic[g_coarse[i].pic], out[3 + LEVELS]; VkWriteDescriptorSet q[3]; NEW(VkDescriptorSetAllocateInfo, a, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO);
        if (!(im = make_image(w * times, h * times, levels, VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT))) break;
        vkGetImageMemoryRequirements(g_dev, im, &r);
        if (spent + r.size > most || !(b = place(r, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 1, &at)) || vkBindImageMemory(g_dev, im, b->m, at) || !(v = make_view(im, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_ASPECT_COLOR_BIT, levels))) { vkDestroyImage(g_dev, im, NULL); break; }
        spent += r.size, a.descriptorPool = pool, a.descriptorSetCount = 1, a.pSetLayouts = &sl;
        if (vkAllocateDescriptorSets(g_dev, &a, &set)) break;
        memset(q, 0, sizeof q), memset(out, 0, sizeof out);
        for (k = 0; k < levels; k++) if (!(view[i][k] = view_part(im, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_VIEW_TYPE_2D, k, 1, 0, 1))) break;
        if (k < levels) break;
        for (k = 0; k < 3 + LEVELS; k++) out[k].imageView = k < 3 ? tv[k] : view[i][SDL_min(k - 3, levels - 1)], out[k].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        for (k = 0; k < 3; k++) q[k].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, q[k].dstSet = set, q[k].descriptorType = k ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, q[k].descriptorCount = 1;
        {
            VkWriteDescriptorSet all[5];
            for (k = 0; k < 5; k++) all[k] = q[k > 0], all[k].dstBinding = k, all[k].pImageInfo = k ? &out[k - 1] : &in, all[k].descriptorCount = k == 4 ? LEVELS : 1;
            vkUpdateDescriptorSets(g_dev, 5, all, 0, NULL);
        }
        if (!up_room(0)) break;
        barrier(g_up, im, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, 0, 0, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT);
        vkCmdBindDescriptorSets(g_up, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &set, 0, NULL);
        for (k = 0; k < 2 + levels; k++) {
            const int level = SDL_max(k - 2, 0), x = SDL_max(w * times >> level, 1), y = SDL_max(h * times >> level, 1); NEW(VkMemoryBarrier2, mb, VK_STRUCTURE_TYPE_MEMORY_BARRIER_2); NEW(VkDependencyInfo, d, VK_STRUCTURE_TYPE_DEPENDENCY_INFO);
            mb.srcStageMask = mb.dstStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, mb.srcAccessMask = VK_ACCESS_2_SHADER_WRITE_BIT, mb.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT, d.memoryBarrierCount = 1, d.pMemoryBarriers = &mb;
            vkCmdPipelineBarrier2(g_up, &d), job.level = level;
            vkCmdBindPipeline(g_up, VK_PIPELINE_BIND_POINT_COMPUTE, pipe[SDL_min(k, 2)]), vkCmdPushConstants(g_up, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof job, &job), vkCmdDispatch(g_up, (x + 7) / 8, (y + 7) / 8, 1);
        }
        barrier(g_up, im, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT);
        g_pic[FINE + g_coarse[i].pic].imageView = v, n++;
        if (n % 16 == 0 && !up_send()) break;            /* in small portions: the screen belongs to others too */
    }
    up_send();
    for (i = 0; view && i < g_ncoarse; i++) for (k = 0; k < LEVELS; k++) if (view[i][k]) vkDestroyImageView(g_dev, view[i][k], NULL);
    for (k = 0; k < 3; k++) { if (tv[k]) vkDestroyImageView(g_dev, tv[k], NULL); if (tmp[k]) vkDestroyImage(g_dev, tmp[k], NULL); if (pipe[k]) vkDestroyPipeline(g_dev, pipe[k], NULL); }
    if (pool) vkDestroyDescriptorPool(g_dev, pool, NULL);
    if (pl) vkDestroyPipelineLayout(g_dev, pl, NULL);
    if (sl) vkDestroyDescriptorSetLayout(g_dev, sl, NULL);
    printf("%d of %d pictures finer, %.0f MB\n", n, g_ncoarse, spent / 1048576.), free(view), g_ncoarse = 0;
}
static VkPipeline g_fxpipe; static const effect_corner *g_fx; static int g_fxfirst[EFFECT_KINDS + 1], g_fxpicture[EFFECT_KINDS];
static int pipelines(void)
{
    static const VkVertexInputBindingDescription xb = {0, sizeof(effect_corner), VK_VERTEX_INPUT_RATE_VERTEX}; static const VkVertexInputAttributeDescription xa[] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32_SFLOAT, 12}, {2, 0, VK_FORMAT_R8G8B8A8_UNORM, 20}};
    static const VkVertexInputBindingDescription gb[] = {{0, sizeof(wr2_vertex), VK_VERTEX_INPUT_RATE_VERTEX}}, ob[] = {{0, sizeof(wr2_mesh_vertex), VK_VERTEX_INPUT_RATE_VERTEX}, {1, sizeof(instance), VK_VERTEX_INPUT_RATE_INSTANCE}, {2, sizeof(instance), VK_VERTEX_INPUT_RATE_INSTANCE}};
    static const VkVertexInputAttributeDescription ga[] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R8G8B8A8_UNORM, 12}, {2, 0, VK_FORMAT_R32G32_SFLOAT, 16}, {3, 0, VK_FORMAT_R8G8B8A8_UNORM, 24}, {4, 0, VK_FORMAT_R8G8B8A8_UNORM, 28}},
        oa[] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12}, {2, 0, VK_FORMAT_R32G32_SFLOAT, 24}, {3, 0, VK_FORMAT_R32G32B32_SFLOAT, 32}, {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 44},
                {5, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 0}, {6, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 16}, {7, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 32}, {8, 1, VK_FORMAT_R32_SFLOAT, 48},
                {9, 2, VK_FORMAT_R32G32B32A32_SFLOAT, 0}, {10, 2, VK_FORMAT_R32G32B32A32_SFLOAT, 16}, {11, 2, VK_FORMAT_R32G32B32A32_SFLOAT, 32}};      /* the last three: where it was */
    NEW(VkPipelineVertexInputStateCreateInfo, g, VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO); NEW(VkPipelineVertexInputStateCreateInfo, o, VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO); VkPipelineVertexInputStateCreateInfo s, x, y; NEW(VkPipelineVertexInputStateCreateInfo, none, VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO);
    g.vertexBindingDescriptionCount = COUNT(gb), g.pVertexBindingDescriptions = gb, g.vertexAttributeDescriptionCount = COUNT(ga), g.pVertexAttributeDescriptions = ga;
    x = s = o, x.vertexBindingDescriptionCount = 1, x.pVertexBindingDescriptions = &xb, x.vertexAttributeDescriptionCount = COUNT(xa), x.pVertexAttributeDescriptions = xa;
    s.vertexBindingDescriptionCount = 1, s.pVertexBindingDescriptions = ob, s.vertexAttributeDescriptionCount = 5, s.pVertexAttributeDescriptions = oa;
    o.vertexBindingDescriptionCount = COUNT(ob) - 1, o.pVertexBindingDescriptions = ob, o.vertexAttributeDescriptionCount = COUNT(oa) - 3, o.pVertexAttributeDescriptions = oa;
    y = o, y.vertexBindingDescriptionCount = COUNT(ob), y.vertexAttributeDescriptionCount = COUNT(oa);
    {
        const pipe_kind k[5] = {{SHADERS(ground_vs, ground_ps), &g, 0, 1, 0, 0, 0, FORMAT, g_layout}, {SHADERS(object_vs, object_ps), &o, 0, 1, 0, 0, 0, FORMAT, g_layout},
                                {SHADERS(sky_vs, sky_ps), &none, 0, 0, 0, 0, 0, FORMAT, g_layout}, {SHADERS(ground_vs, ground_ps), &g, 1, 0, 0, 0, 0, FORMAT, g_layout}, {SHADERS(object_vs, glass_ps), &o, 1, 0, 0, 0, 0, FORMAT, g_layout}};
        const pipe_kind m[P_EFFECTS] = {
            [P_SHADOW_GROUND] = {ground2_vs, sizeof ground2_vs, NULL, 0, &g, 0, 1, 1, 0, -2.5f, 0, g_mlayout}, [P_SHADOW_HOLES] = {SHADERS(ground2_vs, hole_ps), &g, 0, 1, 1, 0, -2.5f, 0, g_mlayout},
            [P_SHADOW_OBJECTS] = {SHADERS(object2_vs, object_hole_ps), &o, 0, 1, 1, 0, -2.5f, 0, g_mlayout},
            [P_DEPTH_GROUND] = {ground2_vs, sizeof ground2_vs, NULL, 0, &g, 0, 1, 1, 0, 0, 0, g_mlayout}, [P_DEPTH_HOLES] = {SHADERS(ground2_vs, hole_ps), &g, 0, 1, 1, 0, 0, 0, g_mlayout},
            [P_DEPTH_OBJECTS] = {SHADERS(object2_vs, object_hole_ps), &o, 0, 1, 1, 0, 0, 0, g_mlayout}, [P_DEPTH_GRASS] = {grass_vs, sizeof grass_vs, NULL, 0, &none, 0, 1, 1, 0, 0, 0, g_mlayout},
            [P_GROUND] = {SHADERS(ground2_vs, ground2_ps), &g, 0, 1, 0, 0, 0, HDR, g_mlayout}, [P_OBJECTS] = {SHADERS(object2_vs, object2_ps), &o, 0, 1, 0, 0, 0, HDR, g_mlayout},
            [P_GRASS] = {SHADERS(grass_vs, grass_ps), &none, 0, 1, 0, 0, 0, HDR, g_mlayout}, [P_SKY] = {SHADERS(sky2_vs, sky2_ps), &none, 0, 0, 0, 0, 0, HDR, g_mlayout},
            [P_WATER] = {SHADERS(ground2_vs, water_ps), &g, 1, 0, 0, 0, 0, HDR, g_mlayout}, [P_FINAL] = {SHADERS(sky2_vs, final_ps), &none, 0, 0, 1, 1, 0, FORMAT, g_mlayout},
            [P_FX] = {SHADERS(fx2_vs, fx2_ps), &x, 2, 0, 0, 0, 0, HDR, g_mlayout},
            [P_GLASS] = {SHADERS(object2_vs, car_ps), &o, 1, 0, 0, 0, 0, HDR, g_mlayout},
            [P_ROTOR] = {SHADERS(object2_vs, rotor2_ps), &o, 1, 0, 0, 0, 0, HDR, g_mlayout},
            [P_CAR] = {SHADERS(object2_vs, car_ps), &o, 0, 1, 0, 0, 0, HDR, g_mlayout}, [P_AROUND_GROUND] = {SHADERS(around_ground_vs, around_ground_ps), &g, 0, 1, 1, 0, 0, HDR, g_mlayout, 63},
            [P_AROUND_OBJECTS] = {SHADERS(around_object_vs, around_object_ps), &o, 0, 1, 1, 0, 0, HDR, g_mlayout, 63}, [P_AROUND_SKY] = {SHADERS(around_sky_vs, around_sky_ps), &none, 0, 0, 1, 0, 0, HDR, g_mlayout, 63},
            [P_WET] = {SHADERS(ground2_vs, wet_ps), &g, 2, 0, 0, 0, 0, HDR, g_mlayout}, [P_FX_BEHIND] = {SHADERS(fx2_vs, fx_behind_ps), &x, 2, 0, 1, 1, 0, HDR, g_mlayout},
            [P_RAIN] = {SHADERS(rain_vs, rain_ps), &none, 2, 0, 0, 0, 0, HDR, g_mlayout}, [P_DROPS] = {SHADERS(drops_vs, drops_ps), &x, 2, 0, 1, 1, 0, HDR, g_mlayout},
            [P_BEAMS] = {SHADERS(sky2_vs, beams_ps), &none, 2, 0, 0, 0, 0, HDR, g_mlayout},
            [P_MOVES] = {SHADERS(sky2_vs, moves_ps), &none, 0, 0, 1, 1, 0, HDR, g_mlayout}, [P_MOVED] = {SHADERS(moved_vs, moved_ps), &y, 0, 0, 1, 1, 0, HDR, g_mlayout}};
        int i, ok = 1;
        const pipe_kind fx = {SHADERS(fx_vs, fx_ps), &x, 2, 0, 0, 0, 0, FORMAT, g_layout}, menu = {SHADERS(menu_vs, menu_ps), &none, 2, 0, 1, 1, 0, FORMAT, g_flayout};
        const pipe_kind stage[2] = {{SHADERS(stage_vs, stage_ps), &s, 0, 1, 0, 0, 0, FORMAT, g_flayout}, {SHADERS(stage_vs, stage_ps), &s, 2, 0, 0, 0, 0, FORMAT, g_flayout}};
        for (i = 0; i < 5; i++) ok &= (g_pipe[i] = pipeline(k[i])) != VK_NULL_HANDLE;
        ok &= (g_fxpipe = pipeline(fx)) != VK_NULL_HANDLE && (g_fpipe = pipeline(menu)) != VK_NULL_HANDLE && (g_spipe[0] = pipeline(stage[0])) != VK_NULL_HANDLE && (g_spipe[1] = pipeline(stage[1])) != VK_NULL_HANDLE;
        for (i = 0; i < P_EFFECTS; i++) ok &= (g_mod[i] = pipeline(m[i])) != VK_NULL_HANDLE;
        {
            const pipe_kind cast = {cast_vs, sizeof cast_vs, NULL, 0, &o, 0, 1, 1, 0, 0, 0, g_layout}, dark = {SHADERS(dark_vs, dark_ps), &g, 2, 0, 0, 0, 1, FORMAT, g_layout}, blob = {SHADERS(fx_vs, fx_ps), &x, 2, 0, 0, 0, 1, FORMAT, g_layout};
            ok &= (g_castpipe = pipeline(cast)) != VK_NULL_HANDLE && (g_darkpipe = pipeline(dark)) != VK_NULL_HANDLE && (g_blobpipe = pipeline(blob)) != VK_NULL_HANDLE;
        }
        {
            static const VkVertexInputBindingDescription tb = {0, sizeof(wr2_tuft), VK_VERTEX_INPUT_RATE_INSTANCE}; static const VkVertexInputAttributeDescription ta[] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32_UINT, 12}};
            VkPipelineVertexInputStateCreateInfo t = x; t.pVertexBindingDescriptions = &tb, t.vertexAttributeDescriptionCount = COUNT(ta), t.pVertexAttributeDescriptions = ta;
            const pipe_kind plant = {SHADERS(plant_vs, plant_ps), &t, 0, 1, 0, 0, 0, FORMAT, g_layout};
            ok &= (g_plantpipe = pipeline(plant)) != VK_NULL_HANDLE;
        }
        {
            const pipe_kind spin = {SHADERS(object_vs, rotor_ps), &o, 1, 0, 0, 0, 0, FORMAT, g_layout};
            ok &= (g_spinpipe = pipeline(spin)) != VK_NULL_HANDLE;
        }
        g_mod[P_EFFECTS] = compute(effects_cs, sizeof effects_cs), g_mod[P_SMOOTH] = compute(smooth_cs, sizeof smooth_cs), g_mod[P_DOWN] = compute(down_cs, sizeof down_cs), g_mod[P_UP] = compute(up_cs, sizeof up_cs);
        g_mod[P_MERGE] = compute(merge_cs, sizeof merge_cs), g_mod[P_STEADY] = compute(steady_cs, sizeof steady_cs), g_mod[P_TILES] = compute(tiles_cs, sizeof tiles_cs), g_mod[P_BLUR] = compute(blur_cs, sizeof blur_cs), g_mod[P_LENS] = compute(lens_cs, sizeof lens_cs), g_mod[P_EYES] = compute(eyes_cs, sizeof eyes_cs);
        if (g_rays) {
            const pipe_kind r[5] = {{SHADERS(ground2_vs, ground_ray_ps), &g, 0, 1, 0, 0, 0, HDR, g_mlayout}, {SHADERS(object2_vs, car_ray_ps), &o, 0, 1, 0, 0, 0, HDR, g_mlayout}, {SHADERS(object2_vs, car_ray_ps), &o, 1, 0, 0, 0, 0, HDR, g_mlayout},
                                    {SHADERS(ground2_vs, water_ray_ps), &g, 1, 0, 0, 0, 0, HDR, g_mlayout}, {SHADERS(ground2_vs, wet_ray_ps), &g, 2, 0, 0, 0, 0, HDR, g_mlayout}};
            for (i = 0; i < 5; i++) ok &= (g_mod[P_RAY_GROUND + i] = pipeline(r[i])) != VK_NULL_HANDLE;
            g_mod[P_SUN_TRACE] = compute(sun_trace_cs, sizeof sun_trace_cs), g_mod[P_SUN_CALM] = compute(sun_calm_cs, sizeof sun_calm_cs), g_mod[P_SUN_SMOOTH] = compute(sun_smooth_cs, sizeof sun_smooth_cs), g_mod[P_LIGHT_TRACE] = compute(light_trace_cs, sizeof light_trace_cs), g_mod[P_LIGHT_CALM] = compute(light_calm_cs, sizeof light_calm_cs), g_mod[P_LIGHT_SMOOTH] = compute(light_smooth_cs, sizeof light_smooth_cs);
        }
        for (i = P_EFFECTS; i < (g_rays ? P_COUNT : P_RAY_GROUND); i++) ok &= g_mod[i] != VK_NULL_HANDLE;
        return ok;
    }
}

/* a card must have Vulkan 1.3, block pictures and the array of pictures; a card of its own is preferred */
static int rate(VkPhysicalDevice d, uint32_t *family)
{
    VkPhysicalDeviceProperties p; VkQueueFamilyProperties q[32]; uint32_t n = COUNT(q), i; VkBool32 shows = VK_TRUE;
    NEW(VkPhysicalDeviceVulkan13Features, f3, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES); NEW(VkPhysicalDeviceVulkan12Features, f2, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES); NEW(VkPhysicalDeviceFeatures2, f, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2);
    vkGetPhysicalDeviceProperties(d, &p);
    if (p.apiVersion < VK_API_VERSION_1_3) return 0;
    f.pNext = &f2, f2.pNext = &f3, vkGetPhysicalDeviceFeatures2(d, &f);
    if (!f3.dynamicRendering || !f3.synchronization2 || !f3.shaderDemoteToHelperInvocation || !f2.runtimeDescriptorArray || !f2.descriptorBindingPartiallyBound || !f.features.samplerAnisotropy || !f.features.textureCompressionBC || !f.features.shaderSampledImageArrayDynamicIndexing || !f.features.shaderStorageImageArrayDynamicIndexing) return 0;
    vkGetPhysicalDeviceQueueFamilyProperties(d, &n, q);
    for (i = 0; i < n; i++) if (q[i].queueFlags & VK_QUEUE_GRAPHICS_BIT && (!g_surface || (!vkGetPhysicalDeviceSurfaceSupportKHR(d, i, g_surface, &shows) && shows))) break;
    if (i == n) return 0;
    *family = i;
    return p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 4 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 3 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU ? 1 : 2;
}

/* what rays need; a card without it draws everything else */
static int can_trace(VkPhysicalDevice d)
{
    static const char *const need[3] = {VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, VK_KHR_RAY_QUERY_EXTENSION_NAME, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME}; uint32_t n = 0, i; int k, found = 0; VkExtensionProperties *e;
    NEW(VkPhysicalDeviceVulkan12Features, f2, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES); NEW(VkPhysicalDeviceAccelerationStructureFeaturesKHR, fa, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR); NEW(VkPhysicalDeviceRayQueryFeaturesKHR, fr, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR); NEW(VkPhysicalDeviceFeatures2, f, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2);
    if (SDL_getenv("OPENWR2CE_NO_RAYS") || vkEnumerateDeviceExtensionProperties(d, NULL, &n, NULL) || !(e = malloc((size_t)n * sizeof *e + 1))) return 0;
    if (vkEnumerateDeviceExtensionProperties(d, NULL, &n, e)) n = 0;
    for (k = 0; k < 3; k++) for (i = 0; i < n; i++) if (!strcmp(e[i].extensionName, need[k])) { found++; break; }
    free(e);
    if (found < 3) return 0;
    f.pNext = &f2, f2.pNext = &fa, fa.pNext = &fr, vkGetPhysicalDeviceFeatures2(d, &f);
    return fa.accelerationStructure && fr.rayQuery && f2.bufferDeviceAddress && f2.shaderSampledImageArrayNonUniformIndexing;
}

int draw_init(void *window, int w, int h, char *why, int nwhy)
{
#ifdef _WIN32
    SDL_SharedObject *lib = SDL_LoadObject("vulkan-1.dll");
#else
    SDL_SharedObject *lib = SDL_LoadObject("libvulkan.so.1");
#endif
    uint32_t version = 0, n = 0, i, family; int best = 0, k; VkPhysicalDevice d[16]; const char *const *ext = NULL; const char *show[4]; uint32_t nshow = 0; const float one = 1;
    static const uint32_t white = ~0u; wr2_picture p = {0};
    g_w = w, g_h = h;
    if (!lib || !(vkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)SDL_LoadFunction(lib, "vkGetInstanceProcAddr"))) return fail(why, nwhy, "no driver for Vulkan found");
    vkCreateInstance = (PFN_vkCreateInstance)vkGetInstanceProcAddr(NULL, "vkCreateInstance"), vkEnumerateInstanceVersion = (PFN_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(NULL, "vkEnumerateInstanceVersion");
    if (!vkCreateInstance || !vkEnumerateInstanceVersion || vkEnumerateInstanceVersion(&version) || version < VK_API_VERSION_1_3) return fail(why, nwhy, "Vulkan 1.3 is needed; a newer graphics driver may help");
    {
        NEW(VkApplicationInfo, a, VK_STRUCTURE_TYPE_APPLICATION_INFO); NEW(VkInstanceCreateInfo, c, VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO);
        a.pApplicationName = "openWR2CE", a.apiVersion = VK_API_VERSION_1_3;
        if (window && !(ext = SDL_Vulkan_GetInstanceExtensions(&n))) return fail(why, nwhy, SDL_GetError());
        c.pApplicationInfo = &a, c.enabledExtensionCount = n, c.ppEnabledExtensionNames = ext;
        if (vkCreateInstance(&c, NULL, &g_vk)) return fail(why, nwhy, "Vulkan does not start");
    }
#define LOAD_I(f) if (!(f = (PFN_##f)vkGetInstanceProcAddr(g_vk, #f))) return fail(why, nwhy, "the Vulkan driver lacks " #f);
#define LOAD_D(f) if (!(f = (PFN_##f)vkGetDeviceProcAddr(g_dev, #f))) return fail(why, nwhy, "the Vulkan driver lacks " #f);
    INSTANCE_CALLS(LOAD_I)
    if (window) { SURFACE_CALLS(LOAD_I) if (!SDL_Vulkan_CreateSurface(window, g_vk, NULL, &g_surface)) return fail(why, nwhy, SDL_GetError()); }
    n = COUNT(d);
    if (vkEnumeratePhysicalDevices(g_vk, &n, d) < 0) n = 0;
    for (i = 0; i < n; i++) if ((k = rate(d[i], &family)) > best) best = k, g_gpu = d[i], g_family = family;
    if (!best) return fail(why, nwhy, "no graphics card with Vulkan 1.3 found; a newer driver may help");
    vkGetPhysicalDeviceProperties(g_gpu, &g_prop), vkGetPhysicalDeviceMemoryProperties(g_gpu, &g_memory), g_rays = can_trace(g_gpu);
    {
        NEW(VkPhysicalDeviceVulkan13Features, f3, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES); NEW(VkPhysicalDeviceVulkan12Features, f2, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES);
        NEW(VkPhysicalDeviceVulkan11Features, f1, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES); NEW(VkDeviceQueueCreateInfo, q, VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO); NEW(VkDeviceCreateInfo, c, VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO); VkPhysicalDeviceFeatures f = {0};
        NEW(VkPhysicalDeviceAccelerationStructureFeaturesKHR, fa, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR); NEW(VkPhysicalDeviceRayQueryFeaturesKHR, fr, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR);
        {   /* the lit windows look into pictures by number, with rays or without */
            NEW(VkPhysicalDeviceVulkan12Features, has, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES); NEW(VkPhysicalDeviceFeatures2, all, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2);
            all.pNext = &has, vkGetPhysicalDeviceFeatures2(g_gpu, &all), f2.shaderSampledImageArrayNonUniformIndexing = has.shaderSampledImageArrayNonUniformIndexing;
        }
        if (window) show[nshow++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
        if (g_rays) show[nshow++] = VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, show[nshow++] = VK_KHR_RAY_QUERY_EXTENSION_NAME, show[nshow++] = VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME, f3.pNext = &fa, fa.pNext = &fr, fa.accelerationStructure = fr.rayQuery = f2.bufferDeviceAddress = VK_TRUE;
        f3.dynamicRendering = f3.synchronization2 = f3.shaderDemoteToHelperInvocation = VK_TRUE, f1.pNext = &f2, f1.multiview = VK_TRUE, f2.pNext = &f3, f2.runtimeDescriptorArray = f2.descriptorBindingPartiallyBound = VK_TRUE, f.samplerAnisotropy = f.textureCompressionBC = f.shaderSampledImageArrayDynamicIndexing = f.shaderStorageImageArrayDynamicIndexing = VK_TRUE;
        q.queueFamilyIndex = g_family, q.queueCount = 1, q.pQueuePriorities = &one, c.pNext = &f1, c.queueCreateInfoCount = 1, c.pQueueCreateInfos = &q, c.pEnabledFeatures = &f, c.enabledExtensionCount = nshow, c.ppEnabledExtensionNames = show;
        if (vkCreateDevice(g_gpu, &c, NULL, &g_dev)) return fail(why, nwhy, "the graphics card does not start");
    }
    DEVICE_CALLS(LOAD_D)
    if (window) { SHOW_CALLS(LOAD_D) }
    if (g_rays) { RAY_CALLS(LOAD_D) }
    vkGetDeviceQueue(g_dev, g_family, 0, &g_queue);
    {
        VkDescriptorSetLayoutBinding b[4] = {{0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1}, {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}, {2, VK_DESCRIPTOR_TYPE_SAMPLER, 1}, {3, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, PICTURES + FINE}};
        VkDescriptorBindingFlags bf[4] = {0, 0, 0, VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT}; VkDescriptorPoolSize size[4]; VkDescriptorSetLayout l[2]; VkPushConstantRange push = {STAGES, 0, 16}; VkDescriptorSet set[2];
        NEW(VkDescriptorSetLayoutBindingFlagsCreateInfo, fl, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO); NEW(VkDescriptorSetLayoutCreateInfo, c, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO); NEW(VkPipelineLayoutCreateInfo, pl, VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        NEW(VkDescriptorPoolCreateInfo, dp, VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO); NEW(VkDescriptorSetAllocateInfo, da, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO); NEW(VkSamplerCreateInfo, sm, VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO);
        for (k = 0; k < 4; k++) b[k].stageFlags = STAGES, size[k].type = b[k].descriptorType, size[k].descriptorCount = 2 * b[k].descriptorCount;
        fl.bindingCount = 4, fl.pBindingFlags = bf, c.pNext = &fl, c.bindingCount = 4, c.pBindings = b;
        if (vkCreateDescriptorSetLayout(g_dev, &c, NULL, &g_set)) return fail(why, nwhy, "the graphics card refuses the array of pictures");
        pl.setLayoutCount = 1, pl.pSetLayouts = &g_set, pl.pushConstantRangeCount = 1, pl.pPushConstantRanges = &push, dp.maxSets = 2, dp.poolSizeCount = 4, dp.pPoolSizes = size, l[0] = l[1] = g_set;
        sm.magFilter = sm.minFilter = VK_FILTER_LINEAR, sm.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR, sm.anisotropyEnable = VK_TRUE, sm.maxAnisotropy = SDL_min(16.f, g_prop.limits.maxSamplerAnisotropy), sm.maxLod = VK_LOD_CLAMP_NONE;
        if (vkCreatePipelineLayout(g_dev, &pl, NULL, &g_layout) || vkCreateDescriptorPool(g_dev, &dp, NULL, &g_pool) || (g_how = sm, vkCreateSampler(g_dev, &sm, NULL, &g_smp))) return fail(why, nwhy, "the graphics card refuses a part of the drawing");
        da.descriptorPool = g_pool, da.descriptorSetCount = 2, da.pSetLayouts = l;
        if (vkAllocateDescriptorSets(g_dev, &da, set)) return fail(why, nwhy, "the graphics card refuses the array of pictures");
        g_frames[0].set = set[0], g_frames[1].set = set[1];
    }
    if (!modern_layout() || !flat_layout()) return fail(why, nwhy, "the graphics card refuses a part of the modern look");
    for (k = 0; k < 3; k++) {
        VkCommandPool pool; VkCommandBuffer cb; VkFence done; NEW(VkCommandPoolCreateInfo, c, VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO); NEW(VkCommandBufferAllocateInfo, a, VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO);
        NEW(VkFenceCreateInfo, f, VK_STRUCTURE_TYPE_FENCE_CREATE_INFO); NEW(VkSemaphoreCreateInfo, s, VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO);
        c.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, c.queueFamilyIndex = g_family, a.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, a.commandBufferCount = 1, f.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        if (vkCreateCommandPool(g_dev, &c, NULL, &pool)) return fail(why, nwhy, "out of memory");
        a.commandPool = pool;
        if (vkAllocateCommandBuffers(g_dev, &a, &cb) || vkCreateFence(g_dev, &f, NULL, &done)) return fail(why, nwhy, "out of memory");
        if (k == 2) g_up_pool = pool, g_up = cb, g_up_done = done;
        else { g_frames[k].pool = pool, g_frames[k].c = cb, g_frames[k].done = done, g_frames[k].data = make_buffer(sizeof(frame_data), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, 1); if (vkCreateSemaphore(g_dev, &s, NULL, &g_frames[k].got) || !g_frames[k].data.b) return fail(why, nwhy, "out of memory"); }
    }
    { NEW(VkQueryPoolCreateInfo, q, VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO); q.queryType = VK_QUERY_TYPE_TIMESTAMP, q.queryCount = 4; if (g_prop.limits.timestampComputeAndGraphics) vkCreateQueryPool(g_dev, &q, NULL, &g_query); }
    g_stage = make_buffer(STAGE, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1), g_pic = calloc(PICTURES + FINE, sizeof *g_pic);
    p.w = p.h = p.levels = 1, p.kind = 4, p.data[0] = (uint8_t *)&white, p.size[0] = 4;
    if (!g_stage.b || !g_pic || (add_picture(&p), g_npic != 1)) return fail(why, nwhy, "out of memory");
    for (k = 0; k < KEPT; k++) g_fpic[k] = g_pic[0];
    /* the cars' shapes are the second picture of the scenery's */
    if (!make_target2(&g_casts, 4 * TILE, 2 * TILE, 1, 1, VK_FORMAT_D32_SFLOAT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_DEPTH_BIT) || !up_room(16)) return fail(why, nwhy, "out of memory");
    barrier(g_up, g_casts.i, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 0, 0, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT);
    g_castpic = g_npic, g_pic[g_npic].imageView = g_casts.v, g_pic[g_npic].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, g_pic[FINE + g_npic] = g_pic[g_npic], g_npic++;
    g_nfpic = KEPT;
    if (!pipelines() || !targets()) return fail(why, nwhy, "the graphics card refuses a part of the drawing");
    return 1;
}
const char *draw_card(void) { return g_prop.deviceName; }
int draw_can_trace(void) { return g_rays; }
void draw_resize(int w, int h)
{
    if (!g_surface || w < 8 || h < 8 || (w == g_w && h == g_h)) return;
    g_w = w, g_h = h, vkDeviceWaitIdle(g_dev);
    if (!targets()) g_lost = 1;
    if (g_swap) swapchain();
}

/* ---- scenery */
static const wr2_part *g_parts; static const wr2_material *g_smat;
static uint8_t g_lake[65536 / 32];                       /* bit per material: water of N.I.C.E. 2, a picture on the ground there; as the original's its cars drive on the bottom */
static int lake(int mat) { return mat >= 0 && mat < (int)sizeof g_lake * 8 && g_lake[mat >> 3] >> (mat & 7) & 1; }
static int g_seamat = -1, g_river;                                 /* the water of n2sea.h, a material behind those of the scenery */
static int g_lensmat = 1 << 30;                          /* the glass of lamps, night_lens: NIGHT_LENSES materials behind that */
static int mode_of(int mat) { return mat >= g_lensmat ? 32 : mat == g_seamat ? 224 : g_smat[mat].mode & 0xf0; }
static int class_as_is(int mat) { int m = mode_of(mat); return m == 224 || m == 240 ? 2 : m == 208; }           /* the original look: painted water is ground there */
static int class_of(int mat) { int m = mode_of(mat); return m == 224 || lake(mat) || m == 240 ? 2 : m == 208; }                 /* solid, with holes, seen through */
static int by_material(const void *a, const void *b)
{
    const wr2_part *p = &g_parts[*(const int *)a], *q = &g_parts[*(const int *)b]; int w = class_of(p->mat) - class_of(q->mat);
    return w ? w : p->mat != q->mat ? p->mat - q->mat : p->poly - q->poly;
}
static void *grow(void *p, int *room, int need, size_t size)
{
    if (need <= *room) return p;
    *room = SDL_max(need, *room * 2);
    if (!(p = realloc(p, *room * size))) fprintf(stderr, "out of memory\n"), exit(1);
    return p;
}

/* ---- rays: the trees of triangles */
static VkDeviceAddress address(VkBuffer b) { NEW(VkBufferDeviceAddressInfo, i, VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO); i.buffer = b; return vkGetBufferDeviceAddress(g_dev, &i); }
static VkDeviceAddress scratch(void) { const VkDeviceAddress a = address(g_rscratch.b); return (a + g_scratch_step - 1) / g_scratch_step * g_scratch_step; }
static void ray_wait(VkCommandBuffer c)                  /* what was built may be read, and the working space used again */
{
    NEW(VkMemoryBarrier2, b, VK_STRUCTURE_TYPE_MEMORY_BARRIER_2); NEW(VkDependencyInfo, d, VK_STRUCTURE_TYPE_DEPENDENCY_INFO);
    b.srcStageMask = b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, b.srcAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR, b.dstAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR, d.memoryBarrierCount = 1, d.pMemoryBarriers = &b, vkCmdPipelineBarrier2(c, &d);
}
static void top_info(VkAccelerationStructureBuildGeometryInfoKHR *b, VkAccelerationStructureGeometryKHR *g, VkDeviceAddress at)
{
    memset(g, 0, sizeof *g), g->sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR, g->geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR, g->geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR, g->geometry.instances.data.deviceAddress = at;
    b->type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, b->flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR, b->geometryCount = 1, b->pGeometries = g;
}
static void stands(const wr2_object *o, const float *eye, float *turn_)          /* its axes; some turn to the eye */
{
    float light[3]; int i;
    if (!eye) { for (i = 0; i < 3; i++) light[i] = o->pos[i] + g_s.sun[i] * 1000; eye = light; }     /* in a shadow they face the sun: the shadow must not wander when one drives by */
    memcpy(turn_, o->m, 9 * sizeof *turn_);
    if (full(o->kind) && (!g_folk[o->kind] || (g_folk[o->kind] == FOLK_COW && g_s.prop[o->kind][0] == 3))) { const float a = o->pos[0] * .37f + o->pos[2] * .61f; memset(turn_, 0, 9 * sizeof *turn_), turn_[4] = 1, turn_[0] = turn_[8] = cosf(a), turn_[2] = sinf(a), turn_[6] = -turn_[2]; }       /* each another way round */
    if (turns(o->kind)) {
        float a = eye[0] - o->pos[0], b = eye[2] - o->pos[2], l = sqrtf(a * a + b * b) + 1e-6f;
        memset(turn_, 0, 9 * sizeof *turn_), turn_[4] = 1, turn_[0] = -b / l, turn_[2] = a / l, turn_[6] = -a / l, turn_[8] = -b / l;
    }
}
static void ray_part_add(uint32_t kind, int first, int base, int mat, int count, int opaque, VkAccelerationStructureGeometryKHR **g, VkAccelerationStructureBuildRangeInfoKHR **r, int *room, int at)
{
    VkAccelerationStructureGeometryKHR *q; VkAccelerationStructureBuildRangeInfoKHR *w; ray_part *p; int two = *room;
    g_rpart = grow(g_rpart, &g_rroom, g_nrparts + 1, sizeof *g_rpart), p = &g_rpart[g_nrparts++], p->kind = kind, p->first = first, p->base = base, p->mat = mat;
    *g = grow(*g, room, at + 1, sizeof **g), *r = grow(*r, &two, at + 1, sizeof **r), q = &(*g)[at], w = &(*r)[at], memset(q, 0, sizeof *q), memset(w, 0, sizeof *w);
    q->sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR, q->geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR, q->flags = opaque ? VK_GEOMETRY_OPAQUE_BIT_KHR : VK_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT_KHR;
    q->geometry.triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR, q->geometry.triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
    /* a car by the address of its first corner: with firstVertex alone the driver took wrong corners */
    if (kind == 2) q->geometry.triangles.vertexStride = sizeof(wr2_mesh_vertex), q->geometry.triangles.vertexData.deviceAddress = address(g_cvert.b) + (VkDeviceAddress)first * sizeof(wr2_mesh_vertex), q->geometry.triangles.maxVertex = count - 1, q->geometry.triangles.indexType = VK_INDEX_TYPE_NONE_KHR;
    else {
        q->geometry.triangles.vertexStride = kind ? sizeof(wr2_mesh_vertex) : sizeof(wr2_vertex), q->geometry.triangles.vertexData.deviceAddress = address(kind ? g_mvert.b : g_vert.b), q->geometry.triangles.maxVertex = 0x7ffffff;
        q->geometry.triangles.indexType = VK_INDEX_TYPE_UINT32, q->geometry.triangles.indexData.deviceAddress = address(kind ? g_mindex.b : g_index.b), w->firstVertex = base, w->primitiveOffset = (uint32_t)first * 4;
    }
    w->primitiveCount = count / 3;
}
static int ray_build(VkCommandBuffer c, ray_tree *t, const VkAccelerationStructureGeometryKHR *g, const VkAccelerationStructureBuildRangeInfoKHR *r, int n, int again)
{
    NEW(VkAccelerationStructureBuildGeometryInfoKHR, b, VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR);
    b.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, b.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR, b.geometryCount = n, b.pGeometries = g;
    if (!again) {
        NEW(VkAccelerationStructureBuildSizesInfoKHR, s, VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR); NEW(VkAccelerationStructureCreateInfoKHR, a, VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR); NEW(VkAccelerationStructureDeviceAddressInfoKHR, d, VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR);
        uint32_t *most = malloc((size_t)n * 4 + 1); int i;
        if (!most) return 0;
        for (i = 0; i < n; i++) most[i] = r[i].primitiveCount;
        vkGetAccelerationStructureBuildSizesKHR(g_dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &b, most, &s), free(most), t->again = s.buildScratchSize;
        if (!(t->store = make_buffer(s.accelerationStructureSize, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, 0)).b) return 0;
        a.buffer = t->store.b, a.size = s.accelerationStructureSize, a.type = b.type;
        if (vkCreateAccelerationStructureKHR(g_dev, &a, NULL, &t->a)) return 0;
        d.accelerationStructure = t->a, t->at = vkGetAccelerationStructureDeviceAddressKHR(g_dev, &d);
        return 1;
    }
    b.dstAccelerationStructure = t->a, b.scratchData.deviceAddress = scratch(), vkCmdBuildAccelerationStructuresKHR(c, 1, &b, &r), ray_wait(c);
    return 1;
}
/* its parts as triangles, from the materials' table on */
static VkAccelerationStructureGeometryKHR *g_rgeo; static VkAccelerationStructureBuildRangeInfoKHR *g_rrange; static int g_rgeos;
static ray_tree *tree_begin(int joint, int mask) { ray_tree *t; g_tree = grow(g_tree, &g_troom, g_ntrees + 1, sizeof *g_tree), t = &g_tree[g_ntrees], memset(t, 0, sizeof *t), t->first = g_nrparts, t->joint = joint, t->mask = mask; return t; }
static void add_to(ray_tree *t, uint32_t kind, int first, int base, int mat, int count, int opaque) { if (count >= 3) ray_part_add(kind, first, base, mat, count, opaque, &g_rgeo, &g_rrange, &g_rgeos, t->nparts++); }
static int tree_end(ray_tree *t) { if (!t->nparts) return 1; if (!ray_build(NULL, t, g_rgeo, g_rrange, t->nparts, 0)) return 0; g_ntrees++; return 1; }
/* again out of the table: at the start, and when a car has a new dent */
static int tree_make(VkCommandBuffer c, ray_tree *t, const int *counts, const uint8_t *opaque)
{
    int i, n = g_nrparts, room = g_rgeos;
    for (i = 0; i < t->nparts; i++) { const ray_part p = g_rpart[t->first + i]; ray_part_add(p.kind, p.first, p.base, p.mat, counts[t->first + i], opaque[t->first + i], &g_rgeo, &g_rrange, &g_rgeos, i); }
    (void)room, g_nrparts = n;                           /* the table itself stays as it is */
    return ray_build(c, t, g_rgeo, g_rrange, t->nparts, 1);
}
static int *g_rcount; static uint8_t *g_ropaque; static int g_rcounts;
static void note(ray_tree *t, int from)                  /* how many corners, and whether they are solid, for tree_make */
{
    int i, a = g_rcounts, b = g_rcounts; g_rcount = grow(g_rcount, &a, g_nrparts, sizeof *g_rcount), g_ropaque = grow(g_ropaque, &b, g_nrparts, 1), g_rcounts = a;
    for (i = from; i < t->nparts; i++) g_rcount[t->first + i] = (int)g_rrange[i].primitiveCount * 3, g_ropaque[t->first + i] = g_rgeo[i].flags == VK_GEOMETRY_OPAQUE_BIT_KHR;
}
static int ray_trees(void)
{
    int i, k, l, j; ray_tree *t; VkDeviceSize most = 0;
    { NEW(VkPhysicalDeviceAccelerationStructurePropertiesKHR, p, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR); NEW(VkPhysicalDeviceProperties2, q, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2); q.pNext = &p, vkGetPhysicalDeviceProperties2(g_gpu, &q), g_scratch_step = SDL_max(p.minAccelerationStructureScratchOffsetAlignment, 1); }
    if (!(g_kind_tree = malloc(2 * (size_t)g_s.nkinds * sizeof *g_kind_tree + 1))) return 0;
    for (j = 0; j < 3; j++) for (k = 0; k < 2; k++) {    /* the ground, then water and what is seen through; what is always there, then what comes and goes */
        for (t = tree_begin(0, k ? CLEAR : SOLID), l = g_ntrees, i = 0; i < g_nrun; i++) if (g_run[i].when == j && (class_of(g_run[i].mat) == 2) == k) add_to(t, 0, g_run[i].first, 0, g_run[i].mat, g_run[i].count, mode_of(g_run[i].mat) != 208 && mode_of(g_run[i].mat) != 240);
        if (note(t, 0), !tree_end(t)) return 0;
        if (g_ntrees > l) g_tree_when[l] = (uint8_t)j;
    }
    g_ground_trees = g_ntrees;
    for (i = 0; i < 2 * g_s.nkinds; i++) {
        const mesh *m = &g_mesh[i]; int best = 99;
        for (g_kind_tree[i] = -1, j = 0; j < m->nparts; j++) if (m->part[j].lod >= 0) best = SDL_min(best, m->part[j].lod);
        for (t = tree_begin(0, SOLID), j = 0; j < m->nparts; j++) if (m->part[j].lod < 0 || m->part[j].lod == best) {
            if (m->part[j].leaves) add_to(t, 1, m->leafy ? m->leafy[j] - 1 : 0, 0, m->mat + j, m->leafy ? 2 * m->part[j].count : 0, 0);
            else add_to(t, 1, m->first + m->part[j].first, m->base, m->mat + j, m->part[j].count, !m->part[j].cut);
        }
        l = g_ntrees;
        if (note(t, 0), !tree_end(t)) return 0;
        if (g_ntrees > l) g_kind_tree[i] = l;
    }
    for (i = 0; i < g_nmodels; i++) for (g_model_tree[i][0] = g_ntrees, l = 0; l <= CAR_JOINTS; l++) for (k = 0; k < 2; k++) {
        const model *m = &g_model[i];
        for (t = tree_begin(l, k ? CLEAR : SOLID), j = 0; j < m->nparts; j++) if (m->part[j].joint == l && (m->part[j].clear > 0) == k) add_to(t, 2, m->first + m->part[j].first, 0, m->mat + j, m->part[j].count, !m->part[j].cut);
        if (note(t, 0), !tree_end(t)) return 0;
        g_model_tree[i][1] = g_ntrees - g_model_tree[i][0];
    }
    g_rmost = 2 * g_s.nobjs + 6 + 4 * THINGS;
    {   /* the tree of trees */
        NEW(VkAccelerationStructureBuildSizesInfoKHR, s, VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR); NEW(VkAccelerationStructureCreateInfoKHR, a, VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR); VkAccelerationStructureGeometryKHR g; NEW(VkAccelerationStructureBuildGeometryInfoKHR, b, VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR); const uint32_t n = g_rmost;
        top_info(&b, &g, 0), vkGetAccelerationStructureBuildSizesKHR(g_dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &b, &n, &s);
        if (!(g_top_store = make_buffer(s.accelerationStructureSize, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, 0)).b) return 0;
        a.buffer = g_top_store.b, a.size = s.accelerationStructureSize, a.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
        if (vkCreateAccelerationStructureKHR(g_dev, &a, NULL, &g_top)) return 0;
        most = s.buildScratchSize;
    }
    for (i = 0; i < g_ntrees; i++) most = SDL_max(most, g_tree[i].again);
    if (!(g_rscratch = make_buffer(most + g_scratch_step, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, 0)).b) return 0;
    for (i = 0; i < 2; i++) if (!(g_frames[i].rays = make_buffer((VkDeviceSize)g_rmost * sizeof(VkAccelerationStructureInstanceKHR), VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, 1)).b) return 0;
    if (!(g_rparts = upload(g_rpart, (size_t)g_nrparts * sizeof *g_rpart, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)).b || !up_send() || !up_room(16)) return 0;
    for (i = 0; i < g_ntrees; i++) tree_make(g_up, &g_tree[i], g_rcount, g_ropaque);
    return up_send();
}
/* where everything stands now. Trees lean with the wind as a whole, not bent as they are drawn */
static float gust(const frame_data *f, float x, float z)
{
    const float along = x * f->wind[0] + z * f->wind[1] - f->wind[3], across = z * f->wind[0] - x * f->wind[1], g = .5f + .32f * sinf(along * .010471976f + sinf(across * .006f) * 1.5f) + .22f * sinf(along * .02356194f + across * .013f + 1.3f);
    return SDL_clamp(g, 0.f, 1.f);
}
static void top_put(VkAccelerationStructureInstanceKHR *o, const float m[3][4], const ray_tree *t) { memcpy(o->transform.matrix, m, 48), o->instanceCustomIndex = t->first, o->mask = t->mask & SOLID ? t->mask | SHADES : t->mask, o->instanceShaderBindingTableRecordOffset = 0, o->flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR, o->accelerationStructureReference = t->at; }
static void ray_scene(VkCommandBuffer c, const frame_data *f)
{
    VkAccelerationStructureInstanceKHR *o = (VkAccelerationStructureInstanceKHR *)g_f->rays.map; static const float one[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}; int i, k, r, n = 0;
    for (i = 0; i < g_nmodels; i++) if (g_dented[i]) for (g_dented[i] = 0, k = 0; k < g_model_tree[i][1]; k++) { if (!k) ray_wait(c); tree_make(c, &g_tree[g_model_tree[i][0] + k], g_rcount, g_ropaque); }
    for (i = 0; i < g_ground_trees; i++) if (is_there(g_tree_when[i])) top_put(&o[n++], one, &g_tree[i]);
    for (i = 0; i < g_s.nobjs; i++) {
        const wr2_object *b = &g_s.obj[i]; const mesh *e; float m[3][4]; float turn_[9]; int tree_, way;
        if (b->kind < 0 || b->kind >= g_s.nkinds || (tree_ = g_kind_tree[full(b->kind) ? g_s.nkinds + b->kind : b->kind]) < 0) continue;
        e = shape(b->kind);
        for (way = 0; way < 1 + turns(b->kind); way++) {      /* a flat plant twice: as it is seen, and as it throws its shadow */
        stands(b, way ? NULL : f->eye, turn_);
        for (k = 0; k < 3; k++) { for (r = 0; r < 3; r++) m[k][r] = turn_[3 * r + k] * b->size; m[k][3] = b->pos[k]; }
        if (e->bends && f->look & LOOK_WIND) {
            const float h = e->high * b->size * .75f, q = SDL_min(f->wind[2] * (.2f + gust(f, b->pos[0], b->pos[2]) + .18f * sinf(f->right[3] * 2.1f + b->pos[0] * .1f)) * .0011f * h, .25f);
            for (r = 0; r < 3; r++) m[0][r] += f->wind[0] * q * m[1][r], m[2][r] += f->wind[1] * q * m[1][r];
        }
        top_put(&o[n++], m, &g_tree[tree_]);
        if (turns(b->kind)) o[n - 1].mask = way ? SHADES : SOLID;
        }
    }
    for (i = 0; i < g_nthings; i++) {
        const draw_thing *t = &g_thing[i];
        if (t->model < 0 || t->model >= g_nmodels || t->sign || !(t->at[0][0] * t->at[0][0] + t->at[0][1] * t->at[0][1] + t->at[0][2] * t->at[0][2] > 1e-6f)) continue;
        for (k = 0; k < g_model_tree[t->model][1] && n < g_rmost; k++) {
            const ray_tree *w = &g_tree[g_model_tree[t->model][0] + k];
            if ((!t->only || w->joint == t->only) && !(w->joint && t->without >> (w->joint - 1) & 1)) top_put(&o[n++], t->at, w);
        }
    }
    {
        NEW(VkAccelerationStructureBuildGeometryInfoKHR, b, VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR); VkAccelerationStructureGeometryKHR g; VkAccelerationStructureBuildRangeInfoKHR w = {0}; const VkAccelerationStructureBuildRangeInfoKHR *pw = &w;
        top_info(&b, &g, address(g_f->rays.b)), b.dstAccelerationStructure = g_top, b.scratchData.deviceAddress = scratch(), w.primitiveCount = n;
        ray_wait(c), vkCmdBuildAccelerationStructuresKHR(c, 1, &b, &pw), ray_wait(c);
    }
}

/* the sea ends where the map ends, but ships sail beyond that and one sees the end from the shore: it goes on for 6 km. Triangles, with the number of the material in uv; to be freed */
#define BEYOND 60000.f
static wr2_vertex *sea_beyond(const wr2_scenery *s, int *count)
{
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}; wr2_vertex *v = NULL; int i, j, k, e, n = 0, room = 0, rim;
    for (*count = 0, i = 0; i < s->nverts; i++) for (k = 0; k < 2; k++) { const float p = s->vert[i].pos[2 * k]; if (p < lo[k]) lo[k] = p; if (p > hi[k]) hi[k] = p; }
    for (i = 0; i < s->nparts; i++) if ((s->mat[s->part[i].mat].mode & 0xf0) == 224) for (j = s->part[i].poly; j < s->part[i].poly + s->part[i].npoly && j < s->npolys; j++) for (e = 0; e < 3; e++) {
        const wr2_vertex *a = &s->vert[s->index[3 * j + e]], *b = &s->vert[s->index[3 * j + (e + 1) % 3]];
        for (rim = 0; rim < 4; rim++) {                  /* an edge that lies on this side of the map */
            const int axis = 2 * (rim & 1), other = 2 - axis; const float at = rim & 2 ? hi[rim & 1] : lo[rim & 1], to = at + (rim & 2 ? BEYOND : -BEYOND); wr2_vertex q[4]; static const int as[6] = {0, 1, 2, 0, 2, 3};
            if (fabsf(a->pos[axis] - at) > 1 || fabsf(b->pos[axis] - at) > 1 || fabsf(a->pos[other] - b->pos[other]) < 1 || fabsf(a->pos[1] - b->pos[1]) > 1) continue;
            q[0] = *a, q[1] = *b, q[2] = *b, q[3] = *a, q[2].pos[axis] = q[3].pos[axis] = to;
            for (k = 0; k < 2; k++) {                    /* at a corner of the map it opens, so that both sides meet */
                const float c = q[k].pos[other], m = fabsf(c - lo[1 - (rim & 1)]) < 1 ? -BEYOND : fabsf(c - hi[1 - (rim & 1)]) < 1 ? BEYOND : 0;
                q[3 - k].pos[other] += m;
            }
            if (n + 6 > room) { wr2_vertex *w = realloc(v, (size_t)(room = 2 * room + 384) * sizeof *v); if (!w) { free(v); return NULL; } v = w; }
            for (k = 0; k < 6; k++) v[n] = q[as[k]], v[n].uv[0] = (float)s->part[i].mat, v[n++].uv[1] = 0;
        }
    }
    *count = n;
    return v;
}
/* World Racing 2 paints surf and turquoise water onto the bottom of its seas (pictures wellen, wasser1 ..): says which layers those are, and how high the sea stands */
static int painted_sea(const wr2_scenery *s, int t) { return t < s->ntex && (!SDL_strcasecmp(s->tex[t], "wellen") || !SDL_strcasecmp(s->tex[t], "See") || (!SDL_strncasecmp(s->tex[t], "wasser", 6) && SDL_strlen(s->tex[t]) == 7 && SDL_isdigit((unsigned char)s->tex[t][6]))); }
static void shores(const wr2_scenery *s, material *mat)
{
    int i, j, sand = -1, most = 0; float sea = 0; int there = 0;
    if (s->game) return;
    for (i = 0; i < s->nmats; i++) {                     /* the sand that most of the surf is painted on */
        const uint16_t *t = s->mat[i].tex; int n = 0;
        if (mat[i].mode || mat[i].damp || t[0] >= s->ntex || t[1] >= s->ntex || SDL_strncasecmp(s->tex[t[0]], "Sand", 4) || SDL_strcasecmp(s->tex[t[1]], "wellen")) continue;
        for (j = 0; j < s->nparts; j++) if (s->part[j].mat == i) n += s->part[j].npoly;
        if (n > most) most = n, sand = i;
    }
    if (sand < 0) return;
    for (i = 0; i < s->nmats; i++) if (mat[i].mode == 224 && s->mat[i].tex[1] < s->ntex && !SDL_strcasecmp(s->tex[s->mat[i].tex[1]], "wellen"))
        for (j = 0; j < s->nparts && !there; j++) if (s->part[j].mat == i && s->part[j].npoly > 0) sea = s->vert[s->index[3 * s->part[j].poly]].pos[1], there = 1;
    for (i = 0; there && i < s->nmats; i++) {
        const uint16_t *t = s->mat[i].tex; int what = 0;
        if (mat[i].mode && mat[i].mode != 224) continue;
        mat[i].diffuse[0] = sea, mat[i].diffuse[1] = 1, mat[i].diffuse[2] = (float)mat[sand].tex[0], mat[i].diffuse[3] = SDL_sqrtf(mat[sand].layer[0][0] * mat[sand].layer[0][0] + mat[sand].layer[0][1] * mat[sand].layer[0][1] + mat[sand].layer[0][2] * mat[sand].layer[0][2]);
        if (mat[i].mode) continue;
        if (painted_sea(s, t[0])) what |= 4;
        if (painted_sea(s, t[1])) what |= 8;
        mat[i].damp += what;
    }
}
/* Ours: the finished picture of each place of N.I.C.E. 1 by day a little like a film's: what is added to the dark and to the bright, contrast, more or less colour, and how much of it all "a little" and "more" are */
static const struct { const char *place; float low[3], high[3], contrast, colour, much[2]; } FILTER[] = {
    {"Egypt", {0, .004f, .018f}, {.040f, .014f, -.040f}, .16f, .02f, {1.6f, 2.6f}}, {"Cactus", {.004f, -.002f, .012f}, {.038f, .008f, -.030f}, .20f, 0, {1.6f, 2.6f}},
    {"Maya", {-.004f, .002f, .010f}, {.022f, .012f, -.018f}, .18f, 0, {1.6f, 2.8f}}, {"Greece", {-.006f, 0, .022f}, {.022f, .012f, -.012f}, .20f, .04f, {1.6f, 2.8f}},
    {"Malta", {-.004f, .002f, .018f}, {.030f, .016f, -.022f}, .18f, .02f, {1.6f, 2.8f}}, {"China", {0, .004f, .012f}, {.014f, .010f, -.008f}, .10f, -.08f, {1.8f, 3.2f}},
    {"Chicago", {-.010f, .002f, .016f}, {.030f, .014f, -.020f}, .20f, -.06f, {1.6f, 2.6f}}, {"Moscow", {-.012f, 0, .024f}, {.006f, .002f, .004f}, .20f, -.10f, {1.8f, 3.0f}},
    {"SciFi", {-.010f, .003f, .022f}, {.018f, .006f, -.014f}, .12f, -.08f, {1.6f, 2.8f}}, {"Swiss", {-.010f, .002f, .022f}, {.002f, .004f, .010f}, .18f, .02f, {1.8f, 3.2f}},
    {"Arctic", {-.012f, .002f, .022f}, {-.014f, .004f, .022f}, .20f, -.04f, {1.8f, 3.2f}}, {"Scotland", {-.012f, .006f, .026f}, {.006f, .008f, -.006f}, .14f, -.12f, {2.6f, 3.6f}}};
static int lens_in(const wr2_scenery *s, const wr2_part *p, int which) { int k; for (k = p->poly; k < p->poly + p->npoly; k++) if (night_lens(s, p->mat, s->index + 3 * k) == which) return 1; return 0; }
static void (*g_told)(float); void draw_told(void (*f)(float)) { g_told = f; }
int draw_scenery(const char *game, const wr2_scenery *s, const wr2_grass *grass, int *missing)
{
    int t_, waves = 0, rest, last_ = 0, nlens = 0, lens_is; uint32_t *lens = NULL /* each: which, and its corners */; n2sea sea; uint32_t *y_;
    char path[400]; int i, k, j, n = 0, nmat = s->nmats + 1 /* the water of n2sea.h */ + NIGHT_LENSES, rmat = 0, nv = 0, rv = 0, nx = 0, rx = 0, *order = malloc((size_t)s->nparts * sizeof *order + 1), *tex = calloc(s->ntex + 1, sizeof *tex);
    uint32_t *x = malloc((size_t)s->npolys * 12 + 1), *mx = NULL; const VkBufferUsageFlags traced = g_rays ? VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR : 0; material *mat = NULL; wr2_mesh_vertex *mv = NULL;
    *missing = 0;
    if (!order || !x || !tex) return 0;
    memset(&sea, 0, sizeof sea), g_folk = calloc(s->nkinds + 1, 1);
    g_s = *s, g_run = calloc(2 * (size_t)s->nmats + 4 + NIGHT_LENSES, sizeof *g_run), g_mesh = calloc(2 * (size_t)s->nkinds + 1, sizeof *g_mesh), g_slot = malloc((size_t)s->nobjs * sizeof *g_slot + 1), g_first = calloc((size_t)(s->nkinds * 4 + 4) * VIEWS, sizeof *g_first);
    if (!g_folk || !g_run || !g_mesh || !g_slot || !g_first) return 0;
    /* all triangles of a material together: a few hundred calls for the whole scenery */
    g_parts = s->part, g_smat = s->mat, memset(g_lake, 0, sizeof g_lake);
    for (i = 0; i < s->nmats && s->game == 2; i++) if (i < (int)sizeof g_lake * 8 && s->mat[i].tex[0] < s->ntex && SDL_strcasestr(s->tex[s->mat[i].tex[0]], "caustic")) g_lake[i >> 3] |= (uint8_t)(1 << (i & 7));
    for (i = 0; i < s->nparts; i++) order[i] = i;
    qsort(order, s->nparts, sizeof *order, by_material);
    g_seamat = -1, g_npainted = g_nrock = 0, g_lensmat = s->nmats + 1;
    if (s->game == 2 && !night_nice1(s) && !(lens = malloc((size_t)s->npolys * 16 + 1))) return 0;
    g_river = !n2sea_make(s, &sea) && n2river_make(s, &sea);
    if (g_river) n2valley_add(s, &sea);
    if (sea.nsea) {
        snprintf(path, sizeof path, "%s/Scenarios/Italien/All/Textures/wasserbump.ptx", game);
        if ((waves = picture(path, 0)) && (y_ = realloc(x, (size_t)s->npolys * 12 + ((size_t)sea.nrock + sea.nsea + sea.nwood) * 4 + 1))) x = y_; else n2sea_free(&sea);
    }
    for (rest = i = 0; i <= s->nparts; i++) {
        const wr2_part *p = i < s->nparts ? &s->part[order[i]] : NULL;
        if (!rest && (!p || class_of(p->mat))) {         /* behind all that hides what is behind it: painted water, then the rock that comes with the real one */
            for (k = 1; k <= NIGHT_LENSES; k++) for (j = 0; j < nlens; j++) if ((int)lens[4 * j] == k) {
                if (!g_nrun || g_run[g_nrun - 1].mat != g_lensmat + k - 1) g_run[g_nrun].first = n, g_run[g_nrun].mat = g_lensmat + k - 1, g_run[g_nrun++].count = 0;
                memcpy(x + n, lens + 4 * j + 1, 12), n += 3, g_run[g_nrun - 1].count += 3;
            }
            for (rest = 1, g_nopaque = n, j = 0; j < s->nparts && sea.painted; j++) {
                const wr2_part *q = &s->part[order[j]];
                for (k = q->poly; k < q->poly + q->npoly && k < s->npolys; k++) if (sea.painted[k]) {
                    if (!g_npainted || g_run[g_nrun - 1].mat != q->mat) g_run[g_nrun].first = n, g_run[g_nrun].mat = q->mat, g_run[g_nrun].when = 1, g_run[g_nrun++].count = 0;
                    memcpy(x + n, s->index + 3 * k, 12), n += 3, g_npainted += 3, g_run[g_nrun - 1].count += 3;
                }
            }
            if (sea.nrock) for (g_run[g_nrun].first = n, g_run[g_nrun].mat = sea.mat[0], g_run[g_nrun].when = 2, g_run[g_nrun++].count = g_nrock = sea.nrock, j = 0; j < sea.nrock; j++) x[n++] = (uint32_t)(s->nverts + j);
            last_ = n;
        }
        if (!p) break;
        if (p->poly + p->npoly > s->npolys) continue;
        if (!g_nrun || g_run[g_nrun - 1].mat != p->mat || g_run[g_nrun - 1].when) g_run[g_nrun].first = n, g_run[g_nrun].mat = p->mat, g_run[g_nrun++].count = 0;
        for (k = p->poly; k < p->poly + p->npoly; k++) if (lens && !rest && (lens_is = night_lens(s, p->mat, s->index + 3 * k))) lens[4 * nlens] = lens_is, memcpy(lens + 4 * nlens++ + 1, s->index + 3 * k, 12); else if (!sea.painted || !sea.painted[k]) memcpy(x + n, s->index + 3 * k, 12), n += 3, g_run[g_nrun - 1].count += 3;
        if (class_of(p->mat) == 1) g_nholes = n - last_;
    }
    if (sea.nwood) for (g_run[g_nrun].first = n, g_run[g_nrun].mat = sea.wood, g_run[g_nrun].when = 2, g_run[g_nrun++].count = sea.nwood, j = 0; j < sea.nwood; j++) x[n++] = (uint32_t)(s->nverts + sea.nrock + sea.nsea + j);
    if (sea.nsea) for (g_seamat = s->nmats, g_run[g_nrun].first = n, g_run[g_nrun].mat = g_seamat, g_run[g_nrun].when = 2, g_run[g_nrun++].count = sea.nsea, j = 0; j < sea.nsea; j++) x[n++] = (uint32_t)(s->nverts + sea.nrock + j);
    for (g_low = 1e9f, i = 0; i < s->nverts; i++) g_low = SDL_min(g_low, s->vert[i].pos[1]);
    {
        wr2_vertex *more = NULL; int extra = 0, last = n; uint32_t *y = NULL;
        if (!s->game && (more = sea_beyond(s, &extra)) && (y = realloc(x, ((size_t)n + extra) * 4))) {
            for (x = y, i = 0; i < extra; i += 3) {       /* its material came along in uv */
                const int mat = (int)more[i].uv[0];
                if (!g_nbeyond || g_beyond[g_nbeyond - 1].mat != mat) { if (g_nbeyond == COUNT(g_beyond)) break; g_beyond[g_nbeyond].mat = mat, g_beyond[g_nbeyond].first = n, g_beyond[g_nbeyond++].count = 0; }
                for (k = 0; k < 3; k++) x[n++] = (uint32_t)(s->nverts + i + k);
                g_beyond[g_nbeyond - 1].count += 3;
            }
            if ((y = malloc(((size_t)s->nverts + extra) * sizeof *more))) memcpy(y, s->vert, (size_t)s->nverts * sizeof *more), memcpy((wr2_vertex *)y + s->nverts, more, (size_t)extra * sizeof *more), g_vert = upload(y, ((size_t)s->nverts + extra) * sizeof *more, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | traced), free(y);
        }
        if (sea.vert && (y = malloc(((size_t)s->nverts + sea.nrock + sea.nsea + sea.nwood) * sizeof *s->vert))) memcpy(y, s->vert, (size_t)s->nverts * sizeof *s->vert), memcpy((wr2_vertex *)y + s->nverts, sea.vert, ((size_t)sea.nrock + sea.nsea + sea.nwood) * sizeof *s->vert), g_vert = upload(y, ((size_t)s->nverts + sea.nrock + sea.nsea + sea.nwood) * sizeof *s->vert, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | traced), free(y);
        if (sea.vert && !g_vert.b) return 0;             /* its corners are in the list already */
        n2sea_free(&sea);
        if (!g_vert.b) n = last, g_nbeyond = 0, g_vert = upload(s->vert, s->nverts * sizeof(wr2_vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | traced);
        free(more);
    }
    g_index = upload(x, (size_t)n * 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | traced);
    free(order), free(x), free(lens);
    for (i = 0; i < s->ntex; i++) { wr2_picture p; if (g_told) g_told(.05f + .4f * i / s->ntex); if (!world_picture(s, i, &p) || !(tex[i] = take_picture(p, 1))) ++*missing, fprintf(stderr, "missing texture %s\n", s->tex[i]); }
    mat = grow(mat, &rmat, nmat + s->nskies + 256, sizeof *mat), memset(mat, 0, rmat * sizeof *mat);
    for (i = 0; i < s->nmats; i++) { memcpy(mat[i].layer, s->mat[i].m, sizeof mat[i].layer), mat[i].mode = s->mat[i].mode & 0xf0; for (k = 0; k < 3; k++) mat[i].tex[k] = s->mat[i].tex[k] < s->ntex ? tex[s->mat[i].tex[k]] : 0; k = s->mat[i].tex[0], mat[i].damp = !mat[i].mode && k < s->ntex && !SDL_strcasecmp(s->tex[k], "Sand4"); }
    for (k = 0, i = 0; i < s->nmats; i++) if (lake(i)) {     /* the waves of World Racing 2's water, as large as there */
        if (!k) snprintf(path, sizeof path, "%s/Scenarios/Italien/All/Textures/wasserbump.ptx", game), k = picture(path, 0);
        if (!k) { g_lake[i >> 3] &= (uint8_t)~(1 << (i & 7)); continue; }
        mat[i].damp = 64, mat[i].tex[1] = k, mat[i].layer[0][0] = mat[i].layer[1][2] = 1 / 128.f, mat[i].diffuse[3] = !strncmp(s->tex[s->mat[i].tex[0]], "CAUSTIC~", 8);
    }
    if (g_seamat >= 0) mat[g_seamat].mode = 224, mat[g_seamat].damp = 64, mat[g_seamat].tex[0] = mat[g_seamat].tex[1] = waves, mat[g_seamat].layer[0][0] = mat[g_seamat].layer[1][2] = 1 / 128.f;
    for (i = 0; i < s->nmats && g_river && g_seamat >= 0; i++) if (s->mat[i].tex[0] < s->ntex && !SDL_strcasecmp(s->tex[s->mat[i].tex[0]], "MAUER")) mat[g_seamat].tex[0] = mat[i].tex[0], mat[g_seamat].diffuse[3] = 2, mat[g_seamat].diffuse[0] = SDL_strcasestr(s->name, "egypt") ? 1.f : 0.f, mat[g_seamat].diffuse[1] = SDL_strcasestr(s->name, "austria") ? 1.f : 0.f;      /* its banks; murky or clear; ice cold */
    for (i = 0; i < g_nrun; i++) if (g_run[i].mat >= g_lensmat) {      /* as before, and a picture of what it sheds */
        const int which = g_run[i].mat - g_lensmat + 1; int street; const float *c = night_lens_colour(which, &street); wr2_picture p = {0}; material *q = &mat[g_run[i].mat];
        for (j = 0; j < s->nparts && !(s->part[j].npoly && class_of(s->part[j].mat) == 0 && lens_in(s, &s->part[j], which)); j++) ;
        if (j < s->nparts) *q = mat[s->part[j].mat];
        p.w = p.h = 4, p.levels = 1, p.kind = 4, p.size[0] = 64, q->diffuse[3] = street ? 5.f : 4.f;
        if ((p.data[0] = malloc(64))) { for (k = 0; k < 64; k++) p.data[0][k] = k % 4 == 3 ? 255 : (uint8_t)(255 * powf(c[2 - k % 4], 1 / 2.2f)); if ((k = take_picture(p, 1))) q->tex[2] = k, q->damp = 3; }
    }
    for (i = 0; s->game == 2 && i < s->nmats; i++) if (s->mat[i].tex[0] < s->ntex && s->tex[s->mat[i].tex[0]][0] != '#' && s->surface[s->surface_of[s->mat[i].tex[0]]].marks & 2) mat[i].gain = 2;      /* soft ground: the rain goes into it (wet_at); a ground's gain is used for nothing else */
    shores(s, mat);
    for (i = 0; i < s->nmats; i++) if (mat[i].mode == 112 && s->mat[i].tex[0] < s->ntex) {      /* houses: which window each spot of the picture belongs to */
        wr2_picture p, q; int done = 0;
        for (k = 0; k < i && !done; k++) if (mat[k].mode == 112 && s->mat[k].tex[0] == s->mat[i].tex[0]) mat[i].tex[2] = mat[k].tex[2], done = 1;
        if (done) continue;
        mat[i].tex[2] = 0;
        if (world_picture(s, s->mat[i].tex[0], &p)) { if (night_windows(&p, &q)) mat[i].tex[2] = add_picture(&q), wr2_free_picture(&q); wr2_free_picture(&p); }
    }
    if (night_nice1(s)) for (i = 0; i < s->nmats; i++) {      /* its houses have a second picture for the night; posters and road signs without one stay as by day there */
        const int t = s->mat[i].tex[0]; char name[40]; wr2_mesh_part part = {0}; wr2_picture p;
        if (t < s->ntex && !SDL_strncasecmp(s->tex[t], "N1ROAD", 6)) mat[i].leaves = 1;      /* a road, however steep: ground2_ps */
        if (t >= s->ntex || lake(i) || s->tex[t][0] == '#' || mat[i].leaves) continue;
        for (k = 0; k < i && !(mat[k].damp == 3 && s->mat[k].tex[0] == t); k++) ;
        if (k < i) { mat[i].tex[2] = mat[k].tex[2], mat[i].damp = 3, mat[i].diffuse[3] = mat[k].diffuse[3]; continue; }
        if (night_by_day && night_day_page(s->tex[t])) { wr2_picture lit; snprintf(part.tex, sizeof part.tex, "%s", s->tex[t]); if (world_object_picture(s, &part, &p)) { if (night_day(s->tex[t], &p, &lit) && (k = take_picture(lit, 1))) mat[i].tex[2] = k, mat[i].damp = 3, mat[i].diffuse[3] = (float)night_day_page(s->tex[t]); wr2_free_picture(&p); } continue; }
        snprintf(name, sizeof name, "%.31sN", s->tex[t]), snprintf(part.tex, sizeof part.tex, "%s", name);
        if (world_object_picture(s, &part, &p)) { if ((k = take_picture(p, 1))) mat[i].tex[2] = k, mat[i].damp = 3, mat[i].diffuse[3] = (float)night_city(s->tex[t]); }
        else if (night_city(s->tex[t]) == 2) { wr2_picture lit; snprintf(part.tex, sizeof part.tex, "%s", s->tex[t]); if (world_object_picture(s, &part, &p)) { if (night_tunnel(s->tex[t], &p, &lit) && (k = take_picture(lit, 1))) mat[i].tex[2] = k, mat[i].damp = 3, mat[i].diffuse[3] = 2; wr2_free_picture(&p); } }
        else if (!SDL_strncasecmp(s->tex[t], "werbung", 7) || !SDL_strcasecmp(s->tex[t], "signs")) mat[i].tex[2] = tex[t], mat[i].damp = 3;
    }
    memset(g_heaven, 0, sizeof g_heaven);
    for (g_filter = 0, i = 0; i < COUNT(FILTER) && night_nice1(s); i++) if (SDL_strstr(s->name, FILTER[i].place)) g_filter = i + 1;
    g_nice1 = night_nice1(s), g_horizon = 0, g_mood = !g_nice1 ? 0 : SDL_strstr(s->name, "Scotland") ? 1 : SDL_strstr(s->name, "China") ? 2 : SDL_strstr(s->name, "Egypt") || SDL_strstr(s->name, "Cactus") ? 3 : SDL_strstr(s->name, "Arctic") || SDL_strstr(s->name, "Swiss") ? 4 : 0;
    if (night_by_day == 1) { wr2_mesh_part part = {0}; wr2_picture p, q; snprintf(part.tex, sizeof part.tex, "back"); if (world_object_picture(s, &part, &p)) { if (night_horizon(&p, &q)) g_horizon = take_picture(q, 1); wr2_free_picture(&p); } }
    if (night_nice1(s)) for (i = 0; i < 2; i++) {      /* its two skies by night */
        wr2_mesh_part part = {0}; wr2_picture p; double sum[3] = {0}; int x, n = 0;
        snprintf(part.tex, sizeof part.tex, i ? "backN2" : "backN");
        if (!world_object_picture(s, &part, &p)) continue;
        for (x = p.w * (p.h / 2); x < p.w * (p.h * 3 / 4); x += 7, n++) for (k = 0; k < 3; k++) { const float c = p.data[0][4 * x + 2 - k] / 255.f; sum[k] += c * c; }
        for (k = 0; k < 3; k++) g_heaven[i].haze[k] = n ? (float)(sum[k] / n) : 0;
        g_heaven[i].picture = take_picture(p, 1);
    }
    g_skymat = nmat, nmat += s->nskies;
    for (i = 0; i < s->nskies; i++) snprintf(path, sizeof path, "%s/Clouds/%s.ptx", game, s->sky[i].sky), mat[g_skymat + i].tex[0] = g_skypic[i] = picture(path, 0);
    if (!s->game) for (i = 0; i < s->nskies; i++) {      /* the original look's sky and sun */
        wr2_picture p;
        snprintf(path, sizeof path, "%s/Clouds/%s.ptx", game, s->sky[i].fogtab);
        if (!s->sky[i].fogtab[0] || !wr2_load_picture(path, &p)) { snprintf(path, sizeof path, "%s/stdstuff/rangefogtable.ptx", game); if (!wr2_load_picture(path, &p)) continue; }
        mat[g_skymat + i].tex[1] = take_picture(p, 0);
        snprintf(path, sizeof path, "%s/All/extra/sun1.ptx", s->folder), mat[g_skymat + i].tex[2] = g_nosunpic ? 0 : picture(path, 0);
    }
    for (t_ = 0; t_ < 2 * s->nkinds; t_++) {
        wr2_mesh m; mesh *d = &g_mesh[t_]; int used = 0, own; const int more = t_ >= s->nkinds; wr2_scenery from; i = more ? t_ - s->nkinds : t_;
        if (g_told) g_told(.45f + .4f * t_ / (2 * s->nkinds));
        for (k = 0; k < s->nobjs; k++) used |= s->obj[k].kind == i;
        if (!used) continue;
        own = 0;
        if (more && !(g_folk[i] = (uint8_t)n2folk(game, s, i, &m, &from, &own)) && !n2trees_full(game, s, i, &m, &from)) continue;
        if (!more && !world_object(s, i, &m)) { ++*missing, fprintf(stderr, "missing object %s\n", s->kind[i]); continue; }
        d->part = m.part, d->nparts = m.nverts && m.nindex ? m.nparts : 0, d->base = nv, d->first = nx, d->mat = nmat;
        mv = grow(mv, &rv, nv + m.nverts, sizeof *mv), mx = grow(mx, &rx, nx + m.nindex, sizeof *mx), mat = grow(mat, &rmat, nmat + d->nparts, sizeof *mat);
        memcpy(mv + nv, m.vert, m.nverts * sizeof *mv), memcpy(mx + nx, m.index, m.nindex * sizeof *mx), nv += m.nverts, nx += m.nindex;
        for (k = 0; k < m.nverts; k++) { float *p = m.vert[k].pos, *c = m.vert[k].centre, r = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]) + sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]); d->radius = SDL_max(d->radius, r), d->high = SDL_max(d->high, SDL_max(p[1], c[1])); }
        for (k = 0; k < d->nparts; k++) {
            material *q = &mat[nmat + k]; wr2_mesh_part *p = &m.part[k]; wr2_picture pic_;
            memset(q, 0, sizeof *q), q->leaves = p->leaves, q->cut = p->cut, q->gain = p->lod >= 0 ? 1.7f : 1 /* trees carry no colour of their own */, memcpy(q->diffuse, p->diffuse, 12), q->diffuse[3] = 1, q->damp = more ? !g_folk[i] : s->prop[i][0] == 3 ? (s->game == 2 ? 2 : 5) : s->prop[i][0] == 6 || s->prop[i][0] == 16;       /* here: 1 bends in the wind, 2 a flat plant that turns to the eye, 5 the same of World Racing 2 (its own normals) */
            if (!p->tex[0]) continue;
            for (j = 0; j < k && SDL_strcasecmp(m.part[j].tex, p->tex); j++) ;
            if (j < k) q->tex[0] = mat[nmat + j].tex[0];
            else if (!world_object_picture(more && k >= own ? &from : s, p, &pic_) || !(q->tex[0] = take_picture(pic_, 1))) ++*missing, fprintf(stderr, "missing texture %s of %s\n", p->tex, s->kind[i]);
        }
        for (k = 0; k < d->nparts; k++) if (!SDL_strncasecmp(m.part[k].tex, "rotor", 5) && (!m.part[k].tex[5] || m.part[k].tex[5] == '.')) m.part[k].cut = ROTOR;      /* a disc that turns and is seen through; rays and shadows take it as before */
        d->bends = (more && !g_folk[i]) || s->prop[i][0] == 6 || s->prop[i][0] == 16;
        for (d->leafy = g_rays ? calloc(d->nparts + 1, sizeof *d->leafy) : NULL, k = 0; k < d->nparts; k++) if (m.part[k].leaves) {      /* they turn to whoever looks, a ray finds them standing: each twice, across each other */
            const wr2_mesh_part *p = &m.part[k]; int turn_;
            d->bends = 1;
            if (!d->leafy) continue;
            mv = grow(mv, &rv, nv + 2 * p->count, sizeof *mv), mx = grow(mx, &rx, nx + 2 * p->count, sizeof *mx), d->leafy[k] = nx + 1;
            for (turn_ = 0; turn_ < 2; turn_++) for (j = 0; j < p->count; j++) {
                wr2_mesh_vertex q = m.vert[m.index[p->first + j]]; const float a = q.centre[0] * 1.7f + q.centre[2] * 2.3f + q.centre[1] * .9f + turn_ * 1.5708f, x_ = q.pos[0], z_ = q.pos[2]; float l;
                q.pos[0] = q.centre[0] + cosf(a) * x_ + sinf(a) * z_, q.pos[1] = q.centre[1] + q.pos[1], q.pos[2] = q.centre[2] - sinf(a) * x_ + cosf(a) * z_;
                q.normal[0] = q.centre[0], q.normal[1] = q.centre[1] * .4f + 1, q.normal[2] = q.centre[2], l = sqrtf(q.normal[0] * q.normal[0] + q.normal[1] * q.normal[1] + q.normal[2] * q.normal[2]) + 1e-6f;
                q.normal[0] /= l, q.normal[1] /= l, q.normal[2] /= l, mv[nv] = q, mx[nx++] = nv++;
            }
        }
        nmat += d->nparts, free(m.vert), free(m.index);
    }
    for (i = 0; i < g_nmodels; i++) {                    /* the cars' materials behind the others */
        model *d = &g_model[i];
        d->mat = nmat, mat = grow(mat, &rmat, nmat + d->nparts, sizeof *mat);
        for (k = 0; k < d->nparts; k++) {
            material *q = &mat[nmat++]; const car_part *p = &d->part[k];
            memset(q, 0, sizeof *q), q->mode = p->surface, q->cut = p->cut, q->gain = 1, memcpy(q->diffuse, p->colour, 12), q->diffuse[3] = 1 - p->clear, q->tex[0] = p->picture, q->tex[1] = p->scratch, q->tex[2] = p->dirt, q->damp = (uint32_t)p->glazed;
            q->layer[4][1] = (float)p->special;
            if (p->shader) {      /* the original look's own: ambient, specular, the second specular, diffuse; then picture, paint in it */
                const float *from[4] = {p->ambient, p->specular, p->specular2, p->diffuse}; int j_;
                for (j_ = 0; j_ < 4; j_++) memcpy(q->layer[j_], from[j_], 12);
                q->layer[0][3] = (float)p->shader, q->layer[3][3] = p->fresnel, q->layer[4][0] = (float)p->skin, memcpy(q->layer[5], p->premix, 12);
            }
        }
    }
    for (i = 0; i < g_ncorners; i++) memset(g_corner[i].colour, 0, sizeof g_corner->colour);        /* here: how scratched */
    g_cvert = upload(g_corner, (size_t)g_ncorners * sizeof *g_corner, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | traced), free(g_corner), g_corner = NULL;
    g_mvert = upload(mv, nv * sizeof *mv, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | traced), g_mindex = upload(mx, nx * sizeof *mx, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | traced), g_mats = upload(mat, nmat * sizeof *mat, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    free(mv), free(mx), free(mat), free(tex);
    g_tufts = upload(grass->tuft, (size_t)grass->n * sizeof *grass->tuft, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    g_plantpic = 0, memcpy(g_plant_uv, grass->uv, sizeof g_plant_uv), memcpy(g_plant_size, grass->size, sizeof g_plant_size);
    if (grass->n && grass->tex[0]) snprintf(path, sizeof path, "%s/All/Textures/%s.ptx", s->folder, grass->tex), g_plantpic = picture(path, 0);
    if ((g_cell = malloc((size_t)grass->ncells * sizeof *g_cell + 1)) && (g_ncells = grass->ncells) > 0) memcpy(g_cell, grass->cell, (size_t)grass->ncells * sizeof *g_cell);
    if (g_told) g_told(.87f);
    make_finer();
    if (g_told) g_told(.95f), vkDeviceWaitIdle(g_dev);   /* the sets are written anew below: no picture may still use them */
    if (!up_send() || !g_vert.b || !g_index.b || !g_mvert.b || !g_mindex.b || !g_mats.b || !g_tufts.b || !g_cell || !g_cvert.b) return 0;
    for (i = 0; i < 2; i++) {
        frame *f = &g_frames[i]; VkDescriptorBufferInfo b[2] = {{f->data.b, 0, VK_WHOLE_SIZE}, {g_mats.b, 0, VK_WHOLE_SIZE}}; VkDescriptorImageInfo smp = {g_smp}; VkWriteDescriptorSet w[5]; g_bias = 0;
        if (!(f->inst = make_buffer((size_t)(s->nobjs * VIEWS + 2 * THINGS) * sizeof(instance), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, 1)).b) return 0;
        memset(w, 0, sizeof w);
        for (k = 0; k < 4; k++) w[k].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, w[k].dstSet = f->set, w[k].dstBinding = k, w[k].descriptorCount = k == 3 ? g_npic : 1;
        w[4] = w[3], w[4].dstArrayElement = FINE;
        w[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, w[0].pBufferInfo = &b[0], w[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, w[1].pBufferInfo = &b[1];
        w[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, w[2].pImageInfo = &smp, w[3].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, w[3].pImageInfo = g_pic, w[4].descriptorType = w[3].descriptorType, w[4].pImageInfo = g_pic + FINE;
        vkUpdateDescriptorSets(g_dev, 5, w, 0, NULL);
    }
    return !g_rays || ray_trees();
}

int draw_texture(const wr2_picture *p) { return add_picture(p); }
int draw_model(const car_mesh *m, const int *pictures)
{
    model *d = &g_model[g_nmodels]; wr2_mesh_vertex *v; int i;
    if (g_nmodels == COUNT(g_model) || !(v = realloc(g_corner, (size_t)(g_ncorners + m->nverts + 1) * sizeof *v))) return -1;
    g_corner = v;
    if (!(d->part = malloc((size_t)m->nparts * sizeof *d->part + 1))) return -1;
    memcpy(v + g_ncorners, m->vert, (size_t)m->nverts * sizeof *v), memcpy(d->part, m->part, (size_t)m->nparts * sizeof *d->part);
    for (i = 0; i < m->nparts; i++) d->part[i].picture = m->part[i].picture < 0 ? 0 : pictures[m->part[i].picture], d->part[i].skin = m->part[i].skin ? pictures[m->part[i].skin - 1] : 0, d->part[i].special = m->part[i].special ? pictures[m->part[i].special - 1] : 0, d->part[i].scratch = m->part[i].scratch ? pictures[m->part[i].scratch - 1] : 0, d->part[i].dirt = m->part[i].dirt ? pictures[m->part[i].dirt - 1] : 0;
    for (i = 0; i < m->nverts * 3; i++) { const float x = m->vert[i / 3].pos[i % 3]; if (i < 3 || x < d->lo[i % 3]) d->lo[i % 3] = x; if (i < 3 || x > d->hi[i % 3]) d->hi[i % 3] = x; }
    d->next = NULL, d->first = g_ncorners, d->count = m->nverts, d->nparts = m->nparts, g_ncorners += m->nverts;
    return g_nmodels++;
}
void draw_shape(int model, const wr2_mesh_vertex *v) { if (model >= 0 && model < g_nmodels) g_model[model].next = v; }
/* what has changed goes over at the start of a frame; what does not fit waits for the next one */
static void new_shapes(VkCommandBuffer c)
{
    NEW(VkBufferMemoryBarrier2, b, VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2); NEW(VkDependencyInfo, d, VK_STRUCTURE_TYPE_DEPENDENCY_INFO); VkDeviceSize used = 0, most = 8 << 20, size; int i, any = 0;
    for (i = 0; i < g_nmodels; i++) any |= g_model[i].next != NULL, most = SDL_max(most, (VkDeviceSize)g_model[i].count * sizeof *g_corner);
    if (!any || (!g_f->shape.b && !(g_f->shape = make_buffer(most, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1)).b)) return;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, b.buffer = g_cvert.b, b.size = VK_WHOLE_SIZE, d.bufferMemoryBarrierCount = 1, d.pBufferMemoryBarriers = &b;
    b.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, b.dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT, b.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT, vkCmdPipelineBarrier2(c, &d);
    for (i = 0; i < g_nmodels; i++) if (g_model[i].next && used + (size = (VkDeviceSize)g_model[i].count * sizeof *g_corner) <= most) {
        VkBufferCopy r; r.srcOffset = used, r.dstOffset = (VkDeviceSize)g_model[i].first * sizeof *g_corner, r.size = size;
        if (size) memcpy(g_f->shape.map + used, g_model[i].next, size), vkCmdCopyBuffer(c, g_f->shape.b, g_cvert.b, 1, &r);
        used += size, g_model[i].next = NULL, g_dented[i] = 1;
    }
    b.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT, b.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT, b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, b.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT, vkCmdPipelineBarrier2(c, &d);
}
static const lamp *g_lamp; static const lamp_view *g_lamp_view; static int g_nlamps, g_nlamp_views;
void draw_lamps(const lamp *l, int n, const lamp_view *v, int nviews) { g_lamp = l, g_nlamps = SDL_clamp(n, 0, LAMPS), g_lamp_view = v, g_nlamp_views = SDL_clamp(nviews, 0, LAMP_VIEWS); }
void draw_coats(int picture, int no_sun) { g_envpic = picture, g_nosunpic = no_sun; }
static int g_hung = -1, g_in_mirror;
void draw_hang(int id, const float at[3][4]) { int i; for (i = 0; i < g_nthings; i++) if (id && g_thing[i].id == id) memcpy(g_thing[g_hung = i].at, at, sizeof g_thing[i].at); }
void draw_things(const draw_thing *t, int n) { g_hung = -1, g_nthings = SDL_clamp(n, 0, THINGS), memcpy(g_thing, t, (size_t)g_nthings * sizeof *t), g_nblobs = g_ncasts = 0; }
void draw_shadows(const draw_blob *b, int n, int picture, const draw_cast *c, int ncasts)
{
    g_nblobs = SDL_clamp(n, 0, BLOBS), g_ncasts = SDL_clamp(ncasts, 0, DRAW_CASTS), g_blobpic = picture;
    if (g_nblobs) memcpy(g_blob, b, (size_t)g_nblobs * sizeof *b);
    if (g_ncasts) memcpy(g_cast, c, (size_t)g_ncasts * sizeof *c);
}
void draw_box(int model, float lo[3], float hi[3])
{
    int k;
    for (k = 0; k < 3; k++) lo[k] = model >= 0 && model < g_nmodels ? g_model[model].lo[k] : 0, hi[k] = model >= 0 && model < g_nmodels ? g_model[model].hi[k] : 0;
}

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static plane through(const float *p, const float *n) { plane r; float l = sqrtf(dot(n, n)); int i; for (i = 0; i < 3; i++) r.n[i] = n[i] / l; r.d = -dot(r.n, p); return r; }
static int outside(const plane *f, int nf, const float *p, float r) { int i; for (i = 0; i < nf; i++) if (dot(f[i].n, p) + f[i].d < -r) return 1; return 0; }
static void sight(const draw_view *v, float tan_x, plane f[5])
{
    float n[3]; int i, k;
    f[0] = through(v->eye, v->fwd);
    for (i = 0; i < 4; i++) { for (k = 0; k < 3; k++) n[k] = (i < 2 ? tan_x : v->tan_y) * v->fwd[k] + (i & 1 ? -1 : 1) * (i < 2 ? v->right[k] : v->up[k]); f[i + 1] = through(v->eye, n); }
}
/* objects inside the planes, sorted by kind and step of detail; first[4 * kind + step] = where they begin in list */
static int gather(const float *eye, int sun, const plane *f, int nf, int *first, instance *list, int n)
{
    int i, k, r, c, count = g_s.nkinds * 4 + 1, start = n;
    memset(first, 0, count * sizeof *first);
    for (i = 0; i < g_s.nobjs; i++) {
        const wr2_object *o = &g_s.obj[i]; float d[3], rad, away;
        g_slot[i] = -1;
        if (o->kind < 0 || o->kind >= g_s.nkinds || !shape(o->kind)->nparts) continue;
        for (k = 0; k < 3; k++) d[k] = o->pos[k] - eye[k];
        rad = shape(o->kind)->radius * o->size, away = sqrtf(dot(d, d));
        if (away > 400 * rad || outside(f, nf, o->pos, rad)) continue;      /* 400: less than two pixels */
        g_slot[i] = 4 * o->kind + (away < 25 * rad ? 0 : away < 80 * rad ? 1 : 2), first[g_slot[i]]++;
    }
    for (k = 0; k < count; k++) i = first[k], first[k] = n, n += i;
    for (i = 0; i < g_s.nobjs; i++) if (g_slot[i] >= 0) {
        const wr2_object *o = &g_s.obj[i]; instance t; float turn[9];
        stands(o, sun ? NULL : eye, turn);
        for (c = 0; c < 3; c++) { for (r = 0; r < 3; r++) t.m[c][r] = turn[3 * r + c] * o->size; t.m[c][3] = o->pos[c]; }
        t.shade = (float)o->shade, list[first[g_slot[i]]++] = t;
    }
    for (k = count - 1; k > 0; k--) first[k] = first[k - 1];
    first[0] = start;
    return n;
}

static void use(VkCommandBuffer c, int pipe, VkBuffer vert, VkBuffer index)
{
    VkBuffer b[2]; VkDeviceSize o[2] = {0}; b[0] = vert, b[1] = g_f->inst.b;
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_pipe[pipe]);
    if (vert) vkCmdBindVertexBuffers(c, 0, 2, b, o), vkCmdBindIndexBuffer(c, index, 0, VK_INDEX_TYPE_UINT32);
}
static void name(VkCommandBuffer c, uint32_t mat) { vkCmdPushConstants(c, g_layout, STAGES, 0, 4, &mat); }

/* the things of N.I.C.E. 2 have a back that is not there: a banner is two faces in one place, each with its own writing. Plants turn to the eye and are wound the other way */
static void one_sided(VkCommandBuffer c, int on) { if (g_s.game == 2 || !on) vkCmdSetCullMode(c, on ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE); }
/* World Racing 2 hides the backs of all things but a few (D3DRS_CULLMODE 3 from the start of each frame): but for its trees: boards, signs, fences and railings are two faces in one plane, one lit and one in the shade, which flickered */

static void solid_sided(VkCommandBuffer c, const wr2_mesh_part *p) { if (!g_s.game) vkCmdSetCullMode(c, p->leaves || p->lod >= 0 || p->cut == ROTOR ? VK_CULL_MODE_NONE : VK_CULL_MODE_FRONT_BIT); }
/* the ground the same; N.I.C.E. 1 and 2 show the front of a face only (n2track.c winds them by the stored normal): boards and barriers lie back to back in one plane */
static void ground_sided(VkCommandBuffer c, int on) { if (!g_s.game || g_s.game == 2) vkCmdSetCullMode(c, on ? VK_CULL_MODE_FRONT_BIT : VK_CULL_MODE_NONE); }

/* the cars, their instances lie behind those of all objects; clear: 0 = all but clear glass, 1 = that */
static void draw_cars(VkCommandBuffer c, int pass, int modern, int clear, draw_count *n)
{
    int i, k;
    for (i = 0; i < g_nthings; i++) {
        const model *m; if ((i == g_hung && (pass || g_in_mirror)) /* no shadow either */ || g_thing[i].model < 0 || g_thing[i].model >= g_nmodels || (g_thing[i].sign == 2 && !(clear && modern))) continue;
        {   /* like their game: an inner side may lie exactly on the outer one. A mirrored wheel is turned inside out */
            float (*t)[4] = g_thing[i].at, d = t[0][0] * (t[1][1] * t[2][2] - t[1][2] * t[2][1]) - t[0][1] * (t[1][0] * t[2][2] - t[1][2] * t[2][0]) + t[0][2] * (t[1][0] * t[2][1] - t[1][1] * t[2][0]);
            vkCmdSetCullMode(c, pass ? VK_CULL_MODE_NONE : d > 0 ? VK_CULL_MODE_FRONT_BIT : VK_CULL_MODE_BACK_BIT);
        }
        for (m = &g_model[g_thing[i].model], k = 0; k < m->nparts; k++) {
            uint32_t p[4] = {0}; p[0] = m->mat + k, p[1] = pass, p[2] = (uint32_t)(SDL_clamp(g_thing[i].dirt, 0, 1) * 65535), p[3] = (uint32_t)(g_thing[i].sign == 2) | (uint32_t)SDL_clamp(g_thing[i].tread, 0, 3) << 1 | (uint32_t)(SDL_clamp(g_thing[i].snowed, 0, 1) * 255) << 3;
            if (((m->part[k].clear > 0) != clear && !(p[3] & 1)) || (g_thing[i].only && m->part[k].joint != g_thing[i].only) || (m->part[k].joint && g_thing[i].without >> (m->part[k].joint - 1) & 1)) continue;
            if (!modern) p[1] = (uint32_t)(SDL_clamp(g_thing[i].shade, 0, 1) * 65535);
            vkCmdPushConstants(c, modern ? g_mlayout : g_layout, STAGES, 0, modern ? 16 : 8, p), vkCmdDraw(c, m->part[k].count, 1, m->first + m->part[k].first, g_s.nobjs * VIEWS + i), n->calls++, n->triangles += m->part[k].count / 3;
        }
    }
    vkCmdSetCullMode(c, VK_CULL_MODE_NONE);
}

typedef struct { uint32_t material, pass, a, b; } push;
void draw_effects(const effect_corner *v, const int first[EFFECT_KINDS + 1], const int picture[EFFECT_KINDS]) { g_fx = v, memcpy(g_fxfirst, first, sizeof g_fxfirst), memcpy(g_fxpicture, picture, sizeof g_fxpicture); }
/* smoke, sparks, tyre marks: from .. to */
static uint32_t g_puff_light[2];                         /* WlkAmb and WlkSun as 0x1rrggbb, for this frame of the original look; 0 = puffs are not lit */
static void opaque(VkCommandBuffer c, draw_count *n)     /* all of the ground that hides what is behind it, for depth alone */
{
    const int more = g_scenic ? 0 : g_npainted;
    vkCmdDrawIndexed(c, g_nopaque + more, 1, 0, 0, 0), n->calls++, n->triangles += (g_nopaque + more) / 3;
    if (g_scenic && g_nrock) vkCmdDrawIndexed(c, g_nrock, 1, g_nopaque + g_npainted, 0, 0), n->calls++, n->triangles += g_nrock / 3;
}
static void draw_fx(VkCommandBuffer c, VkPipelineLayout l, VkPipeline p, int from, int to, draw_count *n)
{
    VkDeviceSize o = 0; int k;
    if (!g_fx || g_fxfirst[to] <= g_fxfirst[from] || !g_f->fx.b) return;
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, p), vkCmdBindVertexBuffers(c, 0, 1, &g_f->fx.b, &o);
    for (k = from; k < to; k++) {
        const int m = g_fxfirst[k + 1] - g_fxfirst[k]; push q = {0};
        if (m <= 0) continue;
        q.material = (uint32_t)g_fxpicture[k], q.a = k, q.pass = k == EFFECT_SMOKE ? g_puff_light[0] : 0, q.b = k == EFFECT_SMOKE ? g_puff_light[1] : 0, vkCmdPushConstants(c, l, STAGES, 0, sizeof q, &q), vkCmdDraw(c, m, 1, g_fxfirst[k], 0), n->calls++, n->triangles += m / 3;
    }
}
static void draw_into(VkCommandBuffer c, int w, int h, const VkRenderingAttachmentInfo *color, const VkRenderingAttachmentInfo *depth);
/* on the ground, the original look: the shapes of the cars' shadows, then the blobs */
static void draw_under(VkCommandBuffer c, draw_count *n)
{
    VkDeviceSize o = 0;
    if (g_ncasts && g_nopaque) {
        use(c, 0, g_vert.b, g_index.b), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_darkpipe), opaque(c, n);
    }
    if (g_nblobs && g_f->blobs.b) {
        push q = {0}; q.material = (uint32_t)g_blobpic, q.a = EFFECT_SMOKE;          /* a picture, hazed */
        vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_blobpipe), vkCmdBindVertexBuffers(c, 0, 1, &g_f->blobs.b, &o), vkCmdPushConstants(c, g_layout, STAGES, 0, sizeof q, &q), vkCmdDraw(c, 6 * g_nblobs, 1, 0, 0), n->calls++, n->triangles += 2 * g_nblobs;
    }
}
/* the small plants of the original look: one upright picture each, the cells near enough and in sight; in the mirror only the near ones */
static void draw_plants(VkCommandBuffer c, draw_count *n)
{
    VkDeviceSize o = 0; push q = {0}; int i, k;
    if (!g_plantpic || !g_ncells) return;
    q.material = (uint32_t)g_plantpic, q.a = g_plant_far > 500 ? 940 : 256, q.b = (uint32_t)g_plant_far;
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_plantpipe), vkCmdBindVertexBuffers(c, 0, 1, &g_tufts.b, &o), vkCmdPushConstants(c, g_layout, STAGES, 0, sizeof q, &q);
    for (i = 0; i < g_ncells; i++) {
        const wr2_cell *t = &g_cell[i]; float d[3];
        if (!t->count) continue;
        for (k = 0; k < 3; k++) d[k] = t->centre[k] - g_plant_eye[k];
        if (sqrtf(dot(d, d)) - t->radius > g_plant_far || outside(g_plant_see, 5, t->centre, t->radius)) continue;
        vkCmdDraw(c, 6, t->count, 0, t->first), n->calls++, n->triangles += 2 * t->count;
    }
}
/* before the picture: each car's shape as the sun sees it, fitted round its body and wheels */
static void draw_casts(VkCommandBuffer c, const frame_data *f, draw_count *n)
{
    NEW(VkRenderingAttachmentInfo, z, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); int i, j, k;
    if (!g_ncasts) return;
    barrier(c, g_casts.i, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0, VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT);
    z.imageView = g_casts.v, z.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, z.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, z.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    draw_into(c, 4 * TILE, 2 * TILE, NULL, &z);
    vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_layout, 0, 1, &g_f->set, 0, NULL);
    use(c, 1, g_cvert.b, g_mindex.b), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_castpipe);
    for (i = 0; i < (int)f->cast_info[0]; i++) {
        VkViewport vp = {(float)(i % 4 * TILE), (float)(i / 4 * TILE), TILE, TILE, 0, 1}; VkRect2D r = {{i % 4 * TILE, i / 4 * TILE}, {TILE, TILE}};
        vkCmdSetViewport(c, 0, 1, &vp), vkCmdSetScissor(c, 0, 1, &r), name(c, i);
        for (j = g_cast[i].thing; j < g_cast[i].thing + 5; j++) {
            const model *m = &g_model[g_thing[j].model < 0 || g_thing[j].model >= g_nmodels ? 0 : g_thing[j].model];
            for (k = 0; g_thing[j].model >= 0 && g_thing[j].model < g_nmodels && k < m->nparts; k++) {
                if (m->part[k].clear > 0 || (m->part[k].joint && g_thing[j].without >> (m->part[k].joint - 1) & 1)) continue;
                vkCmdDraw(c, m->part[k].count, 1, m->first + m->part[k].first, g_s.nobjs * VIEWS + j), n->calls++, n->triangles += m->part[k].count / 3;
            }
        }
    }
    vkCmdEndRendering(c);
    barrier(c, g_casts.i, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT);
}
/* what the shader needs of them, and the blobs' corners */
static void under_cars(frame_data *f, int sky)
{
    const float *k = g_s.sky[sky].shadow; float a[3], b[3], s[3], l; int i, j, c, x, n = 0;
    static const int corner[6] = {0, 1, 2, 0, 2, 3};
    memcpy(s, g_s.sun, 12), l = sqrtf(dot(s, s)), s[0] = l > 0 ? s[0] / l : 0, s[1] = l > 0 ? s[1] / l : 1, s[2] = l > 0 ? s[2] / l : 0;
    a[0] = s[2], a[1] = 0, a[2] = -s[0], l = sqrtf(dot(a, a)); if (l < 1e-4f) a[0] = 1, a[2] = 0, l = 1;
    for (x = 0; x < 3; x++) a[x] /= l;
    b[0] = s[1] * a[2] - s[2] * a[1], b[1] = s[2] * a[0] - s[0] * a[2], b[2] = s[0] * a[1] - s[1] * a[0];
    f->cast_colour[0] = k[0], f->cast_colour[1] = k[1], f->cast_colour[2] = k[2], f->cast_colour[3] = k[3] > 0 ? k[3] : .75f;
    for (i = 0; i < g_ncasts; i++) {
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, *o = f->cast[i][0];
        if (g_cast[i].thing < 0 || g_cast[i].thing + 5 > g_nthings) break;
        for (j = g_cast[i].thing; j < g_cast[i].thing + 5; j++) if (g_thing[j].model >= 0 && g_thing[j].model < g_nmodels) for (c = 0; c < 8; c++) {
            const model *m = &g_model[g_thing[j].model]; float p[3], w[3], q[3];
            for (x = 0; x < 3; x++) p[x] = c >> x & 1 ? m->hi[x] : m->lo[x];
            for (x = 0; x < 3; x++) w[x] = dot(g_thing[j].at[x], p) + g_thing[j].at[x][3];
            q[0] = dot(w, a), q[1] = dot(w, b), q[2] = dot(w, s);
            for (x = 0; x < 3; x++) lo[x] = SDL_min(lo[x], q[x]), hi[x] = SDL_max(hi[x], q[x]);
        }
        if (!(hi[0] > lo[0] && hi[1] > lo[1] && hi[2] > lo[2])) break;
        for (x = 0; x < 2; x++) l = (hi[x] - lo[x]) * .01f, lo[x] -= l, hi[x] += l;          /* 1 % round it, and one texel at the edge of the tile */
        for (x = 0; x < 3; x++) {
            const float *axis = x == 0 ? a : x == 1 ? b : s, part = x < 2 ? (TILE - 2.f) / TILE : 1, from = x < 2 ? 1.f / TILE : 0, per = part / (hi[x] - lo[x]);
            o[4 * x] = axis[0] * per, o[4 * x + 1] = axis[1] * per, o[4 * x + 2] = axis[2] * per, o[4 * x + 3] = from - lo[x] * per;
        }
        for (x = 0; x < 3; x++) f->cast_at[i][x] = g_thing[g_cast[i].thing].at[x][3];
        f->cast_at[i][3] = g_cast[i].strength;
    }
    g_ncasts = i, f->cast_info[0] = i, f->cast_info[1] = g_castpic;
    if (g_nblobs && !g_f->blobs.b) g_f->blobs = make_buffer(BLOBS * 6 * sizeof(effect_corner), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, 1);
    if (g_nblobs && g_f->blobs.b) for (i = 0; i < g_nblobs; i++) for (j = 0; j < 6; j++, n++) {
        effect_corner *o = (effect_corner *)g_f->blobs.map + n; const int q = corner[j]; const uint8_t alpha = (uint8_t)(SDL_clamp(g_blob[i].alpha, 0, 1) * 255);
        memset(o, 0, sizeof *o), memcpy(o->pos, g_blob[i].at[q], 12), o->uv[0] = q == 1 || q == 2 ? 1.f : 0.f, o->uv[1] = q > 1 ? 1.f : 0.f, o->colour[3] = alpha;       /* black */
    }
}
static void tell(VkCommandBuffer c, uint32_t material, uint32_t pass, uint32_t a, uint32_t b);
/* rotors, blended over all that is solid */
static void draw_rotors(VkCommandBuffer c, int modern, const int *first, draw_count *n)
{
    int i, j, l, bound = 0;
    for (i = 0; i < g_s.nkinds; i++) for (j = 0; j < g_mesh[i].nparts; j++) if (g_mesh[i].part[j].cut == ROTOR) for (l = 0; l < 4; l++) {
        const mesh *m = &g_mesh[i]; int a = first[4 * i + l], b = first[4 * i + l + 1] - a;
        if (b <= 0 || (m->part[j].lod >= 0 && m->part[j].lod != l)) continue;
        if (!bound) use(c, 1, g_mvert.b, g_mindex.b), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, modern ? g_mod[P_ROTOR] : g_spinpipe), vkCmdSetCullMode(c, VK_CULL_MODE_NONE), bound = 1;
        if (modern) tell(c, m->mat + j, 0, 0, 0); else name(c, m->mat + j);
        vkCmdDrawIndexed(c, m->part[j].count, b, m->first + m->part[j].first, m->base, a), n->calls++, n->triangles += m->part[j].count / 3 * b;
    }
}
/* the scenery and the cars the simple way, into whatever is open */
static void draw_all(VkCommandBuffer c, const int *first, int sky, int count, draw_count *n)
{
    int i, j, l;
    vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_layout, 0, 1, &g_f->set, 0, NULL);
    if (count) {
        use(c, 1, g_mvert.b, g_mindex.b);
        for (i = 0; i < g_s.nkinds; i++) for (l = 0; l < 4; l++) {
            const mesh *m = shape(i); int a = first[4 * i + l], b = first[4 * i + l + 1] - a;
            if (b > 0) for (one_sided(c, !boards(i) && !(full(i) && g_folk[i] == FOLK_COW)), j = 0; j < m->nparts; j++) if ((m->part[j].lod < 0 || m->part[j].lod == l) && m->part[j].cut != ROTOR)
                solid_sided(c, &m->part[j]), name(c, m->mat + j), vkCmdDrawIndexed(c, m->part[j].count, b, m->first + m->part[j].first, m->base, a), n->calls++, n->triangles += m->part[j].count / 3 * b;
        }
        one_sided(c, 0);
    }
    if (g_nthings) use(c, 1, g_cvert.b, g_mindex.b), draw_cars(c, 0, 0, 0, n);
    for (j = 0; j < 2; j++) {                            /* ground and buildings, then the sky, then water */
        use(c, j ? 3 : 0, g_vert.b, g_index.b);
        ground_sided(c, !j);
        for (i = 0; i < g_nrun; i++) if (shown(i) && (class_as_is(g_run[i].mat) == 2) == j) name(c, g_run[i].mat), vkCmdDrawIndexed(c, g_run[i].count, 1, g_run[i].first, 0, 0), n->calls++, n->triangles += g_run[i].count / 3;
        ground_sided(c, 0);
        if (!j && g_plain) draw_under(c, n), draw_plants(c, n);
        if (!j) use(c, 2, VK_NULL_HANDLE, VK_NULL_HANDLE), name(c, g_skymat + sky), vkCmdDraw(c, 3, 1, 0, 0);
    }
    if (count) draw_rotors(c, 0, first, n);
    draw_fx(c, g_layout, g_fxpipe, 0, EFFECT_SMOKE, n);
    if (g_nthings) use(c, 4, g_cvert.b, g_mindex.b), draw_cars(c, 0, 0, 1, n);
    draw_fx(c, g_layout, g_fxpipe, EFFECT_SMOKE, EFFECT_WATER, n), draw_fx(c, g_layout, g_fxpipe, EFFECT_SHOT, EFFECT_KINDS, n);
}
static void draw_original(VkCommandBuffer c, const frame_data *f, int sky, int count, draw_count *n)
{
    /* the content of the last frame is not needed, only its end */
    barrier(c, g_color.i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
    barrier(c, g_flat.i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    barrier(c, g_depth.i, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT);
    {
        NEW(VkRenderingAttachmentInfo, a, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingAttachmentInfo, z, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingInfo, r, VK_STRUCTURE_TYPE_RENDERING_INFO); VkViewport vp = {0}; 
        a.imageView = g_color.v, a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, a.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT, a.resolveImageView = g_flat.v, a.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, a.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, a.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        memcpy(a.clearValue.color.float32, f->fog_col, 12), a.clearValue.color.float32[3] = 1;
        z.imageView = g_depth.v, z.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, z.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, z.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        r.renderArea.extent.width = g_w, r.renderArea.extent.height = g_h, r.layerCount = 1, r.colorAttachmentCount = 1, r.pColorAttachments = &a, r.pDepthAttachment = &z;
        vp.y = (float)g_h, vp.width = (float)g_w, vp.height = -(float)g_h, vp.maxDepth = 1;                    /* Y up */
        vkCmdBeginRendering(c, &r), vkCmdSetViewport(c, 0, 1, &vp), vkCmdSetScissor(c, 0, 1, &r.renderArea);
    }
    draw_all(c, g_first, sky, count, n);
    vkCmdEndRendering(c);
}
/* ---- the modern look */
static int rains(const draw_view *v) { return v->look & LOOK_RAIN && v->air && (v->air->rain > 0 || v->air->wet > 0 || v->air->snow > 0 || v->air->white > 0); }
static int sands(const draw_view *v) { return v->look & LOOK_ALIVE && v->air && v->air->sand > 0; }
static int roofed(const draw_view *v) { return rains(v) || sands(v) || (g_s.game == 2 && v->look & LOOK_REFLECTIONS); }          /* the picture from above is needed: their tunnels must not mirror the sky */
static float len3(const float *a) { return sqrtf(dot(a, a)); }
/* the lamps, where in the picture each may be seen, and what their headlights see */
static int light_up(const draw_view *v, float tan_x, frame_data *f, int n)
{
    int i, k, x, y;
    for (i = 0; i < g_nlamps; i++) {
        /* what it may light lies within a few corners: a headlight's beam a pyramid, the others a box. A column or a row of the picture that has all of them on one side of it cannot see it */
        const lamp *l = &g_lamp[i]; float (*q)[4] = f->lamps[i], p[8][3], up[3]; const int np = l->beam ? 5 : 8; int a[2] = {0, 0}, b[2] = {TILES_X - 1, TILES_Y - 1}, side, m;
        for (k = 0; k < 3; k++) q[0][k] = l->at[k], q[1][k] = l->dir[k], q[2][k] = l->right[k], q[3][k] = l->colour[k];
        q[0][3] = l->reach, q[1][3] = l->beam ? l->apart + .01f : l->cone, q[2][3] = (float)l->view, q[3][3] = l->glass;
        up[0] = l->dir[1] * l->right[2] - l->dir[2] * l->right[1], up[1] = l->dir[2] * l->right[0] - l->dir[0] * l->right[2], up[2] = l->dir[0] * l->right[1] - l->dir[1] * l->right[0];
        for (m = 0; m < np; m++) for (k = 0; k < 3; k++) p[m][k] = l->at[k] - v->eye[k] + (!l->beam ? (m >> k & 1 ? l->reach : -l->reach) : m == 4 ? -5 * l->dir[k] : l->reach * .85f * (l->dir[k] + (m & 1 ? 1.1f : -1.1f) * l->right[k] + (m & 2 ? .45f : -.8f) * up[k]));
        for (side = 0; side < 2; side++) {
            const float t = side ? v->tan_y : tan_x, *ax = side ? v->up : v->right; const int most = side ? TILES_Y : TILES_X; int lo = most, hi = -1;
            for (x = 0; x < most; x++) {                 /* between two planes through the eye */
                float e[2]; int out[2] = {0, 0}, back = 0;
                for (k = 0; k < 2; k++) e[k] = (side ? 1 - 2.f * (x + 1 - k) / most : 2.f * (x + k) / most - 1) * t;
                for (m = 0; m < np; m++) { const float h = dot(p[m], ax), z = dot(p[m], v->fwd); out[0] += h < e[0] * z, out[1] += h > e[1] * z, back += z < 0; }
                if (out[0] < np && out[1] < np && back < np) lo = SDL_min(lo, x), hi = x;
            }
            a[side] = lo, b[side] = hi;
        }
        for (y = a[1]; y <= b[1]; y++) for (x = a[0]; x <= b[0]; x++) f->tiles[y * TILES_X + x][i >> 5] |= 1u << (i & 31);
    }
    for (i = 0; i < g_nlamp_views; i++) {                /* z' = near, w' = distance, as for the eye; nothing nearer than 4 dm: that is the car itself */
        const lamp_view *w = &g_lamp_view[i]; float *m = f->lamp_views[i], a[3]; plane p[6]; const float tx = 1.3f, ty = .55f;
        for (k = 0; k < 3; k++) m[4 * k] = w->right[k] / tx, m[4 * k + 1] = w->up[k] / ty, m[4 * k + 3] = w->fwd[k];
        m[12] = -dot(w->at, w->right) / tx, m[13] = -dot(w->at, w->up) / ty, m[14] = 4, m[15] = -dot(w->at, w->fwd);
        p[0] = through(w->at, w->fwd);
        for (k = 0; k < 4; k++) { for (x = 0; x < 3; x++) a[x] = (k < 2 ? tx : ty) * w->fwd[x] + (k & 1 ? -1 : 1) * (k < 2 ? w->right[x] : w->up[x]); p[k + 1] = through(w->at, a); }
        for (k = 0; k < 3; k++) p[5].n[k] = -w->fwd[k];
        p[5].d = dot(w->at, w->fwd) + 600;
        n = gather(w->at, 0, p, 6, g_first + (7 + i) * (g_s.nkinds * 4 + 4), (instance *)g_f->inst.map, n);
    }
    return n;
}
/* four shadow maps around the eye, each for a slice of the sight, and the objects that throw shadows into them */
static int cascades(const draw_view *v, float tan_x, frame_data *f, int sky, int n)
{
    static const float end[4] = {220, 700, 2200, 7000}; float s[3], r[3], u[3], up[3] = {0, 1, 0}, near_ = 2, l; int i, k;
    for (i = 0, l = len3(g_s.sun); i < 3; i++) s[i] = g_s.sun[i] / l;
    if (fabsf(s[1]) > .99f) up[1] = 0, up[2] = 1;
    r[0] = up[1] * s[2] - up[2] * s[1], r[1] = up[2] * s[0] - up[0] * s[2], r[2] = up[0] * s[1] - up[1] * s[0], l = len3(r);
    for (i = 0; i < 3; i++) r[i] /= l;
    u[0] = s[1] * r[2] - s[2] * r[1], u[1] = s[2] * r[0] - s[0] * r[2], u[2] = s[0] * r[1] - s[1] * r[0];
    for (i = 0; i < 4; i++) {
        float a = near_, b = end[i], t2 = tan_x * tan_x + v->tan_y * v->tan_y, mid = SDL_min((a + b) / 2 * (1 + t2), b), rad = sqrtf((b - mid) * (b - mid) + b * b * t2), c[3], x, y, texel, deep = 9000, *m = f->cascade[i]; plane p[4]; const float *ax[2];
        rad = SDL_max(rad, sqrtf((mid - a) * (mid - a) + a * a * t2)) * 1.02f, texel = 2 * rad / SHADOW;
        for (k = 0; k < 3; k++) c[k] = v->eye[k] + v->fwd[k] * mid;
        x = floorf(dot(c, r) / texel) * texel, y = floorf(dot(c, u) / texel) * texel;                 /* whole texels: the edges must not crawl */
        for (k = 0; k < 3; k++) m[4 * k] = r[k] / rad, m[4 * k + 1] = u[k] / rad, m[4 * k + 2] = s[k] / (2 * deep), m[4 * k + 3] = 0;
        m[12] = -x / rad, m[13] = -y / rad, m[14] = .5f - dot(c, s) / (2 * deep), m[15] = 1;
        f->cascade_end[i] = b, f->cascade_texel[i] = texel, near_ = b;
        ax[0] = r, ax[1] = u;
        for (k = 0; k < 4; k++) { float g = k & 1 ? -1.f : 1.f, o = k < 2 ? x : y; int j; for (j = 0; j < 3; j++) p[k].n[j] = ax[k / 2][j] * g; p[k].d = rad - g * o; }
        n = gather(v->eye, 1, p, v->look & LOOK_SHADOWS ? 4 : 0, g_first + (i + 1) * (g_s.nkinds * 4 + 4), (instance *)g_f->inst.map, n);
    }
    if (g_nthings) {                                     /* what stands within 150 m of the car */
        plane p[6];
        for (i = 0; i < 3; i++) f->around_at[i] = g_thing[0].at[i][3] + 9 * g_thing[0].at[i][1];
        for (k = 0; k < 6; k++) { memset(&p[k], 0, sizeof p[k]), p[k].n[k / 2] = k & 1 ? -1.f : 1.f, p[k].d = 1500 - p[k].n[k / 2] * f->around_at[k / 2]; }
        n = gather(f->around_at, 0, p, 6, g_first + 5 * (g_s.nkinds * 4 + 4), (instance *)g_f->inst.map, n);
    }
    f->roof_y[0] = 0;
    if (roofed(v)) {                                      /* 120 m around, more of it ahead; whole texels */
        const float r = 1200, deep = 4000, texel = 2 * r / SHADOW, x = floorf((v->eye[0] + v->fwd[0] * 700) / texel) * texel, y = v->eye[1], w = floorf((v->eye[2] + v->fwd[2] * 700) / texel) * texel; plane p[4];
        memset(p, 0, sizeof p), p[0].n[0] = p[2].n[2] = 1, p[1].n[0] = p[3].n[2] = -1, p[0].d = r - x, p[1].d = r + x, p[2].d = r - w, p[3].d = r + w;
        f->roof[0] = 1 / r, f->roof[9] = 1 / r, f->roof[6] = 1 / (2 * deep), f->roof[12] = -x / r, f->roof[13] = -w / r, f->roof[14] = .5f - y / (2 * deep), f->roof[15] = 1, f->roof_y[0] = 2 * deep, f->roof_y[1] = y;
        n = gather(v->eye, 1, p, 4, g_first + 6 * (g_s.nkinds * 4 + 4), (instance *)g_f->inst.map, n);
    }
    if (v->look & LOOK_LAMPS) n = light_up(v, tan_x, f, n);
    f->screen[0] = (float)g_rw, f->screen[1] = (float)g_rh, f->screen[2] = 1.f / g_rw, f->screen[3] = 1.f / g_rh, f->whole[0] = (float)g_w, f->whole[1] = (float)g_h, f->whole[2] = 1.f / g_w, f->whole[3] = 1.f / g_h, f->sky_picture = g_skypic[sky], f->look = v->look, f->sun_dir[3] = g_low;
    return n;
}
static void tell(VkCommandBuffer c, uint32_t material, uint32_t pass, uint32_t a, uint32_t b) { push p; p.material = material, p.pass = pass, p.a = a, p.b = b; vkCmdPushConstants(c, g_mlayout, STAGES, 0, sizeof p, &p); }
/* whole change of use of a picture; there are few of them, so they need not be exact */
static void turn(VkCommandBuffer c, VkImage i, VkImageAspectFlags a, VkImageLayout from, VkImageLayout to)
{
    barrier(c, i, a, from, to, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
}
static void draw_into(VkCommandBuffer c, int w, int h, const VkRenderingAttachmentInfo *color, const VkRenderingAttachmentInfo *depth)
{
    NEW(VkRenderingInfo, r, VK_STRUCTURE_TYPE_RENDERING_INFO); VkViewport vp = {0};
    r.renderArea.extent.width = w, r.renderArea.extent.height = h, r.layerCount = 1, r.colorAttachmentCount = color != NULL, r.pColorAttachments = color, r.pDepthAttachment = depth;
    vp.y = (float)h, vp.width = (float)w, vp.height = -(float)h, vp.maxDepth = 1, vkCmdBeginRendering(c, &r), vkCmdSetViewport(c, 0, 1, &vp), vkCmdSetScissor(c, 0, 1, &r.renderArea);
}
static void draw_objects(VkCommandBuffer c, int pipe, int pass, draw_count *n)
{
    int i, j, l; const int *first = g_first + pass * (g_s.nkinds * 4 + 4);
    use(c, 1, g_mvert.b, g_mindex.b), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[pipe]);
    for (i = 0; i < g_s.nkinds; i++) for (l = 0; l < 4; l++) {
        const mesh *m = shape(i); int a = first[4 * i + l], b = first[4 * i + l + 1] - a;
        if (b > 0) for (one_sided(c, !pass && !boards(i) && (!full(i) || g_folk[i] == FOLK_PEOPLE)), j = 0; j < m->nparts; j++) if ((m->part[j].lod < 0 || m->part[j].lod == l) && !(m->part[j].cut == ROTOR && (pipe == P_OBJECTS || pipe == P_DEPTH_OBJECTS))) (void)(pass ? (void)0 : solid_sided(c, &m->part[j])), tell(c, m->mat + j, pass, 0, 0), vkCmdDrawIndexed(c, m->part[j].count, b, m->first + m->part[j].first, m->base, a), n->calls++, n->triangles += m->part[j].count / 3 * b;
    }
    one_sided(c, 0);
}
static void draw_solid(VkCommandBuffer c, int ground, int holes, int objects, int pass, draw_count *n)     /* ground (P_COUNT = without) and objects for depth alone */
{
    int i;
    if (!pass) ground_sided(c, 1);
    if (ground != P_COUNT) use(c, 0, g_vert.b, g_index.b), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[ground]), tell(c, 0, pass, 0, 0), opaque(c, n), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[holes]);
    for (i = 0; i < g_nrun && ground != P_COUNT; i++) if (class_of(g_run[i].mat) == 1) tell(c, g_run[i].mat, pass, 0, 0), vkCmdDrawIndexed(c, g_run[i].count, 1, g_run[i].first, 0, 0), n->calls++, n->triangles += g_run[i].count / 3;
    one_sided(c, 0);
    draw_objects(c, objects, pass, n);
    if (g_nthings) use(c, 1, g_cvert.b, g_mindex.b), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[objects]), draw_cars(c, pass, 1, 0, n);
}
/* the surroundings of the first car with all smaller sizes; the car itself is not in them */
static void draw_around(VkCommandBuffer c, int all, draw_count *n)
{
    const VkImageAspectFlags ca = VK_IMAGE_ASPECT_COLOR_BIT, da = VK_IMAGE_ASPECT_DEPTH_BIT; const VkImageLayout ge = VK_IMAGE_LAYOUT_GENERAL, co = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; int i;
    NEW(VkRenderingAttachmentInfo, a, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingAttachmentInfo, z, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingInfo, r, VK_STRUCTURE_TYPE_RENDERING_INFO); VkViewport vp = {0};
    turn(c, g_around.i, ca, VK_IMAGE_LAYOUT_UNDEFINED, co), turn(c, g_around_z.i, da, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
    a.imageView = g_sides, a.imageLayout = co, a.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, a.storeOp = VK_ATTACHMENT_STORE_OP_STORE, z.imageView = g_around_z.v, z.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, z.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, z.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    r.renderArea.extent.width = r.renderArea.extent.height = AROUND, r.layerCount = 1, r.viewMask = 63, r.colorAttachmentCount = 1, r.pColorAttachments = &a, r.pDepthAttachment = &z;
    vp.y = AROUND, vp.width = AROUND, vp.height = -(float)AROUND, vp.maxDepth = 1, vkCmdBeginRendering(c, &r), vkCmdSetViewport(c, 0, 1, &vp), vkCmdSetScissor(c, 0, 1, &r.renderArea);
    use(c, 0, g_vert.b, g_index.b), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_AROUND_GROUND]);
    for (i = 0; i < g_nrun && all; i++) if (shown(i) && mode_of(g_run[i].mat) != 240) tell(c, g_run[i].mat, 0, 0, 0), vkCmdDrawIndexed(c, g_run[i].count, 1, g_run[i].first, 0, 0), n->calls++, n->triangles += g_run[i].count / 3;
    if (all) draw_objects(c, P_AROUND_OBJECTS, 5, n);
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_AROUND_SKY]), tell(c, 0, 0, 0, 0), vkCmdDraw(c, 3, 1, 0, 0), vkCmdEndRendering(c);
    turn(c, g_around.i, ca, co, ge);
    for (i = 1; i < MIPS; i++) {
        VkImageBlit b; memset(&b, 0, sizeof b), b.srcSubresource.aspectMask = b.dstSubresource.aspectMask = ca, b.srcSubresource.layerCount = b.dstSubresource.layerCount = 6, b.srcSubresource.mipLevel = i - 1, b.dstSubresource.mipLevel = i;
        b.srcOffsets[1].x = b.srcOffsets[1].y = AROUND >> (i - 1), b.dstOffsets[1].x = b.dstOffsets[1].y = AROUND >> i, b.srcOffsets[1].z = b.dstOffsets[1].z = 1;
        vkCmdBlitImage(c, g_around.i, ge, g_around.i, ge, 1, &b, VK_FILTER_LINEAR), turn(c, g_around.i, ca, ge, ge);
    }
    turn(c, g_around.i, ca, ge, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}
static void draw_grass(VkCommandBuffer c, int pipe, const draw_view *v, const plane *see, draw_count *n)
{
    int i, k;
    if (!(v->look & LOOK_GRASS)) return;
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[pipe]);
    for (i = 0; i < g_ncells; i++) {
        const wr2_cell *q = &g_cell[i]; float d[3], away; int blades, pieces;
        if (!q->count) continue;
        for (k = 0; k < 3; k++) d[k] = q->centre[k] - v->eye[k];
        away = len3(d) - q->radius;
        if (away > 1150 || outside(see, 5, q->centre, q->radius)) continue;
        blades = (int)ceilf(SDL_clamp(6400 / SDL_max(away, 160), 3, 40)), pieces = away < 200 ? 4 : away < 500 ? 2 : 1;       /* the same numbers as in grass_vs */
        tell(c, 0, 0, blades, pieces), vkCmdDraw(c, blades * pieces * 6, q->count, 0, q->first), n->calls++, n->triangles += blades * pieces * 2 * q->count;
    }
}
static void work(VkCommandBuffer c, int pipe, uint32_t a, int w, int h) { vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, g_mod[pipe]), tell(c, 0, 0, a, 0), vkCmdDispatch(c, (SDL_max(w, 1) + 7) / 8, (SDL_max(h, 1) + 7) / 8, 1); }

void draw_eyes(float now[2]) { now[0] = now[1] = 0; if (g_eyes.b) memcpy(now, g_eyes.map + 8, 4), memcpy(now + 1, g_eyes.map + 4, 4); }
/* what one step of reckoning has written into a buffer is there for the next ones */
static void written(VkCommandBuffer c)
{
    NEW(VkMemoryBarrier2, m, VK_STRUCTURE_TYPE_MEMORY_BARRIER_2); NEW(VkDependencyInfo, d, VK_STRUCTURE_TYPE_DEPENDENCY_INFO);
    d.memoryBarrierCount = 1, d.pMemoryBarriers = &m, m.srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, m.srcAccessMask = VK_ACCESS_2_SHADER_WRITE_BIT, m.dstStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_HOST_BIT, m.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_HOST_READ_BIT, vkCmdPipelineBarrier2(c, &d);
}
/* the lens of a photo: 1 = there is one. Whatever changes in the view begins its picture anew */
static int through_lens(const draw_view *v, frame_data *f)
{
    static float was[15]; float now[15];
    f->eyes[2] = v->gain > 0 ? v->gain : 1;
    if (!(v->wide > 0 && v->focus > 1)) return g_lensed = 0;
    memcpy(now, v->eye, 12), memcpy(now + 3, v->right, 12), memcpy(now + 6, v->up, 12), memcpy(now + 9, v->fwd, 12), now[12] = v->tan_y, now[13] = v->focus, now[14] = v->wide;
    if (memcmp(now, was, sizeof now)) g_lensed = 0, memcpy(was, now, sizeof was);
    f->lens[0] = v->focus, f->lens[1] = v->wide * .5f / v->tan_y * g_h * .5f, f->lens[2] = SDL_max(g_h * .035f, 2);
    return 1;
}
/* what the last frame saw, and by how much this one is moved: less than half a pixel, somewhere else each time */
static void remember_frame(const draw_view *v, float tan_x, frame_data *f)
{
    float d[3], far_ = 0, dt = v->time - g_wastime; int i, k; const float *now[3]; now[0] = v->right, now[1] = v->up, now[2] = v->fwd;
    for (i = 0; i < 3; i++) d[i] = v->eye[i] - g_waseye[i], far_ += d[i] * d[i];
    if (far_ > 100 * 100 || dot(v->fwd, g_wasaxis[2]) < .8f || fabsf(g_wastan / v->tan_y - 1) > .1f) g_history = g_awake = 0;   /* another place: a new start */
    if (!g_history) g_wobble = 0;
    for (i = 0; i < 3 && g_history; i++) f->was_at[i] = d[i], f->was_right[i] = g_wasaxis[0][i] / (tan_x * g_wastan / v->tan_y), f->was_up[i] = g_wasaxis[1][i] / g_wastan, f->was_fwd[i] = g_wasaxis[2][i];
    f->was_at[3] = (float)(g_history > 0), f->jitter[2] = SDL_min(v->shutter / SDL_clamp(dt, .001f, .1f), 1.2f);
    if (v->look & LOOK_STEADY) {
        float x = .5f + g_wobble * .7548776662f, y = .5f + g_wobble * .5698402910f; x -= floorf(x) + .5f, y -= floorf(y) + .5f, g_wobble = (g_wobble + 1) % 64;
        f->jitter[0] = x / g_rw, f->jitter[1] = y / g_rh;
        for (i = 0; i < 4; i++) f->view_proj[4 * i] += 2 * f->jitter[0] * f->view_proj[4 * i + 3], f->view_proj[4 * i + 1] -= 2 * f->jitter[1] * f->view_proj[4 * i + 3];
    }
    memcpy(g_waseye, v->eye, 12), g_wastan = v->tan_y, g_wastime = v->time;
    for (i = 0; i < 3; i++) memcpy(g_wasaxis[i], now[i], 12);
    for (i = 0; i < g_nthings; i++) {                    /* a jump is no motion */
        const draw_thing *t = &g_thing[i]; instance *o = (instance *)g_f->inst.map + g_s.nobjs * VIEWS + THINGS + i; float way = 0; g_moved[i] = 0;
        if (t->id <= 0 || t->id >= DRAW_IDS) continue;
        if (g_history && g_oldat[t->id] == g_drawings - 1) {
            for (k = 0; k < 3; k++) way += (t->at[k][3] - g_old[t->id][k][3]) * (t->at[k][3] - g_old[t->id][k][3]);
            if (way < 80 * 80) memcpy(o->m, g_old[t->id], sizeof o->m), o->shade = 0, g_moved[i] = 1;
        }
        memcpy(g_old[t->id], t->at, sizeof t->at), g_oldat[t->id] = g_drawings;
    }
    g_drawings++;
}
/* how far each pixel has moved since the last frame: what stands still by the eye's motion alone, then what drives */
static void draw_moves(VkCommandBuffer c, draw_count *n)
{
    int i, k; NEW(VkRenderingAttachmentInfo, a, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); VkBuffer b[3]; const VkDeviceSize o[3] = {0, 0, THINGS * sizeof(instance)};
    turn(c, g_moves.i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    a.imageView = g_moves.v, a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, a.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    draw_into(c, g_rw, g_rh, &a, NULL), vkCmdSetCullMode(c, VK_CULL_MODE_NONE), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_MOVES]), tell(c, 0, 0, 0, 0), vkCmdDraw(c, 3, 1, 0, 0);
    b[0] = g_cvert.b, b[1] = b[2] = g_f->inst.b, vkCmdBindVertexBuffers(c, 0, 3, b, o), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_MOVED]);
    for (i = 0; i < g_nthings; i++) if (g_moved[i] && g_thing[i].model >= 0 && g_thing[i].model < g_nmodels) {
        const draw_thing *t = &g_thing[i]; const model *m = &g_model[t->model];
        for (k = 0; k < m->nparts; k++) if ((!t->only || m->part[k].joint == t->only) && !(m->part[k].joint && t->without >> (m->part[k].joint - 1) & 1))
            tell(c, m->mat + k, 0, 0, 0), vkCmdDraw(c, m->part[k].count, 1, m->first + m->part[k].first, g_s.nobjs * VIEWS + i), n->calls++, n->triangles += m->part[k].count / 3;
    }
    vkCmdEndRendering(c), turn(c, g_moves.i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}
/* the drops' shape; their corners lie in clip space already */
static void draw_glass(VkCommandBuffer c, const draw_view *v)
{
    static const int as[6] = {0, 1, 2, 2, 1, 3}; const float wide = (float)g_w / g_h; effect_corner *o; int i, k, n = SDL_clamp(v->ndrops, 0, WEATHER_DROPS); VkDeviceSize zero = 0;
    if (!g_f->drops.b) g_f->drops = make_buffer(WEATHER_DROPS * 6 * sizeof *o, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, 1);
    if (!g_f->drops.b) return;
    for (o = (effect_corner *)g_f->drops.map, i = 0; i < n; i++) {
        const weather_drop *d = &v->drop[i]; const float l = hypotf(d->dx, d->dy), a = l > 1e-4f ? d->dx / l : 0, b = l > 1e-4f ? d->dy / l : 1, r = d->r * 1.45f, s = r * (1 + SDL_min(l * 1.2f, .7f));       /* seen only above a certain height, so it is drawn larger; the faster, the longer */
        for (k = 0; k < 6; k++, o++) {
            const float x = as[k] & 1 ? r : -r, y = as[k] & 2 ? s : -s;
            memset(o, 0, sizeof *o), o->pos[0] = (d->x + x * b + y * a) / wide * 2 - 1, o->pos[1] = (d->y - x * a + y * b) * 2 - 1, o->pos[2] = r, o->uv[0] = (float)(as[k] & 1), o->uv[1] = (float)(as[k] >> 1), o->colour[3] = (uint8_t)(SDL_clamp(d->white, 0, 1) * 255);
        }
    }
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_DROPS]), vkCmdBindVertexBuffers(c, 0, 1, &g_f->drops.b, &zero), tell(c, 0, 0, 0, 0), vkCmdDraw(c, n * 6, 1, 0, 0);
}
static void copy_whole(VkCommandBuffer c, VkImage from, VkImage to, int w, int h)
{
    VkImageCopy r = {0}; r.srcSubresource.aspectMask = r.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, r.srcSubresource.layerCount = r.dstSubresource.layerCount = 1, r.extent.width = w, r.extent.height = h, r.extent.depth = 1;
    vkCmdCopyImage(c, from, VK_IMAGE_LAYOUT_GENERAL, to, VK_IMAGE_LAYOUT_GENERAL, 1, &r);
}
static void work2(VkCommandBuffer c, int pipe, uint32_t a, uint32_t b, int w, int h) { vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, g_mod[pipe]), tell(c, 0, 0, a, b), vkCmdDispatch(c, (w + 7) / 8, (h + 7) / 8, 1); }
/* shadows of the sun for each pixel, light from everywhere else for every fourth: traced, gathered over the frames, smoothed */
static void draw_rays(VkCommandBuffer c, const frame_data *f, int w, int h)
{
    const VkImageAspectFlags ca = VK_IMAGE_ASPECT_COLOR_BIT; const VkImageLayout none = VK_IMAGE_LAYOUT_UNDEFINED, ge = VK_IMAGE_LAYOUT_GENERAL; const int old = g_ray_history; int i; target *all[9];
    all[0] = &g_sun_raw, all[1] = &g_sun_acc, all[2] = &g_sun_map, all[3] = &g_light_raw, all[4] = &g_light_acc, all[5] = &g_light_pong, all[6] = &g_light_map, all[7] = &g_sun_past, all[8] = &g_light_past;
    for (i = 0; i < 9; i++) turn(c, all[i]->i, ca, i > 6 && old ? ge : none, ge);
    turn(c, g_wasmoves.i, ca, g_history ? ge : none, ge);
    if (f->look & LOOK_RAY_SHADOWS) {
        work2(c, P_SUN_TRACE, 0, 0, g_rw, g_rh), turn(c, g_sun_raw.i, ca, ge, ge), work2(c, P_SUN_CALM, (old & LOOK_RAY_SHADOWS) != 0, 0, g_rw, g_rh), turn(c, g_sun_acc.i, ca, ge, ge);
        work2(c, P_SUN_SMOOTH, 0, 0, g_rw, g_rh), copy_whole(c, g_sun_acc.i, g_sun_past.i, g_rw, g_rh), turn(c, g_sun_map.i, ca, ge, ge), turn(c, g_sun_past.i, ca, ge, ge);
    }
    if (f->look & LOOK_RAY_LIGHT) {
        work2(c, P_LIGHT_TRACE, 0, 0, w, h), turn(c, g_light_raw.i, ca, ge, ge), work2(c, P_LIGHT_CALM, (old & LOOK_RAY_LIGHT) != 0, 0, w, h), turn(c, g_light_acc.i, ca, ge, ge), copy_whole(c, g_light_acc.i, g_light_past.i, w, h);
        work2(c, P_LIGHT_SMOOTH, 2, 0, w, h), turn(c, g_light_pong.i, ca, ge, ge), work2(c, P_LIGHT_SMOOTH, 5, 1, w, h), turn(c, g_light_map.i, ca, ge, ge);
        turn(c, g_light_past.i, ca, ge, ge);
    }
    g_ray_history = f->look & LOOK_RAYS;
}
static void draw_modern(VkCommandBuffer c, const draw_view *v, const frame_data *f, const plane *see, draw_count *n)
{
    const VkImageAspectFlags ca = VK_IMAGE_ASPECT_COLOR_BIT, da = VK_IMAGE_ASPECT_DEPTH_BIT; const VkImageLayout none = VK_IMAGE_LAYOUT_UNDEFINED, ro = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, co = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, de = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, ge = VK_IMAGE_LAYOUT_GENERAL;
    VkDescriptorSet sets[2]; int i, w = SDL_max(g_rw / 2, 64), h = SDL_max(g_rh / 2, 64), out = 0 /* which picture is the last: 0 the samples, 1 steady, 2 blurred */; NEW(VkRenderingAttachmentInfo, a, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingAttachmentInfo, z, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO);
    sets[0] = g_f->set, sets[1] = g_big;
    vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mlayout, 0, 2, sets, 0, NULL), vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, g_mlayout, 0, 2, sets, 0, NULL);
    const int mirror = (f->look & LOOK_RAY_MIRROR) != 0;
    if (f->look & LOOK_RAYS) ray_scene(c, f);
    if (g_nthings) draw_around(c, (f->look & LOOK_MIRROR) != 0, n);
    /* 1. shadow maps */
    turn(c, g_shadow.i, da, none, de), z.imageLayout = de, z.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, z.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    for (i = 0; i < 4 && f->look & LOOK_SHADOWS; i++) z.imageView = g_layer[i], draw_into(c, SHADOW, SHADOW, NULL, &z), draw_solid(c, P_SHADOW_GROUND, P_SHADOW_HOLES, P_SHADOW_OBJECTS, i + 1, n), vkCmdEndRendering(c);
    if (roofed(v)) z.imageView = g_layer[4], draw_into(c, SHADOW, SHADOW, NULL, &z), draw_solid(c, P_SHADOW_GROUND, P_SHADOW_HOLES, P_SHADOW_OBJECTS, 6, n), vkCmdEndRendering(c);
    for (i = 0; f->look & LOOK_LAMPS && i < g_nlamp_views; i++) z.imageView = g_layer[5 + i], draw_into(c, SHADOW, SHADOW, NULL, &z), draw_solid(c, i > 1 ? P_COUNT : P_SHADOW_GROUND, P_SHADOW_HOLES, P_SHADOW_OBJECTS, 7 + i, n), vkCmdEndRendering(c);
    turn(c, g_shadow.i, da, de, ro);
    /* 2. depth with one sample, for the effects and the water */
    turn(c, g_depth1.i, da, none, de), z.imageView = g_depth1.v;
    draw_into(c, g_rw, g_rh, NULL, &z), draw_solid(c, P_DEPTH_GROUND, P_DEPTH_HOLES, P_DEPTH_OBJECTS, 0, n), draw_grass(c, P_DEPTH_GRASS, v, see, n), vkCmdEndRendering(c);
    turn(c, g_depth1.i, da, de, ro);
    if (f->look & (LOOK_STEADY | LOOK_BLUR | LOOK_RAYS)) draw_moves(c, n);
    if (f->look & LOOK_RAYS) draw_rays(c, f, w, h);
    else g_ray_history = 0;
    /* 3. occlusion and light in the haze */
    turn(c, g_raw.i, ca, none, ge), work(c, P_EFFECTS, 0, w, h), turn(c, g_raw.i, ca, ge, ge), turn(c, g_effects.i, ca, none, ge), work(c, P_SMOOTH, 0, w, h), turn(c, g_effects.i, ca, ge, ge);
    /* 4. everything solid, and the sky */
    turn(c, g_light.i, ca, none, co), turn(c, g_behind.i, ca, none, co);
    a.imageView = g_light.v, a.imageLayout = co, a.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT, a.resolveImageView = g_behind.v, a.resolveImageLayout = co, a.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    turn(c, g_depth.i, da, none, de), z.imageView = g_depth.v;
    draw_into(c, g_rw, g_rh, &a, &z);
    ground_sided(c, 1);
    use(c, 0, g_vert.b, g_index.b), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_GROUND]);
    for (i = 0; i < g_nrun; i++) if (shown(i) && class_of(g_run[i].mat) < 2) {
        const int glass = mirror && mode_of(g_run[i].mat) == 112;
        if (glass) vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_RAY_GROUND]);
        tell(c, g_run[i].mat, 0, 0, 0), vkCmdDrawIndexed(c, g_run[i].count, 1, g_run[i].first, 0, 0), n->calls++, n->triangles += g_run[i].count / 3;
        if (glass) vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_GROUND]);
    }
    ground_sided(c, 0), draw_objects(c, P_OBJECTS, 0, n), draw_grass(c, P_GRASS, v, see, n);
    if (g_nthings) use(c, 1, g_cvert.b, g_mindex.b), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[mirror ? P_RAY_CAR : P_CAR]), draw_cars(c, 0, 1, 0, n);
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_SKY]), tell(c, 0, 0, 0, 0), vkCmdDraw(c, 3, 1, 0, 0), vkCmdEndRendering(c);
    if (rains(v) && g_fx && g_fxfirst[EFFECT_KINDS] > g_fxfirst[EFFECT_SPARK]) {      /* lamps and sparks shall be mirrored too */
        NEW(VkRenderingAttachmentInfo, b, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO);
        turn(c, g_behind.i, ca, co, co), b.imageView = g_behind.v, b.imageLayout = co, b.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD, b.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        draw_into(c, g_rw, g_rh, &b, NULL), draw_fx(c, g_mlayout, g_mod[P_FX_BEHIND], EFFECT_SPARK, EFFECT_WATER, n), draw_fx(c, g_mlayout, g_mod[P_FX_BEHIND], EFFECT_BILLOW, EFFECT_KINDS, n), vkCmdEndRendering(c);
    }
    /* 5. water, which sees what is behind it and mirrors it */
    turn(c, g_behind.i, ca, co, ro), turn(c, g_light.i, ca, co, co), turn(c, g_picture.i, ca, none, co), a.resolveImageView = g_picture.v, a.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD, turn(c, g_depth.i, da, de, de), z.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    draw_into(c, g_rw, g_rh, &a, &z), use(c, 0, g_vert.b, g_index.b);
    if (rains(v) && v->look & LOOK_REFLECTIONS) {
        vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[mirror ? P_RAY_WET : P_WET]);
        for (i = 0; i < g_nrun; i++) if (shown(i) && class_of(g_run[i].mat) < 2) tell(c, g_run[i].mat, 0, 0, 0), vkCmdDrawIndexed(c, g_run[i].count, 1, g_run[i].first, 0, 0), n->calls++, n->triangles += g_run[i].count / 3;
    }
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[mirror ? P_RAY_WATER : P_WATER]);
    for (i = 0; i < g_nrun; i++) if (shown(i) && class_of(g_run[i].mat) == 2) tell(c, g_run[i].mat, 0, 0, 0), vkCmdDrawIndexed(c, g_run[i].count, 1, g_run[i].first, 0, 0), n->calls++, n->triangles += g_run[i].count / 3;
    for (i = 0; i < g_nbeyond && v->look & LOOK_WAVES; i++) tell(c, g_beyond[i].mat, 0, 0, 0), vkCmdDrawIndexed(c, g_beyond[i].count, 1, g_beyond[i].first, 0, 0), n->calls++, n->triangles += g_beyond[i].count / 3;
    draw_rotors(c, 1, g_first, n);
    draw_fx(c, g_mlayout, g_mod[P_FX], 0, EFFECT_SMOKE, n);
    if (g_nthings) use(c, 1, g_cvert.b, g_mindex.b), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[mirror ? P_RAY_GLASS : P_GLASS]), draw_cars(c, 0, 1, 1, n);
    draw_fx(c, g_mlayout, g_mod[P_FX], EFFECT_SMOKE, EFFECT_KINDS, n);
    if (rains(v) && v->air->rain > 0) {
        static const int most[3] = {9000, 14000, 5000};
        for (vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_RAIN]), i = 0; i < 3; i++) { const int k = (int)(most[i] * v->air->rain); tell(c, 0, 0, i, 0), vkCmdDraw(c, 6, k, 0, 0), n->calls++, n->triangles += 2 * k; }
    }
    if (rains(v) && v->air->snow > 0) {
        static const int most[2] = {12000, 30000};
        for (vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_RAIN]), i = 0; i < 2; i++) { const int k = (int)(most[i] * v->air->snow); tell(c, 0, 0, 3 + i, 0), vkCmdDraw(c, 6, k, 0, 0), n->calls++, n->triangles += 2 * k; }
    }
    if (sands(v)) { const int k = (int)(16000 * v->air->sand); vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_RAIN]), tell(c, 0, 0, 5, 0), vkCmdDraw(c, 6, k, 0, 0), n->calls++, n->triangles += 2 * k; }
    if (f->look & LOOK_LAMPS && g_nlamps && f->night[0] + f->rain[0] + f->rain[2] > 0) vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_BEAMS]), tell(c, 0, 0, 0, 0), vkCmdDraw(c, 3, 1, 0, 0), n->calls++;
    vkCmdEndRendering(c), turn(c, g_picture.i, ca, co, ro), turn(c, g_light.i, ca, co, ro), turn(c, g_bloom.i, ca, none, ge);
    if (f->look & (LOOK_STEADY | LOOK_BLUR | LOOK_RAYS)) {           /* one picture out of the samples, then out of the frames, then drawn out */
        const int tile = SDL_max(8, g_rh / 54); VkImageCopy r = {0};
        out = 1, turn(c, g_now.i, ca, none, ge), work(c, P_MERGE, 0, g_rw, g_rh), turn(c, g_now.i, ca, ge, ge);
        turn(c, g_past.i, ca, g_history ? ge : none, ge), turn(c, g_wasmoves.i, ca, g_history ? ge : none, ge), turn(c, g_steady.i, ca, none, ge), work(c, P_STEADY, 0, g_w, g_h), turn(c, g_steady.i, ca, ge, ge);
        r.srcSubresource.aspectMask = r.dstSubresource.aspectMask = ca, r.srcSubresource.layerCount = r.dstSubresource.layerCount = 1, r.extent.width = g_w, r.extent.height = g_h, r.extent.depth = 1;
        vkCmdCopyImage(c, g_steady.i, ge, g_past.i, ge, 1, &r), turn(c, g_past.i, ca, ge, ge), r.extent.width = g_rw, r.extent.height = g_rh;
        turn(c, g_moves.i, ca, ro, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL), vkCmdCopyImage(c, g_moves.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_wasmoves.i, ge, 1, &r), turn(c, g_moves.i, ca, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, ro), turn(c, g_wasmoves.i, ca, ge, ge);
        if (f->lens[0] > 0) out = 2, turn(c, g_blurred.i, ca, g_lensed ? ge : none, ge), work(c, P_LENS, SDL_min(g_lensed, 127), g_w, g_h), turn(c, g_blurred.i, ca, ge, ge), g_lensed++;
        else if (f->look & LOOK_BLUR && f->was_at[3] > 0) {
            out = 2, turn(c, g_tiles.i, ca, none, ge), work(c, P_TILES, tile, (g_rw + tile - 1) / tile, (g_rh + tile - 1) / tile), turn(c, g_tiles.i, ca, ge, ge);
            turn(c, g_blurred.i, ca, none, ge), work(c, P_BLUR, tile, g_w, g_h), turn(c, g_blurred.i, ca, ge, ge);
        }
        g_history++;
    } else g_history = 0;
    /* 6. bloom, then the picture */
    for (i = 0; i < STEPS; i++) work(c, P_DOWN, i | out << 8, w >> i, h >> i), turn(c, g_bloom.i, ca, ge, ge);
    if (f->look & LOOK_EYES) written(c), work(c, P_EYES, 0, 1, 1), written(c), g_awake = 1; else g_awake = 0;
    for (i = STEPS - 2; i >= 0; i--) work(c, P_UP, i, w >> i, h >> i), turn(c, g_bloom.i, ca, ge, ge);
    turn(c, g_drops.i, ca, none, co);
    if (f->rain[3] > 0) { NEW(VkRenderingAttachmentInfo, b, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); b.imageView = g_drops.v, b.imageLayout = co, b.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, b.storeOp = VK_ATTACHMENT_STORE_OP_STORE, draw_into(c, g_w, g_h, &b, NULL), draw_glass(c, v), vkCmdEndRendering(c); }
    turn(c, g_drops.i, ca, co, ro);
    turn(c, g_flat.i, ca, none, co), a.imageView = g_flat.v, a.resolveMode = VK_RESOLVE_MODE_NONE, a.resolveImageView = VK_NULL_HANDLE, a.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    draw_into(c, g_w, g_h, &a, NULL), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_mod[P_FINAL]), tell(c, 0, 0, out, 0), vkCmdDraw(c, 3, 1, 0, 0), vkCmdEndRendering(c);
}

/* the driving mirror: the simple drawing once more, looking back; after everything else, for it takes over the frame's numbers */
void draw_mirror(const draw_view *v, int w, int h) { g_backs = v && w >= 8 && h >= 8 && w <= 4096 && h <= 4096; if (g_backs) g_back = *v, g_mw = w, g_mh = h; }
static int mirror_targets(void)
{
    static int w, h;
    if (w == g_mw && h == g_mh) return 1;
    vkDeviceWaitIdle(g_dev), w = h = 0;
    if (!make_target2(&g_mview, g_mw, g_mh, 1, 1, FORMAT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT) || !make_target2(&g_mcolor, g_mw, g_mh, 1, 1, FORMAT, SAMPLES, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_ASPECT_COLOR_BIT)
        || !make_target2(&g_mdepth, g_mw, g_mh, 1, 1, VK_FORMAT_D32_SFLOAT, SAMPLES, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT)) return 0;
    w = g_mw, h = g_mh, g_fpic[DRAW_MIRROR].imageView = g_mview.v, g_fold[0] = g_fold[1] = 0;
    return 1;
}
static void new_numbers(VkCommandBuffer c, const frame_data *f)
{
    NEW(VkMemoryBarrier2, m, VK_STRUCTURE_TYPE_MEMORY_BARRIER_2); NEW(VkDependencyInfo, d, VK_STRUCTURE_TYPE_DEPENDENCY_INFO);
    d.memoryBarrierCount = 1, d.pMemoryBarriers = &m, m.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, m.srcAccessMask = VK_ACCESS_2_UNIFORM_READ_BIT, m.dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, m.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT, vkCmdPipelineBarrier2(c, &d);
    vkCmdUpdateBuffer(c, g_f->data.b, 0, sizeof *f, f);
    m.srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, m.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT, m.dstStageMask = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, m.dstAccessMask = VK_ACCESS_2_UNIFORM_READ_BIT, vkCmdPipelineBarrier2(c, &d);
}
static void draw_back(VkCommandBuffer c, frame_data f, int sky, int listed, draw_count *n)
{
    const draw_view *v = &g_back; const VkImageAspectFlags ca = VK_IMAGE_ASPECT_COLOR_BIT; const float tan_x = v->tan_y * g_mw / g_mh; int i, *first = g_first + (VIEWS - 1) * (g_s.nkinds * 4 + 4), count; plane see[5];
    if (!mirror_targets()) { g_backs = 0; return; }
    for (i = 0; i < 3; i++) f.view_proj[4 * i] = v->right[i] / tan_x, f.view_proj[4 * i + 1] = v->up[i] / v->tan_y, f.view_proj[4 * i + 2] = 0, f.view_proj[4 * i + 3] = v->fwd[i], f.eye[i] = v->eye[i], f.right[i] = v->right[i] * tan_x, f.up[i] = v->up[i] * v->tan_y, f.fwd[i] = v->fwd[i];
    f.view_proj[12] = -dot(v->eye, v->right) / tan_x, f.view_proj[13] = -dot(v->eye, v->up) / v->tan_y, f.view_proj[14] = 2, f.view_proj[15] = -dot(v->eye, v->fwd);
    sight(v, tan_x, see), count = gather(v->eye, 0, see, 5, first, (instance *)g_f->inst.map, listed) - listed, new_numbers(c, &f);
    memcpy(g_plant_eye, v->eye, 12), memcpy(g_plant_see, see, sizeof g_plant_see), g_plant_far = 383;
    turn(c, g_mcolor.i, ca, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL), turn(c, g_mview.i, ca, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL), turn(c, g_mdepth.i, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
    {
        NEW(VkRenderingAttachmentInfo, a, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingAttachmentInfo, z, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO);
        a.imageView = g_mcolor.v, a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, a.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT, a.resolveImageView = g_mview.v, a.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, a.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, a.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        memcpy(a.clearValue.color.float32, f.fog_col, 12), a.clearValue.color.float32[3] = 1, z.imageView = g_mdepth.v, z.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, z.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, z.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        draw_into(c, g_mw, g_mh, &a, &z), g_in_mirror = 1, draw_all(c, first, sky, count, n), g_in_mirror = 0, vkCmdEndRendering(c);
    }
    turn(c, g_mview.i, ca, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void draw_stage_from(float turn, float down) { g_sfrom[0] = turn, g_sfrom[1] = down; }
int draw_stage(const car *c)
{
    wr2_mesh_vertex *v; int i, k, j, m, n = 0, room = 6; const float around = 1.15f; float lo[3] = {0}, hi[3] = {0};
    if (g_nspart || g_spic[0].i) up_send(), vkDeviceWaitIdle(g_dev);      /* nothing may still use the old one, waiting uploads included */
    g_nspart = 0;
    if (!c || g_lost) return 0;
    for (i = 0; i < 5; i++) if ((m = i ? c->wheel[i - 1].mesh : 0) >= 0 && m < c->nmeshes) room += c->mesh[m].nverts;
    if (room > g_sroom) { g_sroom = room * 3 / 2, g_svert = make_buffer((VkDeviceSize)g_sroom * sizeof *v, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, 1); if (!g_svert.b) { g_sroom = 0; return 0; } }
    for (i = 0; i < KEPT - 3; i++) {
        const wr2_picture *p = &c->picture[i]; target *t = &g_spic[i];
        g_fpic[i + 2] = g_fpic[0], drop_target(t);
        if (i >= c->npictures || p->levels < 1 || weight(p) > STAGE) continue;
        if (!make_target2(t, p->w, p->h, p->levels, 1, format_of(p), VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT) || !up_room(weight(p))) { drop_target(t); continue; }
        copy_in(t->i, p), g_fpic[i + 2].imageView = t->v;
    }
    for (v = (wr2_mesh_vertex *)g_svert.map, n = 6, i = 0; i < 5; i++) {
        const car_wheel *w = i ? &c->wheel[i - 1] : NULL; const car_mesh *q; const float s = w && w->mirrored ? -1.f : 1.f;
        if ((m = w ? w->mesh : 0) < 0 || m >= c->nmeshes) continue;
        for (q = &c->mesh[m], k = 0; k < q->nparts && g_nspart < COUNT(g_spart); k++) {
            const car_part *p = &q->part[k]; turned *l = &g_spart[g_nspart].look;
            g_spart[g_nspart].first = n + p->first, g_spart[g_nspart++].count = p->count, memset(l, 0, sizeof *l);
            memcpy(l->colour, p->colour, 12), l->colour[3] = 1 - p->clear, l->picture = p->picture >= 0 && p->picture < KEPT - 3 ? p->picture + 2 : 0, l->surface = p->surface, l->cut = p->cut;
            l->special = p->special > 0 && p->special <= KEPT - 3 && p->surface == SURFACE_PAINT ? (uint32_t)p->special + 1 : 0, memcpy(l->premix, p->premix, 12);
        }
        for (k = 0; k < q->nverts; k++) {
            wr2_mesh_vertex o = q->vert[s < 0 ? k / 3 * 3 + 2 - k % 3 : k];                         /* a mirrored wheel is turned inside out */
            o.pos[0] *= s, o.normal[0] *= s;
            if (w) o.pos[0] += w->at[0], o.pos[1] += w->radius, o.pos[2] += w->at[2];
            for (j = 0; j < 3; j++) lo[j] = SDL_min(lo[j], o.pos[j]), hi[j] = SDL_max(hi[j], o.pos[j]);
            v[n + k] = o;
        }
        n += q->nverts;
    }
    for (k = 0; k < 6; k++) { static const uint8_t at[6][2] = {{0, 0}, {1, 0}, {0, 1}, {0, 1}, {1, 0}, {1, 1}}; memset(&v[k], 0, sizeof *v), v[k].uv[0] = at[k][0], v[k].uv[1] = at[k][1], v[k].pos[0] = around * (at[k][0] ? hi[0] : lo[0]), v[k].pos[1] = .1f, v[k].pos[2] = around * (at[k][1] ? hi[2] : lo[2]); }
    g_slong = SDL_max(hi[2], -lo[2]), g_shigh = hi[1], g_scorners = n, g_fold[0] = g_fold[1] = 0;
    return g_nspart > 0;
}
static int stage_targets(int w, int h)                   /* the view as large as it is shown */
{
    if (w == g_sw && h == g_sh) return 1;
    vkDeviceWaitIdle(g_dev), g_sw = g_sh = 0;
    if (!make_target2(&g_sview, w, h, 1, 1, FORMAT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT) || !make_target2(&g_scolor, w, h, 1, 1, FORMAT, SAMPLES, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_ASPECT_COLOR_BIT)
        || !make_target2(&g_sdepth, w, h, 1, 1, VK_FORMAT_D32_SFLOAT, SAMPLES, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT)) return 0;
    g_sw = w, g_sh = h, g_fpic[DRAW_STAGE].imageView = g_sview.v, g_fold[0] = g_fold[1] = 0;
    return 1;
}
static void draw_turning(VkCommandBuffer c, int k)
{
    const VkImageAspectFlags ca = VK_IMAGE_ASPECT_COLOR_BIT; const VkDeviceSize zero = 0; const float turn = g_sfrom[0] * 3.14159265f / 180, down = g_sfrom[1] * 3.14159265f / 180, tan_y = .2f, tan_x = tan_y * g_sw / g_sh; int i, pass; turned l = {0};
    NEW(VkRenderingAttachmentInfo, a, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingAttachmentInfo, z, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingInfo, r, VK_STRUCTURE_TYPE_RENDERING_INFO); VkViewport vp = {0};
    barrier(c, g_sview.i, ca, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    barrier(c, g_scolor.i, ca, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
    barrier(c, g_sdepth.i, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT);
    a.imageView = g_scolor.v, a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, a.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT, a.resolveImageView = g_sview.v, a.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, a.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, a.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    z.imageView = g_sdepth.v, z.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, z.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, z.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    r.renderArea.extent.width = g_sw, r.renderArea.extent.height = g_sh, r.layerCount = 1, r.colorAttachmentCount = 1, r.pColorAttachments = &a, r.pDepthAttachment = &z, vp.y = (float)g_sh, vp.width = (float)g_sw, vp.height = -(float)g_sh, vp.maxDepth = 1;
    vkCmdBeginRendering(c, &r), vkCmdSetViewport(c, 0, 1, &vp), vkCmdSetScissor(c, 0, 1, &r.renderArea), vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_flayout, 0, 1, &g_fset[k], 0, NULL), vkCmdBindVertexBuffers(c, 0, 1, &g_svert.b, &zero);
    l.view[0] = sinf(turn), l.view[1] = cosf(turn), l.view[2] = g_shigh * .45f, l.view[3] = SDL_max(g_slong * .98f / tan_x, g_shigh * .75f / tan_y) + g_slong * .5f, l.lens[0] = tan_x, l.lens[1] = tan_y, l.lens[2] = sinf(down), l.lens[3] = cosf(down);
    for (pass = 0; pass < 3; pass++) {                   /* its shadow, the car, its windows */
        vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_spipe[pass != 1]), vkCmdSetCullMode(c, pass ? VK_CULL_MODE_FRONT_BIT : VK_CULL_MODE_NONE);
        if (!pass) { l.surface = 9, vkCmdPushConstants(c, g_flayout, STAGES, 0, sizeof l, &l), vkCmdDraw(c, 6, 1, 0, 0); continue; }
        for (i = 0; i < g_nspart; i++) if ((g_spart[i].look.colour[3] < 1) == (pass == 2)) {
            turned q = g_spart[i].look; memcpy(q.view, l.view, 32), vkCmdPushConstants(c, g_flayout, STAGES, 0, sizeof q, &q), vkCmdDraw(c, g_spart[i].count, 1, g_spart[i].first, 0);
        }
    }
    vkCmdEndRendering(c);
    barrier(c, g_sview.i, ca, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT);
}
void draw_over(const draw_quad *q, int n) { g_quad = q, g_nquads = n; }
/* the quads into the finished picture, clear = on black; then it is ready to be shown. The frame's last use of its set is over (its fence) */
static void finish(VkCommandBuffer c, int clear)
{
    const int k = g_f == &g_frames[1]; int i;
    if (g_nquads || clear) {
        NEW(VkRenderingAttachmentInfo, a, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingInfo, r, VK_STRUCTURE_TYPE_RENDERING_INFO); VkViewport vp = {0};
        int sw = 0, sh = 0, stage;
        for (i = 0; i < g_nquads; i++) if (g_quad[i].picture == DRAW_STAGE) sw = SDL_max(sw, (int)(g_quad[i].x1 - g_quad[i].x0)), sh = SDL_max(sh, (int)(g_quad[i].y1 - g_quad[i].y0));
        stage = g_nspart && sw >= 8 && sh >= 8 && sw <= 8192 && sh <= 8192 && stage_targets(sw, sh);
        if (clear) barrier(c, g_flat.i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
        else barrier(c, g_flat.i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
        a.imageView = g_flat.v, a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, a.loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD, a.storeOp = VK_ATTACHMENT_STORE_OP_STORE, a.clearValue.color.float32[3] = 1;
        r.renderArea.extent.width = g_w, r.renderArea.extent.height = g_h, r.layerCount = 1, r.colorAttachmentCount = 1, r.pColorAttachments = &a, vp.width = (float)g_w, vp.height = (float)g_h, vp.maxDepth = 1;
        if (g_fold[k] < g_nfpic) {
            NEW(VkWriteDescriptorSet, w, VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            w.dstSet = g_fset[k], w.dstBinding = 1, w.dstArrayElement = g_fold[k], w.descriptorCount = g_nfpic - g_fold[k], w.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, w.pImageInfo = g_fpic + g_fold[k];
            vkUpdateDescriptorSets(g_dev, 1, &w, 0, NULL), g_fold[k] = g_nfpic;
        }
        if (stage) draw_turning(c, k);
        vkCmdBeginRendering(c, &r), vkCmdSetViewport(c, 0, 1, &vp), vkCmdSetScissor(c, 0, 1, &r.renderArea), vkCmdSetCullMode(c, VK_CULL_MODE_NONE), vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_fpipe), vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_flayout, 0, 1, &g_fset[k], 0, NULL);
        for (i = 0; i < g_nquads; i++) {
            const draw_quad *q = &g_quad[i]; if (q->picture == DRAW_STAGE && !stage) continue;
            flat f = {{q->x0 * 2 / g_w - 1, q->y0 * 2 / g_h - 1, q->x1 * 2 / g_w - 1, q->y1 * 2 / g_h - 1}, {q->u0, q->v0, q->u1, q->v1}, {0}, {0}, {sinf(q->turn), cosf(q->turn), q->about[0] * 2 / g_w - 1, q->about[1] * 2 / g_h - 1}, 0, (float)g_w / g_h};
            memcpy(f.top, q->top, 16), memcpy(f.bottom, q->bottom, 16), f.picture = q->picture > 0 && q->picture < g_nfpic ? q->picture : 0;
            vkCmdPushConstants(c, g_flayout, STAGES, 0, sizeof f, &f), vkCmdDraw(c, 6, 1, 0, 0);
        }
        vkCmdEndRendering(c), g_nquads = 0;
    }
    barrier(c, g_flat.i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
}
void draw_plain(void)
{
    if (g_lost) return;
    g_f = &g_frames[g_nframe++ & 1];
    if (!up_send() || vkWaitForFences(g_dev, 1, &g_f->done, VK_TRUE, UINT64_MAX) || !begin(g_f->pool, g_f->c)) { g_lost = 1; return; }
    g_f->timed = 0, finish(g_f->c, 1);
}
static VkSampler g_biased;
void draw_inner(float part) { g_inner = SDL_clamp(part, .4f, 1.f); }
void draw_frame(const draw_view *v, int sky, draw_count *n)
{
    draw_view able = *v;
    frame_data f = {0}; const wr2_sky *k = &g_s.sky[sky]; float tan_x = v->tan_y * g_w / g_h, znear = v->look == LOOK_ORIGINAL ? 2 : 1.2f /* NEAR */; int i, count, listed; uint32_t q; VkCommandBuffer c; plane see[5];
    memset(n, 0, sizeof *n);
    if (g_lost) return;
    if (!g_rays) able.look &= ~LOOK_RAYS;
    if (able.look && able.wide > 0) able.look |= LOOK_STEADY;
    v = &able, f.spare = g_drawings;
    q = 2 * (g_nframe & 1), g_f = &g_frames[g_nframe++ & 1], c = g_f->c;
    if (!up_send() || vkWaitForFences(g_dev, 1, &g_f->done, VK_TRUE, UINT64_MAX)) { g_lost = 1; return; }
    if (g_f->timed) { uint64_t t[2]; if (!vkGetQueryPoolResults(g_dev, g_query, q, 2, sizeof t, t, 8, VK_QUERY_RESULT_64_BIT)) n->gpu_ms = (t[1] - t[0]) * (double)g_prop.limits.timestampPeriod / 1e6; }
    for (i = 0; i < 3; i++) {                            /* row vectors; z' = near, w' = distance */
        f.view_proj[4 * i] = v->right[i] / tan_x, f.view_proj[4 * i + 1] = v->up[i] / v->tan_y, f.view_proj[4 * i + 3] = v->fwd[i];
        f.eye[i] = v->eye[i], f.sun_dir[i] = g_s.sun[i], f.sun_col[i] = k->sun[i], f.ambient[i] = k->ambient[i], f.fog_col[i] = k->fog[i];
        f.right[i] = v->right[i] * tan_x, f.up[i] = v->up[i] * v->tan_y, f.fwd[i] = v->fwd[i];
    }
    for (i = 0; i < 2; i++) g_puff_light[i] = v->look == LOOK_ORIGINAL && !g_s.game && k->puffs == 3 ? 0x1000000u | (uint32_t)(k->puff[i][0] * 255 + .5f) << 16 | (uint32_t)(k->puff[i][1] * 255 + .5f) << 8 | (uint32_t)(k->puff[i][2] * 255 + .5f) : 0;
    f.view_proj[12] = -dot(v->eye, v->right) / tan_x, f.view_proj[13] = -dot(v->eye, v->up) / v->tan_y, f.view_proj[14] = znear, f.view_proj[15] = -dot(v->eye, v->fwd);
    if (g_s.game == 2 && v->look) {       /* made for a picture without exposure, and we take the sky's light from the horizon: both as bright as in the other game */
        static const float sun_[3] = {.552f, .53f, .50f}; const float up = .76f / SDL_max(f.fog_col[0] * .3f + f.fog_col[1] * .5f + f.fog_col[2] * .2f, .2f);
        for (i = 0; i < 3; i++) f.sun_col[i] *= sun_[i], f.fog_col[i] = SDL_min(f.fog_col[i] * up, .95f);
    }
    f.eye[3] = 1 / (!v->look && !g_s.game ? v->reach * (7143 / 14000.f) : v->reach) /* the original's haze is twice as near */, f.right[3] = v->time, f.wind[0] = 1, f.wind[2] = .3f;
    if (v->look && v->air) {                             /* what the sky takes away: the sun goes, haze comes and has no colour */
        const float falls = v->look & LOOK_RAIN ? v->air->rain : 0, wet = v->look & LOOK_RAIN ? v->air->wet : 0, grey = (f.fog_col[0] * .3f + f.fog_col[1] * .5f + f.fog_col[2] * .2f) * .86f; const float over = SDL_max(SDL_min(falls * 1.6f, 1), v->look & LOOK_RAIN ? v->air->cover : 0);
        f.wind[0] = v->air->wind[0], f.wind[1] = v->air->wind[1], f.wind[2] = v->air->force, f.wind[3] = v->air->blown, f.rain[0] = falls, f.rain[1] = wet, f.rain[2] = over, f.rain[3] = v->look & LOOK_DROPS && v->ndrops > 0 ? 1.f : 0;
        for (i = 0; i < 3; i++) f.sun_col[i] *= 1 - .62f * over, f.fog_col[i] += (grey * (i == 2 ? 1.05f : 1) - f.fog_col[i]) * over * .85f, f.moves[i] = v->moves[i];
        f.snow[0] = v->look & LOOK_RAIN ? v->air->snow : 0, f.snow[1] = v->look & LOOK_RAIN ? v->air->white : 0;
        f.snow[2] = v->look & LOOK_RAIN ? v->air->fog : 0, f.snow[3] = v->look & LOOK_ALIVE ? v->air->sand : 0;
        for (i = 0; i < 3; i++) f.fog_col[i] *= 1 + .12f * f.snow[0], f.sun_col[i] *= 1 - .55f * f.snow[2];
        f.eye[3] *= 1 + .75f * falls + 1.9f * f.snow[0] /* the original: 2.7 times as dense as in the rain */, memcpy(f.rings, v->air->ring, sizeof f.rings);
    }
    if (v->look && v->day & DAY_LAND && g_horizon && v->night <= 0) {        /* as the picture of its sky is */
        if (g_mood == 1) { const float grey = f.fog_col[0] * .3f + f.fog_col[1] * .5f + f.fog_col[2] * .2f; f.rain[2] = SDL_max(f.rain[2], .55f), f.sun_col[2] *= .90f; for (i = 0; i < 3; i++) f.fog_col[i] += (grey * .96f - f.fog_col[i]) * .4f; }
        if (g_mood == 2) f.eye[3] *= 1.7f;
        if (g_mood == 3) f.sun_col[0] *= 1.06f, f.sun_col[2] *= .80f, f.fog_col[0] = SDL_min(f.fog_col[0] * 1.10f, .95f), f.fog_col[2] *= .90f;
        if (g_mood == 4) f.sun_col[2] *= 1.04f, f.fog_col[0] *= .93f;
    }
    if (v->look && g_nice1 && v->night <= 0) f.night[2] = v->day & DAY_LAND ? (float)g_horizon : 0, f.night[3] = (float)(v->day & (DAY_TUNNELS | DAY_ROCK));
    if (v->look && !g_nice1) f.night[3] = (float)(v->day & DAY_TUNNELS);
    if (v->look && v->filter > 0 && g_filter && v->night <= 0) {        /* less of it under clouds */
        const float over = v->look & LOOK_RAIN && v->air ? SDL_max(SDL_min(v->air->rain * 1.6f, 1), v->air->cover) : 0, much = FILTER[g_filter - 1].much[v->filter > 1] * (1 - .5f * SDL_clamp(over, 0, 1));
        for (i = 0; i < 3; i++) f.tint_low[i] = FILTER[g_filter - 1].low[i] * much, f.tint_high[i] = FILTER[g_filter - 1].high[i] * much;
        f.tint_low[3] = FILTER[g_filter - 1].contrast * much * .96f, f.tint_high[3] = FILTER[g_filter - 1].colour * much;
    }
#define HEAVEN .22f                                       /* so bright are the pictures of N.I.C.E. 1's night; as in modern.hlsl */
    if (v->look & LOOK_NIGHT && v->night > 0) {          /* the moon stands where the sun stood: the shadows painted into the ground stay right */
        static const float moon[3] = {.172f, .190f, .218f}, haze_[3] = {.138f, .160f, .200f}; const float gone = f.rain[2];
        for (i = 0; i < 3; i++) f.sun_col[i] += (moon[i] * (1 - .35f * gone) - f.sun_col[i]) * v->night, f.fog_col[i] += (haze_[i] * (1 + .2f * gone) - f.fog_col[i]) * v->night, memcpy(f.stars[i], v->stars[i], 12);
        f.night[0] = v->night;
        if (v->heaven > 0 && v->heaven < 3 && g_heaven[v->heaven - 1].picture) for (f.night[1] = (float)g_heaven[v->heaven - 1].picture, i = 0; i < 3; i++) f.fog_col[i] += (sqrtf(g_heaven[v->heaven - 1].haze[i] * HEAVEN) - f.fog_col[i]) * .7f * (1 - gone);
    }
    g_full = (v->look & LOOK_TREES) != 0, g_scenic = v->look && v->scenic;
    sight(v, tan_x, see), count = n->objects = gather(v->eye, 0, see, 5, g_first, (instance *)g_f->inst.map, 0);
    {   /* reckoned smaller, pictures must be looked at as finely as in the whole size */
        const float part = v->look & LOOK_STEADY ? g_inner : 1; const float bias = part < 1 ? log2f(part) : 0;
        g_rw = SDL_max((int)(g_w * part + .5f), 8), g_rh = SDL_max((int)(g_h * part + .5f), 8);
        if (bias != g_bias) {
            VkSampler s = VK_NULL_HANDLE; VkDescriptorImageInfo in = {0}; VkWriteDescriptorSet w[2]; VkSamplerCreateInfo how = g_how;
            how.mipLodBias = bias, vkDeviceWaitIdle(g_dev);
            if (vkCreateSampler(g_dev, &how, NULL, &s)) { g_lost = 1; return; }
            for (memset(w, 0, sizeof w), in.sampler = s, i = 0; i < 2; i++) w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, w[i].dstSet = g_frames[i].set, w[i].dstBinding = 2, w[i].descriptorCount = 1, w[i].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, w[i].pImageInfo = &in;
            vkUpdateDescriptorSets(g_dev, 2, w, 0, NULL);
            if (g_biased) vkDestroySampler(g_dev, g_biased, NULL);
            g_biased = s, g_bias = bias;
        }
    }
    if (v->look && (g_bigw != g_w || g_bigh != g_h || g_bigrw != g_rw) && (vkDeviceWaitIdle(g_dev), !modern_targets())) { g_lost = 1; return; }
    for (i = 0; i < g_nthings; i++) { instance *t = (instance *)g_f->inst.map + g_s.nobjs * VIEWS + i; memcpy(t->m, g_thing[i].at, sizeof t->m), t->shade = 0; }
    listed = count;
    if (v->look) {
        listed = cascades(v, tan_x, &f, sky, count), remember_frame(v, tan_x, &f), through_lens(v, &f), f.eyes[0] = -4 - 3 * f.night[0] - .8f * f.rain[2] * (1 - f.night[0]) /* measured in all sceneries: the open is brighter than that, all tunnels are darker */, f.eyes[1] = g_awake ? SDL_clamp(v->passed, 0, .25f) : -1;
    } else g_history = g_awake = g_lensed = 0;
    g_plain = !v->look;
    if (g_plain) under_cars(&f, sky), memcpy(g_plant_eye, v->eye, 12), memcpy(g_plant_see, see, sizeof g_plant_see), g_plant_far = 1280;
    f.cast_info[2] = (uint32_t)g_envpic, f.cast_info[3] = (uint32_t)g_nosunpic;
    memcpy(f.plant_uv, g_plant_uv, sizeof f.plant_uv);
    for (i = 0; i < 4; i++) f.plant_size[i][0] = g_plant_size[i][0], f.plant_size[i][1] = g_plant_size[i][1];
    memcpy(g_f->data.map, &f, sizeof f);
    if (g_fx && g_fxfirst[EFFECT_KINDS] > 0) {
        if (!g_f->fx.b) g_f->fx = make_buffer(EFFECT_CORNERS * sizeof(effect_corner), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, 1);
        if (g_f->fx.b) memcpy(g_f->fx.map, g_fx, (size_t)g_fxfirst[EFFECT_KINDS] * sizeof *g_fx);
    }


    if (!begin(g_f->pool, c)) { g_lost = 1; return; }
    if (g_query) vkCmdResetQueryPool(c, g_query, q, 2), vkCmdWriteTimestamp2(c, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, g_query, q);
    new_shapes(c);
    if (v->look) draw_modern(c, v, &f, see, n);
    else draw_casts(c, &f, n), draw_original(c, &f, sky, count, n);
    if (g_backs) draw_back(c, f, sky, listed, n);
    if (g_query) vkCmdWriteTimestamp2(c, VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, g_query, q + 1), g_f->timed = 1;
    finish(c, 0);
}

int draw_show(void)
{
    uint32_t i; VkResult r = VK_ERROR_OUT_OF_DATE_KHR; VkImageBlit b; int tries; NEW(VkPresentInfoKHR, p, VK_STRUCTURE_TYPE_PRESENT_INFO_KHR);
    if (g_lost) return 0;
    for (tries = 0; tries < 3 && r == VK_ERROR_OUT_OF_DATE_KHR; tries++) if (g_swap || swapchain()) { r = vkAcquireNextImageKHR(g_dev, g_swap, UINT64_MAX, g_f->got, VK_NULL_HANDLE, &i); if (r == VK_ERROR_OUT_OF_DATE_KHR && !swapchain()) break; }
    if (r && r != VK_SUBOPTIMAL_KHR) return submit(g_f->c, g_f->done, VK_NULL_HANDLE, VK_NULL_HANDLE);          /* nothing to show it in, for now */
    memset(&b, 0, sizeof b), b.srcSubresource.aspectMask = b.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, b.srcSubresource.layerCount = b.dstSubresource.layerCount = 1;
    b.srcOffsets[1].x = g_w, b.srcOffsets[1].y = g_h, b.dstOffsets[1].x = g_extent.width, b.dstOffsets[1].y = g_extent.height, b.srcOffsets[1].z = b.dstOffsets[1].z = 1;
    barrier(g_f->c, g_shown[i], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_BLIT_BIT, 0, VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    vkCmdBlitImage(g_f->c, g_flat.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_shown[i], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &b, VK_FILTER_LINEAR);
    barrier(g_f->c, g_shown[i], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, 0, 0);
    if (!submit(g_f->c, g_f->done, g_f->got, g_drawn[i])) return 0;
    p.waitSemaphoreCount = 1, p.pWaitSemaphores = &g_drawn[i], p.swapchainCount = 1, p.pSwapchains = &g_swap, p.pImageIndices = &i, r = vkQueuePresentKHR(g_queue, &p);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) swapchain();
    else if (r) g_lost = 1;
    return !g_lost;
}

int draw_picture(const char *path)
{
    static buffer b; static VkDeviceSize room; VkBufferImageCopy c; int x, y, k, ok, row = (g_w * 3 + 3) & ~3; uint8_t h[54] = {'B', 'M'}, *l; FILE *f;
    if (g_lost) return 0;
    if (path) {
        if (room < (VkDeviceSize)g_w * g_h * 4) room = (VkDeviceSize)g_w * g_h * 4, b = make_buffer(room, VK_BUFFER_USAGE_TRANSFER_DST_BIT, 1);
        if (!b.b) { room = 0, submit(g_f->c, g_f->done, VK_NULL_HANDLE, VK_NULL_HANDLE); return 0; }
        memset(&c, 0, sizeof c), c.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, c.imageSubresource.layerCount = 1, c.imageExtent.width = g_w, c.imageExtent.height = g_h, c.imageExtent.depth = 1;
        vkCmdCopyImageToBuffer(g_f->c, g_flat.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, b.b, 1, &c);
        {
            NEW(VkMemoryBarrier2, m, VK_STRUCTURE_TYPE_MEMORY_BARRIER_2); NEW(VkDependencyInfo, d, VK_STRUCTURE_TYPE_DEPENDENCY_INFO);
            m.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT, m.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT, m.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT, m.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT, d.memoryBarrierCount = 1, d.pMemoryBarriers = &m, vkCmdPipelineBarrier2(g_f->c, &d);
        }
    }
    if (!submit(g_f->c, g_f->done, VK_NULL_HANDLE, VK_NULL_HANDLE) || vkWaitForFences(g_dev, 1, &g_f->done, VK_TRUE, UINT64_MAX)) { g_lost = 1; return 0; }
    if (!path) return 1;
    if (!(l = calloc(row, 1)) || !(f = fopen(path, "wb"))) { free(l); return 0; }
#define PUT(at, v) for (k = 0; k < 4; k++) h[(at) + k] = (uint8_t)((unsigned)(v) >> 8 * k)
    PUT(2, 54 + row * g_h); PUT(10, 54); PUT(14, 40); PUT(18, g_w); PUT(22, g_h); h[26] = 1, h[28] = 24;
    fwrite(h, sizeof h, 1, f);
    for (y = g_h - 1; y >= 0; y--) { const uint8_t *p = (uint8_t *)b.map + (size_t)y * g_w * 4; for (x = 0; x < g_w; x++) l[3 * x] = p[4 * x + 2], l[3 * x + 1] = p[4 * x + 1], l[3 * x + 2] = p[4 * x]; fwrite(l, row, 1, f); }
    ok = !ferror(f), fclose(f), free(l);
    return ok;
}
