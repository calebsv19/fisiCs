static int value(void) { return 3; }
int main(void) { if(value()!=3) return 9; value(); }
