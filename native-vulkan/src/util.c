#include "util.h"

#include <stdlib.h>
#include <string.h>

_Noreturn void vk_fail(const char *call, VkResult result) {
  int length = (int)strcspn(call, "(");
  if (result == VK_ERROR_DEVICE_LOST) {
    fatal("The GPU stopped responding (%.*s returned VK_ERROR_DEVICE_LOST). The driver "
          "may have reset it, as Windows does when the GPU spends more than 2 seconds on "
          "one task.",
          length, call);
  }
  fatal("%.*s failed with %s.", length, call, vk_result_name(result));
}

void *xcalloc(size_t count, size_t size) {
  void *p = calloc(count ? count : 1, size);
  if (!p) fatal("Out of memory.");
  return p;
}
