#ifndef TANUKI_MOD_SPELL_EXT_H
#define TANUKI_MOD_SPELL_EXT_H
#include "magic.h"
#include "mod_content_ext.h"
#define MOD_SPELL_LIBRARIES 64
/* Copyable, transactional content definitions. Never imports native machine
   code: every declaration is a native Mandala or programmable Loom page. */
typedef struct { char id[48],source[SPELL_MAX_SOURCE]; int owner; School school; } ModSpellLibrary;
typedef struct { unsigned count; ModSpellLibrary libraries[MOD_SPELL_LIBRARIES]; } ModSpellExtRegistry;
bool mod_spell_ext_parse(ModSpellExtRegistry *,const char *mod_id,int owner,ModExtParser *);
int mod_spell_ext_find(const ModSpellExtRegistry *,uint32_t active,School,const char *id,size_t length);
/* Set the editor/session's published registry after activation. Thread-local,
   null clears. Explicit compilation avoids hidden global context in tests,
   tools and callers with multiple separate registries. */
void spell_mod_library_context(const ModSpellExtRegistry *,uint32_t active);
bool spell_compile_with_mod_library(const Hero *,School,const char *,const ModSpellExtRegistry *,uint32_t active,Spell *,SpellError *);
#endif
