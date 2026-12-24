#include "../Tanuki/magic.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/kinetics.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int field,value,valid,cost;float duration;} LawCase;
typedef struct {int field,base,value,valid;} AirCase;
#include "fixtures/r39_physical_laws.h"
static void near(float a,float b){if(fabsf(a-b)>.002f){fprintf(stderr,"%f != %f\n",a,b);abort();}}
static bool cast(Game *g,const char *text){
    Spell s;SpellError e;
    if(!spell_compile(MANDALA,text,&s,&e)){fprintf(stderr,"compile: %s (%s)\n",e.message,text);abort();}
    bool ok=spell_cast(g,&s,&e);
    if(!ok)fprintf(stderr,"rejected %s: %s\n",text,e.message);
    return ok;
}
static void reset(Game *g){
    g->hero.rank=5;g->hero.max_ink=g->hero.ink=20;g->hero.specialization[MANDALA]=0;
    g->hero.body.mass=1;g->hero.body.friction=9;g->hero.body.gravity_scale=1;
    g->hero.body.mass_time=g->hero.body.friction_time=g->hero.body.gravity_time=0;
    g->hero.body.velocity=V3(0,0,0);g->hero.yaw=0;source_hero_clear_physics(g);
    g->creature_count=0;g->object_count=1;
    g->objects[0]=(WorldObject){.active=true,.movable=true,.kind=OBJECT_STONE,
       .body={.pos=vadd(g->hero.body.pos,V3(0,0,2)),.mass=2,.friction=.8f,.gravity_scale=1,.radius=.3f}};
    memset(g->air_cells,0,sizeof g->air_cells);memset(g->fields,0,sizeof g->fields);
    g->ambient_pressure=1012;g->ambient_humidity=.6f;g->ambient_temperature=18;g->ambient_wind=6;
    magic_atmosphere_refresh(g);g->air_vortex_ready=0;
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,0,TANUKI,STORY);
    const char *names[]={"gravity-percent","mass-percent","friction-percent","radial-momentum","lift-momentum"};
    char text[256];unsigned cases=0;
    for(unsigned j=0;j<sizeof laws/sizeof *laws;j++){
        const LawCase *q=laws+j;
        for(int natural=0;natural<2;natural++){
            if(q->field==4&&!natural)continue;
            reset(g);
            Body *b=natural?&g->objects[0].body:&g->hero.body;
            float base=q->field==1?b->mass:q->field==2?b->friction:1;
            snprintf(text,sizeof text,"inscribe Physical\n%s of %s becomes %d",names[q->field],natural?"nearest-natural":"self",q->value);
            assert(cast(g,text)==q->valid);
            int original=q->field<3?100:0;
            near(g->hero.ink,20-(q->valid&&q->value!=original?q->cost-natural:0));
            if(q->valid){
                if(q->field==0){near(b->gravity_scale,q->value*.01f);near(b->gravity_time,q->value==original?0:q->duration);}
                else if(q->field==1){near(b->mass,base*q->value*.01f);near(b->mass_time,q->value==original?0:q->duration);}
                else if(q->field==2){near(b->friction,base*q->value*.01f);near(b->friction_time,q->value==original?0:q->duration);}
                else near(source_kinetic_read(g,b,q->field==4),q->value);
            }
            cases++;
        }
    }
    const char *air[]={"air-pressure","humidity-percent","air-temperature","air-shear"};
    for(unsigned j=0;j<sizeof air_cases/sizeof *air_cases;j++){
        reset(g);const AirCase *q=air_cases+j;
        float *ambient[]={&g->ambient_pressure,&g->ambient_humidity,&g->ambient_temperature,&g->ambient_wind};
        float *state[]={&g->pressure,&g->humidity,&g->temperature,&g->wind};
        *ambient[q->field]=q->base*(q->field==1?.01f:1);
        magic_atmosphere_refresh(g);
        /* Disable vortex when checking individual edits in isolation. */
        g->air_vortex_ready=g->time+10;
        snprintf(text,sizeof text,"inscribe Climate\n%s of air becomes %d",air[q->field],q->value);
        assert(cast(g,text)==q->valid);near(g->hero.ink,20-(q->valid&&q->value!=q->base));
        near(*state[q->field],(q->valid?q->value:q->base)*(q->field==1?.01f:1));cases++;
    }
    reset(g);assert(cast(g,"inscribe Weight\nmass-percent of self becomes 160"));
    g->hero.body.mass_time=3;
    assert(cast(g,"inscribe Same\nmass-percent of self becomes 160"));near(g->hero.ink,17);near(g->hero.body.mass_time,3);
    assert(cast(g,"inscribe Weight\nmass-percent of self becomes 60"));near(g->hero.body.mass,.6f);near(g->hero.body.base_mass,1);
    assert(!cast(g,"inscribe Rollback\ngravity-percent of self becomes 65\nmass-percent of self becomes 200"));
    near(g->hero.body.gravity_scale,1);near(g->hero.ink,14);
    assert(!cast(g,"inscribe Fraction\ngravity-percent of self becomes 65.5"));
    assert(!cast(g,"inscribe SelfLift\nlift-momentum of self becomes 3"));
    reset(g);Creature *c=game_spawn(g,REDACTOR,vadd(g->hero.body.pos,V3(0,0,2)),true,false,-1);assert(c);
    assert(!cast(g,"inscribe Boss\nmass-percent of nearest-foe becomes 60"));
    near(g->hero.ink,20);
    reset(g);assert(cast(g,"inscribe NativeStorm\nremember moisture as ambient-humidity-percent of air\nhumidity-percent of air becomes moisture + 10\nair-pressure of air falls by 20\nair-shear of air becomes 14"));
    unsigned active=0;for(int i=0;i<MAX_FIELDS;i++)active+=g->fields[i].active&&g->fields[i].atmospheric;assert(active==1);
    near(g->humidity,.6f);near(g->pressure,1012);near(g->wind,6);
    reset(g);assert(cast(g,"inscribe Old\ngravity of self becomes 0.65"));near(g->hero.body.gravity_scale,.65f);
    printf("R39 physical laws and air bounds: %u source-derived comparisons; transaction rollback, no-op, baseline scaling, guarded subjects, natural vortex and legacy syntax.\n",cases);
    free(g);free(t);reference_terrain_close();
}
