#ifndef TANUKI_ECONOMY_H
#define TANUKI_ECONOMY_H
#include "world.h"
typedef struct {uint8_t from,to,tools,quota;} TradeRoute;
extern const TradeRoute trade_routes[TRADE_ROUTE_COUNT];
enum { CIVIC_FAMINE=12, CIVIC_MORTALITY=24 };
enum { CIVIC_STABLE, CIVIC_SHORTAGE, CIVIC_STATE_FAMINE, CIVIC_RUINED, CIVIC_LOW };
typedef struct {
    int population,food,tools,hunger,farms,storage,tool_bonus;
    float workforce,weather,food_factor;
    bool founding,closed;
} CivicInput;
typedef struct {
    int population,food,tools,hunger,produced,consumed,need,deficit,refugees,deaths,made_tools,used_tools;
} CivicYield;
int economy_demand(int population);
int economy_farm_capacity(int town);
CivicYield economy_calculate(int town,CivicInput input);
float economy_workforce(const Game *g,int town);
void economy_begin(Game *g);
void economy_reference_deliver(Game *g);
void economy_reference_resettle(Game *g);
void economy_produce(Game *g,int town,int farms,int workshops,int homes);
void economy_ruin(Game *g,int town);
void economy_refugees(Game *g);
void economy_dispatch(Game *g);
void economy_sent(Game *g,int from,int to,int food,int tools);
void economy_received(Game *g,int from,int to,int food,int tools);
void economy_lost(Game *g,int from,int to,int food,int tools);
int economy_incoming(const Game *g,int town,bool tools);
const char *economy_status(const Game *g,int town);
void economy_suppliers(const Game *g,int town,char *out,size_t size);
#endif
