#include "08__static_array_profile.h"
int main(void) {
    int result = verify_profiles();
    if (result) return result;
    return dungeon_profile.count != 3 || dungeon_profile.events[2].value != 11;
}
