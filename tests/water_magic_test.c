#include "../Tanuki/water_magic.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/objects.h"
#include "../Tanuki/creative.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool run(Game *g,School school,const char *source){Spell s;SpellError e;return spell_compile(school,source,&s,&e)&&spell_cast(g,&s,&e);}
int main(void){
 Game *g=calloc(1,sizeof*g);Terrain *t=calloc(1,sizeof*t);assert(g&&t);game_init(g,t,12345678,TANUKI,SANDBOX);
 creative_set_ink(g,false);g->hero.ink=g->hero.max_ink=100;
 Spell draw,emit;SpellError e;SpellPreview a,b;
 assert(spell_compile(MANDALA,"inscribe Draw\ndraw water with 2 across 12",&draw,&e));
 assert(spell_compile(MANDALA,"inscribe Send\nsend water with 2 across 12",&emit,&e));
 g->hero.body.pos=V3(0,0,0);assert(!spell_preview(g,&draw,&a,&e)&&strstr(e.message,"physical water"));
 assert(!spell_cast(g,&draw,&e)&&g->hero.ink==100);
 g->hero.body.pos=V3(-112,WATER_LEVEL,96);assert(spell_preview(g,&draw,&a,&e)&&spell_preview(g,&emit,&b,&e));
 assert(a.ink_cost==3&&b.ink_cost==7&&g->hero.ink==100);
 assert(spell_cast(g,&draw,&e));assert(g->shots[0].active&&g->shots[0].element==WATER);
 float natural=g->shots[0].power;assert(spell_cast(g,&emit,&e)&&g->shots[1].power>natural);
 assert(run(g,MANDALA,"inscribe Read\nask water-near of self"));
 assert(strstr(g->notice,"1")!=NULL);
 assert(run(g,LOOM,"warp 0 2 2 thread wind form disc flow orbit 2 hold 3 bind dye wind water"));
 Field *f=&g->fields[0];assert(f->active&&f->element==WATER&&g->field_dose_time[0]<=2.4f);
 field_deposit_matter(g,f,FIRE,4);assert(f->element==STEAM);
 f->element=CHARGE;g->field_dose_time[0]=2;water_field_react(g,f);assert(f->element==CONDUCTIVE);
 Vec3 p=V3(-112,terrain_height(t,-112,96),96);
 assert(world_deposit_matter(g,p,COLD,true)&&g->doses[0].element==ICE&&g->doses[0].pos.y==WATER_LEVEL);
 Body actor={.pos=V3(-112,WATER_LEVEL-.3f,96),.velocity=V3(0,-1,0),.radius=.42f};
 assert(water_ice_at(g,actor.pos));water_magic_body(g,&actor,.02f);assert(actor.grounded&&fabsf(actor.pos.y-WATER_LEVEL-.045f)<.001f);
 assert(world_deposit_matter(g,p,FIRE,true)&&g->doses[0].element==STEAM&&!water_ice_at(g,actor.pos));
 Creature *c=game_spawn(g,WOLF,p,true,false,-1);assert(c);c->body.pos.y=WATER_LEVEL-.2f;water_wet_creature(g,c);assert(c->element==WATER&&c->wetness>0);
 world_apply_element(g,c,CHARGE,2);assert(c->element==CONDUCTIVE);
 printf("Natural draw %.0f Ink vs %.0f arcane, projectile power %.1f vs %.1f, source-limited Loom dye, steam/conduction, solid melting ice and wet creature passed.\n",a.ink_cost,b.ink_cost,natural,g->shots[1].power);
 free(g);free(t);
}
