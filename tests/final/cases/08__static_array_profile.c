#include "08__static_array_profile.h"
static const Event events[] = {{3}, {7}, {11}};
static Event mutable_events[] = {{13}};
typedef Event EventArray[2];
static const EventArray alias_events = {{17}, {19}};
const Profile dungeon_profile = {events, 3};
static const Profile shifted = {events + 1, 2};
static const Profile commuted = {1 + events, 2};
static const Profile explicit_address = {&events[1], 2};
static const Profile mutable_profile = {mutable_events, 1};
static const Profile alias_profile = {alias_events, 2};
static const Profile designated = {.events = events, .count = 3};
static const struct { Profile profile; } nested = {{events, 3}};
int verify_profiles(void) {
    if (shifted.events != &events[1] || shifted.events[1].value != 11) return 1;
    if (commuted.events != explicit_address.events) return 2;
    if (mutable_profile.events[0].value != 13) return 3;
    if (alias_profile.events[1].value != 19) return 4;
    if (designated.events != events || nested.profile.events != events) return 5;
    return 0;
}
