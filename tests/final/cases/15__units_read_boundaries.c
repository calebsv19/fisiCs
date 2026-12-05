// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include "../../../include/fisics/extensions.h"
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)

static void check(int take) {
    double m METRE = 11, f FOOT = 17;
    double *p = &m;
#if MODE == 1
    if (take) p = &f;
    double out FOOT = *p;
#elif MODE == 2
    double **slot = &p;
    *slot = &f;
    double out FOOT = p[0];
#elif MODE == 3
    if (take) { p = &f; return; }
    double out FOOT = p[0];
#elif MODE == 4
    void *bytes = p;
    unsigned char *representation = bytes;
    unsigned char copy FOOT = representation[0];
    double out FOOT = copy;
#else
    if (take) { if (take == 1) return; else return; }
    else p = &f;
    double out METRE = *p;
#endif
#if MODE == 4
    printf("%d\n", out == copy);
#else
    printf("%.0f\n", out);
#endif
}
int main(void) { check(0); check(1); return 0; }
