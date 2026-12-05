typedef struct Event { unsigned value; } Event;
typedef struct Profile { const Event *events; unsigned count; } Profile;
extern const Profile dungeon_profile;
int verify_profiles(void);
