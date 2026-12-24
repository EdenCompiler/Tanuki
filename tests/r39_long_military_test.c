#include "../Tanuki/world.h"
#include "../Tanuki/community.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/life.h"
#include "../Tanuki/chronicle.h"
#include "../Tanuki/military.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int pop,food,tools,lost,troops,weapons,armor,casualties,recruits,desertions,parts,seals,made,used,imported,exported,powered,live_until;} FactionTown;
typedef struct {int turn,tension,truce,control,loss_a,loss_h,phase,cargo;} FactionFront;
typedef struct {FactionTown town[6];FactionFront front[3];int pending[6];} FactionTurn;
typedef struct {int turn,town,other,front,phase,landmark;const char *text;} MilitaryHistory;
#include "fixtures/r39_long_military.h"
static Creature *guard(Game *g,int town,int role){
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];if(c->alive&&c->soldier&&c->town==town&&c->role==role)return c;
    }
    return NULL;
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
    game_init(g,t,0,TANUKI,STORY);
    unsigned errors=0,history=0,history_matched=0,retained=0;
    for(unsigned turn=0;turn<sizeof military_turns/sizeof *military_turns;turn++){
        g->time=20.f*(turn+1);game_economy(g);
        errors+=compare(g,&military_turns[turn],0,turn+1);
        const ChronicleEvent *entries[16];int n=0;
        for(int k=0;;k++){
            const ChronicleEvent *e=chronicle_event(g,0,k);if(!e||chronicle_event_clock(g,e)!=(turn+1)*20)break;
            if(e->kind==CH_WAR&&(e->subject&UINT32_C(0xf0000000))==UINT32_C(0x80000000)){assert(n<16);entries[n++]=e;}
        }
        for(int k=n-1;k>=0;k--){
            const ChronicleEvent *e=entries[k];assert(history<sizeof military_history/sizeof *military_history);
            const MilitaryHistory *q=&military_history[history++];
            bool good=q->turn==(int)turn+1&&q->town==e->town&&q->phase==(int)(e->subject&255)&&
              q->front==((int)((e->subject>>16)&255)-1)&&q->other==((int)((e->subject>>8)&255)-1)&&!strcmp(q->text,e->text);
            if(!good){if(errors<12)fprintf(stderr,"war history %u actual %s expected %s\n",history,e->text,q->text);errors++;}
            else history_matched++;
            if(e->landmark){assert(q->landmark);retained++;}
            if(q->landmark&&g->chronicle.landmark_count<CHRONICLE_LANDMARKS)assert(e->landmark);
        }
        if(history<sizeof military_history/sizeof *military_history&&military_history[history].turn==(int)turn+1){
            fprintf(stderr,"Missing war history at turn %u\n",turn+1);return 1;
        }
        for(int town=0;town<TOWN_COUNT;town++){
            assert(life_citizen_count(g,town)==g->towns[town].population);
            for(int role=0;role<10;role++){
                bool active=!g->towns[town].destroyed&&g->towns[town].population>0&&role<g->towns[town].army;
                assert((guard(g,town,role)!=NULL)==active);
            }
        }
        if(turn==44||turn==179){assert(game_save(g,"build/r39-long-military.dat")&&game_load(g,t,"build/r39-long-military.dat"));}
    }
    assert(history==sizeof military_history/sizeof *military_history);
    remove("build/r39-long-military.dat");
    printf("%u/%u exact source war history records matched, %u retained in landmark capacity.\n",history_matched,history,retained);
    printf("360 original full civic ticks: %u mismatching faction rows, including equipment shipments, border phases, military economy, and artifact logistics.\n",errors);
    /* Original aggregate withdrawal does not erase a soldier entity. Re-entry
       keeps its exact saved position, hit points, and pending strike. */
    game_init(g,t,0,TANUKI,STORY);Town *v=&g->towns[0];
    v->population=48;v->army=3;v->food=70;v->tools=28;v->weapons=18;v->armor=12;
    g->time=20;community_reference_faction_turn(g);assert(v->army==4);
    Creature *c=guard(g,0,3);assert(c);
    c->body.pos.x+=2;c->yaw=.42f;c->hp=24;g->source_soldier_damage[0][3]=2;
    military_guard_capture(g,c);SourceMilitaryGuard *m=&g->source_military_guards[0][3];
    m->striking=true;m->strike_at=100;m->ready=105;m->target_player=true;Vec3 pos=m->pos;
    v->population=4;g->time=40;community_reference_faction_turn(g);assert(v->army==3&&!guard(g,0,3));
    assert(game_save(g,"build/r39-long-military.dat")&&game_load(g,t,"build/r39-long-military.dat"));
    v=&g->towns[0];v->population=48;g->time=60;community_reference_faction_turn(g);
    c=guard(g,0,3);assert(c&&c->hp==24&&g->source_soldier_damage[0][3]==2&&v->army==4);
    assert(xzdist(c->body.pos,pos)<.0001f&&fabsf(c->yaw-.42f)<.0001f&&military_guard_striking(g,c));
    /* Recruiting revives only the first dead source slot, in stable role order. */
    guard(g,0,1)->alive=false;guard(g,0,2)->alive=false;
    g->source_soldier_damage[0][1]=g->source_soldier_damage[0][2]=8;v->army-=2;
    g->time=80;community_reference_faction_turn(g);assert(v->army==3&&guard(g,0,1)&&!guard(g,0,2));
    g->time=100;community_reference_faction_turn(g);assert(v->army==4&&guard(g,0,2));
    remove("build/r39-long-military.dat");
    /* Source aid and truce archive exactly one deed each, not an extra war event. */
    g->hero.coins=40;g->towns[0].trust=g->towns[1].trust=10;
    unsigned serial=g->chronicle.serial;assert(community_front_aid(g,0,false));
    const ChronicleEvent *e=chronicle_event(g,0,0);assert(e&&e->serial==serial+1&&!e->landmark&&e->kind==CH_PLAYER&&!strcmp(e->text,"You supplied Petalbrook's border company."));
    g->towns[1].trust=10;serial=g->chronicle.serial;assert(community_front_negotiate(g,0));
    e=chronicle_event(g,0,0);assert(e&&e->serial==serial+1&&e->landmark&&e->kind==CH_PLAYER&&!strcmp(e->text,"The Wanderer negotiated an armistice between Petalbrook and Sunreed."));
    puts("Saved inactive guard state, first-dead recruitment order, and unique player aid/armistice history passed.");
    free(g);free(t);reference_scenery_close();reference_terrain_close();return errors?1:0;
}
