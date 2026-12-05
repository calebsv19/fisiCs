// SPDX-License-Identifier: Apache-2.0
#include "../../../../include/fisics/extensions.h"
#if MISMATCH
#define INPUT FISICS_DIM(time)
#else
#define INPUT FISICS_DIM(length)
#endif
extern double FISICS_DIM(length) relay(double x INPUT);
int main(void) {
    double x INPUT = 11;
    double expected FISICS_DIM(length) = 11;
    return relay(x) != expected;
}
