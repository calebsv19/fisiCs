static int identity(int value) { return value; }

int main(void) {
    int values[] = {7,};
#ifdef REPAIRED
    return identity(values[0]) != 7;
#else
    return identity(values[0],) != 7;
#endif
}
