#include "sys_info.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

static void usage(const char *argv0)
{
    fprintf(stderr, "usage: %s [json|json2]\n", argv0 ? argv0 : "sysinfo");
}

int main(int argc, char **argv)
{
    char *info;
    int json = 0;
    int i;

#if defined(_WIN32)
    SetConsoleOutputCP(CP_UTF8);
#endif

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "json") == 0 || strcmp(argv[i], "--json") == 0 ||
            strcmp(argv[i], "-j") == 0 || strcmp(argv[i], "1") == 0) {
            json = 1;
        } else if (strcmp(argv[i], "json2") == 0 || strcmp(argv[i], "--json2") == 0 ||
                   strcmp(argv[i], "2") == 0 || strcmp(argv[i], "--pretty") == 0) {
            json = 2;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            return EXIT_SUCCESS;
        } else {
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }

    info = sys_info_get(json);
    if (!info) {
        fprintf(stderr, "sys_info_get failed\n");
        return EXIT_FAILURE;
    }
    printf("%s\n", info);
    sys_info_free(info);
    return EXIT_SUCCESS;
}
