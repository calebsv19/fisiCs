int main(void) {
    int rows[2][2] = {{2, 3}, {5, 7}};
#ifdef CONVENTIONAL_ORDER
    return rows[1][1] != 7;
#else
    return 1[rows][1] != 7;
#endif
}
