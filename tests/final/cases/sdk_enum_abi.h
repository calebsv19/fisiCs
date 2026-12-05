enum FlagABI { ABI_HIGH=0x80000000U, ABI_ALL=0xffffffffU };
struct EnumBox { char tag; enum FlagABI flag; };
enum FlagABI pass_flag(enum FlagABI x);
struct EnumBox pass_box(struct EnumBox x);
long long widen_flag(enum FlagABI x);
enum WideABI { WIDE_ABI=0xfffffffffffffffeULL };
enum WideABI pass_wide(enum WideABI x);
unsigned long long widen64(enum WideABI x);
