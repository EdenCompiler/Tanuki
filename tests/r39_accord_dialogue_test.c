#include "../Tanuki/story.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/community.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
    int stage,shrine,tale,npc,handled,shop,count;
    SourceTalkLine lines[6];
    int mon,praise,rice,pots,full_hp,full_ink,rep_a,rep_h,heat_a,heat_h,petal,sun,done;
} AccordCase;
#include "fixtures/r39_accord_dialogue.h"
static void arrive(Game *g,Pilgrimage *r){g->hero.body.pos=pilgrimage_target(g,r);}
static void drain(Game *g){int n=0;while(pilgrimage_dialogue(&g->pilgrimage)){assert(++n<12);assert(pilgrimage_interact(g,&g->pilgrimage));}}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    unsigned lines=0,effects=0,fallback=0;
    for(unsigned k=0;k<sizeof accord_cases/sizeof *accord_cases;k++){
        const AccordCase *q=&accord_cases[k];game_init(g,t,0,TANUKI,STORY);lantern_accord_start(g,&g->pilgrimage);
        Pilgrimage *p=&g->pilgrimage;p->stage=q->stage;p->finished=q->stage>=7;
        g->shrine_solved=q->shrine;g->lore_found=0;g->source_lore_extra=q->tale;
        g->hero.coins=40;g->deeds.praise=10;g->hero.hp=10;g->hero.ink=0;g->hero.rice=g->hero.pots=0;
        g->towns[0].trust=91;g->towns[1].trust=95;g->towns[0].suspicion=g->towns[1].suspicion=50;
        g->source_suspicion_at[0]=g->source_suspicion_at[1]=g->time;
        AccordTalk variant=accord_npc_talk(g,(AccordNPC)q->npc);
        if((variant!=ACCORD_TALK_NONE)!=q->handled){fprintf(stderr,"case %u stage %d shrine %d tale %d npc %d: variant %d expected handled %d\n",k,q->stage,q->shrine,q->tale,q->npc,variant,q->handled);return 1;}
        if(!variant)fallback++;
        else{
            const PilgrimageStage *s=accord_talk_stage(variant);assert(s);
            int n=0;for(;n<6&&s->lines[n];n++){
                if(n>=q->count||strcmp(s->lines[n],q->lines[n].text)||strcmp(accord_talk_speaker(variant,n+1),q->lines[n].speaker)){fprintf(stderr,"case %u page %d source [%s] %s vs C [%s] %s\n",k,n,q->lines[n].speaker,q->lines[n].text,accord_talk_speaker(variant,n+1),s->lines[n]);return 1;}lines++;
            }
            assert(n==q->count&&accord_talk_finish(g,variant)==q->shop);effects++;
        }
        assert(g->hero.coins==q->mon&&g->deeds.praise==q->praise&&g->hero.rice==q->rice&&g->hero.pots==q->pots);
        assert((g->hero.hp==100)==q->full_hp&&(g->hero.ink==g->hero.max_ink)==q->full_ink);
        assert(g->towns[0].trust==q->rep_a&&g->towns[1].trust==q->rep_h);
        if(community_source_suspicion(g,0)!=q->heat_a||community_source_suspicion(g,1)!=q->heat_h){fprintf(stderr,"case %u heat %d,%d expected %d,%d\n",k,community_source_suspicion(g,0),community_source_suspicion(g,1),q->heat_a,q->heat_h);return 1;}
        assert((p->stage>=4)==q->petal&&(p->stage>=5)==q->sun&&(p->stage>=7)==q->done);
    }
    /* Actual gameplay route: first meeting effects are deferred until closing,
       a repeat visit returns shop without repeating supplies or reputation. */
    game_init(g,t,0,TANUKI,STORY);lantern_accord_start(g,&g->pilgrimage);Pilgrimage *p=&g->pilgrimage;
    assert(g->hero.rank==1&&g->hero.max_ink==8&&strstr(g->hero.spell_slots[0],"ThreeLights")&&strstr(g->hero.spell_slots[1],"piercing"));
    for(int i=2;i<5;i++)assert(!g->hero.spell_slots[i][0]);
    magic_progression_step(g);magic_teach_slots(g);assert(!g->hero.spell_slots[2][0]&&g->hero.rank==1&&magic_cast_windup(g)==0);
    arrive(g,p);assert(pilgrimage_interact(g,p)&&p->stage==0);drain(g);assert(p->stage==1);
    g->hero.rice=g->hero.pots=0;SourceFolkTalk folk;assert(source_folk_begin(g,0,&folk)&&folk.shop&&folk.count==2);
    assert(source_folk_finish(g,&folk)&&g->hero.rice==0&&g->hero.pots==0&&p->stage==1);
    g->shrine_solved=1;pilgrimage_tick(g,p);assert(p->stage==2&&pilgrimage_dialogue_is_story(p)&&!strcmp(pilgrimage_story_chapter(p),"I"));drain(g);
    /* The keeper is an independent dialogue target before the tale is found,
       even though the journal is still pointing at the lost fragment. */
    int momo=-1,azri=-1;
    for(int i=0;i<g->creature_count;i++){uint32_t id=source_actor_identity(g,g->creatures+i);if(id==571)momo=i;if(id==595)azri=i;}
    assert(momo>=0&&azri>=0);g->hero.body.pos=g->creatures[momo].body.pos;
    assert(pilgrimage_interact(g,p)&&p->stage==2&&!strcmp(pilgrimage_dialogue_speaker(p),"Momo Moonbark"));
    assert(!strcmp(pilgrimage_dialogue(p),"Our courier lost a tale in the square. Find the glowing page; it explains why the lantern matters."));
    unsigned money=g->hero.coins;drain(g);assert(p->stage==2&&g->hero.coins==(int)money);
    landmarks_record_lore(g,28);pilgrimage_tick(g,p);assert(p->stage==3);g->hero.body.pos=g->creatures[momo].body.pos;assert(pilgrimage_interact(g,p));drain(g);assert(p->stage==4&&accord_resident_known(g,&g->creatures[momo])&&!g->creatures[momo].met);
    g->hero.body.pos=g->creatures[azri].body.pos;assert(pilgrimage_interact(g,p));drain(g);assert(p->stage==5&&accord_resident_known(g,&g->creatures[azri])&&!g->creatures[azri].met);
    assert(strstr(g->hero.spell_slots[2],"close nearest-gaping")&&strstr(g->hero.spell_slots[3],"monsoon")&&strstr(g->hero.spell_slots[4],"conduction"));
    for(int i=0;i<5;i++){Spell spell;SpellError err;assert(spell_compile(MANDALA,g->hero.spell_slots[i],&spell,&err));}
    assert(pilgrimage_interact(g,p)&&!strcmp(pilgrimage_dialogue(p),"The gate leads to the trade road. Bring back the light when the ring is silent."));
    assert(game_save(g,"build/r39-accord-dialogue.dat")&&game_load(g,t,"build/r39-accord-dialogue.dat"));drain(g);assert(p->stage==5);remove("build/r39-accord-dialogue.dat");
    printf("%zu original DEMO-TALK states, %u exact speaker/text lines, %u effect/offer cases, %u generic fallbacks; repeat NPC visits and saved conditional conversations passed.\n",sizeof accord_cases/sizeof *accord_cases,lines,effects,fallback);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return 0;
}
