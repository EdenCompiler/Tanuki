#include "../Tanuki/world.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/chronicle.h"
#include "../Tanuki/reference_terrain.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct {int kind,town,landmark,clock;} HistEvent;
typedef struct {int pop,status,births,lost,refugees,immigrants,casualties,kills,reputation,count;HistEvent events[32];} HistScenario;
#include "fixtures/r39_history.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);unsigned bad=0,checked=0;
    for(unsigned s=0;s<sizeof history_scenarios/sizeof *history_scenarios;s++){
        const HistScenario *q=&history_scenarios[s];
        g->time=(s+1)*137.f;g->towns[0].population=q->pop;g->civic_status[0]=q->status;
        g->life_census[0].births=q->births;g->economy[0].deaths=q->lost;g->economy[0].displaced=q->refugees;
        g->economy[0].resettled=q->immigrants;g->towns[0].casualties=q->casualties;g->deeds.foes=q->kills;
        g->towns[0].trust=q->reputation;if(s==3)g->towns[1].trust=25;
        uint32_t previous=g->chronicle.serial;chronicle_tick(g);
        int n=g->chronicle.serial-previous;if(n!=q->count){fprintf(stderr,"step %u count %d/%d\n",s,n,q->count);bad++;}
        for(int i=0;i<n&&i<q->count;i++){
            const ChronicleEvent *a=chronicle_event(g,0,i);const HistEvent *b=&q->events[i];
            if(!a||a->kind!=b->kind||a->town!=b->town||a->landmark!=b->landmark||chronicle_event_clock(g,a)!=(unsigned)b->clock){
                fprintf(stderr,"step %u event %d: got %d %d %d %u expected %d %d %d %d\n",s,i,
                        a?a->kind:-1,a?a->town:-1,a?a->landmark:-1,chronicle_event_clock(g,a),b->kind,b->town,b->landmark,b->clock);bad++;
            }
            checked++;
        }
        if(s==2){
            /* Save preservation of original-second timestamps and low/ruin state. */
            assert(game_save(g,"build/r39-history.dat")&&game_load(g,t,"build/r39-history.dat"));
            const ChronicleEvent *a=chronicle_event(g,0,0);assert(a&&chronicle_event_clock(g,a)==(s+1)*137);
        }
    }
    printf("%u chronological source events (kind, town, permanence, second); %u mismatches\n",checked,bad);
    /* A v42 save has day-only chronicle dates. Migration restores those
       dates at the start of the recorded day without inventing seconds. */
    game_init(g,t,0,TANUKI,STORY);
    struct {char magic[8];uint32_t version,seed,size;} h={{'T','A','N','U','K','I','C',0},42,0,(uint32_t)offsetof(Game,civic_status)};
    FILE *f=fopen("build/r39-history-v42.dat","wb");assert(f);
    assert(fwrite(&h,sizeof h,1,f)==1&&fwrite(g,h.size,1,f)==1);assert(fclose(f)==0);
    assert(game_load(g,t,"build/r39-history-v42.dat"));
    const ChronicleEvent *e=chronicle_event(g,0,0);assert(e&&chronicle_event_clock(g,e)==0);
    remove("build/r39-history-v42.dat");
    remove("build/r39-history.dat");free(g);free(t);reference_terrain_close();return bad?1:0;
}
