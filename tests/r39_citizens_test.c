#include "../Tanuki/world.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/life.h"
#include "../Tanuki/community.h"
#include "../Tanuki/city.h"
#include "../Tanuki/roads.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {uint32_t seed;Species species;Job job;int handborn,temper;const char *name,*role;float speed,social;} Profile;
typedef struct {int town;uint32_t serial;int child;uint32_t day,parent,partner,home,retire,born;float x,z;} Family;
typedef struct {uint32_t destroyed,seed,home;} HomeLoss;
#include "fixtures/r39_citizens.h"
#define COUNT(x) (sizeof(x)/sizeof((x)[0]))
static bool exact_profile(const Game *g,const Creature *c,const Profile *p){
    return c->seed==p->seed&&c->species==p->species&&c->job==p->job&&c->handborn==p->handborn&&
        c->temperament==p->temper&&!strcmp(resident_name(c),p->name)&&!strcmp(resident_job(c),p->role)&&
        fabsf(resident_walk_speed(g,c)-p->speed)<.0001f&&fabsf(resident_culture_sociability(c)-p->social)<.0001f;
}
static Creature *find_serial(Game *g,uint32_t serial){
    for(int i=0;i<g->creature_count;i++)if(life_record(g,&g->creatures[i])&&resident_source_serial(&g->creatures[i])==serial)return &g->creatures[i];
    return NULL;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game *g=calloc(1,sizeof *g),*copy=calloc(1,sizeof *copy);Terrain *t=calloc(1,sizeof *t);assert(g&&copy&&t);
    game_init(g,t,0,TANUKI,STORY);assert(t->reference_grid);
    unsigned matched=0,bad=0;
    for(int town=0;town<TOWN_COUNT;town++)for(uint32_t serial=25;serial<153;serial++){
        int k=g->creature_count++;Creature *c=&g->creatures[k];
        *c=community_source_citizen_profile(g,town,6,serial);
        bool ok=exact_profile(g,c,&profiles[town][serial-25])&&resident_source_serial(c)==serial;
        bad+=!ok;matched+=ok;
        if(!ok&&bad<8)fprintf(stderr,"profile town %d serial %u %s vs %s, species %d/%d speed %f/%f\n",town,serial,resident_name(c),profiles[town][serial-25].name,c->species,profiles[town][serial-25].species,resident_walk_speed(g,c),profiles[town][serial-25].speed);
        *c=(Creature){0};g->creature_count--;
    }
    printf("Generated identity profiles: %u/768.\n",matched);
    unsigned relations=0,positions=0;
    for(unsigned j=0;j<COUNT(families);j++){
        const Family *a=&families[j];g->time=a->day*120.f;g->towns[a->town].turns=1;
        g->towns[a->town].population++;g->civic_birth_due[a->town]=a->child;
        life_reconcile_town(g,a->town);city_households(g);
        Creature *c=find_serial(g,a->serial);assert(c);const ResidentLife *l=life_record(g,c);
        unsigned home=g->households[c-g->creatures].home;
        uint32_t home_id=home?civic_source_building_id(g,home-1):0;
        bool ok=l->parent[0]==a->parent&&l->parent[1]==a->partner&&home_id==a->home&&
            l->retire_day==a->retire&&l->born_day==a->born&&l->stage==(a->child?LIFE_CHILD:LIFE_ADULT);
        bad+=!ok;relations+=ok;
        bool pos=fabsf(c->body.pos.x-a->x)<.06f&&fabsf(c->body.pos.z-a->z)<.06f;
        positions+=pos;bad+=!pos;
        if(!pos&&bad<20)fprintf(stderr,"position %u: %.4f %.4f vs %.4f %.4f\n",a->serial,c->body.pos.x,c->body.pos.z,a->x,a->z);
        if(!ok&&bad<20)fprintf(stderr,"family %u parents %u/%u expected %u/%u home %u/%u born %u/%u retire %u/%u\n",
            a->serial,l->parent[0],l->parent[1],a->parent,a->partner,home_id,a->home,l->born_day,a->born,l->retire_day,a->retire);
        if(j==35){
            assert(game_save(g,"build/r39-citizens.dat")&&game_load(g,t,"build/r39-citizens.dat"));
            assert(g->source_life_serial==a->serial&&find_serial(g,a->serial));
        }
    }
    printf("Source family, housing, birth and retirement: %u/%zu; spawn position %u/%zu.\n",relations,COUNT(families),positions,COUNT(families));
    for(unsigned i=0;i<COUNT(home_loss);i++)for(int k=0;k<g->building_count;k++)
        if(civic_source_building_id(g,k)==home_loss[i].destroyed)g->buildings[k].hp=0;
    city_households(g);matched=0;
    for(unsigned i=0;i<COUNT(home_loss);i++){
        const HomeLoss *a=&home_loss[i];bool ok=false;
        for(int k=0;k<g->creature_count;k++)if(life_record(g,&g->creatures[k])&&g->creatures[k].seed==a->seed){
            uint16_t h=g->households[k].home;ok=(h?civic_source_building_id(g,h-1):0)==a->home;break;
        }
        matched+=ok;bad+=!ok;
    }
    printf("Rehousing after six authored residences destroyed: %u/%zu.\n",matched,COUNT(home_loss));
    /* Streaming must not change the selected parent, profile or age. Force the
       next resident into cold storage in the duplicate same-state world. */
    *copy=*g;
    while(copy->creature_count<MAX_CREATURES-24){Creature *c=&copy->creatures[copy->creature_count++];*c=(Creature){.alive=true,.species=WOLF,.town=-1};}
    int town=0;uint32_t serial=g->source_life_serial+1;
    g->towns[town].population++;g->civic_birth_due[town]=1;
    copy->towns[town].population++;copy->civic_birth_due[town]=1;
    life_reconcile_town(g,town);life_reconcile_town(copy,town);
    city_households(g);city_households(copy);
    Creature *active=find_serial(g,serial);assert(active);
    ColdCitizen *cold=NULL;for(int i=0;i<copy->cold_count;i++)if(copy->cold_people[i].life.live&&copy->cold_people[i].life.seed==active->seed)cold=&copy->cold_people[i];
    assert(cold&&cold->life.parent[0]==life_record(g,active)->parent[0]&&cold->life.parent[1]==life_record(g,active)->parent[1]&&cold->home==g->households[active-g->creatures].home);
    uint32_t born=life_record(g,active)->born_day;g->time=copy->time=(born+6)*120.f;
    life_needs_tick(g);life_needs_tick(copy);assert(life_record(g,active)->stage==LIFE_ADULT&&cold->life.stage==LIFE_ADULT);
    g->time=copy->time=(born+90)*120.f;life_needs_tick(g);life_needs_tick(copy);assert(life_record(g,active)->stage==LIFE_ELDER&&cold->life.stage==LIFE_ELDER);
    assert(game_save(g,"build/r39-citizens.dat")&&game_load(g,t,"build/r39-citizens.dat")&&g->source_life_serial==serial);
    printf("Active/cold birth identity, family and maturity matched; serial persisted.\n");
    /* Exercise the old version-43 prefix reader, not just a new roundtrip. */
    struct {char magic[8];uint32_t version,seed,size;} old={{'T','A','N','U','K','I','C',0},43,g->seed,offsetof(Game,source_life_serial)};
    FILE *f=fopen("build/r39-citizens-v43.dat","wb");assert(f);
    assert(fwrite(&old,sizeof old,1,f)==1&&fwrite(g,old.size,1,f)==1&&fclose(f)==0);
    assert(game_load(g,t,"build/r39-citizens-v43.dat")&&g->source_life_serial==serial&&find_serial(g,serial));
    remove("build/r39-citizens-v43.dat");printf("Legacy v43 prefix loaded and next citizen serial reconstructed.\n");
    remove("build/r39-citizens.dat");free(g);free(copy);free(t);reference_scenery_close();reference_terrain_close();
    return bad?1:0;
}
