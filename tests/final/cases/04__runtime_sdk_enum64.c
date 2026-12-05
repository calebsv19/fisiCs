enum Wide { SMALL=0, LARGE=0x100000000ULL, MAX=0xffffffffffffffffULL };
enum SignedWide { NEG=-1, POS=0xffffffffU };
enum Step { END=0xffffffffU, NEXT };
unsigned long long echo(enum Wide w) { return w; }
long long signed_echo(enum SignedWide w) { return w; }
int main(void) {
 enum Wide w=MAX; enum SignedWide s=NEG;
 enum Local { LOCAL=~1ull };
 return sizeof(w)!=8 || sizeof(s)!=8 || sizeof(enum Step)!=8 ||
  echo(w)!=0xffffffffffffffffULL || signed_echo(POS)!=4294967295LL || signed_echo(s)!=-1 ||
  (w>>63)!=1 || (unsigned long long)(enum Wide)MAX!=0xffffffffffffffffULL ||
  (unsigned long long)LOCAL!=0xfffffffffffffffeULL || (unsigned long long)NEXT!=0x100000000ULL;
}
