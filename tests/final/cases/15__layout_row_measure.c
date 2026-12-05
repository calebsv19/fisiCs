#include "../../../include/fisics/extensions.h"
#if PHYSICAL
#define REQUIRED FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.energy")
#define OTHER FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.torque")
#else
#define REQUIRED FISICS_DIM(length)
#define OTHER FISICS_DIM(time)
#endif
static REQUIRED double measure(double value REQUIRED) { return value; }
int main(void) {
    int row[2] = {7, 11};
    int (*p)[2] = (int (*)[2]){&row};
    double value REQUIRED = (*p)[1];
    double expected REQUIRED = 11;
#if BROKEN
    double other OTHER = (*p)[0];
    return measure(other) != expected;
#else
    return measure(value) != expected;
#endif
}
