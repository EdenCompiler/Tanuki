#include "../Tanuki/mod_api.h"
#include "../Tanuki/mod_content_ext.h"
#include "../Leaf/deform.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
/* Source example moon-garden beacon, preserving dimensions, materials and
   glimmer .55+.20*sin(2*time). Native ModC adds a child and custom lathe. */
typedef struct {const char *key;float matrix[16], color[4],glow;} FixturePart;
typedef struct {float time;FixturePart parts[4];} ModFixture;
#include "fixtures/r39_mod_content.h"
static const char source[]=
"mesh bowl { sides=12; caps=true; ring(.2,0); ring(.32,.2); ring(.34,.25); } "
"rig beacon { "
"part foot {mesh=\"cylinder\"; surface=\"stone\"; scale=(.65,.22,.65); color=(.37,.42,.35); } "
"part stem {mesh=\"cylinder\"; at=(0,.2,0); scale=(.12,1,.12); color=(.47,.34,.22); } "
"part lantern {mesh=\"sphere\"; at=(0,1.25,0); scale=(.4,.48,.4); color=(.95,.72,.38); glow=.55; glow_swing=.2; frequency=2; } "
"part ring {mesh=\"torus\"; at=(0,1.2,0); scale=(.48,.10,.48); color=(.52,.34,.22); } "
"part cup {mesh=custom bowl; parent=stem; at=(1,0,0); scale=(1,1,1); surface=\"jade\"; } } "
"placement garden { rig=beacon; at=(-5.5,0,5.5); } "
"placement keeper { rig=beacon; actor=guide; } "
"translation pt-br \"The Moon Garden\"=\"O Jardim Lunar\"; "
"data mana = 12; data open = true; data title = \"Garden\"; data point = (1,2,3);";
typedef struct{const char*p;char tok[512];bool quoted,bad;} TestParser;
static void next(void *arg){TestParser*p=arg;while(isspace((unsigned char)*p->p))++p->p;p->quoted=*p->p=='"';int n=0;if(p->quoted){p->p++;while(*p->p&&*p->p!='"')p->tok[n++]=*p->p++;if(*p->p)p->p++;}else if(*p->p&&strchr("{}();=,",*p->p))p->tok[n++]=*p->p++;else while(*p->p&&!isspace((unsigned char)*p->p)&&!strchr("{}();=,\"",*p->p))p->tok[n++]=*p->p++;p->tok[n]=0;}
static bool err(void*arg,const char*s){TestParser*p=arg;p->bad=true;fprintf(stderr,"%s\n",s);return false;}
static void parse(ModContentExt *ext,const char*text){TestParser p={.p=text};ModExtParser mp={&p,p.tok,&p.quoted,next,err};next(&p);while(p.tok[0]){char key[64];strcpy(key,p.tok);next(&p);assert(mod_ext_parse(ext,"garden",0,key,&mp));}assert(!p.bad);}
static float ground(const void *p,float x,float z){(void)p;(void)x;(void)z;return 4;}
int main(void){ModRegistry *registry=calloc(1,sizeof *registry);assert(registry);char integration_error[160];assert(mod_load_file(registry,"examples/mods/moon-garden/mod.mc",integration_error));assert(registry->count==1&&registry->extension.rig_count==1);assert(!mod_compile(registry,"mod bad { api=6; data foo=1; }",integration_error));assert(registry->count==1&&!mod_ext_data(&registry->extension,3,"bad.foo"));assert(!mod_compile(registry,"mod bad { api=7; placement missing { rig=none; } }",integration_error));assert(registry->count==1);free(registry);ModContentExt *e=calloc(1,sizeof*e);assert(e);parse(e,source);char msg[160];assert(mod_ext_validate(e,0,msg));assert(e->mesh_count==1&&e->rig_count==1&&e->placement_count==2&&e->translation_count==1&&e->data_count==4);assert(!strcmp(mod_ext_translate(e,1,"pt-br","The Moon Garden"),"O Jardim Lunar"));assert(!strcmp(mod_ext_translate(e,0,"pt-br","The Moon Garden"),"The Moon Garden"));assert(mod_ext_data(e,1,"garden.mana")->number==12);assert(mod_ext_data(e,1,"garden.open")->kind==MOD_EXT_BOOL);assert(mod_ext_data(e,1,"garden.point")->vector.z==3);assert(!mod_ext_data(e,0,"garden.title"));
const ModExtRig*r=mod_ext_rig(e,1,"garden.beacon");assert(r);Mat4 m[MOD_EXT_PARTS];for(size_t i=0;i<sizeof reference/sizeof *reference;i++){const ModFixture*f=reference+i;mod_ext_pose(r,(ModelRoot){V3(0,0,0),0,1},f->time,m);for(int j=0;j<4;j++){const ModExtPart*p=r->parts+j;const FixturePart*q=f->parts+j;assert(!strcmp(p->mesh,q->key));for(int k=0;k<16;k++)assert(fabsf(m[j].m[k]-q->matrix[k])<1e-5);assert(fabsf(p->tint.r-q->color[0])<1e-5);assert(fabsf(p->tint.g-q->color[1])<1e-5);assert(fabsf(p->tint.b-q->color[2])<1e-5);assert(fabsf(p->glow+p->glow_swing*sinf(f->time*p->frequency+p->phase)-q->glow)<1e-5);}}mod_ext_pose(r,(ModelRoot){V3(-5.5,4,5.5),0,1},0,m);assert(fabsf(m[2].m[13]-5.25f)<1e-5);assert(fabsf(m[4].m[12]+4.5f)<1e-5);assert(fabsf(m[4].m[13]-4.2f)<1e-5);Mesh a={0},b={0};mod_ext_render_placements(e,1,&a,V3(-5.5,4,5.5),0,ground,NULL);mod_ext_render_placements(e,1,&b,V3(-5.5,4,5.5),LEAF_PI/4,ground,NULL);assert(a.count&&a.count==b.count);int animated=0;for(size_t i=0;i<a.count;i++){assert(isfinite(a.v[i].position.x));if(a.v[i].surface[2]!=b.v[i].surface[2])animated++;}assert(animated>0);size_t n=a.count;mod_ext_render_placements(e,0,&a,V3(-5.5,4,5.5),0,ground,NULL);assert(a.count==n);mesh_clear(&b);assert(mod_ext_render_actor(e,1,"garden.guide",&b,(ModelRoot){V3(0,0,0),0,1},0));assert(b.count==n);assert(!mod_ext_render_actor(e,0,"garden.guide",&b,(ModelRoot){V3(0,0,0),0,1},0));mesh_free(&a);mesh_free(&b);mod_ext_cache_clear();free(e);puts("ModC content extension: source beacon matrices, custom lathe, actor override, localized text, namespaced typed data, active-mask and animated emission verified.");return 0;}
