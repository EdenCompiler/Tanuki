#include "scatter.h"
#include <string.h>
void leaf_scatter_init(LeafScatter *g,float x,float z,float cell){
    memset(g,0,sizeof *g);g->min_x=x;g->min_z=z;g->cell=fmaxf(cell,.1f);
}
static int cell(float value,float min,float size){return (int)floorf((value-min)/size);}
bool leaf_scatter_clear(const LeafScatter *g,float x,float z,float radius,float margin){
    if(!g||radius<0||margin<0)return false;
    int cx=cell(x,g->min_x,g->cell),cz=cell(z,g->min_z,g->cell);
    if(cx<0||cz<0||cx>=LEAF_SCATTER_SIDE||cz>=LEAF_SCATTER_SIDE)return false;
    /* Stored radii <= cell: a wider query may span more than 3x3. */
    int n=(int)ceilf((radius+margin+g->cell)/g->cell);
    for(int j=cz-n;j<=cz+n;j++)for(int i=cx-n;i<=cx+n;i++){
        if(i<0||j<0||i>=LEAF_SCATTER_SIDE||j>=LEAF_SCATTER_SIDE)continue;
        for(uint16_t k=g->head[j*LEAF_SCATTER_SIDE+i];k;k=g->circle[k-1].next){
            const LeafScatterCircle c=g->circle[k-1];float dx=x-c.x,dz=z-c.z,r=radius+c.radius+margin;
            if(dx*dx+dz*dz<r*r)return false;
        }
    }
    return true;
}
bool leaf_scatter_reserve(LeafScatter *g,float x,float z,float radius,float margin){
    if(!g||g->count>=LEAF_SCATTER_MAX||radius>g->cell||!leaf_scatter_clear(g,x,z,radius,margin))return false;
    int cx=cell(x,g->min_x,g->cell),cz=cell(z,g->min_z,g->cell),id=cz*LEAF_SCATTER_SIDE+cx;
    g->circle[g->count]=(LeafScatterCircle){x,z,radius,g->head[id]};
    g->head[id]=++g->count;return true;
}
