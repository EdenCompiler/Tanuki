#ifndef TANUKI_MOD_LESSONS_H
#define TANUKI_MOD_LESSONS_H
#include "training.h"
#include "mod_lesson_state.h"
#include "mod_content_ext.h"
#define MOD_LESSONS 16
#define MOD_LESSON_STEPS 16
#define MOD_LESSON_PROPS 12
#define MOD_LESSON_ACTIONS 6
#define MOD_LESSON_CONDITIONS 6
typedef enum { LESSON_LANTERN, LESSON_SPROUT, LESSON_STONE, LESSON_PLINTH, LESSON_POOL, LESSON_DUMMY, LESSON_GUIDE } ModLessonPropKind;
typedef struct {ModLessonPropKind kind;float x,z;} ModLessonProp;
typedef enum { LESSON_REFILL, LESSON_DARKEN, LESSON_SHIELD, LESSON_HURT, LESSON_DRAIN, LESSON_SPAWN } ModLessonActionKind;
typedef struct {ModLessonActionKind kind;ModLessonProp prop;} ModLessonAction;
typedef enum { LESSON_EVENT, LESSON_NEAR, LESSON_SPEED, LESSON_ELAPSED, LESSON_LOOK, LESSON_JUMP, LESSON_ROLL, LESSON_COMBO, LESSON_HIT, LESSON_GUARD, LESSON_LIT, LESSON_ALL_LIT, LESSON_DRAFT, LESSON_CAST, LESSON_RICE, LESSON_INK, LESSON_FIELD_COUNT } ModLessonConditionKind;
typedef struct {ModLessonConditionKind kind;float x,z,value;unsigned events;} ModLessonCondition;
typedef struct {
    char id[40],text[160],keys[64],recipe[GAME_SPELL_SOURCE],cheer[128];
    School school;unsigned modes,action_count,condition_count;
    bool has_marker;Vec3 marker;
    ModLessonAction actions[MOD_LESSON_ACTIONS];ModLessonCondition conditions[MOD_LESSON_CONDITIONS];
} ModLessonStep;
struct ModLesson {
    char id[48],title[64],blurb[160];int owner;
    unsigned prop_count,step_count;
    ModLessonProp props[MOD_LESSON_PROPS];ModLessonStep steps[MOD_LESSON_STEPS];
};
typedef struct { unsigned count;ModLesson lessons[MOD_LESSONS]; } ModLessonRegistry;
bool mod_lesson_parse(ModLessonRegistry *,const char *mod,int owner,ModExtParser *);
unsigned mod_lesson_count(const ModLessonRegistry *,uint32_t active);
const ModLesson *mod_lesson_at(const ModLessonRegistry *,uint32_t active,unsigned ordinal);
const ModLesson *mod_lesson_find(const ModLessonRegistry *,uint32_t active,const char *id);
#endif
