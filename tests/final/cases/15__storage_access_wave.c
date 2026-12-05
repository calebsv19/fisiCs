// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include "../../../include/fisics/extensions.h"
#if PHYSICAL
#define REQUIRED FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.energy")
#define OTHER FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.torque")
#else
#define REQUIRED FISICS_DIM(length)
#define OTHER FISICS_DIM(time)
#endif

typedef double Row[2];
struct Box { double cells[2] REQUIRED; };
static void consume(double value REQUIRED) { printf("%.0f ", value); }
static void consume_other(double value OTHER) { printf("%.0f ", value); }

static void check(int take, double good REQUIRED, double bad OTHER) {
#if VARIANT == 1
    double input OTHER = bad;
#else
    double input REQUIRED = good;
#endif
#if ROUTE == 3
    struct Box box = {{2, 5}};
    struct Box *owner = &box;
    owner->cells[1] = input;
#if VARIANT == 2
    consume_other(owner->cells[1]);
#else
    consume(owner->cells[1]);
#endif
    printf("%.0f %.0f\n", box.cells[0], box.cells[1]);
#else
    double cells[2] REQUIRED = {2, 5};
#if ROUTE == 2
    Row *alias = &cells;
    (*alias)[1] = input;
#if VARIANT == 2
    consume_other((*alias)[1]);
#else
    consume((*alias)[1]);
#endif
#else
#if ROUTE == 4
    if (take) cells[1] = input;
    else cells[0] = good;
#else
    cells[1] = input;
#endif
#if VARIANT == 2
    consume_other(cells[1]);
#else
    consume(cells[1]);
#endif
#endif
    printf("%.0f %.0f\n", cells[0], cells[1]);
#endif
}
int main(void) {
    double good REQUIRED = 11;
    double bad OTHER = 17;
    check(0, good, bad);
    check(1, good, bad);
    return 0;
}
