#ifndef SYS_INFO_H
#define SYS_INFO_H

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) || defined(__CYGWIN__)
#  ifdef SYS_INFO_STATIC
#    define SYS_INFO_API
#  elif defined(SYS_INFO_EXPORTS)
#    define SYS_INFO_API __declspec(dllexport)
#  else
#    define SYS_INFO_API __declspec(dllimport)
#  endif
#else
#  if defined(__GNUC__) && __GNUC__ >= 4
#    define SYS_INFO_API __attribute__((visibility("default")))
#  else
#    define SYS_INFO_API
#  endif
#endif

/**
 * OS type values written as JSON key `os_type`.
 */
#define SYS_INFO_OS_UNKNOWN 0
#define SYS_INFO_OS_LINUX   1
#define SYS_INFO_OS_WINDOWS 2
#define SYS_INFO_OS_MACOS   3

/**
 * Returns a newly allocated UTF-8 string describing this machine.
 *
 * If `json` is 0, the human-readable line is returned:
 *   Linux:   Linux 7.1.6-arch1-1; desktop[; wayland | xwayland | x11]
 *   Windows: Microsoft Windows 11 Pro 25H2 10.0.26200.9168
 *            Wine Windows 8.1 6.3.9600.5796  (when running under Wine)
 *   macOS:   macOS Sequoia 15.5 (24F74); Darwin 24.5.0 arm64
 *
 * If `json` is 1, compact JSON is returned.
 * If `json` is 2 (or greater), the same JSON is pretty-printed with newlines and spaces:
 *   {"os_type":1,"details":{"os_name":"...","version":"...","version2":"...","additional":"..."}}
 *
 * Returns NULL on failure. Free the result with sys_info_free().
 */
SYS_INFO_API char *sys_info_get(int json);

/** Frees a string returned by sys_info_get(). NULL is ignored. */
SYS_INFO_API void sys_info_free(char *info);

#ifdef __cplusplus
}
#endif

#endif /* SYS_INFO_H */
