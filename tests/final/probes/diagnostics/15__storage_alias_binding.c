// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include "../../../../include/fisics/extensions.h"
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)

int main(void) {
    double metres METRE = 2;
    double feet FOOT = 5;
    double m METRE = 11;
    double f FOOT = 17;
    double *p = &metres;
#if FORM == 1
    { double *p = &feet; *p = f; }
#elif FORM == 2
    p = &feet;
#elif FORM == 3
    { double *q = &feet; *q = f; }
#elif FORM == 4
    p = &feet;
    p = &metres;
#endif
#if RHS_FOOT
    *p = f;
#else
    *p = m;
#endif
    printf("%.0f %.0f\n", metres, feet);
    return 0;
}
