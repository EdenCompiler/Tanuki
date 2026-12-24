#include "reference_terrain.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { float x,z,radius,ramp,height; } RefSite;
typedef struct { float h,u,v,red,green,nx,ny,nz; } RefNode;
typedef struct {
    RefNode *nodes;
    RefSite *sites;
    size_t site_count;
    int cells;
    bool normals;
} RefGrid;
static RefGrid mobile,desktop;
static uint32_t word(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p){uint32_t u=word(p);float f;memcpy(&f,&u,4);return f;}
static void close_grid(RefGrid *g){free(g->nodes);free(g->sites);*g=(RefGrid){0};}
void reference_terrain_close(void){close_grid(&mobile);close_grid(&desktop);}
bool reference_terrain_active(void){return mobile.nodes||desktop.nodes;}
bool reference_terrain_open_memory(const void *input,size_t len){
    const unsigned char *p=input;
    if(!p||len<12)return false;
    bool normals=!memcmp(p,"LTG2",4);
    if(!normals&&memcmp(p,"LTG1",4))return false;
    unsigned cells=word(p+4);if(cells!=360&&cells!=720)return false;
    size_t n=word(p+8),grid=(size_t)(cells+1)*(cells+1),stride=normals?32:20;
    if(n>4096||len!=12+20*n+stride*grid)return false;
    RefGrid g={.nodes=calloc(grid,sizeof(RefNode)),.sites=calloc(n?n:1,sizeof(RefSite)),
               .site_count=n,.cells=(int)cells,.normals=normals};
    if(!g.nodes||!g.sites)goto fail;
    p+=12;
    for(size_t i=0;i<n;i++,p+=20){
        RefSite s={f32(p),f32(p+4),f32(p+8),f32(p+12),f32(p+16)};
        if(!isfinite(s.x)||!isfinite(s.z)||!isfinite(s.radius)||!isfinite(s.ramp)||
           !isfinite(s.height)||s.radius<0||s.ramp<0)goto fail;
        g.sites[i]=s;
    }
    for(size_t i=0;i<grid;i++,p+=stride){
        RefNode v={f32(p),f32(p+4),f32(p+8),f32(p+12),f32(p+16),0,1,0};
        if(normals){v.nx=f32(p+20);v.ny=f32(p+24);v.nz=f32(p+28);}
        if(!isfinite(v.h)||!isfinite(v.u)||!isfinite(v.v)||!isfinite(v.red)||!isfinite(v.green)||
           !isfinite(v.nx)||!isfinite(v.ny)||!isfinite(v.nz))goto fail;
        g.nodes[i]=v;
    }
    RefGrid *target=cells==720?&desktop:&mobile;
    close_grid(target);*target=g;return true;
fail:close_grid(&g);return false;
}
bool reference_terrain_open(const char *path){
    FILE *f=fopen(path,"rb");if(!f)return false;
    if(fseek(f,0,SEEK_END)){fclose(f);return false;}long n=ftell(f);
    if(n<12||n>18000000||fseek(f,0,SEEK_SET)){fclose(f);return false;}
    unsigned char *p=malloc((size_t)n);if(!p){fclose(f);return false;}
    bool ok=fread(p,1,(size_t)n,f)==(size_t)n&&reference_terrain_open_memory(p,(size_t)n);
    fclose(f);free(p);return ok;
}
static float mask(const RefGrid *g,float x,float z){
    float m=1;
    for(size_t j=0;j<g->site_count;j++){
        RefSite s=g->sites[j];float dx=x-s.x,dz=z-s.z,r=s.radius+s.ramp,end=r+15;
        if(fabsf(dx)>=end||fabsf(dz)>=end)continue;
        float d2=dx*dx+dz*dz;
        if(d2<end*end){m=fminf(m,smoothstep(r,end,sqrtf(d2)));if(m==0)break;}
    }
    return m;
}
static const RefGrid *grid_for(const Terrain *t){return t&&t->reference_cells==720?&desktop:&mobile;}
bool reference_terrain_generate(Terrain *t,uint32_t seed){
    if(!t)return false;
    /* Source desktop stock is 5m; world-seed templates (including mobile) use 10m. */
    const RefGrid *g=!seed&&desktop.nodes?&desktop:&mobile;
    if(!g->nodes)return false;
    int n=g->cells+1;t->reference_cells=g->cells;
    float *height=g->cells==720?t->reference_height:t->height;
    for(int z=0;z<n;z++)for(int x=0;x<n;x++){
        size_t i=(size_t)z*n+x;float h=g->nodes[i].h;
        if(seed){float wx=x*CELL_SIZE-1800,wz=z*CELL_SIZE-1800,m=mask(g,wx,wz);
            if(m>0)h+=m*(3+12*smoothstep(20,105,h))*smoothstep(0,8,fabsf(h-WATER_LEVEL))*leaf_seed_field(seed,wx,wz);
        }
        height[i]=h;
    }
    if(g->cells==720){
        for(int z=0;z<TERRAIN_STRIDE;z++)for(int x=0;x<TERRAIN_STRIDE;x++)
            t->height[z*TERRAIN_STRIDE+x]=height[(2*z)*n+2*x];
    }
    return true;
}
static void weights(const RefGrid *g,float x,float z,int *ix,int *iz,float w[4]){
    float scale=(float)g->cells/TERRAIN_SIZE;
    float gx=clampf((x+1800)*scale,0,(float)g->cells),gz=clampf((z+1800)*scale,0,(float)g->cells);
    *ix=(int)fminf((float)(g->cells-1),floorf(gx));*iz=(int)fminf((float)(g->cells-1),floorf(gz));
    float u=gx-*ix,v=gz-*iz;w[0]=1-u-v;w[1]=u;w[2]=v;w[3]=0;
    if(u+v>1){w[0]=0;w[1]=1-v;w[2]=1-u;w[3]=u+v-1;}
}
static bool masks_for(const RefGrid *g,float x,float z,float out[4]){
    if(!g->nodes||!out)return false;
    int ix,iz,n=g->cells+1;float w[4];
    weights(g,x,z,&ix,&iz,w);
    for(int k=0;k<4;k++)out[k]=0;
    for(int k=0;k<4;k++){
        const RefNode *p=&g->nodes[(iz+(k>>1))*n+ix+(k&1)];
        out[0]+=w[k]*p->u;out[1]+=w[k]*p->v;out[2]+=w[k]*p->red;out[3]+=w[k]*p->green;
    }
    out[2]=1-out[2];out[3]=1-out[3];return true;
}
bool reference_terrain_masks(float x,float z,float out[4]){return masks_for(&mobile,x,z,out);}
bool reference_terrain_masks_for(const Terrain *t,float x,float z,float out[4]){return masks_for(grid_for(t),x,z,out);}
static Vec3 node_normal(const Terrain *t,const RefGrid *g,int x,int z){
    int n=g->cells+1;const RefNode *p=&g->nodes[z*n+x];
    if(!t->seed&&g->normals)return V3(p->nx,p->ny,p->nz);
    const float *h=g->cells==720?t->reference_height:t->height;
    int l=x?x-1:x,r=x<g->cells?x+1:x,b=z?z-1:z,f=z<g->cells?z+1:z;
    float dx=h[z*n+l]-h[z*n+r],ny=2*TERRAIN_SIZE/g->cells,dz=h[b*n+x]-h[f*n+x];
    if(t->seed){float norm=1/sqrtf(dx*dx+ny*ny+dz*dz);return V3(dx*norm,ny*norm,dz*norm);}
    return vunit(V3(dx,ny,dz));
}
bool reference_terrain_node(const Terrain *t,int x,int z,float *height,Vec3 *normal,float out[4]){
    const RefGrid *g=grid_for(t);
    if(!g->nodes||!t||!t->reference_grid||x<0||z<0||x>g->cells||z>g->cells||!height||!normal||!out)return false;
    size_t n=(size_t)z*(g->cells+1)+x;const RefNode *p=&g->nodes[n];
    *height=(g->cells==720?t->reference_height:t->height)[n];*normal=node_normal(t,g,x,z);
    out[0]=p->u;out[1]=p->v;out[2]=1-p->red;out[3]=1-p->green;return true;
}
bool reference_terrain_atlas(const Terrain *t,float x,float z,float out[5]){
    const RefGrid *g=grid_for(t);
    if(!g->nodes||!t||!t->reference_grid||!out)return false;
    int ix,iz,n=g->cells+1;float w[4];weights(g,x,z,&ix,&iz,w);
    memset(out,0,5*sizeof(float));
    const float *h=g->cells==720?t->reference_height:t->height;
    for(int k=0;k<4;k++){
        if(w[k]==0)continue;
        int a=ix+(k&1),b=iz+(k>>1);size_t i=(size_t)b*n+a;
        Vec3 normal=node_normal(t,g,a,b);
        out[0]+=w[k]*h[i];out[1]+=w[k]*g->nodes[i].u;out[2]+=w[k]*g->nodes[i].v;
        out[3]+=w[k]*normal.x;out[4]+=w[k]*normal.z;
    }
    return true;
}
float reference_terrain_base_height(const Terrain *t,float x,float z){
    const RefGrid *g=grid_for(t);if(!g->nodes)return terrain_visual_height(t,x,z);
    float scale=(float)g->cells/TERRAIN_SIZE;
    float gx=clampf((x+1800)*scale,0,(float)g->cells),gz=clampf((z+1800)*scale,0,(float)g->cells);
    int i=(int)fminf(g->cells-1,floorf(gx)),j=(int)fminf(g->cells-1,floorf(gz)),n=g->cells+1;
    float u=gx-i,v=gz-j;
    const RefNode *a=&g->nodes[j*n+i],*b=a+1,*c=a+n,*d=c+1;
    return u+v<=1?a->h+u*(b->h-a->h)+v*(c->h-a->h):d->h+(1-u)*(c->h-d->h)+(1-v)*(b->h-d->h);
}
