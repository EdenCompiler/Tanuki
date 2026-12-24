#include "mod_lessons.h"
#include "magic.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool bad(ModExtParser*p,const char*s){return p->fail(p->state,s);}
static bool take(ModExtParser*p,const char*s){if(*p->quoted||strcmp(p->token,s))return false;p->next(p->state);return true;}
static bool want(ModExtParser*p,const char*s){return take(p,s)||bad(p,s);}
static bool part_id(const char *s){if(!s||!*s)return false;for(;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='_'&&*s!='-')return false;return true;}
static bool full_id(const char *s){const char *dot=s?strchr(s,'.'):NULL;if(!dot||dot==s||!part_id(dot+1)||strlen(s)>=48)return false;for(const char*p=s;p<dot;p++)if(!isalnum((unsigned char)*p)&&*p!='_'&&*p!='-')return false;return true;}
static bool word(ModExtParser*p,char *out,size_t cap,bool quote){if(*p->quoted!=quote||strlen(p->token)>=cap||(!quote&&!part_id(p->token)))return bad(p,"Invalid lesson name or string");strcpy(out,p->token);p->next(p->state);return true;}
static bool number(ModExtParser*p,float lo,float hi,float*out){char *end;float n=strtof(p->token,&end);if(*p->quoted||end==p->token||*end||!isfinite(n)||n<lo||n>hi)return bad(p,"Invalid lesson number");*out=n;p->next(p->state);return true;}
static bool point(ModExtParser*p,float*x,float*z){return want(p,"(")&&number(p,-40,40,x)&&want(p,",")&&number(p,-40,40,z)&&want(p,")");}
static int keyword(ModExtParser*p,const char*const*names,unsigned count){if(*p->quoted)return -1;for(unsigned k=0;k<count;k++)if(!strcmp(p->token,names[k])){p->next(p->state);return (int)k;}return -1;}
static bool parse_prop(ModExtParser*p,ModLessonProp*out){
    static const char *names[]={"lantern","sprout","stone","plinth","pool","dummy","guide"};
    int kind=keyword(p,names,sizeof names/sizeof *names);if(kind<0)return bad(p,"Unknown practice prop");
    out->kind=(ModLessonPropKind)kind;return point(p,&out->x,&out->z);
}
static bool parse_action(ModExtParser*p,ModLessonStep*s){
    if(s->action_count>=MOD_LESSON_ACTIONS)return bad(p,"Lesson setup limit");
    static const char *names[]={"refill","darken","shield","hurt","drain","prop"};
    int kind=keyword(p,names,sizeof names/sizeof *names);if(kind<0)return bad(p,"Unknown lesson begin action");
    ModLessonAction a={.kind=(ModLessonActionKind)kind};if(kind==LESSON_SPAWN&&!parse_prop(p,&a.prop))return false;
    s->actions[s->action_count++]=a;return true;
}
static bool parse_condition(ModExtParser*p,ModLessonStep*s){
    if(s->condition_count>=MOD_LESSON_CONDITIONS)return bad(p,"Lesson predicate limit");
    static const char *names[]={"event","near","speed","elapsed","look","jump","roll","combo","hit","guard-broken","lit","all-lit","draft-matches","cast-matches","rice-used","ink-used","field-count"};
    int kind=keyword(p,names,sizeof names/sizeof *names);if(kind<0)return bad(p,"Unknown lesson completion predicate");
    ModLessonCondition c={.kind=(ModLessonConditionKind)kind};
    if(kind==LESSON_EVENT){
        static const char *events[]={"talk","hint","rewind","cast","cast-failed","preview","undo","redo","slot","page"};
        int k=keyword(p,events,sizeof events/sizeof *events);if(k<0)return bad(p,"Unknown lesson event");c.events=1u<<k;
    }else if(kind==LESSON_NEAR){
        if(!want(p,"(")||!number(p,-40,40,&c.x)||!want(p,",")||!number(p,-40,40,&c.z)||!want(p,",")||!number(p,.1f,12,&c.value)||!want(p,")"))return false;
    }else if(kind==LESSON_SPEED||kind==LESSON_LOOK||kind==LESSON_ELAPSED||kind==LESSON_FIELD_COUNT){
        float hi=kind==LESSON_SPEED?25:kind==LESSON_LOOK?3.14f:kind==LESSON_ELAPSED?60:MAX_FIELDS;
        if(!number(p,kind==LESSON_FIELD_COUNT?1:.1f,hi,&c.value))return false;
        if(kind==LESSON_FIELD_COUNT&&floorf(c.value)!=c.value)return bad(p,"Field count must be an integer");
    }
    s->conditions[s->condition_count++]=c;return true;
}
static bool parse_step(ModExtParser*p,ModLesson*l){
    if(l->step_count>=MOD_LESSON_STEPS)return bad(p,"Lesson step limit");
    ModLessonStep s={.school=MANDALA,.modes=(1u<<TRAIN_PLAY)|(1u<<TRAIN_DRAW)|(1u<<TRAIN_JOURNAL)|(1u<<TRAIN_MAP)|(1u<<TRAIN_OTHER)};
    if(!word(p,s.id,sizeof s.id,false)||!want(p,"{"))return false;
    while(!take(p,"}")){
        if(take(p,"text")){if(!want(p,"=")||!word(p,s.text,sizeof s.text,true))return false;}
        else if(take(p,"keys")){if(!want(p,"=")||!word(p,s.keys,sizeof s.keys,true))return false;}
        else if(take(p,"recipe")){if(!want(p,"=")||!word(p,s.recipe,sizeof s.recipe,true))return false;}
        else if(take(p,"cheer")){if(!want(p,"=")||!word(p,s.cheer,sizeof s.cheer,true))return false;}
        else if(take(p,"school")){if(!want(p,"="))return false;if(take(p,"mandala"))s.school=MANDALA;else if(take(p,"loom"))s.school=LOOM;else return bad(p,"Unknown lesson recipe school");}
        else if(take(p,"mode")){if(!want(p,"="))return false;static const char*names[]={"play","draw","journal","map","pause","other","any"};int k=keyword(p,names,7);if(k<0)return bad(p,"Unknown lesson mode");s.modes=k==6?63u:1u<<k;}
        else if(take(p,"marker")){if(!want(p,"=")||!point(p,&s.marker.x,&s.marker.z))return false;s.has_marker=true;}
        else if(take(p,"begin")){if(!parse_action(p,&s))return false;}
        else if(take(p,"done")){if(!parse_condition(p,&s))return false;}
        else return bad(p,"Unknown lesson step field");
        if(!want(p,";"))return false;
    }
    if(!s.text[0]||!s.condition_count)return bad(p,"Each lesson step needs text and a completion predicate");
    if(!s.cheer[0])strcpy(s.cheer,"Well done.");
    for(unsigned k=0;k<s.condition_count;k++)if((s.conditions[k].kind==LESSON_DRAFT||s.conditions[k].kind==LESSON_CAST)&&!s.recipe[0])return bad(p,"Recipe predicate requires a recipe");
    if(s.recipe[0]){Spell check;SpellError e;if(!spell_compile(s.school,s.recipe,&check,&e))return bad(p,e.message);}
    for(unsigned k=0;k<l->step_count;k++)if(!strcmp(l->steps[k].id,s.id))return bad(p,"Duplicate step name");
    l->steps[l->step_count++]=s;return true;
}
bool mod_lesson_parse(ModLessonRegistry*r,const char*mod,int owner,ModExtParser*p){
    if(!r||!mod||owner<0||owner>=32||!p)return false;
    if(r->count>=MOD_LESSONS)return bad(p,"Custom lesson limit");
    ModLesson *l=calloc(1,sizeof *l);if(!l)return bad(p,"Cannot allocate lesson");
    char local[40];bool ok=word(p,local,sizeof local,false)&&strlen(mod)+strlen(local)+2<=48;
    if(ok){snprintf(l->id,sizeof l->id,"%s.%s",mod,local);l->owner=owner;ok=want(p,"{");}
    else bad(p,"Invalid qualified lesson ID");
    while(ok&&!take(p,"}")){
        if(take(p,"title")){ok=want(p,"=")&&word(p,l->title,sizeof l->title,true)&&want(p,";");}
        else if(take(p,"description")){ok=want(p,"=")&&word(p,l->blurb,sizeof l->blurb,true)&&want(p,";");}
        else if(take(p,"prop")){if(l->prop_count>=MOD_LESSON_PROPS)ok=bad(p,"Lesson prop limit");else {ok=parse_prop(p,&l->props[l->prop_count])&&want(p,";");if(ok)++l->prop_count;}}
        else if(take(p,"step"))ok=parse_step(p,l);
        else ok=bad(p,"Unknown lesson declaration");
    }
    if(ok&&(!l->title[0]||!l->step_count))ok=bad(p,"Lesson needs a title and at least one step");
    for(unsigned k=0;ok&&k<r->count;k++)if(!strcmp(r->lessons[k].id,l->id))ok=bad(p,"Duplicate lesson ID");
    if(ok)r->lessons[r->count++]=*l;
    free(l);return ok;
}
static bool enabled(const ModLesson*l,uint32_t active){return l->owner>=0&&l->owner<32&&(active&(UINT32_C(1)<<l->owner));}
unsigned mod_lesson_count(const ModLessonRegistry*r,uint32_t active){unsigned count=0;if(r)for(unsigned k=0;k<r->count&&k<MOD_LESSONS;k++)count+=enabled(r->lessons+k,active);return count;}
const ModLesson *mod_lesson_at(const ModLessonRegistry*r,uint32_t active,unsigned ordinal){if(r)for(unsigned k=0;k<r->count&&k<MOD_LESSONS;k++)if(enabled(r->lessons+k,active)){if(!ordinal)return r->lessons+k;ordinal--;}return NULL;}
const ModLesson *mod_lesson_find(const ModLessonRegistry*r,uint32_t active,const char *id){if(r&&id)for(unsigned k=0;k<r->count&&k<MOD_LESSONS;k++)if(enabled(r->lessons+k,active)&&!strcmp(r->lessons[k].id,id))return r->lessons+k;return NULL;}
bool mod_lesson_progress_valid(const ModLessonProgress*p){if(!p||p->count>MOD_LESSON_DONE)return false;for(unsigned k=0;k<p->count;k++){if(!memchr(p->ids[k],0,sizeof p->ids[k])||!full_id(p->ids[k]))return false;for(unsigned j=0;j<k;j++)if(!strcmp(p->ids[k],p->ids[j]))return false;}return true;}
bool mod_lesson_completed(const ModLessonProgress*p,const char*id){if(!p||!id)return false;for(unsigned k=0;k<p->count&&k<MOD_LESSON_DONE;k++)if(!strcmp(p->ids[k],id))return true;return false;}
bool mod_lesson_progress_mark(ModLessonProgress*p,const char*id){if(!p||!full_id(id)||p->count>MOD_LESSON_DONE)return false;if(mod_lesson_completed(p,id))return true;if(p->count==MOD_LESSON_DONE)return false;strcpy(p->ids[p->count++],id);return true;}
void mod_lesson_progress_merge(ModLessonProgress*to,const ModLessonProgress*from){if(!to||!mod_lesson_progress_valid(from))return;for(unsigned k=0;k<from->count;k++)mod_lesson_progress_mark(to,from->ids[k]);}
