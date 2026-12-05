// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include "../../../include/fisics/extensions.h"
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)

static void redirect(double **slot, double *target) { *slot = target; }

int main(void) {
    double metres METRE = 2, m METRE = 11;
    double feet FOOT = 5, f FOOT = 17;
    double *p = &metres;
    double **slot = 0;
    for (int i = 0; i < 2; ++i) {
        p = &metres;
        double *copy = p;
        if (slot) {
#if MODE == 1
            redirect(slot, &feet);
            p[0] = f;
#elif MODE == 2
            redirect(slot, &feet);
            p = &metres;
            *p = f;
#elif MODE == 3
            *slot = &feet;
            copy[0] = f;
#else
            *p = m;
            *p = f;
#endif
        }
        slot = &p;
    }
    printf("%.0f %.0f\n", metres, feet);
    return 0;
}
