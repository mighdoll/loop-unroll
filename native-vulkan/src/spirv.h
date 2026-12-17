/* What the program reads from a SPIR-V module before it hands the module to
 * the driver. */
#ifndef SPIRV_H
#define SPIRV_H

#include <stddef.h>
#include <stdint.h>

/* A module that the program embeds, from spv/<set>/<kernel>-<variant>.spv.
 * embed.sh writes the list. */
typedef struct {
  const char *name;
  const uint32_t *words;
  size_t count;
} SpvModule;

extern const SpvModule spvModules[];
extern const int spvModuleCount;

/* @return the module named "<set>/<kernel>-<variant>", or null */
const SpvModule *spirv_module(const char *set, const char *kernel, const char *variant);

/* The number of OpLoopMerge instructions with each loop control. */
typedef struct {
  int none, unroll, dontUnroll, other;
} LoopControls;

/* @return the name of the module's first OpEntryPoint, or null */
const char *spirv_entry_name(const uint32_t *words, size_t count);

LoopControls spirv_loop_controls(const uint32_t *words, size_t count);

/* @return 1 if the module has a push constant block, which is where Dawn's
 * immediates, such as the zero that its control-flow guards test, live */
int spirv_has_push_constants(const uint32_t *words, size_t count);

#endif
