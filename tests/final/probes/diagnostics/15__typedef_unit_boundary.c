// SPDX-License-Identifier: Apache-2.0
#include "../../../../include/fisics/extensions.h"
#define METRE FISICS_DIM(length) FISICS_UNIT(meter)
#define FOOT FISICS_DIM(length) FISICS_UNIT(foot)
#define TIME FISICS_DIM(time)
typedef double Scalar;
typedef Scalar Alias;
#ifndef PARAM
#define PARAM double
#endif
#ifndef ARG
#define ARG double
#endif
#ifndef VALUE
#define VALUE FOOT
#endif

#if PROTOTYPE
extern void consume(PARAM x METRE);
#else
static void consume(PARAM x METRE) { (void)x; }
#endif
int main(void) {
    ARG value VALUE = 11;
#if CALLBACK
    void (*f)(PARAM x METRE) = consume;
    f(value);
#else
    consume(value);
#endif
    return 0;
}
