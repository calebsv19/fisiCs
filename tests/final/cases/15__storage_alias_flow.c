// SPDX-License-Identifier: Apache-2.0
#include "../../../include/fisics/extensions.h"
#include <stdio.h>
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)

static void write_value(int take) {
    double metres METRE = 2, m METRE = 11;
    double feet FOOT = 5, f FOOT = 17;
    double *p = &metres;
#if ROUTE == 1
    double *copy = p;
    p = &feet;
#if FOOT_VALUE
    copy[0] = f;
#else
    copy[0] = m;
#endif
#elif ROUTE == 2
    if (take) p = &feet;
    else { double *q = &feet; p = q; }
#if FOOT_VALUE
    p[0u] = f;
#else
    p[0u] = m;
#endif
#elif ROUTE == 3
    if (take) p = &feet;
#if FOOT_VALUE
    *p = f;
#else
    *p = m;
#endif
#elif ROUTE == 4
    double *q;
    q = &feet;
#if FOOT_VALUE
    q[0] = f;
#else
    q[0] = m;
#endif
#elif ROUTE == 5
    double **slot = &p;
    *slot = &feet;
#if FOOT_VALUE
    *p = f;
#else
    *p = m;
#endif
#elif ROUTE == 6
    (void)sizeof(p = &feet);
#if FOOT_VALUE
    *p = f;
#else
    *p = m;
#endif
#elif ROUTE == 7
    while (take > 0) --take;
#if FOOT_VALUE
    *p = f;
#else
    *p = m;
#endif
#elif ROUTE == 8
    while (take-- > 0) p = &feet;
    *p = f;
#endif
    printf("%.0f %.0f\n", metres, feet);
}

int main(void) {
    write_value(0);
    write_value(1);
    return 0;
}
