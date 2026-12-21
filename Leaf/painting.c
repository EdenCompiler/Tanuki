#include "painting.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static Color mix(Color a, Color b, float t) {
    t = clampf(t, 0, 1);
    return RGBA(lerpf(a.r,b.r,t),lerpf(a.g,b.g,t),lerpf(a.b,b.b,t),lerpf(a.a,b.a,t));
}
static float ramp(float lo,float hi,float x) {
    return lo == hi ? (x >= lo) : clampf((x-lo)/(hi-lo),0,1);
}
static float smooth(float lo,float hi,float x) {
    float t=ramp(lo,hi,x); return t*t*(3-2*t);
}
static Vec3 bounded(Vec3 p) {
    return V3(clampf(p.x,-10000000,10000000),clampf(p.y,-10000000,10000000),
              clampf(p.z,-10000000,10000000));
}
static uint32_t hash3(int x,int y,int z,uint32_t seed) {
    return leaf_hash(seed ^ leaf_hash((uint32_t)x) ^ leaf_hash((uint32_t)y+0xaa25u) ^
                     leaf_hash((uint32_t)z+0x1247u));
}
static float noise(Vec3 p,uint32_t seed) {
    p=bounded(p);
    int x=(int)floorf(p.x),y=(int)floorf(p.y),z=(int)floorf(p.z);
    float u=smooth(0,1,p.x-x),v=smooth(0,1,p.y-y),w=smooth(0,1,p.z-z);
    float a[2];
    for (int k=0;k<2;k++)
        a[k]=lerpf(lerpf(leaf_unit(hash3(x,y,z+k,seed)),leaf_unit(hash3(x+1,y,z+k,seed)),u),
                   lerpf(leaf_unit(hash3(x,y+1,z+k,seed)),leaf_unit(hash3(x+1,y+1,z+k,seed)),u),v);
    return lerpf(a[0],a[1],w);
}
static float fbm(Vec3 p,int count,uint32_t seed) {
    float total=0,norm=0,amp=1;
    count=(int)clampf((float)count,1,8);
    for(int i=0;i<count;i++){total+=amp*noise(p,seed+(uint32_t)i);norm+=amp;
        amp*=.5f;p=vmul(p,2);}
    return total/norm;
}
static float spots(Vec3 p,uint32_t seed) {
    p=bounded(p);
    int x=(int)floorf(p.x),y=(int)floorf(p.y),z=(int)floorf(p.z);
    float dist=10;
    for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++)for(int k=-1;k<=1;k++){
        uint32_t h=hash3(x+i,y+j,z+k,seed);
        Vec3 q=V3(x+i+leaf_unit(h),y+j+leaf_unit(leaf_hash(h)),z+k+leaf_unit(leaf_hash(h^9u)));
        dist=fminf(dist,vlen(vsub(p,q)));
    }
    return dist;
}
/* Preserve hue when interpolating translucent paint coverage, avoiding dark
   halos around snow, freckles, or stripes laid onto an opaque base. */
static Color coverage(Color a,Color b,float t) {
    Color c=mix(a,b,t);
    t=clampf(t,0,1);
    if(c.a<=0)return c;
    c.r=lerpf(a.r*a.a,b.r*b.a,t)/c.a;
    c.g=lerpf(a.g*a.a,b.g*b.a,t)/c.a;
    c.b=lerpf(a.b*a.a,b.b*b.a,t)/c.a;
    return c;
}
static Color over(Color a,Color b) {
    float alpha=b.a+a.a*(1-b.a);
    if(alpha<=0)return RGBA(0,0,0,0);
    return RGBA((a.r*a.a*(1-b.a)+b.r*b.a)/alpha,
                (a.g*a.a*(1-b.a)+b.g*b.a)/alpha,
                (a.b*a.a*(1-b.a)+b.b*b.a)/alpha,alpha);
}
static Color sample(const LeafPaint *s,Vec3 p,Vec3 n,float u,float v,unsigned depth) {
    if(!s||depth>64)return RGBA(0,0,0,0);
    float a=vdot(p,vunit(s->axis)), t;
    switch(s->kind){
    case LEAF_PAINT_SOLID:return s->a;
    case LEAF_PAINT_GRADIENT:return mix(s->a,s->b,ramp(s->low,s->high,a));
    case LEAF_PAINT_RAMP:
        if(!s->stops||!s->stop_count)return s->a;
        if(a<=s->stops[0].at)return s->stops[0].color;
        for(size_t i=1;i<s->stop_count;i++)
            if(a<=s->stops[i].at)return mix(s->stops[i-1].color,s->stops[i].color,
                                         ramp(s->stops[i-1].at,s->stops[i].at,a));
        return s->stops[s->stop_count-1].color;
    case LEAF_PAINT_SLOPE: t=smooth(s->low,s->high,vdot(vunit(n),vunit(s->axis)));return coverage(s->a,s->b,t);
    case LEAF_PAINT_NOISE:t=fbm(vmul(p,s->scale),s->octaves,s->seed);return mix(s->a,s->b,t);
    case LEAF_PAINT_SPOTS:t=spots(vmul(p,s->scale),s->seed);
        return coverage(s->a,s->b,1-smooth(s->duty,s->duty+s->softness,t));
    case LEAF_PAINT_STRIPES:
        t=a/fmaxf(fabsf(s->scale),1e-6f)+s->phase;t-=floorf(t);
        return coverage(s->a,s->b,1-smooth(.5f*s->duty-s->softness,.5f*s->duty+s->softness,fabsf(t-.5f)));
    case LEAF_PAINT_LAYER:return over(sample(s->base,p,n,u,v,depth+1),sample(s->layer,p,n,u,v,depth+1));
    case LEAF_PAINT_MIX:return mix(sample(s->base,p,n,u,v,depth+1),sample(s->layer,p,n,u,v,depth+1),
                                  s->field?s->field(p,n,u,v,s->user):s->duty);
    case LEAF_PAINT_MASK:return s->field&&s->field(p,n,u,v,s->user)>0?sample(s->layer,p,n,u,v,depth+1):
        sample(s->base,p,n,u,v,depth+1);
    }
    return s->a;
}
Color leaf_paint_sample(const LeafPaint *s,Vec3 p,Vec3 n,float u,float v){return sample(s,p,n,u,v,0);}
Color leaf_paint_callback(Vec3 p,Vec3 n,float u,float v,void *s){return leaf_paint_sample(s,p,n,u,v);}
LeafUV leaf_uv_project(LeafUVMode mode,Vec3 p,Vec3 normal,Vec3 origin,Vec3 size) {
    p=vsub(p,origin);
    p=V3(p.x/fmaxf(fabsf(size.x),1e-6f),p.y/fmaxf(fabsf(size.y),1e-6f),p.z/fmaxf(fabsf(size.z),1e-6f));
    if(mode==LEAF_UV_SPHERE){p=vunit(p);return (LeafUV){atan2f(p.z,p.x)/LEAF_TAU+.5f,asinf(clampf(p.y,-1,1))/LEAF_PI+.5f};}
    if(mode==LEAF_UV_CYLINDER)return (LeafUV){atan2f(p.z,p.x)/LEAF_TAU+.5f,p.y+.5f};
    if(mode==LEAF_UV_BOX) {
        Vec3 n=V3(fabsf(normal.x),fabsf(normal.y),fabsf(normal.z));
        if(n.x>=n.y&&n.x>=n.z)return (LeafUV){p.z+.5f,p.y+.5f};
        if(n.z>=n.y)return (LeafUV){p.x+.5f,p.y+.5f};
    }
    return (LeafUV){p.x+.5f,p.z+.5f};
}
static bool valid(const Mesh *m){return m&&!m->failed&&m->count%3==0&&(!m->count||m->v);}
bool mesh_paint_apply(Mesh *m,const LeafPaint *s,LeafPaintMode mode,LeafUVMode projection,Vec3 origin,Vec3 size) {
    if(!valid(m)||!s)return false;
    for(size_t i=0;i<m->count;i++){
        Vertex *v=&m->v[i];LeafUV uv=leaf_uv_project(projection,v->position,v->normal,origin,size);
        Color c=leaf_paint_sample(s,v->position,v->normal,uv.u,uv.v), old=v->color;
        if(mode==LEAF_PAINT_MULTIPLY)c=RGBA(c.r*old.r,c.g*old.g,c.b*old.b,c.a);
        v->color=mix(old,c,c.a);v->color.a=old.a;
    }
    return true;
}

typedef struct { int64_t x,y,z; size_t i; } WeldKey;
typedef struct { size_t a,b; } Edge;
typedef struct {size_t count,edge_count,*map,*degree;Vec3 *p,*sum;Edge *edges;} Weld;
static int keycmp(const void *a,const void *b){
    const WeldKey *x=a,*y=b;
    if(x->x!=y->x)return x->x<y->x?-1:1;
    if(x->y!=y->y)return x->y<y->y?-1:1;
    return x->z==y->z?0:x->z<y->z?-1:1;
}
static int edgecmp(const void *a,const void *b){
    const Edge *x=a,*y=b;
    if(x->a!=y->a)return x->a<y->a?-1:1;
    return x->b==y->b?0:x->b<y->b?-1:1;
}
static void weld_free(Weld *w){free(w->map);free(w->degree);free(w->p);free(w->sum);free(w->edges);memset(w,0,sizeof(*w));}
static bool weld_build(const Mesh *m,float eps,Weld *w){
    if(!valid(m)||eps<=0||!isfinite(eps)||m->count>SIZE_MAX/sizeof(WeldKey))return false;
    size_t n=m->count;
    if(!n)return true;
    WeldKey *keys=malloc(n*sizeof(*keys));
    w->map=malloc(n*sizeof(*w->map));w->p=calloc(n,sizeof(*w->p));
    w->sum=calloc(n,sizeof(*w->sum));w->degree=calloc(n,sizeof(*w->degree));w->edges=malloc(n*sizeof(*w->edges));
    if(!keys||!w->map||!w->p||!w->sum||!w->degree||!w->edges)goto fail;
    for(size_t i=0;i<n;i++){
        Vec3 p=m->v[i].position;
        double x=p.x/(double)eps,y=p.y/(double)eps,z=p.z/(double)eps;
        if(!isfinite(x)||!isfinite(y)||!isfinite(z)||fabs(x)>9e18||fabs(y)>9e18||fabs(z)>9e18)goto fail;
        keys[i]=(WeldKey){llround(x),llround(y),llround(z),i};
    }
    qsort(keys,n,sizeof(*keys),keycmp);
    for(size_t i=0;i<n;i++){
        if(!i||keycmp(&keys[i-1],&keys[i]))w->count++;
        size_t id=w->count-1;w->map[keys[i].i]=id;
        w->p[id]=vadd(w->p[id],m->v[keys[i].i].position);w->degree[id]++;
    }
    for(size_t i=0;i<w->count;i++){w->p[i]=vmul(w->p[i],1.f/(float)w->degree[i]);w->degree[i]=0;}
    free(keys);
    for(size_t i=0;i<n;i+=3)for(size_t j=0;j<3;j++){
        size_t a=w->map[i+j],b=w->map[i+(j+1)%3];
        if(a!=b)w->edges[w->edge_count++]=(Edge){a<b?a:b,a<b?b:a};
    }
    qsort(w->edges,w->edge_count,sizeof(*w->edges),edgecmp);
    size_t e=0;
    for(size_t i=0;i<w->edge_count;i++)if(!i||edgecmp(&w->edges[i-1],&w->edges[i]))w->edges[e++]=w->edges[i];
    w->edge_count=e;for(size_t i=0;i<e;i++){w->degree[w->edges[i].a]++;w->degree[w->edges[i].b]++;}
    return true;
fail:free(keys);weld_free(w);return false;
}
static void neighbor_sum(Weld *w) {
    memset(w->sum,0,w->count*sizeof(*w->sum));
    for(size_t i=0;i<w->edge_count;i++){Edge e=w->edges[i];w->sum[e.a]=vadd(w->sum[e.a],w->p[e.b]);w->sum[e.b]=vadd(w->sum[e.b],w->p[e.a]);}
}
static void weld_apply(Mesh *m,Weld *w,bool positions) {
    memset(w->sum,0,w->count*sizeof(*w->sum));
    for(size_t i=0;i<m->count;i+=3){
        size_t a=w->map[i],b=w->map[i+1],c=w->map[i+2];
        Vec3 normal=vcross(vsub(w->p[b],w->p[a]),vsub(w->p[c],w->p[a]));
        w->sum[a]=vadd(w->sum[a],normal);
        w->sum[b]=vadd(w->sum[b],normal);
        w->sum[c]=vadd(w->sum[c],normal);
    }
    for(size_t i=0;i<m->count;i++){
        size_t k=w->map[i];
        if(positions)m->v[i].position=w->p[k];
        if(vlen(w->sum[k])>1e-8f)m->v[i].normal=vunit(w->sum[k]);
    }
}
bool mesh_smooth_welded(Mesh *m,float eps) {
    Weld w={0};
    if(!weld_build(m,eps,&w))return false;
    if(w.count)weld_apply(m,&w,false);
    weld_free(&w);
    return true;
}
bool mesh_displace_welded(Mesh *m,float eps,LeafPaintField field,void *user,float amount) {
    Weld w={0};
    if(!field||!isfinite(amount)||!weld_build(m,eps,&w))return false;
    if(!w.count||amount==0){weld_free(&w);return true;}
    for(size_t i=0;i<m->count;i++){
        size_t k=w.map[i];
        w.sum[k]=vadd(w.sum[k],m->v[i].normal);
    }
    for(size_t i=0;i<w.count;i++){
        Vec3 n=vunit(w.sum[i]);
        float offset=amount*field(w.p[i],n,0,0,user);
        Vec3 p=vadd(w.p[i],vmul(n,offset));
        if(!isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z)){
            weld_free(&w);return false;
        }
        w.p[i]=p;
    }
    weld_apply(m,&w,true);
    weld_free(&w);
    return true;
}
bool mesh_relax_welded(Mesh *m,float eps,unsigned iterations,float strength){
    Weld w={0};if(!weld_build(m,eps,&w)||!isfinite(strength)){weld_free(&w);return false;}
    if(!w.count||!iterations||strength==0){weld_free(&w);return true;}
    strength=clampf(strength,0,1);
    for(unsigned k=0;k<iterations;k++){
        neighbor_sum(&w);
        for(size_t i=0;i<w.count;i++)if(w.degree[i])w.p[i]=vlerp(w.p[i],vmul(w.sum[i],1.f/w.degree[i]),strength);
    }
    weld_apply(m,&w,true);
    weld_free(&w);return true;
}
bool mesh_cavity_shade(Mesh *m,float eps,float scale,float shadow,float highlight){
    Weld w={0};if(scale<=0||!isfinite(scale)||!isfinite(shadow)||!isfinite(highlight)||!weld_build(m,eps,&w))return false;
    if(!w.count)return true;
    neighbor_sum(&w);
    for(size_t i=0;i<m->count;i++){size_t k=w.map[i];if(!w.degree[k])continue;
        Vec3 delta=vsub(vmul(w.sum[k],1.f/w.degree[k]),w.p[k]);
        float t=clampf(vdot(delta,vunit(m->v[i].normal))/scale,-1,1);
        m->v[i].color=shade(m->v[i].color,1-(t>0?t*shadow:t*highlight));
    }
    weld_free(&w);return true;
}
typedef struct {Vec3 p;float area;} Surfel;
bool mesh_bake_occlusion(Mesh *m,float radius,float strength,size_t max_samples){
    if(!valid(m)||!isfinite(radius)||radius<=0||!isfinite(strength)||max_samples==0)return false;
    size_t triangles=m->count/3, count=triangles<max_samples?triangles:max_samples;
    if(!count)return true;
    if(count>SIZE_MAX/sizeof(Surfel))return false;
    Surfel *samples=malloc(count*sizeof(*samples));if(!samples)return false;
    for(size_t j=0;j<count;j++){
        size_t i=(size_t)((double)j/count*triangles)*3;
        Vec3 a=m->v[i].position,b=m->v[i+1].position,c=m->v[i+2].position;
        samples[j]=(Surfel){vmul(vadd(vadd(a,b),c),1.f/3),.5f*vlen(vcross(vsub(b,a),vsub(c,a)))};
    }
    for(size_t i=0;i<m->count;i++){
        Vertex *v=&m->v[i];float occ=0;
        for(size_t j=0;j<count;j++){
            Vec3 d=vsub(samples[j].p,v->position);float len=vlen(d);
            if(len<=1e-5f||len>=radius)continue;
            float nd=vdot(vunit(v->normal),vmul(d,1/len));
            if(nd>0.01f)occ+=nd*(1-len/radius)*samples[j].area/(samples[j].area+LEAF_PI*len*len);
        }
        v->color=shade(v->color,1-clampf(strength,0,1)*clampf(occ,0,1));
    }
    free(samples);return true;
}
