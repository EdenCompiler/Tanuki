#include "../Tanuki/settings.h"
#include "../Tanuki/localization.h"
#include "../Tanuki/training.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void fill(const char *name, const char *data) {
    FILE *f = fopen(name, "w");
    assert(f);
    assert(fputs(data, f) >= 0 && fclose(f) == 0);
}

static void locale(void) {
    assert(!strcmp(tanuki_localize("Difficulty: %s", true), "Dificuldade: %s"));
    assert(!strcmp(tanuki_localize("Master volume: %d%%", true), "Volume geral: %d%%"));
    assert(!strcmp(tanuki_localize("Language: %s", false), "Language: %s"));
    assert(!strcmp(tanuki_localize("seal A { mend 1; }", true), "seal A { mend 1; }"));
    assert(tanuki_localize(NULL, true) == NULL);
    for (int i = 0; i < TRAINING_LESSON_COUNT; ++i) {
        const TrainingLesson *lesson = &training_lessons[i];
        assert(strcmp(tanuki_localize(lesson->title, true), lesson->title));
        assert(strcmp(tanuki_localize(lesson->blurb, true), lesson->blurb));
        for (unsigned k = 0; k < lesson->count; ++k) {
            const TrainingStep *step = &lesson->steps[k];
            if (!strcmp(tanuki_localize(step->text, true), step->text)) {
                fprintf(stderr, "Untranslated lesson: %s\n", step->text);
                assert(false);
            }
            if (step->recipe)
                assert(tanuki_localize(step->recipe, true) == step->recipe);
        }
    }
}

int main(int argc, char **argv) {
    const char *file = argc > 1 ? argv[1] : "build/settings-test.cfg";
    Settings set, roundtrip;
    settings_defaults(&set);
    assert(set.master == 85 && set.music == 70 && set.ambience == 65 && set.effects == 85);
    assert(set.minimap_range == 0 && set.graphics == 1);
    set.language = 1;
    set.hud = 3;
    set.hud_detail = 2;
    set.dialogue_speed = 3;
    set.meter = true;
    set.weather = false;
    set.reduced_flashes = true;
    assert(settings_write(&set, file) && settings_read(&roundtrip, file));
    assert(roundtrip.language == 1 && roundtrip.hud == 3 && roundtrip.hud_detail == 2 &&
           roundtrip.dialogue_speed == 3 && roundtrip.meter && !roundtrip.weather &&
           roundtrip.reduced_flashes);

    set.hud = 2;
    assert(settings_write(&set, file) && settings_read(&roundtrip, file) && roundtrip.hud == 2);
    set.hud = 255;
    assert(!settings_write(&set, file) && settings_read(&roundtrip, file) && roundtrip.hud == 2);
    fill(file, "TanukiSettings1 1 1 99 0 1 0 100 80 70 90 1 1 1 0 1 0\n");
    assert(!settings_read(&roundtrip, file) && roundtrip.hud == 2);
    fill(file, "TanukiSettings1 1 1 0 0 1 0 100 80 70 90 1 1 1 0 1 5\n");
    assert(!settings_read(&roundtrip, file) && roundtrip.reduced_flashes);
    fill(file, "TanukiSettings1 1 1 0 0 1 0 100 80 70 90 1 1 1 0 1 0 extra");
    assert(!settings_read(&roundtrip, file));
    fill(file, "TanukiSettings1 1 1 0 0 1 0 100 80 70 9999999999999999999999999999999 1 1 1 0 1 0\n");
    assert(!settings_read(&roundtrip, file));
    fill(file, "TanukiSettings1 1 1 0 0 1 0 100 80 70 90 1 1 1 0 1 0\r\n");
    assert(settings_read(&roundtrip, file) && roundtrip.effects == 90 && !roundtrip.language);
    assert(remove(file) == 0);

    locale();
    puts("Native settings: defaults, validated replacement, legacy round trip, PT-BR options and all ten lesson texts.");
    return 0;
}
