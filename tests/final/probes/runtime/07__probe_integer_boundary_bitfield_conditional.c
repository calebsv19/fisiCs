struct Field { unsigned int bits : 3; };

int main(void) {
    volatile struct Field value = {7};
    volatile int choose = 0;
    if ((choose ? (int)value.bits : -1) >= 0) return 1;
    return (choose ? value.bits : -1) < 0 ? 0 : 2;
}
