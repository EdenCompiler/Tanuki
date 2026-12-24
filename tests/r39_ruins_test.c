#include "../Tanuki/world.h"
#include "../Tanuki/gear.h"
#include "../Tanuki/dungeons.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct{uint8_t ruin,gate;float x,z,r;} SourceRuinCircle;
typedef struct{uint8_t ruin,boss;Species species;float x,z,hp,radius;} SourceRuinFoe;
#include "../Tanuki/r39_ruins.h"
typedef struct{int id,action;float x,z;int phase,secret,foes,mon,praise,rice,pots,ink,shard,paper,stone,xp;} RuinCase;
typedef struct{int id,locked;float x,z,rx,rz;} RuinCollisionCase;
#include "fixtures/r39_ruins.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    int last=-1;unsigned bad=0,spawns=0;
    for(unsigned i=0;i<sizeof ruin_cases/sizeof *ruin_cases;i++){
        const RuinCase *q=ruin_cases+i;if(last!=q->id){last=q->id;game_init(g,t,0,TANUKI,STORY);}
        g->hero.body.pos=vadd(ruin_defs[last].pos,V3(q->x,0,q->z));
        int prior=dungeon_phase(g,last);
        if(q->action==0)dungeon_tick(g);
        else if(q->action==1)dungeon_interact(g);
        else for(int j=0;j<g->creature_count;j++)if(g->creatures[j].town==-20-last)g->creatures[j].alive=false;
        int foes=0;for(int j=0;j<g->creature_count;j++)foes+=g->creatures[j].alive&&g->creatures[j].town==-20-last;
        if(dungeon_phase(g,last)!=q->phase||dungeon_secret_found(g,last)!=q->secret||foes!=q->foes||g->hero.coins!=q->mon||
           g->deeds.praise!=q->praise||g->hero.rice!=q->rice||g->hero.pots!=q->pots||g->hero.max_ink!=q->ink||
           g->hero.materials[INK_SHARD]!=q->shard||g->hero.materials[FOLDED_PAPER]!=q->paper||g->hero.materials[RUNE_STONE]!=q->stone||g->hero.gear_xp!=q->xp){
            fprintf(stderr,"row %u ruin %d phase %d/%d foes %d/%d mon %d/%d praise %d/%d materials %d/%d %d/%d %d/%d xp %d/%d\n",i,last,dungeon_phase(g,last),q->phase,foes,q->foes,g->hero.coins,q->mon,g->deeds.praise,q->praise,g->hero.materials[INK_SHARD],q->shard,g->hero.materials[FOLDED_PAPER],q->paper,g->hero.materials[RUNE_STONE],q->stone,g->hero.gear_xp,q->xp);bad++;}
        if(prior!=q->phase&&(q->phase==RUIN_GUARDS||q->phase==RUIN_BOSS)){
            for(unsigned j=0;j<sizeof source_ruin_foes/sizeof *source_ruin_foes;j++){
                const SourceRuinFoe *f=source_ruin_foes+j;if(f->ruin!=last||f->boss!=(q->phase==RUIN_BOSS))continue;
                bool found=false;for(int k=0;k<g->creature_count;k++){
                    const Creature *c=g->creatures+k;if(c->alive&&c->town==-20-last&&c->species==f->species&&xzdist(c->body.pos,V3(f->x,0,f->z))<.001f&&fabsf(c->hp-3*f->hp)<.001f&&fabsf(c->body.radius-f->radius)<.001f)found=true;
                }spawns+=found;bad+=!found;
            }
        }
        if(q->phase==RUIN_READY){assert(game_save(g,"build/r39-ruins.dat")&&game_load(g,t,"build/r39-ruins.dat"));remove("build/r39-ruins.dat");}
    }
    unsigned collisions=0;
    for(unsigned i=0;i<sizeof ruin_collisions/sizeof *ruin_collisions;i++){
        const RuinCollisionCase *q=ruin_collisions+i;
        Vec3 p=dungeon_source_resolve(q->id,q->locked,V3(q->x,0,q->z),.5f);
        bool ok=xzdist(p,V3(q->rx,0,q->rz))<.0005f;collisions+=ok;bad+=!ok;
        if(!ok)fprintf(stderr,"collision %u %.5f %.5f / %.5f %.5f\n",i,p.x,p.z,q->rx,q->rz);
    }
    printf("%zu source ruin transitions, %u authored guardian spawns, %u/%zu exact circle resolutions, %u mismatches.\n",sizeof ruin_cases/sizeof *ruin_cases,spawns,collisions,sizeof ruin_collisions/sizeof *ruin_collisions,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
