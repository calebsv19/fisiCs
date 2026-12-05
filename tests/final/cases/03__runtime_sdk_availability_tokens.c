#include "sdk_availability_tokens.h"
#include <string.h>
#define DROP(x)
#define STR(x) #x
#define JOIN(a,b) a ## b
#define TWO_STAGE(a,b) JOIN(a,b)
#define VERSION 10_0
DROP(10_2)
#if 0
int dead = 10_0;
#endif
/* Two-stage pasted identifier must resolve the included object. */
int main(void) { return TWO_STAGE(version_, VERSION) != 7 || strcmp(STR(2_0), "2_0"); }
