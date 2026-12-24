#ifndef TANUKI_DEEDS_H
#define TANUKI_DEEDS_H
#include "world.h"

typedef enum {
    DEED_FIRST_BLOT,
    DEED_SPELL_SLINGER,
    DEED_DO_DRUM,
    DEED_RING_BREAKER,
    DEED_MARGIN_MASTER,
    DEED_RESTORER,
    DEED_GREEN_PAW,
    DEED_BOOKWORM,
    DEED_CARTOGRAPHER,
    DEED_CUSTOMER,
    DEED_TURN_BACK,
    DEED_HEARTY,
    DEED_HUNDRED_BLOTS,
    DEED_IMP_BANE,
    DEED_NATURALIST,
    DEED_SPELL_KEEPER,
    DEED_QUICK_DRAW,
    DEED_SENTENCE_WHOLE,
    DEED_NOT_A_HAIR,
    DEED_FAR_TRAVELLER,DEED_LEAF_GLIDER,DEED_MARGIN_KEEPER,DEED_MARGIN_WALKER,
    DEED_FOOTNOTE_COLLECTOR,DEED_STAR_CLOSED,DEED_BEYOND_MARGIN,
    DEED_COUNT
} DeedId;
typedef enum {
    DEED_EVENT_CAST,
    DEED_EVENT_BOOK_CAST,
    DEED_EVENT_CLAW,
    DEED_EVENT_DRUM,
    DEED_EVENT_FALL,
    DEED_EVENT_REWIND,
    DEED_EVENT_PURCHASE,
    DEED_EVENT_FOE,
    DEED_EVENT_LORE,
    DEED_EVENT_HEARTS,
    DEED_EVENT_WIN
} DeedEvent;
typedef struct {
    const char *title, *description;
    int praise;
} DeedDef;
extern const DeedDef deed_defs[DEED_COUNT];
typedef struct {Species species;const char *title,*lore;float hp,damage;} SourceGuide;
const SourceGuide *deeds_source_guide(size_t *count);
int deeds_count(const Game *g);
const DeedDef *deeds_definition(const Game *g,int index);
int deeds_book_count(const Game *g);
int deeds_ring_count(const Game *g);
int deeds_ring_total(const Game *g);
int deeds_shrine_count(const Game *g);
int deeds_tree_count(const Game *g,int *total);
void deeds_migrate_foes(Game *g);

void deeds_note(Game *g, DeedEvent event, int value);
void deeds_refresh(Game *g);
bool deeds_earned(const Game *g, DeedId id);
bool deeds_outfit_unlocked(const Game *g, int slot, int item);
bool deeds_outfit_next(Game *g, int slot, int direction);
void deeds_reveal(Game *g);
void deeds_reveal_at(Game *g,float x,float z);
bool deeds_chart_seen(const Game *g, float x, float z);
float deeds_chart_fraction(const Game *g);
bool drum_busy(const Game *g);
bool drum_start(Game *g);
bool drum_tick(Game *g);
float drum_motion(const Game *g);
void drum_effect_model(const Game *g, Mesh *mesh);

typedef struct {
    WorldObject objects[MAX_OBJECTS];
    Quat object_rotation[MAX_OBJECTS];
    int object_count;
    uint32_t seed;
    bool valid;
} RewindSnapshot;
void rewind_capture(RewindSnapshot *snapshot, const Game *g);
bool rewind_apply(RewindSnapshot *snapshot, Game *g);
#endif
