#include "gpu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

/* Older Vulkan headers have none of VK_KHR_portability_enumeration, which
 * MoltenVK needs, VK_KHR_shader_maximal_reconvergence, or
 * VK_API_VERSION_1_3. */
#define PORTABILITY_ENUMERATION "VK_KHR_portability_enumeration"
#define PORTABILITY_SUBSET "VK_KHR_portability_subset"
#define ENUMERATE_PORTABILITY_BIT 0x00000001u
#define VERSION(major, minor) VK_MAKE_VERSION(major, minor, 0)
#define MAXIMAL_RECONVERGENCE "VK_KHR_shader_maximal_reconvergence"
#define RECONVERGENCE_FEATURES ((VkStructureType)1000434000)

typedef struct {
  VkStructureType sType;
  void *pNext;
  VkBool32 shaderMaximalReconvergence;
} ReconvergenceFeatures;

#define BUFFER_SIZE (THREAD_PERIOD * 16)
#define IMAGE_BYTES (IMAGE_SIZE * IMAGE_SIZE * 16)
#define PARAMS_SIZE 16
static const uint64_t timeoutNs = 60ull * 1000000000ull;

static uint32_t apiVersion;

static void chain(VkPhysicalDeviceFeatures2 *features, void *next);
static int has_instance_extension(const char *name);
static int has_device_extension(VkPhysicalDevice phys, const char *name);
static void describe(VkPhysicalDevice phys, Device *d);
static uint32_t queue_family(VkPhysicalDevice phys, uint32_t *timestampBits);
static Buffer create_buffer(Gpu *g, VkDeviceSize size, VkBufferUsageFlags usage, int host);
static void upload(Gpu *g, Buffer *to, const void *data, VkDeviceSize size);
static Image create_image(Gpu *g, const float *pixels);

int gpu_init(Gpu *g, char *error, size_t size) {
  // vk_load() found vkEnumerateInstanceVersion, so the loader has Vulkan 1.1.
  CHECK(vkEnumerateInstanceVersion(&g->loaderVersion));
  uint32_t loader = g->loaderVersion & ~0xfffu;  // without the patch version
  apiVersion = loader < VERSION(1, 3) ? loader : VERSION(1, 3);
  VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                           .pApplicationName = "loop-unroll-vulkan",
                           .apiVersion = apiVersion};
  const char *extensions[1];
  uint32_t extensionCount = 0;
  VkInstanceCreateFlags flags = 0;
  if (has_instance_extension(PORTABILITY_ENUMERATION)) {
    extensions[extensionCount++] = PORTABILITY_ENUMERATION;
    flags |= ENUMERATE_PORTABILITY_BIT;
  }
  VkInstanceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                               .flags = flags,
                               .pApplicationInfo = &app,
                               .enabledExtensionCount = extensionCount,
                               .ppEnabledExtensionNames = extensions};
  VkResult r = vkCreateInstance(&info, NULL, &g->instance);
  if (r != VK_SUCCESS) {
    snprintf(error, size,
             "Couldn't start Vulkan (%s). The GPU driver may need to be installed or "
             "updated.",
             vk_result_name(r));
    return -1;
  }
  vk_load_instance(g->instance);
  uint32_t count = 0;
  vkEnumeratePhysicalDevices(g->instance, &count, NULL);
  if (count == 0) {
    snprintf(error, size, "Vulkan found no GPU. The GPU driver may need to be installed.");
    return -1;
  }
  VkPhysicalDevice *handles = xcalloc(count, sizeof *handles);
  CHECK(vkEnumeratePhysicalDevices(g->instance, &count, handles));
  g->devices = xcalloc(count, sizeof *g->devices);
  g->deviceCount = (int)count;
  for (uint32_t i = 0; i < count; i++) describe(handles[i], &g->devices[i]);
  free(handles);
  return 0;
}

int gpu_default_device(const Gpu *g) {
  const VkPhysicalDeviceType order[] = {
      VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU,
      VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU};
  for (int t = 0; t < 3; t++) {
    for (int i = 0; i < g->deviceCount; i++) {
      const Device *d = &g->devices[i];
      if (d->props.deviceType == order[t] && gpu_device_usable(d)) return i;
    }
  }
  for (int i = 0; i < g->deviceCount; i++) {
    if (gpu_device_usable(&g->devices[i])) return i;
  }
  return 0;
}

int gpu_device_usable(const Device *d) { return d->props.apiVersion >= VERSION(1, 1); }

void gpu_open(Gpu *g, int deviceIndex) {
  g->device = &g->devices[deviceIndex];
  VkPhysicalDevice phys = g->device->handle;
  uint32_t family = queue_family(phys, &g->timestampBits);
  if (g->device->props.limits.timestampPeriod <= 0) g->timestampBits = 0;
  vkGetPhysicalDeviceMemoryProperties(phys, &g->memory);

  // Queries the optional features, and then enables those the device has.
  VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR executable = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR};
  ReconvergenceFeatures reconvergence = {.sType = RECONVERGENCE_FEATURES};
  int hasExecutable =
      has_device_extension(phys, VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME);
  int hasReconvergence = has_device_extension(phys, MAXIMAL_RECONVERGENCE);
  VkPhysicalDeviceFeatures2 supported = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
  if (hasExecutable) chain(&supported, &executable);
  if (hasReconvergence) chain(&supported, &reconvergence);
  if (supported.pNext) vkGetPhysicalDeviceFeatures2(phys, &supported);

  const char *extensions[3];
  uint32_t extensionCount = 0;
  // Browsers turn on robustBufferAccess, which every Vulkan device has.
  VkPhysicalDeviceFeatures2 features = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
                                        .features = {.robustBufferAccess = VK_TRUE}};
  if (hasExecutable && executable.pipelineExecutableInfo) {
    extensions[extensionCount++] = VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME;
    chain(&features, &executable);
    g->hasStatistics = 1;
  }
  if (hasReconvergence && reconvergence.shaderMaximalReconvergence) {
    extensions[extensionCount++] = MAXIMAL_RECONVERGENCE;
    chain(&features, &reconvergence);
    g->hasReconvergence = 1;
  }
  if (has_device_extension(phys, PORTABILITY_SUBSET)) {
    extensions[extensionCount++] = PORTABILITY_SUBSET;
  }
  float priority = 1;
  VkDeviceQueueCreateInfo queue = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                   .queueFamilyIndex = family,
                                   .queueCount = 1,
                                   .pQueuePriorities = &priority};
  VkDeviceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                             .pNext = &features,
                             .queueCreateInfoCount = 1,
                             .pQueueCreateInfos = &queue,
                             .enabledExtensionCount = extensionCount,
                             .ppEnabledExtensionNames = extensions};
  CHECK(vkCreateDevice(phys, &info, NULL, &g->dev));
  vk_load_device(g->dev);
  if (!vkGetPipelineExecutablePropertiesKHR || !vkGetPipelineExecutableStatisticsKHR) {
    g->hasStatistics = 0;
  }
  vkGetDeviceQueue(g->dev, family, 0, &g->queue);

  VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                  .queueFamilyIndex = family};
  CHECK(vkCreateCommandPool(g->dev, &pool, NULL, &g->pool));
  VkFenceCreateInfo fence = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
  CHECK(vkCreateFence(g->dev, &fence, NULL, &g->fence));

  const VkBufferUsageFlags storage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
  const VkBufferUsageFlags into = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  const VkBufferUsageFlags from = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
  g->src = create_buffer(g, BUFFER_SIZE, storage | into, 0);
  g->dst = create_buffer(g, BUFFER_SIZE, storage | into | from, 0);
  g->params = create_buffer(g, PARAMS_SIZE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | into, 0);
  g->staging = create_buffer(g, IMAGE_BYTES > BUFFER_SIZE ? IMAGE_BYTES : BUFFER_SIZE, from, 1);
  g->readback = create_buffer(g, BUFFER_SIZE, into, 1);
  float *input = input_data();
  upload(g, &g->src, input, BUFFER_SIZE);
  free(input);
}

int gpu_supports(Gpu *g, const Kernel *k, char *error, size_t size) {
  const VkPhysicalDeviceLimits *limits = &g->device->props.limits;
  if (limits->maxComputeWorkGroupSize[0] < WORKGROUP_SIZE) {
    snprintf(error, size, "the device allows workgroups of only %u threads",
             limits->maxComputeWorkGroupSize[0]);
    return -1;
  }
  if (k->usesImages) {
    VkFormatProperties format;
    VkFormat rgba32float = VK_FORMAT_R32G32B32A32_SFLOAT;
    vkGetPhysicalDeviceFormatProperties(g->device->handle, rgba32float, &format);
    if (!(format.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)) {
      snprintf(error, size, "the device can't sample rgba32float textures");
      return -1;
    }
  }
  return 0;
}

Bindings gpu_bind(Gpu *g, const Kernel *k) {
  if (k->usesImages && !g->images[0].image) {
    float *image = test_image();
    float *tensor = structure_tensor(image);
    g->images[0] = create_image(g, image);
    g->images[1] = create_image(g, tensor);
    free(image);
    free(tensor);
  }
  upload(g, &g->params, k->params, PARAMS_SIZE);

  // As in web/src/Bench.ts: the input, the output, the parameters, and for the
  // Kuwahara kernel the structure tensor.
  uint32_t count = k->usesImages ? 4 : 3;
  VkDescriptorType types[4] = {k->usesImages ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE
                                             : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                               VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                               VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                               VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE};
  VkDescriptorSetLayoutBinding layoutBindings[4];
  VkDescriptorPoolSize sizes[4];
  for (uint32_t i = 0; i < count; i++) {
    layoutBindings[i] = (VkDescriptorSetLayoutBinding){.binding = i,
                                                       .descriptorType = types[i],
                                                       .descriptorCount = 1,
                                                       .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
    sizes[i] = (VkDescriptorPoolSize){.type = types[i], .descriptorCount = 1};
  }
  Bindings b = {0};
  VkDescriptorSetLayoutCreateInfo setInfo = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = count,
      .pBindings = layoutBindings};
  CHECK(vkCreateDescriptorSetLayout(g->dev, &setInfo, NULL, &b.setLayout));
  VkPipelineLayoutCreateInfo layoutInfo = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = 1,
      .pSetLayouts = &b.setLayout};
  CHECK(vkCreatePipelineLayout(g->dev, &layoutInfo, NULL, &b.layout));
  VkPushConstantRange zero = {.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .size = 4};
  layoutInfo.pushConstantRangeCount = 1;
  layoutInfo.pPushConstantRanges = &zero;
  CHECK(vkCreatePipelineLayout(g->dev, &layoutInfo, NULL, &b.pushLayout));
  VkDescriptorPoolCreateInfo poolInfo = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .maxSets = 1,
      .poolSizeCount = count,
      .pPoolSizes = sizes};
  CHECK(vkCreateDescriptorPool(g->dev, &poolInfo, NULL, &b.pool));
  VkDescriptorSetAllocateInfo allocInfo = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool = b.pool,
      .descriptorSetCount = 1,
      .pSetLayouts = &b.setLayout};
  CHECK(vkAllocateDescriptorSets(g->dev, &allocInfo, &b.set));

  VkDescriptorBufferInfo buffers[3] = {{g->src.buffer, 0, VK_WHOLE_SIZE},
                                       {g->dst.buffer, 0, VK_WHOLE_SIZE},
                                       {g->params.buffer, 0, VK_WHOLE_SIZE}};
  VkDescriptorImageInfo images[2] = {
      {.imageView = g->images[0].view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
      {.imageView = g->images[1].view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
  VkWriteDescriptorSet writes[4];
  for (uint32_t i = 0; i < count; i++) {
    writes[i] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                       .dstSet = b.set,
                                       .dstBinding = i,
                                       .descriptorCount = 1,
                                       .descriptorType = types[i]};
    if (types[i] != VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) writes[i].pBufferInfo = &buffers[i];
    else writes[i].pImageInfo = &images[i == 0 ? 0 : 1];
  }
  vkUpdateDescriptorSets(g->dev, count, writes, 0, NULL);
  return b;
}

void gpu_unbind(Gpu *g, Bindings *b) {
  vkDestroyDescriptorPool(g->dev, b->pool, NULL);
  vkDestroyPipelineLayout(g->dev, b->layout, NULL);
  vkDestroyPipelineLayout(g->dev, b->pushLayout, NULL);
  vkDestroyDescriptorSetLayout(g->dev, b->setLayout, NULL);
}

VkCommandBuffer *gpu_commands(Gpu *g, uint32_t count) {
  CHECK(vkResetCommandPool(g->dev, g->pool, 0));
  if (count > g->commandCount) {
    VkCommandBuffer *more = xcalloc(count, sizeof *more);
    memcpy(more, g->commands, g->commandCount * sizeof *more);
    VkCommandBufferAllocateInfo info = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                        .commandPool = g->pool,
                                        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                                        .commandBufferCount = count - g->commandCount};
    CHECK(vkAllocateCommandBuffers(g->dev, &info, more + g->commandCount));
    free(g->commands);
    g->commands = more;
    g->commandCount = count;
  }
  return g->commands;
}

void gpu_begin(VkCommandBuffer cb) {
  VkCommandBufferBeginInfo info = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                   .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
  CHECK(vkBeginCommandBuffer(cb, &info));
}

void gpu_submit(Gpu *g, VkCommandBuffer *cbs, uint32_t count) {
  VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                         .commandBufferCount = count,
                         .pCommandBuffers = cbs};
  CHECK(vkQueueSubmit(g->queue, 1, &submit, g->fence));
  VkResult r = vkWaitForFences(g->dev, 1, &g->fence, VK_TRUE, timeoutNs);
  if (r == VK_TIMEOUT) fatal("The GPU didn't finish its work within a minute.");
  if (r != VK_SUCCESS) vk_fail("vkWaitForFences", r);
  CHECK(vkResetFences(g->dev, 1, &g->fence));
}

void gpu_reserve_queries(Gpu *g, uint32_t count) {
  if (count <= g->queryCount) return;
  if (g->queries) vkDestroyQueryPool(g->dev, g->queries, NULL);
  VkQueryPoolCreateInfo info = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
                                .queryType = VK_QUERY_TYPE_TIMESTAMP,
                                .queryCount = count};
  CHECK(vkCreateQueryPool(g->dev, &info, NULL, &g->queries));
  g->queryCount = count;
}

void gpu_barrier(VkCommandBuffer cb, VkPipelineStageFlags fromStage, VkAccessFlags fromAccess,
                 VkPipelineStageFlags toStage, VkAccessFlags toAccess) {
  VkMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                             .srcAccessMask = fromAccess,
                             .dstAccessMask = toAccess};
  vkCmdPipelineBarrier(cb, fromStage, toStage, 0, 1, &barrier, 0, NULL, 0, NULL);
}

void gpu_compute_barrier(VkCommandBuffer cb) {
  gpu_barrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
              VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
}

void gpu_version(uint32_t v, char *out, size_t size) {
  snprintf(out, size, "%u.%u.%u", (v >> 22) & 0x7f, (v >> 12) & 0x3ff, v & 0xfff);
}

void gpu_driver_version(const Device *d, char *out, size_t size) {
  uint32_t v = d->props.driverVersion;
  int nvidia = d->driverId == VK_DRIVER_ID_NVIDIA_PROPRIETARY ||
               (d->driverId == 0 && d->props.vendorID == 0x10de);
  if (nvidia) {
    snprintf(out, size, "%u.%u.%u.%u", (v >> 22) & 0x3ff, (v >> 14) & 0xff, (v >> 6) & 0xff,
             v & 0x3f);
  } else if (d->driverId == VK_DRIVER_ID_INTEL_PROPRIETARY_WINDOWS) {
    snprintf(out, size, "%u.%u", v >> 14, v & 0x3fff);
  } else {
    gpu_version(v, out, size);
  }
}

/* Adds a feature struct to the front of `features`' pNext chain. */
static void chain(VkPhysicalDeviceFeatures2 *features, void *next) {
  ((VkBaseOutStructure *)next)->pNext = features->pNext;
  features->pNext = next;
}

static int has_instance_extension(const char *name) {
  uint32_t count = 0;
  vkEnumerateInstanceExtensionProperties(NULL, &count, NULL);
  VkExtensionProperties *all = xcalloc(count + 1, sizeof *all);
  vkEnumerateInstanceExtensionProperties(NULL, &count, all);
  int found = 0;
  for (uint32_t i = 0; i < count; i++) found |= strcmp(all[i].extensionName, name) == 0;
  free(all);
  return found;
}

static int has_device_extension(VkPhysicalDevice phys, const char *name) {
  uint32_t count = 0;
  vkEnumerateDeviceExtensionProperties(phys, NULL, &count, NULL);
  VkExtensionProperties *all = xcalloc(count + 1, sizeof *all);
  vkEnumerateDeviceExtensionProperties(phys, NULL, &count, all);
  int found = 0;
  for (uint32_t i = 0; i < count; i++) found |= strcmp(all[i].extensionName, name) == 0;
  free(all);
  return found;
}

static void describe(VkPhysicalDevice phys, Device *d) {
  d->handle = phys;
  vkGetPhysicalDeviceProperties(phys, &d->props);
  // Vulkan 1.1 functions can't be used with a Vulkan 1.0 device.
  if (!gpu_device_usable(d)) return;
  uint32_t version = d->props.apiVersion < apiVersion ? d->props.apiVersion : apiVersion;
  if (version < VERSION(1, 2) && !has_device_extension(phys, "VK_KHR_driver_properties")) return;
  VkPhysicalDeviceDriverProperties driver = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
  VkPhysicalDeviceProperties2 props = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
                                       .pNext = &driver};
  vkGetPhysicalDeviceProperties2(phys, &props);
  d->driverId = driver.driverID;
  memcpy(d->driverName, driver.driverName, sizeof d->driverName);
  memcpy(d->driverInfo, driver.driverInfo, sizeof d->driverInfo);
}

/* @return a queue family with compute, preferring one with graphics too, as
 * browsers use */
static uint32_t queue_family(VkPhysicalDevice phys, uint32_t *timestampBits) {
  uint32_t count = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(phys, &count, NULL);
  VkQueueFamilyProperties *families = xcalloc(count, sizeof *families);
  vkGetPhysicalDeviceQueueFamilyProperties(phys, &count, families);
  uint32_t found = UINT32_MAX;
  const VkQueueFlags both = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
  for (uint32_t i = 0; i < count && found == UINT32_MAX; i++) {
    if ((families[i].queueFlags & both) == both) found = i;
  }
  for (uint32_t i = 0; i < count && found == UINT32_MAX; i++) {
    if (families[i].queueFlags & VK_QUEUE_COMPUTE_BIT) found = i;
  }
  if (found == UINT32_MAX) fatal("The GPU has no queue that runs compute shaders.");
  *timestampBits = families[found].timestampValidBits;
  free(families);
  return found;
}

static uint32_t memory_type(Gpu *g, uint32_t allowed, VkMemoryPropertyFlags want,
                            VkMemoryPropertyFlags need) {
  for (int pass = 0; pass < 2; pass++) {
    VkMemoryPropertyFlags flags = pass == 0 ? want : need;
    for (uint32_t i = 0; i < g->memory.memoryTypeCount; i++) {
      VkMemoryPropertyFlags has = g->memory.memoryTypes[i].propertyFlags;
      if ((allowed & (1u << i)) && (has & flags) == flags) return i;
    }
  }
  fatal("The GPU has no suitable memory type.");
}

static VkDeviceMemory allocate(Gpu *g, VkMemoryRequirements needs, int host) {
  const VkMemoryPropertyFlags visible =
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  uint32_t type = host ? memory_type(g, needs.memoryTypeBits,
                                     visible | VK_MEMORY_PROPERTY_HOST_CACHED_BIT, visible)
                       : memory_type(g, needs.memoryTypeBits,
                                     VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
  VkMemoryAllocateInfo info = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                               .allocationSize = needs.size,
                               .memoryTypeIndex = type};
  VkDeviceMemory memory;
  CHECK(vkAllocateMemory(g->dev, &info, NULL, &memory));
  return memory;
}

/* @param host 1 for a buffer that the CPU maps, 0 for one in GPU memory */
static Buffer create_buffer(Gpu *g, VkDeviceSize size, VkBufferUsageFlags usage, int host) {
  Buffer b = {0};
  VkBufferCreateInfo info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                             .size = size,
                             .usage = usage,
                             .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
  CHECK(vkCreateBuffer(g->dev, &info, NULL, &b.buffer));
  VkMemoryRequirements needs;
  vkGetBufferMemoryRequirements(g->dev, b.buffer, &needs);
  b.memory = allocate(g, needs, host);
  CHECK(vkBindBufferMemory(g->dev, b.buffer, b.memory, 0));
  if (host) CHECK(vkMapMemory(g->dev, b.memory, 0, VK_WHOLE_SIZE, 0, &b.mapped));
  return b;
}

static void upload(Gpu *g, Buffer *to, const void *data, VkDeviceSize size) {
  memcpy(g->staging.mapped, data, size);
  VkCommandBuffer cb = gpu_commands(g, 1)[0];
  gpu_begin(cb);
  VkBufferCopy region = {.size = size};
  vkCmdCopyBuffer(cb, g->staging.buffer, to->buffer, 1, &region);
  gpu_barrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
              VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_UNIFORM_READ_BIT);
  CHECK(vkEndCommandBuffer(cb));
  gpu_submit(g, &cb, 1);
}

static void image_layout(VkCommandBuffer cb, VkImage image, VkImageLayout from, VkImageLayout to,
                         VkAccessFlags fromAccess, VkAccessFlags toAccess,
                         VkPipelineStageFlags fromStage, VkPipelineStageFlags toStage) {
  VkImageMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                                  .srcAccessMask = fromAccess,
                                  .dstAccessMask = toAccess,
                                  .oldLayout = from,
                                  .newLayout = to,
                                  .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                  .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                  .image = image,
                                  .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
  vkCmdPipelineBarrier(cb, fromStage, toStage, 0, 0, NULL, 0, NULL, 1, &barrier);
}

static Image create_image(Gpu *g, const float *pixels) {
  Image im = {0};
  VkImageCreateInfo info = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                            .imageType = VK_IMAGE_TYPE_2D,
                            .format = VK_FORMAT_R32G32B32A32_SFLOAT,
                            .extent = {IMAGE_SIZE, IMAGE_SIZE, 1},
                            .mipLevels = 1,
                            .arrayLayers = 1,
                            .samples = VK_SAMPLE_COUNT_1_BIT,
                            .tiling = VK_IMAGE_TILING_OPTIMAL,
                            .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
                            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
  CHECK(vkCreateImage(g->dev, &info, NULL, &im.image));
  VkMemoryRequirements needs;
  vkGetImageMemoryRequirements(g->dev, im.image, &needs);
  im.memory = allocate(g, needs, 0);
  CHECK(vkBindImageMemory(g->dev, im.image, im.memory, 0));

  memcpy(g->staging.mapped, pixels, IMAGE_BYTES);
  VkCommandBuffer cb = gpu_commands(g, 1)[0];
  gpu_begin(cb);
  image_layout(cb, im.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
               VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
               VK_PIPELINE_STAGE_TRANSFER_BIT);
  VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                              .imageExtent = {IMAGE_SIZE, IMAGE_SIZE, 1}};
  vkCmdCopyBufferToImage(cb, g->staging.buffer, im.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                         &region);
  image_layout(cb, im.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT,
               VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
               VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
  CHECK(vkEndCommandBuffer(cb));
  gpu_submit(g, &cb, 1);

  VkImageViewCreateInfo view = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                                .image = im.image,
                                .viewType = VK_IMAGE_VIEW_TYPE_2D,
                                .format = VK_FORMAT_R32G32B32A32_SFLOAT,
                                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
  CHECK(vkCreateImageView(g->dev, &view, NULL, &im.view));
  return im;
}
