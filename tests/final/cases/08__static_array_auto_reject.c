#include "08__static_array_profile.h"
void invalid(void) {
    Event automatic_events[] = {{1}};
    static const Profile profile = {automatic_events, 1};
    (void)profile;
}
