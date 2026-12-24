#ifndef TANUKI_CONQUEST_H
#define TANUKI_CONQUEST_H
#include "world.h"

/* Standalone fictional territorial layer. Original village ethnicity, source
   military guards and citizen identities are not replaced by ward ownership. */
typedef enum { FORT_PEACE, FORT_MUSTER, FORT_WARD, FORT_CLAIM, FORT_OCCUPIED } FortPhase;
typedef enum { FORT_PLEDGE_KEEPER, FORT_PLEDGE_CHALLENGER, FORT_CHANNEL, FORT_RESTORE, FORT_MEDIATE, FORT_NEUTRAL } FortAction;
void conquest_enable(Game *g);
bool conquest_valid(const Game *g);
void conquest_turn(Game *g);
Vec3 conquest_position(const Game *g,int site);
Vec3 conquest_marker(const Game *g,int site);
int conquest_near(const Game *g,float reach);
int conquest_site_at(const Game *g,Vec3 point);
int conquest_owner(const Game *g,Vec3 point);
const char *conquest_name(int site);
const char *conquest_phase(const Game *g,int site);
const char *conquest_faction(int faction);
Color conquest_color(int faction);
bool conquest_action(Game *g,int site,FortAction action);
bool conquest_start(Game *g,int site,int faction);
void conquest_models(Mesh *m,const Game *g,Vec3 focus,float range);
void conquest_resolve(Game *g,Body *body,Vec3 previous);
#endif
