#include "../Tanuki/world.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/gear.h"
#include "../Tanuki/deeds.h"
#include "../Tanuki/journal.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{float x,z;unsigned known,cells;uint64_t hash;} RevealCase;
typedef struct{int cache,known,grounded;float offset;int found,coins,pots,praise,xp,glass,ink;} CollectCase;
typedef struct{int kind,master;float duration;} DurationCase;
#include "fixtures/r39_travel.h"
static bool cast(Game*g,int kind){
    const char *src[]={"seal Tide { travel tidewalk; }","seal Wind { travel windstep; }","seal Seek { travel seekpath; }"};
    Spell s;SpellError e;
    assert(spell_compile(MANDALA,src[kind],&s,&e));return spell_cast(g,&s,&e);
}
static void reset(Game*g,Terrain*t){
    game_init(g,t,0,TANUKI,STORY);
    g->hero.rank=4;g->hero.ink=g->hero.max_ink=8;
    g->hero.coins=20;g->hero.pots=8;g->hero.gear_xp=0;
    g->hero.travel_known=g->hero.travel_found=0;g->deeds.praise=0;
    memset(g->hero.materials,0,sizeof g->hero.materials);
    memset(g->deeds.chart,0,sizeof g->deeds.chart);g->deeds.chart_last=g->deeds.chart_reached=0;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    unsigned bad=0;
    for(unsigned i=0;i<sizeof reveal_cases/sizeof *reveal_cases;i++){
        const RevealCase *q=reveal_cases+i;reset(g,t);
        g->hero.body.pos=V3(q->x,terrain_height(t,q->x,q->z),q->z);
        assert(cast(g,2));
        unsigned n=0;uint64_t hash=UINT64_C(14695981039346656037);
        for(unsigned j=0;j<100;j++){uint64_t v=g->deeds.chart[j];hash=(hash^v)*UINT64_C(1099511628211);while(v){v&=v-1;n++;}}
        if(g->hero.travel_known!=q->known||n!=q->cells||hash!=q->hash){fprintf(stderr,"Reveal %u mask %u/%u cells %u/%u\n",i,g->hero.travel_known,q->known,n,q->cells);bad++;}
        assert(g->hero.ink==7);
    }
    for(unsigned i=0;i<sizeof collect_cases/sizeof *collect_cases;i++){
        const CollectCase *q=collect_cases+i;reset(g,t);
        const TravelCache *c=magic_travel_caches+q->cache;
        g->hero.travel_known=q->known?(1u<<q->cache):0;
        g->hero.body.pos=V3(c->x,terrain_height(t,c->x,c->z)+q->offset,c->z);
        g->hero.body.grounded=q->grounded;
        magic_travel_land(g,g->hero.body.pos);
        if(g->hero.travel_found!=q->found||g->hero.coins!=q->coins||g->hero.pots!=q->pots||
           g->deeds.praise!=q->praise||g->hero.gear_xp!=q->xp||g->hero.materials[MOON_GLASS]!=q->glass||g->hero.materials[INK_SHARD]!=q->ink){
            fprintf(stderr,"Collect %u found %u/%d praise %u/%d XP %d/%d mats %d/%d %d/%d\n",i,g->hero.travel_found,q->found,g->deeds.praise,q->praise,g->hero.gear_xp,q->xp,g->hero.materials[MOON_GLASS],q->glass,g->hero.materials[INK_SHARD],q->ink);bad++;}
        magic_travel_land(g,g->hero.body.pos);assert(g->hero.coins==q->coins);
    }
    for(unsigned i=0;i<sizeof duration_cases/sizeof *duration_cases;i++){
        const DurationCase *q=duration_cases+i;reset(g,t);g->time=20;g->hero.travel_found=q->master?127:0;
        assert(cast(g,q->kind));float end=q->kind==0?g->hero.tidewalk_until:g->hero.windstep_until;
        assert(end-g->time==q->duration&&g->hero.ink==6);
    }
    reset(g,t);g->hero.rank=3;assert(!cast(g,0)&&!cast(g,1)&&g->hero.ink==8);
    g->hero.rank=4;g->ring_started=1;assert(!cast(g,0)&&!cast(g,1)&&!cast(g,2)&&g->hero.ink==8);
    g->ring_cleared=1;assert(cast(g,0));
    /* Find a real dry/wet shoreline and verify the native guard and return. */
    Vec3 bank=V3(0,terrain_height(t,0,8),8),wet=bank;
    for(int z=16;z<48;z++)for(int x=-8;x<=8;x++)if(terrain_height(t,x,z)<-1.2f)wet=V3(x,terrain_height(t,x,z),z);
    assert(wet.y<-1.2f&&bank.y>=-1.2f);
    g->hero.travel_bank=bank;g->hero.travel_has_bank=true;
    g->hero.body.pos=wet;g->hero.body.velocity=V3(0,-1,0);
    assert(magic_travel_land(g,bank)&&g->hero.body.grounded&&g->hero.body.pos.y==-1.2f);
    g->time=g->hero.tidewalk_until+.1f;
    assert(magic_travel_blocks(g,bank,wet,bank.y,true,false));
    assert(!magic_travel_land(g,wet)&&xzdist(g->hero.body.pos,bank)<.001f);
    JournalEntry row;assert(journal_count(g,NULL,JOURNAL_MAGIC)==22);
    assert(journal_entry(g,NULL,JOURNAL_MAGIC,12,&row)&&!strcmp(row.title,"Tidewalk"));
    assert(journal_entry(g,NULL,JOURNAL_MAGIC,15,&row)&&!strcmp(row.title,"Undiscovered treasure"));
    g->hero.travel_known=1;assert(journal_entry(g,NULL,JOURNAL_MAGIC,15,&row)&&!strcmp(row.title,"Moon Islet"));
    assert(game_save(g,"build/r39-travel.dat")&&game_load(g,t,"build/r39-travel.dat"));remove("build/r39-travel.dat");assert(g->hero.travel_known==1&&g->hero.travel_has_bank);
    printf("%zu actual Seekpath snapshots; %zu source cache collection outcomes; %zu source duration cases; %u mismatches. Rank, ring lock, shoreline, journal and save checks passed.\n",sizeof reveal_cases/sizeof *reveal_cases,sizeof collect_cases/sizeof *collect_cases,sizeof duration_cases/sizeof *duration_cases,bad);
    free(g);free(t);reference_scenery_close();reference_terrain_close();return bad?1:0;
}
