#ifndef TANUKI_SETTINGS_H
#define TANUKI_SETTINGS_H
#include <stdbool.h>
typedef struct {
    int difficulty, graphics, hud, hud_detail, dialogue_speed, language;
    int master, music, ambience, effects, minimap_range;
    bool minimap, shake, meter, weather, reduced_flashes;
} Settings;
void settings_defaults(Settings *s);
bool settings_read(Settings *s,const char *path);
bool settings_write(const Settings *s,const char *path);
#endif
