#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/life.h"
#include "../Tanuki/community.h"
#include "../Leaf/path.h"
#include "../Leaf/physics.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct {int town,index,activity;float x,z;} Target;
typedef struct {int town;float sx,sz,gx,gz,lx,lz;int count;float points[5][2];} Route;
typedef struct {float x,z,r;float circles[5][3];float rx,rz;} Collision;
#include "fixtures/r39_navigation.h"
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
static bool equal(float a,float b){return fabsf(a-b)<.025f;}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);assert(t->reference_grid);
    unsigned matched=0,bad=0;
    for(unsigned i=0;i<COUNT(targets);i++){
        const Target *a=&targets[i];Creature c=a->index<24?community_resident_profile(g,a->town,a->index):community_source_citizen_profile(g,a->town,6,a->index);
        Vec3 q=resident_reference_local_target(&c,a->activity);bool ok=equal(q.x,a->x)&&equal(q.z,a->z);
        matched+=ok;bad+=!ok;if(!ok&&bad<12)fprintf(stderr,"target town %d index %d activity %d %.4f %.4f/%.4f %.4f\n",a->town,a->index,a->activity,q.x,q.z,a->x,a->z);
    }
    printf("Source scheduled local destinations: %u/%zu.\n",matched,COUNT(targets));matched=0;
    for(unsigned i=0;i<COUNT(routes);i++){
        const Route *a=&routes[i];Vec3 points[5];int count=life_reference_route_local(a->town,V3(a->sx,0,a->sz),V3(a->lx,0,a->lz),points);
        bool ok=count==a->count;for(int k=0;k<count&&ok;k++)ok=equal(points[k].x,a->points[k][0])&&equal(points[k].z,a->points[k][1]);
        matched+=ok;bad+=!ok;if(!ok&&bad<12)fprintf(stderr,"route %u count %d/%d\n",i,count,a->count);
    }
    printf("Source orthogonal world routes: %u/%zu.\n",matched,COUNT(routes));matched=0;
    for(unsigned i=0;i<COUNT(collisions);i++){
        const Collision *a=&collisions[i];Vec3 q=leaf_resolve_circles(V3(a->x,0,a->z),a->r,&a->circles[0][0],5);
        bool ok=fabsf(q.x-a->rx)<.0001f&&fabsf(q.z-a->rz)<.0001f;
        matched+=ok;bad+=!ok;if(!ok&&bad<12)fprintf(stderr,"collision %u %.4f %.4f / %.4f %.4f\n",i,q.x,q.z,a->rx,a->rz);
    }
    printf("Source sequential disc collision: %u/%zu.\n",matched,COUNT(collisions));
    /* Cached source route reuses the next waypoint, consumes it at arrival,
       rebuilds when the destination changes, and persists after saving. */
    int k=0;while(k<g->creature_count&&!life_record(g,&g->creatures[k]))k++;assert(k<g->creature_count);
    Creature *c=&g->creatures[k];Vec3 goal=V3(c->body.pos.x+40,0,c->body.pos.z+50);
    Vec3 q=life_reference_waypoint(g,c,goal,1),again=life_reference_waypoint(g,c,goal,1);
    ResidentRoute *r=life_reference_route_state(g,c);assert(r&&r->ready&&r->count&&xzdist(q,again)<.001f);
    if(r->next+1<r->count){unsigned old=r->next;c->body.pos=q;life_reference_waypoint(g,c,goal,1);assert(r->next>old);}
    uint32_t id=r->life_id;uint8_t next=r->next;
    assert(game_save(g,"build/r39-navigation.dat")&&game_load(g,t,"build/r39-navigation.dat"));
    r=life_reference_route_state(g,&g->creatures[k]);assert(r&&r->ready&&r->life_id==id&&r->next==next);
    assert(life_reference_delta(15,false,.11f,.016f,571,true)==0);
    assert(fabsf(life_reference_delta(15,false,.12f,.016f,571,true)-.12f)<.00001f);
    assert(fabsf(life_reference_delta(60,true,.4f,.016f,571,true)-.016f)<.00001f);
    assert(fabsf(life_reference_delta(100,false,2,.016f,571,true)-1.2f)<.00001f);
    puts("Route cache, persisted cursor and mobile significance cadence passed.");
    /* Exercise the integrated resident path inside the ordinary game loop. */
    g->time=40;Creature *walker=&g->creatures[k];walker->body.pos=V3(0,terrain_height(t,0,0),0);
    walker->body.velocity=V3(0,0,0);walker->body.grounded=true;
    g->resident_routes[k]=(ResidentRoute){0};g->hero.body.pos=V3(8,terrain_height(t,8,0),0);
    Vec3 before=walker->body.pos;
    for(int i=0;i<45;i++)game_step(g,(MoveInput){0},1.f/60.f);
    assert(life_record(g,walker)&&xzdist(before,walker->body.pos)>.1f);
    printf("Integrated resident movement smoke: %.2f m in 45 fixed steps.\n",xzdist(before,walker->body.pos));
    remove("build/r39-navigation.dat");free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
