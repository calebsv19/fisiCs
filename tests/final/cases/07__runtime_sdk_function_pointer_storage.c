int plus(int x) { return x+1; }
static int copy(void *dst, const void *src, unsigned long n) {
 __builtin___memcpy_chk(dst, src, n, __builtin_object_size(dst, 0)); return 0;
}
int main(void) {
 int (*dst)(int)=0; int (*source)(int)=plus;
 __builtin___memcpy_chk(&dst, &source, sizeof dst, __builtin_object_size(&dst, 0));
 if(dst(4)!=5) return 1;
 void *storage=&dst; int (**back)(int)=storage; const void *read=&source;
 copy(back, read, sizeof dst);
 return (*back)(7)!=8;
}
