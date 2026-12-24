#include "../Tanuki/kinetics.h"
#include "../Tanuki/matter_props.h"
#include "../Tanuki/objects.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/creative.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool cast(Game *g,const char *source){Spell s;SpellError e;return spell_compile(MANDALA,source,&s,&e)&&spell_cast(g,&s,&e);}
static float flat(const void *ctx,float x,float z){(void)ctx;(void)x;(void)z;return 0;}
int main(void){
 Game *g=calloc(1,sizeof*g);Terrain *t=calloc(1,sizeof*t);assert(g&&t);game_init(g,t,7104,TANUKI,SANDBOX);
 creative_set_ink(g,false);g->hero.ink=g->hero.max_ink=100;g->object_count=3;g->creature_count=0;
 g->hero.body.pos=V3(0,0,0);g->hero.yaw=0;
 WorldObject *stone=&g->objects[0],*log=&g->objects[1],*pot=&g->objects[2];
 matter_configure(stone,OBJECT_STONE,V3(3,0,0));matter_configure(log,OBJECT_LOG,V3(4,0,0));
 matter_configure(pot,OBJECT_POT,V3(5,0,0));
 assert(cast(g,"inscribe Propel\nmomentum of nearest-natural becomes 6"));
 assert(fabsf(stone->body.velocity.x-6/stone->body.mass)<.001f&&fabsf(stone->body.velocity.z)<.001f);
 assert(g->hero.ink==98);
 assert(cast(g,"inscribe Turn\nside-momentum of nearest-natural becomes 2"));
 assert(fabsf(kinetic_read(g,&stone->body,false,false)-6)<.001f&&fabsf(kinetic_read(g,&stone->body,true,false)-2)<.001f);
 assert(cast(g,"inscribe Lighten\nmass of nearest-natural becomes 1"));assert(fabsf(kinetic_read(g,&stone->body,false,false)-6)<.001f);
 assert(cast(g,"inscribe Lift\nlift of nearest-natural becomes 3"));assert(stone->body.velocity.y==3);
 Body b={.pos=V3(0,5,0),.mass=2,.gravity_scale=1,.velocity=V3(3,0,0)};
 body_override(&b,1,1,.01f);assert(b.velocity.x==6);body_step(&b,V3(0,0,0),flat,NULL,.02f);assert(b.mass==2&&fabsf(b.velocity.x-3)<.001f);
 /* Two materials have different displacement in the same actual pond. */
 Vec3 p=V3(-113, WATER_LEVEL-.1f,96),q=V3(-110.5f,WATER_LEVEL-.1f,96);
 matter_configure(stone,OBJECT_STONE,p);matter_configure(log,OBJECT_LOG,q);pot->active=false;
 g->hero.body.pos=V3(1500,100,1500);
 for(int i=0;i<180;i++)objects_step(g,1.f/60);
 float rock_y=stone->body.pos.y,log_y=log->body.pos.y;
 assert(rock_y<log_y-.45f&&rock_y<WATER_LEVEL-1);
 body_override(&stone->body,1,.4f,6);
 for(int i=0;i<180;i++)objects_step(g,1.f/60);
 assert(stone->body.pos.y>rock_y+.7f);
 /* Physical claws and blunt collisions affect existing props. */
 g->hero.body.pos=V3(20,0,20);matter_configure(pot,OBJECT_POT,V3(20,0,22));
 assert(kinetic_player_blow(g,V3(0,0,1),false,3,4)&&pot->body.velocity.z>0);
 assert(kinetic_damage_prop(g,pot,15)&&!pot->active);
 printf("Kinetics: radial/side momentum, conserved mass override, 2 Ink natural edit, stone sink %.2f vs log %.2f; lightened stone %.2f, real prop blows and fracture passed.\n",rock_y,log_y,stone->body.pos.y);
 free(g);free(t);
}
