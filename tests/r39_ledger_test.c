#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/deeds.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/journal.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{float x,z;int cells,reached;uint64_t hash;} ChartCase;
typedef struct{int flags;uint32_t earned;int praise;} DeedCase;
#include "fixtures/r39_ledger.h"
static unsigned popcount(uint64_t x){unsigned n=0;while(x){x&=x-1;n++;}return n;}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);unsigned bad=0;
    memset(g->deeds.chart,0,sizeof g->deeds.chart);g->deeds.chart_last=g->deeds.chart_reached=0;
    for(unsigned i=0;i<sizeof chart_cases/sizeof *chart_cases;i++){
        const ChartCase *q=chart_cases+i;g->hero.body.pos=V3(q->x,0,q->z);deeds_reveal(g);
        uint64_t hash=UINT64_C(14695981039346656037);unsigned n=0;
        for(unsigned j=0;j<DEED_CHART_WORDS;j++){n+=popcount(g->deeds.chart[j]);hash=(hash^g->deeds.chart[j])*UINT64_C(1099511628211);}
        if(hash!=q->hash||n!=q->cells||g->deeds.chart_reached!=q->reached){fprintf(stderr,"Chart %u cells %u/%d reached %u/%d\n",i,n,q->cells,g->deeds.chart_reached,q->reached);bad++;}
    }
    size_t guide_count;const SourceGuide *guide=deeds_source_guide(&guide_count);assert(guide_count==18);
    for(unsigned i=0;i<sizeof deed_cases/sizeof *deed_cases;i++){
        const DeedCase *q=deed_cases+i;int f=q->flags;game_init(g,t,0,TANUKI,STORY);
        g->deeds.earned=0;g->deeds.praise=0;g->deeds.chart_reached=0;
        if(f&1){g->deeds.foes=100;g->deeds.imps=20;g->source_defeated[IMP]=20;}
        if(f&2){g->deeds.casts=20;g->deeds.drums=15;}
        if(f&4){g->ring_cleared=65535;g->pilgrimage.witness=true;g->pilgrimage.finished=true;}
        if(f&8)g->shrine_solved=255;
        if(f&16)for(int j=0;j<g->object_count;j++)if(g->objects[j].kind==OBJECT_WITHERED)g->objects[j].growth=1;
        if(f&32){g->lore_found=0x0fffffff;g->source_lore_extra=8191;}
        if(f&64)g->deeds.chart_reached=308;
        if(f&128){g->source_shop_bought[0]=3;g->source_shop_bought[3]=2;/* Source fixture sets bought flags only, not actual heart stat. */g->source_shop_bought[0]=0;g->source_shop_bought[3]=5;}
        if(f&256)g->deeds.rewinds=3;
        if(f&512)g->source_shop_bought[0]=2;
        if(f&1024)for(unsigned j=0;j<guide_count;j++)g->source_defeated[guide[j].species]=1;
        if(f&2048){for(int j=0;j<3;j++)strcpy(g->hero.spell_slots[j],"light");g->deeds.book_casts=5;}
        if(f&4096)g->deeds.won=true;
        if(f&8192){g->source_glide_time=30;g->source_village_mask=63;g->exploration.visited=0x1ff7e;}
        deeds_refresh(g);
        if(g->deeds.earned!=q->earned||g->deeds.praise!=q->praise){fprintf(stderr,"Deed flags %d got %u/%u praise %u/%d\n",f,g->deeds.earned,q->earned,g->deeds.praise,q->praise);bad++;}
        unsigned prior=g->deeds.praise;deeds_refresh(g);assert(g->deeds.praise==prior);
    }
    assert(journal_count(g,NULL,JOURNAL_DEEDS)==40&&journal_count(g,NULL,JOURNAL_BESTIARY)==18);
    for(int j=0;j<18;j++){JournalEntry e;assert(journal_entry(g,NULL,JOURNAL_BESTIARY,j,&e)&&strstr(e.title,guide[j].title));}
    g->source_defeated[IMP]=21;g->source_glide_time=32;assert(game_save(g,"build/r39-ledger.dat")&&game_load(g,t,"build/r39-ledger.dat"));remove("build/r39-ledger.dat");assert(g->source_defeated[IMP]==21&&g->source_glide_time==32);
    printf("%zu source chart snapshots; %zu multi-achievement predicate cases; 26 medals and 18 guide entries; %u mismatches.\n",sizeof chart_cases/sizeof *chart_cases,sizeof deed_cases/sizeof *deed_cases,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
