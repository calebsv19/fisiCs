// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include "../../../include/fisics/extensions.h"
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)

static void check(int take) {
    double metres METRE = 2, m METRE = 11;
    double feet FOOT = 5, f FOOT = 17;
    double *p = &metres;
#if ROUTE == 1
    while (1) { p = &feet; break; }
#elif ROUTE == 2
    for (int i = 0; i < 2; ++i) { if (i == 0) continue; p = &feet; }
#elif ROUTE == 3
    do { p = &feet; } while (0);
#elif ROUTE == 4
    switch (take) { case 0: p = &feet; break; default: p = &feet; break; }
#elif ROUTE == 5
    switch (take) { case 0: p = &metres; /* fall through */ default: p = &feet; }
#elif ROUTE == 6
    if (take) { p = &feet; goto done; } p = &feet; done: ;
#elif ROUTE == 7
    for (int i = 0; i < take; ++i) p = &feet;
#elif ROUTE == 8
    switch (take) { case 1: p = &feet; }
#elif ROUTE == 9
    if (!take) goto mixed; p = &feet; mixed: ;
#elif ROUTE == 10
    do { if (!take) break; p = &feet; } while (0);
#elif ROUTE == 11
    for (int i = 0; i < 2; ++i) {
        if (!take) { ++i; continue; }
        p = &feet;
    }
#elif ROUTE == 12
    switch (take) { case 0: break; default: p = &feet; break; }
#endif
#if WANT_FOOT
    p[0] = f;
#else
    p[0] = m;
#endif
    printf("%.0f %.0f\n", metres, feet);
}

int main(void) { check(0); check(1); return 0; }
