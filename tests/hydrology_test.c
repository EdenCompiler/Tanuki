#include "../Tanuki/hydrology.h"
#include "../Tanuki/poses.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
int main(void){
 Terrain *t=calloc(1,sizeof*t);assert(t&&terrain_generate(t,12345678));
 WaterSample river=water_sample(t,1160,-555),pond=water_sample(t,-112,96);
 assert(river.wet&&river.river&&river.depth>1&&vlen(river.current)>.6f);
 assert(pond.wet&&!pond.river&&pond.depth>1&&vlen(pond.current)<.2f);
 assert(!water_sample(t,0,0).wet);
 Mesh land={0},surface={0};
 /* One low corner, two dry corners; wet surface is 1/4 of the terrain area. */
 mesh_flat(&land,V3(0,WATER_LEVEL-1,0),V3(2,WATER_LEVEL+1,0),V3(0,WATER_LEVEL+1,2),RGB(0,1,0));
 water_surface_mesh(&surface,&land);assert(surface.count==3);
 float area=vlen(vcross(vsub(surface.v[1].position,surface.v[0].position),vsub(surface.v[2].position,surface.v[0].position)))*.5f;
 assert(fabsf(area-.5f)<.001f);
 for(size_t i=0;i<surface.count;i++){assert(fabsf(surface.v[i].position.y-WATER_LEVEL-.005f)<.0001f);assert(surface.v[i].optics[3]>0);}
 mesh_clear(&land);mesh_clear(&surface);
 terrain_tile_detail(t,&land,166,186,6,true);water_surface_mesh(&surface,&land);assert(surface.count>0&&!surface.failed);
 for(size_t i=0;i<surface.count;i++){Vec3 p=surface.v[i].position;assert(terrain_height(t,p.x,p.z)<=WATER_LEVEL+.03f);}
 Body b={.pos=V3(1160,terrain_height(t,1160,-555),-555),.radius=.42f,.velocity=V3(0,-2,0)};
 for(int i=0;i<60;i++)assert(water_body_step(t,&b,1.f/60));
 assert(b.pos.y>=WATER_LEVEL-.4f&&!b.grounded&&vdot(b.velocity,river.current)>.2f);
 /* The shallow bank keeps actual floor contact instead of forcing a lower y. */
 bool shallow=false;
 for(float z=96;z<110;z+=.05f){WaterSample s=water_sample(t,-112,z);
    if(s.depth>.03f&&s.depth<.12f){b=(Body){.pos=V3(-112,s.level-s.depth,z),.radius=.42f,.grounded=true};float y=b.pos.y;
        assert(water_body_step(t,&b,.02f)&&fabsf(b.pos.y-y)<.0001f&&b.grounded);shallow=true;break;}}
 assert(shallow);
 PokoPose p0=poko_locomotion((PokoPoseInput){.swim=1,.speed=.8f,.time=0});
 PokoPose p1=poko_locomotion((PokoPoseInput){.swim=1,.speed=.8f,.time=.21f});
 assert(fabsf(p0.hip_fl-p1.hip_fl)>.25f&&fabsf(p1.hip_fl-p1.hip_fr)>.5f);

 printf("Hydrology: river flow %.2fm/s, pond %.2fm/s, %.2fm² analytic wet area, %zu detailed shoreline vertices, shallow and floating body support passed.\n",vlen(river.current),vlen(pond.current),area,surface.count);
 mesh_free(&land);mesh_free(&surface);free(t);
}
