#ifndef TANUKI_PATTERNS_H
#define TANUKI_PATTERNS_H
#include "magic.h"
/* Optional authored lessons: all source passes through the regular compiler. */
int spell_catalogue_count(void);
SpellPattern spell_catalogue(int index, School *school);
#endif
