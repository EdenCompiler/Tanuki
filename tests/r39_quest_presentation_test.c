#include "../Tanuki/journal.h"
#include "../Tanuki/story.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct {unsigned route,stage;const char *title,*detail;bool has_target;float x,z;} QuestPresentation;
#include "../Tanuki/r39_quest_presentation.h"
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg")&&reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    unsigned count=0;
    for(int route=0;route<4;route++){
        game_init(g,t,0,route==1?SERPENT:TANUKI,STORY);
        if(route==2)lantern_accord_start(g,&g->pilgrimage);
        else if(route==3)witness_start(g,&g->pilgrimage);
        else pilgrimage_start(g,&g->pilgrimage);
        int n=journal_count(g,NULL,JOURNAL_QUESTS);assert(n==(route==2?7:route==3?6:29));
        for(int k=0;k<n;k++){
            const QuestPresentation *q=NULL;for(size_t j=0;j<sizeof source_campaign_quests/sizeof *source_campaign_quests;j++)
                if(source_campaign_quests[j].route==(unsigned)route&&source_campaign_quests[j].stage==(unsigned)k)q=&source_campaign_quests[j];
            assert(q);JournalEntry e;
            g->pilgrimage.stage=k;assert(journal_current_objective(g)==k);
            assert(journal_entry(g,NULL,JOURNAL_QUESTS,k,&e)&&!e.complete&&strstr(e.title,q->title)&&!strcmp(e.detail,q->detail));
            char label[160];journal_objective_label(g,label,sizeof label);assert(strstr(label,q->title));
            if(k>0){assert(journal_entry(g,NULL,JOURNAL_QUESTS,k-1,&e)&&e.complete);}
            count++;
        }
        g->pilgrimage.finished=true;assert(journal_current_objective(g)==-1);
    }
    game_init(g,t,0,TANUKI,STORY);assert(journal_current_objective(g)==-1&&journal_count(g,NULL,JOURNAL_QUESTS)==19);
    g->hero.body.pos=V3(0,terrain_height(t,0,5.1f),5.1f);
    assert(witness_discover(g,&g->pilgrimage)&&!pilgrimage_witness_demo(&g->pilgrimage));
    assert(journal_current_objective(g)==-1&&journal_count(g,NULL,JOURNAL_QUESTS)==19);
    free(t);free(g);printf("R39 exact %u campaign objective titles, text, completion and HUD selection; living optional witness split passed.\n",count);
}
