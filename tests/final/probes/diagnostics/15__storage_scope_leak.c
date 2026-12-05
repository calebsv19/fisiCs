// SPDX-License-Identifier: Apache-2.0
#include "../../../../include/fisics/extensions.h"
#define M FISICS_DIM(length) FISICS_UNIT(meter)
#define F FISICS_DIM(length) FISICS_UNIT(foot)
static void first(double m M) {
    double *p = &m;
    *p = m;
}
#if RENAMED
static void second(double *q, double feet F) { *q = feet; }
#else
static void second(double *p, double feet F) { *p = feet; }
#endif
int main(void) {
    double feet F = 2;
    double value F = 17;
    double m M = 11;
    first(m);
    second(&feet, value);
    return feet != value;
}
