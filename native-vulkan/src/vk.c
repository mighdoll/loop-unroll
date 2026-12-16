#include "vk.h"

#include <stdio.h>

#include "platform.h"

#define VK_DEFINE(name) PFN_##name name;
VK_GLOBAL_FUNCTIONS(VK_DEFINE)
VK_INSTANCE_FUNCTIONS(VK_DEFINE)
VK_DEVICE_FUNCTIONS(VK_DEFINE)
VK_STATISTICS_FUNCTIONS(VK_DEFINE)
#undef VK_DEFINE

static PFN_vkGetInstanceProcAddr getInstanceProcAddr;

#if defined(_WIN32)
static const char *const libraryNames[] = {"vulkan-1.dll", NULL};
#elif defined(__ANDROID__)
static const char *const libraryNames[] = {"libvulkan.so", NULL};
#elif defined(__APPLE__)
static const char *const libraryNames[] = {"libvulkan.1.dylib", "libvulkan.dylib",
                                           "libMoltenVK.dylib", NULL};
#else
static const char *const libraryNames[] = {"libvulkan.so.1", "libvulkan.so", NULL};
#endif

int vk_load(char *error, size_t size) {
  void *library = library_open(libraryNames);
  if (!library) {
    snprintf(error, size,
             "Couldn't find the Vulkan library (%s). This computer may have no "
             "Vulkan driver installed, or its GPU may not support Vulkan.",
             libraryNames[0]);
    return -1;
  }
  getInstanceProcAddr =
      (PFN_vkGetInstanceProcAddr)library_symbol(library, "vkGetInstanceProcAddr");
  if (!getInstanceProcAddr) {
    snprintf(error, size, "The Vulkan library has no vkGetInstanceProcAddr.");
    return -1;
  }
#define VK_LOAD(name) name = (PFN_##name)getInstanceProcAddr(NULL, #name);
  VK_GLOBAL_FUNCTIONS(VK_LOAD)
#undef VK_LOAD
  if (!vkCreateInstance) {
    snprintf(error, size, "The Vulkan library has no vkCreateInstance.");
    return -1;
  }
  if (!vkEnumerateInstanceVersion) {
    snprintf(error, size,
             "The Vulkan library supports only Vulkan 1.0, and this program "
             "needs Vulkan 1.1.");
    return -1;
  }
  return 0;
}

void vk_load_instance(VkInstance instance) {
#define VK_LOAD(name) name = (PFN_##name)getInstanceProcAddr(instance, #name);
  VK_INSTANCE_FUNCTIONS(VK_LOAD)
#undef VK_LOAD
}

void vk_load_device(VkDevice device) {
#define VK_LOAD(name) name = (PFN_##name)vkGetDeviceProcAddr(device, #name);
  VK_DEVICE_FUNCTIONS(VK_LOAD)
  VK_STATISTICS_FUNCTIONS(VK_LOAD)
#undef VK_LOAD
}

const char *vk_result_name(VkResult result) {
  switch (result) {
#define NAME(r) \
  case r:       \
    return #r;
    NAME(VK_SUCCESS)
    NAME(VK_NOT_READY)
    NAME(VK_TIMEOUT)
    NAME(VK_INCOMPLETE)
    NAME(VK_ERROR_OUT_OF_HOST_MEMORY)
    NAME(VK_ERROR_OUT_OF_DEVICE_MEMORY)
    NAME(VK_ERROR_INITIALIZATION_FAILED)
    NAME(VK_ERROR_DEVICE_LOST)
    NAME(VK_ERROR_MEMORY_MAP_FAILED)
    NAME(VK_ERROR_LAYER_NOT_PRESENT)
    NAME(VK_ERROR_EXTENSION_NOT_PRESENT)
    NAME(VK_ERROR_FEATURE_NOT_PRESENT)
    NAME(VK_ERROR_INCOMPATIBLE_DRIVER)
    NAME(VK_ERROR_TOO_MANY_OBJECTS)
    NAME(VK_ERROR_FORMAT_NOT_SUPPORTED)
    NAME(VK_ERROR_UNKNOWN)
    NAME(VK_ERROR_INVALID_SHADER_NV)
#undef NAME
    default:
      return "an unknown VkResult";
  }
}
