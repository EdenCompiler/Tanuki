#include "reference_paint.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
LeafPaintTile leaf_reference_paint_tile(unsigned map){
    if(map<1||map>LEAF_PAINT_MAP_COUNT)return (LeafPaintTile){0};
    if(map<=9){unsigned i=map-1;return (LeafPaintTile){(i%3)*260+2,(i/3)*260+2,256};}
    return (LeafPaintTile){782,(map-10)*132+2,128};
}
bool leaf_reference_paint_file(void *context,const char *relative,uint8_t *output,size_t bytes){
    char path[256];snprintf(path,sizeof path,"%s/%s",context?(const char *)context:"assets",relative);
    FILE *f=fopen(path,"rb");if(!f)return false;
    bool ok=fread(output,bytes,1,f)==1&&fgetc(f)==EOF;fclose(f);return ok;
}
bool leaf_reference_paint_atlas(uint8_t *rgba,size_t bytes,LeafPaintLoader loader,void *context){
    if(!rgba||bytes<(size_t)LEAF_PAINT_ATLAS_SIZE*LEAF_PAINT_ATLAS_SIZE*4||!loader)return false;
    uint8_t *rgb=malloc(256u*256u*3u);if(!rgb)return false;
    memset(rgba,255,(size_t)LEAF_PAINT_ATLAS_SIZE*LEAF_PAINT_ATLAS_SIZE*4);
    for(unsigned i=1;i<=LEAF_PAINT_MAP_COUNT;i++){
        LeafPaintTile t=leaf_reference_paint_tile(i);char name[64];snprintf(name,sizeof name,"reference-paint/paint-%02u.rgb",i);
        if(!loader(context,name,rgb,(size_t)t.size*t.size*3)){free(rgb);return false;}
        int n=(int)t.size;
        /* Two repeated texels around each map keep bilinear seams wrapped
           without sampling the next packed material. */
        for(int y=-2;y<n+2;y++)for(int x=-2;x<n+2;x++){
            size_t src=((size_t)((y+n)%n)*n+(x+n)%n)*3;
            size_t dst=((size_t)(t.y+y)*LEAF_PAINT_ATLAS_SIZE+(t.x+x))*4;
            memcpy(rgba+dst,rgb+src,3);
        }
    }
    free(rgb);return true;
}
bool leaf_reference_paint_recipe(unsigned tag,unsigned *map,float *scale,float *strength){
    static const struct {uint8_t tag,map;float scale,strength;} r[]={
        {24,1,.35f,.82f},{48,2,.42f,.92f},{72,3,.37f,.92f},{96,4,.45f,.92f},
        {120,5,.44f,.92f},{144,6,.30f,.92f},{168,7,.70f,.95f},
        {8,3,.40f,.92f},{9,6,.37f,.92f},{10,5,.62f,.92f},{11,11,.72f,.75f},
        {12,8,.30f,.95f},{13,9,.48f,.95f},{14,4,.48f,.92f},{15,2,.35f,.92f},
        {16,8,.28f,.95f},{17,8,.42f,.95f},{18,8,.22f,.95f},{19,8,.37f,.95f},
        {255,10,2.f,1.f}};
    for(unsigned i=0;i<sizeof r/sizeof*r;i++)if(r[i].tag==tag){
        if(map)*map=r[i].map;if(scale)*scale=r[i].scale;if(strength)*strength=r[i].strength;return true;
    }
    return false;
}
static Color sample(const uint8_t *atlas,unsigned map,float u,float v){
    LeafPaintTile t=leaf_reference_paint_tile(map);
    float x=t.x+(u-floorf(u))*t.size-.5f,y=t.y+(v-floorf(v))*t.size-.5f;
    int ix=floorf(x),iy=floorf(y);float a=x-ix,b=y-iy;Color c={0,0,0,1};
    float *channels[3]={&c.r,&c.g,&c.b};
    for(int k=0;k<3;k++){
        const uint8_t*p=atlas+((size_t)iy*LEAF_PAINT_ATLAS_SIZE+ix)*4+k;
        *channels[k]=lerpf(lerpf(p[0],p[4],a),lerpf(p[LEAF_PAINT_ATLAS_SIZE*4],p[LEAF_PAINT_ATLAS_SIZE*4+4],a),b)/255.f;
    }
    return c;
}
Color leaf_reference_paint_sample(const uint8_t *atlas,Vec3 p,Vec3 normal,unsigned tag){
    unsigned map;float scale,strength;
    if(!atlas||!leaf_reference_paint_recipe(tag,&map,&scale,&strength))return RGB(1,1,1);
    Vec3 n=vunit(normal);float x=powf(fabsf(n.x),5),y=powf(fabsf(n.y),5),z=powf(fabsf(n.z),5),sum=fmaxf(.0001f,x+y+z);
    p=vmul(p,scale);
    Color a=sample(atlas,map,p.z,p.y),b=sample(atlas,map,p.x,p.z),c=sample(atlas,map,p.x,p.y);
    return RGB(lerpf(1,(x*a.r+y*b.r+z*c.r)/sum,strength),lerpf(1,(x*a.g+y*b.g+z*c.g)/sum,strength),lerpf(1,(x*a.b+y*b.b+z*c.b)/sum,strength));
}
