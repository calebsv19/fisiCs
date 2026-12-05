#include "../../../include/fisics/extensions.h"
#if PHYSICAL
#define REQUIRED FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.energy")
#define OTHER FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.torque")
#else
#define REQUIRED FISICS_DIM(length)
#define OTHER FISICS_DIM(time)
#endif
#define IDENTITY(x) (x)
static REQUIRED double measure(double v REQUIRED) { return v; }
static REQUIRED double compute(int take, double good REQUIRED, double other OTHER, double baseline REQUIRED) {
#if BROKEN
#define INPUT other
#else
#define INPUT good
#endif
    double result REQUIRED = baseline;
#if FORM == 1
    if (take) { result = measure(IDENTITY(INPUT)); }
#elif FORM == 2
    for (int i = 0; i < take; ++i) { result = measure(INPUT); }
#elif FORM == 3
    switch (take) { case 1: return measure(INPUT); default: break; }
#elif FORM == 4
    while (take > 0) { --take; result = measure(INPUT); }
#elif FORM == 5
    if (take) { double inner REQUIRED = INPUT; return inner; }
#else
    do { if (take) return INPUT; } while (0);
#endif
    return result;
}
int main(void) {
    double first REQUIRED = 7;
    double second OTHER = 3;
    double baseline REQUIRED = 11;
    return compute(0, first, second, baseline) != baseline ||
           compute(1, first, second, baseline) != first;
}
