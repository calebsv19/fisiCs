#include "03__once_identifier.h"
#include "03__once_identifier.h"
#define ONCE_NAME once
static int macro_use(void) { return ONCE_NAME; }
#define once 23
static int macro_value(void) { return once; }
#undef once
int main(void) {
    struct OnceRecord r={5};
    once=9;
    if (macro_use()!=9 || macro_value()!=23 || once_function(r.once)!=6) return 1;
    { int once=4; if(once!=4) return 2; }
    return once!=9;
}
