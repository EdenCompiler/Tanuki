#include "../Tanuki/caravans.h"
#include "../Tanuki/community.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
int main(void){
 Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,7104,TANUKI,SANDBOX);
 int food=g->towns[1].food;assert(community_caravan_ship(g,4,1,12,3,0,0));
 Caravan *c=&g->caravans[0];CaravanJourney *j=&g->journeys[0];
 assert(j->length>100);for(int k=1;k<25;k++)assert(j->distance[k]>=j->distance[k-1]);
 /* Move a genuine shipment, then trigger the deterministic axle encounter. */
 j->serial=1; /* 1+4+1=6 */
 g->hero.body.pos=V3(1700,0,1700);caravan_advance(g,j->length/12*.4f);
 assert(c->progress>.3f&&c->progress<.5f);community_deliver_cargo(g);assert(c->active&&g->towns[1].food==food);
 g->hero.body.pos=c->pos;caravan_advance(g,.1f);assert(j->event==CARAVAN_REPAIR);
 float progress=c->progress;caravan_advance(g,1);assert(c->progress==progress);
 g->hero.materials[1]=g->hero.materials[5]=0;assert(caravan_interact(g,0)&&j->event==CARAVAN_REPAIR);
 g->hero.materials[1]=2;int mon=g->hero.coins;assert(caravan_interact(g,0)&&!g->hero.materials[1]&&g->hero.coins==mon+6);
 assert(game_save(g,"build/caravans-save.bin")&&game_load(g,t,"build/caravans-save.bin"));assert(g->journeys[0].done&&g->journeys[0].moving);
 caravan_advance(g,100);community_deliver_cargo(g);assert(!c->active&&g->towns[1].food==food+12);
 /* Second shipment: ambush, defeat exclusively marked raiders. */
 assert(community_caravan_ship(g,4,1,9,0,0,0));j->serial=2;g->hero.body.pos=V3(1700,0,1700);caravan_advance(g,j->length/12*.4f);g->hero.body.pos=c->pos;caravan_advance(g,.1f);
 assert(j->event==CARAVAN_AMBUSH);unsigned count=0;for(int k=0;k<3;k++)if(j->raider[k]){game_damage(g,&g->creatures[j->raider[k]-1],1000);count++;}
 assert(count==3);caravan_advance(g,.1f);assert(j->outcome==1&&j->event==CARAVAN_TRAVEL);
 community_damage_caravan(g,c,100);community_deliver_cargo(g);assert(g->towns[1].food==food+12);
 Mesh m={0};caravan_model(&m,g,0);assert(m.count>1000&&!m.failed);mesh_free(&m);
 printf("Caravans: terrain route, stopped cargo, material repair, actual delivery, %u encounter raiders, destroyed supplies and save passed.\n",count);
 remove("build/caravans-save.bin");free(g);free(t);
}
