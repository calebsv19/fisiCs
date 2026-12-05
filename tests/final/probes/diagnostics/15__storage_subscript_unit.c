// SPDX-License-Identifier: Apache-2.0
#include "../../../../include/fisics/extensions.h"
int main(void) {
    double m FISICS_DIM(length) FISICS_UNIT(meter) = 2;
    double f FISICS_DIM(length) FISICS_UNIT(foot) = 17;
    double *p = &m;
#if INDEX
    p[0] = f;
#else
    *p = f;
#endif
    return 0;
}
