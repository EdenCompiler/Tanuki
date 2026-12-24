#ifndef TANUKI_CHRONICLE_H
#define TANUKI_CHRONICLE_H
#include "world.h"
typedef enum { CH_FOUNDING,CH_GROWTH,CH_CONSTRUCTION,CH_RESEARCH,CH_INVENTION,CH_REBUILD,
    CH_PEOPLE,CH_DISASTER,CH_WAR,CH_TRADE,CH_PLAYER,CH_LEGEND,CH_REPORT } ChronicleKind;
void chronicle_initialize(Game *g,bool fresh);
void chronicle_tick(Game *g);
void chronicle_civic(Game *g,int kind,int town,const char *text);
void chronicle_border_war(Game *g,int town,int counterpart,int front,int phase,const char *text,bool landmark);
void chronicle_border_player(Game *g,int town,int front,bool truce,const char *text);
void chronicle_note(Game *g,const char *text);
void chronicle_destruction(Game *g,int town,uint32_t subject,const char *name,bool landmark);
void chronicle_player(Game *g,int town,uint32_t subject,const char *text);
void chronicle_road_milestone(Game *g,int town,int stage);
void chronicle_research(Game *g,int town,int tech,const Creature *worker,const char *text);
void chronicle_invention(Game *g,int town,int tech,const Creature *worker,const char *text,bool first);
void chronicle_research_person(Game *g,int town,int tech,const Creature *worker,const ResidentLife *life,const char *text);
void chronicle_invention_person(Game *g,int town,int tech,const Creature *worker,const ResidentLife *life,const char *text,bool first);
bool chronicle_reference_yard(const Game *g,const Building *site,Vec3 *out);
void chronicle_person_depart(Game *g,const Creature *c,uint32_t id,bool dead);
int chronicle_count(const Game *g,int filter);
uint32_t chronicle_event_clock(const Game *g,const ChronicleEvent *event);
const ChronicleEvent *chronicle_event(const Game *g,int filter,int newest);
const char *chronicle_kind_name(int kind);
const char *chronicle_filter_name(int filter);
int chronicle_near(const Game *g,float reach);
bool chronicle_occupied(const Game *g,Vec3 point,float radius);
void chronicle_resolve(Game *g,Body *body,Vec3 before);
bool chronicle_shot(Game *g,const Projectile *shot);
void chronicle_shot_apply(Game *g,const Projectile *shot,int index);
void chronicle_fields(Game *g,const Field *field,float dt);
void chronicle_models(Mesh *mesh,const Game *g,Vec3 focus,float range);
#endif
