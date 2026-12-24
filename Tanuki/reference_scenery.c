#include "reference_scenery.h"
#include "../Leaf/physics.h"
#include "reference_terrain.h"
#include "land_use.h"
#include "projectile_trace.h"
#include "../Leaf/mesh_bank.h"
#include "../Leaf/surface.h"
#include "../Leaf/mesh_pack.h"
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
typedef struct {float x,z,r;} Circle;
typedef struct {float matrix[16],color[4],params[4];} Instance;
typedef struct {char key[96];Mesh mesh,compact;bool tried,compact_tried;} SourceMesh;
typedef struct {
    int32_t x,z;
    unsigned mesh[3],count;
    float outline;
    char surface[32];
    Instance *instances;
} Batch;
typedef struct {
    Batch *batches;size_t count,instances;int *heads,*next;
    Circle *circles;size_t nc;
    SpatialGrid circles_grid;
    SpatialScratch scratch;
    SourceMesh meshes[128];unsigned nm;
} Scene;
static Scene mobile,desktop;
typedef struct {const unsigned char *p,*end;bool ok;} Reader;
static uint32_t u32(Reader *r){
    if(!r->ok||r->end-r->p<4){r->ok=false;return 0;}
    const unsigned char *p=r->p;r->p+=4;
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static float f32(Reader *r){uint32_t u=u32(r);float v;memcpy(&v,&u,4);if(!isfinite(v))r->ok=false;return v;}
static bool string(Reader *r,char *out,size_t cap){
    uint32_t n=u32(r);if(!r->ok||!n||n>=cap||(size_t)(r->end-r->p)<n||memchr(r->p,0,n)){r->ok=false;return false;}
    memcpy(out,r->p,n);out[n]=0;r->p+=n;return true;
}
static int mesh_id(Scene *s,const char *key){
    for(unsigned i=0;i<s->nm;i++)if(!strcmp(s->meshes[i].key,key))return (int)i;
    if(s->nm>=128)return -1;
    strcpy(s->meshes[s->nm].key,key);return (int)s->nm++;
}
static void close_scene(Scene *s){
    if(s->batches)for(size_t i=0;i<s->count;i++)free(s->batches[i].instances);
    for(unsigned i=0;i<s->nm;i++){mesh_free(&s->meshes[i].mesh);mesh_free(&s->meshes[i].compact);}
    spatial_grid_free(&s->circles_grid);spatial_scratch_free(&s->scratch);
    free(s->batches);free(s->circles);free(s->heads);free(s->next);*s=(Scene){0};
}
void reference_scenery_close(void){close_scene(&desktop);close_scene(&mobile);}
bool reference_scenery_open_memory(const void *bytes,size_t length,bool is_desktop){
    if(!bytes||length<12||length>16000000||memcmp(bytes,"LSC1",4))return false;
    Reader r={(const unsigned char*)bytes+4,(const unsigned char*)bytes+length,true};
    Scene *s=calloc(1,sizeof *s);if(!s)return false;
    s->count=u32(&r);s->nc=u32(&r);
    if(!r.ok||!s->count||s->count>16000||s->nc>16000)goto fail;
    s->batches=calloc(s->count,sizeof *s->batches);s->circles=calloc(s->nc?s->nc:1,sizeof *s->circles);
    if(!s->batches||!s->circles)goto fail;
    for(size_t i=0;i<s->nc;i++){
        Circle c={f32(&r),f32(&r),f32(&r)};if(c.r<0||c.r>50)goto fail;s->circles[i]=c;
    }
    for(size_t i=0;i<s->count;i++){
        Batch *b=&s->batches[i];b->x=(int32_t)u32(&r);b->z=(int32_t)u32(&r);
        if(b->x<-128||b->x>128||b->z<-128||b->z>128)goto fail;
        for(int k=0;k<3;k++){char key[96];if(!string(&r,key,sizeof key))goto fail;
            int id=mesh_id(s,key);if(id<0)goto fail;b->mesh[k]=(unsigned)id;}
        if(!string(&r,b->surface,sizeof b->surface))goto fail;
        for(char *p=b->surface;*p;p++)*p=(char)tolower((unsigned char)*p);
        b->outline=f32(&r);b->count=u32(&r);
        if(!r.ok||b->count>50000||s->instances+b->count>250000||
           (size_t)(r.end-r.p)<96u*b->count)goto fail;
        s->instances+=b->count;b->instances=calloc(b->count?b->count:1,sizeof *b->instances);
        if(!b->instances)goto fail;
        for(unsigned j=0;j<b->count;j++){
            Instance *in=&b->instances[j];
            for(unsigned k=0;k<16;k++)in->matrix[k]=f32(&r);
            for(unsigned k=0;k<4;k++)in->color[k]=f32(&r);
            for(unsigned k=0;k<4;k++)in->params[k]=f32(&r);
            if(!r.ok||in->matrix[3]!=0||in->matrix[7]!=0||in->matrix[11]!=0||in->matrix[15]!=1)goto fail;
        }
    }
    if(!r.ok||r.p!=r.end)goto fail;
    /* Direct signed tile addressing: no scanning thousands of batches
       every time the player crosses an active chunk boundary. */
    enum{SIDE=257};
    s->heads=malloc(SIDE*SIDE*sizeof *s->heads);s->next=malloc(s->count*sizeof *s->next);
    if(!s->heads||!s->next)goto fail;
    for(int i=0;i<SIDE*SIDE;i++)s->heads[i]=-1;
    for(int i=(int)s->count-1;i>=0;i--){Batch *b=s->batches+i;int k=(b->z+128)*SIDE+b->x+128;
        s->next[i]=s->heads[k];s->heads[k]=i;}

    if(s->nc){
        SpatialEntry *es=malloc(s->nc*sizeof *es);if(!es)goto fail;
        for(size_t i=0;i<s->nc;i++){Circle c=s->circles[i];es[i]=(SpatialEntry){{c.x-c.r,c.z-c.r,c.x+c.r,c.z+c.r},(uint32_t)i,1};}
        bool ok=spatial_grid_build(&s->circles_grid,es,s->nc,24);free(es);if(!ok)goto fail;
    }
    Scene *target=is_desktop?&desktop:&mobile;close_scene(target);*target=*s;free(s);return true;
fail:close_scene(s);free(s);return false;
}
bool reference_scenery_open(const char *path,bool is_desktop){
    FILE *f=fopen(path,"rb");if(!f)return false;
    if(fseek(f,0,SEEK_END)){fclose(f);return false;}long n=ftell(f);
    if(n<12||n>16000000||fseek(f,0,SEEK_SET)){fclose(f);return false;}
    unsigned char *p=malloc((size_t)n);if(!p){fclose(f);return false;}
    bool ok=fread(p,1,(size_t)n,f)==(size_t)n&&reference_scenery_open_memory(p,(size_t)n,is_desktop);
    free(p);fclose(f);return ok;
}
static Scene *scene_for(const Terrain *t){return t->reference_cells==720?&desktop:&mobile;}
bool reference_scenery_active(const Terrain *t){return t&&t->reference_grid&&scene_for(t)->count>0;}
size_t reference_scenery_instances(const Terrain *t){return reference_scenery_active(t)?scene_for(t)->instances:0;}
size_t reference_scenery_colliders(const Terrain *t){return reference_scenery_active(t)?scene_for(t)->nc:0;}
bool reference_scenery_blocks(const Terrain *t,Vec3 p,float radius){
    if(!reference_scenery_active(t)||p.y>terrain_height(t,p.x,p.z)+3)return false;
    Scene *s=scene_for(t);uint32_t hits[64];SpatialResult result;
    if(!spatial_grid_circle_query(&s->circles_grid,p.x,p.z,radius,1,&s->scratch,hits,64,&result))return false;
    size_t n=result.matched>64?s->nc:result.matched;
    for(size_t i=0;i<n;i++){
        Circle c=s->circles[result.matched>64?i:hits[i]];
        float dx=p.x-c.x,dz=p.z-c.z,r=radius+c.r;
        if(dx*dx+dz*dz<r*r&&!land_use_clearance(t,c.x,c.z,c.r*1.45f))return true;
    }
    return false;
}
Vec3 reference_scenery_resolve(const Terrain *t,Vec3 p,float radius){
    if(!reference_scenery_active(t))return p;
    Scene *s=scene_for(t);size_t first=0;
    while(first<s->nc){
        uint32_t hits[64];SpatialResult r;
        if(!spatial_grid_circle_query(&s->circles_grid,p.x,p.z,radius,1,&s->scratch,hits,64,&r))break;
        bool moved=false,scan=r.matched>64;
        size_t n=scan?s->nc:r.matched;
        for(size_t j=scan?first:0;j<n;j++){
            size_t id=scan?j:hits[j];if(id<first)continue;
            Circle c=s->circles[id];
            if(land_use_clearance(t,c.x,c.z,c.r*1.45f))continue;
            if(leaf_circle_push(&p,radius,c.x,c.z,c.r)){
                first=id+1;moved=true;break; /* requery after push, original ordinal */
            }
        }
        if(!moved)break;
    }
    return p;
}
static const Mesh *cached(Scene *s,unsigned id){
    SourceMesh *a=&s->meshes[id];
    if(!a->tried){a->tried=true;leaf_reference_mesh(a->key,&a->mesh);}
    return a->mesh.count?&a->mesh:NULL;
}
static bool grass(const char *key){return strstr(key,"TUFT")||strstr(key,"BLADE");}
static uint8_t packed(float x){return (uint8_t)lroundf(255*clampf(x,0,1));}
static bool place(Mesh *out,const Mesh *src,const Instance *in,const Terrain *t,const char *surface,
                  SceneryOccluders *occluders,bool outline,float distance){
    size_t first=out->count;
    /* Source instance transform and inverse transpose, not reconstructed tree primitives. */
    const float *m=in->matrix;
    Vec3 a=V3(m[0],m[1],m[2]),b=V3(m[4],m[5],m[6]),c=V3(m[8],m[9],m[10]),
         p=V3(m[12],m[13],m[14]);
    if(t->seed)p.y+=terrain_visual_height(t,p.x,p.z)-reference_terrain_base_height(t,p.x,p.z);
    Vec3 aa=vcross(b,c),bb=vcross(c,a),cc=vcross(a,b);
    float det=vdot(a,aa);if(!isfinite(det)||fabsf(det)<1e-12f)return true;
    Vec3 lo=V3(INFINITY,INFINITY,INFINITY),hi=V3(-INFINITY,-INFINITY,-INFINITY);
    bool bark=!strcmp(surface,"bark")||!strcmp(surface,"timber");
    bool foliage=!strcmp(surface,"leaf");
    const LeafSurface *preset=leaf_surface_preset(bark?"wood":surface);
    for(size_t i=0;i<src->count;i+=3){
        Vertex v[3];
        for(int j=0;j<3;j++){
            Vertex v0=src->v[i+j];Vec3 x=v0.position,n=v0.normal;
            v0.position=vadd(vadd(vadd(vmul(a,x.x),vmul(b,x.y)),vmul(c,x.z)),p);
            v0.normal=vunit(vmul(vadd(vadd(vmul(aa,n.x),vmul(bb,n.y)),vmul(cc,n.z)),det<0?-1.f:1.f));
            v0.color=RGBA(v0.color.r*in->color[0],v0.color.g*in->color[1],v0.color.b*in->color[2],v0.color.a*in->color[3]);
            if(preset){
                v0.surface[0]=packed(preset->roughness);v0.surface[1]=packed(preset->metalness);
                v0.surface[2]=packed(in->params[0]);v0.surface[3]=packed(preset->smooth);
                v0.optics[0]=packed(preset->specular);v0.optics[1]=packed(preset->reflection);
                v0.optics[2]=packed(preset->fuzz);v0.optics[3]=packed(preset->translucency);
            }
            v0.art[0]=packed(1-in->params[1]);v0.art[1]=packed(in->params[2]);
            v0.art[2]=bark?255:0;v0.art[3]=foliage?255:0;
            Vec3 q=v0.position;lo=V3(fminf(lo.x,q.x),fminf(lo.y,q.y),fminf(lo.z,q.z));
            hi=V3(fmaxf(hi.x,q.x),fmaxf(hi.y,q.y),fmaxf(hi.z,q.z));v[j]=v0;
        }
        mesh_triangle(out,v[0],v[det<0?2:1],v[det<0?1:2]);
        if(out->failed)return false;
    }
    if(occluders&&outline&&distance<35&&hi.y-lo.y>.9f&&occluders->count<SCENERY_OCCLUDER_LIMIT){
        SceneryOccluder o={.min=lo,.max=hi,.first=first,.count=out->count-first};occluders->boxes[occluders->count++]=o;
    }
    return true;
}
bool reference_scenery_render(Mesh *out,const Terrain *t,Vec3 focus,float range,
                              SceneryOccluders *occluders,SceneryExclusion exclusion,void *user){
    if(!reference_scenery_active(t)||!out)return false;
    Scene *s=scene_for(t);bool low=range<=43,performance=!low&&range<=57,quality=range>70;
    float radius=low?(t->reference_cells==720?86:45):performance?115:146;
    float near=quality?28:(low||performance?-1:1);
    float mid=quality?60:low?5:performance?14:38;
    float grass_range=low?(t->reference_cells==720?27:11):performance?40:55;
    size_t first=out->count,first_occluder=occluders?occluders->count:0;
    for(size_t i=0;i<s->count;i++){
        Batch *b=&s->batches[i];
        float dx=fmaxf(0,fabsf((b->x+.5f)*24-focus.x)-12),dz=fmaxf(0,fabsf((b->z+.5f)*24-focus.z)-12);
        float distance=sqrtf(dx*dx+dz*dz);if(distance>=radius)continue;
        int level=distance<near?0:distance<mid?1:2;
        unsigned id=b->mesh[level];if(distance>grass_range&&grass(s->meshes[id].key))continue;
        const Mesh *mesh=cached(s,id);if(!mesh)goto fail;
        for(unsigned j=0;j<b->count;j++){
            Instance *in=&b->instances[j];float x=in->matrix[12],z=in->matrix[14],r=grass(s->meshes[id].key)?.20f:.65f;
            if(land_use_clearance(t,x,z,r)||(exclusion&&exclusion(user,x,z,r)))continue;
            if(!place(out,mesh,in,t,b->surface,occluders,level<2&&b->outline>0,distance))goto fail;
        }
    }
    return true;
fail:
    out->count=first;out->failed=false;if(occluders)occluders->count=first_occluder;return false;
}

static const Mesh *compact_asset(Scene *s,unsigned id){
    const Mesh *m=cached(s,id);if(!m)return NULL;
    SourceMesh *a=s->meshes+id;
    if(!a->compact_tried){
        a->compact_tried=true;
        if(m->count>=900){Vec3 lo=m->v[0].position,hi=lo;
            for(size_t i=1;i<m->count;i++){Vec3 p=m->v[i].position;lo=V3(fminf(lo.x,p.x),fminf(lo.y,p.y),fminf(lo.z,p.z));hi=V3(fmaxf(hi.x,p.x),fmaxf(hi.y,p.y),fmaxf(hi.z,p.z));}
            float size=fmaxf(hi.x-lo.x,fmaxf(hi.y-lo.y,hi.z-lo.z));
            if(size>0&&leaf_mesh_cluster(m,size*.075f,&a->compact)&&a->compact.count>m->count*4/5)mesh_free(&a->compact);
        }
    }
    return a->compact.count?&a->compact:m;
}
bool reference_scenery_chunk(Mesh *out,const Terrain *t,int cx,int cz,unsigned level,
                              SceneryOccluders *o,SceneryExclusion exclusion,void *user){
    if(!out||!reference_scenery_active(t)||level>3)return false;
    if(cx<-128||cx>128||cz<-128||cz>128)return true;
    Scene *s=scene_for(t);if(!s->heads)return false;
    size_t first=out->count,oc=o?o->count:0;
    for(int k=s->heads[(cz+128)*257+cx+128];k>=0;k=s->next[k]){
        Batch *b=s->batches+k;unsigned id=b->mesh[level>2?2:level];bool blades=grass(s->meshes[id].key);
        if(level>=2&&blades)continue; /* grass only within near chunk ring */
        const Mesh *m=level>=2?compact_asset(s,id):cached(s,id);if(!m)goto fail;
        for(unsigned j=0;j<b->count;j++){
            Instance *in=b->instances+j;float x=in->matrix[12],z=in->matrix[14],r=blades?.20f:.65f;
            if(land_use_clearance(t,x,z,r)||(exclusion&&exclusion(user,x,z,r)))continue;
            if(!place(out,m,in,t,b->surface,o,level<=1&&b->outline>0,level<=1?0.f:40.f))goto fail;
        }
    }
    return true;
fail:out->count=first;out->failed=false;if(o)o->count=oc;return false;
}

DiscSweep reference_scenery_sweep(const Terrain *t,Vec3 from,Vec3 delta,float radius,const float *extra,size_t extra_count){
    if(!reference_scenery_active(t))return leaf_sweep_disc_slide(from,delta,radius,extra,extra_count);
    Scene *s=scene_for(t);
    Vec3 p=reference_scenery_resolve(t,from,radius);p=leaf_resolve_circles(p,radius,extra,extra_count);
    bool hit=p.x!=from.x||p.z!=from.z;delta.y=0;
    for(int pass=0;pass<3;pass++){
        if(delta.x*delta.x+delta.z*delta.z<1e-10f)break;
        uint32_t ids[128];SpatialResult result;
        if(!spatial_grid_sweep_query(&s->circles_grid,p,vadd(p,delta),radius,1,&s->scratch,ids,128,&result))break;
        DiscContact c={.time=1};bool scan=result.matched>128;
        for(size_t k=0;k<(scan?s->nc:result.matched);k++){
            Circle q=s->circles[scan?k:ids[k]];
            if(land_use_clearance(t,q.x,q.z,q.r*1.45f))continue;
            float packed[]={q.x,q.z,q.r};c=leaf_disc_contact(p,delta,radius,packed,1,c);
        }
        c=leaf_disc_contact(p,delta,radius,extra,extra_count,c);
        leaf_disc_slide_contact(&p,&delta,c);hit|=c.hit;if(!c.hit)break;
    }
    return (DiscSweep){p,hit};
}

/* Projectile contact includes starting overlap and the exact endpoint. Unlike
   disc sliding, it never resolves or moves the query origin. */
float reference_scenery_entry(const Terrain *t,Vec3 from,Vec3 to,float radius){
    if(!reference_scenery_active(t))return -1;
    Scene *s=scene_for(t);uint32_t ids[128];SpatialResult result;
    if(!spatial_grid_sweep_query(&s->circles_grid,from,to,radius,1,&s->scratch,ids,128,&result))return -1;
    bool scan=result.matched>128;float best=-1;
    for(size_t i=0;i<(scan?s->nc:result.matched);i++){
        Circle q=s->circles[scan?i:ids[i]];if(land_use_clearance(t,q.x,q.z,q.r*1.45f))continue;
        float u=source_circle_entry(from,to,V3(q.x,0,q.z),q.r+radius);
        if(u>=0&&(best<0||u<best))best=u;
    }return best;
}
