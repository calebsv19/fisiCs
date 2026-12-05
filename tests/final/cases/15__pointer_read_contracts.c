// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include "../../../include/fisics/extensions.h"

#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)
#if WANT_FOOT
#define DEST FOOT
#else
#define DEST METRE
#endif

static double DEST accept(double value DEST) { return value; }

static double DEST check(void) {
    double metres METRE = 11;
    double feet FOOT = 17;
#if TYPED
    double *p METRE = &metres;
#else
    double *p = &metres;
#endif
    double *saved = p;
#if REBIND
    p = &feet;
#endif
#if SAVED
#define READ saved[0]
#elif INDEXED
#define READ p[0]
#else
#define READ (*p)
#endif
#if USE == 1
    double out DEST = READ;
    return out;
#elif USE == 2
    return accept(READ);
#else
    return READ;
#endif
}
int main(void) {
    printf("%.0f\n", check());
    return 0;
}
