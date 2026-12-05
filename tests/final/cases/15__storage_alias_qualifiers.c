// SPDX-License-Identifier: Apache-2.0
#include "../../../include/fisics/extensions.h"
#include <stdio.h>
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)

static double metres METRE = 2;
static double feet FOOT = 5;
#if ROUTE == 1
static double *p = &metres;
#elif ROUTE == 2
double *const p = &metres;
#endif

static int check(int move) {
    double m METRE = 11;
    double f FOOT = 17;
#if ROUTE == 3
    static double *p = &metres;
#elif ROUTE == 4
    volatile double *p = &metres;
#elif ROUTE == 5
    static double *p = &metres;
    if (move) { p = &feet; return 0; }
#endif
#if FOOT_VALUE
    *p = f;
#else
    *p = m;
#endif
    return 0;
}

int main(void) {
    check(1);
    check(0);
    printf("%.0f %.0f\n", metres, feet);
    return 0;
}
