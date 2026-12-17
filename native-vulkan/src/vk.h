/* Vulkan functions, loaded from the Vulkan library at run time, so that a
 * machine without Vulkan gets a message rather than a loader error. Each
 * function is a global pointer with the function's own name. */
#ifndef VK_H
#define VK_H

#define VK_NO_PROTOTYPES
#include <stddef.h>
#include <vulkan/vulkan.h>

#define VK_GLOBAL_FUNCTIONS(X)              \
  X(vkCreateInstance)                       \
  X(vkEnumerateInstanceExtensionProperties) \
  X(vkEnumerateInstanceVersion)

#define VK_INSTANCE_FUNCTIONS(X)                  \
  X(vkDestroyInstance)                            \
  X(vkEnumeratePhysicalDevices)                   \
  X(vkGetPhysicalDeviceProperties)                \
  X(vkGetPhysicalDeviceProperties2)               \
  X(vkGetPhysicalDeviceFeatures2)                 \
  X(vkGetPhysicalDeviceQueueFamilyProperties)     \
  X(vkGetPhysicalDeviceMemoryProperties)          \
  X(vkGetPhysicalDeviceFormatProperties)          \
  X(vkEnumerateDeviceExtensionProperties)         \
  X(vkCreateDevice)                               \
  X(vkGetDeviceProcAddr)

#define VK_DEVICE_FUNCTIONS(X)          \
  X(vkDestroyDevice)                    \
  X(vkGetDeviceQueue)                   \
  X(vkDeviceWaitIdle)                   \
  X(vkCreateBuffer)                     \
  X(vkDestroyBuffer)                    \
  X(vkGetBufferMemoryRequirements)      \
  X(vkBindBufferMemory)                 \
  X(vkCreateImage)                      \
  X(vkDestroyImage)                     \
  X(vkGetImageMemoryRequirements)       \
  X(vkBindImageMemory)                  \
  X(vkCreateImageView)                  \
  X(vkDestroyImageView)                 \
  X(vkAllocateMemory)                   \
  X(vkFreeMemory)                       \
  X(vkMapMemory)                        \
  X(vkUnmapMemory)                      \
  X(vkCreateShaderModule)               \
  X(vkDestroyShaderModule)              \
  X(vkCreateDescriptorSetLayout)        \
  X(vkDestroyDescriptorSetLayout)       \
  X(vkCreatePipelineLayout)             \
  X(vkDestroyPipelineLayout)            \
  X(vkCreatePipelineCache)              \
  X(vkGetPipelineCacheData)             \
  X(vkDestroyPipelineCache)             \
  X(vkCreateComputePipelines)           \
  X(vkDestroyPipeline)                  \
  X(vkCreateDescriptorPool)             \
  X(vkDestroyDescriptorPool)            \
  X(vkAllocateDescriptorSets)           \
  X(vkUpdateDescriptorSets)             \
  X(vkCreateCommandPool)                \
  X(vkDestroyCommandPool)               \
  X(vkResetCommandPool)                 \
  X(vkAllocateCommandBuffers)           \
  X(vkBeginCommandBuffer)               \
  X(vkEndCommandBuffer)                 \
  X(vkCmdBindPipeline)                  \
  X(vkCmdBindDescriptorSets)            \
  X(vkCmdDispatch)                      \
  X(vkCmdPushConstants)                 \
  X(vkCmdPipelineBarrier)               \
  X(vkCmdWriteTimestamp)                \
  X(vkCmdResetQueryPool)                \
  X(vkCmdCopyBuffer)                    \
  X(vkCmdCopyBufferToImage)             \
  X(vkCmdFillBuffer)                    \
  X(vkCreateQueryPool)                  \
  X(vkDestroyQueryPool)                 \
  X(vkGetQueryPoolResults)              \
  X(vkCreateFence)                      \
  X(vkDestroyFence)                     \
  X(vkWaitForFences)                    \
  X(vkResetFences)                      \
  X(vkQueueSubmit)

/* From VK_KHR_pipeline_executable_properties, null without it. */
#define VK_STATISTICS_FUNCTIONS(X)           \
  X(vkGetPipelineExecutablePropertiesKHR)   \
  X(vkGetPipelineExecutableStatisticsKHR)

#define VK_DECLARE(name) extern PFN_##name name;
VK_GLOBAL_FUNCTIONS(VK_DECLARE)
VK_INSTANCE_FUNCTIONS(VK_DECLARE)
VK_DEVICE_FUNCTIONS(VK_DECLARE)
VK_STATISTICS_FUNCTIONS(VK_DECLARE)
#undef VK_DECLARE

/* Loads the Vulkan library and its global functions.
 * @return 0, or -1 with a message for the user in `error` */
int vk_load(char *error, size_t size);
void vk_load_instance(VkInstance instance);
void vk_load_device(VkDevice device);

/* @return the name of a VkResult, such as "VK_ERROR_DEVICE_LOST" */
const char *vk_result_name(VkResult result);

#endif
