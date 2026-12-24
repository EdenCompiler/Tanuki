#ifndef TANUKI_MOD_API_H
#define TANUKI_MOD_API_H
#include "magic.h"
#include "mod_content_ext.h"
#include "mod_spell_ext.h"
#include "mod_combat_ext.h"
#include "mod_story_ext.h"
#include "mod_lessons.h"
#include "mod_material_ext.h"
#include <stddef.h>
#define MOD_MAX 32
#define MOD_PARTS 24
#define MOD_CONTENT 64
typedef enum { MOD_BOX, MOD_ELLIPSOID, MOD_TUBE, MOD_ARCH, MOD_ROOF, MOD_LEAF } ModShape;
typedef struct {
    ModShape shape;
    Vec3 at, size;
    Color color;
} ModPart;
typedef struct {
    char id[48];
    int count;
    Vec3 origin;
    char material[48];
    ModPart parts[MOD_PARTS];
} ModModel;
typedef struct {
    char id[48];
    char name[48];
    Species species;
    Vec3 position;
    bool hostile;
    float health;
} ModSpawn;
typedef struct {
    char id[48];
    School school;
    char source[SPELL_MAX_SOURCE];
    Spell spell;
} ModSpell;
typedef enum { QUEST_VISIT, QUEST_DEFEAT, QUEST_GATHER, QUEST_REGION, QUEST_ENCOUNTER, QUEST_SANCTUARY } QuestGoal;
typedef struct {
    char id[48], name[64], description[160], target[48];
    QuestGoal goal;
    Vec3 at;
    int amount, material, coins, xp;
    uint16_t requires_shrine;
    int trust_town, trust_delta;
    char notice[128];
} ModQuest;
typedef struct { char id[48],name[64],text[384];Vec3 at; } ModLore;
typedef struct { char id[48];ObjectKind kind;Vec3 at;bool movable;float mass,radiance,growth; } ModObject;
/* Declarative SDK records; no native callbacks or runtime code loading. */
typedef struct { char id[48], actor[48], name[64], text[384]; } ModDialogue;
typedef struct { char id[48], name[64], description[160]; Vec3 center; float radius; } ModRegion;
#define MOD_WAVES 8
#define MOD_WAVE_GROUPS 4
typedef struct { Species species; int count; } ModWaveGroup;
typedef struct { ModWaveGroup groups[MOD_WAVE_GROUPS]; int group_count, total; } ModWave;
typedef struct {
    char id[48], name[64], require_region[48], require_quest[48],intro[48],clear_story[48];
    Vec3 at;
    float radius;
    int wave_count, coins, xp;
    ModWave waves[MOD_WAVES];
} ModEncounter;
typedef enum { OFFER_INK, OFFER_HEAL, OFFER_MAX_INK } ModOfferEffect;
typedef struct {
    char id[48], actor[48], label[64], description[160];
    ModOfferEffect effect;
    int amount, limit, price;
} ModOffer;
typedef struct {
    char id[48], author[64], license[32], version[24], description[160],
        requires[
                128],
        contributors[96], url[128];
    int api;
    int model_first, model_count, spawn_first, spawn_count, spell_first, spell_count, quest_first,
        quest_count, lore_first,lore_count,object_first,object_count;
    int dialogue_first, dialogue_count, region_first, region_count, encounter_first, encounter_count;
    int offer_first, offer_count;
    uint32_t dependencies;
    bool enabled;
} ModMetadata;
typedef struct {
    ModMetadata mods[MOD_MAX];
    ModModel models[MOD_CONTENT];
    ModSpawn spawns[MOD_CONTENT];
    ModSpell spells[MOD_CONTENT];
    ModQuest quests[MOD_CONTENT];
    ModLore lore[MOD_CONTENT];
    ModObject objects[MOD_CONTENT];
    ModDialogue dialogues[MOD_CONTENT];
    ModRegion regions[MOD_CONTENT];
    ModEncounter encounters[MOD_MAX];
    ModOffer offers[MOD_CONTENT];
    int dialogue_count, region_count, encounter_count, offer_count;
    int count, model_count, spawn_count, spell_count, quest_count,lore_count,object_count;
    ModEventRegistry events;
    ModContentExt extension;
    ModSpellExtRegistry spell_extensions;
    ModCombatRegistry combat_ext;
    ModStoryExt stories;
    ModLessonRegistry lessons;
    ModMaterialRegistry materials;
} ModRegistry;
uint32_t mod_active_mask(const ModRegistry *);
bool mod_import_portable(ModRegistry *,const char *directory,const void *bytes,size_t size,char error[160]);
bool mod_pack_portable(const char *entry,const char *output,char error[160]);
bool mod_compile(ModRegistry *r, const char *text, char error[160]);
bool mod_load_file(ModRegistry *r, const char *path, char error[160]);
void mod_apply(const ModRegistry *r, Game *g);
void mod_render(const ModRegistry *r, Mesh *m, Vec3 viewer);
void mod_render_model(const ModModel *,Mesh *,Vec3 viewer);
void mod_step(const ModRegistry *r, Game *g);
bool mod_quest_complete(const Game *g, const ModQuest *q);
const ModLore *mod_find_lore(const ModRegistry *r,Game *g,float reach);
const ModDialogue *mod_find_dialogue(const ModRegistry *, const Game *, float reach);
const ModRegion *mod_region_at(const ModRegistry *, Vec3 position);
const ModOffer *mod_find_offer(const ModRegistry *, const Game *, float reach, int ordinal);
int mod_offer_remaining(const Game *, const ModOffer *);
bool mod_buy_offer(const ModRegistry *, Game *, const ModOffer *);
bool mod_actor_matches(const Creature *, const char *qualified_id);
bool mod_is_active(const ModRegistry *, int mod_index);
int mod_cli(int argc, char **argv);
void mod_discover(ModRegistry *r, const char *directory);
#endif
