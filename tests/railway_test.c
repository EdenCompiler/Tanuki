#include "../Tanuki/railway.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);Railway *r=calloc(1,sizeof *r);assert(g&&t&&r);
    game_init(g,t,12345678,TANUKI,STORY);
    for(int i=0;i<TOWN_COUNT;i++){g->towns[i].road_level=2;g->towns[i].trust=10;}
    railway_generate(r,t);float maxgrade=0,biggest=0;Vec3 bridge={0};
    for(int k=0;k<2;k++){
        const ArcPath *p=&r->routes[k].rail;
        for(int i=1;i<p->count;i++){
            Vec3 a=p->points[i-1],b=p->points[i];
            float grade=fabsf(b.y-a.y)/fmaxf(.001f,xzdist(a,b));
            maxgrade=fmaxf(maxgrade,grade);assert(grade<.121f);
            float h=b.y-terrain_height(t,b.x,b.z);assert(h>=.20f);
            if(h>biggest){biggest=h;bridge=b;}
        }
    }
    assert(fabsf(r->routes[0].rail.points[1023].y-r->routes[1].rail.points[0].y)<.001f);
    RailTrainPose a=railway_train_pose(&r->routes[0],1,0),b=railway_train_pose(&r->routes[0],6,0),c=railway_train_pose(&r->routes[0],8,0);
    assert(a.stopped&&b.stopped&&!c.stopped&&xzdist(a.pos,b.pos)<.001f&&xzdist(a.pos,c.pos)>10);
    RailTrainPose car=railway_train_pose(&r->routes[0],8,4.8f);assert(xzdist(c.pos,car.pos)>4);
    float deck;assert(biggest>1&&railway_surface(r,g,bridge,&deck));
    Body body={.pos=V3(bridge.x,deck-.02f,bridge.z),.velocity=V3(0,-1,0)};
    assert(railway_resolve(g,&body,V3(bridge.x,deck+.2f,bridge.z))&&body.grounded&&fabsf(body.pos.y-deck)<.01f);
    body.pos.y=terrain_height(t,bridge.x,bridge.z);Vec3 below=body.pos;
    assert(!railway_resolve(g,&body,below));
    g->hero.coins=20;g->towns[2].trust=-1;assert(!railway_ride(g,0,1)&&g->hero.coins==20);
    g->towns[2].trust=10;g->border_war[1][2]=1;assert(!railway_ride(g,0,1));g->border_war[1][2]=0;
    float clock=g->time;assert(railway_ride(g,0,1)&&g->hero.coins==15&&g->time==clock+24);
    Vec3 p=g->hero.body.pos;for(int k=0;k<20;k++)game_step(g,(MoveInput){0},1.f/30);
    assert(fabsf(g->hero.body.pos.y-p.y)<.05f&&g->hero.body.grounded);
    printf("Railways: maximum grade %.3f, %.2fm viaduct, shared junction, 7-second dwell, linked cars, deck support, trusted ticket and arrival verified.\n",maxgrade,biggest);
    free(r);free(t);free(g);return 0;
}
