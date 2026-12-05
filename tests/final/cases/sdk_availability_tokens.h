#define SDK_AVAILABLE(mac,ios)
#define SDK_VERSION(version) version_ ## version
SDK_AVAILABLE(10_0, 2_0)
static int SDK_VERSION(10_0) = 7;
