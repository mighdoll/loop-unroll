/* Error handling for the whole program. */
#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>

#include "vk.h"

/* Prints a message, saves the results so far, and exits. main.c defines it,
 * because it holds the results. */
_Noreturn void fatal(const char *format, ...);

/* Calls fatal() with the function's name and the result's name. */
_Noreturn void vk_fail(const char *call, VkResult result);

#define CHECK(call)                           \
  do {                                        \
    VkResult result_ = (call);                \
    if (result_ != VK_SUCCESS) vk_fail(#call, result_); \
  } while (0)

/* calloc that exits when memory runs out */
void *xcalloc(size_t count, size_t size);

#endif
