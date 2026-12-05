enum Flags { ZERO=0, HIGH=0x80000000U, ALL=0xffffffffU };
typedef enum Flags Flags;
struct Box { char c; Flags flags; };
Flags echo(Flags f) { return f; }
int main(void) {
 Flags f=ALL; struct Box box={1, HIGH}; Flags arr[2]={HIGH,ALL};
 enum Local { LOCAL=0xffffffffU };
 return sizeof(f)!=4 || sizeof(box)!=8 || (long long)f!=4294967295LL ||
  (long long)echo(HIGH)!=2147483648LL || (HIGH>>31)!=1 || (LOCAL>>31)!=1 ||
  (long long)LOCAL!=4294967295LL || (long long)box.flags!=2147483648LL ||
  (long long)arr[1]!=4294967295LL || ((Flags)ALL >> 31)!=1 || (long long)(enum Flags)ALL!=4294967295LL ||
  (long long)(enum Flags){ALL}!=4294967295LL;
}
