#ifndef TANUKI_TRAINING_H
#define TANUKI_TRAINING_H
#include "world.h"
#include "mod_lesson_state.h"
typedef struct ModLesson ModLesson;

enum { TRAINING_LESSON_COUNT = 10, TRAINING_DUMMY_ROLE = 254 };
typedef enum { TRAIN_PLAY, TRAIN_DRAW, TRAIN_JOURNAL, TRAIN_MAP, TRAIN_PAUSE, TRAIN_OTHER } TrainingView;
enum {
    TRAIN_TALK = 1u << 0, TRAIN_HINT = 1u << 1, TRAIN_REWIND = 1u << 2,
    TRAIN_CAST = 1u << 3, TRAIN_CAST_FAILED = 1u << 4, TRAIN_PREVIEW = 1u << 5,
    TRAIN_UNDO = 1u << 6, TRAIN_REDO = 1u << 7, TRAIN_SLOT = 1u << 8,
    TRAIN_PAGE = 1u << 9, TRAIN_SKIP = 1u << 10, TRAIN_SKIP_LESSON = 1u << 11
};
typedef struct {
    TrainingView view;
    const char *source, *cast_source;
    size_t caret;
    float view_yaw;
    unsigned events;
} TrainingFrame;
typedef struct {
    const char *text, *keys, *recipe, *cheer;
    /* Internal evaluator selectors and optional ground marker. */
    unsigned test, setup, marker;
} TrainingStep;
typedef struct {
    const char *title, *blurb;
    const TrainingStep *steps;
    unsigned count;
    bool primer;
} TrainingLesson;
typedef struct {
    int lesson, index, npc, dummy;
    uint16_t lesson_done;
    bool finished, sequential, entered, cast_matched, observed;
    float elapsed, yaw, dummy_hp;
    int rice, pots;
    unsigned events;
    Vec3 last_position;
    const ModLesson *custom;
    TrainingLesson custom_lesson;
    TrainingStep custom_step;
    ModLessonProgress custom_done;
    bool custom_clear_page;
} Training;
extern const TrainingLesson training_lessons[TRAINING_LESSON_COUNT];
void training_start(Training *state, Game *g, int lesson, bool sequential);
void training_start_custom(Training *state,Game *g,const ModLesson *lesson);
const TrainingLesson *training_lesson_view(const Training *state);
School training_recipe_school(const Training *state);
const TrainingStep *training_step(const Training *state);
bool training_update(Training *state, Game *g, const TrainingFrame *frame, float dt);
bool training_marker(const Training *state, const Game *g, Vec3 *marker);
int training_npc(const Training *state, const Game *g);
const char *training_cho_hint(const Game *g, uint8_t asks[8]);
#endif
