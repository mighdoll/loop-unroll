#include "compile.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"
#include "util.h"

/* Pipeline cache data starts with a 32 byte header that names the device. */
enum { cacheHeaderSize = 32 };

static VkResult create_pipeline(Gpu *g, VkPipelineLayout layout, VkShaderModule shader,
                                const char *entry, VkPipelineCreateFlags flags,
                                VkPipelineCache cache, VkPipeline *pipeline);
static Statistics read_statistics(Gpu *g, VkPipeline pipeline);
static Blob cache_data(Gpu *g, VkPipelineCache cache);
static const Statistic *find(const Statistics *s, const char *name);

Compiled compile(Gpu *g, VkPipelineLayout layout, const SpvModule *module) {
  Compiled c = {0};
  VkShaderModuleCreateInfo info = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                                   .codeSize = module->count * 4,
                                   .pCode = module->words};
  VkShaderModule shader;
  c.result = vkCreateShaderModule(g->dev, &info, NULL, &shader);
  if (c.result != VK_SUCCESS) return c;
  const char *entry = spirv_entry_name(module->words, module->count);
  VkPipelineCacheCreateInfo cacheInfo = {.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
  VkPipelineCache cache;
  CHECK(vkCreatePipelineCache(g->dev, &cacheInfo, NULL, &cache));
  double start = clock_ms();
  c.result = create_pipeline(g, layout, shader, entry, 0, cache, &c.pipeline);
  c.ms = clock_ms() - start;
  if (c.result == VK_SUCCESS) {
    c.cache = cache_data(g, cache);
    VkPipeline captured;
    VkPipelineCreateFlags capture = VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR;
    if (g->hasStatistics &&
        create_pipeline(g, layout, shader, entry, capture, VK_NULL_HANDLE, &captured) ==
            VK_SUCCESS) {
      c.stats = read_statistics(g, captured);
      vkDestroyPipeline(g->dev, captured, NULL);
    }
  }
  vkDestroyPipelineCache(g->dev, cache, NULL);
  vkDestroyShaderModule(g->dev, shader, NULL);
  return c;
}

void compiled_free(Gpu *g, Compiled *c) {
  if (c->pipeline) vkDestroyPipeline(g->dev, c->pipeline, NULL);
  free(c->stats.items);
  free(c->cache.data);
  *c = (Compiled){0};
}

/* @return 1 if `name` contains "hash" in any case */
static int is_hash(const char *name) {
  char lower[sizeof ((Statistic *)0)->name];
  size_t i = 0;
  for (; name[i] && i + 1 < sizeof lower; i++) lower[i] = (char)tolower((unsigned char)name[i]);
  lower[i] = 0;
  return strstr(lower, "hash") != NULL;
}

void compile_mark_unstable(Statistics *loop, const Statistics *again) {
  for (int i = 0; i < loop->count; i++) {
    Statistic *s = &loop->items[i];
    const Statistic *other = find(again, s->name);
    s->ignored = is_hash(s->name) || !other || strcmp(other->value, s->value) != 0;
  }
}

Code compare_statistics(const Statistics *loop, const Statistics *variant) {
  if (!loop->count || !variant->count) return CODE_UNKNOWN;
  int compared = 0;
  for (int i = 0; i < loop->count; i++) {
    const Statistic *s = &loop->items[i];
    if (s->ignored) continue;
    const Statistic *other = find(variant, s->name);
    if (!other || strcmp(other->value, s->value) != 0) return CODE_DIFFERENT;
    compared++;
  }
  return compared ? CODE_SAME : CODE_UNKNOWN;
}

uint64_t blob_hash(const Blob *b) {
  uint64_t hash = 0xcbf29ce484222325ull;
  for (size_t i = cacheHeaderSize; i < b->size; i++) {
    hash = (hash ^ b->data[i]) * 0x100000001b3ull;
  }
  return hash;
}

static VkResult create_pipeline(Gpu *g, VkPipelineLayout layout, VkShaderModule shader,
                                const char *entry, VkPipelineCreateFlags flags,
                                VkPipelineCache cache, VkPipeline *pipeline) {
  VkComputePipelineCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .flags = flags,
      .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                .module = shader,
                .pName = entry},
      .layout = layout};
  *pipeline = VK_NULL_HANDLE;
  return vkCreateComputePipelines(g->dev, cache, 1, &info, NULL, pipeline);
}

static void format_value(const VkPipelineExecutableStatisticKHR *s, char *out, size_t size) {
  switch (s->format) {
    case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_BOOL32_KHR:
      snprintf(out, size, "%s", s->value.b32 ? "true" : "false");
      break;
    case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_INT64_KHR:
      snprintf(out, size, "%lld", (long long)s->value.i64);
      break;
    case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_UINT64_KHR:
      snprintf(out, size, "%llu", (unsigned long long)s->value.u64);
      break;
    default:
      snprintf(out, size, "%.6g", s->value.f64);
  }
}

static Statistics read_statistics(Gpu *g, VkPipeline pipeline) {
  Statistics result = {0};
  VkPipelineInfoKHR info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR, .pipeline = pipeline};
  uint32_t count = 0;
  if (vkGetPipelineExecutablePropertiesKHR(g->dev, &info, &count, NULL) != VK_SUCCESS) {
    return result;
  }
  VkPipelineExecutablePropertiesKHR *executables = xcalloc(count + 1, sizeof *executables);
  for (uint32_t i = 0; i < count; i++) {
    executables[i].sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_PROPERTIES_KHR;
  }
  CHECK(vkGetPipelineExecutablePropertiesKHR(g->dev, &info, &count, executables));
  for (uint32_t e = 0; e < count; e++) {
    VkPipelineExecutableInfoKHR exec = {.sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INFO_KHR,
                                        .pipeline = pipeline,
                                        .executableIndex = e};
    uint32_t n = 0;
    CHECK(vkGetPipelineExecutableStatisticsKHR(g->dev, &exec, &n, NULL));
    VkPipelineExecutableStatisticKHR *stats = xcalloc(n + 1, sizeof *stats);
    for (uint32_t i = 0; i < n; i++) {
      stats[i].sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_STATISTIC_KHR;
    }
    CHECK(vkGetPipelineExecutableStatisticsKHR(g->dev, &exec, &n, stats));
    result.items = realloc(result.items, (result.count + n + 1) * sizeof *result.items);
    if (!result.items) fatal("Out of memory.");
    for (uint32_t i = 0; i < n; i++) {
      Statistic *s = &result.items[result.count++];
      memset(s, 0, sizeof *s);
      if (count > 1) {
        snprintf(s->name, sizeof s->name, "%.60s: %.90s", executables[e].name, stats[i].name);
      } else {
        snprintf(s->name, sizeof s->name, "%.150s", stats[i].name);
      }
      format_value(&stats[i], s->value, sizeof s->value);
    }
    free(stats);
  }
  free(executables);
  return result;
}

static Blob cache_data(Gpu *g, VkPipelineCache cache) {
  Blob b = {0};
  if (vkGetPipelineCacheData(g->dev, cache, &b.size, NULL) != VK_SUCCESS || !b.size) {
    b.size = 0;
    return b;
  }
  b.data = xcalloc(b.size, 1);
  if (vkGetPipelineCacheData(g->dev, cache, &b.size, b.data) != VK_SUCCESS) b.size = 0;
  return b;
}

static const Statistic *find(const Statistics *s, const char *name) {
  for (int i = 0; i < s->count; i++) {
    if (strcmp(s->items[i].name, name) == 0) return &s->items[i];
  }
  return NULL;
}
