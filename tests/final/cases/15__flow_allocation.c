#include <stdlib.h>

void __fisics_memcheck_report(void);
static int visits;
static int release(void *p) {
    ++visits;
    free(p);
    return 1;
}

static int finish(void *p, int take) {
#if FORM == 1
    return free(p), 7;
#elif FORM == 2
    return (visits += 2), release(p), 7;
#elif FORM == 3
    return (take && release(p)), 7;
#else
    return (take ? release(p) : 0), 7;
#endif
}

int main(void) {
    void *p = malloc(13);
    if (!p) return 1;
    int value = finish(p, TAKE);
    __fisics_memcheck_report();
#if FORM >= 3 && !TAKE
    free(p);
#endif
    return value != 7 || visits != EXPECT_VISITS;
}
