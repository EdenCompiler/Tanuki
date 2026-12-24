#include "../Tanuki/world.h"
#include "../Tanuki/deeds.h"
#include "../Tanuki/combat.h"
#include "../Tanuki/elemental.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/gear.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {float hp,damage;uint8_t poise,gapes;} SourceCombatFoe;
#include "../Tanuki/r39_combat.h"
typedef struct {Species species;unsigned phase,bits,amount;float hp;int dead,gaping;} DamageCase;
#include "fixtures/r39_combat.h"
static bool cast(Game*g,const char *src){Spell s;SpellError e;assert(spell_compile(MANDALA,src,&s,&e));return spell_cast(g,&s,&e);}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    g->hero.body.pos=V3(0,terrain_height(t,0,8),8);g->time=10;
    unsigned bad=0;
    for(unsigned i=0;i<sizeof damage_cases/sizeof *damage_cases;i++){
        g->time=10.f+i;const DamageCase*q=damage_cases+i;const SourceCombatFoe*f=source_combat_foes+q->species;
        Creature*c=game_spawn(g,q->species,V3(0,0,11),true,false,-1);assert(c);
        float scale=(i&1)?3:4;c->hp=c->max_hp=f->hp*scale;
        c->shield=q->bits&1;c->attack=q->phase==1?1:q->phase==2?-1:0;
        c->recover=q->phase>=3?1:0;c->rooting=q->phase==4?1:0;c->combat_stage=0;
        g->status_clocks[c-g->creatures]=(StatusClock){0};
        if(q->bits&2)elemental_mark(g,c);
        unsigned flags=(q->bits&4?DAMAGE_PIERCE:0)|(q->bits&8?DAMAGE_DOT:0)|(q->bits&16?DAMAGE_BREAK:0)|(q->bits&32?DAMAGE_STORM:0)|(q->bits&64?DAMAGE_SHATTER:0);
        game_damage_status(g,c,q->amount*4,flags);
        if(fabsf(c->hp/scale-q->hp)>.001f||!c->alive!=q->dead||(c->gape>0)!=q->gaping){
            if(bad<18)fprintf(stderr,"Damage row %u species %d phase %u flags %u HP %.3f/%.3f die %d/%d gape %d/%d\n",i,q->species,q->phase,q->bits,c->hp/scale,q->hp,!c->alive,q->dead,c->gape>0,q->gaping);bad++;
        }
        c->alive=false;
    }
    /* Actual spell dispatch: VIGOR reads and limits real hearts with a mark,
       STRIKE is bounded, and the ward still absorbs an incoming hit. */
    g->hero.rank=4;g->hero.ink=g->hero.max_ink=100;
    Creature*c=game_spawn(g,SHELL,V3(0,0,11),true,false,-1);assert(c);c->hp=c->max_hp=24;c->shield=true;
    elemental_mark(g,c);
    assert(cast(g,"inscribe Vigor\nvigor of nearest-foe becomes 7")&&fabsf(c->hp-21)<.001f);
    assert(cast(g,"inscribe Strike\npiercing of nearest-foe becomes 1")&&fabsf(c->hp-6)<.001f);
    g->hero.dodge=0;g->combat.invulnerable_until=0;g->hero.hp=100;
    assert(combat_receive(g,c,c->body.pos,20));
    assert(fabsf(g->hero.hp-(100-200.f/source_hero_hearts(g)))<.001f);
    printf("%zu source damage handler outcomes across 18 foes, %u mismatches. Vigor limits, strike and incoming heart conversion passed.\n",sizeof damage_cases/sizeof *damage_cases,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
