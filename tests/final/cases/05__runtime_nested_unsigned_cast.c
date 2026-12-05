/* codeC renderer: unsigned SDL channel aliases must survive numeric casts. */
typedef unsigned char Byte;
typedef Byte Channel;
typedef Channel DeepChannel;
typedef signed char SignedByte;
typedef SignedByte SignedChannel;
typedef unsigned short Half;
typedef Half WideChannel;
typedef unsigned int Word;
typedef Word UnsignedWord;
typedef struct { DeepChannel r, g, b, a; } Color;
static int clamp(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static int check_color(Color c) {
    if (clamp((int)c.r + 24) != 255) return 1;
    if (clamp((int)c.b - 55) != 200) return 2;
    if (c.a / 255.0f != 1.0f) return 3;
    if ((double)c.g != 128.0) return 4;
    return 0;
}
int main(void) {
    Color c = {235, 128, 255, 255};
    int rc = check_color(c);
    if (rc) return rc;
    DeepChannel a[2] = {128, 255};
    if ((int)a[0] != 128 || (long long)a[1] != 255) return 5;
    SignedChannel neg = -21;
    if ((int)neg != -21 || (double)neg != -21.0) return 6;
    WideChannel h = 65535;
    if ((int)h != 65535 || (double)h != 65535.0) return 7;
    UnsignedWord u = 4000000000u;
    if ((double)u != 4000000000.0 || (long long)u != 4000000000LL) return 8;
    {
        typedef unsigned char LocalByte;
        typedef LocalByte LocalChannel;
        LocalChannel local = 240;
        if ((int)local != 240 || (float)local != 240.0f) return 9;
    }
    {
        typedef signed char Channel;
        Channel local = -12;
        if ((int)local != -12 || (float)local != -12.0f) return 10;
    }
    return 0;
}
