#include "../Leaf/scene_batch.h"
#include <assert.h>
#include <stdio.h>
static void triangle(Mesh *m,float x){mesh_flat(m,V3(x,0,0),V3(x,1,0),V3(x,0,1),RGB(1,1,1));}
int main(void){
    Mesh m={0},near={0};
    for(int i=0;i<12;i++)triangle(&m,(float)i);
    LeafSceneRange r[]={{0,6,V3(20,0,0)},{6,6,V3(2,0,0)},{15,9,V3(1,0,0)},{24,6,V3(4,0,0)}};
    assert(leaf_scene_partition(&m,&near,r,4,V3(0,0,0),8,15));
    assert(near.count==15&&m.count==21);
    assert(near.v[0].position.x==2&&near.v[6].position.x==5);
    assert(m.v[0].position.x==0&&m.v[6].position.x==4&&m.v[9].position.x==8);
    LeafSceneRange bad[]={{0,5,V3(0,0,0)}};
    assert(!leaf_scene_partition(&m,&near,bad,1,V3(0,0,0),8,30));assert(m.count==21);
    mesh_free(&near);mesh_free(&m);
    puts("Leaf scenery batches preserve whole objects, nearest priority, source triangle order and exact vertex totals.");
}
