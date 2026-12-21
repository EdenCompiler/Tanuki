#include "../Tanuki/sculpts.h"
#include "../Leaf/topology.h"
#include "../Leaf/deform.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 for(int id=0;id<SC_COUNT;id++)for(int lite=0;lite<2;lite++){
    const Mesh *m=game_sculpt_mesh((GameSculpt)id,lite!=0);
    if(!m){fprintf(stderr,"%s [%d] failed\n",game_sculpt_name(id),lite);return 2;}
    MeshTopology t;
    assert(mesh_topology(m,(id==SC_HUMAN_HEAD||id>=SC_HARE_BODY)?.000002f:.0001f,&t));
    fprintf(stderr,"%s [%d]: %zu triangles, %zu components, watertight=%d, degenerate=%zu, volume=%g\n",
        game_sculpt_name(id),lite,m->count/3,t.components,t.watertight,t.degenerate_triangles,t.signed_volume);
    if((id<SC_VILLAGE_GATE||id>=SC_HARE_BODY)&&(!t.watertight||t.degenerate_triangles||t.signed_volume<=0))return 3;
    assert(game_sculpt_mesh(id,lite!=0)==m);
 }
 for(int id=SC_PAW;id<=SC_FIST;id++){
   const Mesh *m=game_sculpt_compact((GameSculpt)id),*lite=game_sculpt_mesh((GameSculpt)id,true);
   assert(m&&m->count<lite->count*.55f);
   MeshTopology t;assert(mesh_topology(m,.0001f,&t)&&t.watertight&&t.components==1&&!t.degenerate_triangles);
   Bounds a,b;assert(mesh_bounds(m,&a)&&mesh_bounds(lite,&b));
   assert(vlen(vsub(a.min,b.min))<.10f&&vlen(vsub(a.max,b.max))<.10f);
 }
 Mesh placed={0};assert(game_sculpt_part(&placed,SC_FINIAL,true,(ModelRoot){V3(3,0,4),.2,2},V3(0,1,0),V3(.5,.5,.5),RGB(1,1,1)));
 Bounds b;assert(mesh_bounds(&placed,&b)&&b.min.y>1.99f&&b.max.y>2.5f);mesh_free(&placed);
 for(int lite=0;lite<2;lite++){
   const Mesh *l=game_bird_wing(false,lite,-1),*r=game_bird_wing(true,lite,-1),*up=game_bird_wing(false,lite,1);
   assert(l&&r&&up&&l->count==r->count&&l->count==up->count);
   Bounds a,b,c;assert(mesh_bounds(l,&a)&&mesh_bounds(r,&b)&&mesh_bounds(up,&c));
   assert(fabsf(a.max.x+b.min.x)<.001f && fabsf(a.min.x+b.max.x)<.001f);
   assert(c.max.y>a.max.y+.05f);
 }
 game_sculpt_destroy();puts("All 30 original game sculpts and 2 hierarchical assemblies, two LODs and wing skin poses passed.");
}
