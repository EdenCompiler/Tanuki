#include "../Tanuki/mod_events.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { unsigned n; char last[160]; bool active; float hero_hp; } Host;
static bool action(void *v,const char *owner,const ModEventAction *a,const ModEvent *e){
    Host *h=v;assert(owner[0]);assert(e->type[0]);
    if(!strcmp(a->op,"note")){++h->n;strcpy(h->last,a->target);return true;}
    return false;
}
static bool active(void *v,const char *owner){Host*h=v;return h->active||strcmp(owner,"moths");}
static bool query(void *v,const char *owner,const char *key,float *result){
    Host *h=v;(void)owner;
    if(strcmp(key,"hero.hp"))return false;
    *result=h->hero_hp;return true;
}
static bool batch(void *v,const char *owner,const ModEventAction *actions,unsigned n,const ModEvent *e){
    for(unsigned i=0;i<n;i++)if(strcmp(actions[i].op,"note"))return false;
    for(unsigned i=0;i<n;i++)assert(action(v,owner,&actions[i],e));
    return true;
}
static void compile(ModEventRegistry *r,const char *owner,const char *source){
    char error[160];const char *end=NULL;
    if(!mod_event_compile(r,owner,source,&end,error)){fprintf(stderr,"%s\n",error);exit(1);}
    assert(end&&*end==' ');
}
static void fire(const ModEventRegistry*r,ModEventState *s,const ModEventHost*h,const char *type,const char *id,float now,float val){
    ModEventQueue q={0};assert(mod_event_enqueue(&q,type,id,V3(1,2,3),val));
    assert(mod_event_dispatch(r,s,&q,now,h)>0);assert(q.count==0);
}
int main(void){
    ModEventRegistry *r=calloc(1,sizeof *r);assert(r);
    ModEventState s={0};Host h={.active=1,.hero_hp=4};
    ModEventHost host={.context=&h,.action=action,.query=query,.active=active};
    compile(r,"moths","hook home { on = shrine-solved; target = \"moths.moth-meadow\"; once = true; do note(\"The moths remember the way home.\"); } next");
    compile(r,"moths","hook drum { on = drum; cooldown = 1.5; when hero.hp >= 3; when event.value > 0; do state-add(\"count\", \"\", 1); do emit(\"answered\", \"garden\", 1); } ");
    compile(r,"moths","hook echo { on = moths.answered; target = \"garden\"; when state.count >= 1; do note(\"echo\"); } ");
    compile(r,"tea","hook drum { on = drum; do state-add(\"count\", \"\", 2); } ");
    fire(r,&s,&host,"shrine-solved","other",0,0);assert(h.n==0);
    fire(r,&s,&host,"shrine-solved","moths.moth-meadow",1,0);assert(h.n==1&&!strcmp(h.last,"The moths remember the way home."));
    ModEventState saved=s;memset(&s,0,sizeof s);memcpy(&s,&saved,sizeof s);
    fire(r,&s,&host,"shrine-solved","moths.moth-meadow",2,0);assert(h.n==1);
    fire(r,&s,&host,"drum","",2,0);assert(h.n==1);
    fire(r,&s,&host,"drum","",2,1);assert(h.n==2&&!strcmp(h.last,"echo"));
    fire(r,&s,&host,"drum","",3,1);assert(h.n==2);
    fire(r,&s,&host,"drum","",3.5,1);assert(h.n==3);
    h.hero_hp=2;fire(r,&s,&host,"drum","",6,1);assert(h.n==3);
    h.hero_hp=10;h.active=false;fire(r,&s,&host,"drum","",6.5,1);assert(h.n==3);
    float value;assert(mod_event_state_get(&s,"moths","count",&value)&&value==2);
    assert(mod_event_state_get(&s,"tea","count",&value)&&value==12);
    assert(!mod_event_state_set(&s,"moths","home:fake",4));
    char error[160];const char *end=NULL;
    assert(!mod_event_compile(r,"moths","hook drum { on = drum; do note(\"x\"); }",&end,error)&&r->count==4);
    assert(!mod_event_compile(r,"moths","hook bad { on = drum; do native(\"x\"); }",&end,error)&&r->count==4);
    assert(!mod_event_compile(r,"moths","hook bad { on = drum; do state-add(\"bad\", \"\", NaN); }",&end,error));
    compile(r,"tea","hook forever { on = tea.cycle; do emit(\"cycle\"); } ");
    ModEventQueue q={0};assert(mod_event_enqueue(&q,"tea.cycle","",V3(0,0,0),0));
    assert(mod_event_dispatch(r,&s,&q,7,&host)==MOD_EVENT_QUEUE&&q.dropped==1&&!q.count);
    for(int i=0;i<MOD_EVENT_QUEUE;i++)assert(mod_event_enqueue(&q,"drum","",V3(0,0,0),0));
    assert(!mod_event_enqueue(&q,"drum","",V3(0,0,0),0));
    assert(mod_event_dispatch(r,&s,&q,8,&host)==MOD_EVENT_QUEUE&&!q.count);
    host.batch=batch;
    compile(r,"tea","hook transaction { on = test; do note(\"never\"); do remove(\"bad\", \"\", 0); } ");
    unsigned before=h.n;fire(r,&s,&host,"test","",8,0);assert(h.n==before);
    assert(mod_event_state_valid(&s));
    free(r);
    puts("ModC event test: exact source moth-shrine hook, ordered effects, conditions, cooldowns, save/reload, namespace and queue/recursion limits passed.");
}
