int read_pointers(int tag,...);
static int callback(int x) { return x+24; }
int main(void) {
    int a=7; const int b=11; unsigned c=13; char d[2]="x";
    int *p=&a; int row[3]={17,19,23};
    return !read_pointers(0,&a,&b,&c,d,&a,&p,&row,callback);
}
