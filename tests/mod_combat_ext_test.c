#include "../Tanuki/mod_api.h"
#include "../Tanuki/mod_combat_ext.h"
#include "../Tanuki/combat.h"
#include "../Tanuki/mod_world.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int phase;float age;int result;float x,z;int hit;} SourceCombatFrame;
#include "fixtures/r39_mod_combat.h"
static const char source[]="mod crane-test { api=8; "
"creature tsuru {species=crane; name=\"Tsuru\"; at=(0,0,0); hostile=true; } "
"attack gale { near=2; far=14; windup=.9; strike=.5; recover=1; track=.5; aim=player; radius=3; "
"release { burst(self,1.6,.4); } land { hit(mark,3,damage); burst(mark,3,.9); state_add(0,1); } } "
"attack bolt { near=0; far=25; windup=.25; strike=.1; recover=.4; aim=player; "
"release { shot(mark,12,mul(damage,2),fire); state_add(1,2); } } "
"duelist crane { actor=tsuru; name=\"Tsuru\"; hp=17; speed=4; radius=.7; keep=5; damage=1; "
"taunt=\"Fold, or be folded!\"; defeat=\"Creased, then.\"; move=gale; move=bolt; "
"decision { when=ge(reg(0),1); score=mul(3,reg(0)); move=bolt; } "
"decision { when=lt(reg(0),1); score=10; move=gale; } } }";
int main(void){ModRegistry*r=calloc(1,sizeof*r);Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(r&&g&&t);char err[160];if(!mod_compile(r,source,err)){fprintf(stderr,"%s\n",err);return 1;}assert(r->combat_ext.attack_count==2&&r->combat_ext.foe_count==1);const ModCombatAttack*a=r->combat_ext.attacks;const float profile[]={a->near,a->far,a->windup,a->strike,a->recover,a->track};for(int i=0;i<6;i++)assert(fabsf(profile[i]-source_move[i])<.00001f);
    g->terrain=t;t->reference_grid=true;t->reference_cells=360;g->mode=STORY;g->rng=1;g->source_living_next=1000;g->hero.rank=1;g->hero.hp=100;g->gravity=1;g->hero.body.pos=V3(4,0,5);g->hero.body.mass=1;g->hero.body.radius=.5;mod_apply(r,g);assert(g->creature_count==1);Creature*c=g->creatures;assert(mod_combat_bound(c)&&c->max_hp==68);
    ModCombatActorState *s=g->mod_combat_state.actors;assert(s->actor==c->mod_actor);unsigned passed=0;
    for(unsigned i=0;i<sizeof source_frames/sizeof *source_frames;i++){const SourceCombatFrame*f=source_frames+i;*s=(ModCombatActorState){.actor=c->mod_actor,.seed=c->seed,.attack=a->key,.phase=f->phase,.at=1,.warning=V3(2,0,3),.aim=V3(0,0,1)};c->body.pos=V3(0,0,0);g->time=1+f->age;g->hero.hp=100;g->hero.body.pos=V3(4,0,5);g->combat.invulnerable_until=0;g->combat.hurt_until=0;g->hero.dodge=0;assert(mod_combat_step(g,c,.01f));assert(s->phase==f->result);assert(fabsf(s->warning.x-f->x)<.0001f&&fabsf(s->warning.z-f->z)<.0001f);assert((g->hero.hp<100)==f->hit);if(f->hit)assert(s->reg[0]==1);passed++;}
    /* Choose genuinely distinct authored behavior based on persisted register. */
    s->phase=MC_CHASE;s->ready=0;s->reg[0]=1;g->time=4;g->hero.body.pos=V3(4,0,5);assert(mod_combat_step(g,c,.01f));assert(s->phase==MC_WINDUP&&s->attack==a[1].key);Mesh warning={0};assert(mod_combat_warning(g,c,&warning)&&warning.count>0);mesh_free(&warning);g->time=4.26f;assert(mod_combat_step(g,c,.01f));assert(s->phase==MC_STRIKE&&s->reg[1]==2&&g->shots[0].active&&g->shots[0].enemy&&g->shots[0].element==FIRE&&g->shots[0].power==20&&mod_combat_projectile(g,0));assert(mod_combat_state_valid(&g->mod_combat_state));
    ModCombatState saved=g->mod_combat_state;memset(&g->mod_combat_state,0,sizeof saved);g->mod_combat_state=saved;assert(mod_combat_actor_state(g,c)->reg[1]==2);
    mod_combat_activate(&r->combat_ext,0);assert(!mod_combat_bound(c)&&!mod_combat_step(g,c,.01));mod_combat_activate(&r->combat_ext,1);assert(mod_combat_bound(c));assert(!mod_compile(r,"mod invalid { api=7; attack bad { land { hit(mark,1,1); } } }",err));assert(r->count==1);assert(!mod_compile(r,"mod invalid { api=8; attack bad { land { hit(mark,1,div(1)); } } }",err));assert(r->count==1);
    assert(mod_world_action(g,"crane-test","spawn","crane","tsuru",23,V3(6,0,6)));assert(g->creature_count==2&&g->creatures[1].hostile&&g->creatures[1].hp==23&&mod_combat_bound(g->creatures+1));assert(mod_combat_actor_state(g,g->creatures+1));mod_combat_activate(NULL,0);free(r);free(g);free(t);printf("ModC combat: %u/%u source Gale Fold phase/warning/hit frames and profile, arithmetic/branching state, projectile, actor binding, disable and validation passed.\n",passed,passed);return 0;}
