static int values[] = {3, 7};
#if defined(POINTER_SUM)
static int *selected = values + values;
#elif defined(ELEMENT_ADDRESS)
static int *selected = &values[0];
#elif defined(DIRECT_ADDRESS)
static int *selected = values;
#else
static int *selected = values + 1;
#endif

int main(void) {
#if defined(DIRECT_ADDRESS) || defined(ELEMENT_ADDRESS)
    return *selected != 3;
#else
    return *selected != 7;
#endif
}
