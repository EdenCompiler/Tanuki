#include "mod_story_ext.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool equal(const char*a,const char*b){return a&&b&&!strcmp(a,b);}
static bool ident(const char*s){if(!s||!*s)return false;for(;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='-'&&*s!='_')return false;return true;}
static bool bad(ModExtParser*p,const char*m){return p->fail(p->state,m);}
static bool take(ModExtParser*p,const char*s){if(*p->quoted||strcmp(p->token,s))return false;p->next(p->state);return true;}
static bool want(ModExtParser*p,const char*s){return take(p,s)||bad(p,s);}
static bool token(ModExtParser*p,char*out,size_t max,bool quoted){if(*p->quoted!=quoted||strlen(p->token)>=max||(!quoted&&!ident(p->token)))return bad(p,"Invalid story token");strcpy(out,p->token);p->next(p->state);return true;}
static bool num(ModExtParser*p,float*out){char*end;float f=strtof(p->token,&end);if(*p->quoted||end==p->token||*end||!isfinite(f)||fabsf(f)>100000000)return bad(p,"Invalid story number");*out=f;p->next(p->state);return true;}
static bool boolean(ModExtParser*p,bool*out){if(take(p,"true")){*out=true;return true;}if(take(p,"false")){*out=false;return true;}return bad(p,"Expected true or false");}
static bool qualified(ModExtParser*p,const char*mod,char out[48]){char local[40];if(!token(p,local,sizeof local,false)||strlen(mod)+strlen(local)+2>48)return bad(p,"Qualified story ID too long");size_t n=strlen(mod);memcpy(out,mod,n);out[n]='.';strcpy(out+n+1,local);return true;}
bool mod_story_keyword(const char*s){return equal(s,"story")||equal(s,"conversation");}
static bool action_op(const char*s){static const char*ops[]={"set","move","note","flag","gain","spend","story","spawn","remove","ward","damage","flourish","town-add"};for(unsigned i=0;i<sizeof ops/sizeof*ops;i++)if(equal(s,ops[i]))return true;return false;}
static bool effect(ModExtParser*p,ModWorldAction*a){if(!token(p,a->op,sizeof a->op,false)||!action_op(a->op)||!want(p,"(")||!token(p,a->target,sizeof a->target,true))return bad(p,"Unknown story effect");
    if(take(p,")")){if(!equal(a->op,"note")&&!equal(a->op,"story"))return bad(p,"Story effect needs argument and value");return want(p,";");}
    if(!want(p,",")||!token(p,a->arg,sizeof a->arg,true)||!want(p,",")||!num(p,&a->value))return false;
    if(take(p,",")){a->has_position=true;if(!want(p,"(")||!num(p,&a->position.x)||!want(p,",")||!num(p,&a->position.y)||!want(p,",")||!num(p,&a->position.z)||!want(p,")"))return false;}
    return want(p,")")&&want(p,";");
}
static bool condition(ModExtParser*p,ModStoryCondition*c){
    if(!want(p,"(")||!token(p,c->key,sizeof c->key,true)||!strrchr(c->key,'.')||!want(p,","))return bad(p,"Expected predicate (target.property, comparator, value)");
    static const char*names[]={"eq","ne","lt","le","gt","ge"};int comp=-1;for(unsigned i=0;i<sizeof names/sizeof*names;i++)if(take(p,names[i])){comp=i;break;}
    if(comp<0)return bad(p,"Comparator must be eq, ne, lt, le, gt, ge");c->compare=(ModEventCompare)comp;
    return want(p,",")&&num(p,&c->value)&&want(p,")")&&want(p,";");
}
static bool parse_choice(ModStoryPage*page,ModExtParser*p){
    if(page->nchoices>=MOD_STORY_CHOICES)return bad(p,"Story choice limit");ModStoryChoice*d=page->choices+page->nchoices;unsigned fields=0;
    if(!token(p,d->id,sizeof d->id,false)||!want(p,"{"))return false;
    for(unsigned i=0;i<page->nchoices;i++)if(equal(d->id,page->choices[i].id))return bad(p,"Duplicate story choice ID");
    while(!take(p,"}")){unsigned bit=0;
        if(take(p,"label")){bit=1;if(!want(p,"=")||!token(p,d->label,sizeof d->label,true)||!want(p,";"))return false;}
        else if(take(p,"next")){bit=2;if(!want(p,"=")||!token(p,d->next,sizeof d->next,false)||!want(p,";"))return false;}
        else if(take(p,"when")){if(d->nwhen>=MOD_STORY_CONDITIONS||!condition(p,d->when+d->nwhen))return bad(p,"Invalid choice predicate");d->nwhen++;}
        else if(take(p,"do")){if(d->neffects>=MOD_STORY_EFFECTS||!effect(p,d->effects+d->neffects))return bad(p,"Invalid choice effect");d->neffects++;}
        else return bad(p,"Unknown story choice field");
        if(fields&bit)return bad(p,"Duplicate story choice field");fields|=bit;
    }if(!*d->label||!*d->next)return bad(p,"Choice needs label and next");page->nchoices++;return true;
}
static bool parse_page(ModStoryDef*def,ModExtParser*p){
    if(def->npages>=MOD_STORY_PAGES)return bad(p,"Story page limit");ModStoryPage*d=def->pages+def->npages;unsigned fields=0;
    if(!token(p,d->id,sizeof d->id,false)||equal(d->id,"end")||!want(p,"{"))return bad(p,"Invalid story page ID");
    for(unsigned i=0;i<def->npages;i++)if(equal(d->id,def->pages[i].id))return bad(p,"Duplicate story page ID");
    while(!take(p,"}")){unsigned bit=0;
        if(take(p,"speaker")){bit=1;if(!want(p,"=")||!token(p,d->speaker,sizeof d->speaker,true)||!want(p,";"))return false;}
        else if(take(p,"text")){bit=2;if(!want(p,"=")||!token(p,d->text,sizeof d->text,true)||!want(p,";"))return false;}
        else if(take(p,"next")){bit=4;if(!want(p,"=")||!token(p,d->next,sizeof d->next,false)||!want(p,";"))return false;}
        else if(take(p,"entry")){bit=8;if(!want(p,"=")||!boolean(p,&d->entry)||!want(p,";"))return false;}
        else if(take(p,"shop")){bit=16;if(!want(p,"=")||!boolean(p,&d->shop)||!want(p,";"))return false;}
        else if(take(p,"when")){if(d->nwhen>=MOD_STORY_CONDITIONS||!condition(p,d->when+d->nwhen))return bad(p,"Invalid page predicate");d->nwhen++;}
        else if(take(p,"do")){if(d->neffects>=MOD_STORY_EFFECTS||!effect(p,d->effects+d->neffects))return bad(p,"Invalid page effect");d->neffects++;}
        else if(take(p,"choice")){if(!parse_choice(d,p))return false;}
        else return bad(p,"Unknown story page field");
        if(fields&bit)return bad(p,"Duplicate story page field");fields|=bit;
    }if(!*d->text)return bad(p,"Page needs text");def->npages++;return true;
}
bool mod_story_parse(ModStoryExt*ext,const char*mod,int owner,const char*keyword,ModExtParser*p){
    if(!ext||!mod||!ident(mod)||strlen(mod)>=48||owner<0||owner>=32||!mod_story_keyword(keyword)||ext->count>=MOD_STORY_DEFS)return bad(p,"Story registry limit");
    /* A definition is built in a temporary heap value; a malformed page never
       publishes partial callbacks into the live registry. */
    ModStoryDef*d=calloc(1,sizeof *d);if(!d)return bad(p,"Story allocation failed");
    d->owner=owner;d->conversation=equal(keyword,"conversation");strcpy(d->namespace_id,mod);bool ok=qualified(p,mod,d->id)&&want(p,"{");unsigned fields=0;
    for(int i=0;ok&&i<ext->count;i++)if(equal(d->id,ext->defs[i].id))ok=bad(p,"Duplicate story definition");
    while(ok&&!take(p,"}")){unsigned bit=0;
        if(take(p,"title")){bit=1;ok=want(p,"=")&&token(p,d->title,sizeof d->title,true)&&want(p,";");}
        else if(take(p,"actor")){bit=2;ok=want(p,"=")&&qualified(p,mod,d->actor)&&want(p,";");}
        else if(take(p,"start")){bit=4;ok=want(p,"=")&&token(p,d->start,sizeof d->start,false)&&want(p,";");}
        else if(take(p,"page"))ok=parse_page(d,p);
        else if(take(p,"do")){if(d->neffects>=MOD_STORY_EFFECTS||!effect(p,d->effects+d->neffects))ok=bad(p,"Invalid story finish effect");else d->neffects++;}
        else ok=bad(p,"Unknown story definition field");
        if(fields&bit)ok=bad(p,"Duplicate story definition field");fields|=bit;
    }
    if(ok&&(!*d->title||!d->npages||(d->conversation&&!*d->actor)||(!d->conversation&&*d->actor)))ok=bad(p,"Story needs title and pages; conversation needs actor");
    if(ok)ext->defs[ext->count++]=*d;free(d);return ok;
}
static const ModStoryPage*page_by_id(const ModStoryDef*d,const char*id){for(unsigned i=0;i<d->npages;i++)if(equal(d->pages[i].id,id))return d->pages+i;return NULL;}
static bool destination(const ModStoryDef*d,const char*s){return !*s||equal(s,"end")||page_by_id(d,s);}
bool mod_story_validate(const ModStoryExt*e,int owner,char error[160]){
    if(!e||!error||e->count<0||e->count>MOD_STORY_DEFS)return false;
    for(int i=0;i<e->count;i++){const ModStoryDef*d=e->defs+i;if(d->owner!=owner)continue;
        if(!destination(d,d->start)||equal(d->start,"end")){snprintf(error,160,"Unknown story start in %s",d->id);return false;}
        for(unsigned j=0;j<d->npages;j++){const ModStoryPage*p=d->pages+j;
            if(!destination(d,p->next)){snprintf(error,160,"Unknown story page target in %s.%s",d->id,p->id);return false;}
            if(!d->conversation&&p->shop){snprintf(error,160,"Only a conversation can open a shop");return false;}
            for(unsigned k=0;k<p->nchoices;k++)if(!destination(d,p->choices[k].next)){snprintf(error,160,"Unknown branch in %s.%s",d->id,p->id);return false;}
        }
    }return true;
}
static bool fixed_string(const char*s,size_t n){return memchr(s,0,n)!=NULL;}
bool mod_story_state_valid(const ModStoryState*s){
    if(!s||s->npending>MOD_WORLD_BATCH_LIMIT||s->steps>MOD_STORY_STEPS||!fixed_string(s->story,sizeof s->story)||!fixed_string(s->page,sizeof s->page)||!fixed_string(s->actor,sizeof s->actor)||!isfinite(s->origin.x)||!isfinite(s->origin.y)||!isfinite(s->origin.z))return false;
    if(!s->active)return !s->npending&&!s->steps;
    if(!*s->story||!*s->page||!s->steps||(s->conversation&&!*s->actor))return false;
    for(unsigned i=0;i<s->npending;i++){const ModWorldAction*a=s->pending+i;if(!fixed_string(a->op,sizeof a->op)||!fixed_string(a->target,sizeof a->target)||!fixed_string(a->arg,sizeof a->arg)||!action_op(a->op)||!isfinite(a->value)||!isfinite(a->position.x)||!isfinite(a->position.y)||!isfinite(a->position.z))return false;}
    return true;
}
static const ModStoryDef*find_def(const ModStoryExt*e,uint32_t active,const char*id){
    if(!e||!id)return NULL;for(int i=0;i<e->count;i++){const ModStoryDef*d=e->defs+i;if(d->owner>=0&&d->owner<32&&(active&(1u<<d->owner))&&equal(d->id,id))return d;}return NULL;
}
static bool compare(float a,float b,ModEventCompare cmp){switch(cmp){case MOD_CMP_EQ:return a==b;case MOD_CMP_NE:return a!=b;case MOD_CMP_LT:return a<b;case MOD_CMP_LE:return a<=b;case MOD_CMP_GT:return a>b;case MOD_CMP_GE:return a>=b;default:return false;}}
static bool predicates(const Game*g,const ModStoryDef*d,const ModStoryCondition*c,unsigned n){
    for(unsigned i=0;i<n;i++){const char*dot=strrchr(c[i].key,'.');if(!dot||dot==c[i].key||dot-c[i].key>=64)return false;char target[64];memcpy(target,c[i].key,(size_t)(dot-c[i].key));target[dot-c[i].key]=0;float value;
        if(!mod_world_query(g,d->namespace_id,equal(target,"self")?d->actor:target,dot+1,&value)||!compare(value,c[i].value,c[i].compare))return false;
    }return true;
}
static const ModStoryPage*first_page(const Game*g,const ModStoryDef*d){
    for(unsigned i=0;i<d->npages;i++)if(d->pages[i].entry&&predicates(g,d,d->pages[i].when,d->pages[i].nwhen))return d->pages+i;
    if(*d->start){const ModStoryPage*p=page_by_id(d,d->start);return p&&predicates(g,d,p->when,p->nwhen)?p:NULL;}
    for(unsigned i=0;i<d->npages;i++)if(!d->pages[i].entry&&predicates(g,d,d->pages[i].when,d->pages[i].nwhen))return d->pages+i;
    return NULL;
}
static bool queue(ModStoryState*s,const ModWorldAction*a,unsigned n){
    if(n+s->npending>MOD_WORLD_BATCH_LIMIT)return false;
    for(unsigned i=0;i<n;i++){ModWorldAction b=a[i];if(equal(b.target,"self")){if(!*s->actor)return false;if(s->actor_identity)snprintf(b.target,sizeof b.target,"%u",s->actor_identity);else strcpy(b.target,s->actor);}s->pending[s->npending++]=b;}return true;
}
void mod_story_cancel(ModStoryState*s){if(s){uint32_t serial=s->consumed_serial;*s=(ModStoryState){.consumed_serial=serial};}}
bool mod_story_begin(const ModStoryExt*e,uint32_t active,Game*g,ModStoryState*s,const char*id){
    if(!g||!s||s->active)return false;const ModStoryDef*d=find_def(e,active,id);if(!d)return false;const ModStoryPage*p=first_page(g,d);if(!p)return false;
    Vec3 origin=g->hero.body.pos;ModWorldEntity actor;
    if(d->conversation){if(!mod_world_entity(g,d->actor,&actor)||actor.kind!=MOD_ENTITY_ACTOR)return false;origin=actor.position;}
    ModStoryState next={.active=true,.conversation=d->conversation,.steps=1,.consumed_serial=s->consumed_serial,.origin=origin};strcpy(next.story,d->id);strcpy(next.page,p->id);strcpy(next.actor,d->actor);if(d->conversation)next.actor_identity=actor.id;
    if(!queue(&next,d->effects,d->neffects))return false;*s=next;
    return true;
}
bool mod_story_begin_near(const ModStoryExt*e,uint32_t active,Game*g,ModStoryState*s,float reach){
    if(!e||!g||!s||s->active||!isfinite(reach)||reach<0)return false;
    const ModStoryDef*best=NULL;float dist=reach;uint32_t id=UINT32_MAX;
    for(int i=0;i<e->count;i++){const ModStoryDef*d=e->defs+i;if(!d->conversation||d->owner<0||d->owner>=32||!(active&(1u<<d->owner))||!first_page(g,d))continue;ModWorldEntity actor;if(!mod_world_entity(g,d->actor,&actor)||actor.kind!=MOD_ENTITY_ACTOR)continue;
        float v=xzdist(actor.position,g->hero.body.pos);if(v<dist||(v==dist&&actor.id<id)){dist=v;id=actor.id;best=d;}}
    return best&&mod_story_begin(e,active,g,s,best->id);
}
bool mod_story_poll(const ModStoryExt*e,uint32_t active,Game*g,ModStoryState*s){
    if(!e||!g||!s||s->active)return false;
    const ModWorldState*w=&g->mod_world;
    for(unsigned pass=0;pass<w->story_count;pass++){const ModWorldStory*best=NULL;
        for(unsigned i=0;i<w->story_count;i++){const ModWorldStory*q=w->stories+i;if(q->serial>s->consumed_serial&&(!best||q->serial<best->serial))best=q;}
        if(!best)return false;s->consumed_serial=best->serial;
        if(strlen(best->name)>=48)continue;char id[48];strcpy(id,best->name);char*slash=strchr(id,'/');if(!slash)continue;*slash='.';
        if(mod_story_begin(e,active,g,s,id))return true;
    }return false;
}
static unsigned choices(const Game*g,const ModStoryDef*d,const ModStoryPage*p,unsigned out[MOD_STORY_CHOICES]){
    unsigned count=0;for(unsigned i=0;i<p->nchoices;i++)if(predicates(g,d,p->choices[i].when,p->choices[i].nwhen))out[count++]=i;return count;
}
bool mod_story_view(const ModStoryExt*e,uint32_t active,const Game*g,const ModStoryState*s,ModStoryView*out){
    if(!g||!s||!out||!s->active)return false;const ModStoryDef*d=find_def(e,active,s->story);if(!d)return false;const ModStoryPage*p=page_by_id(d,s->page);if(!p)return false;
    *out=(ModStoryView){.id=d->id,.title=d->title,.speaker=*p->speaker?p->speaker:d->title,.text=p->text,.actor=d->actor,.page=(unsigned)(p-d->pages)+1,.count=d->npages,.conversation=d->conversation,.shop=p->shop};
    unsigned ids[MOD_STORY_CHOICES];out->nchoices=choices(g,d,p,ids);for(unsigned i=0;i<out->nchoices;i++)out->choice[i]=p->choices[ids[i]].label;return true;
}
static ModStoryResult commit(Game*g,ModStoryState*s,const ModStoryDef*d,bool shop){
    /* Pending effects are already snapshotted. ModWorld's batch handles costs,
       capacity, stale entities and rollback as one transaction. */
    if(!mod_world_batch(g,d->namespace_id,s->pending,s->npending,s->origin))return MOD_STORY_REJECTED;
    mod_story_cancel(s);return shop?MOD_STORY_SHOP:MOD_STORY_CLOSED;
}
static const ModStoryPage*next_page(const Game*g,const ModStoryDef*d,const ModStoryPage*p,const char*jump){
    if(*jump){if(equal(jump,"end"))return NULL;const ModStoryPage*q=page_by_id(d,jump);return q&&predicates(g,d,q->when,q->nwhen)?q:NULL;}
    for(unsigned i=(unsigned)(p-d->pages)+1;i<d->npages;i++){const ModStoryPage*q=d->pages+i;if(!q->entry&&predicates(g,d,q->when,q->nwhen))return q;}return NULL;
}
ModStoryResult mod_story_advance(const ModStoryExt*e,uint32_t active,Game*g,ModStoryState*s,int choice){
    if(!g||!s||!s->active)return MOD_STORY_REJECTED;const ModStoryDef*d=find_def(e,active,s->story);if(!d)return MOD_STORY_REJECTED;const ModStoryPage*p=page_by_id(d,s->page);if(!p||s->steps>MOD_STORY_STEPS)return MOD_STORY_REJECTED;
    unsigned available[MOD_STORY_CHOICES],n=choices(g,d,p,available);const ModStoryChoice*c=NULL;if(n){if(choice<0||(unsigned)choice>=n)return MOD_STORY_REJECTED;c=p->choices+available[choice];}else if(choice>=0)return MOD_STORY_REJECTED;
    ModStoryState next=*s;if(!queue(&next,p->effects,p->neffects)||(c&&!queue(&next,c->effects,c->neffects)))return MOD_STORY_REJECTED;
    const char*jump=c?c->next:p->next;const ModStoryPage*q=next_page(g,d,p,jump);
    if(q){if(next.steps>=MOD_STORY_STEPS)return MOD_STORY_REJECTED;strcpy(next.page,q->id);next.steps++;*s=next;return MOD_STORY_NEXT;}
    if(*jump&&!equal(jump,"end"))return MOD_STORY_REJECTED; /* locked destination */
    ModStoryResult result=commit(g,&next,d,p->shop);if(result!=MOD_STORY_REJECTED)*s=next;return result;
}
ModStoryResult mod_story_dismiss(const ModStoryExt*e,uint32_t active,Game*g,ModStoryState*s){
    if(!s||!s->active)return MOD_STORY_REJECTED;const ModStoryDef*d=find_def(e,active,s->story);if(!d){mod_story_cancel(s);return MOD_STORY_CLOSED;}
    if(!d->conversation){mod_story_cancel(s);return MOD_STORY_CLOSED;}
    const ModStoryPage*p=page_by_id(d,s->page);return commit(g,s,d,p&&p->shop);
}
