/* What differs between Windows, Linux, Android, and macOS. */
#ifndef PLATFORM_H
#define PLATFORM_H

#include <stddef.h>

/* @return a handle to the first library in `names` that loads, or null */
void *library_open(const char *const *names);
void *library_symbol(void *library, const char *name);

/* @return milliseconds from a monotonic clock */
double clock_ms(void);

/* Writes the operating system's name, version, and CPU architecture, with
 * the phone model on Android. It leaves out the host name and user name. */
void os_describe(char *out, size_t size);

/* Writes the directory that holds the program.
 * @return 0, or -1 if it isn't known */
int executable_dir(char *out, size_t size);

/* @return 1 if the program has a console window of its own, as when it's
 * started from Windows Explorer, which closes the window when it exits */
int console_is_own(void);

#endif
