#include <stddef.h>
typedef int (*Callback)(int);
typedef void *VoidPointer;
typedef int Function(int);
struct Buffer { Callback source; };
static int twice(int x) { return x * 2; }
int main(void) {
    Callback local = twice, slots[2] = {twice, twice};
    struct Buffer b = {twice}; struct Buffer *p = &b;
    local = NULL; if (local != NULL) return 1;
    b.source = (void *)0; if (b.source) return 2;
    p->source = twice; p->source = (void *)(2 - 2); if (p->source) return 3;
    slots[0] = 0L; if (slots[0]) return 4;
    slots[1] = (VoidPointer)0; if (slots[1]) return 5;
    Callback *address = &local; *address = (void *)0; if (*address) return 6;
    void *storage = &local; Callback *slot = storage;
    *slot = twice; if (local(3) != 6) return 7;
    Function *fn = twice; fn = NULL; if (fn) return 8;
    fn = twice; return fn(4) != 8;
}
