struct Inner { int n; };
struct Outer { struct Inner items[2]; };
int main(void) {
#ifdef REPAIRED
    struct Outer v = {.items[1].n = 7};
#else
    struct Outer v = {.items[1].missing = 7};
#endif
    return v.items[1].n != 7;
}
