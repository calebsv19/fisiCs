#include <string.h>
#define STR(...) #__VA_ARGS__
#define FORWARD(...) STR(__VA_ARGS__)
#define PAIR a,b
#define JOIN(x) FORWARD(l+x +r)
#define SINGLE(x) #x
int main(void) {
#if FORM == 1
    return strcmp(STR(a,b), "a,b") != 0;
#elif FORM == 2
    return strcmp(STR(a, b), "a, b") || strcmp(STR(a ,b), "a ,b");
#elif FORM == 3
    return strcmp(STR(a/**/,/**/b), "a , b") || strcmp(STR(a  +   b), "a + b");
#elif FORM == 4
    return strcmp(STR(, x,,), ", x,,") || strcmp(STR(,), ",");
#elif FORM == 5
    return strcmp(FORWARD(a ,b,c), "a ,b,c") || strcmp(FORWARD(PAIR), "a,b");
#elif FORM == 6
    return strcmp(STR((a+b),c), "(a+b),c");
#elif FORM == 7
    return strcmp(JOIN( v ), "l+v +r");
#else
    return strcmp(SINGLE( a+b / c ), "a+b / c");
#endif
}
