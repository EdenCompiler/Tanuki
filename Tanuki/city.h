#ifndef TANUKI_CITY_H
#define TANUKI_CITY_H
#include "world.h"
enum { CITY_NONE, CITY_RESIDENTIAL, CITY_MARKET, CITY_INDUSTRY, CITY_STORAGE, CITY_AGRICULTURE, CITY_CIVIC };
const char *city_tier(int population);
const char *city_district_name(int district);
int city_district_count(const Game *g,int town,int district);
int city_demand_kind(const Game *g,int town);
float city_reference_lot_radius(const Building *b);
bool city_reference_search(const Game *g,int town,int district,uint32_t seed,Building *out,Vec3 *anchor);
void city_growth_tick(Game *g);
void city_households(Game *g);
bool city_worker_goal(const Game *g,const Creature *c,Vec3 *goal);
bool city_cold_worker_goal(const Game *g,const ColdCitizen *c,Vec3 *goal);
float city_reference_structure_radius(const Game *g,const Building *b);
bool city_reference_site_clear(const Game *g,Vec3 p,float radius);
bool city_reference_site_flat(const Game *g,Vec3 p,float radius);
bool city_reference_site_flat(const Game *g,Vec3 p,float radius);
bool city_home_goal(const Game *g,const Creature *c,Vec3 *goal);
bool city_road_anchor(const Game *g,int building,Vec3 *anchor);
void city_construction_model(Mesh *m,const Game *g,Vec3 focus,float range);
Vec3 village_blueprint(BuildingKind kind,bool cottage,uint32_t seed);
void game_reindex_buildings(Game *g);
#endif
