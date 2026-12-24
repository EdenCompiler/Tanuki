#include "mod_events.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const char *p,*start; char token[160],*error; int line; bool quoted,bad; } Reader;
static bool fail(Reader *p,const char *msg){if(!p->bad)snprintf(p->error,160,"Hook line %d: %.130s",p->line,msg);p->bad=true;return false;}
static void next(Reader *p){
    while(isspace((unsigned char)*p->p)||(*p->p=='/'&&p->p[1]=='/')){
        if(*p->p=='/')while(*p->p&&*p->p!='\n')++p->p;
        else if(*p->p++=='\n')++p->line;
    }
    p->start=p->p;p->quoted=false;size_t n=0;char c=*p->p;
    if(c=='"'){
        p->quoted=true;++p->p;
        while(*p->p&&*p->p!='"'){
            c=*p->p++;
            if(c=='\n'||c=='\r'){fail(p,"Newline inside string");break;}
            if(c=='\\'){
                c=*p->p;if(!c){fail(p,"Unclosed escape");break;}++p->p;
                if(c=='n')c='\n';else if(c!='"'&&c!='\\'){fail(p,"Unknown string escape");break;}
            }
            if(n>=sizeof p->token-1){fail(p,"String too long");break;}p->token[n++]=c;
        }
        if(*p->p=='"')++p->p;else fail(p,"Unterminated string");
    }else if(c&&strchr("{}();,=<>!",c)){
        p->token[n++]=*p->p++;
        if(strchr("=<>!",c)&&*p->p=='=')p->token[n++]=*p->p++;
    }else while(*p->p&&!isspace((unsigned char)*p->p)&&!strchr("{}();,=<>!\"",*p->p)){
        if(n>=sizeof p->token-1){fail(p,"Token too long");break;}p->token[n++]=*p->p++;
    }
    p->token[n]=0;
}
static bool take(Reader *p,const char *s){if(p->quoted||strcmp(p->token,s))return false;next(p);return true;}
static bool expect(Reader *p,const char *s){if(take(p,s))return true;char e[80];snprintf(e,sizeof e,"Expected %s",s);return fail(p,e);}
static bool ident(const char *s,bool dot){
    if(!*s)return false;
    for(;*s;++s)if(!isalnum((unsigned char)*s)&&*s!='_'&&*s!='-'&&(!dot||*s!='.'))return false;
    return true;
}
static bool word(Reader *p,char *out,size_t n,bool dot){
    if(p->quoted||!ident(p->token,dot)||strlen(p->token)>=n)return fail(p,"Invalid or oversized name");
    strcpy(out,p->token);next(p);return true;
}
static bool string(Reader *p,char *out,size_t n){
    if(!p->quoted||strlen(p->token)>=n)return fail(p,"Expected bounded text string");
    strcpy(out,p->token);next(p);return true;
}
static bool number(Reader *p,float *num){
    char *e;float f=strtof(p->token,&e);
    if(p->quoted||e==p->token||*e||!isfinite(f)||fabsf(f)>1000000000.f)return fail(p,"Expected finite number within limit");
    *num=f;next(p);return true;
}
static bool parse_condition(Reader *p,ModEventCondition *c){
    if(p->quoted||!p->token[0]||strlen(p->token)>=sizeof c->key)return fail(p,"Invalid query key");
    for(const char *q=p->token;*q;++q)
        if(!isalnum((unsigned char)*q)&&*q!='_'&&*q!='-'&&*q!='.'&&*q!=':')return fail(p,"Invalid query key");
    strcpy(c->key,p->token);next(p);
    static const char *ops[]={"==","!=","<","<=",">",">="};
    int i=0;for(;i<6;i++)if(take(p,ops[i]))break;
    if(i==6)return fail(p,"Invalid condition comparison");
    c->cmp=(ModEventCompare)i;
    return number(p,&c->value)&&expect(p,";");
}
static bool action_op(const char *s){
    static const char *ops[]={"set","move","note","flag","gain","spend","story","spawn","remove","ward","damage","flourish","town-add","state-set","state-add","emit"};
    for(unsigned i=0;i<sizeof ops/sizeof *ops;i++)if(!strcmp(s,ops[i]))return true;
    return false;
}
static bool parse_action(Reader *p,ModEventAction *a){
    if(!word(p,a->op,sizeof a->op,false)||!action_op(a->op)||!expect(p,"("))return fail(p,"Unknown action or missing arguments");
    /* Explicit generic order: operation(target, argument, value[, (x,y,z)]). */
    if(!string(p,a->target,sizeof a->target))return false;
    if(take(p,")")){
        if(strcmp(a->op,"note")&&strcmp(a->op,"story")&&strcmp(a->op,"emit"))return fail(p,"Action needs explicit argument and value");
    }else{
        if(!expect(p,",")||!string(p,a->arg,sizeof a->arg)||!expect(p,",")||!number(p,&a->value))return false;
        if(take(p,",")){
            a->has_position=true;
            if(!expect(p,"(")||!number(p,&a->position.x)||!expect(p,",")||!number(p,&a->position.y)||
               !expect(p,",")||!number(p,&a->position.z)||!expect(p,")"))return false;
        }
        if(!expect(p,")"))return false;
    }
    if((!strcmp(a->op,"state-set")||!strcmp(a->op,"state-add"))&&!ident(a->target,false))return fail(p,"Invalid state key");
    if(!strcmp(a->op,"emit")&&(!ident(a->target,true)||strlen(a->target)>=MOD_EVENT_ID||strlen(a->arg)>=MOD_EVENT_ID))
        return fail(p,"Invalid emitted event");
    return expect(p,";");
}
bool mod_event_compile(ModEventRegistry *r,const char *owner,const char *source,const char **end,char error[160]){
    if(error)error[0]=0;
    if(!r||!source||!owner||!error||!ident(owner,false)||strlen(owner)>=MOD_EVENT_ID||r->count<0||r->count>=MOD_EVENT_RULES){
        if(error)snprintf(error,160,"Invalid hook registry or owner");
        return false;
    }
    Reader p={.p=source,.line=1,.error=error};ModEventRule rule={0};char id[MOD_EVENT_ID];unsigned seen=0;
    next(&p);
    if(!expect(&p,"hook")||!word(&p,id,sizeof id,false)||!expect(&p,"{"))return false;
    if(strlen(owner)+strlen(id)+2>sizeof rule.id)return fail(&p,"Qualified hook ID too long");
    strcpy(rule.owner,owner);strcpy(rule.id,owner);strcat(rule.id,".");strcat(rule.id,id);
    for(int i=0;i<r->count;i++)if(!strcmp(r->rules[i].id,rule.id))return fail(&p,"Duplicate hook ID");
    while(p.token[0]&&strcmp(p.token,"}")&&!p.bad){
        unsigned bit=0;
        if(take(&p,"on")){bit=1;if(!expect(&p,"=")||!word(&p,rule.trigger,sizeof rule.trigger,true)||!expect(&p,";"))return false;}
        else if(take(&p,"target")){bit=2;if(!expect(&p,"=")||!string(&p,rule.target,sizeof rule.target)||!expect(&p,";"))return false;}
        else if(take(&p,"once")){
            bit=4;if(!expect(&p,"="))return false;
            if(take(&p,"true"))rule.once=true;else if(!take(&p,"false"))return fail(&p,"Expected boolean");
            if(!expect(&p,";"))return false;
        }else if(take(&p,"cooldown")){
            bit=8;if(!expect(&p,"=")||!number(&p,&rule.cooldown)||rule.cooldown<0||!expect(&p,";"))return fail(&p,"Invalid cooldown");
        }else if(take(&p,"when")){
            if(rule.ncondition>=MOD_EVENT_CONDITIONS)return fail(&p,"Hook condition limit");
            if(!parse_condition(&p,&rule.conditions[rule.ncondition++]))return false;
        }else if(take(&p,"do")){
            if(rule.naction>=MOD_EVENT_ACTIONS)return fail(&p,"Hook action limit");
            if(!parse_action(&p,&rule.actions[rule.naction++]))return false;
        }else return fail(&p,"Unknown hook field");
        if(seen&bit)return fail(&p,"Duplicate hook field");
        seen|=bit;
    }
    if(p.bad||p.quoted||strcmp(p.token,"}")||!rule.trigger[0]||!rule.naction)return fail(&p,"Hook requires on, at least one do action, and a closing brace");
    r->rules[r->count++]=rule;if(end)*end=p.p;return true;
}
static bool state_key(char key[MOD_EVENT_ID],const char *owner,const char *name){
    if(!owner||!name||!ident(owner,false)||!ident(name,false)||strlen(owner)+strlen(name)+2>MOD_EVENT_ID)return false;
    snprintf(key,MOD_EVENT_ID,"%s.%s",owner,name);return true;
}
bool mod_event_state_valid(const ModEventState *s){
    if(!s)return false;
    for(int i=0;i<MOD_EVENT_STATE_KEYS;i++){
        const ModEventStateEntry *e=&s->values[i];
        if(!e->id[0])continue;
        if(!memchr(e->id,0,sizeof e->id)||!isfinite(e->value))return false;
        const char *sep=strpbrk(e->id,".:"),*c=e->id;
        if(!sep||sep==e->id||!ident(sep+1,false))return false;
        for(;c<sep;++c)if(!isalnum((unsigned char)*c)&&*c!='_'&&*c!='-')return false;
        for(int j=0;j<i;j++)if(!strcmp(s->values[j].id,e->id))return false;
    }
    return true;
}
static int state_lookup(const ModEventState *s,const char *id){
    for(int i=0;i<MOD_EVENT_STATE_KEYS;i++)if(s->values[i].id[0]&&!strcmp(s->values[i].id,id))return i;
    return -1;
}
static bool state_put(ModEventState *s,const char *id,float value){
    if(!isfinite(value))return false;
    int at=state_lookup(s,id);
    if(at<0)for(int i=0;i<MOD_EVENT_STATE_KEYS;i++)if(!s->values[i].id[0]){at=i;break;}
    if(at<0)return false;
    strcpy(s->values[at].id,id);s->values[at].value=value;return true;
}
bool mod_event_state_get(const ModEventState *s,const char *owner,const char *name,float *value){
    char key[MOD_EVENT_ID];if(!s||!value||!state_key(key,owner,name))return false;
    int at=state_lookup(s,key);*value=at<0?0:s->values[at].value;return true;
}
bool mod_event_state_set(ModEventState *s,const char *owner,const char *name,float value){
    char key[MOD_EVENT_ID];return s&&state_key(key,owner,name)&&state_put(s,key,value);
}
/* Prefix is forbidden in public IDs. Separate key space from player-authored state. */
static bool hook_key(const ModEventRule *r,char key[MOD_EVENT_ID]){
    /* owner.id may be 47 chars: replace the namespace separator with ':' */
    strcpy(key,r->id);char *p=strchr(key,'.');if(!p)return false;*p=':';return true;
}
bool mod_event_enqueue(ModEventQueue *q,const char *type,const char *id,Vec3 pos,float value){
    if(!q||!type||!id||strlen(type)>=MOD_EVENT_ID||strlen(id)>=MOD_EVENT_ID||!ident(type,true)||
       !isfinite(value)||!isfinite(pos.x)||!isfinite(pos.y)||!isfinite(pos.z))return false;
    if(q->count>=MOD_EVENT_QUEUE){++q->dropped;return false;}
    ModEvent *e=&q->items[(q->read+q->count)%MOD_EVENT_QUEUE];++q->count;
    *e=(ModEvent){.position=pos,.value=value};strcpy(e->type,type);strcpy(e->id,id);return true;
}
static bool condition(const ModEventCondition *cond,const ModEventRule *r,const ModEventState *s,const ModEvent *e,const ModEventHost *h){
    float lhs=0;
    if(!strcmp(cond->key,"event.value"))lhs=e->value;
    else if(!strcmp(cond->key,"event.x"))lhs=e->position.x;
    else if(!strcmp(cond->key,"event.y"))lhs=e->position.y;
    else if(!strcmp(cond->key,"event.z"))lhs=e->position.z;
    else if(!strncmp(cond->key,"state.",6)){if(!mod_event_state_get(s,r->owner,cond->key+6,&lhs))return false;}
    else if(!h->query||!h->query(h->context,r->owner,cond->key,&lhs))return false;
    if(!isfinite(lhs))return false;
    float rhs=cond->value;
    switch(cond->cmp){case MOD_CMP_EQ:return lhs==rhs;case MOD_CMP_NE:return lhs!=rhs;case MOD_CMP_LT:return lhs<rhs;case MOD_CMP_LE:return lhs<=rhs;case MOD_CMP_GT:return lhs>rhs;case MOD_CMP_GE:return lhs>=rhs;}
    return false;
}
static bool perform(const ModEventRule *r,const ModEventAction *a,ModEventState *s,ModEventQueue *q,const ModEvent *e,const ModEventHost *h){
    if(!strcmp(a->op,"emit")){
        char type[MOD_EVENT_ID];/* All user-emitted signals are local unless explicitly qualified by the owner. */
        const char *sep=strchr(a->target,'.');
        if(sep){if((size_t)(sep-a->target)!=strlen(r->owner)||strncmp(a->target,r->owner,strlen(r->owner)))return false;strcpy(type,a->target);}
        else{if(strlen(r->owner)+strlen(a->target)+2>sizeof type)return false;strcpy(type,r->owner);strcat(type,".");strcat(type,a->target);}
        return mod_event_enqueue(q,type,a->arg,a->has_position?a->position:e->position,a->value);
    }
    if(!strcmp(a->op,"state-set"))return mod_event_state_set(s,r->owner,a->target,a->value);
    if(!strcmp(a->op,"state-add")){
        float n;return mod_event_state_get(s,r->owner,a->target,&n)&&mod_event_state_set(s,r->owner,a->target,n+a->value);
    }
    return h->action&&h->action(h->context,r->owner,a,e);
}
unsigned mod_event_dispatch(const ModEventRegistry *r,ModEventState *s,ModEventQueue *q,float now,const ModEventHost *h){
    if(!r||!s||!q||!h||!isfinite(now))return 0;
    unsigned done=0,action_budget=256;
    while(q->count&&done<MOD_EVENT_QUEUE){
        ModEvent e=q->items[q->read];q->read=(q->read+1)%MOD_EVENT_QUEUE;--q->count;++done;
        for(int i=0;i<r->count&&i<MOD_EVENT_RULES;i++){
            const ModEventRule *rule=&r->rules[i];
            if(strcmp(rule->trigger,e.type)||(rule->target[0]&&strcmp(rule->target,e.id))||(h->active&&!h->active(h->context,rule->owner)))continue;
            char key[MOD_EVENT_ID];if(!hook_key(rule,key))continue;
            int at=state_lookup(s,key);
            if(at>=0&&(rule->once||(rule->cooldown>0&&now>=s->values[at].value&&now-s->values[at].value<rule->cooldown)))continue;
            bool ok=true;
            for(unsigned j=0;j<rule->ncondition;j++)if(!condition(&rule->conditions[j],rule,s,&e,h)){ok=false;break;}
            if(!ok||rule->naction>action_budget)continue;
            action_budget-=rule->naction;
            bool track=rule->once||rule->cooldown>0;
            bool world_only=true;
            for(unsigned j=0;j<rule->naction;j++){
                const char *op=rule->actions[j].op;
                if(!strcmp(op,"state-set")||!strcmp(op,"state-add")||!strcmp(op,"emit")){world_only=false;break;}
            }
            if(world_only&&h->batch){
                /* Transactions that fail do not consume the once/cooldown key.
                   Check capacity first so a successful batch always fits. */
                if(track&&at<0){
                    bool free_slot=false;
                    for(int j=0;j<MOD_EVENT_STATE_KEYS;j++)if(!s->values[j].id[0]){free_slot=true;break;}
                    if(!free_slot)continue;
                }
                if(h->batch(h->context,rule->owner,rule->actions,rule->naction,&e)&&track)state_put(s,key,now);
            }else{
                /* Mixed rules bookkeep before effects: do not replay a rule
                   whose earlier effects may have succeeded before failure. */
                if(track&&!state_put(s,key,now))continue;
                for(unsigned j=0;j<rule->naction;j++)if(!perform(rule,&rule->actions[j],s,q,&e,h))break;
            }
        }
    }
    /* Drop remaining recursive events rather than perpetuating a cyclic mod each frame. */
    if(q->count){q->dropped+=q->count;q->read=(q->read+q->count)%MOD_EVENT_QUEUE;q->count=0;}
    return done;
}
