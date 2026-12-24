#include "../Tanuki/railway.h"
#include "../Tanuki/reference_terrain.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct{unsigned seed;int route;float length,clock,offset,x,y,z,yaw;} RailCase;
typedef struct{int from,to,creative,scenario,ok,coins;float delta,x,y,z;} RailTicketCase;
#include "fixtures/r39_railway.h"
static const int towns[]={1,2,4};
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);Railway *r=calloc(1,sizeof *r);assert(g&&t&&r);
    unsigned seed=~0u,poses=0,tickets=0;
    float max_pos=0,max_angle=0,max_length=0;
    for(size_t j=0;j<sizeof rail_cases/sizeof *rail_cases;j++){
        const RailCase *q=rail_cases+j;
        if(seed!=q->seed){seed=q->seed;assert(terrain_generate(t,seed));railway_generate(r,t);assert(r->routes[0].source);}
        const RailRoute *route=&r->routes[q->route];
        RailTrainPose got=railway_train_pose(route,q->clock,q->offset);
        float err=vlen(vsub(got.pos,V3(q->x,q->y,q->z))),dyaw=fabsf(remainderf(got.yaw-q->yaw,LEAF_TAU)),len=fabsf(route->rail.length-q->length);
        max_pos=fmaxf(max_pos,err);max_angle=fmaxf(max_angle,dyaw);max_length=fmaxf(max_length,len);
        if(err>.06f||dyaw>.005f||len>.02f){fprintf(stderr,"seed %u line %d t %.4f offset %.2f: expected %.4f %.4f %.4f yaw %.4f len %.5f, got %.4f %.4f %.4f yaw %.4f len %.5f; error %.4f\n",seed,q->route,q->clock,q->offset,q->x,q->y,q->z,q->yaw,q->length,got.pos.x,got.pos.y,got.pos.z,got.yaw,route->rail.length,err);return 1;}poses++;
    }
    game_init(g,t,0,TANUKI,STORY);
    for(size_t j=0;j<sizeof ticket_cases/sizeof *ticket_cases;j++){
        const RailTicketCase *q=ticket_cases+j;int from=towns[q->from],to=towns[q->to];
        g->mode=q->creative?SANDBOX:STORY;g->hero.coins=q->scenario==6?4:20;
        g->towns[from].trust=q->scenario==1?-1:10;g->towns[to].trust=q->scenario==2?-1:10;
        g->towns[from].suspicion=q->scenario==3?25:0;g->towns[to].suspicion=q->scenario==4?25:0;
        g->towns[to].destroyed=q->scenario==5;g->towns[to].population=30;
        /* Source does not demand upgraded roads or open military borders. */
        g->towns[from].road_level=g->towns[to].road_level=0;g->border_war[from][to]=1;
        g->hero.body.pos=V3(10,1,20);g->hero.body.velocity=V3(4,6,2);g->hero.body.mass=3;g->hero.body.gravity_scale=.4f;g->hero_drive.ready=true;g->time=1;
        bool got=railway_ride(g,q->from,q->to);
        if(got!=q->ok||g->hero.coins!=q->coins||fabsf(g->time-1-q->delta)>.01f){fprintf(stderr,"ticket %d ->%d creative %d scenario %d: expected %d / %d mon, got %d / %d mon\n",q->from,q->to,q->creative,q->scenario,q->ok,q->coins,got,g->hero.coins);return 1;}
        if(got){assert(vlen(vsub(g->hero.body.pos,V3(q->x,q->y,q->z)))<.055f);assert(g->hero.body.grounded&&!g->hero_drive.ready&&vlen(g->hero.body.velocity)==0&&g->hero.body.mass==1&&g->hero.body.gravity_scale==1);}
        else assert(g->hero.body.pos.x==10&&g->hero.body.mass==3);
        g->towns[to].destroyed=false;tickets++;
    }
    g->mode=STORY;g->hero.body.pos=vadd(rail_stations[0].pos,V3(0,0,7.9f));assert(railway_near_station(g,6)==0);
    g->hero.body.pos=vadd(rail_stations[0].pos,V3(0,0,8.3f));assert(railway_near_station(g,6)==-1);
    g->hero.body.pos=rail_stations[0].pos;g->ring_started=1;g->ring_cleared=0;assert(railway_near_station(g,6)==-1);
    railway_generate(r,t);assert(railway_available(g,0)&&railway_available(g,1));
    assert(railway_clearance(r,g,320,169.25f,1)&&!railway_clearance(r,g,1000,1000,1));
    printf("%u original train poses and %u source ticket outcomes; maximum position error %.5fm, angle %.6f rad, route length %.5fm.\n",poses,tickets,max_pos,max_angle,max_length);
    free(r);free(g);free(t);reference_terrain_close();
}
