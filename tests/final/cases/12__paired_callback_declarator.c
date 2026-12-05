typedef int Row[2];
typedef int (*Reader)(const Row *);

static int read_last(const Row *row) {
    return (*row)[1];
}

struct Dispatch {
    Reader read;
};

int main(void) {
    const Row samples = {3, 7};
#if FAULT == 1
    struct Dispatch dispatch = {.read : read_last};
#else
    struct Dispatch dispatch = {.read = read_last};
#endif
#if FAULT == 2
    return dispatch.read(&samples, 0) != 7;
#elif FAULT == 3
    return dispatch.read[&samples] != 7;
#elif FAULT == 4
    return dispatch.read(&samples] != 7;
#elif FAULT == 5
    return dispatch.read(samples) != 7;
#else
    return dispatch.read(&samples) != 7;
#endif
}
