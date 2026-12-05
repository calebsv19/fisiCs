static const char json[] = "{\"x\":1}\n";
static const char *pointer = "{\"x\":1}\n";
static const char escapes[] = "\\\"\t\r\n\a\b\f\v\?\'";
static const char embedded[] = "\101\x42\0Z";
static const char joined[] = "{\"" "x\":1}\n";
static const char exact[4] = "A\nB";
static const char padded[8] = "A\n";
static const int wide[] = L"A\n";
struct Record { char label[5]; };
static const struct Record record = {"A\0B\n"};
static int equal(const char *a, const unsigned char *b, unsigned n) {
    unsigned i; for(i=0;i<n;i++) if((unsigned char)a[i]!=b[i])return 0;
    return 1;
}
int main(void) {
    static const char local[] = "{\"x\":1}\n";
    char automatic[] = "{\"x\":1}\n";
    const unsigned char j[] = {123,34,120,34,58,49,125,10,0};
    const unsigned char e[] = {92,34,9,13,10,7,8,12,11,63,39,0};
    const unsigned char n[] = {65,66,0,90,0};
    const unsigned char x[] = {65,10,66};
    const unsigned char p[] = {65,10,0,0,0,0,0,0};
    const unsigned char q[] = {65,0,66,10,0};
    if(sizeof(json)!=9 || !equal(json,j,9))return 1;
    if(!equal(pointer,j,9))return 2;
    if(sizeof(escapes)!=12 || !equal(escapes,e,12))return 3;
    if(sizeof(embedded)!=5 || !equal(embedded,n,5))return 4;
    if(sizeof(joined)!=9 || !equal(joined,j,9))return 5;
    if(!equal(exact,x,3) || !equal(padded,p,8))return 6;
    if(sizeof(local)!=9 || !equal(local,j,9))return 7;
    if(sizeof(automatic)!=9 || !equal(automatic,j,9))return 8;
    if(!equal(record.label,q,5))return 9;
    if(sizeof(wide)!=3*sizeof(int) || wide[0]!=65 || wide[1]!=10 || wide[2])return 11;
    return 0;
}
