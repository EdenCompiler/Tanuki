#include "Leaf/model.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static Vertex ref(Vec3 p,Vec3 r,float yaw,float theta,float phi,Color c){
    Vec3 n=V3(cosf(theta)*cosf(phi),sinf(phi),sinf(theta)*cosf(phi));
    Vec3 pos=V3(n.x*r.x,n.y*r.y,n.z*r.z);
    Vec3 norm=V3(n.x/fmaxf(.001f,r.x),n.y/fmaxf(.001f,r.y),n.z/fmaxf(.001f,r.z));
    return (Vertex){vadd(p,rotate_y(pos,yaw)),vunit(rotate_y(norm,yaw)),c};
}
int main(void){
    Mesh original={0},fast={0};
    for(int sides=6;sides<=32;sides+=2){
        int rings=sides/2+1;Vec3 p=V3(.312f,-2,1.9f),r=V3(.25f,.71f,1.42f);float yaw=.97f;
        Color c=RGBA(.3f,.6f,.9f,1);
        mesh_clear(&original);mesh_clear(&fast);
        for(int j=0;j<rings;j++)for(int i=0;i<sides;i++){
            float a=LEAF_TAU*i/sides,b=LEAF_TAU*(i+1)/sides,f=LEAF_PI*j/rings-LEAF_PI*.5f,g=LEAF_PI*(j+1)/rings-LEAF_PI*.5f;
            Vertex v=ref(p,r,yaw,a,f,c),w=ref(p,r,yaw,b,f,c),x=ref(p,r,yaw,b,g,c),y=ref(p,r,yaw,a,g,c);
            mesh_triangle(&original,v,y,x);mesh_triangle(&original,v,x,w);
        }
        mesh_ellipsoid(&fast,p,r,yaw,sides,rings,c);
        assert(original.count==fast.count&&!fast.failed);
        /* Identical complete vertex records including order, normals, colors. */
        assert(!memcmp(original.v,fast.v,fast.count*sizeof(Vertex)));
    }
    mesh_free(&original);mesh_free(&fast);puts("Ellipsoid row reuse: byte-identical vertices for 14 tessellation levels.");return 0;
}
