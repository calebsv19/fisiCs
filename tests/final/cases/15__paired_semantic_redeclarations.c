#include "../../../include/fisics/extensions.h"
FISICS_ID("sensor.read") int read_sample(void);

#if FAULT == 1
FISICS_ID("other.read")
#elif FAULT == 2
FISICS_ID("sensor..read")
#elif FAULT == 3
FISICS_ID("sensor.read") FISICS_ID("sensor.read")
#else
FISICS_ID("sensor.read")
#endif
int read_sample(void) { return 7; }

#if FAULT == 4
FISICS_ID("sensor.read")
#else
FISICS_ID("sensor.cached")
#endif
int cached = 3;

#if FAULT == 5
FISICS_PRODUCES("signal.cached") FISICS_PRODUCES("signal.cached")
#else
FISICS_PRODUCES("signal.cached") FISICS_PRODUCES("signal.read")
#endif
int publish(void) { return cached + read_sample(); }

int main(void) { return publish() != 10; }
