#include "foundry.h"
#include "topology.h"
#include <stdlib.h>
#include <string.h>

#define EPS 1e-6
#define MAX_PROFILE_POINTS 2048u
#define MAX_PATCH_STEPS 256u
typedef LeafPoint2 P;
typedef struct { P a,b; } Edge;
typedef struct { Edge edge; double mid; } Active;
static P pt(float x,float y){return (P){x,y};}
static bool same(P a,P b){return fabs(a.x-b.x)<EPS&&fabs(a.y-b.y)<EPS;}
static double cross(P a,P b,P c){
    return ((double)b.x-a.x)*((double)c.y-a.y)-((double)b.y-a.y)*((double)c.x-a.x);
}
static bool positive(float x){return isfinite(x)&&x>EPS;}
void contour_free(LeafContour *c){if(c){free(c->points);*c=(LeafContour){0};}}
bool contour_set(LeafContour *out,const P *p,size_t n){
    if(!out||!p||n<3||n>MAX_PROFILE_POINTS)return false;
    P *copy=malloc(n*sizeof(*p)); if(!copy)return false;
    size_t k=0;
    for(size_t i=0;i<n;i++){
        if(!isfinite(p[i].x)||!isfinite(p[i].y)){free(copy);return false;}
        if(!k||!same(copy[k-1],p[i]))copy[k++]=p[i];
    }
    if(k&&same(copy[0],copy[k-1]))k--;
    if(k<3){free(copy);return false;}
    contour_free(out);*out=(LeafContour){copy,k};return true;
}
bool contour_rect(LeafContour *out,float w,float h){
    if(!positive(w)||!positive(h))return false;
    P p[]={pt(-w/2,-h/2),pt(w/2,-h/2),pt(w/2,h/2),pt(-w/2,h/2)};
    return contour_set(out,p,4);
}
bool contour_round_rect(LeafContour *out, float w, float h, float radius,
                        unsigned steps) {
    if (!positive(w) || !positive(h) || !isfinite(radius) || radius < 0 ||
        !steps || steps > MAX_PROFILE_POINTS / 4 - 1)
        return false;
    if (radius < EPS)
        return contour_rect(out, w, h);
    float r = fminf(radius, fminf(w, h) / 2);
    float x = w / 2 - r, y = h / 2 - r;
    P centers[] = {{x,-y},{x,y},{-x,y},{-x,-y}};
    size_t n = 4 * (steps + 1), k = 0;
    P *p = malloc(n * sizeof(*p));
    if (!p)
        return false;
    for (unsigned corner = 0; corner < 4; corner++) {
        for (unsigned i = 0; i <= steps; i++) {
            double a = (corner - 1.0 + (double)i / steps) * 3.141592653589793 / 2;
            p[k++] = pt(centers[corner].x + r * cos(a), centers[corner].y + r * sin(a));
        }
    }
    bool ok = contour_set(out, p, k);
    free(p);
    return ok;
}
static float catmull(float a, float b, float c, float d, float t) {
    return .5f * (2*b + (-a+c)*t + (2*a-5*b+4*c-d)*t*t + (-a+3*b-3*c+d)*t*t*t);
}
bool contour_smooth(LeafContour *out, const LeafContour *control, unsigned samples) {
    if (!out || !control || !control->points || control->count < 3 ||
        !samples || control->count > MAX_PROFILE_POINTS/samples)
        return false;
    size_t k = control->count, n = k * samples;
    P *p = malloc(n * sizeof(*p));
    if (!p)
        return false;
    for (size_t i = 0; i < k; i++) {
        P a=control->points[(i+k-1)%k], b=control->points[i];
        P c=control->points[(i+1)%k], d=control->points[(i+2)%k];
        for (unsigned j = 0; j < samples; j++) {
            float t = (float)j / samples;
            p[i*samples+j] = pt(catmull(a.x,b.x,c.x,d.x,t),
                                 catmull(a.y,b.y,c.y,d.y,t));
        }
    }
    bool ok = contour_set(out, p, n);
    free(p);
    return ok;
}
bool contour_resample(LeafContour *out, const LeafContour *src, unsigned count) {
    if (!out || !src || !src->points || src->count < 3 ||
        src->count > MAX_PROFILE_POINTS || count < 3 || count > MAX_PROFILE_POINTS)
        return false;
    double *dist = calloc(src->count+1,sizeof(*dist));
    P *p = malloc(count*sizeof(*p));
    if (!dist || !p) {
        free(dist); free(p);
        return false;
    }
    for (size_t i=0; i<src->count; i++) {
        P a=src->points[i],b=src->points[(i+1)%src->count];
        dist[i+1]=dist[i]+hypot((double)b.x-a.x,(double)b.y-a.y);
    }
    double total = dist[src->count];
    bool ok=false;
    if (isfinite(total) && total > EPS) {
        size_t j=0;
        for (unsigned i=0;i<count;i++) {
            double goal=total*i/count;
            while (j+1<src->count && dist[j+1]<=goal) j++;
            double len=dist[j+1]-dist[j];
            float t=len>EPS?(float)((goal-dist[j])/len):0;
            P a=src->points[j],b=src->points[(j+1)%src->count];
            p[i]=pt(lerpf(a.x,b.x,t),lerpf(a.y,b.y,t));
        }
        ok=contour_set(out,p,count);
    }
    free(dist); free(p);
    return ok;
}
bool contour_ellipse(LeafContour *out,float rx,float ry,unsigned n){
    if(!positive(rx)||!positive(ry)||n<3||n>MAX_PROFILE_POINTS)return false;
    P *p=malloc(n*sizeof(*p));if(!p)return false;
    for(unsigned i=0;i<n;i++){double a=2*3.141592653589793*i/n;p[i]=pt(rx*cos(a),ry*sin(a));}
    bool ok=contour_set(out,p,n);free(p);return ok;
}
bool contour_circle(LeafContour *out,float r,unsigned n){return contour_ellipse(out,r,r,n);}
bool contour_ngon(LeafContour *out,float r,unsigned n){return contour_circle(out,r,n);}
bool contour_star(LeafContour *out,float outer,float inner,unsigned tips){
    if(!positive(outer)||!positive(inner)||inner>=outer||tips<3||tips>MAX_PROFILE_POINTS/2)return false;
    unsigned n=2*tips;P *p=malloc(n*sizeof(*p));if(!p)return false;
    for(unsigned i=0;i<n;i++){double a=3.141592653589793/2+2*3.141592653589793*i/n;float r=i%2?inner:outer;p[i]=pt(r*cos(a),r*sin(a));}
    bool ok=contour_set(out,p,n);free(p);return ok;
}
bool contour_arch(LeafContour *out,float w,float h,unsigned n){
    if(!positive(w)||!positive(h)||h<w/2||n<2||n>MAX_PROFILE_POINTS-3)return false;
    P *p=malloc((n+3)*sizeof(*p));if(!p)return false;
    float r=w/2,b=-h/2;p[0]=pt(-r,b);p[1]=pt(r,b);
    for(unsigned i=0;i<=n;i++){double a=3.141592653589793*i/n;p[i+2]=pt(r*cos(a),b+h-r+r*sin(a));}
    bool ok=contour_set(out,p,n+3);free(p);return ok;
}
double contour_area(const LeafContour *c){
    double a=0;if(!c||!c->points)return 0;
    for(size_t i=0;i<c->count;i++){P p=c->points[i],q=c->points[(i+1)%c->count];a+=(double)p.x*q.y-(double)p.y*q.x;}
    return a/2;
}
bool contour_bounds(const LeafContour *c,LeafBounds2 *b){
    if(!c||!b||!c->count||!c->points)return false;
    *b=(LeafBounds2){c->points[0],c->points[0]};
    for(size_t i=1;i<c->count;i++){P p=c->points[i];b->min.x=fminf(b->min.x,p.x);b->min.y=fminf(b->min.y,p.y);b->max.x=fmaxf(b->max.x,p.x);b->max.y=fmaxf(b->max.y,p.y);}
    return true;
}
bool contour_transform(LeafContour *out,const LeafContour *c,float sx,float sy,float angle,float tx,float ty){
    if(!c||!c->points||c->count<3||c->count>MAX_PROFILE_POINTS||fabs(sx)<EPS||fabs(sy)<EPS)return false;
    P *p=malloc(c->count*sizeof(*p));if(!p)return false;
    float s=sinf(angle),co=cosf(angle);
    for(size_t i=0;i<c->count;i++){float x=c->points[i].x*sx,y=c->points[i].y*sy;p[i]=pt(co*x-s*y+tx,s*x+co*y+ty);}
    bool ok=contour_set(out,p,c->count);free(p);return ok;
}
static bool on_segment(P a,P b,P p){
    return fabs(cross(a,b,p))<=EPS&&p.x>=fminf(a.x,b.x)-EPS&&p.x<=fmaxf(a.x,b.x)+EPS&&p.y>=fminf(a.y,b.y)-EPS&&p.y<=fmaxf(a.y,b.y)+EPS;
}
static bool intersects(Edge a,Edge b){
    double c=cross(a.a,a.b,b.a),d=cross(a.a,a.b,b.b),e=cross(b.a,b.b,a.a),f=cross(b.a,b.b,a.b);
    if(((c>EPS&&d<-EPS)||(c<-EPS&&d>EPS))&&((e>EPS&&f<-EPS)||(e<-EPS&&f>EPS)))return true;
    return on_segment(a.a,a.b,b.a)||on_segment(a.a,a.b,b.b)||on_segment(b.a,b.b,a.a)||on_segment(b.a,b.b,a.b);
}
static Edge edge_at(const LeafContour *c,size_t i){return (Edge){c->points[i],c->points[(i+1)%c->count]};}
static bool inside(const LeafContour *c,P p){
    bool in=false;
    for(size_t i=0;i<c->count;i++){Edge e=edge_at(c,i);if(on_segment(e.a,e.b,p))return false;
        if((e.a.y>p.y)!=(e.b.y>p.y)&&p.x<e.a.x+(e.b.x-e.a.x)*(p.y-e.a.y)/(e.b.y-e.a.y))in=!in;
    }return in;
}
static bool simple(const LeafContour *c){
    if(!c||!c->points||c->count<3||c->count>MAX_PROFILE_POINTS||fabs(contour_area(c))<EPS)return false;
    for(size_t i=0;i<c->count;i++){
        Edge a=edge_at(c,i);if(!isfinite(a.a.x)||!isfinite(a.a.y)||same(a.a,a.b))return false;
        for(size_t j=i+1;j<c->count;j++){if(j==i+1||(i==0&&j==c->count-1))continue;if(intersects(a,edge_at(c,j)))return false;}
    }return true;
}
static bool contour_crosses(const LeafContour *a,const LeafContour *b){
    for(size_t i=0;i<a->count;i++)for(size_t j=0;j<b->count;j++)if(intersects(edge_at(a,i),edge_at(b,j)))return true;
    return false;
}
static int cmp_double(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static int cmp_active(const void *a,const void *b){double x=((const Active*)a)->mid,y=((const Active*)b)->mid;return (x>y)-(x<y);}
static size_t unique(double *a,size_t n){qsort(a,n,sizeof(*a),cmp_double);size_t k=0;for(size_t i=0;i<n;i++)if(!k||fabs(a[i]-a[k-1])>EPS)a[k++]=a[i];return k;}
static double y_at(Edge e,double x){
    if(x==e.a.x)return e.a.y;
    if(x==e.b.x)return e.b.y;
    return e.a.y+((double)e.b.y-e.a.y)*(x-e.a.x)/((double)e.b.x-e.a.x);
}
static size_t levels(const Edge *edges,size_t n,double x,double *out){
    size_t k=0;
    for(size_t i=0;i<n;i++){Edge e=edges[i];if(x<fminf(e.a.x,e.b.x)-EPS||x>fmaxf(e.a.x,e.b.x)+EPS)continue;
        if(fabs(e.a.x-e.b.x)<EPS){out[k++]=e.a.y;out[k++]=e.b.y;}
        else out[k++]=y_at(e,x);
    }return unique(out,k);
}
static void add_point(P *p,size_t *n,P x){if(!*n||!same(p[*n-1],x))p[(*n)++]=x;}
static Vec3 at(P p,float z){return V3(p.x,p.y,z);}
static void cap(Mesh *m,const P *p,size_t n,float lo,float hi,bool solid,Color color){
    if(n<3)return;
    double x=0,y=0;for(size_t i=0;i<n;i++){x+=p[i].x;y+=p[i].y;}
    P mid=pt(x/n,y/n);
    for(size_t i=0;i<n;i++){P a=p[i],b=p[(i+1)%n];if(same(a,b))continue;
        mesh_flat(m,at(mid,hi),at(a,hi),at(b,hi),color);
        if(solid)mesh_flat(m,at(mid,lo),at(b,lo),at(a,lo),color);
    }
}
static void wall(Mesh *m,P a,P b,float lo,float hi,Color color){
    if(same(a,b))return;
    mesh_flat(m,at(a,lo),at(b,lo),at(b,hi),color);
    mesh_flat(m,at(a,lo),at(b,hi),at(a,hi),color);
}
/* Every x-coordinate shared by the profiles defines a slab. Intersect all
   boundaries with its midpoint, pair crossings with even/odd fill, then
   split each side at every neighbouring event. Thus a hole opening has
   exactly matching cap and wall vertices even at concave corners. */
static bool make_profile(Mesh *out,const LeafContour *outer,const LeafContour *holes,size_t nh,float depth,bool centered,bool solid,Color color){
    if(!out||!simple(outer)||nh>MAX_PROFILE_POINTS||(!holes&&nh)||(solid&&!positive(depth)))return false;
    size_t n=outer->count;
    for(size_t i=0;i<nh;i++){
        const LeafContour *h=&holes[i];if(!simple(h)||!inside(outer,h->points[0])||contour_crosses(outer,h))return false;
        for(size_t j=0;j<i;j++)if(contour_crosses(h,&holes[j])||inside(h,holes[j].points[0])||inside(&holes[j],h->points[0]))return false;
        n+=h->count;if(n>MAX_PROFILE_POINTS)return false;
    }
    Edge *edges=malloc(n*sizeof(*edges));double *xs=malloc(n*sizeof(*xs)),*left=malloc(2*n*sizeof(*left)),*right=malloc(2*n*sizeof(*right));
    P *poly=malloc((4*n+4)*sizeof(*poly));Active *active=malloc(n*sizeof(*active));
    Mesh result={0};bool ok=false;
    if(!edges||!xs||!left||!right||!poly||!active)goto done;
    size_t k=0;
    for(size_t j=0;j<=nh;j++){
        const LeafContour *c=j?&holes[j-1]:outer;
        bool reverse=(contour_area(c)>0)==(j!=0);
        for(size_t i=0;i<c->count;i++){
            Edge e=edge_at(c,i);if(reverse){P t=e.a;e.a=e.b;e.b=t;}
            edges[k]=e;xs[k++]=e.a.x;
        }
    }
    size_t nx=unique(xs,n);float lo=centered?-depth/2:0,hi=solid?lo+depth:0;
    for(size_t i=0;i+1<nx;i++){
        double x0=xs[i],x1=xs[i+1],xm=(x0+x1)/2;size_t na=0;
        size_t nl=levels(edges,n,x0,left),nr=levels(edges,n,x1,right);
        for(size_t j=0;j<n;j++){Edge e=edges[j];if(xm>fminf(e.a.x,e.b.x)&&xm<fmaxf(e.a.x,e.b.x))active[na++]=(Active){e,y_at(e,xm)};}
        qsort(active,na,sizeof(*active),cmp_active);if(na%2)goto done;
        for(size_t j=0;j<na;j+=2){
            Edge low=active[j].edge,high=active[j+1].edge;
            double l0=y_at(low,x0),l1=y_at(low,x1),h0=y_at(high,x0),h1=y_at(high,x1);size_t np=0;
            add_point(poly,&np,pt(x0,l0));add_point(poly,&np,pt(x1,l1));
            for(size_t z=0;z<nr;z++)if(right[z]>l1+EPS&&right[z]<h1-EPS)add_point(poly,&np,pt(x1,right[z]));
            add_point(poly,&np,pt(x1,h1));add_point(poly,&np,pt(x0,h0));
            for(size_t z=nl;z-->0;)if(left[z]>l0+EPS&&left[z]<h0-EPS)add_point(poly,&np,pt(x0,left[z]));
            if(np&&same(poly[0],poly[np-1]))np--;
            cap(&result,poly,np,lo,hi,solid,color);
        }
    }
    if(solid)for(size_t i=0;i<n;i++){
        Edge e=edges[i];P a=e.a;
        if(fabs(e.b.x-e.a.x)<EPS){
            size_t nl=levels(edges,n,e.a.x,left);
            for(size_t j=0;j<nl;j++){double y=left[e.b.y>e.a.y?j:nl-1-j];if(y>fminf(e.a.y,e.b.y)+EPS&&y<fmaxf(e.a.y,e.b.y)-EPS){P b=pt(e.a.x,y);wall(&result,a,b,lo,hi,color);a=b;}}
        }else{
            for(size_t j=0;j<nx;j++){double x=xs[e.b.x>e.a.x?j:nx-1-j];if(x>fminf(e.a.x,e.b.x)+EPS&&x<fmaxf(e.a.x,e.b.x)-EPS){P b=pt(x,y_at(e,x));wall(&result,a,b,lo,hi,color);a=b;}}
        }
        wall(&result,a,e.b,lo,hi,color);
    }
    if (!result.failed && result.count) {
        if (solid && !mesh_crease_normals(&result, &result, 1e-6f, 40*LEAF_PI/180))
            goto done;
        mesh_free(out);
        *out=result;
        result=(Mesh){0};
        ok=true;
    }
done:
    mesh_free(&result);free(edges);free(xs);free(left);free(right);free(poly);free(active);return ok;
}
bool foundry_triangulate(Mesh *out,const LeafContour *outer,const LeafContour *holes,size_t nh,Color color){return make_profile(out,outer,holes,nh,0,false,false,color);}
bool foundry_extrude(Mesh *out,const LeafContour *outer,const LeafContour *holes,size_t nh,float depth,bool centered,Color color){return make_profile(out,outer,holes,nh,depth,centered,true,color);}

static void bernstein(float u,float b[4],float d[4]){
    float t=1-u;b[0]=t*t*t;b[1]=3*t*t*u;b[2]=3*t*u*u;b[3]=u*u*u;
    d[0]=-3*t*t;d[1]=3*(t*t-2*t*u);d[2]=3*(2*t*u-u*u);d[3]=3*u*u;
}
static Vec3 evaluate(const Vec3 c[4][4],float u,float v,Vec3 *normal){
    float bu[4],bv[4],du[4],dv[4];bernstein(u,bu,du);bernstein(v,bv,dv);
    Vec3 p={0},a={0},b={0};
    for(int r=0;r<4;r++)for(int col=0;col<4;col++){
        p=vadd(p,vmul(c[r][col],bu[col]*bv[r]));
        a=vadd(a,vmul(c[r][col],du[col]*bv[r]));
        b=vadd(b,vmul(c[r][col],bu[col]*dv[r]));
    }
    if(normal)*normal=vunit(vcross(b,a));
    return p;
}
Vec3 foundry_bezier_point(const Vec3 c[4][4],float u,float v){return evaluate(c,u,v,NULL);}
static void triangle(Mesh *m,Vertex a,Vertex b,Vertex c,bool reverse){mesh_triangle(m,a,reverse?c:b,reverse?b:c);}
static bool patch(Mesh *out,const Vec3 c[4][4],unsigned us,unsigned vs,bool flip,float thickness,bool solid,Color color){
    if(!out||!c||!us||!vs||us>MAX_PATCH_STEPS||vs>MAX_PATCH_STEPS||(solid&&!positive(thickness)))return false;
    size_t stride=us+1,n=stride*(vs+1);Vertex *front=calloc(n,sizeof(*front)),*back=solid?calloc(n,sizeof(*back)):NULL;
    if(!front||(solid&&!back)){free(front);free(back);return false;}
    Mesh result={0};
    for(unsigned y=0;y<=vs;y++)for(unsigned x=0;x<=us;x++){
        size_t i=x+y*stride;Vec3 normal,p=evaluate(c,(float)x/us,(float)y/vs,&normal);
        if(!isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z)){free(front);free(back);return false;}
        if(flip)normal=vmul(normal,-1);
        Vec3 off=vmul(normal,thickness/2);
        front[i]=(Vertex){.position=vadd(p,off),.normal=normal,.color=color};
        if(solid)back[i]=(Vertex){.position=vsub(p,off),.normal=vmul(normal,-1),.color=color};
    }
    for(unsigned y=0;y<vs;y++)for(unsigned x=0;x<us;x++){
        size_t a=x+y*stride,b=a+1,d=a+stride,e=d+1;
        triangle(&result,front[a],front[d],front[b],flip);triangle(&result,front[b],front[d],front[e],flip);
        if(solid){triangle(&result,back[a],back[b],back[d],flip);triangle(&result,back[b],back[e],back[d],flip);}
    }
    if(solid){
        size_t boundary[4*MAX_PATCH_STEPS],k=0;
        for(unsigned x=0;x<=us;x++)boundary[k++]=x;
        for(unsigned y=1;y<=vs;y++)boundary[k++]=us+y*stride;
        for(unsigned x=us;x-->0;)boundary[k++]=x+vs*stride;
        for(unsigned y=vs;y-->1;)boundary[k++]=y*stride;
        for(size_t i=0;i<k;i++){
            size_t a=boundary[i],b=boundary[(i+1)%k];
            Vec3 p=front[a].position,q=front[b].position,r=back[b].position,s=back[a].position;
            mesh_flat(&result,p,q,r,color);mesh_flat(&result,p,r,s,color);
        }
    }
    free(front);free(back);
    if(result.failed||!result.count){mesh_free(&result);return false;}
    mesh_free(out);*out=result;return true;
}
bool foundry_bezier_patch(Mesh *out,const Vec3 c[4][4],unsigned us,unsigned vs,bool flip,Color color){return patch(out,c,us,vs,flip,0,false,color);}
bool foundry_bezier_shell(Mesh *out,const Vec3 c[4][4],unsigned us,unsigned vs,float thickness,Color color){return patch(out,c,us,vs,false,thickness,true,color);}
