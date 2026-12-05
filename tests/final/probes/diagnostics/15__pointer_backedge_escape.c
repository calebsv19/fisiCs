// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include "../../../../include/fisics/extensions.h"
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)

int main(void) {
    double metres METRE = 2;
    double feet FOOT = 5, value FOOT = 17;
    double *p = &metres;
#if EARLY
    double **slot = &p;
#else
    double **slot = 0;
#endif
    for (int i = 0; i < 2; ++i) {
        p = &metres;
        if (slot) {
#if DIRECT
            p = &feet;
#else
            *slot = &feet;
#endif
#if INDEXED
            p[0] = value;
#else
            *p = value;
#endif
        }
        slot = &p;
    }
    printf("%.0f %.0f\n", metres, feet);
    return 0;
}
