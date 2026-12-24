#include "../Tanuki/world.h"
#include "../Tanuki/roads.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/community.h"
#include "../Tanuki/chronicle.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {float x,z,rise;} Sample;
typedef struct {int wood,stone,tools,straw,active,work,required,builder,count,straw_roads,stone_roads,culture_roads;CivicRoad project,latest;Sample samples[4];} RoadPhase;
#include "fixtures/r39_roads.h"
static bool road_matches(const CivicRoad *a,const CivicRoad *b){
    return a->stage==b->stage&&fabsf(a->ax-b->ax)<.025f&&fabsf(a->az-b->az)<.025f&&
        fabsf(a->bx-b->bx)<.025f&&fabsf(a->bz-b->bz)<.025f&&fabsf(a->half-b->half)<.001f;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);unsigned bad=0;unsigned long long local_candidates=0,full_candidates=0;
    for(int i=0;i<TOWN_COUNT;i++){g->polity.research[i].wood=g->polity.research[i].stone=200;g->towns[i].tools=60;}
    for(int turn=1;turn<=48;turn++){
        g->time=20.f*turn;
        for(int i=0;i<TOWN_COUNT;i++){
            Town *v=&g->towns[i];v->population=turn<10?6:turn<19?10:24;v->turns=turn;
            g->civic_status[i]=turn==8?CIVIC_SHORTAGE:CIVIC_STABLE;
            if(turn==19)for(int k=0;k<g->building_count;k++)if(g->buildings[k].town==i&&g->buildings[k].role==HALL)g->buildings[k].built=true;
        }
        civic_roads_tick(g);
        if(turn==24){
            assert(game_save(g,"build/r39-roads.dat")&&game_load(g,t,"build/r39-roads.dat"));
            assert(t->road_height_index.valid);
        }
        for(int i=0;i<TOWN_COUNT;i++){
            const CivicRoadPlan *p=&g->civic_roads[i];const TownResearch *r=&g->polity.research[i];const RoadPhase *q=&road_phases[turn-1][i];
            int stages[4]={0};for(int k=0;k<p->count;k++)stages[p->built[k].stage]++;
            CivicRoad latest=p->count?p->built[p->count-1]:(CivicRoad){0};
            RoadPhase a={r->wood,r->stone,g->towns[i].tools,p->straw,p->active,p->active?p->work:0,p->active?p->required:0,
                p->active?(int)g->creatures[p->builder-1].seed:0,p->count,stages[1],stages[2],stages[3],p->active?p->project:(CivicRoad){0},latest};
            if(memcmp(&a,q,12*sizeof(int))||!road_matches(&a.project,&q->project)||!road_matches(&a.latest,&q->latest)){
                if(bad<30){
                    fprintf(stderr,"turn %d town %d: ",turn,i);const int *x=(const int*)&a,*y=(const int*)q;
                    for(int k=0;k<12;k++)if(x[k]!=y[k])fprintf(stderr,"field %d=%d/%d ",k,x[k],y[k]);
                    if(!road_matches(&a.project,&q->project))fprintf(stderr,"project (%.2f %.2f)->(%.2f %.2f) stage %d vs (%.2f %.2f)->(%.2f %.2f) stage %d ",a.project.ax,a.project.az,a.project.bx,a.project.bz,a.project.stage,q->project.ax,q->project.az,q->project.bx,q->project.bz,q->project.stage);
                    if(!road_matches(&a.latest,&q->latest))fprintf(stderr,"latest differs ");
                    fputc('\n',stderr);
                }
                bad++;
            }
            for(int j=0;j<4;j++){
                const Sample *s=&q->samples[j];
                float indexed=civic_road_rise(t,s->x,s->z);
                int cx=(int)floorf((s->x+1800.f)/24.f),cz=(int)floorf((s->z+1800.f)/24.f);
                if(t->road_height_index.valid&&cx>=0&&cx<ROAD_GRID_DIM&&cz>=0&&cz<ROAD_GRID_DIM){
                    for(uint16_t l=t->road_height_index.heads[cz*ROAD_GRID_DIM+cx];l;l=t->road_height_index.links[l-1].next)local_candidates++;
                    for(int k=0;k<TOWN_COUNT;k++)full_candidates+=t->road_count[k];
                }
                bool valid=t->road_height_index.valid;t->road_height_index.valid=false;
                float linear=civic_road_rise(t,s->x,s->z);t->road_height_index.valid=valid;
                if(fabsf(indexed-s->rise)>.0001f||fabsf(indexed-linear)>.000001f){
                    if(bad<30)fprintf(stderr,"road sample turn %d town %d at %.4f %.4f: got %.8f, source %.8f, linear %.8f\n",turn,i,s->x,s->z,indexed,s->rise,linear);
                    bad++;
                }
            }
        }
    }
    printf("288 controlled road town-turns and 1152 height samples, %u mismatches\n",bad);
    assert(local_candidates<full_candidates);
    printf("Indexed candidates %llu vs full exact scan %llu (not FPS)\n",local_candidates,full_candidates);
    for(int town=0;town<TOWN_COUNT;town++){
        int milestones=0;
        for(int i=0;i<chronicle_count(g,town+2);i++){
            const ChronicleEvent *e=chronicle_event(g,town+2,i);
            milestones+=e&&e->kind==CH_CONSTRUCTION&&e->landmark;
        }
        assert(milestones==g->towns[town].road_level);
    }
    remove("build/r39-roads.dat");
    free(g);free(t);reference_terrain_close();return bad?1:0;
}
