#ifndef TANUKI_ECOLOGY_H
#define TANUKI_ECOLOGY_H
#include "world.h"

void ecology_init(Game *g);
void ecology_reference_decide(Game *g,Creature *c,bool near);
void ecology_tick(Game *g, float dt);
bool ecology_move(Game *g, Creature *c, float dt);
const char *ecology_habitat_name(unsigned index);
const char *ecology_species_name(Species species);
bool ecology_adult(const Creature *c);
bool ecology_flying(const Creature *c);
/* Social labels are independent of movement state. */
enum { WILD_SOCIAL_NONE, WILD_SOCIAL_ALARM, WILD_SOCIAL_ALERTED,
       WILD_SOCIAL_REMEMBERED, WILD_SOCIAL_PARENT, WILD_SOCIAL_GROUP,
       WILD_SOCIAL_PACK_LEAD, WILD_SOCIAL_PACK_FLANK };
unsigned ecology_memory_count(const Game *g,const Creature *c,float now);
unsigned ecology_social(const Game *g,const Creature *c);


#endif
