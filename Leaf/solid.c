#include "solid.h"
#include <string.h>

static bool finite_vec(Vec3 p) { return isfinite(p.x) && isfinite(p.y) && isfinite(p.z); }
static bool finite_color(Color c) { return isfinite(c.r)&&isfinite(c.g)&&isfinite(c.b)&&isfinite(c.a); }
static float min_axis(Vec3 p) { return fminf(p.x,fminf(p.y,p.z)); }
static bool positive(float v) { return isfinite(v) && v > 0; }
static bool nonnegative(float v) { return isfinite(v) && v >= 0; }
static Vec3 absolute(Vec3 p) { return V3(fabsf(p.x),fabsf(p.y),fabsf(p.z)); }
static Vec3 positive_part(Vec3 p) { return V3(fmaxf(p.x,0),fmaxf(p.y,0),fmaxf(p.z,0)); }
static Color white(void) { return RGB(1,1,1); }

void solid_graph_init(SolidGraph *g) { if(g) memset(g,0,sizeof *g); }
bool solid_valid(const SolidGraph *g,SolidId id) {
    return g && g->count <= SOLID_CAPACITY && id && id <= g->count;
}
static SolidId add(SolidGraph *g,SolidNode n) {
    if(!g || g->count >= SOLID_CAPACITY || !finite_vec(n.p) || !finite_vec(n.q) ||
       !isfinite(n.x) || !isfinite(n.y) || !finite_color(n.color)) return 0;
    if((n.a && !solid_valid(g,n.a)) || (n.b && !solid_valid(g,n.b))) return 0;
    unsigned depth=1;
    if(n.a) depth=g->nodes[n.a-1].depth+1;
    if(n.b && depth <= g->nodes[n.b-1].depth) depth=g->nodes[n.b-1].depth+1;
    unsigned expanded=1;
    if(n.a) expanded+=g->nodes[n.a-1].expanded_nodes;
    if(n.b) expanded+=g->nodes[n.b-1].expanded_nodes;
    /* A shared subtree still incurs evaluation cost at every use. Bound
       expansion so a small DAG cannot accidentally become exponential. */
    if(depth > SOLID_MAX_DEPTH || expanded > SOLID_MAX_EXPANDED_NODES) return 0;
    n.depth=(uint8_t)depth;
    n.expanded_nodes=(uint16_t)expanded;
    g->nodes[g->count++]=n;
    return g->count;
}
static SolidId primitive(SolidGraph *g,SolidKind k,Vec3 p,Vec3 q,float x,float y,Color c) {
    return add(g,(SolidNode){.kind=k,.p=p,.q=q,.x=x,.y=y,.color=c});
}
SolidId solid_sphere(SolidGraph *g,float r,Color c) {
    return positive(r)?primitive(g,SOLID_SPHERE,V3(0,0,0),V3(0,0,0),r,0,c):0;
}
SolidId solid_ellipsoid(SolidGraph *g,Vec3 r,Color c) {
    return positive(min_axis(r))?primitive(g,SOLID_ELLIPSOID,r,V3(0,0,0),0,0,c):0;
}
SolidId solid_box(SolidGraph *g,Vec3 h,float r,Color c) {
    return positive(min_axis(h)) && nonnegative(r) && r<=min_axis(h)?
        primitive(g,SOLID_BOX,h,V3(0,0,0),r,0,c):0;
}
SolidId solid_cylinder(SolidGraph *g,float r,float h,float round,Color c) {
    return positive(r)&&positive(h)&&nonnegative(round)&&round<=fminf(r,h)?
        primitive(g,SOLID_CYLINDER,V3(round,0,0),V3(0,0,0),r,h,c):0;
}
SolidId solid_torus(SolidGraph *g,float r,float tube,Color c) {
    return positive(r)&&positive(tube)?primitive(g,SOLID_TORUS,V3(0,0,0),V3(0,0,0),r,tube,c):0;
}
SolidId solid_cone(SolidGraph *g,Vec3 a,Vec3 b,float ra,float rb,Color c) {
    return nonnegative(ra)&&nonnegative(rb)&&(ra>0||rb>0)?
        primitive(g,SOLID_CONE,a,b,ra,rb,c):0;
}
SolidId solid_capsule(SolidGraph *g,Vec3 a,Vec3 b,float r,Color c) {
    return positive(r)?primitive(g,SOLID_CAPSULE,a,b,r,r,c):0;
}
SolidId solid_plane(SolidGraph *g,Vec3 normal,float offset,Color c) {
    float len=vlen(normal);
    return finite_vec(normal)&&positive(len)?primitive(g,SOLID_PLANE,vmul(normal,1/len),V3(0,0,0),offset,0,c):0;
}
static SolidId combine(SolidGraph *g,SolidKind k,SolidId a,SolidId b,float s) {
    return solid_valid(g,a)&&solid_valid(g,b)&&nonnegative(s)?
        add(g,(SolidNode){.kind=k,.a=a,.b=b,.x=s}):0;
}
SolidId solid_union(SolidGraph *g,SolidId a,SolidId b,float s) { return combine(g,SOLID_UNION,a,b,s); }
SolidId solid_intersect(SolidGraph *g,SolidId a,SolidId b,float s) { return combine(g,SOLID_INTERSECT,a,b,s); }
SolidId solid_subtract(SolidGraph *g,SolidId a,SolidId b,float s) { return combine(g,SOLID_SUBTRACT,a,b,s); }
static SolidId unary(SolidGraph *g,SolidKind k,SolidId a,Vec3 p,float x) {
    return solid_valid(g,a)?add(g,(SolidNode){.kind=k,.a=a,.p=p,.x=x}):0;
}
SolidId solid_move(SolidGraph *g,SolidId a,Vec3 offset) { return unary(g,SOLID_MOVE,a,offset,0); }
SolidId solid_turn(SolidGraph *g,SolidId a,Vec3 rad) { return unary(g,SOLID_TURN,a,rad,0); }
SolidId solid_stretch(SolidGraph *g,SolidId a,Vec3 axes) {
    return positive(min_axis(axes))?unary(g,SOLID_STRETCH,a,axes,0):0;
}
SolidId solid_scale(SolidGraph *g,SolidId a,float s) { return solid_stretch(g,a,V3(s,s,s)); }
SolidId solid_mirror(SolidGraph *g,SolidId a,SolidAxis axis) {
    return axis>=SOLID_X&&axis<=SOLID_Z?unary(g,SOLID_MIRROR,a,V3(0,0,0),(float)axis):0;
}
SolidId solid_round(SolidGraph *g,SolidId a,float r) { return unary(g,SOLID_ROUND,a,V3(0,0,0),r); }
SolidId solid_shell(SolidGraph *g,SolidId a,float t) {
    return positive(t)?unary(g,SOLID_SHELL,a,V3(0,0,0),t):0;
}
SolidId solid_twist(SolidGraph *g,SolidId a,float r) { return unary(g,SOLID_TWIST,a,V3(0,0,0),r); }
SolidId solid_bend(SolidGraph *g,SolidId a,float r) { return unary(g,SOLID_BEND,a,V3(0,0,0),r); }
SolidId solid_displace(SolidGraph *g,SolidId a,float x,DistanceFn fn,void*u) {
    return solid_valid(g,a)&&fn?add(g,(SolidNode){.kind=SOLID_DISPLACE,.a=a,.x=x,.displacement=fn,.user=u}):0;
}
SolidId solid_warp(SolidGraph *g,SolidId a,SolidWarpFn fn,void*u) {
    return solid_warp_scaled(g,a,fn,u,1);
}
SolidId solid_warp_scaled(SolidGraph *g,SolidId a,SolidWarpFn fn,void*u,float lipschitz) {
    return solid_valid(g,a)&&fn&&positive(lipschitz)?
        add(g,(SolidNode){.kind=SOLID_WARP,.a=a,.x=lipschitz,.warp=fn,.user=u}):0;
}
SolidId solid_tint(SolidGraph *g,SolidId a,Color c) {
    return solid_valid(g,a)?add(g,(SolidNode){.kind=SOLID_TINT,.a=a,.color=c}):0;
}
SolidId solid_paint(SolidGraph *g,SolidId a,PaintFn fn,void*u) {
    return solid_valid(g,a)&&fn?add(g,(SolidNode){.kind=SOLID_PAINT,.a=a,.paint=fn,.user=u}):0;
}
SolidId solid_chain(SolidGraph *g,const Vec3 *p,const float *r,int count,float blend,Color c) {
    if(!g||!p||!r||count<2||count>SOLID_CAPACITY||!nonnegative(blend)) return 0;
    SolidId checkpoint=g->count, id=0;
    for(int i=1;i<count;i++) {
        SolidId part=solid_cone(g,p[i-1],p[i],r[i-1],r[i],c);
        if(!part) { g->count=checkpoint; return 0; }
        id=id?solid_union(g,id,part,blend):part;
        if(!id) { g->count=checkpoint; return 0; }
    }
    return id;
}
bool solid_armature_bounds(const LeafArmatureNode *nodes,size_t count,float blend,float padding,Bounds *out){
    if(!nodes||!out||!count||count>LEAF_ARMATURE_LIMIT||!nonnegative(blend)||!nonnegative(padding))return false;
    Bounds b={V3(INFINITY,INFINITY,INFINITY),V3(-INFINITY,-INFINITY,-INFINITY)};
    for(size_t i=0;i<count;i++){
        Vec3 p=nodes[i].position;float r=nodes[i].radius+padding+2*blend;
        if(!finite_vec(p)||!positive(nodes[i].radius)||!positive(r))return false;
        b.min=V3(fminf(b.min.x,p.x-r),fminf(b.min.y,p.y-r),fminf(b.min.z,p.z-r));
        b.max=V3(fmaxf(b.max.x,p.x+r),fmaxf(b.max.y,p.y+r),fmaxf(b.max.z,p.z+r));
    }
    if(!finite_vec(b.min)||!finite_vec(b.max))return false;
    *out=b;return true;
}
SolidId solid_armature(SolidGraph *g,const LeafArmatureNode *nodes,size_t count,
                       const LeafArmatureEdge *edges,size_t edge_count,float blend,Color color){
    Bounds ignored;
    if(!g||g->count>SOLID_CAPACITY||edge_count>LEAF_ARMATURE_LIMIT*2||
       (edge_count&&!edges)||!finite_color(color)||!solid_armature_bounds(nodes,count,blend,0,&ignored))return 0;
    bool used[LEAF_ARMATURE_LIMIT]={0};
    for(size_t i=0;i<edge_count;i++){
        unsigned a=edges[i].a,b=edges[i].b;
        if(a>=count||b>=count||a==b||vlen(vsub(nodes[a].position,nodes[b].position))<.00001f)return 0;
        for(size_t j=0;j<i;j++)if((edges[j].a==a&&edges[j].b==b)||(edges[j].a==b&&edges[j].b==a))return 0;
        used[a]=used[b]=true;
    }
    SolidId checkpoint=g->count,parts[LEAF_ARMATURE_LIMIT*3];size_t n=0;
    for(size_t i=0;i<edge_count;i++){
        LeafArmatureNode a=nodes[edges[i].a],b=nodes[edges[i].b];
        SolidId id=solid_round_cone(g,a.position,b.position,a.radius,b.radius,color);
        if(!id)goto rollback;parts[n++]=id;
    }
    for(size_t i=0;i<count;i++)if(!used[i]){
        SolidId id=solid_move(g,solid_sphere(g,nodes[i].radius,color),nodes[i].position);
        if(!id)goto rollback;parts[n++]=id;
    }
    /* A balanced union avoids a deep chain of branch operations. It still
       uses stable input ordering and does not expand shared subgraphs. */
    while(n>1){
        size_t out=0;for(size_t i=0;i<n;i+=2){
            SolidId id=i+1<n?solid_union(g,parts[i],parts[i+1],blend):parts[i];
            if(!id)goto rollback;parts[out++]=id;
        }n=out;
    }
    return parts[0];
rollback:g->count=checkpoint;return 0;
}
bool mesh_armature(Mesh *out,const LeafArmatureNode *nodes,size_t count,
                   const LeafArmatureEdge *edges,size_t edge_count,float blend,int resolution,
                   Color color,PaintFn paint,void *user){
    if(!out)return false;Bounds b;
    if(!solid_armature_bounds(nodes,count,blend,.12f,&b))return false;
    SolidGraph g;solid_graph_init(&g);
    SolidId id=solid_armature(&g,nodes,count,edges,edge_count,blend,color);
    if(!id)return false;
    if(paint){id=solid_paint(&g,id,paint,user);if(!id)return false;}
    Mesh m={0};
    if(!solid_mesh(&m,&g,id,b,resolution)||!m.count){mesh_free(&m);return false;}
    mesh_free(out);*out=m;return true;
}
static float box_dist(Vec3 q) {
    return vlen(positive_part(q))+fminf(fmaxf(q.x,fmaxf(q.y,q.z)),0);
}
static float round_cone(Vec3 p,Vec3 a,Vec3 b,float ra,float rb) {
    /* Exact tapered capsule, same analytic form as the Lisp solid engine. */
    Vec3 pa=vsub(p,a), ba=vsub(b,a);
    float l2=vdot(ba,ba), rr=ra-rb, a2=l2-rr*rr;
    if(a2<=1e-6f) return ra>rb?vlen(pa)-ra:vlen(vsub(p,b))-rb;
    float y=vdot(pa,ba), z=y-l2;
    Vec3 cross=vsub(vmul(pa,l2),vmul(ba,y));
    float x2=vdot(cross,cross), y2=y*y*l2, z2=z*z*l2;
    float k=copysignf(rr*rr*x2,rr);
    if(copysignf(a2*z2,z)>k) return sqrtf(x2+z2)/l2-rb;
    if(copysignf(a2*y2,y)<k) return sqrtf(x2+y2)/l2-ra;
    return (sqrtf(x2*a2/l2)+y*rr)/l2-ra;
}
static Vec3 inverse_turn(Vec3 p, Vec3 r) {
    float c=cosf(-r.z),s=sinf(-r.z);
    p=V3(c*p.x-s*p.y,s*p.x+c*p.y,p.z);
    c=cosf(-r.y); s=sinf(-r.y);
    p=V3(c*p.x+s*p.z,p.y,-s*p.x+c*p.z);
    c=cosf(-r.x); s=sinf(-r.x);
    return V3(p.x,c*p.y-s*p.z,s*p.y+c*p.z);
}
static SolidSample invalid(void) { return (SolidSample){INFINITY,RGB(1,0,1)}; }
static SolidSample eval(const SolidGraph*g,SolidId id,Vec3 p,bool colored,unsigned depth);
static Vec3 grad(const SolidGraph *g,SolidId id,Vec3 p,unsigned depth) {
    float e=.001f;
    float dx=eval(g,id,vadd(p,V3(e,0,0)),false,depth).distance-eval(g,id,vsub(p,V3(e,0,0)),false,depth).distance;
    float dy=eval(g,id,vadd(p,V3(0,e,0)),false,depth).distance-eval(g,id,vsub(p,V3(0,e,0)),false,depth).distance;
    float dz=eval(g,id,vadd(p,V3(0,0,e)),false,depth).distance-eval(g,id,vsub(p,V3(0,0,e)),false,depth).distance;
    return finite_vec(V3(dx,dy,dz))?vunit(V3(dx,dy,dz)):V3(0,1,0);
}
static SolidSample smooth_min(SolidSample a,SolidSample b,float k,bool colored) {
    float d=fminf(a.distance,b.distance);
    if(k>0) {
        float h=fmaxf(k-fabsf(a.distance-b.distance),0)/k;
        d-=h*h*k*.25f;
    }
    /* The original Lisp engine uses exponential colour weighting, separate
       from the polynomial blend of the geometry. */
    float tau=fmaxf(.0001f,.5f*k), best=fminf(a.distance,b.distance);
    if(!colored) return (SolidSample){d,white()};
    float wa=expf(fmaxf(-30,-fabsf(a.distance-best)/tau));
    float wb=expf(fmaxf(-30,-fabsf(b.distance-best)/tau));
    return (SolidSample){d,color_mix(a.color,b.color,wb/(wa+wb))};
}
static SolidSample eval(const SolidGraph *g,SolidId id,Vec3 p,bool colored,unsigned depth) {
    if(!solid_valid(g,id)||depth>SOLID_MAX_DEPTH||!finite_vec(p)) return invalid();
    const SolidNode *n=&g->nodes[id-1];
    SolidSample r={0,n->color}; float multiplier=1;
    switch(n->kind) {
    case SOLID_SPHERE:r.distance=vlen(p)-n->x;break;
    case SOLID_ELLIPSOID:r.distance=(vlen(V3(p.x/n->p.x,p.y/n->p.y,p.z/n->p.z))-1)*min_axis(n->p);break;
    case SOLID_BOX:r.distance=box_dist(vsub(absolute(p),vsub(n->p,V3(n->x,n->x,n->x))))-n->x;break;
    case SOLID_CYLINDER:{
        /* Two-dimensional capped-cylinder distance. */
        float x=hypotf(p.x,p.z)-n->x+n->p.x,y=fabsf(p.y)-n->y+n->p.x;
         r.distance=hypotf(fmaxf(x,0),fmaxf(y,0))+fminf(fmaxf(x,y),0)-n->p.x;}break;
    case SOLID_TORUS:r.distance=hypotf(hypotf(p.x,p.z)-n->x,p.y)-n->y;break;
    case SOLID_CONE:case SOLID_CAPSULE:r.distance=round_cone(p,n->p,n->q,n->x,n->y);break;
    case SOLID_PLANE:r.distance=vdot(p,n->p)-n->x;break;
    case SOLID_UNION:case SOLID_INTERSECT:case SOLID_SUBTRACT:{
        SolidSample a=eval(g,n->a,p,colored,depth+1),b=eval(g,n->b,p,colored,depth+1);
        if(!isfinite(a.distance)||!isfinite(b.distance)) return invalid();
        if(n->kind==SOLID_UNION) r=smooth_min(a,b,n->x,colored);
        else {
            a.distance=-a.distance;
            if(n->kind==SOLID_INTERSECT) b.distance=-b.distance;
            r=smooth_min(a,b,n->x,colored); r.distance=-r.distance;
        }break;}
    default:
        if(n->kind==SOLID_MOVE) p=vsub(p,n->p);
        else if(n->kind==SOLID_TURN) p=inverse_turn(p,n->p);
        else if(n->kind==SOLID_STRETCH) {p=V3(p.x/n->p.x,p.y/n->p.y,p.z/n->p.z);multiplier=min_axis(n->p);}
        else if(n->kind==SOLID_MIRROR) {
            if(n->x==SOLID_X)p.x=fabsf(p.x);else if(n->x==SOLID_Y)p.y=fabsf(p.y);else p.z=fabsf(p.z);
        } else if(n->kind==SOLID_TWIST) {
            float s=sinf(-n->x*p.y),c=cosf(-n->x*p.y);
            p=V3(c*p.x-s*p.z,p.y,s*p.x+c*p.z);multiplier=.7f;
        } else if(n->kind==SOLID_BEND) {
            float s=sinf(-n->x*p.x),c=cosf(-n->x*p.x);
            p=V3(c*p.x-s*p.y,s*p.x+c*p.y,p.z);multiplier=.7f;
        } else if(n->kind==SOLID_WARP) {p=n->warp(p,n->user);multiplier=n->x;}
        r=eval(g,n->a,p,colored,depth+1);
        if(!isfinite(r.distance))return invalid();
        r.distance*=multiplier;
        if(n->kind==SOLID_ROUND)r.distance-=n->x;
        else if(n->kind==SOLID_SHELL)r.distance=fabsf(r.distance)-n->x*.5f;
        else if(n->kind==SOLID_DISPLACE)r.distance+=n->x*n->displacement(p,n->user);
        else if(colored&&n->kind==SOLID_TINT)r.color=color_mix(r.color,n->color,clampf(n->color.a,0,1));
        else if(colored&&n->kind==SOLID_PAINT) {
            Color c=n->paint(p,grad(g,n->a,p,depth+1),0,0,n->user);
            if(finite_color(c))r.color=color_mix(r.color,c,clampf(c.a,0,1));
        }
        break;
    }
    return isfinite(r.distance)?r:invalid();
}
SolidSample solid_sample(const SolidGraph*g,SolidId id,Vec3 p) {return eval(g,id,p,true,0);}
float solid_distance(const SolidGraph*g,SolidId id,Vec3 p) {return eval(g,id,p,false,0).distance;}
Vec3 solid_gradient(const SolidGraph*g,SolidId id,Vec3 p) {return grad(g,id,p,0);}
typedef struct {const SolidGraph*g;SolidId id;bool invalid;} MeshContext;
static float mesh_distance(Vec3 p,void*u) {
    MeshContext*c=u;float d=solid_distance(c->g,c->id,p);
    if(!isfinite(d)){c->invalid=true;return 1e6f;}return d;
}
static Color mesh_paint(Vec3 p,Vec3 normal,float u,float v,void*user) {
    (void)normal;(void)u;(void)v;MeshContext*c=user;return solid_sample(c->g,c->id,p).color;
}
bool solid_mesh(Mesh*m,const SolidGraph*g,SolidId id,Bounds b,int resolution) {
    if(!m||!solid_valid(g,id)||!finite_vec(b.min)||!finite_vec(b.max)||
       !finite_vec(vsub(b.max,b.min))||!positive(min_axis(vsub(b.max,b.min)))||
       resolution<4||resolution>80)return false;
    MeshContext c={g,id,false};
    size_t prior=m->count;
    bool ok=mesh_isosurface(m,mesh_distance,mesh_paint,&c,b,resolution)&&!c.invalid;
    if(!ok) m->count=prior;
    return ok;
}
