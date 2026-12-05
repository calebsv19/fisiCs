// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include "../../../include/fisics/extensions.h"
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)

static void check(int take) {
    double metres METRE = 2, m METRE = 11;
    double feet FOOT = 5, f FOOT = 17;
    double *p = &metres;
    double *copy = p;
#if PATH == 1
    if (take) return;
    else p = &feet;
#elif PATH == 2
    while (take-- > 0) p = &feet;
#elif PATH == 3
    for (int i = 0; i < 2; ++i) {
        if (!i) continue;
        p = &feet;
        break;
    }
#elif PATH == 4
    switch (take) {
        case 0: p = &metres; /* fall through */
        default: p = &feet;
    }
#endif
#if SAVED
#if WANT_FOOT
    copy[0] = f;
#else
    copy[0] = m;
#endif
#else
#if WANT_FOOT
    p[0] = f;
#else
    p[0] = m;
#endif
#endif
    printf("%.0f %.0f\n", metres, feet);
}

int main(void) { check(0); check(1); return 0; }
