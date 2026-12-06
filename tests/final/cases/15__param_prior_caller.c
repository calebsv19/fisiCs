// SPDX-License-Identifier: Apache-2.0
#include "../../../include/fisics/extensions.h"
#define LENGTH FISICS_DIM(length)
#define TIME FISICS_DIM(time)
#define ABSENT
extern int witness(void);
#if LOCAL
double relay(double x CALLER) { (void)x; return 7; }
#else
extern double relay(double x CALLER);
#endif
int main(void) {
    return !witness() || relay(5) != (LOCAL ? 7 : 13);
}
