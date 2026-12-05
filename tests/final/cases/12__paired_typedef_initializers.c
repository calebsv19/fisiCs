typedef int Value;
struct Value {
    Value samples[2];
    unsigned mode : 3;
};

int main(void) {
#if FAULT == 1
    struct Value value = {.samples[2] = 7, .mode = 5};
#elif FAULT == 2
    struct Value value = {.samples[1) = 7, .mode = 5};
#elif FAULT == 3
    struct Value value = {.sample[1] = 7, .mode = 5};
#else
    struct Value value = {.samples[1] = 7, .mode = 5};
#endif
#if FAULT == 4
    return sizeof(value.mode) != sizeof(unsigned);
#elif FAULT == 5
    return *(&value.mode) != 5;
#elif FAULT == 6
    value.samples = (Value[2]){3, 7};
#endif
    return value.samples[1] != 7 || value.mode != 5;
}
