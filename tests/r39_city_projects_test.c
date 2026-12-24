#include "../Tanuki/world.h"
#include "../Tanuki/city.h"
#include "../Tanuki/chronicle.h"
#include "../Tanuki/village_plan.h"
#include "../Tanuki/reference_terrain.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int active,work,required,builder,count,homes,demand,events;} CityPhase;
#include "fixtures/r39_city_projects.h"
static int events(const Game *g,int t){int n=0;for(int i=0;i<chronicle_count(g,t+2);i++){const ChronicleEvent *e=chronicle_event(g,t+2,i);n+=e&&e->kind==CH_CONSTRUCTION;}return n;}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);
    const BuildingKind roles[]={HOME,SHOP,WORKSHOP,STOREHOUSE,FARM,HALL};
    for(int i=0;i<TOWN_COUNT;i++){
        g->towns[i].population=40;g->towns[i].food=100;g->towns[i].tools=0;g->polity.research[i].wood=g->polity.research[i].stone=0;
        int slot=-1;for(int k=0;k<g->building_count;k++)if(g->buildings[k].town==i&&!g->buildings[k].built&&g->buildings[k].role!=FARM)slot=k;
        assert(slot>=0);Vec3 p=village_world(i,0,65);p.y=terrain_height(t,p.x,p.z);
        Vec3 size=village_blueprint(roles[i],false,10001+i);
        g->city_projects[i]=(CityProject){.building={.pos=p,.town=i,.role=roles[i],.seed=10001+i,.hp=28,.max_hp=28,
            .width=size.x,.length=size.z,.height=size.y,.yaw=village_yaw(i)},.anchor=village_world(i,0,53),
            .slot=slot+1,.district=i+1,.required=roles[i]==HALL?4:2,.active=true};
    }
    unsigned bad=0;
    for(int turn=0;turn<14;turn++){
        g->time=(turn+1)*20.f;city_growth_tick(g);
        for(int i=0;i<TOWN_COUNT;i++){
            CityProject *p=&g->city_projects[i];int homes=0;
            for(int k=0;k<g->building_count;k++)homes+=g->buildings[k].town==i&&g->buildings[k].role==HOME&&g->buildings[k].built&&g->buildings[k].hp>0;
            CityPhase a={p->active,p->active?p->work:0,p->active?p->required:0,
                         p->active&&p->builder?(int)g->creatures[p->builder-1].seed:0,
                         city_district_count(g,i,0),homes,city_demand_kind(g,i),events(g,i)};
            const CityPhase *q=&city_phases[turn][i];
            if(memcmp(&a,q,sizeof a)){
                fprintf(stderr,"turn %d town %d: ",turn+1,i);const int *x=(const int*)&a,*y=(const int*)q;
                for(int j=0;j<8;j++)if(x[j]!=y[j])fprintf(stderr,"field %d=%d/%d ",j,x[j],y[j]);
                fputc('\n',stderr);bad++;
            }
        }
    }
    printf("84 original prepaid city project town-turns (672 values), %u mismatches\n",bad);
    free(g);free(t);reference_terrain_close();return bad?1:0;
}
