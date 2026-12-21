#ifndef TANUKI_ELEMENTAL_H
#define TANUKI_ELEMENTAL_H
#include "world.h"
enum { REACTION_STEAM=1, REACTION_FREEZE=2, REACTION_CONDUCTION=4, REACTION_FRACTURE=8 };
typedef struct {unsigned actors,ward,mirror,marked,burning,frozen,wet;} AuraPaint;
AuraPaint elemental_auras_view(Mesh *volume,Mesh *shell,const Game *g,Vec3 focus,Vec3 right,Vec3 up,bool low,bool reduced);
AuraPaint elemental_auras(Mesh *pigment,Mesh *shell,const Game *g,Vec3 focus,Vec3 right,Vec3 up,bool low,bool reduced);
bool elemental_marked(const Game *g,const Creature *c);
void elemental_mark(Game *g,Creature *c);
bool elemental_burning(const Game *g,const Creature *c);
bool elemental_wet(const Game *g,const Creature *c);
bool elemental_frozen(const Game *g,const Creature *c);
void elemental_refresh_wet(Game *g,Creature *c);
/* Remove one existing fire/water status, returning its remaining lifetime. */
float elemental_extract_wind(Game *g,Creature *c,Element *e);
void elemental_field_contact(Game *g,Creature *c,Element e,float damage);
void elemental_contact(Game *g,Creature *c,Element e,float power);
void elemental_tick(Game *g,Creature *c,float dt);
void elemental_chain(Game *g,Creature *start);
void elemental_flare(Game *g,Creature *start);
void elemental_surge(Game *g,Creature *c,bool master,bool glyph,float power);
void elemental_monsoon(Game *g,Creature *start);
void elemental_shatter(Game *g,Creature *c);
int elemental_mastery(const Game *g);
bool elemental_tempest_available(const Game *g);
void elemental_effects(Mesh *m,const Game *g,bool reduced);
#endif
