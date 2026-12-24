#include "../Tanuki/world.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/journal.h"
#include "../Tanuki/deeds.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{float x,z;int collected,count,praise;} DiscoveryCase;
#include "fixtures/r39_discovery.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);
    assert(landmarks_lore_total(g)==41);
    int initial=g->deeds.praise, xp=g->hero.xp,bad=0;size_t n;const SourceQuest *quests=landmarks_source_quests(&n);
    assert(n==16&&journal_count(g,NULL,JOURNAL_QUESTS)==19);
    for(int j=0;j<16;j++){
        JournalEntry row;assert(journal_entry(g,NULL,JOURNAL_QUESTS,j,&row)&&strstr(row.title,quests[j].title)&&!strcmp(row.detail,quests[j].text)&&!row.complete);
    }
    for(size_t i=0;i<sizeof discovery_cases/sizeof *discovery_cases;i++){
        const DiscoveryCase *q=discovery_cases+i;g->hero.body.pos=V3(q->x,terrain_height(t,q->x,q->z),q->z);
        int got=landmarks_collect(g,1.7f);
        int bonus=(deeds_earned(g,DEED_BOOKWORM)?deed_defs[DEED_BOOKWORM].praise:0)+(deeds_earned(g,DEED_FOOTNOTE_COLLECTOR)?deed_defs[DEED_FOOTNOTE_COLLECTOR].praise:0);
        if(got!=q->collected||landmarks_lore_count(g)!=q->count||g->deeds.praise-initial-bonus!=q->praise){
            fprintf(stderr,"%zu got %d/%d count %d/%d praise %d/%d\n",i,got,q->collected,landmarks_lore_count(g),q->count,g->deeds.praise-initial-bonus,q->praise);bad++;
        }
        if(got>=0){
            assert(landmarks_lore_nth(g,q->count-1)==got);
            LorePage p=landmarks_lore_page(g,got);JournalEntry entry;
            assert(journal_entry(g,NULL,JOURNAL_LORE,q->count-1,&entry)&&!strcmp(p.title,entry.title)&&!strcmp(p.text,entry.detail));
            Vec3 pos;assert(!landmark_fragment_light(g,got,&pos));
        }
        if(i==81){assert(game_save(g,"build/r39-discovery.dat")&&game_load(g,t,"build/r39-discovery.dat"));remove("build/r39-discovery.dat");}
    }
    assert(g->hero.xp==xp&&deeds_earned(g,DEED_BOOKWORM));
    JournalEntry q;assert(journal_entry(g,NULL,JOURNAL_QUESTS,1,&q)&&q.complete);
    assert(journal_entry(g,NULL,JOURNAL_QUESTS,8,&q)&&q.complete);
    for(int k=0;k<TOWN_COUNT;k++){g->hero.body.pos=town_defs[k].pos;landmarks_discovery_step(g);}
    assert(g->source_village_mask==63&&journal_entry(g,NULL,JOURNAL_QUESTS,9,&q)&&q.complete);
    Waystone stops[1+SHRINE_COUNT+TOWN_COUNT];int total=landmarks_waystones(g,stops);
    assert(total==1+TOWN_COUNT&&stops[0].pos.z==8);
    g->ring_started|=1;assert(!landmarks_waystone_travel(g,0));
    g->ring_cleared|=1;assert(landmarks_waystone_travel(g,1));
    assert(fabsf(g->hero.body.pos.z-(stops[1].pos.z+3))<.001f);
    assert(landmarks_waystone_travel(g,0)&&g->hero.body.pos.z==8);
    printf("41 actual registry fragments, 164 source collection calls, 16 optional objectives, %d mismatches; automatic village discovery and save roundtrip passed.\n",bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
