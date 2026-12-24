#include "../Tanuki/world.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{int rank,school,xp,learned,branch,tier,points,state,ok,next_tier,next_points;} SkillCase;
typedef struct{int rank,reward,bought,capacity,hearts;} PromoteCase;
typedef struct{int rank,branch,tier,kind,ok;float cost,heal,ward,shot,windup;} CastCase;
#include "fixtures/r39_mastery.h"
static bool cast(Game*g,int kind){
    static const char *src[]={"inscribe Pulse\nimpulse of self becomes 1","inscribe Mend\nmending of self becomes 1","inscribe Ward\nprotection of self becomes 1","inscribe Mirror\nreflection of self becomes 1","inscribe Vigor\nvigor of self becomes 2"};
    Spell s;SpellError e;assert(spell_compile(MANDALA,src[kind],&s,&e));return spell_cast(g,&s,&e);
}
static bool near(float a,float b){return fabsf(a-b)<.001f;}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);
    unsigned bad=0;
    for(unsigned i=0;i<sizeof skill_cases/sizeof *skill_cases;i++){
        const SkillCase *q=skill_cases+i;g->hero.rank=q->rank;
        memset(g->hero.skill_tier,0,sizeof g->hero.skill_tier);memset(g->hero.skill_practice,0,sizeof g->hero.skill_practice);
        g->hero.skill_practice[q->school][0]=q->xp;g->hero.skill_practice[q->school][1]=4;
        g->hero.skill_tier[q->school][0]=q->learned;g->hero.skill_tier[q->school][1]=q->learned?1:0;
        bool equal=magic_skill_points(g,q->school)==q->points&&magic_skill_state(g,q->school,q->branch,q->tier)==q->state;
        bool ok=magic_skill_unlock(g,q->school,q->branch,q->tier);
        if(!equal||ok!=q->ok||g->hero.skill_tier[q->school][q->branch-1]!=q->next_tier||magic_skill_points(g,q->school)!=q->next_points){
            if(bad<10)fprintf(stderr,"Skill row %u points %d/%d state %d/%d purchase %d/%d\n",i,magic_skill_points(g,q->school),q->next_points,magic_skill_state(g,q->school,q->branch,q->tier),q->state,ok,q->ok);bad++;}
    }
    for(unsigned i=0;i<sizeof promote_cases/sizeof *promote_cases;i++){
        const PromoteCase *q=promote_cases+i;g->hero.rank=1;g->hero.ink=0;g->hero.max_ink=4+q->reward;g->hero.hp=5;
        g->elemental_reward=q->reward;g->source_shop_bought[1]=q->bought;magic_promote(g,q->rank);
        if(g->hero.max_ink!=q->capacity||g->hero.ink!=q->capacity||source_hero_hearts(g)!=q->hearts||g->hero.hp!=100){fprintf(stderr,"Promote %u capacity %.1f/%d hearts %d/%d\n",i,g->hero.max_ink,q->capacity,source_hero_hearts(g),q->hearts);bad++;}
    }
    for(unsigned i=0;i<sizeof cast_cases/sizeof *cast_cases;i++){
        const CastCase *q=cast_cases+i;g->hero.rank=q->rank;g->hero.max_ink=g->hero.ink=20;g->hero.hp=100.f/(q->rank+7);
        g->hero.school=LOOM;g->hero.specialization[MANDALA]=q->branch;
        memset(g->hero.skill_tier,0,sizeof g->hero.skill_tier);
        if(q->branch)g->hero.skill_tier[MANDALA][q->branch-1]=q->tier;
        g->hero.ward_until=g->hero.mirror_until=0;memset(g->shots,0,sizeof g->shots);g->time=0;
        float wu=magic_cast_windup_for(g,MANDALA);bool ok=cast(g,q->kind);
        float heal=g->hero.hp*(q->rank+7)/100.f-1,ward=g->hero.ward_until+g->hero.mirror_until,shot=g->shots[0].active?g->shots[0].power/4:0;
        if(ok!=q->ok||!near(20-g->hero.ink,q->cost)||!near(heal,q->heal)||!near(ward,q->ward)||!near(shot,q->shot)||!near(wu,q->windup)){
            if(bad<30)fprintf(stderr,"Cast %u R%d branch %d tier %d kind %d ok %d/%d cost %.2f/%.2f heal %.2f/%.2f ward %.2f/%.2f shot %.2f/%.2f windup %.3f/%.3f\n",i,q->rank,q->branch,q->tier,q->kind,ok,q->ok,20-g->hero.ink,q->cost,heal,q->heal,ward,q->ward,shot,q->shot,wu,q->windup);bad++;}
    }
    /* Old stock pages upgrade without invalidating the save layout. */
    strcpy(g->hero.spell_slots[4],"inscribe Mending\nmending of self becomes 5");
    assert(game_save(g,"build/r39-mastery.dat")&&game_load(g,t,"build/r39-mastery.dat"));remove("build/r39-mastery.dat");
    assert(!strcmp(g->hero.spell_slots[4],"inscribe Mending\nmending of self becomes 1"));
    printf("%zu original skill purchase states; %zu promotions; %zu canonical VM casts; %u mismatches. Legacy stock page migration checked.\n",sizeof skill_cases/sizeof *skill_cases,sizeof promote_cases/sizeof *promote_cases,sizeof cast_cases/sizeof *cast_cases,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
