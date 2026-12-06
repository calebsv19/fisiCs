// SPDX-License-Identifier: Apache-2.0
#ifndef FISICS_TEST_THREE_UNIT_INTERFACES_H
#define FISICS_TEST_THREE_UNIT_INTERFACES_H
#include <stdio.h>
#include "../../../include/fisics/extensions.h"
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)
#define TIME FISICS_DIM(time)
#define LENGTH FISICS_DIM(length)
#define ABSENT
#ifndef ACTUAL_FIRST
#define ACTUAL_FIRST CALLER_FIRST
#endif
#ifndef ACTUAL_SECOND
#define ACTUAL_SECOND CALLER_SECOND
#endif
#endif
