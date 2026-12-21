#include "hydrology.h"

typedef struct {float ax,az,bx,bz;} RiverSegment;
static const RiverSegment channels[]={
    {1180,-745,1215,-650},{1215,-650,1160,-555},{1160,-555,1240,-455},
    {1240,-455,1190,-335},{1190,-335,1100,-165},{-1310,-720,-1250,-625},
    {1300,-710,1270,-620},{1270,-620,1160,-555},{-1420,-610,-1350,-548},
    {-1350,-548,-1300,-510},{-1250,-625,-1300,-510},{-1300,-510,-1180,-400},
    {-1180,-400,-1110,-250},{-1110,-250,-1130,-80},{-160,1320,-80,1380},
    {-80,1380,65,1350},{65,1350,210,1400},{210,1400,395,1390},{395,1390,595,1420}
};
float water_channel_distance(float x,float z,Vec3 *downstream){
    float best=10000;Vec3 direction={0};
    for(unsigned i=0;i<sizeof channels/sizeof channels[0];i++){
        const RiverSegment *s=&channels[i];
        if(x<fminf(s->ax,s->bx)-85||x>fmaxf(s->ax,s->bx)+85||
           z<fminf(s->az,s->bz)-85||z>fmaxf(s->az,s->bz)+85)continue;
        float dx=s->bx-s->ax,dz=s->bz-s->az;
        float u=clampf(((x-s->ax)*dx+(z-s->az)*dz)/(dx*dx+dz*dz),0,1);
        float d=hypotf(x-s->ax-u*dx,z-s->az-u*dz);
        if(d<best){best=d;direction=vunit(V3(dx,0,dz));}
    }
    if(downstream)*downstream=direction;
    return best;
}
static WaterSample water_at_height(float x,float z,float bed){
    WaterSample s={.level=WATER_LEVEL,.depth=fmaxf(0,WATER_LEVEL-bed)};
    s.wet=s.depth>.0001f;if(!s.wet)return s;
    Vec3 downstream;float d=water_channel_distance(x,z,&downstream);
    s.river=d<58;
    if(s.river){float strength=1.5f*(1-smoothstep(9,58,d))*smoothstep(0,.7f,s.depth);
        s.current=vmul(downstream,strength);}
    else{float angle=.8f+.35f*leaf_fbm(x*.013f,z*.013f,2);
        s.current=vmul(V3(sinf(angle),0,cosf(angle)),.11f*smoothstep(0,.6f,s.depth));}
    return s;
}
WaterSample water_sample(const Terrain *t,float x,float z){
    return water_at_height(x,z,terrain_height(t,x,z));
}
static uint8_t packed(float x){return (uint8_t)(clampf(x,0,1)*255+.5f);}
static Vertex surface_vertex(Vec3 p){
    WaterSample s=water_at_height(p.x,p.z,p.y);
    float d=smoothstep(0,3.5f,s.depth);
    Color shallow=RGB(.35f,.64f,.56f),deep=RGB(.11f,.33f,.49f);
    Color c=RGBA(lerpf(shallow.r,deep.r,d),lerpf(shallow.g,deep.g,d),lerpf(shallow.b,deep.b,d),
                 lerpf(.28f,.91f,smoothstep(0,1.5f,s.depth)));
    Vec3 flow=vlen(s.current)>.001f?vunit(s.current):V3(.85f,0,.53f);
    p.y=WATER_LEVEL+.005f;
    Vertex v={p,V3(0,1,0),c};
    v.optics[0]=packed(s.depth/3.5f);v.optics[1]=packed(flow.x*.5f+.5f);
    v.optics[2]=packed(flow.z*.5f+.5f);v.optics[3]=packed(.05f+.6f*vlen(s.current));
    return v;
}
void water_surface_mesh(Mesh *out,const Mesh *terrain){
    for(size_t i=0;i+2<terrain->count;i+=3){
        Vec3 p[3]={terrain->v[i].position,terrain->v[i+1].position,terrain->v[i+2].position};
        if(p[0].y>=WATER_LEVEL&&p[1].y>=WATER_LEVEL&&p[2].y>=WATER_LEVEL)continue;
        Vec3 poly[5];int n=0;
        for(int k=0;k<3;k++){
            Vec3 a=p[k],b=p[(k+1)%3];bool drya=a.y>WATER_LEVEL,dryb=b.y>WATER_LEVEL;
            if(!drya)poly[n++]=a;
            if(drya!=dryb){float u=(WATER_LEVEL-a.y)/(b.y-a.y);Vec3 q=vlerp(a,b,u);q.y=WATER_LEVEL;poly[n++]=q;}
        }
        for(int k=1;k+1<n;k++){
            Vec3 a=poly[0],b=poly[k],c=poly[k+1];
            float area=(b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);
            if(fabsf(area)<.00001f)continue;
            mesh_triangle(out,surface_vertex(a),surface_vertex(b),surface_vertex(c));
        }
    }
}
bool water_body_step(const Terrain *t,Body *b,float dt){
    if(b->pos.y>=WATER_LEVEL+.08f)return false;
    WaterSample s=water_sample(t,b->pos.x,b->pos.z);
    if(!s.wet)return false;
    /* Wading bodies stay on the actual bed; deep water supports them at
       a submerged draft rather than snapping their feet through the floor. */
    float bed=s.level-s.depth, draft=fminf(.38f,fmaxf(.15f,b->radius*.72f));
    float support=fmaxf(bed,s.level-draft);
    if(b->pos.y<support){b->pos.y=support;b->velocity.y=fmaxf(0,b->velocity.y);}
    if(s.depth>draft+.02f)b->grounded=false;
    else if(b->pos.y<=bed+.001f)b->grounded=true;
    float drag=1-expf(-dt*(1.8f+3.5f*smoothstep(.12f,.8f,s.depth)));
    b->velocity.x=lerpf(b->velocity.x,s.current.x,drag);
    b->velocity.z=lerpf(b->velocity.z,s.current.z,drag);
    return true;
}
