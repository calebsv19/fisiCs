#include "../../../include/fisics/extensions.h"
#define ENERGY FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.energy")
#define TORQUE FISICS_DIM(energy) FISICS_QUANTITY_KIND("quantity.torque")

static ENERGY double identity(double value ENERGY) { return value; }

static ENERGY double choose(int take_first, double energy ENERGY, double torque TORQUE) {
#if FAULT == 1
    double selected ENERGY = torque;
#else
    double selected ENERGY = energy;
#endif
#if FAULT == 2
    return identity(torque);
#elif FAULT == 3
    return (double)torque;
#elif FAULT == 4
    return take_first ? selected : torque;
#elif FAULT == 5
    return selected + torque;
#else
    return take_first ? identity(selected) : energy;
#endif
}

int main(void) {
    double energy ENERGY = 7;
    double torque TORQUE = 3;
    return choose(0, energy, torque) != energy || choose(1, energy, torque) != energy;
}
