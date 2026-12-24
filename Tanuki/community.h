#ifndef TANUKI_COMMUNITY_H
#define TANUKI_COMMUNITY_H
#include "world.h"
#include "gear.h"
typedef enum { JOB_MARKET, JOB_GATE, JOB_GARDEN, JOB_HALL, JOB_WORKSHOP, JOB_WELL } Job;
typedef enum { SOCIAL_TALK, SOCIAL_GIFT, SOCIAL_ACCEPT, SOCIAL_FULFILL, SOCIAL_BRIDGE,
               SOCIAL_SIDE, SOCIAL_DISMISS } SocialAction;
typedef enum {
    TRADE_RICE,
    TRADE_INK,
    TRADE_GRAIN,
    TRADE_TOOLS,
    TRADE_GLASS,
    TRADE_MOTH,
    TRADE_FIBER,
    TRADE_PAPER,
    TRADE_SHARD,
    TRADE_RUNESTONE,
    TRADE_COUNT
} TradeItem;
enum { HERITAGE_COUNT = 8 };
const char *heritage_title(int index);
const char *heritage_text(const Game *g, int index);
Vec3 heritage_site_position(const Game *g, int i);
Vec3 heritage_work_position(const Game *g, int i);
int heritage_worker_index(const Game *g,int i);
bool heritage_attended(const Game *g,int i);
int heritage_stock(const Game *g,int i);
int heritage_near(const Game *g, float reach);
bool heritage_interact(Game *g, int index);
void heritage_draw(Mesh *mesh, const Game *g, Vec3 focus, float range);
void community_found(Game *g);
void community_raid_defeat(Game *g, const Creature *c);
int community_source_suspicion(const Game*,int);
void community_source_reputation(Game*,int,int);
void community_source_public_magic(Game*,Vec3);
void community_source_civilian_claw(Game*,float,bool);
void community_source_field_witness(Game*,Field*,const Vec3*);
void community_witness_magic(Game *g, int town, Vec3 where);
int community_near_front(const Game *g, float reach);
const char *community_front_name(int front);
const char *community_front_phase(const Game *g, int front);
void community_front_towns(int front, int *animal, int *human);
Vec3 community_front_position(const Game *g, int front);
bool community_front_aid(Game *g, int front, bool human);
bool community_front_negotiate(Game *g, int front);
void community_front_draw(Mesh *m, const Game *g, Vec3 focus, float range);
bool community_artifact_operate(Game *g, int town);
unsigned community_food_storage(const Game *g, int town);
float community_food_factor(const Game *g, int town);
int community_tool_bonus(const Game *g, int town);
int community_trade_bonus(const Game *g, int town);
void community_research_status(const Game *g, int town, char *out, size_t size);
bool community_artifact_powered(const Game *g, int town);
void community_artifact_draw(Mesh *m,const Game *g,Vec3 focus,float range);
Vec3 community_artifact_position(const Game *g,int town);
int community_near_artifact(const Game *g,float reach);
const CivicEvent *community_civic_event(const Game *g, unsigned newest_index);
void community_record(Game *g, CivicEventKind kind, int town, const char *text);
void community_tick(Game *g);
void community_reference_faction_turn(Game *g);
void community_reference_research_step(Game *g,int town);
uint32_t community_artifact_stock(const Game *g,int town,bool seals);
void community_step(Game *g, float dt);
void community_spawn_resident(Game *g, int town, int index);
Creature community_resident_profile(const Game *g,int town,int index);
Creature *community_spawn_resident_kind(Game *g,int town,int index,bool child);
/* 0 home/rest, 1 work, 2 social. Same boundaries as routing. */
Vec3 resident_reference_local_target(const Creature *c,int activity);
int resident_reference_activity(const Game *g,const Creature *c,const ResidentLife *l);
int resident_schedule_kind(const Game *g,const Creature *c);
/* R39 named residents retain stable identity across world seeds. */
Creature community_source_citizen_profile(const Game *g,int town,int role,uint32_t serial);
uint32_t resident_source_serial(const Creature *c);
uint32_t resident_reference_id(const Creature *c,const ResidentLife *l);
uint32_t resident_reference_identity(const Game *g,const Creature *c,const ResidentLife *l);
uint32_t source_living_allocate(Game *g);
void resident_reference_register(Game *g,uint32_t serial);
float resident_walk_speed(const Game *g,const Creature *c);
float resident_culture_sociability(const Creature *c);
float resident_arrival_radius(const Creature *c);
Vec3 resident_destination(const Game *g, const Creature *c);
const char *resident_name(const Creature *c);
const char *resident_job(const Creature *c);
const char *resident_rank(const Creature *c);
const char *resident_temperament(const Creature *c);
Vec3 community_source_beacon(const Game*,int);
void community_source_raid_step(Game*);
bool resident_source_introduce(Game*,int);
bool resident_source_shop(const Game*,int);
const char *resident_source_voice(const Creature*);
float resident_source_courage(const Creature*);
void resident_source_journal_connections(const Game*,const Creature*,char*,size_t);
bool resident_source_favor_ready(const Game*,const Creature*);
const char *resident_source_favor_label(const Creature*,bool gift);
const char *resident_source_stance_response(const Creature*);
int resident_source_intro(const Game*,int,char lines[][512],int cap);
size_t resident_dialogue_count(const char*,float,int);
bool resident_action(Game *g, int creature, SocialAction action, char text[256]);
int community_nearest_resident(const Game *g, float reach);
int community_near_building(const Game *g, BuildingKind role, float reach);
int market_row_count(int town, bool buy);
TradeItem market_row_item(int town, bool buy, int row);
int market_stock(const Game *g, int town, TradeItem item);
int market_purse(const Game *g, int town);
const char *market_profile_name(int town);
int market_held(const Game *g, TradeItem item);
const char *market_role_name(int town, TradeItem item);
const char *market_profile_description(int town);
int market_restock_seconds(const Game *g);
int market_incoming(const Game *g,int town,TradeItem item);
const char *market_supply(const Game *g,int town,TradeItem item);
void market_dispatch(Game *g);
void market_cargo_loss(Game *g,int slot,bool partial);
int market_discount(const Game *g, int town);
/* NULL means the same transaction the player sees is currently permitted. */
const char *market_block(const Game *g, int town, TradeItem item, bool buy);
int market_price(const Game *g, int town, TradeItem item, bool buy);
bool market_trade(Game *g, int town, TradeItem item, bool buy);
const char *market_item_name(TradeItem i);
const char *faith_name(int town);
const char *faith_tradition(int town);
bool faith_offer(Game *g, int town);
void faith_follow(Game *g, int town);
void community_alarm(Game *g, int town);
bool community_caravan_ship(Game *g, int from, int to, int food, int tools, int weapons, int armor);
void community_deliver_cargo(Game *g);
void community_damage_caravan(Game *g, Caravan *c, float damage);
#endif
