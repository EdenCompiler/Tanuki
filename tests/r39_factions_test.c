#include "../Tanuki/world.h"
#include "../Tanuki/community.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/life.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int pop,food,tools,lost,troops,weapons,armor,casualties,recruits,desertions,parts,seals,made,used,imported,exported,powered,live_until;} FactionTown;
typedef struct {int turn,tension,truce,control,loss_a,loss_h,phase,cargo;} FactionFront;
typedef struct {FactionTown town[6];FactionFront front[3];int pending[6];} FactionTurn;
typedef struct {unsigned seed;int kind;FactionTurn turns[16];} FactionScenario;
#include "fixtures/r39_factions.h"
static void prepare(Game *g,int kind){
    if(!kind)return;
    for(int i=0;i<TOWN_COUNT;i++){
        Town *v=&g->towns[i];v->population=48+4*i;v->food=kind==2?7:70;
        v->tools=28;v->hunger=kind==2&&i==4?12:0;v->army=8+i;v->weapons=16+i;v->armor=8+i;
        if(town_defs[i].human&&kind!=3)g->civic_workbenches[i]=1;
    }
    if(kind==3){g->towns[1].artifacts.seals=255;g->artifact_seals_overflow[1]=5;}
    if(kind==2){
        g->towns[2].destroyed=true;g->towns[2].food=g->towns[2].tools=0;
        g->polity.fronts[0].truce=2;
    }
}
static unsigned compare(const Game *g,const FactionTurn *q,int scenario,int turn){
    unsigned bad=0;
    for(int i=0;i<TOWN_COUNT;i++){
        const Town *v=&g->towns[i];const ArtifactWorkshop *a=&v->artifacts;
        FactionTown actual={v->population,v->food,v->tools,g->economy[i].deaths,v->army,v->weapons,v->armor,
            v->casualties,v->recruits,v->desertions,community_artifact_stock(g,i,false),community_artifact_stock(g,i,true),
            a->made,a->used,a->imported,a->exported,community_artifact_powered(g,i),(int)a->live_until};
        const FactionTown *expected=&q->town[i];
        if(memcmp(&actual,expected,sizeof actual)){
            const int *x=(const int*)&actual,*y=(const int*)expected;
            const char *labels[]={"pop","food","tools","lost","troops","weapons","armor","casualties","recruits","desertions","parts","seals","made","used","imported","exported","powered","live_until"};
            fprintf(stderr,"scenario %d turn %d town %d: ",scenario,turn,i);
            for(unsigned k=0;k<sizeof labels/sizeof *labels;k++)if(x[k]!=y[k])fprintf(stderr,"%s=%d/%d ",labels[k],x[k],y[k]);
            fprintf(stderr,"\n");bad++;
        }
    }
    for(int i=0;i<BORDER_FRONT_COUNT;i++){
        const BorderFront *f=&g->polity.fronts[i];
        FactionFront a={f->turn,f->tension,f->truce,f->control,f->animal_losses,f->human_losses,f->phase,f->cargo};
        if(memcmp(&a,&q->front[i],sizeof a)){
            const int *x=(const int*)&a,*y=(const int*)&q->front[i];
            fprintf(stderr,"scenario %d turn %d front %d: ",scenario,turn,i);
            for(int k=0;k<8;k++)if(x[k]!=y[k])fprintf(stderr,"field %d=%d/%d ",k,x[k],y[k]);
            fprintf(stderr,"\n");bad++;
        }
    }
    for(int i=0;i<6;i++)if(g->military_pending[i]!=q->pending[i]){
        fprintf(stderr,"scenario %d turn %d cargo %d: %u/%d\n",scenario,turn,i,g->military_pending[i],q->pending[i]);bad++;
    }
    return bad;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    unsigned total=0;
    for(unsigned s=0;s<sizeof scenarios/sizeof *scenarios;s++){
        const FactionScenario *q=&scenarios[s];game_init(g,t,q->seed,TANUKI,STORY);prepare(g,q->kind);
        unsigned bad=0;
        for(int turn=0;turn<16;turn++){
            g->time=20.f*(turn+1);community_reference_faction_turn(g);
            bad+=compare(g,&q->turns[turn],(int)s,turn+1);
            for(int town=0;town<TOWN_COUNT;town++){
                int visible=0;bool seen[10]={0};
                for(int k=0;k<g->creature_count;k++){
                    const Creature *c=&g->creatures[k];if(c->alive&&c->soldier&&c->town==town){
                        assert(c->role>=0&&c->role<10&&!seen[c->role]);seen[c->role]=true;visible++;
                    }
                }
                assert(visible==(g->towns[town].destroyed||!g->towns[town].population?0:(int)fminf(g->towns[town].army,10)));
            }
            if(turn==7){
                assert(game_save(g,"build/r39-factions.dat")&&game_load(g,t,"build/r39-factions.dat"));
                bad+=compare(g,&q->turns[turn],(int)s,turn+1);
            }
        }
        printf("Scenario %u (seed %u): 16 source faction turns, %u mismatching rows\n",s,q->seed,bad);
        total+=bad;
    }
    remove("build/r39-factions.dat");
    /* Exercise the production gameplay entry, not just the isolated oracle. */
    game_init(g,t,0,TANUKI,STORY);
    for(int n=0;n<16;n++){g->time+=20;game_economy(g);for(int j=0;j<TOWN_COUNT;j++)assert(life_citizen_count(g,j)==g->towns[j].population);}
    /* Source aid caps food, adjusts both reputations, and allows renewing a
       truce when the player can afford it and both sides remain willing. */
    game_init(g,t,0,TANUKI,STORY);
    assert(g->towns[0].trust==0&&g->towns[1].trust==-10);
    g->hero.coins=30;g->towns[0].food=199;g->towns[0].suspicion=12;
    assert(community_front_aid(g,0,false));
    assert(g->hero.coins==22&&g->towns[0].food==200&&g->towns[0].weapons==4&&
           g->towns[0].trust==5&&g->towns[1].trust==-13&&g->towns[0].suspicion==2);
    g->towns[0].trust=g->towns[1].trust=10;
    assert(community_front_negotiate(g,0)&&community_front_negotiate(g,0));
    assert(g->hero.coins==12&&g->polity.fronts[0].truce==6&&g->polity.fronts[0].tension==12);
    /* A v41 civic-ledger save must not acquire faction shipments or a
       built artifact workbench when migrated to the appended v42 state. */
    game_init(g,t,0,TANUKI,STORY);
    struct {char magic[8];uint32_t version,seed,size;} h={{'T','A','N','U','K','I','C',0},41,0,(uint32_t)offsetof(Game,military_pending)};
    FILE *f=fopen("build/r39-factions-v41.dat","wb");assert(f);
    assert(fwrite(&h,sizeof h,1,f)==1&&fwrite(g,h.size,1,f)==1);assert(fclose(f)==0);
    assert(game_load(g,t,"build/r39-factions-v41.dat"));
    for(int i=0;i<6;i++)assert(!g->military_pending[i]&&!g->civic_workbenches[i]);
    remove("build/r39-factions-v41.dat");
    free(g);free(t);reference_scenery_close();reference_terrain_close();return total?1:0;
}
