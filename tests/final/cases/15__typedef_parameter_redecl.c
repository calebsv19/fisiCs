// SPDX-License-Identifier: Apache-2.0
#include "../../../include/fisics/extensions.h"
typedef double Scalar;
typedef Scalar Alias;
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)
#define TIME FISICS_DIM(time)
void consume(FIRST x METRE);
void consume(SECOND x METRE) { (void)x; }
int main(void) {
    Alias y VALUE = 7;
    consume(y);
    return 0;
}
