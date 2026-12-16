/* Compiles a SPIR-V compute shader into a Vulkan pipeline and prints what
 * VK_KHR_pipeline_executable_properties reports about it: the driver's
 * statistics, and its internal representations, such as the final assembly.
 *
 * Usage: vkpipe <buffers|kuwahara> <in.spv> <out dir>
 *   buffers   bindings 0 and 1 are storage buffers, 2 a uniform buffer
 *   kuwahara  0 and 3 are sampled images, 1 a storage buffer, 2 a uniform
 *
 * It enables the features that Dawn enables when a device has them:
 * robustBufferAccess, VK_EXT_robustness2, the Vulkan memory model, and
 * maximal reconvergence. Statistics go to stdout as "name\tvalue" lines, and
 * each representation to <out dir>/<executable>-<n>.txt. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#define check(call)                                                   \
  do {                                                                \
    VkResult r_ = (call);                                             \
    if (r_ != VK_SUCCESS) {                                           \
      fprintf(stderr, "%s failed: %d\n", #call, r_);                  \
      exit(1);                                                        \
    }                                                                 \
  } while (0)

/* Extension functions, which the loader doesn't export. */
static PFN_vkGetPipelineExecutablePropertiesKHR get_executables;
static PFN_vkGetPipelineExecutableStatisticsKHR get_statistics;
static PFN_vkGetPipelineExecutableInternalRepresentationsKHR get_representations;

static uint32_t *read_spv(const char *path, size_t *size);
static const char *entry_name(const uint32_t *words, size_t count);
static VkDevice create_device(VkPhysicalDevice phys);
static VkPipelineLayout create_layout(VkDevice dev, int kuwahara);
static void print_executables(VkDevice dev, VkPipeline pipe, const char *dir);

int main(int argc, char **argv) {
  if (argc != 4) {
    fprintf(stderr, "usage: vkpipe <buffers|kuwahara> <in.spv> <out dir>\n");
    return 2;
  }
  int kuwahara = strcmp(argv[1], "kuwahara") == 0;
  VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                           .apiVersion = VK_API_VERSION_1_3};
  VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                              .pApplicationInfo = &app};
  VkInstance inst;
  check(vkCreateInstance(&ici, NULL, &inst));
  uint32_t n = 1;
  VkPhysicalDevice phys;
  VkResult r = vkEnumeratePhysicalDevices(inst, &n, &phys);
  if ((r != VK_SUCCESS && r != VK_INCOMPLETE) || n == 0) {
    fprintf(stderr, "no Vulkan device\n");
    return 1;
  }
  VkPhysicalDeviceDriverProperties driver = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
  VkPhysicalDeviceProperties2 props = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &driver};
  vkGetPhysicalDeviceProperties2(phys, &props);
  printf("device\t%s\ndriver\t%s %s\n", props.properties.deviceName,
         driver.driverName, driver.driverInfo);

  VkDevice dev = create_device(phys);
  get_executables = (PFN_vkGetPipelineExecutablePropertiesKHR)vkGetDeviceProcAddr(
      dev, "vkGetPipelineExecutablePropertiesKHR");
  get_statistics = (PFN_vkGetPipelineExecutableStatisticsKHR)vkGetDeviceProcAddr(
      dev, "vkGetPipelineExecutableStatisticsKHR");
  get_representations = (PFN_vkGetPipelineExecutableInternalRepresentationsKHR)
      vkGetDeviceProcAddr(dev, "vkGetPipelineExecutableInternalRepresentationsKHR");
  size_t size;
  uint32_t *code = read_spv(argv[2], &size);
  VkShaderModuleCreateInfo smci = {
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = size,
      .pCode = code};
  VkShaderModule module;
  check(vkCreateShaderModule(dev, &smci, NULL, &module));
  VkComputePipelineCreateInfo cpci = {
      .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .flags = VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR |
               VK_PIPELINE_CREATE_CAPTURE_INTERNAL_REPRESENTATIONS_BIT_KHR,
      .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                .module = module,
                .pName = entry_name(code, size / 4)},
      .layout = create_layout(dev, kuwahara)};
  VkPipeline pipe;
  check(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cpci, NULL, &pipe));
  print_executables(dev, pipe, argv[3]);
  return 0;
}

static uint32_t *read_spv(const char *path, size_t *size) {
  FILE *f = fopen(path, "rb");
  if (!f) {
    perror(path);
    exit(1);
  }
  fseek(f, 0, SEEK_END);
  *size = (size_t)ftell(f);
  fseek(f, 0, SEEK_SET);
  uint32_t *words = malloc(*size);
  if (fread(words, 1, *size, f) != *size) exit(1);
  fclose(f);
  return words;
}

/* @return the name of the module's first OpEntryPoint */
static const char *entry_name(const uint32_t *words, size_t count) {
  for (size_t i = 5; i < count; i += words[i] >> 16) {
    if ((words[i] & 0xffff) == 15) return (const char *)&words[i + 3];
  }
  fprintf(stderr, "no entry point\n");
  exit(1);
}

static int has_extension(VkPhysicalDevice phys, const char *name) {
  uint32_t n = 0;
  vkEnumerateDeviceExtensionProperties(phys, NULL, &n, NULL);
  VkExtensionProperties *exts = calloc(n, sizeof *exts);
  vkEnumerateDeviceExtensionProperties(phys, NULL, &n, exts);
  int found = 0;
  for (uint32_t i = 0; i < n; i++) found |= strcmp(exts[i].extensionName, name) == 0;
  free(exts);
  return found;
}

static VkDevice create_device(VkPhysicalDevice phys) {
  const char *exts[3];
  uint32_t n = 0;
  exts[n++] = VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME;
  VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR exec = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR,
      .pipelineExecutableInfo = VK_TRUE};
  VkPhysicalDeviceVulkan12Features v12 = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
      .pNext = &exec,
      .vulkanMemoryModel = VK_TRUE,
      .vulkanMemoryModelDeviceScope = VK_TRUE};
  void *next = &v12;
  VkPhysicalDeviceRobustness2FeaturesEXT robust = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT,
      .robustBufferAccess2 = VK_TRUE,
      .robustImageAccess2 = VK_TRUE};
  if (has_extension(phys, VK_EXT_ROBUSTNESS_2_EXTENSION_NAME)) {
    exts[n++] = VK_EXT_ROBUSTNESS_2_EXTENSION_NAME;
    robust.pNext = next;
    next = &robust;
  }
  VkPhysicalDeviceShaderMaximalReconvergenceFeaturesKHR reconv = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_MAXIMAL_RECONVERGENCE_FEATURES_KHR,
      .shaderMaximalReconvergence = VK_TRUE};
  if (has_extension(phys, VK_KHR_SHADER_MAXIMAL_RECONVERGENCE_EXTENSION_NAME)) {
    exts[n++] = VK_KHR_SHADER_MAXIMAL_RECONVERGENCE_EXTENSION_NAME;
    reconv.pNext = next;
    next = &reconv;
  }
  VkPhysicalDeviceFeatures2 features = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
      .pNext = next,
      .features = {.robustBufferAccess = VK_TRUE}};
  float priority = 1;
  VkDeviceQueueCreateInfo queue = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                   .queueCount = 1,
                                   .pQueuePriorities = &priority};
  VkDeviceCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                            .pNext = &features,
                            .queueCreateInfoCount = 1,
                            .pQueueCreateInfos = &queue,
                            .enabledExtensionCount = n,
                            .ppEnabledExtensionNames = exts};
  VkDevice dev;
  check(vkCreateDevice(phys, &dci, NULL, &dev));
  return dev;
}

static VkPipelineLayout create_layout(VkDevice dev, int kuwahara) {
  VkDescriptorType types[4] = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                               VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                               VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                               VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE};
  if (kuwahara) types[0] = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
  VkDescriptorSetLayoutBinding bindings[4];
  uint32_t count = kuwahara ? 4 : 3;
  for (uint32_t i = 0; i < count; i++) {
    bindings[i] = (VkDescriptorSetLayoutBinding){
        .binding = i,
        .descriptorType = types[i],
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
  }
  VkDescriptorSetLayoutCreateInfo dslci = {
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = count,
      .pBindings = bindings};
  VkDescriptorSetLayout set;
  check(vkCreateDescriptorSetLayout(dev, &dslci, NULL, &set));
  VkPipelineLayoutCreateInfo plci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                                     .setLayoutCount = 1,
                                     .pSetLayouts = &set};
  VkPipelineLayout layout;
  check(vkCreatePipelineLayout(dev, &plci, NULL, &layout));
  return layout;
}

static void print_statistic(const VkPipelineExecutableStatisticKHR *s) {
  printf("%s\t", s->name);
  switch (s->format) {
    case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_BOOL32_KHR:
      printf("%u\n", s->value.b32);
      break;
    case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_INT64_KHR:
      printf("%lld\n", (long long)s->value.i64);
      break;
    case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_UINT64_KHR:
      printf("%llu\n", (unsigned long long)s->value.u64);
      break;
    default:
      printf("%g\n", s->value.f64);
  }
}

static void print_executables(VkDevice dev, VkPipeline pipe, const char *dir) {
  VkPipelineInfoKHR info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR, .pipeline = pipe};
  uint32_t n = 0;
  check(get_executables(dev, &info, &n, NULL));
  VkPipelineExecutablePropertiesKHR *execs = calloc(n, sizeof *execs);
  for (uint32_t i = 0; i < n; i++)
    execs[i].sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_PROPERTIES_KHR;
  check(get_executables(dev, &info, &n, execs));
  for (uint32_t e = 0; e < n; e++) {
    printf("executable\t%s (subgroup %u)\n", execs[e].name, execs[e].subgroupSize);
    VkPipelineExecutableInfoKHR exec = {.sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INFO_KHR,
                                        .pipeline = pipe,
                                        .executableIndex = e};
    uint32_t ns = 0;
    check(get_statistics(dev, &exec, &ns, NULL));
    VkPipelineExecutableStatisticKHR *stats = calloc(ns, sizeof *stats);
    for (uint32_t i = 0; i < ns; i++)
      stats[i].sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_STATISTIC_KHR;
    check(get_statistics(dev, &exec, &ns, stats));
    for (uint32_t i = 0; i < ns; i++) print_statistic(&stats[i]);

    uint32_t nr = 0;
    check(get_representations(dev, &exec, &nr, NULL));
    VkPipelineExecutableInternalRepresentationKHR *reps = calloc(nr, sizeof *reps);
    for (uint32_t i = 0; i < nr; i++)
      reps[i].sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INTERNAL_REPRESENTATION_KHR;
    check(get_representations(dev, &exec, &nr, reps));
    for (uint32_t i = 0; i < nr; i++) reps[i].pData = calloc(1, reps[i].dataSize + 1);
    check(get_representations(dev, &exec, &nr, reps));
    for (uint32_t i = 0; i < nr; i++) {
      char path[4096];
      snprintf(path, sizeof path, "%s/%u-%u.txt", dir, e, i);
      FILE *f = fopen(path, "w");
      if (!f) {
        perror(path);
        exit(1);
      }
      fprintf(f, "%s\n%s\n\n%s", reps[i].name, reps[i].description, (char *)reps[i].pData);
      fclose(f);
      printf("representation\t%s\t%s\n", reps[i].name, path);
    }
  }
}
