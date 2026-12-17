/* The Vulkan device, and the buffers, images, and descriptors that every
 * kernel uses. */
#ifndef GPU_H
#define GPU_H

#include <stdint.h>

#include "kernels.h"
#include "vk.h"

typedef struct {
  VkPhysicalDevice handle;
  VkPhysicalDeviceProperties props;
  /* 0 and empty when the driver doesn't report them */
  VkDriverId driverId;
  char driverName[VK_MAX_DRIVER_NAME_SIZE];
  char driverInfo[VK_MAX_DRIVER_INFO_SIZE];
} Device;

typedef struct {
  VkBuffer buffer;
  VkDeviceMemory memory;
  /* for host visible buffers, their memory, mapped */
  void *mapped;
} Buffer;

typedef struct {
  VkImage image;
  VkDeviceMemory memory;
  VkImageView view;
} Image;

/* A kernel's descriptor set, which all its variants share. */
typedef struct {
  VkDescriptorSetLayout setLayout;
  VkPipelineLayout layout;
  /* `layout` with 4 bytes of push constants, for the zero that Dawn's
   * control-flow guards test */
  VkPipelineLayout pushLayout;
  VkDescriptorPool pool;
  VkDescriptorSet set;
} Bindings;

typedef struct {
  VkInstance instance;
  uint32_t loaderVersion;
  Device *devices;
  int deviceCount;

  Device *device;
  VkDevice dev;
  VkQueue queue;
  VkPhysicalDeviceMemoryProperties memory;
  /* 0 if the queue has no timestamps */
  uint32_t timestampBits;
  /* 1 if VK_KHR_pipeline_executable_properties is enabled */
  int hasStatistics;
  /* 1 if VK_KHR_shader_maximal_reconvergence is enabled */
  int hasReconvergence;

  VkCommandPool pool;
  VkCommandBuffer *commands;
  uint32_t commandCount;
  VkFence fence;
  VkQueryPool queries;
  uint32_t queryCount;

  /* binding 0 for the kernels without images, THREAD_PERIOD vec4s */
  Buffer src;
  /* binding 1, THREAD_PERIOD vec4s */
  Buffer dst;
  Buffer params;
  Buffer staging;
  Buffer readback;
  /* bindings 0 and 3 for the Kuwahara kernel, made when it first runs */
  Image images[2];
} Gpu;

/* Creates the Vulkan instance and lists the devices.
 * @return 0, or -1 with a message for the user in `error` */
int gpu_init(Gpu *g, char *error, size_t size);

/* @return the index of the device to use by default: the first discrete
 * GPU, then integrated, then virtual, then any */
int gpu_default_device(const Gpu *g);

/* @return 1 if the device has Vulkan 1.1, which the SPIR-V 1.3 needs */
int gpu_device_usable(const Device *d);

/* Creates the logical device, its queue, and the buffers. */
void gpu_open(Gpu *g, int deviceIndex);

/* @return 0, or -1 with the reason in `error` if the device can't run the
 * kernel */
int gpu_supports(Gpu *g, const Kernel *k, char *error, size_t size);

/* Writes the kernel's parameters and creates its descriptor set. */
Bindings gpu_bind(Gpu *g, const Kernel *k);
void gpu_unbind(Gpu *g, Bindings *b);

/* @return `count` command buffers, ready to record. They are valid until the
 * next call. */
VkCommandBuffer *gpu_commands(Gpu *g, uint32_t count);
void gpu_begin(VkCommandBuffer cb);

/* Submits the command buffers in one batch and waits for them. */
void gpu_submit(Gpu *g, VkCommandBuffer *cbs, uint32_t count);

/* Makes room in the timestamp query pool for `count` queries. */
void gpu_reserve_queries(Gpu *g, uint32_t count);

/* Records a global memory barrier. */
void gpu_barrier(VkCommandBuffer cb, VkPipelineStageFlags fromStage, VkAccessFlags fromAccess,
                 VkPipelineStageFlags toStage, VkAccessFlags toAccess);

/* Records a barrier between compute shader writes and the reads and writes
 * that follow. */
void gpu_compute_barrier(VkCommandBuffer cb);

/* Writes the driver's version in the vendor's usual form, such as
 * "560.35.3.0" for NVIDIA. */
void gpu_driver_version(const Device *d, char *out, size_t size);

/* Writes a Vulkan version number, such as "1.3.280". */
void gpu_version(uint32_t version, char *out, size_t size);

#endif
