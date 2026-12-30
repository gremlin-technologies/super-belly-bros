// A small Vulkan layer, only used to play the packaged game on machines without a graphics card.
//
// The game runs all of its own drawing code, on Mesa's software driver. Drawing for real that way
// takes seconds for each frame, so this layer makes up the pipelines and drops everything that
// would use them: the screen stays empty. It never ships with the game.
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vulkan/vk_layer.h>
#include <vulkan/vulkan.h>

#define EXPORT __attribute__((visibility("default")))

// The game makes one instance and one device.
static PFN_vkGetInstanceProcAddr next_instance_proc;
static PFN_vkGetDeviceProcAddr next_device_proc;
static VkInstance the_instance;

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

static const char* const dropped[] = {"vkCmdBindPipeline", "vkCmdBindDescriptorSets", "vkCmdBindDescriptorSets2",
    "vkCmdPushConstants", "vkCmdPushConstants2", "vkCmdPushDescriptorSet", "vkCmdBindDescriptorBuffers",
    "vkCmdSetDescriptorBufferOffsets", "vkCmdExecuteGeneratedCommands", "vkCmdBindShaders", "vkCmdTraceRays"};

// What the dropped calls would have written is never there. Whatever the game reads back from the
// card would be left over from something else, and it trusts some of that. So it reads zeros.
// Only the buffers for reading back are nothing but the end of a copy.
#define MOST_BUFFERS 65536
static _Atomic(VkBuffer) read_back[MOST_BUFFERS];
static atomic_uint read_back_count;
static VkDevice the_device;

static VKAPI_ATTR VkResult VKAPI_CALL create_buffer(VkDevice device, const VkBufferCreateInfo* info,
                                                    const VkAllocationCallbacks* allocator, VkBuffer* buffer) {
    PFN_vkCreateBuffer create = (PFN_vkCreateBuffer)next_device_proc(device, "vkCreateBuffer");
    VkResult result = create(device, info, allocator, buffer);
    the_device = device;
    const VkBufferUsageFlags draws = VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_TEXEL_BUFFER_BIT |
        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
    static atomic_uint shown; if (atomic_fetch_add(&shown, 1) < 400) fprintf(stderr, "LAYERBUF %x %llu\n", info->usage, (unsigned long long)info->size);
    if (result == VK_SUCCESS && (info->usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT) && !(info->usage & draws)) {
        const uint32_t place = atomic_fetch_add(&read_back_count, 1);
        if (place < MOST_BUFFERS) atomic_store(&read_back[place], *buffer);
    }
    return result;
}

static int is_read_back(VkBuffer buffer) {
    uint32_t count = atomic_load(&read_back_count);
    if (count > MOST_BUFFERS) count = MOST_BUFFERS;
    for (uint32_t i = count; i-- > 0;)
        if (atomic_load(&read_back[i]) == buffer) return 1;
    return 0;
}

static void empty(VkCommandBuffer commands, VkBuffer buffer, VkDeviceSize start, VkDeviceSize size) {
    PFN_vkCmdFillBuffer fill = (PFN_vkCmdFillBuffer)next_device_proc(the_device, "vkCmdFillBuffer");
    if (size >= 4) fill(commands, buffer, start & ~(VkDeviceSize)3, size & ~(VkDeviceSize)3, 0);
}

static VKAPI_ATTR void VKAPI_CALL copy_buffer(VkCommandBuffer commands, VkBuffer from, VkBuffer to,
                                              uint32_t count, const VkBufferCopy* parts) {
    if (is_read_back(to)) {
        for (uint32_t i = 0; i < count; ++i) empty(commands, to, parts[i].dstOffset, parts[i].size);
        return;
    }
    ((PFN_vkCmdCopyBuffer)next_device_proc(the_device, "vkCmdCopyBuffer"))(commands, from, to, count, parts);
}

static VKAPI_ATTR void VKAPI_CALL copy_buffer_2(VkCommandBuffer commands, const VkCopyBufferInfo2* info) {
    if (is_read_back(info->dstBuffer)) {
        for (uint32_t i = 0; i < info->regionCount; ++i)
            empty(commands, info->dstBuffer, info->pRegions[i].dstOffset, info->pRegions[i].size);
        return;
    }
    PFN_vkCmdCopyBuffer2 copy = (PFN_vkCmdCopyBuffer2)next_device_proc(the_device, "vkCmdCopyBuffer2");
    if (!copy) copy = (PFN_vkCmdCopyBuffer2)next_device_proc(the_device, "vkCmdCopyBuffer2KHR");
    copy(commands, info);
}

static PFN_vkVoidFunction ours(const char* name) {
    if (strcmp(name, "vkCreateComputePipelines") == 0) return (PFN_vkVoidFunction)create_compute;
    if (strcmp(name, "vkCreateGraphicsPipelines") == 0) return (PFN_vkVoidFunction)create_graphics;
    if (strcmp(name, "vkDestroyPipeline") == 0) return (PFN_vkVoidFunction)destroy_pipeline;
    if (strcmp(name, "vkCreateBuffer") == 0) return (PFN_vkVoidFunction)create_buffer;
    if (strcmp(name, "vkCmdCopyBuffer") == 0) return (PFN_vkVoidFunction)copy_buffer;
    if (strncmp(name, "vkCmdCopyBuffer2", 16) == 0) return (PFN_vkVoidFunction)copy_buffer_2;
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
