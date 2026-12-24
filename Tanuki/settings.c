#include "settings.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

void settings_defaults(Settings *s) {
    *s = (Settings){.difficulty = 1, .graphics = 1, .hud = 0, .hud_detail = 0,
        .dialogue_speed = 1, .master = 85, .music = 70, .ambience = 65,
        .effects = 85, .minimap_range = 0, .minimap = true, .shake = true,
        .weather = true};
}

/* Settings1's field order is stable across PC releases. Validate values before
   they become indices into menu/preset arrays. No partial settings are applied. */
enum { FIELD_COUNT = 16 };
static const int maxima[FIELD_COUNT] = {2, 3, 3, 2, 3, 1, 100, 100, 100, 100, 2, 1, 1, 1, 1, 1};
static const char settings_header[] = "TanukiSettings1";

static bool valid_values(const int v[FIELD_COUNT]) {
    for (size_t i = 0; i < FIELD_COUNT; ++i)
        if (v[i] < 0 || v[i] > maxima[i])
            return false;
    return true;
}

bool settings_read(Settings *s, const char *path) {
    if (!s || !path)
        return false;
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    char buffer[256];
    size_t n = fread(buffer, 1, sizeof buffer - 1, f);
    bool fit = feof(f) && !ferror(f);
    fclose(f);
    if (!fit || memchr(buffer, '\0', n))
        return false;
    buffer[n] = '\0';
    const size_t header_size = sizeof settings_header - 1;
    if (n <= header_size || strncmp(buffer, settings_header, header_size))
        return false;
    char *p = buffer + header_size;
    int v[FIELD_COUNT];
    for (size_t i = 0; i < FIELD_COUNT; ++i) {
        if (!isspace((unsigned char)*p))
            return false;
        while (isspace((unsigned char)*p))
            ++p;
        if (!isdigit((unsigned char)*p))
            return false;
        char *end;
        long value = strtol(p, &end, 10);
        if (value < 0 || value > maxima[i])
            return false;
        v[i] = (int)value;
        p = end;
    }
    while (isspace((unsigned char)*p))
        ++p;
    if (*p)
        return false;
    *s = (Settings){.difficulty = v[0], .graphics = v[1], .hud = v[2],
        .hud_detail = v[3], .dialogue_speed = v[4], .language = v[5],
        .master = v[6], .music = v[7], .ambience = v[8], .effects = v[9],
        .minimap_range = v[10], .minimap = v[11], .shake = v[12], .meter = v[13],
        .weather = v[14], .reduced_flashes = v[15]};
    return true;
}
static bool replace_settings(const char *tmp, const char *path) {
#ifdef _WIN32
    /* Unlike the C library's rename on Windows, this replaces an existing file. */
    return MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(tmp, path) == 0;
#endif
}
bool settings_write(const Settings *s, const char *path) {
    if (!s || !path || !*path)
        return false;
    const int v[FIELD_COUNT] = {s->difficulty,s->graphics,s->hud,s->hud_detail,
        s->dialogue_speed,s->language,s->master,s->music,s->ambience,s->effects,
        s->minimap_range,s->minimap,s->shake,s->meter,s->weather,s->reduced_flashes};
    if (!valid_values(v))
        return false;
    size_t n = strlen(path);
    if (n > 4096)
        return false;
    char temporary[4096 + sizeof ".tmp"];
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    FILE *f = fopen(temporary, "w");
    if (!f)
        return false;
    bool ok = fputs(settings_header, f) >= 0;
    for (size_t i = 0; ok && i < FIELD_COUNT; ++i)
        ok = fprintf(f, " %d", v[i]) > 0;
    if (ok)
        ok = fputc('\n', f) != EOF;
    ok = fclose(f) == 0 && ok;
    if (ok)
        ok = replace_settings(temporary, path);
    if (!ok)
        remove(temporary);
    return ok;
}
