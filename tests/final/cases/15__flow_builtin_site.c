#include <string.h>
#line 83 "defs.h"
#define SOURCE_LINE __LINE__
#define SOURCE_FILE __FILE__
#define APPLY(x) (x)
#define TWICE(x) APPLY(x)
#define NESTED_LINE() APPLY(SOURCE_LINE)
#define NESTED_FILE() APPLY(SOURCE_FILE)
int main(void) {
#line 300 "call-one.c"
#if FORM == 1
#line 301 "one.c"
    return __LINE__ != 301 || strcmp(__FILE__, "one.c");
#elif FORM == 2
#line 405 "two.c"
    return SOURCE_LINE != 405 || strcmp(SOURCE_FILE, "two.c");
#elif FORM == 3
#line 510 "three.c"
    return APPLY(__LINE__) != 510 || strcmp(APPLY(__FILE__), "three.c");
#elif FORM == 4
#line 615 "four.c"
    return TWICE(__LINE__) != 615 || strcmp(TWICE(__FILE__), "four.c");
#elif FORM == 5
#line 720 "five.c"
    return NESTED_LINE() != 720 || strcmp(NESTED_FILE(), "five.c");
#else
#line 825 "six.c"
    int before = SOURCE_LINE;
#line 27 "later.c"
    return before != 825 || SOURCE_LINE != 27 || strcmp(SOURCE_FILE, "later.c");
#endif
}
