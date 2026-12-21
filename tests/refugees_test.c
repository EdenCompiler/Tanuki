#include "../Tanuki/refugees.h"
#include "../Tanuki/economy.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void shelter_ready(Game *g,int t) {
    g->towns[t].food=100;g->towns[t].population=4;g->towns[t].hunger=0;
    for(int i=0;i<g->building_count;i++)if(g->buildings[i].town==t&&g->buildings[i].role==HOME){
        g->buildings[i].built=true;g->buildings[i].hp=100;
    }
}
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,7104,TANUKI,STORY);
    shelter_ready(g,1);shelter_ready(g,2);
    g->towns[4].population=3;economy_ruin(g,4);
    refugee_tick(g);
    RefugeeJourney *j=&g->refugees[0];assert(j->active&&j->from==4&&j->to==2&&j->people==3);
    assert(g->towns[2].population==4&&refugee_in_transit(g,4,false)==3&&refugee_in_transit(g,2,true)==3);
    Vec3 start=j->pos;refugee_advance(g,10);assert(j->progress>0&&j->progress<1&&xzdist(start,j->pos)>10);
    g->hero.body.pos=j->pos;int rice=g->hero.rice;
    assert(refugee_near(g,4)==0&&refugee_aid(g,0)&&g->hero.rice==rice-1&&j->rations==1);
    assert(game_save(g,"build/refugee-save.bin")&&game_load(g,t,"build/refugee-save.bin"));
    assert(j->active&&j->rations==1&&j->progress>0);
    Vec3 reroute=j->pos;g->towns[2].destroyed=true;refugee_advance(g,.1f);
    assert(j->active&&j->to==1&&xzdist(reroute,j->pos)<.001f);
    assert(g->towns[1].population==4);
    g->towns[1].food=100;int food=g->towns[1].food;
    refugee_advance(g,1000);
    assert(!j->active&&g->towns[1].population==7&&g->economy[1].resettled==3&&g->towns[1].food==food-5);
    assert(g->economy[4].displaced==3&&g->economy[4].refugees==0&&refugee_in_transit(g,4,false)==0);
    g->economy[4].refugees=2;g->towns[1].hunger=8;refugee_tick(g);
    assert(j->active&&j->to==-1);Vec3 camp=j->pos;refugee_advance(g,60);assert(xzdist(camp,j->pos)<.01f);
    printf("Refugees: three people traveled, received rice, saved mid-route, rerouted without teleport, found shelter exactly once; closed towns produce waiting camps.\n");
    remove("build/refugee-save.bin");free(t);free(g);return 0;
}
