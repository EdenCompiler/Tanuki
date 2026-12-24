#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/city.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct {int town,district;uint32_t seed;BuildingKind role;int cottage,found;float radius,x,z,yaw,ax,az;} CitySearch;
#include "fixtures/r39_city_lots.h"
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);assert(t->reference_grid);
    unsigned matched=0,bad=0,available=0;
    for(unsigned i=0;i<COUNT(cases);i++){
        const CitySearch *a=&cases[i];Building b={0};Vec3 anchor={0};
        bool found=city_reference_search(g,a->town,a->district,a->seed,&b,&anchor);
        bool ok=found==a->found&&(!found||(b.role==a->role&&b.source_cottage==a->cottage&&fabsf(city_reference_lot_radius(&b)-a->radius)<.001f&&
            fabsf(b.pos.x-a->x)<.03f&&fabsf(b.pos.z-a->z)<.03f&&fabsf(b.yaw-a->yaw)<.001f&&fabsf(anchor.x-a->ax)<.03f&&fabsf(anchor.z-a->az)<.03f));
        matched+=ok;bad+=!ok;available+=found;
        if(!ok&&bad<16)fprintf(stderr,"case %u town %d d %d found %d/%d r %.3f/%.3f lot %.3f %.3f / %.3f %.3f anchor %.3f %.3f/%.3f %.3f\n",
            i,a->town,a->district,found,a->found,city_reference_lot_radius(&b),a->radius,b.pos.x,b.pos.z,a->x,a->z,anchor.x,anchor.z,a->ax,a->az);
    }
    printf("Original city frontage search: %u/%zu, %u legal lots.\n",matched,COUNT(cases),available);
    unsigned growth=0,finished=0;
    for(unsigned i=0;i<COUNT(growth_cases);i++){
        const CitySearch *a=&growth_cases[i];Building b={0};Vec3 anchor={0};
        bool found=city_reference_search(g,a->town,a->district,a->seed,&b,&anchor);
        bool ok=found==a->found&&(!found||(b.role==a->role&&b.source_cottage==a->cottage&&
            fabsf(b.pos.x-a->x)<.03f&&fabsf(b.pos.z-a->z)<.03f&&fabsf(b.yaw-a->yaw)<.001f&&fabsf(anchor.x-a->ax)<.03f&&fabsf(anchor.z-a->az)<.03f));
        growth+=ok;bad+=!ok;
        if(!ok&&bad<16)fprintf(stderr,"growth %u lot %.3f %.3f vs %.3f %.3f\n",i,b.pos.x,b.pos.z,a->x,a->z);
        if(found){
            int slot=-1;for(int j=g->building_count-1;j>=0;j--)if(g->buildings[j].town==a->town&&!g->buildings[j].built&&!g->city_lots[j].assigned){slot=j;break;}
            assert(slot>=0);b.built=true;g->buildings[slot]=b;g->city_lots[slot]=(CityLot){anchor,a->district,true};finished++;
        }
    }
    printf("Sequential source city construction frontages: %u/%zu, %u completed extensions.\n",growth,COUNT(growth_cases),finished);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
