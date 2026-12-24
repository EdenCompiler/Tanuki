#include "../Tanuki/objects.h"
#include "../Tanuki/magic.h"
#include <string.h>
#include "../Tanuki/matter_props.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
    assert(object_mix_element(FIRE,COLD)==STEAM&&object_mix_element(COLD,FIRE)==STEAM);
    assert(object_mix_element(WATER,CHARGE)==CONDUCTIVE&&object_mix_element(CHARGE,WATER)==CONDUCTIVE);
    assert(matter_duration(STEAM,5)==1.8f);
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,SANDBOX);
    g->object_count=1;g->creature_count=0;g->hero.body.pos=V3(50,100,50);
    Vec3 p=V3(-10,terrain_height(t,-10,-10),-10);
    WorldObject *o=&g->objects[0];matter_configure(o,OBJECT_CRATE,p);
    Projectile shot={.pos=vadd(p,V3(0,.5f,0)),.element=FIRE,.power=1};
    assert(object_shot_hit(g,&shot)&&o->element==FIRE);
    shot.element=WATER;assert(object_shot_hit(g,&shot)&&o->element==STEAM&&o->element_time<=1.8f);
    shot.element=WATER;assert(object_shot_hit(g,&shot)&&o->element==WATER);
    shot.element=COLD;assert(object_shot_hit(g,&shot)&&o->element==ICE);
    shot.element=CHARGE;assert(object_shot_hit(g,&shot)&&o->element==CHARGE);
    shot.element=WATER;assert(object_shot_hit(g,&shot)&&o->element==CONDUCTIVE);
    float duration=o->element_time;shot.element=NONE;
    assert(object_shot_hit(g,&shot)&&o->element_time==duration);
    Mesh m={0};
    for(int e=FIRE;e<=CONDUCTIVE;e++){
        o->element=(Element)e;o->element_time=1;
        matter_effects(&m,g,p,true);assert(m.count>0&&!m.failed);mesh_clear(&m);
    }
    o->element=FIRE;o->element_time=.45f;
    Field *f=&g->fields[0];
    *f=(Field){.pos=p,.radius=3,.height=3,.power=0,.life=4,.active=true};
    objects_step(g,.02f);
    assert(o->element==NONE&&f->element==FIRE&&g->field_dose_time[0]<=.45f);
    for(int i=0;i<20;i++)game_step(g,(MoveInput){0},.03f);
    assert(f->active&&f->element==NONE&&o->element==NONE);
    f->active=false;
    p=o->body.pos;
    assert(world_deposit_matter(g,p,WATER,true));
    ground_matter_step(g,.1f);
    assert(o->element==WATER&&o->element_time<4&&g->doses[0].life==0);
    f->active=true;f->atmospheric=true;f->element=CONDUCTIVE;f->life=2;
    g->field_dose_time[0]=1.2f;
    Spell spell;SpellError error;
    assert(spell_compile(MANDALA,"seal Wind { report read air.wind-material; }",&spell,&error));
    assert(spell_cast(g,&spell,&error)&&strstr(g->notice,"Computed: 7"));
    assert(game_save(g,"build/element-dose-save.bin"));
    assert(game_load(g,t,"build/element-dose-save.bin")&&g->field_dose_time[0]>1&&g->fields[0].element==CONDUCTIVE);
    remove("build/element-dose-save.bin");
    printf("Element matter: seven visible states, conductive mixing, finite transfer, timed steam, no free neutral refresh and ground pickup.\n");
    mesh_free(&m);free(g);free(t);
}
