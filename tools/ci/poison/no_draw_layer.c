// A small Vulkan layer, only used to play the packaged game on machines without a graphics card.
//
// The game runs all of its own drawing code, on Mesa's software driver. Drawing for real that way
// takes seconds for each frame, so this layer makes up the pipelines and drops everything that
// would use them: the screen stays empty. It never ships with the game.
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vk_layer.h>
#include <vulkan/vulkan.h>

#define EXPORT __attribute__((visibility("default")))

// The game makes one instance and one device.
static uint32_t fill_with(void) {
  const char *with = getenv("SUMO_FILL");
  return with ? (uint32_t)strtoul(with, 0, 0) : 0;
}

static PFN_vkGetInstanceProcAddr next_instance_proc;
static PFN_vkGetDeviceProcAddr next_device_proc;
static VkInstance the_instance;
static VkDevice the_device;

static VkLayerInstanceCreateInfo* find_instance_link(const VkInstanceCreateInfo* info) {
    VkLayerInstanceCreateInfo* link = (VkLayerInstanceCreateInfo*)info->pNext;
    while (link && !(link->sType == VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO &&
                     link->function == VK_LAYER_LINK_INFO)) {
        link = (VkLayerInstanceCreateInfo*)link->pNext;
    }
    return link;
}

static VkLayerDeviceCreateInfo* find_device_link(const VkDeviceCreateInfo* info) {
    VkLayerDeviceCreateInfo* link = (VkLayerDeviceCreateInfo*)info->pNext;
    while (link && !(link->sType == VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO &&
                     link->function == VK_LAYER_LINK_INFO)) {
        link = (VkLayerDeviceCreateInfo*)link->pNext;
    }
    return link;
}

static VKAPI_ATTR VkResult VKAPI_CALL create_instance(const VkInstanceCreateInfo* info,
                                                      const VkAllocationCallbacks* allocator,
                                                      VkInstance* instance) {
    VkLayerInstanceCreateInfo* link = find_instance_link(info);
    if (!link) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    PFN_vkGetInstanceProcAddr next = link->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    link->u.pLayerInfo = link->u.pLayerInfo->pNext;
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)next(VK_NULL_HANDLE, "vkCreateInstance");
    VkResult result = create(info, allocator, instance);
    if (result == VK_SUCCESS) {
        next_instance_proc = next;
        the_instance = *instance;
    }
    return result;
}

static VKAPI_ATTR VkResult VKAPI_CALL create_device(VkPhysicalDevice gpu, const VkDeviceCreateInfo* info,
                                                    const VkAllocationCallbacks* allocator, VkDevice* device) {
    VkLayerDeviceCreateInfo* link = find_device_link(info);
    if (!link) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    PFN_vkGetInstanceProcAddr instance_proc = link->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    PFN_vkGetDeviceProcAddr device_proc = link->u.pLayerInfo->pfnNextGetDeviceProcAddr;
    link->u.pLayerInfo = link->u.pLayerInfo->pNext;
    PFN_vkCreateDevice create = (PFN_vkCreateDevice)instance_proc(the_instance, "vkCreateDevice");
    VkResult result = create(gpu, info, allocator, device);
    if (result != VK_SUCCESS) {
        return result;
    }
    next_device_proc = device_proc;
    the_device = *device;
    return VK_SUCCESS;
}

static VkResult make_up(uint32_t count, VkPipeline* pipelines) {
    static atomic_ullong next = 0x1000;
    for (uint32_t i = 0; i < count; ++i) pipelines[i] = (VkPipeline)(uintptr_t)(atomic_fetch_add(&next, 16));
    return VK_SUCCESS;
}
static VKAPI_ATTR VkResult VKAPI_CALL create_compute(VkDevice d, VkPipelineCache c, uint32_t n,
    const VkComputePipelineCreateInfo* i, const VkAllocationCallbacks* a, VkPipeline* p) {
    (void)d; (void)c; (void)i; (void)a; return make_up(n, p);
}
static VKAPI_ATTR VkResult VKAPI_CALL create_graphics(VkDevice d, VkPipelineCache c, uint32_t n,
    const VkGraphicsPipelineCreateInfo* i, const VkAllocationCallbacks* a, VkPipeline* p) {
    (void)d; (void)c; (void)i; (void)a; return make_up(n, p);
}
static VKAPI_ATTR void VKAPI_CALL destroy_pipeline(VkDevice d, VkPipeline p, const VkAllocationCallbacks* a) {
    (void)d; (void)p; (void)a;
}
// Every dropped call returns nothing, and on this machine the caller cleans up its arguments.
static VKAPI_ATTR void VKAPI_CALL drop(void) {}

// Unreal reads some answers back from the graphics card, like how many messages its shaders wrote.
// Those shaders never ran, so the answer would be whatever was in memory. A copy of a buffer
// therefore writes zeros. Nothing that's copied the other way is ever drawn.
static void write_zeros(VkCommandBuffer commands, VkBuffer to, VkDeviceSize start, VkDeviceSize size) {
    static _Atomic(PFN_vkCmdFillBuffer) fill;
    PFN_vkCmdFillBuffer real = atomic_load(&fill);
    if (!real) {
        real = (PFN_vkCmdFillBuffer)next_device_proc(the_device, "vkCmdFillBuffer");
        atomic_store(&fill, real);
    }
    // It only writes whole groups of four bytes.
    const VkDeviceSize first = (start + 3) & ~(VkDeviceSize)3;
    const VkDeviceSize last = (start + size) & ~(VkDeviceSize)3;
    if (last > first) real(commands, to, first, last - first, 0);
    // Like memory that held something else before: a believable count, then numbers at random.
    static _Atomic(PFN_vkCmdUpdateBuffer) update;
    PFN_vkCmdUpdateBuffer put = atomic_load(&update);
    if (!put) {
        put = (PFN_vkCmdUpdateBuffer)next_device_proc(the_device, "vkCmdUpdateBuffer");
        atomic_store(&update, put);
    }
    static _Atomic(uint32_t) round;
    uint32_t r = fill_with() * 2654435761u + atomic_fetch_add(&round, 1) * 40503u + 1;
    uint32_t words[1024];
    for (int i = 0; i < 1024; ++i) {
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        const uint32_t kind = (r >> 8) % 4;
        words[i] = i == 0 ? 200 + r % 60000 : kind == 0 ? r : kind == 1 ? r % 16 : kind == 2 ? r % 4096 : r | 0x80000000u;
    }
    if (last > first) put(commands, to, first, last - first < sizeof words ? last - first : sizeof words, words);
}
static VKAPI_ATTR void VKAPI_CALL copy_buffer(VkCommandBuffer c, VkBuffer from, VkBuffer to, uint32_t n,
    const VkBufferCopy* regions) {
    (void)from;
    for (uint32_t i = 0; i < n; ++i) write_zeros(c, to, regions[i].dstOffset, regions[i].size);
}
static VKAPI_ATTR void VKAPI_CALL copy_buffer2(VkCommandBuffer c, const VkCopyBufferInfo2* info) {
    for (uint32_t i = 0; i < info->regionCount; ++i)
        write_zeros(c, info->dstBuffer, info->pRegions[i].dstOffset, info->pRegions[i].size);
}

static const char* const dropped[] = {"vkCmdBindPipeline", "vkCmdBindDescriptorSets", "vkCmdBindDescriptorSets2",
    "vkCmdPushConstants", "vkCmdPushConstants2", "vkCmdPushDescriptorSet", "vkCmdBindDescriptorBuffers",
    "vkCmdSetDescriptorBufferOffsets", "vkCmdExecuteGeneratedCommands", "vkCmdBindShaders", "vkCmdTraceRays"};

static PFN_vkVoidFunction ours(const char* name) {
    if (strcmp(name, "vkCreateComputePipelines") == 0) return (PFN_vkVoidFunction)create_compute;
    if (strcmp(name, "vkCreateGraphicsPipelines") == 0) return (PFN_vkVoidFunction)create_graphics;
    if (strcmp(name, "vkCmdCopyBuffer") == 0) return (PFN_vkVoidFunction)copy_buffer;
    if (strncmp(name, "vkCmdCopyBuffer2", 16) == 0) return (PFN_vkVoidFunction)copy_buffer2;
    if (strcmp(name, "vkDestroyPipeline") == 0) return (PFN_vkVoidFunction)destroy_pipeline;
    if (strncmp(name, "vkCmdDraw", 9) == 0 || strncmp(name, "vkCmdDispatch", 13) == 0) return (PFN_vkVoidFunction)drop;
    for (size_t i = 0; i < sizeof(dropped) / sizeof(dropped[0]); ++i)
        if (strncmp(name, dropped[i], strlen(dropped[i])) == 0) return (PFN_vkVoidFunction)drop;
    return NULL;
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL get_device_proc(VkDevice device, const char* name) {
    if (strcmp(name, "vkGetDeviceProcAddr") == 0) return (PFN_vkVoidFunction)get_device_proc;
    PFN_vkVoidFunction real = next_device_proc ? next_device_proc(device, name) : NULL;
    PFN_vkVoidFunction mine = ours(name);
    return real && mine ? mine : real;
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL get_instance_proc(VkInstance instance, const char* name) {
    if (strcmp(name, "vkGetInstanceProcAddr") == 0) return (PFN_vkVoidFunction)get_instance_proc;
    if (strcmp(name, "vkCreateInstance") == 0) return (PFN_vkVoidFunction)create_instance;
    if (strcmp(name, "vkCreateDevice") == 0) return (PFN_vkVoidFunction)create_device;
    if (strcmp(name, "vkGetDeviceProcAddr") == 0) return (PFN_vkVoidFunction)get_device_proc;
    PFN_vkVoidFunction real = next_instance_proc ? next_instance_proc(instance, name) : NULL;
    PFN_vkVoidFunction mine = ours(name);
    return real && mine ? mine : real;
}

EXPORT VKAPI_ATTR VkResult VKAPI_CALL
vkNegotiateLoaderLayerInterfaceVersion(VkNegotiateLayerInterface* version) {
    if (version->loaderLayerInterfaceVersion < 2) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    version->loaderLayerInterfaceVersion = 2;
    version->pfnGetInstanceProcAddr = get_instance_proc;
    version->pfnGetDeviceProcAddr = get_device_proc;
    version->pfnGetPhysicalDeviceProcAddr = NULL;
    return VK_SUCCESS;
}
