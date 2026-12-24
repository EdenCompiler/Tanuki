#include "../Tanuki/world.h"
#include "../Tanuki/combat.h"
#include "../Tanuki/bestiary.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct {Species species;int stage;AttackKind attack;float x,z;int hit,hearts;} ImpactCase;
#include "fixtures/r39_beast_phases.h"
#include "../Tanuki/r39_beast_phases.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    unsigned bad=0;
    for(unsigned i=0;i<sizeof impact_cases/sizeof*impact_cases;i++){
        const ImpactCase*q=impact_cases+i;const SourceBeastAttack*a=beast_source_profile(q->species,q->stage,q->attack);
        assert(a);
        bool hit=beast_source_impact_hits(a,V3(0,0,0),V3(0,0,0),V3(0,0,1),V3(q->x,0,q->z));
        if(hit!=q->hit||(hit&&source_foe_hit_hearts(g,q->species)+(q->stage==2)!=q->hearts)){
            if(bad<10)fprintf(stderr,"impact %u species %d stage %d attack %d pos %.2f %.2f hit %d/%d\n",i,q->species,q->stage,q->attack,q->x,q->z,hit,q->hit);bad++;
        }
    }
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    for(unsigned i=0;i<sizeof source_beast_attacks/sizeof*source_beast_attacks;i++){
        const SourceBeastAttack*a=source_beast_attacks+i;
        Creature*c=game_spawn(g,a->species,V3(0,0,8),true,false,-1);assert(c);
        int slot=(int)(c-g->creatures);c->combat_stage=a->stage;c->attack_kind=a->attack;
        c->attack_duration=c->attack=a->windup;c->aim=V3(0,0,1);c->tele_origin=c->body.pos;
        g->hero.body.pos=V3(40,0,40);g->time=0;g->trial_phase_at[slot]=0;Vec3 desired;float speed;
        g->time=a->windup-.01f;assert(beast_step(g,c,.01f,&desired,&speed)&&c->attack>0);
        g->time=a->windup;assert(beast_step(g,c,.01f,&desired,&speed)&&c->attack<0&&g->rival_strikes[slot].active);
        g->time+=a->strike+.01f;assert(beast_step(g,c,.01f,&desired,&speed)&&c->attack==0);
        float expected=a->recover+(beast_is_boss(c->species)&&c->species!=REDACTOR?.65f:0);
        assert(fabsf(c->recover-expected)<.0001f);
        c->alive=false;
    }
    Creature*c=game_spawn(g,REDACTOR,V3(0,0,8),true,false,-1);assert(c);
    c->hp=.6f*c->max_hp;c->combat_stage=0;c->attack=0;c->recover=0;
    Vec3 desired;float speed;assert(beast_step(g,c,.01f,&desired,&speed)&&c->combat_stage==1&&fabsf(c->recover-1.8f)<.001f&&!c->shield);
    c->hp=.25f*c->max_hp;c->recover=0;assert(beast_step(g,c,.01f,&desired,&speed)&&c->combat_stage==2&&fabsf(c->recover-1.8f)<.001f);
    printf("%zu source contact outcomes; %zu authored windup/strike/recover timelines; %u mismatches. Redactor phase transition verified.\n",sizeof impact_cases/sizeof*impact_cases,sizeof source_beast_attacks/sizeof*source_beast_attacks,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
