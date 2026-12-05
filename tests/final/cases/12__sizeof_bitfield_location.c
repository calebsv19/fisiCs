struct Bits { unsigned value : 1; };
#line 307 "logical-field.c"
int main(void) { struct Bits b = {0}; return sizeof(b.value); }
