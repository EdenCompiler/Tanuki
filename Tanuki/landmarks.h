#ifndef TANUKI_LANDMARKS_H
#define TANUKI_LANDMARKS_H
#include "world.h"
enum { LORE_COUNT=28, SOURCE_LORE_COUNT=41, SHRINE_COUNT=8, INK_RING_COUNT=16 };
enum { SHRINE_PROP=0, SHRINE_PLINTH=1 };
typedef struct {const char *title,*text;float x,z;} LorePage;
typedef struct {const char *title,*hint;float x,z,reach;uint16_t prerequisite;} ShrineDef;
typedef struct {Species species[3];uint8_t count[3];} InkWave;
typedef struct {const char *title;float x,z,radius;InkWave waves[3];uint8_t wave_count,coins,praise,heal;} InkRingDef;
extern const LorePage lore_pages[LORE_COUNT];
typedef struct {uint16_t entity;const char *id,*title,*text;float x,z;} SourceLore;
typedef struct {const char *id,*title,*text;bool has_target;float x,z;} SourceQuest;
const SourceQuest *landmarks_source_quests(size_t *count);
int landmarks_lore_total(const Game *g);
bool landmarks_lore_found(const Game *g,int index);
LorePage landmarks_lore_page(const Game *g,int index);
int landmarks_lore_nth(const Game *g,int index);
void landmarks_discovery_step(Game *g);
typedef struct {const char *name;Vec3 pos;} Waystone;
int landmarks_waystones(const Game *g,Waystone *out);
bool landmarks_waystone_travel(Game *g,int index);
extern const ShrineDef shrine_defs[SHRINE_COUNT];
extern const InkRingDef ink_rings[INK_RING_COUNT];
void landmarks_init(Game *g);
void landmarks_tick(Game *g);
bool landmarks_source_ring_open(const Game *g,int ring);
void landmarks_source_shrine_step(Game *g);
bool landmarks_bunbuku_interact(Game *g);
bool landmarks_bunbuku_drum(Game *g);
void landmarks_ring_clamp(Game *g);
void landmarks_ring_reset(Game *g);
enum { SOURCE_SHOP_COUNT=5,SOURCE_FOLK_LINES=12,SOURCE_LEAF=16,SOURCE_MARGINS=32 };
typedef struct {const char *speaker,*text;} SourceTalkLine;
typedef struct {uint8_t npc,count;bool shop,first,gift,call;SourceTalkLine lines[SOURCE_FOLK_LINES];char dynamic[256];} SourceFolkTalk;
typedef struct {const char *name,*description;uint8_t praise,limit,prices[3];} SourceShopOffer;
bool source_folk_begin(const Game *g,int npc,SourceFolkTalk *talk);
bool source_folk_finish(Game *g,const SourceFolkTalk *talk);
const SourceShopOffer *source_shop_offer(int index);
int source_shop_price(const Game *g,int index);
const char *source_shop_blocker(const Game *g,int index);
bool source_shop_buy(Game *g,int index);
int source_hero_hearts(const Game *g);
float source_might_bonus(const Game *g);
int landmarks_collect(Game *g,float reach);
int landmarks_lore_count(Game const *g);
void landmarks_draw(Mesh *m,const Game *g,Vec3 focus,float reach);
bool landmark_fragment_light(const Game *g,int index,Vec3 *position);
void landmark_fragment_glow(Mesh *mesh,const Game *g,Vec3 focus,float reach);
#endif
