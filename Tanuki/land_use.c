#include "land_use.h"
#include "roads.h"
#include <string.h>

static void add(LandFootprint *out,uint16_t *count,LandFootprint f){
    if(*count<LAND_FOOTPRINT_MAX)out[(*count)++]=f;
}
static void building(LandFootprint *out,uint16_t *count,const Building *b){
    float hx=b->width*.5f+.45f,hz=b->length*.5f+.45f;
    add(out,count,(LandFootprint){b->pos.x,b->pos.z,hx,hz,b->yaw,hypotf(hx,hz),LAND_RECT});
}
void land_use_sync(Game *g){
    Terrain *t=g->terrain;
    LandFootprint next[LAND_FOOTPRINT_MAX];uint16_t n=0;
    if(g->mode==STORY||g->mode==SANDBOX){
        /* Built lots remain cleared after destruction; reserved lots do not. */
        for(int i=0;i<g->building_count;i++)if(g->buildings[i].built)building(next,&n,&g->buildings[i]);
        for(int i=0;i<TOWN_COUNT;i++){
            const CityProject *p=&g->city_projects[i];
            if(p->active)building(next,&n,&p->building);
            const HistoryMonument *m=&g->chronicle.monuments[i];
            if(m->placed)add(next,&n,(LandFootprint){m->pos.x,m->pos.z,1.3f,0,0,1.3f,LAND_CIRCLE});
            const CivicRoadPlan *plan=&g->civic_roads[i];
            for(int j=0;j<plan->count;j++){
                const CivicRoad *r=&plan->built[j];if(!r->stage)continue;
                float dx=r->bx-r->ax,dz=r->bz-r->az,half=.5f*hypotf(dx,dz),w=civic_road_width(r);
                add(next,&n,(LandFootprint){(r->ax+r->bx)*.5f,(r->az+r->bz)*.5f,w,half,atan2f(dx,dz),half+w,LAND_ROAD});
            }
        }
    }
    if(n!=t->land_count||memcmp(t->land,next,n*sizeof *next)){
        memcpy(t->land,next,n*sizeof *next);t->land_count=n;t->land_revision++;
    }
    if(g->scar_count!=t->scar_count||memcmp(g->land_scars,t->scars,g->scar_count*sizeof(LandScar))){
        t->scar_count=g->scar_count;memcpy(t->scars,g->land_scars,g->scar_count*sizeof(LandScar));t->land_revision++;
    }
}
bool land_use_clearance(const Terrain *t,float x,float z,float radius){
    for(int i=0;i<t->scar_count;i++){
        const LandScar *s=&t->scars[i];float dx=x-s->x,dz=z-s->z,r=s->radius+radius;
        if(dx*dx+dz*dz<r*r)return true;
    }
    for(int i=0;i<t->land_count;i++){
        const LandFootprint *f=&t->land[i];float dx=x-f->x,dz=z-f->z,r=f->bound+radius;
        if(dx*dx+dz*dz>=r*r)continue;
        if(f->kind==LAND_CIRCLE)return true;
        Vec3 q=rotate_y(V3(dx,0,dz),-f->yaw);
        float a=fmaxf(0,fabsf(q.x)-(f->kind==LAND_ROAD?0:f->half_x));
        float b=fmaxf(0,fabsf(q.z)-f->half_z);
        float margin=radius+(f->kind==LAND_ROAD?f->half_x:0);
        if(a*a+b*b<=margin*margin)return true;
    }
    return false;
}
bool land_use_scar(Game *g,Vec3 p,float radius){
    if((g->mode!=STORY&&g->mode!=SANDBOX)||!isfinite(p.x)||!isfinite(p.z)||!isfinite(radius)||radius<=0)return false;
    radius=clampf(radius,1,6);
    for(int i=0;i<g->scar_count;i++){
        const LandScar *s=&g->land_scars[i];float dx=p.x-s->x,dz=p.z-s->z;
        if(dx*dx+dz*dz<.5625f&&s->radius>=radius)return false;
    }
    if(g->scar_count>=LAND_SCAR_MAX)return false;
    LandScar scar={p.x,p.z,radius};g->land_scars[g->scar_count++]=scar;
    g->terrain->scars[g->terrain->scar_count++]=scar;g->terrain->land_revision++;return true;
}
void land_use_field(Game *g,const Field *f){
    if(!f->active||!(f->element==FIRE||f->source==ARCANE)||f->power<1)return;
    float ground=terrain_height(g->terrain,f->pos.x,f->pos.z);
    if(ground<WATER_LEVEL||fabsf(f->pos.y-ground)>fmaxf(1,f->height))return;
    land_use_scar(g,f->pos,f->radius);
}
