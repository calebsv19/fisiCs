#include "../../../include/fisics/extensions.h"
#define LENGTH FISICS_DIM(length)
#define TIME FISICS_DIM(time)

typedef double Measure(double value LENGTH);
static LENGTH double measure(double value LENGTH) { return value; }

struct Sample {
    double length LENGTH;
    double elapsed TIME;
};

int main(void) {
    struct Sample sample = {7, 3};
    Measure *callback = measure;
    double value LENGTH = sample.length;
#if FAULT == 1
    value = callback(sample.elapsed);
#elif FAULT == 2
    value = sample.elapsed;
#elif FAULT == 3
    value += sample.elapsed;
#elif FAULT == 4
    value -= sample.elapsed;
#elif FAULT == 5
    return value == sample.elapsed;
#else
    value = callback(sample.length);
#endif
    return value != sample.length;
}
