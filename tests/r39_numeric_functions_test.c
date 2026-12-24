#include "../Tanuki/magic.h"
#include "../Tanuki/reference_terrain.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int a,b,value;} NumericCase;
typedef struct {int n,mask,any,all,count,sum,fold;} GroupCase;
#include "fixtures/r39_numeric_functions.h"
static bool cast(Game *g,const char *text){
    Spell s;SpellError e;if(!spell_compile(MANDALA,text,&s,&e)){
        fprintf(stderr,"Compile failed: %s\n%s\n",e.message,text);abort();
    }
    bool ok=spell_cast(g,&s,&e);if(!ok)fprintf(stderr,"Cast rejected: %s\n",e.message);return ok;
}
static void expected(Game *g,const char *text,int want){
    Spell s;SpellError e;SpellPreview p;g->notice[0]=0;
    if(!spell_compile(MANDALA,text,&s,&e)||!spell_preview(g,&s,&p,&e)){fprintf(stderr,"%s: %s\n",text,e.message);abort();}
    float value=0;
    if(sscanf(p.notice,"Computed: %f",&value)!=1||fabsf(value-want)>.0001f){
        fprintf(stderr,"%s => %s expected %d\n",text,p.notice,want);abort();
    }
    assert(cast(g,text));
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    g->hero.rank=5;g->hero.ink=g->hero.max_ink=20;g->creature_count=0;
    char text[1024];unsigned tested=0;
    for(size_t i=0;i<sizeof numeric_cases/sizeof *numeric_cases;i++){
        const NumericCase *q=numeric_cases+i;
        snprintf(text,sizeof text,"inscribe Compute\ndefine square(x) as x * x\ndefine score(x,y) as square(x) + y\nsay score(%d,%d)",q->a,q->b);
        expected(g,text,q->value);tested++;
    }
    const char *defs="inscribe Groups\ndefine positive(x) as x above 0\ndefine weight(x) as x * x + 2\ndefine step(a,x) as a * 2 + x\n";
    const char *ops[]={"any-of(positive, radiance of all-lanterns)","all-of(positive, radiance of all-lanterns)","count-if(positive, radiance of all-lanterns)","sum-of(weight, radiance of all-lanterns)","fold-of(step, 3, radiance of all-lanterns)"};
    for(size_t i=0;i<sizeof group_cases/sizeof *group_cases;i++){
        const GroupCase *q=group_cases+i;g->object_count=q->n;
        for(int j=0;j<q->n;j++)g->objects[j]=(WorldObject){.active=true,.kind=OBJECT_LANTERN,.radiance=(q->mask>>j)&1,.body={.pos=vadd(g->hero.body.pos,V3(j+1,0,0))}};
        const int values[]={q->any,q->all,q->count,q->sum,q->fold};
        for(int j=0;j<5;j++){snprintf(text,sizeof text,"%ssay %s",defs,ops[j]);expected(g,text,values[j]);tested++;}
    }
    const char *collection_code[]={
        "say sum(range(1,8))","say length(append(list(1,2),list(3,4)))","say first(reverse(list(2,3,5)))","say nth(2,range(4,9))",
        "say sum(take(3,range(1,10)))","say sum(drop(2,range(1,6)))","say length(rest(cons(7,list(2,3))))","say last(list(3,7,9))",
        "say empty(list())","say member(4,range(1,6))",
        "define double(n) as n * 2\nsay sum(map(function-value(double),range(1,6)))",
        "define high(n) as n above 2\nsay length(filter(function-value(high),range(0,6)))",
        "define high(n) as n above 3\nsay find(function-value(high),range(1,7))",
        "define five(n) as n equals 5\nsay any(function-value(five),range(1,7))",
        "define positive(n) as n above 0\nsay all(function-value(positive),range(1,7))",
        "define plus(a,n) as a + n\nsay fold(function-value(plus),5,range(1,6))",
        "define negative(n) as 0 - n\nsay first(sort-by(function-value(negative),range(1,5)))",
        "define fact(n) as if-value(n below 2, 1, n * fact(n - 1))\nsay fact(5)",
        "define triple(n) as n * 3\nremember f as function-value(triple)\nsay call(f,7)",
        "say length(list(list(1,2),list(3,4)))","say sum(nth(1,list(list(1,2),list(3,4))))",
        "remember offset as 7\nremember f as lambda(x,offset + x)\nchange offset to 90\nsay call(f,5)",
        "define maker(a) as lambda(b,a + b)\nremember f as maker(6)\nsay call(f,4)",
        "remember a as 3\nremember maker as lambda(b,lambda(c,a + b + c))\nsay call(call(maker,4),5)",
        "say sum(map(lambda(x,x * 4),list(2,3,4)))"
    };
    assert(sizeof collection_code/sizeof *collection_code==sizeof collection_results/sizeof *collection_results);
    for(size_t k=0;k<sizeof collection_results/sizeof *collection_results;k++){
        snprintf(text,sizeof text,"inscribe Collections\n%s",collection_code[k]);expected(g,text,collection_results[k]);tested++;
    }
    g->object_count=3;
    for(int j=0;j<3;j++)g->objects[j]=(WorldObject){.active=true,.kind=OBJECT_LANTERN,.radiance=j==1,.body={.pos=vadd(g->hero.body.pos,V3(j+1,0,0))}};
    assert(cast(g,"inscribe Choose\ndefine dark(x) as value-of(x,radiance) equals 0\nremember lanterns as subjects(all-lanterns)\nremember darkones as filter(function-value(dark),lanterns)\nchoose target from last(darkones)\nradiance of target becomes 1"));
    assert(g->objects[0].radiance==0&&g->objects[1].radiance==1&&g->objects[2].radiance==1);
    expected(g,"inscribe Predicate\nsay is-kind(subject(nearest-lantern),lantern)",1);
    expected(g,"inscribe Predicate\nsay has-field(subject(nearest-lantern),radiance)",0);
    assert(cast(g,"inscribe Prepare\nword light-target(ref)\n choose lamp from ref\n radiance of lamp becomes 1\nend\nremember page as page-value(effect-value(light-target),subject(nearest-lantern))\nperform page"));
    assert(g->objects[0].radiance==1);
    expected(g,"inscribe Empty\nsay not(first(list()))",1);
    expected(g,"inscribe Iterate\nremember total-value as 0\nfor each n from range(1,6)\n change total-value to total-value + n\nend\nsay total-value",15);
    expected(g,"inscribe Repeat\nremember result as 0\nrepeat length(range(5)) times\n change result to result + 2\nend\nsay result",10);
    expected(g,"inscribe While\nremember n as 0\nwhile n below 20\n change n to n + 1\nend\nsay n",20);
    assert(!cast(g,"inscribe Escape\nfor each n from list(1,2)\n say n\nend\nsay n"));
    assert(!cast(g,"inscribe Oversize\nsay length(range(201))"));
    assert(!cast(g,"inscribe Type\nsay sum(list(1,list(2)))"));
    expected(g,"inscribe Zero\ndefine eight() as 8\nsay eight()",8);
    expected(g,"inscribe Three\ndefine mix(a,b,c) as a + b * c\nsay mix(2,3,4)",14);
    expected(g,"inscribe Lazy\ndefine safe(x) as x equals 0 or 1 / x above 0\nsay safe(0)",1);
    assert(g->hero.ink==20);
    Spell s;SpellError e;
    assert(!cast(g,"inscribe Bad\ndefine forever(x) as forever(x)\nsay forever(1)"));
    assert(!spell_compile(MANDALA,"inscribe Bad\ndefine bad(x) as x + secret\nsay bad(1)",&s,&e));
    assert(!spell_compile(MANDALA,"inscribe Bad\ndefine bad(x,x) as x\nsay bad(1,1)",&s,&e));
    assert(!spell_compile(MANDALA,"inscribe Bad\ndefine f(x) as x\nsay f(1,2)",&s,&e));
    g->hero.rank=2;assert(!cast(g,"inscribe Locked\ndefine twice(x) as 2 * x\nsay twice(2)"));
    g->hero.rank=3;assert(!cast(g,"inscribe Locked\ndefine f(x) as x\nsay any-of(f, radiance of all-lanterns)"));
    g->hero.rank=5;
    g->object_count=13;for(int j=0;j<13;j++)g->objects[j]=(WorldObject){.active=true,.kind=OBJECT_LANTERN,.body={.pos=g->hero.body.pos}};
    assert(!cast(g,"inscribe Crowd\ndefine f(x) as x\nsay sum-of(f, radiance of all-lanterns)"));
    assert(!cast(g,"inscribe Rollback\ndefine bad(x) as 1 / x\ngravity-percent of self becomes 65\nsay bad(0)"));
    assert(g->hero.body.gravity_scale==1&&g->hero.ink==20);
    strcpy(text,"inscribe Budget\ndefine f0(x) as x + 1\n");
    for(int k=1;k<8;k++){char buf[100];snprintf(buf,sizeof buf,"define f%d(x) as f%d(x) + f%d(x)\n",k,k-1,k-1);strcat(text,buf);}
    strcat(text,"say f7(1)");assert(!cast(g,text));assert(g->hero.ink==20);
    g->hero.rank=5;
    int library=spell_page_put(&g->hero,"Math",MANDALA,"inscribe Math\ndefine twice(x) as x * 2",false,&e);assert(library>=0);
    const char *using_library="inscribe UseMath\nimport Math\nsay twice(7)";
    SpellPreview report;g->notice[0]=0;
    assert(spell_compile_with_library(&g->hero,MANDALA,using_library,&s,&e)&&spell_preview(g,&s,&report,&e)&&!strcmp(report.notice,"Computed: 14"));
    assert(spell_page_put(&g->hero,"Danger",MANDALA,"inscribe Danger\nsend ink with 1 across 12",false,&e)>=0);
    assert(!spell_compile_with_library(&g->hero,MANDALA,"inscribe Bad\nimport Danger\nsay 0",&s,&e));
    assert(game_save(g,"build/r39-function-library.dat")&&game_load(g,t,"build/r39-function-library.dat"));
    assert(spell_compile_with_library(&g->hero,MANDALA,using_library,&s,&e));
    assert(spell_page_remove(&g->hero,library));
    assert(!spell_compile_with_library(&g->hero,MANDALA,using_library,&s,&e));
    printf("R39 numeric VM: %u actual source comparisons; nested calls, short circuit, rank and fuel gates, transactional rollback.\n",tested);
    free(g);free(t);reference_terrain_close();
}
