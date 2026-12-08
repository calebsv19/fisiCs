struct Fields {
    unsigned int small : 3;
    signed int signed_small : 3;
    unsigned int nearly_full : 31;
    unsigned int full : 32;
};

enum { negative = -2, next_negative };
enum { reversed = (0 ? 0U : next_negative) == (unsigned)-1 };

int main(void) {
    volatile struct Fields value = {7, -3, 2147483647U, 4294967295U};
    volatile struct Fields *p = &value;
    volatile int choose = 1;
    if (-(p->small) != -7 || ~p->small != -8) return 1;
    if ((long long)(choose ? p->small : -1) != 7) return 2;
    if ((long long)(choose ? p->signed_small : 0) != -3) return 3;
    if (!(-1 < p->nearly_full) || -1 < p->full) return 4;
    if ((p->small << 1U) - 15 >= 0) return 10;
    if ((p->full << 1ULL) != 4294967294ULL) return 11;
    enum { shifted_byte = (unsigned char)128 << 2U };
    if (shifted_byte != 512 || sizeof(p->small << 1ULL) != sizeof(int)) return 12;
    if (!reversed) return 5;

    volatile int signed_value = -7;
    volatile unsigned int two = 2;
    if ((signed_value /= two) != 2147483644 || signed_value != 2147483644) return 6;
    volatile unsigned char byte = 200;
    volatile int divisor = -3;
    if ((byte %= divisor) != 2 || byte != 2) return 7;
    if ((p->small /= divisor) != 6 || p->small != 6) return 8;
    if (p->signed_small != -3) return 9;
    volatile int values[] = {-9, 25};
    int index = 0;
    values[index++] /= divisor;
    return index != 1 || values[0] != 3 || values[1] != 25;
}
