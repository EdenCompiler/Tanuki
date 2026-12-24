#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/roads.h"
#include "../Tanuki/room_plan.h"
#include "../Tanuki/village_plan.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{int town,age,pop,built,endpop,food,wood,stone,tools;} ConstructionTurn;
#include "fixtures/r39_construction.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);
    unsigned failures=0,built=0,props=0,rooms=0;size_t count;
    const SourceCivicPlot *plots=civic_source_plots(&count);
    for(size_t i=0;i<sizeof construction_turns/sizeof *construction_turns;i++){
        const ConstructionTurn *q=construction_turns+i;Town *v=&g->towns[q->town];TownResearch *r=&g->polity.research[q->town];
        v->turns=q->age;v->population=q->pop;v->food=100;v->tools=50;v->hunger=0;r->wood=r->stone=100;
        uint16_t actual=game_civic_growth_step(g,q->town);
        if(actual!=q->built||v->population!=q->endpop||v->food!=q->food||r->wood!=q->wood||r->stone!=q->stone||v->tools!=q->tools){
            fprintf(stderr,"town %d age %d built %u/%d pop %d/%d food %d/%d wood %d/%d stone %d/%d tools %d/%d\n",
            q->town,q->age,actual,q->built,v->population,q->endpop,v->food,q->food,r->wood,q->wood,r->stone,q->stone,v->tools,q->tools);failures++;
        }
        if(actual){
            const SourceCivicPlot *p=NULL;for(size_t j=0;j<count;j++)if(plots[j].id==actual)p=plots+j;
            assert(p&&civic_source_plot_built(g,p));built++;
            if(p->bit<32)props++;
            else{
                int found=-1;for(int k=0;k<g->building_count;k++)if(civic_source_building_id(g,k)==actual&&g->buildings[k].built){found=k;break;}
                if(found<0){failures++;continue;}
                const Building *b=g->buildings+found;Vec3 raw=room_blueprint(b);
                assert(xzdist(b->pos,V3(p->x,0,p->z))<.001f&&fabsf(b->yaw-p->yaw)<.001f);
                assert(fabsf(b->width-raw.x*p->sx)<.001f&&fabsf(b->height-raw.y*p->sy)<.001f&&fabsf(b->length-raw.z*p->sz)<.001f);
                rooms++;
            }
        }
        if(i==119){
            uint32_t mask[TOWN_COUNT];memcpy(mask,g->civic_plot_mask,sizeof mask);
            assert(game_save(g,"build/r39-construction.dat")&&game_load(g,t,"build/r39-construction.dat"));
            assert(!memcmp(mask,g->civic_plot_mask,sizeof mask));remove("build/r39-construction.dat");
        }
    }
    printf("%zu authored plots; %zu growth cases; %u completions (%u buildings, %u independent props), %u mismatches.\n",count,sizeof construction_turns/sizeof *construction_turns,built,rooms,props,failures);
    /* Verify completed street structures really produce cached world geometry
       and that planned structures do not materialize at game start. */
    Mesh mesh={0};village_streetscape(&mesh,g,0,town_defs[0].pos,150);
    size_t mature=mesh.count;mesh_free(&mesh);
    game_init(g,t,0,TANUKI,STORY);
    village_streetscape(&mesh,g,0,town_defs[0].pos,150);
    assert(mature>mesh.count);mesh_free(&mesh);
    /* Load an old v46 save and preserve its prior first stall and bench. */
    g->civic_stalls[0]=1;g->civic_workbenches[1]=1;
    struct {char magic[8];uint32_t version,seed,size;} h={{'T','A','N','U','K','I','C',0},46,0,(uint32_t)offsetof(Game,civic_plot_mask)};
    FILE *f=fopen("build/r39-construction-v46.dat","wb");assert(f);
    assert(fwrite(&h,sizeof h,1,f)==1&&fwrite(g,h.size,1,f)==1&&fclose(f)==0);
    assert(game_load(g,t,"build/r39-construction-v46.dat"));
    assert((g->civic_plot_mask[0]&1u)&&(g->civic_plot_mask[1]&(1u<<27)));
    remove("build/r39-construction-v46.dat");
    printf("Completed streetscape geometry and v46 save migration passed.\n");
    free(g);free(t);reference_scenery_close();reference_terrain_close();return failures?1:0;
}
