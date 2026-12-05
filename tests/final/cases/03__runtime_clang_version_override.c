#include <string.h>
static const char identity[] = "clang " __clang_version__;
int main(void) { return strcmp(identity, "clang owner supplied") != 0; }
