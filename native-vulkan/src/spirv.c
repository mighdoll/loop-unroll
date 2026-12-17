#include "spirv.h"

#include <stdio.h>
#include <string.h>

enum { opEntryPoint = 15, opVariable = 59, opLoopMerge = 246 };
enum { storagePushConstant = 9 };
enum { controlUnroll = 1, controlDontUnroll = 2 };

/* Instructions start after the 5 word header. Each one's first word holds
 * its length in words in the high half and its opcode in the low half. */
#define FOR_EACH_INSTRUCTION(i, words, count) \
  for (size_t i = 5; i < (count) && (words[i] >> 16); i += words[i] >> 16)

const char *spirv_entry_name(const uint32_t *words, size_t count) {
  FOR_EACH_INSTRUCTION(i, words, count) {
    if ((words[i] & 0xffff) == opEntryPoint) return (const char *)&words[i + 3];
  }
  return NULL;
}

LoopControls spirv_loop_controls(const uint32_t *words, size_t count) {
  LoopControls c = {0};
  FOR_EACH_INSTRUCTION(i, words, count) {
    if ((words[i] & 0xffff) != opLoopMerge) continue;
    uint32_t control = words[i + 3];
    if (control == 0) c.none++;
    else if (control == controlUnroll) c.unroll++;
    else if (control == controlDontUnroll) c.dontUnroll++;
    else c.other++;
  }
  return c;
}

int spirv_has_push_constants(const uint32_t *words, size_t count) {
  FOR_EACH_INSTRUCTION(i, words, count) {
    if ((words[i] & 0xffff) == opVariable && words[i + 3] == storagePushConstant) return 1;
  }
  return 0;
}

const SpvModule *spirv_module(const char *set, const char *kernel, const char *variant) {
  char name[96];
  snprintf(name, sizeof name, "%s/%s-%s", set, kernel, variant);
  for (int i = 0; i < spvModuleCount; i++) {
    if (strcmp(spvModules[i].name, name) == 0) return &spvModules[i];
  }
  return NULL;
}
