#include "../Tanuki/combat.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/deeds.h"
#include "../Tanuki/gear.h"
#include "../Tanuki/training.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Terrain terrain;
static Game game;
static Training training;
static TrainingFrame frame;

static bool tick(unsigned events) {
    frame.events = events;
    return training_update(&training, &game, &frame, .65f);
}
static void start(int lesson) {
    game_init(&game, &terrain, 130, TANUKI, TRAINING);
    frame = (TrainingFrame){.view = TRAIN_PLAY};
    training_start(&training, &game, lesson, false);
    assert(!tick(0));
}
static void jump_to(int index) {
    while (training.index < index)
        assert(tick(TRAIN_SKIP));
}
static bool cast_lesson(bool success) {
    const TrainingStep *step = training_step(&training);
    Spell spell;
    SpellError error = {0};
    assert(step && step->recipe);
    if (!spell_compile(MANDALA, step->recipe, &spell, &error)) {
        fprintf(stderr, "Invalid coach recipe %d/%d: %s\n", training.lesson, training.index, error.message);
        assert(false);
    }
    bool cast = spell_cast(&game, &spell, &error);
    if (cast != success) {
        fprintf(stderr, "Unexpected cast result %d/%d: %s\n", training.lesson, training.index, error.message);
        assert(false);
    }
    frame.cast_source = step->recipe;
    return tick(cast ? TRAIN_CAST : TRAIN_CAST_FAILED);
}
int main(void) {
    /* Flat deterministic floor isolates the physical and spell assertions. */
    for (int lesson = 0; lesson < TRAINING_LESSON_COUNT; ++lesson) {
        const TrainingLesson *row = &training_lessons[lesson];
        assert(row->count >= 4 && row->title && row->blurb);
        for (unsigned s = 0; s < row->count; ++s) {
            Spell compiled;
            SpellError error = {0};
            const char *src = row->steps[s].recipe;
            if (src && !spell_compile(MANDALA, src, &compiled, &error)) {
                fprintf(stderr, "Invalid recipe %d/%u: %s (%s)\n", lesson, s, error.message, src);
                return 1;
            }
        }
    }

    start(0);
    frame.view_yaw = 1;
    assert(tick(0));
    Vec3 marker;
    assert(training_marker(&training, &game, &marker));
    game.hero.body.pos = marker;
    assert(tick(0));
    assert(!tick(0));
    game.hero.body.pos.x += 6.5f;
    assert(tick(0));
    game.hero.body.grounded = false;
    game.hero.body.velocity.y = 2;
    assert(tick(0));
    assert(training_npc(&training, &game) >= 0);
    assert(tick(TRAIN_TALK) && training.finished && (training.lesson_done & 1u));

    start(1);
    game.hero.body.pos = game.creatures[training.dummy].body.pos;
    assert(tick(0));
    game_attack(&game);
    game.time+=.14f;combat_tick(&game);
    assert(tick(0));
    jump_to(4);
    assert(game.creatures[training.dummy].shield);
    game.time+=.24f;combat_tick(&game);
    assert(drum_start(&game));
    game.time += .7f;
    assert(drum_tick(&game));
    assert(!game.creatures[training.dummy].shield && tick(0));

    start(2);
    jump_to(3);
    static RewindSnapshot snapshot;
    rewind_capture(&snapshot, &game);
    assert(cast_lesson(true));
    assert(!tick(0)); /* No rewind just for waiting. */
    assert(rewind_apply(&snapshot, &game));
    assert(tick(TRAIN_REWIND));
    assert(cast_lesson(true));
    assert(cast_lesson(false));
    frame.view = TRAIN_DRAW;
    assert(tick(0));
    assert(cast_lesson(true));
    assert(cast_lesson(true) && training.finished);

    start(3);
    assert(gear_use(&game, false) && tick(0));
    assert(gear_use(&game, true) && tick(0));
    assert(tick(TRAIN_HINT));
    frame.view = TRAIN_JOURNAL;
    assert(tick(0));
    frame.view = TRAIN_MAP;
    assert(tick(0));
    frame.view = TRAIN_PLAY;
    assert(tick(0));
    frame.view = TRAIN_PAUSE;
    assert(tick(0));
    frame.view = TRAIN_PLAY;
    assert(tick(0) && training.finished);

    start(4);
    game.hero.body.pos = V3(0, 0, 3);
    assert(tick(0));
    frame.view = TRAIN_DRAW;
    frame.source = training_step(&training)->recipe;
    assert(tick(0));
    SpellError e = {0};
    assert(spell_slot_put(&game.hero, 0, MANDALA, frame.source, &e));
    assert(tick(TRAIN_SLOT));
    frame.view = TRAIN_PLAY;
    assert(tick(0));
    assert(cast_lesson(true) && training.finished);

    start(5);
    game.hero.body.pos = V3(0, 0, 3);
    frame.view = TRAIN_DRAW;
    assert(tick(0));
    frame.source = training_step(&training)->recipe;
    assert(tick(0));
    frame.caret = 0;
    assert(tick(0));
    assert(tick(TRAIN_UNDO));
    assert(tick(TRAIN_REDO));
    assert(tick(TRAIN_PREVIEW));
    frame.source = training_step(&training)->recipe;
    assert(tick(0));
    assert(!tick(TRAIN_PAGE)); /* No named page was actually saved. */
    assert(spell_page_put(&game.hero, "Double", MANDALA, frame.source, false, &e) >= 0);
    assert(tick(TRAIN_PAGE));
    assert(cast_lesson(true) && training.finished);

    start(6);
    game.hero.body.pos = V3(0, 0, 3);
    assert(tick(0));
    assert(cast_lesson(true));
    assert(cast_lesson(true));
    assert(cast_lesson(true) && training.finished);

    start(7);
    game.hero.body.pos = V3(0, 0, 3);
    assert(tick(0));
    assert(cast_lesson(false));
    frame.view = TRAIN_DRAW;
    assert(tick(0));
    assert(cast_lesson(true));
    assert(cast_lesson(true));
    assert(cast_lesson(true) && training.finished);

    start(8);
    while (!training.finished)
        assert(cast_lesson(true));

    start(9);
    game.hero.body.pos = V3(0, 0, 3);
    jump_to(3);
    assert(cast_lesson(true));
    assert(cast_lesson(true));
    assert(cast_lesson(true) && training.finished);
    memset(&game, 0, sizeof game);
    game.hero.body.pos = V3(-30, 0, 18);
    uint8_t asks[8] = {0};
    assert(strstr(training_cho_hint(&game, asks), "Many at Once"));
    assert(strstr(training_cho_hint(&game, asks), "Radiance"));
    assert(strstr(training_cho_hint(&game, asks), "radiance of all-lanterns"));
    assert(strstr(training_cho_hint(&game, asks), "radiance of all-lanterns"));

    assert(terrain_generate(&terrain, 130));
    start(6);
    game.hero.body.pos = V3(0, terrain_height(&terrain, 0, 3), 3);
    assert(tick(0));
    assert(cast_lesson(true));
    assert(cast_lesson(true));
    assert(cast_lesson(true) && training.finished);
    puts("Training curriculum: compiled every recipe; exercised all ten lessons with native world, spell, inventory, archive, and combat code.");
}
