// SPDX-License-Identifier: Apache-2.0
#include "15__three_unit_interfaces.h"
double PROVIDER_RESULT relay(double left PROVIDER_FIRST, double right PROVIDER_SECOND) {
    printf("%.0f %.0f ", left, right);
    return 23;
}
