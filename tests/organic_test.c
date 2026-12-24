#include "../Leaf/organic.h"
#include "../Leaf/topology.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Vec3 curve(float u,void *ctx){(void)ctx;return V3(.9f*sinf(u*2),u*3,.45f*sinf(u*4));}
static Vec3 section(float u,float a,void *ctx){(void)ctx;return V3((.2f+.2f*u)*cosf(a),(.14f+.05f*sinf(u*LEAF_PI))*sinf(a),0);}
static float twist(float u,void *ctx){(void)ctx;return u*LEAF_PI;}
static Color paint(Vec3 p,Vec3 n,float u,float v,void *ctx){(void)p;(void)n;(void)u;(void)ctx;return RGB(.2f,.4f+v*.4f,.5f);}
static void closed(Mesh *m){MeshTopology t;assert(mesh_topology(m,.0001f,&t));assert(t.watertight);assert(t.signed_volume>0);for(size_t i=0;i<m->count;i++)assert(fabsf(vlen(m->v[i].normal)-1)<.001f);}
int main(void){
 Mesh m={0};const AnatomyStation st[]={{0,.25f,.2f,0,0},{1,.8f,.4f,.25f,.3f},{2,.35f,.24f,0,.8f}};
 assert(mesh_anatomy_loft(&m,st,3,32,5,paint,NULL));closed(&m);Bounds b;assert(mesh_bounds(&m,&b));assert(b.min.y==0&&b.max.y==2&&b.max.x>1&&b.max.z>1);
 size_t before=m.count;assert(!mesh_anatomy_loft(&m,st,1,32,5,NULL,NULL)&&m.count==before);
 assert(mesh_flex_sweep(&m,curve,section,twist,32,24,true,true,paint,NULL));closed(&m);assert(mesh_bounds(&m,&b)&&b.max.y>2.95f&&b.max.x>.9f);
 Vec3 rings[3*16];for(int i=0;i<3;i++)for(int j=0;j<16;j++){float a=j*LEAF_TAU/16,r=.3f+.4f*(i==1);rings[i*16+j]=V3(r*sinf(a)+i*.1f,i,r*cosf(a));}
 assert(mesh_morph_loft(&m,rings,3,16,5,true,NULL,NULL));closed(&m);
 const LathePoint ps[]={{0,0},{.6f,.4f},{.4f,1.2f},{0,1.5f}};
 assert(mesh_sculpted_profile(&m,ps,4,40,5,.8f,5,.2f,1,.35f,paint,NULL));closed(&m);
 const MeshLodLevel levels[]={{0,"near"},{30,"mid"},{60,"far"}};assert(!strcmp(mesh_lod_key(45,levels,3),"mid"));assert(!strcmp(mesh_lod_key(60,levels,3),"far"));
 mesh_free(&m);puts("Organic anatomy, flex sweep, morph loft, sculpted profiles and LOD passed.");
}
