#ifndef TANUKI_LIFE_H
#define TANUKI_LIFE_H
#include "world.h"
enum { LIFE_CHILD, LIFE_ADULT, LIFE_ELDER };
void life_register(Game *g,Creature *c,int role);
void life_register_kind(Game *g,Creature *c,int role,bool child);
void life_remove_people(Game *g,int town,int fleeing,int deaths);
void life_claim_refugees(Game *g,int origin,uint32_t journey,int count);
void life_arrive_refugees(Game *g,uint32_t journey,int destination,Vec3 position);
const Creature *life_journey_person(const Game *g,uint32_t journey,int index);
int life_cold_count(const Game *g,int town);
void life_stream(Game *g);
bool life_journey_snapshot(const Game *g,uint32_t journey,int index,Creature *out,float *stature);
int life_citizen_count(const Game *g,int town);
int life_next_role(const Game *g,int town);
const LifeMemorial *life_remembered(const Game *g,uint32_t id);
void life_reference_households(Game *g);
void life_reference_outgoing(Game *g,int town);
void life_cold_step(Game *g,float dt);
/* Source frontier walk: logical street/door state, endpoint collision, raised floor. */
void life_reference_move(Game *g,Creature *c,float span,float speed);
void life_reconcile_town(Game *g,int town);
void life_depart(Game *g,Creature *c,bool dead);
bool life_cold_snapshot(const ColdCitizen *p,Creature *out);
void life_cold_depart(Game *g,ColdCitizen *p,bool dead);
void life_reference_needs(ResidentLife *l,float now,int civic_status,int activity);
void life_needs_tick(Game *g);
void life_restore(Game *g);
const ResidentLife *life_record(const Game *g,const Creature *c);
float life_stature(const Game *g,const Creature *c);
int life_activity(const Game *g,const Creature *c,int normal);
bool life_can_work(const Game *g,const Creature *c);
int life_reference_route_local(int town,Vec3 start,Vec3 local_goal,Vec3 points[5]);
int life_reference_route(int town,Vec3 start,Vec3 goal,Vec3 points[5]);
ResidentRoute *life_reference_route_state(Game *g,const Creature *c);
Vec3 life_reference_waypoint(Game *g,const Creature *c,Vec3 goal,int activity);
float life_reference_delta(float distance,bool critical,float elapsed,float dt,unsigned id,bool mobile);
Vec3 life_route(Game *g,Creature *c,Vec3 goal,int activity);
void life_room_update(Game *g,Creature *c);
bool life_room_collision(const Game *g,const Creature *c);
float life_arrival_radius(const Game *g,const Creature *c,float normal);
void life_doors_step(Game *g);
bool life_door_occupied(const Game *g,int building,float radius);
const char *life_stage_name(const Game *g,const Creature *c);
#endif
