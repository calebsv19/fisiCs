// SPDX-License-Identifier: Apache-2.0
#include "15__three_unit_interfaces.h"
extern double CALLER_RESULT relay(double a CALLER_FIRST, double b CALLER_SECOND);
extern void witness(void);
int main(void) {
    double first ACTUAL_FIRST = 11;
    double second ACTUAL_SECOND = 7;
#if VIA_CALLBACK
    double (*fp)(double a CALLER_FIRST, double b CALLER_SECOND) = relay;
    printf("%.0f\n", fp(first, second));
#else
    printf("%.0f\n", relay(first, second));
#endif
    witness();
    return 0;
}
