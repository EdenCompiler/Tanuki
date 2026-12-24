#ifndef TANUKI_GEAR_H
#define TANUKI_GEAR_H
#include "world.h"
typedef enum {
    INK_SHARD,
    BRIAR_FIBER,
    MOTH_DUST,
    FOLDED_PAPER,
    MOON_GLASS,
    IRON_SCALE,
    RUNE_STONE,
    RICE_GRAIN
} Material;
typedef enum { BRUSH, CHARM, WRAP } GearSlot;
typedef enum {
    REED_BRUSH,
    JADE_CHARM,
    WANDERER_SASH,
    EMBER_QUILL,
    MOON_BELL,
    STORM_BRUSH,
    GLASS_TALISMAN,
    WARDEN_WRAP,
    INKWEAVER_MANTLE,
    RICE_BALL,
    INK_POT,
    RECIPE_COUNT
} GearId;
typedef struct {
    const char *name, *description;
    int slot, rank, price;
    uint8_t materials[MATERIAL_COUNT];
    float spell, claw, guard, regen;
} Recipe;
extern const Recipe gear_recipes[RECIPE_COUNT];
extern const char *const material_names[MATERIAL_COUNT];
typedef struct {
    float spell, claw, guard, regen;
} GearStats;
typedef struct {
    Vec3 pos;
    Material material;
} ForageDef;
extern const ForageDef forage_defs[12];
enum { SOURCE_FORAGE_COUNT=21 };
int gear_forage_count(const Game *g);
const ForageDef *gear_forage_def(const Game *g,int index);
float gear_forage_ready(const Game *g,int index);
int gear_near_forage(const Game *g);
bool gear_equip_default(Game *g,GearSlot slot);
int gear_rank(const Hero *hero);
GearStats gear_stats(const Hero *hero);
bool gear_craft(Game *g, GearId id);
bool gear_equip(Game *g, GearId id);
bool gear_use(Game *g, bool ink);
void gear_loot(Game *g, const Creature *creature);
void gear_collect(Game *g,float dt);
void gear_source_rewards(Game *g,const Creature *c);
void gear_source_collect(Game *g,float dt);
bool gear_forage(Game *g);
#endif
