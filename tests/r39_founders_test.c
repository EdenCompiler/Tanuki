#include "../Tanuki/world.h"
#include "../Tanuki/community.h"
#include "../Tanuki/life.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {unsigned id,seed;Species species;Job job;bool handborn;int temper;const char *name,*role;float x,z,speed,social;int cycle[24];} FounderProfile;
typedef struct {uint32_t seed;float x,z,yaw;} House;
typedef struct {float x,z;} Point;
typedef struct {House homes[2];bool farm;Point field,hall;} FounderPlots;
#include "fixtures/r39_founders.h"
static bool point(Vec3 p,float x,float z){return fabsf(p.x-x)<.025f&&fabsf(p.z-z)<.025f;}
static bool profile(const Game *g,const Creature *c,const FounderProfile *p){
    return c->seed==p->seed&&c->species==p->species&&c->job==p->job&&
           c->handborn==p->handborn&&c->temperament==p->temper&&
           !strcmp(resident_name(c),p->name)&&!strcmp(resident_job(c),p->role)&&
           point(c->body.pos,p->x,p->z)&&fabsf(resident_walk_speed(g,c)-p->speed)<.0001f&&
           fabsf(resident_culture_sociability(c)-p->social)<.0001f;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    const unsigned seeds[]={0,12345678,87543210,99999999};unsigned fail=0;
    for(unsigned n=0;n<sizeof seeds/sizeof *seeds;n++){
        game_init(g,t,seeds[n],TANUKI,STORY);
        unsigned match=0,cycles=0,founders=0,expected=0,homes=0,fields=0,halls=0;
        for(int town=0;town<TOWN_COUNT;town++){
            const FounderPlots *q=&plots[town];expected+=g->towns[town].population;
            int active_homes=0,active_fields=0,home_matches=0,field_matches=0,hall_matches=0;
            for(int i=0;i<g->building_count;i++){
                Building *b=&g->buildings[i];if(b->town!=town)continue;
                if(b->role==HOME&&b->built){
                    active_homes++;
                    for(int j=0;j<2;j++)if(b->seed==q->homes[j].seed&&point(b->pos,q->homes[j].x,q->homes[j].z)&&fabsf(b->yaw-q->homes[j].yaw)<.001f)home_matches++;
                }
                if(b->role==FARM&&b->built){active_fields++;if(q->farm&&point(b->pos,q->field.x,q->field.z))field_matches++;}
                if(b->role==HALL&&!b->built&&point(b->pos,q->hall.x,q->hall.z))hall_matches++;
            }
            if(active_homes==2)homes+=home_matches;
            if(active_fields==(int)q->farm)fields+=field_matches;
            halls+=hall_matches;
            for(int i=0;i<g->creature_count;i++){
                Creature *c=&g->creatures[i];if(!c->alive||!c->citizen||c->town!=town)continue;
                const FounderProfile *p=&profiles[town][c->role];const ResidentLife *l=life_record(g,c);
                Household *h=&g->households[i];int home_index=c->role/4;
                if(profile(g,c,p)&&l&&l->savings==2&&l->retire_day==(unsigned)(65+(c->role*13)%45)&&
                   h->home&&g->buildings[h->home-1].seed==q->homes[home_index].seed)founders++;
                else fprintf(stderr,"active founder mismatch town %d role %d name %s home %u\n",town,c->role,resident_name(c),h->home);
            }
            /* The full 24-role source roster is generated on demand, not live
               in the actor pool. Schedule testing uses a scratch actor slot. */
            for(int role=0;role<24;role++){
                const FounderProfile *p=&profiles[town][role];
                int k=g->creature_count++;Creature *c=&g->creatures[k];
                *c=community_resident_profile(g,town,role);
                if(profile(g,c,p))match++;
                else fprintf(stderr,"profile mismatch %d/%d: %s vs %s, species %d/%d, job %d/%d, seed %u/%u, pos %.3f %.3f vs %.3f %.3f, speed %.5f/%.5f\n",
                    town,role,resident_name(c),p->name,c->species,p->species,c->job,p->job,c->seed,p->seed,c->body.pos.x,c->body.pos.z,p->x,p->z,resident_walk_speed(g,c),p->speed);
                for(int time=0;time<24;time++){g->time=time*5.f;if(resident_schedule_kind(g,c)==p->cycle[time])cycles++;}
                g->time=0;memset(c,0,sizeof *c);g->creature_count--;
            }
        }
        printf("seed %u: named profiles %u/144, daily activity samples %u/3456, founders and homes %u/%u, buildings %u/12, fields %u/3, planned halls %u/6\n",seeds[n],match,cycles,founders,expected,homes,fields,halls);
        fail+=match!=144||cycles!=3456||founders!=expected||homes!=12||fields!=3||halls!=6;
        game_economy(g);
        for(int i=0;i<TOWN_COUNT;i++)if(g->towns[i].destroyed){fprintf(stderr,"planned hall caused village %d to disband\n",i);fail++;}
    }
    assert(game_save(g,"build/r39-founders-save.dat")&&game_load(g,t,"build/r39-founders-save.dat"));
    remove("build/r39-founders-save.dat");free(g);free(t);reference_scenery_close();reference_terrain_close();return fail?1:0;
}
