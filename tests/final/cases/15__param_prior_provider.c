// SPDX-License-Identifier: Apache-2.0
#include "../../../include/fisics/extensions.h"
#define LENGTH FISICS_DIM(length)
#define TIME FISICS_DIM(time)
#define ABSENT
typedef double Scalar;
#if LOCAL
static double relay(Scalar x LENGTH);
#else
extern double relay(Scalar x LENGTH);
#endif
double relay(double x DEFINITION) { (void)x; return 13; }
int witness(void) { return relay(5) == 13; }
