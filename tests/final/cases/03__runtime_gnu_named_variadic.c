#include <string.h>
#define VALUE 3
#define FORWARD(tail...) sum(tail)
#define NESTED(tail...) FORWARD(tail)
#define FIRST(first, tail...) first
#define PASTE(prefix, tail...) prefix ## tail
#define STR(tail...) #tail
#define LITERAL(tail...) "tail"
#define STANDARD(...) sum(__VA_ARGS__)
#define EMPTY(tail...)
#define LLVM_LIKE(key, address_discrimination, \
                  extra_discrimination...)
static int sum(int a, int b, int c) { return a + b + c; }
int main(void) {
    int value = 9;
    EMPTY()
    LLVM_LIKE(0, 1, 2)
    if (FORWARD(1, 2, VALUE) != 6 || NESTED(1, 2, VALUE) != 6) return 1;
    if (STANDARD(1, 2, VALUE) != 6) return 2;
    if (FIRST(7) != 7 || FIRST(8,) != 8 || FIRST(9,1,2) != 9) return 3;
    if (PASTE(val, ue) != value) return 4;
    if (strcmp(STR(VALUE), "VALUE") || strcmp(STR(a , b), "a , b")) return 5;
    if (strcmp(LITERAL(ignored), "tail")) return 6;
    return 0;
}
