#include "mod_spell_ext.h"
#include "mandala.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
static bool bad(ModExtParser *p,const char *s){return p->fail(p->state,s);}
static bool take(ModExtParser *p,const char *s){if(*p->quoted||strcmp(p->token,s))return false;p->next(p->state);return true;}
static bool want(ModExtParser *p,const char *s){return take(p,s)||bad(p,s);}
static bool same(const char *a,const char *b,size_t n){
    if(strlen(a)!=n)return false;for(size_t i=0;i<n;i++)if(tolower((unsigned char)a[i])!=tolower((unsigned char)b[i]))return false;return true;
}
int mod_spell_ext_find(const ModSpellExtRegistry *r,uint32_t active,School school,const char *id,size_t n){
    if(!r||!id||!n||n>=48)return -1;
    for(unsigned k=0;k<r->count&&k<MOD_SPELL_LIBRARIES;k++){
        const ModSpellLibrary*l=r->libraries+k;
        if(l->owner>=0&&l->owner<32&&(active&(UINT32_C(1)<<l->owner))&&school==l->school&&same(l->id,id,n))return (int)k;
    }
    return -1;
}
bool mod_spell_ext_parse(ModSpellExtRegistry *r,const char *mod_id,int owner,ModExtParser *p){
    if(!r||!mod_id||!p||owner<0||owner>=32)return false;
    if(r->count>=MOD_SPELL_LIBRARIES)return bad(p,"Mod spell library limit");
    if(*p->quoted||!p->token[0]||strlen(mod_id)+strlen(p->token)+2>48)return bad(p,"Invalid library identifier");
    for(const char *s=p->token;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='_'&&*s!='-')return bad(p,"Invalid library identifier");
    ModSpellLibrary l={.owner=owner};snprintf(l.id,sizeof l.id,"%s.%s",mod_id,p->token);
    p->next(p->state);if(!want(p,"{")||!want(p,"school")||!want(p,"="))return false;
    if(take(p,"mandala"))l.school=MANDALA;else if(take(p,"loom"))l.school=LOOM;else return bad(p,"Library school must be mandala or loom");
    if(!want(p,";")||!want(p,"source")||!want(p,"="))return false;
    if(!*p->quoted||strlen(p->token)>=sizeof l.source)return bad(p,"Expected bounded native spell source");
    memcpy(l.source,p->token,strlen(p->token)+1);p->next(p->state);
    if(!want(p,";")||!want(p,"}"))return false;
    if((l.school==MANDALA&&mandala_legacy(l.source))||(l.school==LOOM&&!loom_program_source(l.source)))return bad(p,"Use native inscribe/weave library declarations");
    for(unsigned k=0;k<r->count;k++)if(same(r->libraries[k].id,l.id,strlen(l.id)))return bad(p,"Duplicate mod spell library");
    /* Independently compile declarations once, without implicit imports or
       access to any runtime registry. This is a closed pure module. */
    Spell check;SpellError e;
    if(!spell_compile(l.school,l.source,&check,&e))return bad(p,e.message);
    if(!spell_is_library(&check))return bad(p,"A spell library may only define functions and effect words");
    r->libraries[r->count++]=l;return true;
}
