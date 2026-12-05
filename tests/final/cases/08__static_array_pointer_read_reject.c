#include "08__static_array_profile.h"
static const Event events[] = {{1}};
static const Event *pointer = events;
const Profile profile = {pointer, 1};
