#include "../Tanuki/community.h"
#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/military.h"
#include "../Tanuki/life.h"
#include "../Tanuki/ecology.h"
#include "../Tanuki/landmarks.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>

typedef struct {float clock,px,pz,x,z,yaw;uint32_t mark;float at,ready;int hit,f1,f2,wolf;} MilitarySample;
typedef struct {int scenario;uint32_t guard,f1,f2,wolf,citizen;float sx,sz;MilitarySample samples[70];} MilitaryCase;
#include "fixtures/r39_military_live.h"
#define COUNT(x) (sizeof(x)/sizeof((x)[0]))
static Vec3 at(const Game *g,float x,float z){return V3(x,terrain_height(g->terrain,x,z),z);}
static bool eq(float a,float b){return fabsf(a-b)<.0025f;}
static int foe_hearts(const Game *g,const Creature *c){return c&&c->alive?(int)lroundf(c->hp/source_foe_scale(g,c)):0;}
static Creature *spawn_foe(Game *g,uint32_t id,float x){
    Creature *c=game_spawn(g,COMMA,at(g,x,0),true,false,-1);assert(c);
    unsigned i=c-g->creatures;g->source_actor_ids[i].id=id;g->source_actor_ids[i].seed=c->seed;return c;
}
static Creature *spawn_wild(Game *g,Species s,uint32_t id,float x){
    Creature *c=game_spawn(g,s,at(g,x,0),false,false,-1);assert(c);
    int i=c-g->creatures;c->habitat=1;c->eco_state=4;c->eco_health=4;c->hunger=10;c->eco_target=-1;c->eco_target_seed=0;
    g->source_wild_ids[i].seed=c->seed;g->source_wild_ids[i].id=id;g->source_wild_ids[i].born=-300;
    g->wildlife_minds[i]=(WildlifeMind){.seed=c->seed,.source_id=(uint16_t)id};
    g->wildlife_experience[i]=(WildlifeExperience){.seed=c->seed,.hp=4};c->hp=c->max_hp=16;
    return c;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    unsigned matches=0,position=0,strikes=0,health=0,checks=0,bad=0;
    for(unsigned i=0;i<COUNT(military_cases);i++){
        const MilitaryCase *a=&military_cases[i];game_init(g,t,0,TANUKI,STORY);
        ColdCitizen dormant={0};
        if(a->citizen)for(int k=0;k<g->creature_count;k++){
            Creature *c=&g->creatures[k];const ResidentLife *l=life_record(g,c);
            if(l&&resident_reference_identity(g,c,l)==a->citizen){
                dormant=(ColdCitizen){.life=*l,.town=(uint8_t)c->town,.pos=at(g,8,0),.species=(uint8_t)c->species,
                    .role=(uint8_t)c->role,.name_key=c->name_key,.job=c->job,.temperament=c->temperament};
                dormant.life.room=0;break;
            }
        }
        for(int k=0;k<g->creature_count;k++){
            g->creatures[k].alive=false;g->life[k].live=false;g->life_journey[k]=0;
        }
        g->cold_count=0;if(a->citizen){assert(dormant.life.id);g->cold_people[g->cold_count++]=dormant;}
        g->towns[0].army=8;g->towns[0].weapons=a->scenario==2?0:12;
        g->towns[0].alarm_until=a->scenario==1||a->scenario==2?100:-1;
        Creature *guard=game_spawn_existing(g,FOX,at(g,a->sx,a->sz),false,true,0);assert(guard);
        guard->citizen=guard->soldier=guard->handborn=true;guard->role=0;guard->hp=guard->max_hp=32;guard->yaw=0;
        assert(source_actor_identity(g,guard)==a->guard);
        SourceMilitaryGuard *m=&g->source_military_guards[0][0];*m=(SourceMilitaryGuard){0};military_guard_restore(g,guard);
        Creature *f1=NULL,*f2=NULL,*wolf=NULL;
        if(a->scenario==3){f1=spawn_foe(g,a->f1,1.7f);f2=spawn_foe(g,a->f2,.6f);}
        if(a->scenario==4){
            wolf=spawn_wild(g,WOLF,a->wolf,1.5f);f1=spawn_wild(g,FOX,a->f1,.5f);
            g->source_wild_citizen_target[wolf-g->creatures]=dormant.life.id;
            f1->eco_target=(int16_t)(wolf-g->creatures);f1->eco_target_seed=wolf->seed;
        }
        for(unsigned k=0;k<COUNT(a->samples);k++){
            const MilitarySample *r=&a->samples[k];g->time=r->clock;g->hero.body.pos=at(g,r->px,r->pz);
            g->hero.hp=100;g->combat.invulnerable_until=0;g->hero.dodge=0;
            military_live_step(g,.05f);
            uint32_t mark=m->striking?(m->target_player?UINT32_MAX:m->target_id):0;
            bool p=xzdist(guard->body.pos,V3(r->x,0,r->z))<.04f&&fabsf(remainderf(guard->yaw-r->yaw,LEAF_TAU))<.02f;
            bool s=mark==r->mark&&eq(m->ready,r->ready)&&(!mark||eq(m->strike_at,r->at));
            int hit=(int)lroundf((100-g->hero.hp)*source_hero_hearts(g)/100.f);
            int hp1=a->scenario==4?(f1&&f1->alive?f1->eco_health:0):foe_hearts(g,f1);
            int hp2=foe_hearts(g,f2),whp=wolf&&wolf->alive?wolf->eco_health:0;
            bool h=hit==r->hit&&hp1==r->f1&&hp2==r->f2&&whp==r->wolf;
            position+=p;strikes+=s;health+=h;matches+=p&&s&&h;checks++;
            if(!(p&&s&&h)&&bad++<12)fprintf(stderr,"scenario %d step %u: pos %.3f %.3f yaw %.3f vs %.3f %.3f %.3f; mark %u/ %u ready %.2f/%.2f hp hit %d/%d f1 %d/%d f2 %d/%d wolf %d/%d\n",
                a->scenario,k,guard->body.pos.x,guard->body.pos.z,guard->yaw,r->x,r->z,r->yaw,mark,r->mark,m->ready,r->ready,hit,r->hit,hp1,r->f1,hp2,r->f2,whp,r->wolf);
        }
        if(a->scenario==4){
            /* Indoor dormant target is not a dangerous wildlife hunt. */
            g->cold_people[0].life.room=1;
            wolf->alive=true;wolf->eco_state=4;wolf->eco_health=4;g->source_wild_citizen_target[wolf-g->creatures]=dormant.life.id;
            g->wildlife_experience[wolf-g->creatures].hp=4;
            m->striking=false;m->ready=-1;g->time=15;
            guard->body.pos=at(g,0,0);wolf->body.pos=at(g,1,0);military_live_step(g,.05f);assert(!m->striking);
        }
    }
    printf("Military live original source: %u/%u full frames (%u positions, %u marked windup/cooldown, %u damage).\n",matches,checks,position,strikes,health);
    /* Persistent, source-marked target survives inactive aggregate guard
       slots and the save format. Significance and active arena freeze it. */
    game_init(g,t,0,TANUKI,STORY);
    for(int i=0;i<g->creature_count;i++){g->creatures[i].alive=false;g->life[i].live=false;}
    g->towns[0].army=8;g->towns[0].weapons=12;g->towns[0].alarm_until=100;
    Creature *c=game_spawn_existing(g,FOX,at(g,0,0),false,true,0);assert(c);int slot=c-g->creatures;
    c->citizen=c->soldier=true;c->role=0;c->yaw=0;c->hp=c->max_hp=32;SourceMilitaryGuard *m=&g->source_military_guards[0][0];*m=(SourceMilitaryGuard){0};
    g->time=10;g->hero.body.pos=at(g,1.5f,0);military_live_step(g,.05f);assert(m->striking&&m->target_player);
    const float due=m->strike_at;
    g->time=11;g->hero.body.pos=at(g,92,0);military_live_step(g,.05f);assert(m->striking&&m->strike_at==due);
    g->hero.body.pos=at(g,1.5f,0);g->ring_started=1;military_live_step(g,.05f);assert(m->striking);g->ring_started=0;
    military_guard_capture(g,c);c->alive=false;Creature *respawn=game_spawn_existing(g,FOX,at(g,6,7),false,true,0);assert(respawn);
    respawn->citizen=respawn->soldier=true;respawn->role=0;respawn->hp=respawn->max_hp=32;military_guard_restore(g,respawn);
    assert(xzdist(respawn->body.pos,V3(0,0,0))<.001f&&m->striking);
    slot=respawn-g->creatures;
    assert(game_save(g,"build/r39-military-live.dat")&&game_load(g,t,"build/r39-military-live.dat"));
    assert(m->striking&&m->strike_at==due&&g->creatures[slot].alive);
    /* Prefix v62 has no carried military state. Recover the live guard's
       actual saved position rather than regenerating his authored post. */
    g->creatures[slot].body.pos=at(g,17,21);g->creatures[slot].yaw=.7f;
    typedef struct {char magic[8];uint32_t version,seed,size;} Header;
    Header h={{'T','A','N','U','K','I','C',0},62,g->seed,(uint32_t)offsetof(Game,source_military_guards)};
    FILE *old=fopen("build/r39-military-v62.dat","wb");assert(old);
    assert(fwrite(&h,sizeof h,1,old)==1&&fwrite(g,h.size,1,old)==1&&fclose(old)==0);
    assert(game_load(g,t,"build/r39-military-v62.dat"));
    assert(m->initialized&&!m->striking&&xzdist(m->pos,V3(17,0,21))<.001f&&eq(m->yaw,.7f));
    /* Source non-poise windup can be interrupted by a guard even when
       the hero is distant. The player's melee stun radius is irrelevant. */
    respawn=&g->creatures[slot];respawn->body.pos=at(g,0,0);g->towns[0].alarm_until=-1;
    g->hero.body.pos=at(g,0,40);g->time=20;m->ready=-1;m->striking=false;
    Creature *distant=spawn_foe(g,1900,1.5f);distant->attack=.2f;
    g->time=22;military_live_step(g,.05f);assert(m->striking&&m->target_id==1900);
    g->time=22.45f;military_live_step(g,.05f);
    assert(distant->alive&&distant->attack==0&&distant->recover>=.299f);
    puts("Military relevance, sealed arena, indoor wildlife exclusion, distant foe stun, role respawn and v63/v62 save migration pass.");
    remove("build/r39-military-live.dat");remove("build/r39-military-v62.dat");
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
