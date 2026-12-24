#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/deeds.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct{uint16_t shrines;uint8_t flags;} SourceRingGate;
typedef struct{uint8_t ring,wave;Species species;float x,z;} SourceRingSpawn;
typedef struct{uint16_t requires,fuel;float reach;} SourceShrineMeta;
#include "../Tanuki/r39_shrines.h"
typedef struct{int shrines,flags,open;} RingGateCase;
typedef struct{int solved,praise;} ShrineTurn;
#include "fixtures/r39_shrines.h"
static void reset(Game *g,Terrain *t){game_init(g,t,0,TANUKI,STORY);}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    reset(g,t);unsigned bad=0,spawns=0,waves=0;
    for(unsigned n=0;n<sizeof ring_gate_cases/sizeof *ring_gate_cases;n++){
        const RingGateCase *q=ring_gate_cases+n;
        g->shrine_solved=q->shrines;g->source_story_flags=q->flags&3;g->deeds.won=(q->flags&4)!=0;
        uint16_t open=0;for(int k=0;k<INK_RING_COUNT;k++)if(landmarks_source_ring_open(g,k))open|=1u<<k;
        bad+=open!=q->open;
    }
    reset(g,t);int praise=g->deeds.praise,coins=g->hero.coins,xp=g->hero.xp;
    for(unsigned n=0;n<sizeof shrine_turns/sizeof *shrine_turns;n++){
        if(n==1){
            Vec3 plinth={0};for(int k=0;k<g->object_count;k++)if(g->objects[k].role==SHRINE_PLINTH){plinth=g->objects[k].body.pos;break;}
            for(int k=0;k<g->object_count;k++){
                WorldObject *o=g->objects+k;if(!o->shrine||o->role==SHRINE_PLINTH)continue;
                if(o->kind==OBJECT_LANTERN)o->radiance=1;
                if(o->kind==OBJECT_SPROUT)o->growth=1;
                if(o->kind==OBJECT_STONE)o->body.pos=plinth;
            }
            for(int k=0;k<g->creature_count;k++)if(g->creatures[k].shrine)g->creatures[k].harmony=1;
        }
        landmarks_source_shrine_step(g);
        if(g->shrine_solved!=shrine_turns[n].solved||g->deeds.praise-praise!=shrine_turns[n].praise){
            fprintf(stderr,"Shrine turn %u masks %u/%d praise %d/%d\n",n,g->shrine_solved,shrine_turns[n].solved,g->deeds.praise-praise,shrine_turns[n].praise);bad++;
        }
    }
    assert(g->hero.coins==coins&&g->hero.xp==xp);
    g->hero.body.pos=V3(5,0,3);assert(landmarks_bunbuku_interact(g)&&landmarks_bunbuku_drum(g)&&!landmarks_bunbuku_drum(g));
    for(int ring=0;ring<INK_RING_COUNT;ring++){
        reset(g,t);g->shrine_solved=255;g->source_story_flags=3;g->deeds.won=true;g->hero.rank=5;
        /* Disable earlier overlapping arenas to isolate each authored ring. */
        g->ring_cleared=0xffffu&~(1u<<ring);
        const InkRingDef *r=ink_rings+ring;g->time=10;
        g->hero.body.pos=V3(r->x+.8f*r->radius,0,r->z);landmarks_tick(g);assert(!(g->ring_started&(1u<<ring)));
        g->hero.body.pos=V3(r->x,0,r->z);landmarks_tick(g);
        for(int wave=1;wave<=r->wave_count;wave++){
            assert(g->ring_wave[ring]==wave);waves++;
            unsigned expected=0,matched=0,actual=0;
            for(int j=0;j<g->creature_count;j++)if(g->creatures[j].alive&&g->creatures[j].hostile&&g->creatures[j].shrine==32+ring)actual++;
            for(unsigned j=0;j<sizeof source_ring_spawns/sizeof *source_ring_spawns;j++){
                const SourceRingSpawn *s=source_ring_spawns+j;if(s->ring!=ring||s->wave!=wave)continue;expected++;
                for(int k=0;k<g->creature_count;k++){
                    Creature *c=g->creatures+k;if(c->alive&&c->hostile&&c->shrine==32+ring&&c->species==s->species&&xzdist(c->body.pos,V3(s->x,0,s->z))<.0002f){matched++;break;}
                }
            }
            if(expected!=actual||matched!=expected){fprintf(stderr,"ring %d wave %d actual %u expected %u matched %u\n",ring,wave,actual,expected,matched);bad++;}
            spawns+=matched;
            g->hero.body.pos=V3(r->x+r->radius+5,0,r->z);landmarks_ring_clamp(g);
            assert(fabsf(xzdist(g->hero.body.pos,V3(r->x,0,r->z))-(r->radius-.8f))<.001f);
            for(int k=0;k<g->creature_count;k++)if(g->creatures[k].shrine==32+ring&&g->creatures[k].hostile)g->creatures[k].alive=false;
            landmarks_tick(g);
            if(ring==0&&wave==1){assert(game_save(g,"build/r39-ring-lull.dat")&&game_load(g,t,"build/r39-ring-lull.dat"));remove("build/r39-ring-lull.dat");assert(g->source_ring_lull_mask&1);}
            g->time+=1.39f;landmarks_tick(g);assert(g->ring_wave[ring]==wave&&!(g->ring_cleared&(1u<<ring)));
            g->time+=.02f;landmarks_tick(g);
        }
        assert(g->ring_cleared&(1u<<ring));
    }
    reset(g,t);g->source_story_flags=1;g->hero.body.pos=V3(16,0,-20);landmarks_tick(g);assert(g->ring_started&1);
    landmarks_ring_reset(g);assert(!g->ring_started&&!g->ring_wave[0]);
    printf("%zu source gate states; seven simultaneous shrine snapshots; %u waves and %u exact authored spawns, %u mismatches. Lulls, boundary and reset passed.\n",sizeof ring_gate_cases/sizeof *ring_gate_cases,waves,spawns,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
