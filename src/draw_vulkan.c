/* SPDX-License-Identifier: GPL-3.0-or-later
 * openWR2CE - the scenery with Vulkan 1.3. Depth runs backwards (1 near, 0 far away). All pictures lie in one array,
 * all materials in one buffer; a draw call only names its material. */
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
#include "shader_spv.h"
#define SAMPLES VK_SAMPLE_COUNT_4_BIT
#define PICTURES 4096
#define FORMAT VK_FORMAT_R8G8B8A8_UNORM
#define COUNT(a) (int)(sizeof(a) / sizeof *(a))
#define NEW(type, name, ...) type name = {__VA_ARGS__}

#define INSTANCE_CALLS(X) X(vkDestroyInstance) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceFeatures2) X(vkGetPhysicalDeviceMemoryProperties) \
    X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr)
#define SURFACE_CALLS(X) X(vkGetPhysicalDeviceSurfaceSupportKHR) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) X(vkGetPhysicalDeviceSurfaceFormatsKHR)
#define DEVICE_CALLS(X) X(vkGetDeviceQueue) X(vkCreateBuffer) X(vkDestroyBuffer) X(vkCreateImage) X(vkDestroyImage) X(vkCreateImageView) X(vkDestroyImageView) X(vkGetBufferMemoryRequirements) \
    X(vkGetImageMemoryRequirements) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory) X(vkBindBufferMemory) X(vkBindImageMemory) X(vkCreateSampler) X(vkCreateDescriptorSetLayout) \
    X(vkCreateDescriptorPool) X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCreatePipelineLayout) X(vkCreateShaderModule) X(vkDestroyShaderModule) X(vkCreateGraphicsPipelines) \
    X(vkCreateCommandPool) X(vkResetCommandPool) X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCreateFence) X(vkWaitForFences) X(vkResetFences) X(vkCreateSemaphore) \
    X(vkDestroySemaphore) X(vkQueueSubmit2) X(vkDeviceWaitIdle) X(vkCreateQueryPool) X(vkGetQueryPoolResults) X(vkCmdResetQueryPool) X(vkCmdWriteTimestamp2) X(vkCmdPipelineBarrier2) \
    X(vkCmdCopyBuffer) X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer) X(vkCmdBlitImage) X(vkCmdBeginRendering) X(vkCmdEndRendering) X(vkCmdSetViewport) X(vkCmdSetScissor) \
    X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) X(vkCmdBindVertexBuffers) X(vkCmdBindIndexBuffer) X(vkCmdPushConstants) X(vkCmdDraw) X(vkCmdDrawIndexed)
#define SHOW_CALLS(X) X(vkCreateSwapchainKHR) X(vkDestroySwapchainKHR) X(vkGetSwapchainImagesKHR) X(vkAcquireNextImageKHR) X(vkQueuePresentKHR)
#define DECLARE(f) static PFN_##f f;
DECLARE(vkGetInstanceProcAddr) DECLARE(vkCreateInstance) DECLARE(vkEnumerateInstanceVersion)
INSTANCE_CALLS(DECLARE) SURFACE_CALLS(DECLARE) DEVICE_CALLS(DECLARE) SHOW_CALLS(DECLARE)

typedef struct { float view_proj[16], eye[4], sun_dir[4], sun_col[4], ambient[4], fog_col[4], right[4], up[4], fwd[4]; } frame_data;
typedef struct { float layer[6][4]; int mode, leaves, cut; float gain, diffuse[4]; uint32_t tex[3], pad; } material;
typedef struct { float m[3][4], shade; } instance;
typedef struct { VkBuffer b; char *map; } buffer;
typedef struct { VkImage i; VkImageView v; VkDeviceMemory m; } target;
typedef struct { VkDeviceMemory m; VkDeviceSize size, used; uint32_t type; int image; char *map; } block;
typedef struct { int nparts, base, first, mat; wr2_mesh_part *part; float radius; } mesh;    /* base: its first vertex, first: its first index */
typedef struct { int first, count, mat; } run;
typedef struct { VkCommandPool pool; VkCommandBuffer c; VkFence done; VkSemaphore got; buffer data, inst; VkDescriptorSet set; int timed; } frame;

static VkInstance g_vk;
static VkPhysicalDevice g_gpu;
static VkPhysicalDeviceProperties g_prop;
static VkPhysicalDeviceMemoryProperties g_memory;
static VkDevice g_dev;
static VkQueue g_queue; static uint32_t g_family;
static VkSurfaceKHR g_surface;
static VkSwapchainKHR g_swap; static VkImage g_shown[8]; static VkSemaphore g_drawn[8]; static uint32_t g_nshown; static VkExtent2D g_extent;
static block g_block[64]; static int g_nblocks;
static target g_color, g_flat, g_depth;
static VkSampler g_smp;
static VkDescriptorSetLayout g_set; static VkPipelineLayout g_layout; static VkPipeline g_pipe[4];  /* ground, objects, sky, water */
static frame g_frames[2], *g_f; static unsigned g_nframe;
static VkQueryPool g_query;
static int g_w, g_h, g_lost;

static VkCommandPool g_up_pool; static VkCommandBuffer g_up; static VkFence g_up_done; static buffer g_stage; static VkDeviceSize g_staged; static int g_up_open;  /* uploads while loading */
#define STAGE (64u << 20)
static VkDescriptorPool g_pool;
static VkDescriptorImageInfo *g_pic; static int g_npic;

static wr2_scenery g_s;                                  /* objects, materials, light; not the vertices */
static buffer g_vert, g_index, g_mvert, g_mindex, g_mats;
static run *g_run; static int g_nrun;
static mesh *g_mesh;
static int *g_first, *g_slot, g_skymat;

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
        NEW(VkMemoryAllocateInfo, a, VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO); a.allocationSize = b->size, a.memoryTypeIndex = type;
        if (vkAllocateMemory(g_dev, &a, NULL, &b->m)) return NULL;
    }
    if (want & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT && vkMapMemory(g_dev, b->m, 0, VK_WHOLE_SIZE, 0, (void **)&b->map)) return NULL;
    g_nblocks++, b->used = r.size, *at = 0;
    return b;
}
static buffer make_buffer(VkDeviceSize size, VkBufferUsageFlags use, int host)
{
    buffer r = {0}; VkMemoryRequirements q; VkDeviceSize at; block *b; NEW(VkBufferCreateInfo, c, VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO);
    c.size = SDL_max(size, 4), c.usage = use;
    if (vkCreateBuffer(g_dev, &c, NULL, &r.b)) { r.b = VK_NULL_HANDLE; return r; }
    vkGetBufferMemoryRequirements(g_dev, r.b, &q);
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

static void barrier(VkCommandBuffer c, VkImage i, VkImageAspectFlags a, VkImageLayout from, VkImageLayout to, VkPipelineStageFlags2 s0, VkAccessFlags2 a0, VkPipelineStageFlags2 s1, VkAccessFlags2 a1)
{
    NEW(VkImageMemoryBarrier2, b, VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2); NEW(VkDependencyInfo, d, VK_STRUCTURE_TYPE_DEPENDENCY_INFO);
    b.srcStageMask = s0, b.srcAccessMask = a0, b.dstStageMask = s1, b.dstAccessMask = a1, b.oldLayout = from, b.newLayout = to, b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, b.image = i;
    b.subresourceRange.aspectMask = a, b.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS, b.subresourceRange.layerCount = 1, d.imageMemoryBarrierCount = 1, d.pImageMemoryBarriers = &b;
    vkCmdPipelineBarrier2(c, &d);
}
static int begin(VkCommandPool p, VkCommandBuffer c)
{
    NEW(VkCommandBufferBeginInfo, b, VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO); b.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    return !vkResetCommandPool(g_dev, p, 0) && !vkBeginCommandBuffer(c, &b);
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
/* number in the array of pictures; 0 = the white one, also for what is not there */
static int add_picture(const wr2_picture *p)
{
    VkFormat f = p->kind == 1 ? VK_FORMAT_BC1_RGBA_UNORM_BLOCK : p->kind == 3 ? VK_FORMAT_BC3_UNORM_BLOCK : VK_FORMAT_B8G8R8A8_UNORM; VkImage i; VkMemoryRequirements r; VkDeviceSize at, all = 0; block *b;
    VkBufferImageCopy c[14]; int k; VkImageView v;
    for (k = 0; k < p->levels; k++) all += (p->size[k] + 15) & ~15;
    if (g_npic >= PICTURES || all > STAGE || !(i = make_image(p->w, p->h, p->levels, f, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT))) return 0;
    vkGetImageMemoryRequirements(g_dev, i, &r);
    if (!(b = place(r, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 1, &at)) || vkBindImageMemory(g_dev, i, b->m, at) || !up_room(all) || !(v = make_view(i, f, VK_IMAGE_ASPECT_COLOR_BIT, p->levels))) { vkDestroyImage(g_dev, i, NULL); return 0; }
    memset(c, 0, sizeof c);
    for (k = 0; k < p->levels; k++) {
        memcpy(g_stage.map + g_staged, p->data[k], p->size[k]), c[k].bufferOffset = g_staged, g_staged += (p->size[k] + 15) & ~15;
        c[k].imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, c[k].imageSubresource.mipLevel = k, c[k].imageSubresource.layerCount = 1, c[k].imageExtent.width = SDL_max(p->w >> k, 1), c[k].imageExtent.height = SDL_max(p->h >> k, 1), c[k].imageExtent.depth = 1;
    }
    barrier(g_up, i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    vkCmdCopyBufferToImage(g_up, g_stage.b, i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, p->levels, c);
    barrier(g_up, i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT);
    g_pic[g_npic].imageView = v, g_pic[g_npic].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    return g_npic++;
}
static int picture(const char *path)
{
    wr2_picture p; int r = 0;
    if (wr2_load_picture(path, &p)) r = add_picture(&p), wr2_free_picture(&p);
    return r;
}

/* ---- start */
static int make_target(target *t, VkFormat f, VkSampleCountFlagBits samples, VkImageUsageFlags use, VkImageAspectFlags a)
{
    VkMemoryRequirements r; NEW(VkMemoryAllocateInfo, m, VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO); int type;
    if (t->v) vkDestroyImageView(g_dev, t->v, NULL);
    if (t->i) vkDestroyImage(g_dev, t->i, NULL);
    if (t->m) vkFreeMemory(g_dev, t->m, NULL);
    memset(t, 0, sizeof *t);
    if (!(t->i = make_image(g_w, g_h, 1, f, samples, use))) return 0;
    vkGetImageMemoryRequirements(g_dev, t->i, &r), m.allocationSize = r.size, type = memory_type(r.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT), m.memoryTypeIndex = type;
    if (type < 0 || vkAllocateMemory(g_dev, &m, NULL, &t->m) || vkBindImageMemory(g_dev, t->i, t->m, 0)) return 0;
    return (t->v = make_view(t->i, f, a, 1)) != VK_NULL_HANDLE;
}
static int targets(void)
{
    return make_target(&g_color, FORMAT, SAMPLES, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_ASPECT_COLOR_BIT)
        && make_target(&g_flat, FORMAT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT)
        && make_target(&g_depth, VK_FORMAT_D32_SFLOAT, SAMPLES, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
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

static VkPipeline pipeline(const uint32_t *vs, size_t nvs, const uint32_t *ps, size_t nps, const VkPipelineVertexInputStateCreateInfo *input, int see_through, int depth_write)
{
    VkPipeline p = VK_NULL_HANDLE; VkShaderModule m[2] = {0}; VkPipelineShaderStageCreateInfo st[2]; VkFormat f = FORMAT; int i;
    static const VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    NEW(VkPipelineInputAssemblyStateCreateInfo, ia, VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO); NEW(VkPipelineViewportStateCreateInfo, vp, VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO);
    NEW(VkPipelineRasterizationStateCreateInfo, rs, VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO); NEW(VkPipelineMultisampleStateCreateInfo, ms, VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO);
    NEW(VkPipelineDepthStencilStateCreateInfo, ds, VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO); NEW(VkPipelineColorBlendStateCreateInfo, cb, VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);
    NEW(VkPipelineDynamicStateCreateInfo, dy, VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO); NEW(VkPipelineRenderingCreateInfo, re, VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO);
    NEW(VkGraphicsPipelineCreateInfo, g, VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO); VkPipelineColorBlendAttachmentState at = {0};
    memset(st, 0, sizeof st);
    for (i = 0; i < 2; i++) {
        NEW(VkShaderModuleCreateInfo, c, VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO); c.codeSize = i ? nps : nvs, c.pCode = i ? ps : vs;
        if (vkCreateShaderModule(g_dev, &c, NULL, &m[i])) return p;
        st[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, st[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT, st[i].module = m[i], st[i].pName = "main";
    }
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, vp.viewportCount = vp.scissorCount = 1, rs.polygonMode = VK_POLYGON_MODE_FILL, rs.cullMode = VK_CULL_MODE_NONE, rs.lineWidth = 1;
    ms.rasterizationSamples = SAMPLES, ms.alphaToCoverageEnable = !see_through;                  /* leaves and fences by coverage */
    ds.depthTestEnable = VK_TRUE, ds.depthWriteEnable = depth_write, ds.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
    at.colorWriteMask = 15, at.blendEnable = see_through, at.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA, at.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, at.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO, at.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    cb.attachmentCount = 1, cb.pAttachments = &at, dy.dynamicStateCount = 2, dy.pDynamicStates = dyn, re.colorAttachmentCount = 1, re.pColorAttachmentFormats = &f, re.depthAttachmentFormat = VK_FORMAT_D32_SFLOAT;
    g.pNext = &re, g.stageCount = 2, g.pStages = st, g.pVertexInputState = input, g.pInputAssemblyState = &ia, g.pViewportState = &vp, g.pRasterizationState = &rs, g.pMultisampleState = &ms, g.pDepthStencilState = &ds, g.pColorBlendState = &cb, g.pDynamicState = &dy, g.layout = g_layout;
    if (vkCreateGraphicsPipelines(g_dev, VK_NULL_HANDLE, 1, &g, NULL, &p)) p = VK_NULL_HANDLE;
    for (i = 0; i < 2; i++) vkDestroyShaderModule(g_dev, m[i], NULL);
    return p;
}
static int pipelines(void)
{
    static const VkVertexInputBindingDescription gb[] = {{0, sizeof(wr2_vertex), VK_VERTEX_INPUT_RATE_VERTEX}}, ob[] = {{0, sizeof(wr2_mesh_vertex), VK_VERTEX_INPUT_RATE_VERTEX}, {1, sizeof(instance), VK_VERTEX_INPUT_RATE_INSTANCE}};
    static const VkVertexInputAttributeDescription ga[] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R8G8B8A8_UNORM, 12}, {2, 0, VK_FORMAT_R32G32_SFLOAT, 16}, {3, 0, VK_FORMAT_R8G8B8A8_UNORM, 24}, {4, 0, VK_FORMAT_R8G8B8A8_UNORM, 28}},
        oa[] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12}, {2, 0, VK_FORMAT_R32G32_SFLOAT, 24}, {3, 0, VK_FORMAT_R32G32B32_SFLOAT, 32}, {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 44},
                {5, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 0}, {6, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 16}, {7, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 32}, {8, 1, VK_FORMAT_R32_SFLOAT, 48}};
    NEW(VkPipelineVertexInputStateCreateInfo, g, VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO); NEW(VkPipelineVertexInputStateCreateInfo, o, VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO); NEW(VkPipelineVertexInputStateCreateInfo, none, VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO);
    g.vertexBindingDescriptionCount = COUNT(gb), g.pVertexBindingDescriptions = gb, g.vertexAttributeDescriptionCount = COUNT(ga), g.pVertexAttributeDescriptions = ga;
    o.vertexBindingDescriptionCount = COUNT(ob), o.pVertexBindingDescriptions = ob, o.vertexAttributeDescriptionCount = COUNT(oa), o.pVertexAttributeDescriptions = oa;
    g_pipe[0] = pipeline(ground_vs, sizeof ground_vs, ground_ps, sizeof ground_ps, &g, 0, 1), g_pipe[1] = pipeline(object_vs, sizeof object_vs, object_ps, sizeof object_ps, &o, 0, 1);
    g_pipe[2] = pipeline(sky_vs, sizeof sky_vs, sky_ps, sizeof sky_ps, &none, 0, 0), g_pipe[3] = pipeline(ground_vs, sizeof ground_vs, ground_ps, sizeof ground_ps, &g, 1, 0);
    return g_pipe[0] && g_pipe[1] && g_pipe[2] && g_pipe[3];
}

/* a card must have Vulkan 1.3, block pictures and the array of pictures; a card of its own is preferred */
static int rate(VkPhysicalDevice d, uint32_t *family)
{
    VkPhysicalDeviceProperties p; VkQueueFamilyProperties q[32]; uint32_t n = COUNT(q), i; VkBool32 shows = VK_TRUE;
    NEW(VkPhysicalDeviceVulkan13Features, f3, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES); NEW(VkPhysicalDeviceVulkan12Features, f2, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES); NEW(VkPhysicalDeviceFeatures2, f, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2);
    vkGetPhysicalDeviceProperties(d, &p);
    if (p.apiVersion < VK_API_VERSION_1_3) return 0;
    f.pNext = &f2, f2.pNext = &f3, vkGetPhysicalDeviceFeatures2(d, &f);
    if (!f3.dynamicRendering || !f3.synchronization2 || !f3.shaderDemoteToHelperInvocation || !f2.runtimeDescriptorArray || !f2.descriptorBindingPartiallyBound || !f.features.samplerAnisotropy || !f.features.textureCompressionBC || !f.features.shaderSampledImageArrayDynamicIndexing) return 0;
    vkGetPhysicalDeviceQueueFamilyProperties(d, &n, q);
    for (i = 0; i < n; i++) if (q[i].queueFlags & VK_QUEUE_GRAPHICS_BIT && (!g_surface || (!vkGetPhysicalDeviceSurfaceSupportKHR(d, i, g_surface, &shows) && shows))) break;
    if (i == n) return 0;
    *family = i;
    return p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 4 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 3 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU ? 1 : 2;
}

int draw_init(void *window, int w, int h, char *why, int nwhy)
{
#ifdef _WIN32
    SDL_SharedObject *lib = SDL_LoadObject("vulkan-1.dll");
#else
    SDL_SharedObject *lib = SDL_LoadObject("libvulkan.so.1");
#endif
    uint32_t version = 0, n = 0, i, family; int best = 0, k; VkPhysicalDevice d[16]; const char *const *ext = NULL; static const char *const show[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME}; const float one = 1;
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
    vkGetPhysicalDeviceProperties(g_gpu, &g_prop), vkGetPhysicalDeviceMemoryProperties(g_gpu, &g_memory);
    {
        NEW(VkPhysicalDeviceVulkan13Features, f3, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES); NEW(VkPhysicalDeviceVulkan12Features, f2, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES);
        NEW(VkDeviceQueueCreateInfo, q, VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO); NEW(VkDeviceCreateInfo, c, VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO); VkPhysicalDeviceFeatures f = {0};
        f3.dynamicRendering = f3.synchronization2 = f3.shaderDemoteToHelperInvocation = VK_TRUE, f2.pNext = &f3, f2.runtimeDescriptorArray = f2.descriptorBindingPartiallyBound = VK_TRUE, f.samplerAnisotropy = f.textureCompressionBC = f.shaderSampledImageArrayDynamicIndexing = VK_TRUE;
        q.queueFamilyIndex = g_family, q.queueCount = 1, q.pQueuePriorities = &one, c.pNext = &f2, c.queueCreateInfoCount = 1, c.pQueueCreateInfos = &q, c.pEnabledFeatures = &f, c.enabledExtensionCount = window ? 1 : 0, c.ppEnabledExtensionNames = show;
        if (vkCreateDevice(g_gpu, &c, NULL, &g_dev)) return fail(why, nwhy, "the graphics card does not start");
    }
    DEVICE_CALLS(LOAD_D)
    if (window) { SHOW_CALLS(LOAD_D) }
    vkGetDeviceQueue(g_dev, g_family, 0, &g_queue);
    {
        VkDescriptorSetLayoutBinding b[4] = {{0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1}, {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}, {2, VK_DESCRIPTOR_TYPE_SAMPLER, 1}, {3, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, PICTURES}};
        VkDescriptorBindingFlags bf[4] = {0, 0, 0, VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT}; VkDescriptorPoolSize size[4]; VkDescriptorSetLayout l[2]; VkPushConstantRange push = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 4}; VkDescriptorSet set[2];
        NEW(VkDescriptorSetLayoutBindingFlagsCreateInfo, fl, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO); NEW(VkDescriptorSetLayoutCreateInfo, c, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO); NEW(VkPipelineLayoutCreateInfo, pl, VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        NEW(VkDescriptorPoolCreateInfo, dp, VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO); NEW(VkDescriptorSetAllocateInfo, da, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO); NEW(VkSamplerCreateInfo, sm, VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO);
        for (k = 0; k < 4; k++) b[k].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, size[k].type = b[k].descriptorType, size[k].descriptorCount = 2 * b[k].descriptorCount;
        fl.bindingCount = 4, fl.pBindingFlags = bf, c.pNext = &fl, c.bindingCount = 4, c.pBindings = b;
        if (vkCreateDescriptorSetLayout(g_dev, &c, NULL, &g_set)) return fail(why, nwhy, "the graphics card refuses the array of pictures");
        pl.setLayoutCount = 1, pl.pSetLayouts = &g_set, pl.pushConstantRangeCount = 1, pl.pPushConstantRanges = &push, dp.maxSets = 2, dp.poolSizeCount = 4, dp.pPoolSizes = size, l[0] = l[1] = g_set;
        sm.magFilter = sm.minFilter = VK_FILTER_LINEAR, sm.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR, sm.anisotropyEnable = VK_TRUE, sm.maxAnisotropy = SDL_min(16.f, g_prop.limits.maxSamplerAnisotropy), sm.maxLod = VK_LOD_CLAMP_NONE;
        if (vkCreatePipelineLayout(g_dev, &pl, NULL, &g_layout) || vkCreateDescriptorPool(g_dev, &dp, NULL, &g_pool) || vkCreateSampler(g_dev, &sm, NULL, &g_smp)) return fail(why, nwhy, "the graphics card refuses a part of the drawing");
        da.descriptorPool = g_pool, da.descriptorSetCount = 2, da.pSetLayouts = l;
        if (vkAllocateDescriptorSets(g_dev, &da, set)) return fail(why, nwhy, "the graphics card refuses the array of pictures");
        g_frames[0].set = set[0], g_frames[1].set = set[1];
    }
    for (k = 0; k < 3; k++) {
        VkCommandPool pool; VkCommandBuffer cb; VkFence done; NEW(VkCommandPoolCreateInfo, c, VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO); NEW(VkCommandBufferAllocateInfo, a, VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO);
        NEW(VkFenceCreateInfo, f, VK_STRUCTURE_TYPE_FENCE_CREATE_INFO); NEW(VkSemaphoreCreateInfo, s, VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO);
        c.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, c.queueFamilyIndex = g_family, a.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, a.commandBufferCount = 1, f.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        if (vkCreateCommandPool(g_dev, &c, NULL, &pool)) return fail(why, nwhy, "out of memory");
        a.commandPool = pool;
        if (vkAllocateCommandBuffers(g_dev, &a, &cb) || vkCreateFence(g_dev, &f, NULL, &done)) return fail(why, nwhy, "out of memory");
        if (k == 2) g_up_pool = pool, g_up = cb, g_up_done = done;
        else { g_frames[k].pool = pool, g_frames[k].c = cb, g_frames[k].done = done, g_frames[k].data = make_buffer(sizeof(frame_data), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, 1); if (vkCreateSemaphore(g_dev, &s, NULL, &g_frames[k].got) || !g_frames[k].data.b) return fail(why, nwhy, "out of memory"); }
    }
    { NEW(VkQueryPoolCreateInfo, q, VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO); q.queryType = VK_QUERY_TYPE_TIMESTAMP, q.queryCount = 4; if (g_prop.limits.timestampComputeAndGraphics) vkCreateQueryPool(g_dev, &q, NULL, &g_query); }
    g_stage = make_buffer(STAGE, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, 1), g_pic = calloc(PICTURES, sizeof *g_pic);
    p.w = p.h = p.levels = 1, p.kind = 4, p.data[0] = (uint8_t *)&white, p.size[0] = 4;
    if (!g_stage.b || !g_pic || (add_picture(&p), g_npic != 1)) return fail(why, nwhy, "out of memory");
    if (!pipelines() || !targets()) return fail(why, nwhy, "the graphics card refuses a part of the drawing");
    return 1;
}
const char *draw_card(void) { return g_prop.deviceName; }
void draw_resize(int w, int h)
{
    if (!g_surface || w < 8 || h < 8 || (w == g_w && h == g_h)) return;
    g_w = w, g_h = h, vkDeviceWaitIdle(g_dev);
    if (!targets()) g_lost = 1;
    if (g_swap) swapchain();
}

/* ---- scenery */
static const wr2_part *g_parts; static const wr2_material *g_smat;
static int water(int mat) { int m = g_smat[mat].mode & 0xf0; return m == 224 || m == 240; }
static int by_material(const void *a, const void *b)
{
    const wr2_part *p = &g_parts[*(const int *)a], *q = &g_parts[*(const int *)b]; int w = water(p->mat) - water(q->mat);
    return w ? w : p->mat != q->mat ? p->mat - q->mat : p->poly - q->poly;
}
static void *grow(void *p, int *room, int need, size_t size)
{
    if (need <= *room) return p;
    *room = SDL_max(need, *room * 2);
    if (!(p = realloc(p, *room * size))) fprintf(stderr, "out of memory\n"), exit(1);
    return p;
}

int draw_scenery(const char *game, const wr2_scenery *s, int *missing)
{
    char path[400]; int i, k, j, n = 0, nmat = s->nmats, rmat = 0, nv = 0, rv = 0, nx = 0, rx = 0, *order = malloc((size_t)s->nparts * sizeof *order + 1), *tex = calloc(s->ntex + 1, sizeof *tex);
    uint32_t *x = malloc((size_t)s->npolys * 12 + 1), *mx = NULL; material *mat = NULL; wr2_mesh_vertex *mv = NULL;
    *missing = 0;
    if (!order || !x || !tex) return 0;
    g_s = *s, g_run = calloc(s->nmats + 1, sizeof *g_run), g_mesh = calloc(s->nkinds + 1, sizeof *g_mesh), g_slot = malloc((size_t)s->nobjs * sizeof *g_slot + 1), g_first = calloc(s->nkinds * 4 + 4, sizeof *g_first);
    if (!g_run || !g_mesh || !g_slot || !g_first) return 0;
    /* all triangles of a material together: a few hundred calls for the whole scenery */
    g_parts = s->part, g_smat = s->mat;
    for (i = 0; i < s->nparts; i++) order[i] = i;
    qsort(order, s->nparts, sizeof *order, by_material);
    for (i = 0; i < s->nparts; i++) {
        const wr2_part *p = &s->part[order[i]];
        if (n + 3 * p->npoly > 3 * s->npolys) break;
        if (!g_nrun || g_run[g_nrun - 1].mat != p->mat) g_run[g_nrun].first = n, g_run[g_nrun].mat = p->mat, g_run[g_nrun++].count = 0;
        memcpy(x + n, s->index + 3 * p->poly, (size_t)p->npoly * 12), n += 3 * p->npoly, g_run[g_nrun - 1].count += 3 * p->npoly;
    }
    g_vert = upload(s->vert, s->nverts * sizeof(wr2_vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT), g_index = upload(x, (size_t)n * 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    free(order), free(x);
    for (i = 0; i < s->ntex; i++) { snprintf(path, sizeof path, "%s/All/Textures/%s.ptx", s->folder, s->tex[i]); if (!(tex[i] = picture(path))) ++*missing, fprintf(stderr, "missing %s\n", path); }
    mat = grow(mat, &rmat, nmat + s->nskies + 256, sizeof *mat), memset(mat, 0, rmat * sizeof *mat);
    for (i = 0; i < s->nmats; i++) { memcpy(mat[i].layer, s->mat[i].m, sizeof mat[i].layer), mat[i].mode = s->mat[i].mode & 0xf0; for (k = 0; k < 3; k++) mat[i].tex[k] = s->mat[i].tex[k] < s->ntex ? tex[s->mat[i].tex[k]] : 0; }
    g_skymat = nmat, nmat += s->nskies;
    for (i = 0; i < s->nskies; i++) snprintf(path, sizeof path, "%s/Clouds/%s.ptx", game, s->sky[i].sky), mat[g_skymat + i].tex[0] = picture(path);
    for (i = 0; i < s->nkinds; i++) {
        wr2_mesh m; mesh *d = &g_mesh[i]; int used = 0;
        for (k = 0; k < s->nobjs; k++) used |= s->obj[k].kind == i;
        if (!used) continue;
        if (!wr2_load_object(s, i, &m)) { ++*missing, fprintf(stderr, "missing object %s\n", s->kind[i]); continue; }
        d->part = m.part, d->nparts = m.nverts && m.nindex ? m.nparts : 0, d->base = nv, d->first = nx, d->mat = nmat;
        mv = grow(mv, &rv, nv + m.nverts, sizeof *mv), mx = grow(mx, &rx, nx + m.nindex, sizeof *mx), mat = grow(mat, &rmat, nmat + d->nparts, sizeof *mat);
        memcpy(mv + nv, m.vert, m.nverts * sizeof *mv), memcpy(mx + nx, m.index, m.nindex * sizeof *mx), nv += m.nverts, nx += m.nindex;
        for (k = 0; k < m.nverts; k++) { float *p = m.vert[k].pos, *c = m.vert[k].centre, r = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]) + sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]); d->radius = SDL_max(d->radius, r); }
        for (k = 0; k < d->nparts; k++) {
            material *q = &mat[nmat + k]; wr2_mesh_part *p = &m.part[k]; char *dot = strrchr(p->tex, '.');
            memset(q, 0, sizeof *q), q->leaves = p->leaves, q->cut = p->cut, q->gain = p->lod >= 0 ? 1.7f : 1 /* trees carry no colour of their own */, memcpy(q->diffuse, p->diffuse, 12), q->diffuse[3] = 1;
            if (dot) *dot = 0;
            if (!p->tex[0]) continue;
            for (j = 0; j < k && SDL_strcasecmp(m.part[j].tex, p->tex); j++) ;
            if (j < k) q->tex[0] = mat[nmat + j].tex[0];
            else { snprintf(path, sizeof path, "%s/All/Objects/Textures/%s.ptx", s->folder, p->tex); if (!(q->tex[0] = picture(path))) ++*missing, fprintf(stderr, "missing %s\n", path); }
        }
        nmat += d->nparts, free(m.vert), free(m.index);
    }
    g_mvert = upload(mv, nv * sizeof *mv, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT), g_mindex = upload(mx, nx * sizeof *mx, VK_BUFFER_USAGE_INDEX_BUFFER_BIT), g_mats = upload(mat, nmat * sizeof *mat, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    free(mv), free(mx), free(mat), free(tex);
    if (!up_send() || !g_vert.b || !g_index.b || !g_mvert.b || !g_mindex.b || !g_mats.b) return 0;
    for (i = 0; i < 2; i++) {
        frame *f = &g_frames[i]; VkDescriptorBufferInfo b[2] = {{f->data.b, 0, VK_WHOLE_SIZE}, {g_mats.b, 0, VK_WHOLE_SIZE}}; VkDescriptorImageInfo smp = {g_smp}; VkWriteDescriptorSet w[4];
        if (!(f->inst = make_buffer((s->nobjs + 1) * sizeof(instance), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, 1)).b) return 0;
        memset(w, 0, sizeof w);
        for (k = 0; k < 4; k++) w[k].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, w[k].dstSet = f->set, w[k].dstBinding = k, w[k].descriptorCount = k == 3 ? g_npic : 1;
        w[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, w[0].pBufferInfo = &b[0], w[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, w[1].pBufferInfo = &b[1];
        w[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, w[2].pImageInfo = &smp, w[3].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, w[3].pImageInfo = g_pic;
        vkUpdateDescriptorSets(g_dev, 4, w, 0, NULL);
    }
    return 1;
}

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* objects in sight, sorted by kind and step of detail; g_first[4 * kind + step] = where they begin */
static int gather(const draw_view *v, float tan_x, instance *list)
{
    int i, k, r, c, n = 0, count = g_s.nkinds * 4 + 1; float sx = sqrtf(1 + tan_x * tan_x), sy = sqrtf(1 + v->tan_y * v->tan_y);
    memset(g_first, 0, count * sizeof *g_first);
    for (i = 0; i < g_s.nobjs; i++) {
        const wr2_object *o = &g_s.obj[i]; float d[3], z, rad, away;
        g_slot[i] = -1;
        if (o->kind < 0 || o->kind >= g_s.nkinds || !g_mesh[o->kind].nparts) continue;
        for (k = 0; k < 3; k++) d[k] = o->pos[k] - v->eye[k];
        rad = g_mesh[o->kind].radius * o->size, z = dot(d, v->fwd), away = sqrtf(dot(d, d));
        if (z < -rad || fabsf(dot(d, v->right)) > tan_x * z + rad * sx || fabsf(dot(d, v->up)) > v->tan_y * z + rad * sy || away > 400 * rad) continue;      /* 400: less than two pixels */
        g_slot[i] = 4 * o->kind + (away < 25 * rad ? 0 : away < 80 * rad ? 1 : 2), g_first[g_slot[i]]++;
    }
    for (k = 0; k < count; k++) i = g_first[k], g_first[k] = n, n += i;
    for (i = 0; i < g_s.nobjs; i++) if (g_slot[i] >= 0) {
        const wr2_object *o = &g_s.obj[i]; instance t; float turn[9];
        memcpy(turn, o->m, sizeof turn);
        if (g_s.prop[o->kind][0] == 3 || g_s.prop[o->kind][0] == 8) {                                          /* turns to the eye */
            float a = v->eye[0] - o->pos[0], b = v->eye[2] - o->pos[2], l = sqrtf(a * a + b * b) + 1e-6f;
            memset(turn, 0, sizeof turn), turn[4] = 1, turn[0] = -b / l, turn[2] = a / l, turn[6] = -a / l, turn[8] = -b / l;
        }
        for (c = 0; c < 3; c++) { for (r = 0; r < 3; r++) t.m[c][r] = turn[3 * r + c] * o->size; t.m[c][3] = o->pos[c]; }
        t.shade = (float)o->shade, list[g_first[g_slot[i]]++] = t;
    }
    for (k = count - 1; k > 0; k--) g_first[k] = g_first[k - 1];
    g_first[0] = 0;
    return n;
}

static void use(VkCommandBuffer c, int pipe, VkBuffer vert, VkBuffer index)
{
    VkBuffer b[2]; VkDeviceSize o[2] = {0}; b[0] = vert, b[1] = g_f->inst.b;
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_pipe[pipe]);
    if (vert) vkCmdBindVertexBuffers(c, 0, 2, b, o), vkCmdBindIndexBuffer(c, index, 0, VK_INDEX_TYPE_UINT32);
}
static void name(VkCommandBuffer c, uint32_t mat) { vkCmdPushConstants(c, g_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 4, &mat); }

void draw_frame(const draw_view *v, int sky, draw_count *n)
{
    frame_data f = {0}; const wr2_sky *k = &g_s.sky[sky]; float tan_x = v->tan_y * g_w / g_h, znear = 2; int i, j, l, count; uint32_t q; VkCommandBuffer c;
    memset(n, 0, sizeof *n);
    if (g_lost) return;
    q = 2 * (g_nframe & 1), g_f = &g_frames[g_nframe++ & 1], c = g_f->c;
    if (vkWaitForFences(g_dev, 1, &g_f->done, VK_TRUE, UINT64_MAX)) { g_lost = 1; return; }
    if (g_f->timed) { uint64_t t[2]; if (!vkGetQueryPoolResults(g_dev, g_query, q, 2, sizeof t, t, 8, VK_QUERY_RESULT_64_BIT)) n->gpu_ms = (t[1] - t[0]) * (double)g_prop.limits.timestampPeriod / 1e6; }
    for (i = 0; i < 3; i++) {                            /* row vectors; z' = near, w' = distance */
        f.view_proj[4 * i] = v->right[i] / tan_x, f.view_proj[4 * i + 1] = v->up[i] / v->tan_y, f.view_proj[4 * i + 3] = v->fwd[i];
        f.eye[i] = v->eye[i], f.sun_dir[i] = g_s.sun[i], f.sun_col[i] = k->sun[i], f.ambient[i] = k->ambient[i], f.fog_col[i] = k->fog[i];
        f.right[i] = v->right[i] * tan_x, f.up[i] = v->up[i] * v->tan_y, f.fwd[i] = v->fwd[i];
    }
    f.view_proj[12] = -dot(v->eye, v->right) / tan_x, f.view_proj[13] = -dot(v->eye, v->up) / v->tan_y, f.view_proj[14] = znear, f.view_proj[15] = -dot(v->eye, v->fwd);
    f.eye[3] = 1 / v->reach, f.right[3] = v->time, memcpy(g_f->data.map, &f, sizeof f);
    count = n->objects = gather(v, tan_x, (instance *)g_f->inst.map);

    if (!begin(g_f->pool, c)) { g_lost = 1; return; }
    if (g_query) vkCmdResetQueryPool(c, g_query, q, 2), vkCmdWriteTimestamp2(c, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, g_query, q);
    /* the content of the last frame is not needed, only its end */
    barrier(c, g_color.i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
    barrier(c, g_flat.i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    barrier(c, g_depth.i, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT);
    {
        NEW(VkRenderingAttachmentInfo, a, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingAttachmentInfo, z, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO); NEW(VkRenderingInfo, r, VK_STRUCTURE_TYPE_RENDERING_INFO); VkViewport vp = {0}; 
        a.imageView = g_color.v, a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, a.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT, a.resolveImageView = g_flat.v, a.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, a.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, a.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        memcpy(a.clearValue.color.float32, f.fog_col, 12), a.clearValue.color.float32[3] = 1;
        z.imageView = g_depth.v, z.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, z.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, z.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        r.renderArea.extent.width = g_w, r.renderArea.extent.height = g_h, r.layerCount = 1, r.colorAttachmentCount = 1, r.pColorAttachments = &a, r.pDepthAttachment = &z;
        vp.y = (float)g_h, vp.width = (float)g_w, vp.height = -(float)g_h, vp.maxDepth = 1;                    /* Y up */
        vkCmdBeginRendering(c, &r), vkCmdSetViewport(c, 0, 1, &vp), vkCmdSetScissor(c, 0, 1, &r.renderArea);
    }
    vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g_layout, 0, 1, &g_f->set, 0, NULL);
    if (count) {
        use(c, 1, g_mvert.b, g_mindex.b);
        for (i = 0; i < g_s.nkinds; i++) for (l = 0; l < 4; l++) {
            const mesh *m = &g_mesh[i]; int a = g_first[4 * i + l], b = g_first[4 * i + l + 1] - a;
            if (b > 0) for (j = 0; j < m->nparts; j++) if (m->part[j].lod < 0 || m->part[j].lod == l)
                name(c, m->mat + j), vkCmdDrawIndexed(c, m->part[j].count, b, m->first + m->part[j].first, m->base, a), n->calls++, n->triangles += m->part[j].count / 3 * b;
        }
    }
    for (j = 0; j < 2; j++) {                            /* ground and buildings, then the sky, then water */
        use(c, j ? 3 : 0, g_vert.b, g_index.b);
        for (i = 0; i < g_nrun; i++) if (water(g_run[i].mat) == j) name(c, g_run[i].mat), vkCmdDrawIndexed(c, g_run[i].count, 1, g_run[i].first, 0, 0), n->calls++, n->triangles += g_run[i].count / 3;
        if (!j) use(c, 2, VK_NULL_HANDLE, VK_NULL_HANDLE), name(c, g_skymat + sky), vkCmdDraw(c, 3, 1, 0, 0);
    }
    vkCmdEndRendering(c);
    if (g_query) vkCmdWriteTimestamp2(c, VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, g_query, q + 1), g_f->timed = 1;
    barrier(c, g_flat.i, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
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
