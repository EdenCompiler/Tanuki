#include "../Tanuki/bestiary.h"
#include "../Tanuki/world.h"
#include "../Tanuki/combat.h"
#include "../Tanuki/foe_ai.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/landmarks.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{Species species;int tick;float time,px,pz;int damage,close,phase,attack,stage,hp,shield;float x,z;int shots,brood,index;} ReplayFrame;
#include "fixtures/r39_boss_replay.h"
#define COUNT(a) (sizeof(a)/sizeof*(a))
static int brood(Game*g,Creature*c){int n=0;for(int i=0;i<g->creature_count;i++)if(g->creatures[i].alive&&g->creatures[i].minion&&g->creatures[i].owner_seed==c->seed)n++;return n;}
int main(void){
    Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(g&&t);
    unsigned bad=0,completed=0;Creature*c=NULL;
    for(size_t i=0;i<COUNT(frames);i++){const ReplayFrame*q=frames+i;if(q->tick==1){
        memset(g,0,sizeof*g);memset(t,0,sizeof*t);g->terrain=t;t->reference_grid=true;t->reference_cells=360;g->mode=STORY;g->gravity=1;g->hero.rank=5;g->rng=123;
        g->hero.body.mass=1;g->hero.body.radius=.5f;g->hero.body.grounded=true;g->hero.body.pos=V3(0,0,0);
        c=game_spawn(g,q->species,V3(0,0,0),true,false,-1);assert(c);c->role=0;
        beast_source_emerged(g,c);
    }
        g->time=q->time;g->hero.body.pos=V3(q->px,0,q->pz);g->hero.body.velocity=V3(0,0,0);g->hero.hp=100;
        g->combat.invulnerable_until=0;g->combat.hurt_until=0;g->combat.rolling=false;g->combat.slashing=false;g->hero.dodge=0;
        if(q->damage)game_damage_status_limit(g,c,4*q->damage,DAMAGE_PIERCE,4*q->damage);
        if(q->close){g->hero.body.pos=c->body.pos;assert(beast_close_gaping(g,20));g->hero.body.pos=V3(q->px,0,q->pz);}
        if(c->alive){Vec3 desired;float speed;assert(beast_step(g,c,.05f,&desired,&speed));}
        int shots=0;for(int j=0;j<MAX_PROJECTILES;j++)if(g->shots[j].active){shots++;foe_ai_shot_done(g,j,FOE_IGNORED);g->shots[j].active=false;}
        int phase=beast_source_phase(g,c),hp=(int)roundf(c->hp/source_foe_scale(g,c));SourceBossRuntime*b=g->source_boss+(c-g->creatures);
        int n=brood(g,c);bool ok=phase==q->phase&&hp==q->hp&&c->combat_stage==q->stage&&c->shield==q->shield&&
            ((q->species==GREAT_ASTERISK||q->species==AMPERSAND)||(q->phase!=BOSS_WINDUP&&q->phase!=BOSS_STRIKE)||c->attack_kind==q->attack)&&
            fabsf(c->body.pos.x-q->x)<.002&&fabsf(c->body.pos.z-q->z)<.002&&shots==q->shots&&
            (q->phase==BOSS_DYING||n==q->brood)&&(q->species==OPEN_PARENTHESIS||q->species==GREAT_ASTERISK||q->species==AMPERSAND||b->attack_count==(unsigned)q->index);
        if(!ok){if(bad<20)fprintf(stderr,"row %zu %d tick %d phase %d/%d attack %d/%d hp %d/%d stage %d/%d shield %d/%d pos %.3f %.3f/%.3f %.3f shots %d/%d brood %d/%d index %u/%d\n",i,q->species,q->tick,phase,q->phase,c->attack_kind,q->attack,hp,q->hp,c->combat_stage,q->stage,c->shield,q->shield,c->body.pos.x,c->body.pos.z,q->x,q->z,shots,q->shots,n,q->brood,b->attack_count,q->index);bad++;}
        if(phase==BOSS_DYING&&q->phase==BOSS_DYING)completed++;
    }
    printf("%zu complete source encounter ticks across seven guardians; %u mismatches, %u victories.\n",COUNT(frames),bad,completed);
    assert(!bad&&completed==7);
    assert(reference_terrain_open("assets/reference-terrain.ltg"));game_init(g,t,0,TANUKI,STORY);
    g->time=20;Creature *red=game_spawn(g,REDACTOR,V3(0,0,20),true,false,-1);assert(red);
    int slot=(int)(red-g->creatures);beast_source_emerged(g,red);g->hero.body.pos=vadd(red->body.pos,V3(0,0,3));Vec3 desired;float speed;
    assert(beast_step(g,red,.05f,&desired,&speed)&&beast_source_phase(g,red)==BOSS_WINDUP);
    SourceBossRuntime phase=g->source_boss[slot];assert(game_save(g,"build/r150-boss.dat")&&game_load(g,t,"build/r150-boss.dat"));
    remove("build/r150-boss.dat");red=g->creatures+slot;
    assert(g->source_boss[slot].id==phase.id&&g->source_boss[slot].at==phase.at&&beast_source_phase(g,red)==BOSS_WINDUP);
    g->time+=red->attack_duration+.01f;assert(beast_step(g,red,.05f,&desired,&speed)&&beast_source_phase(g,red)==BOSS_STRIKE);
    // Complete the eight-headed encounter through real damage, gape, SEAL,
    // wave transitions, ring payout, and the original body death interval.
    game_init(g,t,0,TANUKI,STORY);g->shrine_solved=255;g->source_story_flags=3;g->ring_cleared=0xffffu&~(1u<<6);g->hero.rank=5;
    const InkRingDef*r=ink_rings+6;Vec3 center=V3(r->x,terrain_height(t,r->x,r->z),r->z);g->hero.body.pos=center;g->time=10;landmarks_tick(g);
    int seals=0;for(int wave=1;wave<=3;wave++){
        assert(g->ring_wave[6]==wave);
        for(int j=0;j<g->creature_count;j++){
            Creature*h=g->creatures+j;if(!h->alive||h->species!=OPEN_PARENTHESIS||h->shrine!=38)continue;
            game_damage_status(g,h,400,DAMAGE_PIERCE);assert(h->gape>0&&h->alive);
            g->hero.body.pos=h->body.pos;assert(beast_close_gaping(g,.5f)&&!h->alive);seals++;
        }
        g->hero.body.pos=center;landmarks_tick(g);g->time+=1.41f;landmarks_tick(g);
    }
    assert(seals==8&&(g->ring_cleared&(1u<<6))&&g->deeds.won);
    Creature*body=NULL;for(int j=0;j<g->creature_count;j++)if(g->creatures[j].alive&&g->creatures[j].species==KAKKO_BODY)body=g->creatures+j;
    assert(body);float at=g->source_boss[body-g->creatures].at;g->time=at+2.5f;beast_step(g,body,.05f,&desired,&speed);assert(body->alive);
    g->time+=.01f;beast_step(g,body,.05f,&desired,&speed);assert(!body->alive);
    printf("Saved mid-windup replay and all eight actual Kakko seals completed.\n");
    free(g);free(t);reference_terrain_close();return 0;
}
