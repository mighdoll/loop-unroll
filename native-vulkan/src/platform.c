#if defined(__APPLE__)
#define _DARWIN_C_SOURCE
#elif !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#endif
#include "platform.h"

#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>
#endif
#if defined(__ANDROID__)
#include <sys/system_properties.h>
#endif
#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif

#if defined(_WIN32)

void *library_open(const char *const *names) {
  for (; *names; names++) {
    HMODULE library = LoadLibraryA(*names);
    if (library) return (void *)library;
  }
  return NULL;
}

void *library_symbol(void *library, const char *name) {
  return (void *)(size_t)GetProcAddress((HMODULE)library, name);
}

double clock_ms(void) {
  static LARGE_INTEGER frequency;
  if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  return (double)now.QuadPart * 1000.0 / (double)frequency.QuadPart;
}

typedef LONG(WINAPI *RtlGetVersionFn)(OSVERSIONINFOW *);
typedef const char *(*WineGetVersionFn)(void);

void os_describe(char *out, size_t size) {
  // GetVersionEx reports Windows 8 to programs without a manifest, so this
  // asks ntdll.
  HMODULE ntdll = GetModuleHandleA("ntdll.dll");
  RtlGetVersionFn getVersion =
      (RtlGetVersionFn)(size_t)GetProcAddress(ntdll, "RtlGetVersion");
  OSVERSIONINFOW v = {.dwOSVersionInfoSize = sizeof v};
  if (getVersion) getVersion(&v);
  const char *name = "Windows";
  if (v.dwMajorVersion == 10) name = v.dwBuildNumber >= 22000 ? "Windows 11" : "Windows 10";
  SYSTEM_INFO info;
  GetNativeSystemInfo(&info);
  const char *arch = info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64   ? "x86_64"
                     : info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64 ? "arm64"
                                                                                  : "other";
  int n = snprintf(out, size, "%s (%lu.%lu.%lu), %s", name, v.dwMajorVersion,
                   v.dwMinorVersion, v.dwBuildNumber, arch);
  WineGetVersionFn wine = (WineGetVersionFn)(size_t)GetProcAddress(ntdll, "wine_get_version");
  if (wine && n > 0 && (size_t)n < size) snprintf(out + n, size - n, ", Wine %s", wine());
}

int executable_dir(char *out, size_t size) {
  DWORD n = GetModuleFileNameA(NULL, out, (DWORD)size);
  if (n == 0 || n >= size) return -1;
  char *slash = strrchr(out, '\\');
  if (!slash) return -1;
  *slash = 0;
  return 0;
}

int console_is_own(void) {
  DWORD processes[2];
  return GetConsoleProcessList(processes, 2) == 1;
}

#else

void *library_open(const char *const *names) {
  for (; *names; names++) {
    void *library = dlopen(*names, RTLD_NOW | RTLD_LOCAL);
    if (library) return library;
  }
  return NULL;
}

void *library_symbol(void *library, const char *name) { return dlsym(library, name); }

double clock_ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1e6;
}

int console_is_own(void) { return 0; }

int executable_dir(char *out, size_t size) {
#if defined(__linux__)
  ssize_t n = readlink("/proc/self/exe", out, size - 1);
  if (n <= 0) return -1;
  out[n] = 0;
  char *slash = strrchr(out, '/');
  if (!slash) return -1;
  *slash = 0;
  return 0;
#else
  (void)out, (void)size;
  return -1;
#endif
}

#if defined(__ANDROID__)

static const char *property(const char *name, char *value) {
  if (__system_property_get(name, value) <= 0) strcpy(value, "?");
  return value;
}

void os_describe(char *out, size_t size) {
  char release[PROP_VALUE_MAX], sdk[PROP_VALUE_MAX], maker[PROP_VALUE_MAX],
      model[PROP_VALUE_MAX], soc[PROP_VALUE_MAX];
  // ro.soc.model is new in Android 12. Older versions have the platform name.
  if (__system_property_get("ro.soc.model", soc) <= 0) property("ro.board.platform", soc);
  struct utsname u;
  uname(&u);
  snprintf(out, size, "Android %s (API %s), %s %s, SoC %s, %s",
           property("ro.build.version.release", release), property("ro.build.version.sdk", sdk),
           property("ro.product.manufacturer", maker), property("ro.product.model", model), soc,
           u.machine);
}

#else

#if !defined(__APPLE__)
/* @return the PRETTY_NAME line of /etc/os-release, such as "Ubuntu 24.04 LTS",
 * or an empty string */
static void linux_distribution(char *out, size_t size) {
  out[0] = 0;
  FILE *f = fopen("/etc/os-release", "r");
  if (!f) return;
  char line[256];
  while (fgets(line, sizeof line, f)) {
    if (strncmp(line, "PRETTY_NAME=", 12)) continue;
    char *value = line + 12;
    value[strcspn(value, "\r\n")] = 0;
    size_t length = strlen(value);
    if (length >= 2 && value[0] == '"' && value[length - 1] == '"') {
      value[length - 1] = 0;
      value++;
    }
    snprintf(out, size, ", %.120s", value);
  }
  fclose(f);
}
#endif

void os_describe(char *out, size_t size) {
  struct utsname u;
  uname(&u);
  char extra[160] = "";
#if defined(__APPLE__)
  char version[64] = "";
  size_t length = sizeof version;
  if (sysctlbyname("kern.osproductversion", version, &length, NULL, 0) == 0)
    snprintf(extra, sizeof extra, ", macOS %s", version);
#else
  linux_distribution(extra, sizeof extra);
#endif
  snprintf(out, size, "%s %s, %s%s", u.sysname, u.release, u.machine, extra);
}

#endif
#endif
