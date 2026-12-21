#include "../Tanuki/resident_mind.h"
#include "../Tanuki/life.h"
#include "../Tanuki/community.h"
#include "../Tanuki/room_plan.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static Vec3 floor_at(Game *g,float x,float z){return V3(x,terrain_height(g->terrain,x,z),z);}
int main(void){
 Game *g=calloc(1,sizeof *g);Terrain*t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,12345678,TANUKI,SANDBOX);
 int citizen[4],n=0;for(int i=0;i<g->creature_count&&n<4;i++)if(g->creatures[i].town==0&&life_record(g,&g->creatures[i]))citizen[n++]=i;
 assert(n==4);Creature*a=&g->creatures[citizen[0]],*b=&g->creatures[citizen[1]],*c=&g->creatures[citizen[2]],*d=&g->creatures[citizen[3]];
 Vec3 p=floor_at(g,-310,-95);a->body.pos=p;b->body.pos=floor_at(g,p.x+1.5f,p.z);c->body.pos=floor_at(g,p.x+8,p.z);d->body.pos=floor_at(g,p.x+14,p.z);
 for(int i=0;i<g->creature_count;i++)if(life_record(g,&g->creatures[i])&&i!=citizen[0]&&i!=citizen[1]&&i!=citizen[2]&&i!=citizen[3])g->creatures[i].body.pos=floor_at(g,500+i,500);
 g->time=74;resident_minds_tick(g);g->time+=2;resident_minds_tick(g);
 assert(resident_friend(g,a)==b&&resident_friend(g,b)==a&&resident_friend_count(g,a)==1);
 assert(!resident_friend_count(g,c));float yaw;assert(resident_mind_social(g,a,&yaw));
 resident_mind_threat(g,a,floor_at(g,p.x-1,p.z));
 assert(resident_mind_fear(g,a)&&resident_mind_fear(g,b)&&resident_mind_fear(g,c)&&!resident_mind_fear(g,d));
 assert(resident_danger_count(g,a)==1&&resident_danger_count(g,b)==1&&resident_danger_count(g,d)==0);
 assert(g->resident_minds[citizen[1]].derived&&!g->resident_minds[citizen[1]].direct_until);
 Vec3 flee=resident_mind_goal(g,b,b->body.pos,2);assert(xzdist(flee,b->body.pos)>2);
 g->time+=125;assert(!resident_mind_fear(g,b)&&!resident_danger_count(g,b));
 // An actual indexed town hall forces an exterior detour.
 const Building *hall=&g->buildings[0];a->body.pos=room_world(hall,V3(-hall->width*.5f-3,0,0));
 Vec3 target=room_world(hall,V3(hall->width*.5f+3,0,0));
 a->body.pos.y=terrain_height(t,a->body.pos.x,a->body.pos.z);target.y=terrain_height(t,target.x,target.z);
 Vec3 waypoint=resident_mind_goal(g,a,target,1);
 assert(resident_navigation_active(g,a)&&xzdist(waypoint,target)>1);
 assert(game_save(g,"build/mind-save.bin")&&game_load(g,t,"build/mind-save.bin")&&resident_friend(g,a)==b);
 remove("build/mind-save.bin");
 // Reused entity slot cannot inherit the old citizen's identity or friendship.
 g->life[citizen[1]].id+=10000;assert(!resident_friend(g,a));
 printf("Resident minds: reciprocal contacts, no long-distance/relayed alarm, expiry, local wall detour, identity-safe save.\n");
 free(g);free(t);
}
