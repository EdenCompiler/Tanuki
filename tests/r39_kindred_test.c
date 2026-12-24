#include "../Tanuki/community.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/life.h"
#include "../Tanuki/landmarks.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

typedef struct {int action;float time;int score,rep,coins,rice,pots;float hp,ink;int merit,favor,accord;} SocialFrame;
typedef struct {int town,role,initial;SocialFrame f[25];} SocialCase;
typedef struct {int speed;float elapsed;unsigned n;} TimingCase;
#include "fixtures/r39_kindred.h"
#define COUNT(a) (sizeof(a)/sizeof(*(a)))
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game*g=calloc(1,sizeof *g);Terrain*t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);
    Game*base=malloc(sizeof *base);assert(base);*base=*g;
    unsigned matches=0,failed=0;
    for(unsigned k=0;k<COUNT(cases);k++){
        const SocialCase*a=cases+k;*g=*base;
        g->hero.coins=20;g->hero.rice=g->hero.pots=9;g->hero.hp=62.5f;g->hero.ink=1;g->hero.max_ink=8;
        // Source social APIs apply to all 24 stable profiles even when not yet visible.
        Creature profile=community_resident_profile(g,a->town,a->role);
        Creature*c=&g->creatures[0];*c=profile;
        g->life[0]=(ResidentLife){.id=1,.seed=c->seed,.live=true};
        assert(c->relation==a->initial);
        char reply[256];
        for(unsigned j=0;j<COUNT(a->f);j++){
            const SocialFrame*f=a->f+j;g->time=f->time;
            if(j==6)g->towns[a->town].raids_cleared=1;
            if(f->action==8)resident_source_introduce(g,0);
            else resident_action(g,0,(SocialAction)f->action,reply);
            bool ok=c->relation==f->score&&g->towns[a->town].trust==f->rep&&g->hero.coins==f->coins&&g->hero.rice==f->rice&&g->hero.pots==f->pots&&fabsf(g->hero.hp-f->hp)<.005f&&fabsf(g->hero.ink-f->ink)<.001f&&(c->merit&7)==f->merit&&c->favor==f->favor&&g->towns[a->town].accord==f->accord;
            if(ok)matches++;else{
                if(failed++<12)fprintf(stderr,"t%d r%d f%u action%d score%d/%d rep%d/%d mon%d/%d rice%d/%d pots%d/%d hp%.1f/%.1f ink%.1f/%.1f merit%d/%d favor%d/%d accord%d/%d\n",a->town,a->role,j,f->action,c->relation,f->score,g->towns[a->town].trust,f->rep,g->hero.coins,f->coins,g->hero.rice,f->rice,g->hero.pots,f->pots,g->hero.hp,f->hp,g->hero.ink,f->ink,c->merit,f->merit,c->favor,f->favor,g->towns[a->town].accord,f->accord);
            }
        }
    }
    unsigned timing_matches=0;for(unsigned k=0;k<COUNT(timing);k++){
        const TimingCase*a=timing+k;
        if(resident_dialogue_count("Wait, Poko: look! Go?",a->elapsed,a->speed)==a->n)timing_matches++;
    }
    assert(resident_dialogue_count("é, pão",0,1)==2);
    // Real source raid beacon trigger, no reward before defeat, then cooldown.
    *g=*base;g->hero.body.pos=community_source_beacon(g,0);g->time=10;
    int oldcoins=g->hero.coins,rep=g->towns[0].trust;
    community_source_raid_step(g);assert(g->source_raid_active&1);
    int count=0;
    for(int i=0;i<g->creature_count;i++)if(g->creatures[i].alive&&g->creatures[i].role==253&&g->creatures[i].town==0){g->creatures[i].alive=false;count++;}
    assert(count==3);
    community_source_raid_step(g);assert(!(g->source_raid_active&1)&&g->source_raid_next[0]==100&&g->towns[0].raids_cleared==1&&g->towns[0].trust==rep+14&&g->hero.coins==oldcoins+8);
    community_source_raid_step(g);assert(!(g->source_raid_active&1));
    g->time=100;community_source_raid_step(g);assert(g->source_raid_active&1);
    g->hero.body.pos.x+=90;community_source_raid_step(g);assert(!(g->source_raid_active&1)&&g->source_raid_next[0]==115&&g->towns[0].raids_cleared==1);
    // Marking cold residents through native flags preserves milestone and favor.
    ColdCitizen cold={.life={.id=123,.live=true,.seed=1},.town=0,.flags=7u<<5};
    Creature snap;assert(life_cold_snapshot(&cold,&snap)&&snap.merit==7);
    printf("Source Kindred: %u/%zu action frames. Inkvoice: %u/%zu timing frames. Beacon and cold merit pass.\n",matches,COUNT(cases)*COUNT(cases[0].f),timing_matches,COUNT(timing));
    free(base);free(g);free(t);
    return failed||timing_matches!=COUNT(timing);
}
