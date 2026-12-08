struct Field { unsigned int bits : 3; };

int main(void) {
    volatile struct Field value = {7};
    if ((int)value.bits - 8 != -1) return 1;
    return (value.bits - 8 < 0) ? 0 : 2;
}
