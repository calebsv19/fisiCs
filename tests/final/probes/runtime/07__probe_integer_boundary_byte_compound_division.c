int main(void) {
    volatile unsigned char byte = 200;
    volatile int divisor = -3;
    if (byte / divisor != -66) return 1;
    int result = (byte /= divisor);
    if (result != (unsigned char)-66) return 2;
    return byte != (unsigned char)-66 ? 3 : 0;
}
