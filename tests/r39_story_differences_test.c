#include "../Tanuki/world.h"
#include "../Tanuki/community.h"
#include "../Tanuki/journal.h"
#include "../Tanuki/life.h"
#include "../Tanuki/story.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game*g=calloc(1,sizeof *g);Terrain*t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);g->time=1;life_stream(g);
    int count=journal_count(g,NULL,JOURNAL_FOLK);assert(count);
    int cold=-1;
    for(int i=0;i<g->cold_count;i++){Creature c; if(life_cold_snapshot(g->cold_people+i,&c)){cold=i;break;}}
    if(cold<0){
        for(int i=0;i<g->creature_count;i++){
            Creature*c=&g->creatures[i];const ResidentLife*l=life_record(g,c);if(!l||c->soldier)continue;
            cold=g->cold_count++;ColdCitizen *p=&g->cold_people[cold];
            *p=(ColdCitizen){.life=*l,.mind=g->resident_minds[i],.pos=c->body.pos,.town=c->town,.species=c->species,.role=c->role,
                .job=c->job,.name_key=c->name_key,.appearance=c->appearance,.temperament=c->temperament,.relation=c->relation,
                .hp=c->hp,.flags=c->handborn?1:0};
            c->alive=false;g->life[i]=(ResidentLife){0};g->households[i]=(Household){0};break;
        }
    }
    assert(cold>=0);ColdCitizen*p=&g->cold_people[cold];Creature cc;assert(life_cold_snapshot(p,&cc));
    char name[80];snprintf(name,sizeof name,"%s",resident_name(&cc));
    p->flags|=2|4; /* met + favor memory from stable cold census */
    assert(life_cold_snapshot(p,&cc)&&cc.met&&cc.favor);
    JournalEntry row;assert(journal_entry(g,NULL,JOURNAL_FOLK,0,&row));
    assert(row.complete&&strstr(row.title,"[!] ")&&strstr(row.title,name)&&strstr(row.detail,"Favor:")&&strstr(row.detail,"Close to:"));
    assert(journal_count(g,NULL,JOURNAL_FOLK)==count);
    g->time=120;g->towns[1].suspicion=28;g->source_suspicion_at[1]=0;g->source_weaving_incidents[1]=3;
    assert(community_source_suspicion(g,1)==22);
    assert(journal_entry(g,NULL,JOURNAL_REPUTATION,1,&row)&&strstr(row.detail,"22/100")&&strstr(row.detail,"Incidents 3"));
    /* Save and reload extended fields, then read actual previous v65 prefix. */
    g->source_last_weaving_town=2;g->source_last_weaving_heat=22;g->source_last_weaving_loss=-18;g->source_last_weaving_until=125;
    assert(game_save(g,"build/r39-story-law-v66.dat")&&game_load(g,t,"build/r39-story-law-v66.dat"));
    assert(g->source_weaving_incidents[1]==3&&community_source_suspicion(g,1)==22&&g->source_last_weaving_until==125);
    typedef struct {char magic[8];uint32_t version,seed,size;} Header;
    Header h={{'T','A','N','U','K','I','C',0},65,g->seed,(uint32_t)offsetof(Game,source_suspicion_at)};
    FILE*f=fopen("build/r39-story-law-v65.dat","wb");assert(f);
    assert(fwrite(&h,sizeof h,1,f)==1&&fwrite(g,h.size,1,f)==1&&fclose(f)==0);
    assert(game_load(g,t,"build/r39-story-law-v65.dat"));
    assert(g->source_weaving_incidents[1]==0&&g->source_suspicion_at[1]==g->time&&community_source_suspicion(g,1)==28);
    free(t);free(g);puts("R39 persistent resident journal sorting and memory, derived suspicion display, v66 and v65 save replay passed.");return 0;
}
