#include "../Tanuki/community.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/reference_scenery.h"
#include "../Tanuki/life.h"
#include "../Tanuki/magic.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {int op,town,clock,caster,value,offset;int rep[6],heat[6],incidents[6],reported;int score[24],memory[24];} LawFrame;
#include "fixtures/r39_school_law.h"
#define COUNT(a) (sizeof(a)/sizeof(*(a)))
static Vec3 center(int t,float dx){return vadd(town_defs[t].pos,V3(dx,0,0));}
static int score(Game*g,int index){return index%2?g->cold_people[index/2].relation:g->creatures[index/2].relation;}
static bool witness(Game*g,int index){return index%2?(g->cold_people[index/2].flags&16)!=0:g->creatures[index/2].magic_witness;}
static void witnesses(Game*g){
    g->creature_count=12;g->cold_count=12;
    memset(g->creatures,0,sizeof g->creatures);memset(g->cold_people,0,sizeof g->cold_people);memset(g->life,0,sizeof g->life);
    for(int j=0;j<24;j++){
        int t=j/4,r=j%4;Creature c=community_resident_profile(g,t,r);c.body.pos=center(t,(float[]){0,6.9f,7.1f,9.1f}[r]);
        if(j%2==0){g->creatures[j/2]=c;g->life[j/2]=(ResidentLife){.live=true,.seed=c.seed,.id=1+j};}
        else g->cold_people[j/2]=(ColdCitizen){.life={.live=true,.seed=c.seed,.id=1+j},.town=c.town,.role=c.role,.species=c.species,
            .job=c.job,.temperament=c.temperament,.name_key=c.name_key,.relation=c.relation,.pos=c.body.pos,.flags=c.handborn?1:0};
    }
}
int main(void){
    assert(reference_terrain_open("assets/reference-terrain.ltg"));assert(reference_scenery_open("assets/reference-scenery-mobile.lsc",false));
    Game*g=calloc(1,sizeof *g);Terrain*t=calloc(1,sizeof *t);assert(g&&t);game_init(g,t,0,TANUKI,STORY);witnesses(g);
    unsigned full=0,townchecks=0,personchecks=0,failed=0;
    for(unsigned k=0;k<COUNT(law);k++){
        const LawFrame*f=law+k;g->time=f->clock;
        Field*field=g->fields;Vec3 p=center(f->town,f->offset),caster=f->caster<0?V3(0,0,0):center(f->caster,0);
        switch(f->op){
        case 0:community_source_public_magic(g,p);break;
        case 1:*field=(Field){.active=true,.source=f->value==1?ARCANE:NATURAL};g->source_field_reported[0]=0;/* fallthrough */
        case 2:field->pos=p;community_source_field_witness(g,field,f->caster<0?NULL:&caster);break;
        case 4:community_source_reputation(g,f->town,f->value);break;
        }
        bool ok=g->source_field_reported[0]==f->reported;
        if(!ok&&failed<8)fprintf(stderr,"frame %u field bit %d/%d\n",k,g->source_field_reported[0],f->reported);
        for(int i=0;i<6;i++){
            bool same=g->towns[i].trust==f->rep[i]&&community_source_suspicion(g,i)==f->heat[i]&&g->source_weaving_incidents[i]==(uint32_t)f->incidents[i];
            townchecks+=same;ok&=same;
            if(!same&&failed<8)fprintf(stderr,"frame %u town %d trust%d/%d heat%d/%d count%u/%d\n",k,i,g->towns[i].trust,f->rep[i],community_source_suspicion(g,i),f->heat[i],g->source_weaving_incidents[i],f->incidents[i]);
        }
        for(int i=0;i<24;i++){
            bool same=score(g,i)==f->score[i]&&witness(g,i)==(bool)f->memory[i];personchecks+=same;ok&=same;
            if(!same&&failed<8)fprintf(stderr,"frame %u person %d score%d/%d memory%d/%d\n",k,i,score(g,i),f->score[i],witness(g,i),f->memory[i]);
        }
        if(ok)full++;else failed++;
    }
    printf("R39 school law: %u/%zu full frames; %u/%zu town data; %u/%zu active/cold resident state.\n",full,COUNT(law),townchecks,COUNT(law)*6,personchecks,COUNT(law)*24);
    // Runtime binding and cast initiation, preview isolation. An actual valid
    // Mandala or Loom cast in fearful human lands invokes public law exactly once.
    game_init(g,t,0,TANUKI,STORY);witnesses(g);g->time=1;g->hero.body.pos=center(1,0);g->hero.ink=g->hero.max_ink=20;g->hero.rank=4;
    Spell*s=calloc(1,sizeof *s);assert(s);SpellError error={0};SpellPreview preview;
    assert(spell_compile(LOOM,"weave wind repel disc 0 2 1 2",s,&error)||spell_compile(LOOM,spell_recipe(LOOM,0),s,&error));
    int old=g->towns[1].trust;
    assert(spell_preview(g,s,&preview,&error)&&g->towns[1].trust==old&&g->source_weaving_incidents[1]==0);
    assert(spell_cast(g,s,&error));
    assert(g->towns[1].trust==old-4-12&&community_source_suspicion(g,1)==18&&g->source_weaving_incidents[1]==1);
    community_source_field_witness(g,g->fields,NULL);assert(g->source_weaving_incidents[1]==1);
    // Market reopening after six-point daily decay without advancing economy.
    community_source_reputation(g,1,100);assert(community_source_suspicion(g,1)==0);
    // Focused campaigns use the fixed 86m settlement instead of the
    // growing civic radius, even before the new settlement has grown.
    game_init(g,t,0,TANUKI,STORY);witnesses(g);g->time=10;
    g->creatures[0].body.pos=center(0,70);g->fields[0]=(Field){.active=true,.source=NATURAL,.pos=center(0,70)};
    community_source_field_witness(g,g->fields,NULL);assert(!g->source_weaving_incidents[0]);
    g->pilgrimage.enabled=true;community_source_field_witness(g,g->fields,NULL);assert(g->source_weaving_incidents[0]==1);
    // Stable first victim, cone, combat exclusion, exact cooldown, no bodily
    // damage or military alert from a civilian slash.
    game_init(g,t,0,TANUKI,STORY);witnesses(g);
    g->hero.body.pos=center(0,0);g->time=5;g->creatures[0].body.pos=vadd(g->hero.body.pos,V3(0,0,2));
    g->cold_people[0].pos=vadd(g->hero.body.pos,V3(0,0,1));int before=score(g,0),other=score(g,1);float civilian_hp=g->creatures[0].hp;
    old=g->towns[0].trust;community_source_civilian_claw(g,0,false);assert(score(g,0)==before-15&&score(g,1)==other&&g->towns[0].trust==old-15&&g->creatures[0].hp==civilian_hp&&g->source_claw_alarm[0]==6.2f&&g->towns[0].alarm_until==0);
    g->time=6.19f;community_source_civilian_claw(g,0,false);assert(score(g,0)==before-15);
    g->time=6.2f;community_source_civilian_claw(g,LEAF_PI,false);assert(score(g,0)==before-15); // wrong-facing arc
    Creature*enemy=game_spawn(g,COMMA,vadd(g->hero.body.pos,V3(0,0,3)),true,false,-1);assert(enemy);
    community_source_civilian_claw(g,0,false);assert(score(g,0)==before-15);enemy->alive=false;
    community_source_civilian_claw(g,LEAF_PI,true);assert(score(g,0)==before-30);
    printf("Claw: source order, facing/spin, foe exemption, 1.2-second cooldown and independent alarm passed. Focused territory boundary passed.\n");
    free(s);free(g);free(t);
    return failed!=0;
}
