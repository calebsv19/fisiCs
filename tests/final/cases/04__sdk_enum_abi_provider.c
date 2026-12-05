#include "sdk_enum_abi.h"
enum FlagABI pass_flag(enum FlagABI x) { return x; }
struct EnumBox pass_box(struct EnumBox x) { return x; }
long long widen_flag(enum FlagABI x) { return x; }
enum WideABI pass_wide(enum WideABI x) { return x; }
unsigned long long widen64(enum WideABI x) { return x; }
