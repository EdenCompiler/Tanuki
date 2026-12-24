#include "shapes.h"
#include "forge.h"
#include <stdlib.h>
#include <string.h>

static bool publish(LeafIndexedMesh *out,LeafIndexedMesh *m) {
    if(!indexed_tangents(m)){indexed_free(m);return false;}
    indexed_free(out);*out=*m;*m=(LeafIndexedMesh){0};return true;
}
static bool prune_poles(LeafIndexedMesh *m) {
    size_t k=0;
    for(size_t i=0;i<m->index_count;i+=3){
        uint32_t a=m->indices[i],b=m->indices[i+1],c=m->indices[i+2];
        Vec3 p=m->vertices[a].vertex.position,q=m->vertices[b].vertex.position,r=m->vertices[c].vertex.position;
        if(vlen(vcross(vsub(q,p),vsub(r,p)))<1e-9f)continue;
        m->indices[k++]=a;m->indices[k++]=b;m->indices[k++]=c;
    }
    m->index_count=k;return k>0;
}
static LeafIndexedVertex lathe_point(LeafLatheRing p,Vec3 nr,unsigned j,unsigned sides,float v) {
    float u=(float)j/sides,a=j==sides?0:u*LEAF_TAU,c=cosf(a),s=sinf(a);
    return (LeafIndexedVertex){.vertex={V3(p.radius*c,p.y,p.radius*s),V3(nr.x*c,nr.y,nr.x*s),RGB(1,1,1)},.uv={u,v}};
}
static Vec3 profile_normal(LeafLatheRing a,LeafLatheRing b){
    return vunit(V3(b.y-a.y,a.radius-b.radius,0));
}
bool indexed_lathe(LeafIndexedMesh *out,const LeafLatheRing *p,size_t n,unsigned sides,bool caps){
    if(!out||!p||n<2||n>256||sides<3||sides>256)return false;
    for(size_t i=0;i<n;i++)if(!isfinite(p[i].radius)||!isfinite(p[i].y)||p[i].radius<0||
       (i&&i+1<n&&p[i].radius==0)||(i&&p[i].y<p[i-1].y)||(i&&p[i].y==p[i-1].y&&p[i].radius==p[i-1].radius))return false;
    LeafIndexedMesh m={0};size_t width=sides+1;
    /* Per-span rings preserve explicit shoulder creases; adjacent smooth
       rings share indices. Poles have a UV seam but no zero-area faces. */
    m.vertices=calloc((n*2+4)*width,sizeof *m.vertices);
    m.indices=malloc((n+2)*sides*6*sizeof *m.indices);
    if(!m.vertices||!m.indices){indexed_free(&m);return false;}
    uint32_t prev=0;
    float range=p[n-1].y-p[0].y;
    for(size_t i=0;i+1<n;i++){
        if(!p[i].radius&&!p[i+1].radius)continue;
        Vec3 s=profile_normal(p[i],p[i+1]);
        Vec3 a=i&&!p[i].sharp?vunit(vadd(profile_normal(p[i-1],p[i]),s)):s;
        Vec3 b=i+2<n&&!p[i+1].sharp?vunit(vadd(s,profile_normal(p[i+1],p[i+2]))):s;
        if(p[i].radius==0)a=V3(0,-1,0);
        if(p[i+1].radius==0)b=V3(0,1,0);
        uint32_t lo,hi;
        if(i&&!p[i].sharp&&p[i].radius>0)lo=prev;
        else{
            lo=(uint32_t)m.vertex_count;
            for(unsigned j=0;j<=sides;j++)m.vertices[m.vertex_count++]=lathe_point(p[i],a,j,sides,
                range?(p[i].y-p[0].y)/range:0);
        }
        hi=(uint32_t)m.vertex_count;prev=hi;
        for(unsigned j=0;j<=sides;j++)m.vertices[m.vertex_count++]=lathe_point(p[i+1],b,j,sides,
            range?(p[i+1].y-p[0].y)/range:1);
        for(unsigned j=0;j<sides;j++){
            if(p[i].radius>0){m.indices[m.index_count++]=lo+j;m.indices[m.index_count++]=hi+j;m.indices[m.index_count++]=lo+j+1;}
            if(p[i+1].radius>0){m.indices[m.index_count++]=lo+j+1;m.indices[m.index_count++]=hi+j;m.indices[m.index_count++]=hi+j+1;}
        }
    }
    if(caps)for(int end=0;end<2;end++){
        LeafLatheRing q=p[end?n-1:0];if(q.radius<=0)continue;
        Vec3 normal=V3(0,end?1:-1,0);uint32_t center=(uint32_t)m.vertex_count++;
        m.vertices[center]=(LeafIndexedVertex){.vertex={V3(0,q.y,0),normal,RGB(1,1,1)},.uv={.5f,.5f}};
        uint32_t base=(uint32_t)m.vertex_count;
        for(unsigned j=0;j<=sides;j++){
            LeafIndexedVertex v=lathe_point(q,normal,j,sides,0);
            v.uv=(LeafUV){.5f+.5f*v.vertex.position.x/q.radius,.5f+.5f*v.vertex.position.z/q.radius};
            m.vertices[m.vertex_count++]=v;
        }
        for(unsigned j=0;j<sides;j++){m.indices[m.index_count++]=center;
            m.indices[m.index_count++]=base+j+(end?1:0);m.indices[m.index_count++]=base+j+(end?0:1);}
    }
    return publish(out,&m);
}
typedef struct { const LeafPoint2 *p;size_t n;LeafPoint2 center;float thick; } Pillow;
static float cubic(float a,float b,float c,float d,float t){
    return .5f*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t*t*t);
}
static Vec3 pillow_surface(float u,float v,void *user){
    Pillow *g=user;float t=(u-floorf(u))*g->n;size_t i=(size_t)t;
    const LeafPoint2 a=g->p[(i+g->n-1)%g->n],b=g->p[i%g->n],c=g->p[(i+1)%g->n],d=g->p[(i+2)%g->n];
    float phi=LEAF_PI*v,s=(v==0||v==1)?0:sinf(phi),z=g->thick*cosf(phi);
    return V3(g->center.x+s*(cubic(a.x,b.x,c.x,d.x,t-i)-g->center.x),
              g->center.y+s*(cubic(a.y,b.y,c.y,d.y,t-i)-g->center.y),z);
}
bool indexed_pillow(LeafIndexedMesh *out,const LeafPoint2 *outline,size_t count,
                    LeafPoint2 center,float thickness,unsigned segments,unsigned rings){
    if(!out||!outline||count<3||count>1024||!isfinite(thickness)||thickness<=0||
       segments<3||rings<2||!isfinite(center.x)||!isfinite(center.y))return false;
    /* A star-shaped contour, ordered CCW, gives a continuous positive
       pillow; reject centers outside its kernel rather than fold the skin. */
    LeafPoint2 *p=malloc(count*sizeof *p);if(!p)return false;
    double signed_area=0;
    for(size_t i=0;i<count;i++){
        LeafPoint2 a=outline[i],b=outline[(i+1)%count];
        if(!isfinite(a.x)||!isfinite(a.y)){free(p);return false;}
        signed_area+=(double)a.x*b.y-(double)a.y*b.x;
    }
    if(fabs(signed_area)<1e-8){free(p);return false;}
    for(size_t i=0;i<count;i++)p[i]=outline[signed_area>0?i:count-1-i];
    for(size_t i=0;i<count;i++){
        LeafPoint2 a=p[i],b=p[(i+1)%count];
        if((b.x-a.x)*(center.y-a.y)-(b.y-a.y)*(center.x-a.x)<-1e-6f){free(p);return false;}
    }
    Pillow g={p,count,center,thickness};LeafIndexedMesh m={0};
    bool ok=indexed_parametric(&m,pillow_surface,NULL,&g,segments,rings,false)&&prune_poles(&m)&&indexed_smooth_normals(&m,.00001f);
    free(p);
    if(!ok){indexed_free(&m);return false;}
    indexed_free(out);*out=m;return true;
}
typedef struct {float d;} Muscle;
static Vec3 muscle_deform(Vec3 p,const void *user){
    float t=clampf((p.y-1)/fmaxf(((const Muscle*)user)->d,.01f),0,1);
    float e=sinf(LEAF_PI*t);e*=e;
    return V3(p.x*(1+e*(.24f-.19f*t)),p.y,p.z*(1+e*(.13f-.08f*t)));
}
bool indexed_limb(LeafIndexedMesh *out,float aspect,float end,bool muscle,unsigned segments){
    if(!out||!isfinite(aspect)||!isfinite(end)||end<=0||end>1||aspect<=2||aspect<1+end+fabsf(1-end))return false;
    float d=aspect-1-end,phi=asinf(clampf((1-end)/d,-1,1));
    LeafLatheRing p[32];size_t n=0;
    for(int i=0;i<=6;i++){
        float a=lerpf(-LEAF_PI*.5f,phi,i/6.f);
        p[n++]=(LeafLatheRing){i?cosf(a):0,1+sinf(a),false};
    }
    LeafLatheRing low=p[n-1],high={cosf(phi)*end,aspect-end+end*sinf(phi),false};
    if(muscle)for(int i=1;i<12;i++)p[n++]=(LeafLatheRing){lerpf(low.radius,high.radius,i/12.f),
        lerpf(low.y,high.y,i/12.f),false};
    for(int i=0;i<=6;i++){
        float a=lerpf(phi,LEAF_PI*.5f,i/6.f);
        p[n++]=(LeafLatheRing){i==6?0:end*cosf(a),aspect-end+end*sinf(a),false};
    }
    LeafIndexedMesh m={0};if(!indexed_lathe(&m,p,n,segments,false))return false;
    if(muscle&&!indexed_deform(&m,&m,muscle_deform,&(Muscle){d})){indexed_free(&m);return false;}
    indexed_free(out);*out=m;return true;
}
typedef struct {float height,bend,base;} Horn;
static Vec3 horn_surface(float u,float v,void *user){
    Horn *h=user;float a=u==1?0:u*LEAF_TAU,r=h->base*powf(1-v,.8f);
    Vec3 axis=vunit(V3(0,h->height,2*h->bend*v)),side=V3(1,0,0),bin=vcross(side,axis);
    return vadd(V3(0,h->height*v,h->bend*v*v),vadd(vmul(side,r*cosf(a)),vmul(bin,r*sinf(a))));
}
bool indexed_horn(LeafIndexedMesh *out,float height,float bend,float base,unsigned segments,unsigned steps){
    if(!out||!isfinite(height)||!isfinite(bend)||!isfinite(base)||height<=0||base<=0||segments<3||steps<2)return false;
    Horn data={height,bend,base};LeafIndexedMesh m={0};
    if(!indexed_parametric(&m,horn_surface,NULL,&data,segments,steps,false)||!prune_poles(&m)){indexed_free(&m);return false;}
    /* Add the flat root cap with its own normal and radial UVs. */
    size_t offset=m.vertex_count,count=m.index_count;
    LeafIndexedVertex *v=realloc(m.vertices,(offset+segments+2)*sizeof *v);
    if(!v){indexed_free(&m);return false;}m.vertices=v;
    uint32_t *idx=realloc(m.indices,(count+segments*3)*sizeof *idx);
    if(!idx){indexed_free(&m);return false;}m.indices=idx;
    m.vertices[m.vertex_count++]=(LeafIndexedVertex){.vertex={V3(0,0,0),V3(0,-1,0),RGB(1,1,1)},.uv={.5,.5}};
    for(unsigned i=0;i<=segments;i++){
        Vec3 p=horn_surface((float)i/segments,0,&data);
        m.vertices[m.vertex_count++]=(LeafIndexedVertex){.vertex={p,V3(0,-1,0),RGB(1,1,1)},.uv={.5f+.5f*p.x/base,.5f+.5f*p.z/base}};
    }
    for(unsigned i=0;i<segments;i++){m.indices[m.index_count++]=(uint32_t)offset;
        m.indices[m.index_count++]=(uint32_t)offset+1+i;m.indices[m.index_count++]=(uint32_t)offset+2+i;}
    return publish(out,&m);
}
static const char *names[]={"sphere","cone","cylinder","box","disc","ring","quad","egg","drop","dome",
    "frustum","pyramid","torus","horn","claw","ear","leaf","blade","bean","rock","tuft"};
static const float aspects[]={2.3f,2.7f,3.2f,3.8f,4.5f,5.4f,6.5f,7.8f,9.4f,11.3f,13.6f,16.4f};
const char *leaf_unit_name(unsigned i,char name[64]){
    if(i>=LEAF_UNIT_COUNT||!name)return NULL;
    if(i<21){snprintf(name,64,"%s",names[i]);return name;}
    i-=21;snprintf(name,64,"%s%s-%.1f",i%2?"muscle-":"",(const char*[]){"capsule","bone","spike"}[i/24],aspects[(i%24)/2]);
    return name;
}
static bool forge_indexed(LeafIndexedMesh *out,ForgePrimitive p,LeafUVMode mode){
    Mesh m={0};bool ok=forge_primitive(&m,p)&&indexed_from_mesh(out,&m,NULL,mode,V3(0,0,0),V3(2,2,2));
    mesh_free(&m);return ok;
}
static Vec3 quad_surface(float u,float v,void *unused){(void)unused;return V3(2*u-1,2*v-1,0);}
static float rock_wobble(Vec3 p,const void *unused){
    (void)unused;return .6f*sinf(3.3f*p.x+1.7f*p.y+.4f)+.4f*sinf(4.1f*p.z+2.3f*p.x+1.3f*p.y+1);
}
static bool pillow_kind(LeafIndexedMesh *out,unsigned i,bool low){
    static const LeafPoint2 ear[]={{-1,-.9},{1,-.9},{.62,.25},{0,1.1},{-.62,.25}};
    static const LeafPoint2 leaf[]={{-1,0},{-.45,-.42},{.35,-.4},{1,0},{.35,.4},{-.45,.42}};
    static const LeafPoint2 blade[]={{-.5,0},{.5,0},{.4,.55},{0,1},{-.4,.55}};
    if(i==15)return indexed_pillow(out,ear,5,(LeafPoint2){0,-.1},.5,low?16:32,low?5:10);
    if(i==16){
        if(!indexed_pillow(out,leaf,6,(LeafPoint2){0,0},.1f,low?16:32,low?5:10))return false;
        Transform t={V3(0,0,0),V3(1,1,1),quat_axis(V3(1,0,0),-LEAF_PI*.5f)};
        return indexed_transform(out,out,transform_matrix(t));
    }
    return indexed_pillow(out,blade,5,(LeafPoint2){0,.4},.07,i==17?(low?12:20):8,i==17?(low?4:6):3);
}
static bool unit_build(LeafIndexedMesh *out,unsigned i,bool low){
    if(!out||i>=LEAF_UNIT_COUNT)return false;
    if(i>=21){unsigned n=i-21;return indexed_limb(out,aspects[n%24/2],(float[]){1,.62f,.30f}[n/24],n%2,low?10:20);}
    ForgePrimitive p={.kind=FORGE_ELLIPSOID,.size=V3(1,1,1),.color=RGB(1,1,1),.segments=low?16:24,.sides=low?10:16};
    if(i==0)return forge_indexed(out,p,LEAF_UV_SPHERE);
    if(i==1||i==2||i==10||i==11){
        LeafLatheRing profile[]={{1,0,true},{i==1||i==11?0:i==10?.5f:1,1,true}};
        if(i==11)profile[0].radius=1.4142135f;
        if(!indexed_lathe(out,profile,2,i==11?4:low?12:18,true))return false;
        if(i==11){
            Transform t={V3(0,0,0),V3(1,1,1),quat_axis(V3(0,1,0),LEAF_PI*.25f)};
            return indexed_flat_normals(out,out)&&indexed_transform(out,out,transform_matrix(t));
        }
        return true;
    }
    if(i==3){p.kind=FORGE_BOX;return forge_indexed(out,p,LEAF_UV_BOX);}
    if(i==6)return indexed_parametric(out,quad_surface,NULL,NULL,1,1,true);
    if(i==4){p.kind=FORGE_DISC;p.segments=low?16:24;return forge_indexed(out,p,LEAF_UV_PLANAR);}
    if(i==5){
        Mesh ring={0};
        unsigned n=low?32:64;for(unsigned j=0;j<n;j++){
            float a=LEAF_TAU*j/n,b=LEAF_TAU*((j+1)%n)/n;
            Vec3 x=V3(cosf(a),0,sinf(a)),y=V3(cosf(b),0,sinf(b));
            mesh_flat(&ring,vmul(x,.9),vmul(y,.9),x,RGB(1,1,1));
            mesh_flat(&ring,x,vmul(y,.9),y,RGB(1,1,1));
        }
        bool ok=indexed_from_mesh(out,&ring,NULL,LEAF_UV_PLANAR,V3(0,0,0),V3(2,2,2));mesh_free(&ring);return ok;
    }
    if(i>=7&&i<=9){
        LeafLatheRing profile[40];unsigned n=0;
        if(i==7)for(int j=0;j<=(low?10:18);j++){int rings=low?10:18;float a=LEAF_PI*j/rings,y=-cosf(a);
            profile[n++]=(LeafLatheRing){j==0||j==rings?0:sinf(a)*(1-.17f*y),y,false};}
        if(i==8){for(int j=0;j<=8;j++){float a=-LEAF_PI*.5f+LEAF_PI*j/16;profile[n++]=(LeafLatheRing){j?cosf(a):0,sinf(a),false};}
            for(int j=1;j<=12;j++){float y=j/6.f;profile[n++]=(LeafLatheRing){j==12?0:powf(fmaxf(0,cosf(LEAF_PI*.25f*y)),1.6f),y,false};}}
        if(i==9)for(int j=0;j<=8;j++){float a=LEAF_PI*j/16;profile[n++]=(LeafLatheRing){j==8?0:cosf(a),sinf(a),j==0};}
        return indexed_lathe(out,profile,n,low?12:22,true);
    }
    if(i==12){p.kind=FORGE_TORUS;p.size=V3(1,.3,LEAF_TAU);p.segments=low?20:36;p.sides=low?8:14;return forge_indexed(out,p,LEAF_UV_CYLINDER);}
    if(i==13||i==14)return indexed_horn(out,1,i==13?.34f:.55f,i==13?.17f:.22f,low?8:12,low?9:14);
    if(i<=17)return pillow_kind(out,i,low);
    if(i==18||i==19){
        if(i==18)p.size=V3(.7,1.4,.7);
        if(!forge_indexed(out,p,LEAF_UV_SPHERE))return false;
        if(i==18)return indexed_deform(out,out,deform_bend,&(Bend){1.1f,2.8f});
        return indexed_displace(out,out,rock_wobble,NULL,.16f,.0001f);
    }
    LeafIndexedMesh parts[3]={0};bool ok=true;
    for(int j=0;j<3&&ok;j++){
        ok=pillow_kind(parts+j,20,low)&&indexed_deform(parts+j,parts+j,deform_bend,&(Bend){(float[]){.55,.8,.35}[j],1});
        Transform t={V3(0,0,0),V3(.8f,((float[]){1,.72,.86})[j],1.4f),quat_axis(V3(0,1,0),2.1f*j)};
        if(ok)ok=indexed_transform(parts+j,parts+j,transform_matrix(t));
    }
    const LeafIndexedMesh *all[]={parts,parts+1,parts+2};
    if(ok)ok=indexed_merge(out,all,3);for(int j=0;j<3;j++)indexed_free(parts+j);return ok;
}
bool leaf_unit_build(LeafIndexedMesh *out,unsigned i){return unit_build(out,i,false);}
bool leaf_limb_choice(float ratio,float aspect,bool muscle,LeafLimbChoice *out){
    if(!out||!isfinite(ratio)||ratio<=0||ratio>1||!isfinite(aspect)||aspect<=0)return false;
    const float families[]={1,.62f,.30f};
    unsigned f=0,a=0;
    float ratio2=ratio*ratio,aspect2=aspect*aspect;
    if(ratio2<families[0]*families[1])f=1;
    if(ratio2<families[1]*families[2])f=2;
    while(a<11&&aspect2>aspects[a]*aspects[a+1])a++;
    *out=(LeafLimbChoice){21+f*24+a*2+(muscle?1:0),aspects[a],families[f]};return true;
}
static const unsigned unit_ids[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92};
static bool unit_factory(LeafIndexedMesh *out,void *context){return leaf_unit_build(out,*(const unsigned*)context);}
bool leaf_unit_catalogue(LeafModelCatalogue *out){
    if(!out)return false;
    LeafModelCatalogue m={0};char key[64];
    for(unsigned i=0;i<LEAF_UNIT_COUNT;i++)if(!catalogue_register(&m,leaf_unit_name(i,key),unit_factory,NULL,(void*)&unit_ids[i])){
        catalogue_destroy(&m);return false;
    }
    catalogue_destroy(out);*out=m;return true;
}
bool leaf_unit_named(LeafIndexedMesh *out,const char *key){
    if(!key)return false;char name[64];
    for(unsigned i=0;i<LEAF_UNIT_COUNT;i++)if(!strcmp(leaf_unit_name(i,name),key))return leaf_unit_build(out,i);
    return false;
}

/* Expanded immutable unit meshes for articulated model instances. Avoid
 * rebuilding and converting indexed geometry for every horn or claw. */
static Mesh unit_mesh_cache[2][LEAF_UNIT_COUNT];static bool economy_meshes;
void leaf_unit_mesh_economy(bool enabled){economy_meshes=enabled;}
bool leaf_unit_mesh_economy_enabled(void){return economy_meshes;}
const Mesh *leaf_unit_mesh_cached(const char *key) {
    if(!key)return NULL;
    char name[64];
    for(unsigned i=0;i<LEAF_UNIT_COUNT;i++){
        if(strcmp(leaf_unit_name(i,name),key))continue;
        Mesh *mesh=&unit_mesh_cache[economy_meshes?1:0][i];
        if(!mesh->count){
            LeafIndexedMesh indexed={0};
            bool ok=unit_build(&indexed,i,economy_meshes)&&indexed_to_mesh(mesh,&indexed);
            indexed_free(&indexed);
            if(!ok){mesh_free(mesh);return NULL;}
        }
        return mesh;
    }
    return NULL;
}
void leaf_unit_mesh_cache_destroy(void) {
    for(unsigned j=0;j<2;j++)for(unsigned i=0;i<LEAF_UNIT_COUNT;i++)mesh_free(&unit_mesh_cache[j][i]);
    economy_meshes=false;
}

bool leaf_limb_placement(Vec3 from,Vec3 to,float radius,float radius_end,bool muscle,LeafLimbPlacement *out){
    if(!out||!isfinite(radius)||!isfinite(radius_end)||radius<=0||radius_end<=0)return false;
    Vec3 a=from,b=to;
    if(radius<radius_end){a=to;b=from;}
    float hi=fmaxf(radius,radius_end),lo=fminf(radius,radius_end);
    Vec3 d=vsub(b,a);
    float length=vlen(d);
    if(!isfinite(length)||length<.0001f)return false;
    LeafLimbChoice choice;
    if(!leaf_limb_choice(lo/hi,1,muscle,&choice))return false;
    float family=choice.end_radius,r=(hi+lo)/(1+family);
    if(!leaf_limb_choice(lo/hi,1+family+length/r,muscle,&choice))return false;
    float span=choice.aspect-1-family;
    float s=span<.05f?r:length/span;
    Vec3 y=vmul(d,1/length);
    Vec3 x=vunit(vcross(fabsf(y.z)>.9f?V3(1,0,0):V3(0,0,1),y));
    Vec3 z=vcross(x,y);
    *out=(LeafLimbPlacement){choice,vsub(a,vmul(y,s)),x,y,z,V3(r,s,r)};
    return true;
}
bool leaf_append_joint_limb(Mesh *mesh,ModelRoot root,Vec3 from,Vec3 to,
                            float radius,float radius_end,bool muscle,Color color){
    LeafLimbPlacement p;
    if(!mesh||!leaf_limb_placement(from,to,radius,radius_end,muscle,&p))return false;
    char key[64];
    const Mesh *src=leaf_unit_mesh_cached(leaf_unit_name(p.choice.index,key));
    if(!src)return false;
    size_t first=mesh->count;
    if(!mesh_append_vertices(mesh,src->v,src->count))return false;
    float sine=sinf(root.yaw),cosine=cosf(root.yaw);Vec3 inv=V3(1.f/p.scale.x,1.f/p.scale.y,1.f/p.scale.z);
    for(size_t i=first;i<mesh->count;i++){
        Vertex *v=&mesh->v[i];
        Vec3 q=v->position,n=v->normal;
        q=vadd(p.origin,vadd(vmul(p.x,q.x*p.scale.x),
                   vadd(vmul(p.y,q.y*p.scale.y),vmul(p.z,q.z*p.scale.z))));
        n=vadd(vmul(p.x,n.x*inv.x),vadd(vmul(p.y,n.y*inv.y),
                   vmul(p.z,n.z*inv.z)));
        v->position=vadd(root.origin,rotate_y_sc(vmul(q,root.scale),sine,cosine));
        v->normal=vunit(rotate_y_sc(n,sine,cosine));
        v->color=color;
    }
    return true;
}
