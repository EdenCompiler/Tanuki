#include "../Leaf/fxgeo.h"
#include "../Tanuki/models.h"
#include "../Tanuki/combat.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
static float slope(const void *ctx,float x,float z){(void)ctx;return .2f*x+.1f*z;}
int main(void){
    Mesh lane={0},disk={0},body={0},glow={0};
    LeafShellStyle style={2.4f,.3f,.7f,0};
    leaf_shell_lane(&lane,V3(0,0,0),V3(0,0,10),1,slope,NULL,RGBA(1,.3f,.1f,.8f),style,false);
    assert(lane.count>0);size_t clear=0,solid=0;
    for(size_t i=0;i<lane.count;i++){
        Vertex v=lane.v[i];assert(fabsf(v.position.y-slope(NULL,v.position.x,v.position.z)-.14f)<.001f);
        assert(abs((int)v.surface[0]-153)<=1);assert(abs((int)v.surface[1]-77)<=1);
        clear+=v.color.a==0;solid+=v.color.a>.7f;
    }
    assert(clear&&solid);
    leaf_shell_sector(&disk,V3(0,0,0),0,LEAF_PI,.8f,2,slope,NULL,RGB(1,.5f,.2f),style,true);
    assert(disk.count>0&&disk.count<lane.count*3);
    Projectile shot={.active=true,.enemy=true,.element=NONE,.pos=V3(0,1,0),.vel=V3(0,0,9.5f)};
    assert(model_source_projectile(&body,&glow,&shot,1,false));assert(body.count&&glow.count);
    assert(body.v[0].color.b>body.v[0].color.r);size_t blob=body.count;
    mesh_clear(&body);mesh_clear(&glow);shot.enemy=false;
    assert(model_source_projectile(&body,&glow,&shot,1,true));assert(body.count&&glow.count);
    printf("Source shell: %zu transparent edge vertices, %zu bright interior; terrain projection, packed glow/melt, %zu-vertex ink blob and distinct moon shot.\n",clear,solid,blob);
    mesh_free(&lane);mesh_free(&disk);mesh_free(&body);mesh_free(&glow);return 0;
}
