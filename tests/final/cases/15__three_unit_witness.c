// SPDX-License-Identifier: Apache-2.0
#include "15__three_unit_interfaces.h"
extern double WITNESS_RESULT relay(double x WITNESS_FIRST, double y WITNESS_SECOND);
void witness(void) {
    double first WITNESS_FIRST = 13;
    double second WITNESS_SECOND = 5;
    printf("%.0f\n", relay(first, second));
}
