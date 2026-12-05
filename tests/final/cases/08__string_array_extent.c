#ifdef TOO_SHORT
static char exact[2] = "ABC";
#else
static char exact[3] = "ABC";
#endif
int main(void) {
    char escaped[3] = "A\nB";
    char terminated[4] = "ABC";
    return sizeof exact != 3 || exact[0] != 'A' || exact[1] != 'B' ||
           exact[2] != 'C' || escaped[1] != '\n' || escaped[2] != 'B' ||
           terminated[3] != 0;
}
