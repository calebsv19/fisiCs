// SPDX-License-Identifier: Apache-2.0
#include <stdio.h>
#include "../../../include/fisics/extensions.h"
#if PHYSICAL
#define A FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.energy")
#define B FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.torque")
#else
#define A FISICS_DIM(length) FISICS_UNIT(meter)
#define B FISICS_DIM(length) FISICS_UNIT(foot)
#endif

typedef double Row[2];
struct Owner { double cells[2] A; };

#if USE_B
#define VALUE B
#else
#define VALUE A
#endif
static void observe(double x VALUE) { printf("%.0f ", x); }

static void check(int index, double value VALUE) {
    double first[2] A = {2, 3};
    double other[2] B = {5, 7};
    struct Owner owner = {{13, 19}};
    Row *p = &first;
#if ROUTE == 1
#define CELL(i) first[i]
#elif ROUTE == 2
#define CELL(i) (*p)[i]
#elif ROUTE == 3
#define CELL(i) p[0][i]
#elif ROUTE == 4
    Row *copy = p;
    p = &other;
#define CELL(i) (*copy)[i]
#elif ROUTE == 5
    p = &other;
#define CELL(i) (*p)[i]
#elif ROUTE == 6
    if (index) p = &other;
#define CELL(i) (*p)[i]
#elif ROUTE == 7
    struct Owner *view = &owner;
#define CELL(i) view->cells[i]
#elif ROUTE == 8
    p = &owner.cells;
#define CELL(i) (*p)[i]
#elif ROUTE == 9
    Row * const fixed = p;
#define CELL(i) fixed[0][i]
#else
#error unknown route
#endif
#if DYNAMIC
#define SLOT index
#else
#define SLOT 1
#endif
#if WRITE
    CELL(SLOT) = value;
#else
    observe(CELL(SLOT));
#endif
    printf("%.0f %.0f %.0f %.0f %.0f %.0f\n", first[0], first[1],
           other[0], other[1], owner.cells[0], owner.cells[1]);
}
int main(void) { double v VALUE = 11; check(0, v); check(1, v); return 0; }
