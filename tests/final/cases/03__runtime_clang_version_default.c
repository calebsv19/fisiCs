#include <string.h>
#if !defined(__clang__) || !defined(__clang_version__)
#error missing compiler identity companion
#endif
static const char version[] = __clang_version__;
static const char identity[] = "clang " __clang_version__;
int main(void) {
    if (!version[0] || strncmp(identity, "clang ", 6) ||
        strcmp(identity + 6, version)) return 1;
#ifdef __FISICS__
    if (strncmp(version, "fisiCs ", 7) ||
        !strstr(version, " (Clang compatibility)")) return 2;
#endif
    return 0;
}
