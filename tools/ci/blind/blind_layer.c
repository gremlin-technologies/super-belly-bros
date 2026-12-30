// Throwaway trial. Lets the game run its whole drawing code with a driver that never draws:
// pipelines are made up, and draws and dispatches are dropped.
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
static VKAPI_ATTR void VKAPI_CALL get_descriptor(VkDevice d, const VkDescriptorGetInfoEXT* i, size_t size, void* to) {
    (void)d; (void)i; memset(to, 0, size);
}

static const char* const dropped[] = {"vkCmdBindPipeline", "vkCmdBindDescriptorSets", "vkCmdBindDescriptorSets2",
    "vkCmdPushConstants", "vkCmdPushConstants2", "vkCmdPushDescriptorSet", "vkCmdBindDescriptorBuffers",
    "vkCmdSetDescriptorBufferOffsets", "vkCmdExecuteGeneratedCommands", "vkCmdBindShaders", "vkCmdTraceRays"};

// Unreal's shaders want nine sets of descriptors. Nothing is ever drawn, so any number will do.
static VKAPI_ATTR VkResult VKAPI_CALL create_layout(VkDevice d, const VkPipelineLayoutCreateInfo* i,
    const VkAllocationCallbacks* a, VkPipelineLayout* p) {
    (void)d; (void)i; (void)a; *p = (VkPipelineLayout)(uintptr_t)0x100; return VK_SUCCESS;
}
static VKAPI_ATTR void VKAPI_CALL destroy_layout(VkDevice d, VkPipelineLayout p, const VkAllocationCallbacks* a) {
    (void)d; (void)p; (void)a;
}
static void enlarge(VkPhysicalDeviceLimits* l) {
    l->maxBoundDescriptorSets = 32;
    for (uint32_t* n = &l->maxPerStageDescriptorSamplers; n <= &l->maxPerStageDescriptorInputAttachments; ++n) *n = 1048576;
    l->maxPerStageResources = 0xffffffff;
    for (uint32_t* n = &l->maxDescriptorSetSamplers; n <= &l->maxDescriptorSetInputAttachments; ++n) *n = 1048576;
    l->maxPushConstantsSize = 256;
    l->maxSamplerAllocationCount = 1048576;
}
static VKAPI_ATTR void VKAPI_CALL properties(VkPhysicalDevice gpu, VkPhysicalDeviceProperties* to) {
    ((PFN_vkGetPhysicalDeviceProperties)next_instance_proc(the_instance, "vkGetPhysicalDeviceProperties"))(gpu, to);
    enlarge(&to->limits);
}
static VKAPI_ATTR void VKAPI_CALL properties2(VkPhysicalDevice gpu, VkPhysicalDeviceProperties2* to) {
    ((PFN_vkGetPhysicalDeviceProperties2)next_instance_proc(the_instance, "vkGetPhysicalDeviceProperties2"))(gpu, to);
    enlarge(&to->properties.limits);
    for (VkBaseOutStructure* s = (VkBaseOutStructure*)to->pNext; s; s = s->pNext) {
        fprintf(stderr, "blind asks %u\n", (unsigned)s->sType);
        if (s->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_PROPERTIES_EXT) {
            VkPhysicalDeviceDescriptorBufferPropertiesEXT* b = (VkPhysicalDeviceDescriptorBufferPropertiesEXT*)s;
            b->maxDescriptorBufferBindings = b->maxResourceDescriptorBufferBindings = 32;
            b->maxSamplerDescriptorBufferBindings = b->maxEmbeddedImmutableSamplerBindings = 32;
            fprintf(stderr, "blind sizes sampler %zu combined %zu sampled %zu storage %zu ubo %zu ssbo %zu tex %zu align %zu range %zu %zu capture %zu\n",
                b->samplerDescriptorSize, b->combinedImageSamplerDescriptorSize, b->sampledImageDescriptorSize,
                b->storageImageDescriptorSize, b->uniformBufferDescriptorSize, b->storageBufferDescriptorSize,
                b->uniformTexelBufferDescriptorSize, (size_t)b->descriptorBufferOffsetAlignment,
                (size_t)b->maxResourceDescriptorBufferRange, (size_t)b->maxSamplerDescriptorBufferRange, b->bufferCaptureReplayDescriptorDataSize);
            fprintf(stderr, "blind embedded %u single %u push %u\n", b->maxEmbeddedImmutableSamplers,
                b->combinedImageSamplerDescriptorSingleArray, b->bufferlessPushDescriptors);
            b->maxEmbeddedImmutableSamplers = 2048;
            b->combinedImageSamplerDescriptorSingleArray = b->bufferlessPushDescriptors = VK_TRUE;
            b->samplerDescriptorSize = 16;
            b->combinedImageSamplerDescriptorSize = 64;
            b->sampledImageDescriptorSize = b->storageImageDescriptorSize = 32;
            b->inputAttachmentDescriptorSize = 32;
            b->uniformTexelBufferDescriptorSize = b->storageTexelBufferDescriptorSize = 16;
            b->robustUniformTexelBufferDescriptorSize = b->robustStorageTexelBufferDescriptorSize = 16;
            b->uniformBufferDescriptorSize = b->storageBufferDescriptorSize = 16;
            b->robustUniformBufferDescriptorSize = b->robustStorageBufferDescriptorSize = 16;
            b->accelerationStructureDescriptorSize = 16;
            b->descriptorBufferOffsetAlignment = 64;
            b->maxResourceDescriptorBufferRange = b->maxSamplerDescriptorBufferRange = 0xffffffff;
            b->resourceDescriptorBufferAddressSpaceSize = b->samplerDescriptorBufferAddressSpaceSize = 1ull << 40;
            b->descriptorBufferAddressSpaceSize = 1ull << 40;
        }
        if (s->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_PROPERTIES) {
            VkPhysicalDeviceDescriptorIndexingProperties* i = (VkPhysicalDeviceDescriptorIndexingProperties*)s;
            fprintf(stderr, "blind indexing pools %u sampled %u resources %u\n", i->maxUpdateAfterBindDescriptorsInAllPools,
                i->maxPerStageDescriptorUpdateAfterBindSampledImages, i->maxPerStageUpdateAfterBindResources);
            for (uint32_t* n = &i->maxPerStageDescriptorUpdateAfterBindSamplers;
                 n <= &i->maxDescriptorSetUpdateAfterBindInputAttachments; ++n) *n = 8000000;
            i->maxUpdateAfterBindDescriptorsInAllPools = 0xffffffff;
        }
        if (s->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES) {
            VkPhysicalDeviceVulkan12Properties* i = (VkPhysicalDeviceVulkan12Properties*)s;
            for (uint32_t* n = &i->maxPerStageDescriptorUpdateAfterBindSamplers;
                 n <= &i->maxDescriptorSetUpdateAfterBindInputAttachments; ++n) *n = 8000000;
            i->maxUpdateAfterBindDescriptorsInAllPools = 0xffffffff;
        }
    }
}

static PFN_vkVoidFunction ours(const char* name) {
    if (strcmp(name, "vkCreatePipelineLayout") == 0) return (PFN_vkVoidFunction)create_layout;
    if (strcmp(name, "vkGetDescriptorEXT") == 0) return (PFN_vkVoidFunction)get_descriptor;
    if (strcmp(name, "vkDestroyPipelineLayout") == 0) return (PFN_vkVoidFunction)destroy_layout;
    if (strcmp(name, "vkGetPhysicalDeviceProperties") == 0) return (PFN_vkVoidFunction)properties;
    if (strncmp(name, "vkGetPhysicalDeviceProperties2", 30) == 0) return (PFN_vkVoidFunction)properties2;
    if (strcmp(name, "vkCreateComputePipelines") == 0) return (PFN_vkVoidFunction)create_compute;
    if (strcmp(name, "vkCreateGraphicsPipelines") == 0) return (PFN_vkVoidFunction)create_graphics;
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
