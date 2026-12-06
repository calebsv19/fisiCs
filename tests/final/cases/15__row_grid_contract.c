// SPDX-License-Identifier: Apache-2.0
#include "../../../include/fisics/extensions.h"
#include <stdio.h>

#if PHYSICAL
#define TARGET FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.energy")
#define OTHER FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.torque")
#else
#define TARGET FISICS_DIM(length)
#define OTHER FISICS_DIM(time)
#endif
#if MISMATCH
#define VALUE OTHER
#else
#define VALUE TARGET
#endif

static void consume(double x VALUE) { printf("%.0f ", x); }

static void check(int which, int col) {
    double grid[2][2] TARGET = {{2, 3}, {5, 7}};
    double (*rows)[2] = grid;
#if ROUTE == 1
    double (*selected)[2] = &grid[which];
#define CELL (*selected)[col]
#elif ROUTE == 2
#define CELL (*(which + rows))[col]
#elif ROUTE == 3
    int width = 2;
    double (*selected)[width] = &grid[which];
#define CELL (*selected)[col]
#elif ROUTE == 4
    double *selected = grid[which];
#define CELL selected[col]
#elif ROUTE == 5
    void *erased = grid;
    double (*selected)[2] = erased;
#define CELL selected[which][col]
#elif ROUTE == 6
    double plain[2][2] = {{2, 3}, {5, 7}};
    int offsets[2] TARGET = {0, 1};
#define CELL plain[offsets[which]][col]
#elif ROUTE == 7
    double plain[2][2] = {{2, 3}, {5, 7}};
#define CELL (*(plain + (rows - grid) + which))[col]
#else
#error unknown route
#endif
#if WRITE
    double value VALUE = 11;
    CELL = value;
#else
    consume(CELL);
#endif
#if ROUTE == 6 || ROUTE == 7
    printf("%.0f\n", plain[which][col]);
#else
    printf("%.0f\n", grid[which][col]);
#endif
}

int main(void) { check(0, 1); check(1, 0); return 0; }
