#ifndef TANUKI_MOD_LESSON_STATE_H
#define TANUKI_MOD_LESSON_STATE_H
#include <stdbool.h>
#include <stdint.h>
#define MOD_LESSON_DONE 64
/* Stable qualified IDs, independent of mod install order. */
typedef struct { uint32_t count; char ids[MOD_LESSON_DONE][48]; } ModLessonProgress;
bool mod_lesson_progress_valid(const ModLessonProgress *);
bool mod_lesson_completed(const ModLessonProgress *,const char *id);
bool mod_lesson_progress_mark(ModLessonProgress *,const char *id);
void mod_lesson_progress_merge(ModLessonProgress *,const ModLessonProgress *);
#endif
