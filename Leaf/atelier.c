#include "atelier.h"
#include "surface.h"
#include "shapes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const AtelierSurface fallback = {
    .pigment = {1,1,1,1}, .pattern_color = {0,0,0,1}, .roughness = .65f,
    .rim = 1, .pattern_scale = 4, .pattern_amount = .5f, .outline = 1
};
AtelierSurface atelier_surface(AtelierPreset preset) {
    AtelierSurface s = fallback;
    switch (preset) {
    case ATELIER_TIMBER:
        s.roughness=.70f; s.specular=.12f; s.pattern=ATELIER_WOOD;
        s.pattern_scale=3.5f; s.pattern_amount=.55f; s.bump=.18f; break;
    case ATELIER_CLOTH:
        s.roughness=.95f; s.fuzz=.35f; s.pattern=ATELIER_WEAVE;
        s.pattern_scale=9; s.pattern_amount=.15f; s.bump=.12f; break;
    case ATELIER_GOLD:
        s.roughness=.28f; s.metalness=1; s.specular=1; s.reflection=.5f;
        s.style=ATELIER_SMOOTH; s.rim=.5f; break;
    case ATELIER_PAPER:
        s.roughness=.95f; s.translucency=.9f; s.pattern=ATELIER_GRAIN;
        s.pattern_scale=8; s.pattern_amount=.15f; s.outline=.6f; break;
    case ATELIER_LACQUER:
        s.roughness=.18f; s.specular=.9f; s.reflection=.25f; s.rim=.7f; break;
    case ATELIER_HIDE:
        s.roughness=1; s.fuzz=.4f; s.pattern=ATELIER_GRAIN;
        s.pattern_scale=9; s.pattern_amount=.25f; s.bump=.3f; s.rim=1.2f; break;
    default: s.roughness=.9f; s.specular=.05f; break;
    }
    return s;
}
static Color multiply(Color a, Color b) {
    return RGBA(a.r*b.r,a.g*b.g,a.b*b.b,a.a*b.a);
}
static float pattern(const AtelierSurface *s, Vec3 p) {
    p = vmul(p,s->pattern_scale);
    float grain = leaf_seed_field(s->seed,p.x+.37f*p.y,p.z-.91f*p.y);
    switch (s->pattern) {
    case ATELIER_WOOD:
        return .5f+.5f*sinf(LEAF_TAU*(hypotf(p.x+.08f*grain,p.z)+.22f*grain));
    case ATELIER_WEAVE:
        return .5f+.25f*(cosf(LEAF_TAU*(p.x+p.z*.4f))*cosf(LEAF_TAU*p.y)+
                         sinf(LEAF_TAU*(p.y*.92f+p.z)));
    case ATELIER_GRAIN: return grain;
    case ATELIER_STRIPE: return smoothstep(.30f,.65f,.5f+.5f*cosf(LEAF_TAU*p.x));
    case ATELIER_CHECKER:
        return fmodf(floorf(p.x)+floorf(p.y)+floorf(p.z),2.f)!=0;
    case ATELIER_SCALES:
        return smoothstep(.15f,.65f,.5f+.25f*(sinf(LEAF_TAU*(p.x+.5f*floorf(p.y)))+
                                                    cosf(LEAF_TAU*(p.y+p.z*.23f))));
    default: return 0;
    }
}
Color atelier_pigment(const AtelierSurface *s, Vec3 p, Color base) {
    if (!s) s = &fallback;
    Color color = multiply(base,s->pigment);
    if (s->pattern!=ATELIER_PLAIN && s->pattern_amount>0)
        color = color_mix(color,RGBA(s->pattern_color.r,s->pattern_color.g,s->pattern_color.b,color.a),
                          clampf(s->pattern_amount*pattern(s,p),0,1));
    return color;
}
static bool name_valid(const char *name) {
    if (!name || !*name || strlen(name)>=LEAF_ATELIER_NAME) return false;
    for (; *name; ++name)
        if (!((*name>='a'&&*name<='z')||(*name>='A'&&*name<='Z')||
              (*name>='0'&&*name<='9')||*name=='-'||*name=='_'||*name=='.')) return false;
    return true;
}
static const Mesh *find_mesh(const Atelier *r, const char *n) {
    for (size_t i=0;n&&i<r->mesh_count;++i)
        if (!strcmp(n,r->meshes[i].name)) return r->meshes[i].mesh;
    return NULL;
}
static const AtelierSurface *find_surface(const Atelier *r, const char *n) {
    for (size_t i=0;n&&i<r->surface_count;++i)
        if (!strcmp(n,r->surfaces[i].name)) return &r->surfaces[i].surface;
    return NULL;
}
static const AtelierModel *find_model(const Atelier *r, const char *n) {
    for (size_t i=0;n&&i<r->model_count;++i) if (!strcmp(n,r->models[i]->name)) return r->models[i];
    return NULL;
}
bool atelier_mesh(Atelier *r, const char *name, const Mesh *mesh) {
    if (!r||!name_valid(name)||!mesh||mesh->failed||!mesh->v||!mesh->count||mesh->count%3||
        r->mesh_count>=LEAF_ATELIER_LIMIT||find_mesh(r,name)) return false;
    r->meshes[r->mesh_count++] = (AtelierMeshBinding){name,mesh}; return true;
}
bool atelier_material(Atelier *r, const char *name, AtelierSurface material) {
    if (!r||!name_valid(name)||r->surface_count>=LEAF_ATELIER_LIMIT||find_surface(r,name)) return false;
    if (material.style>ATELIER_SMOOTH || material.pattern>ATELIER_SCALES ||
        material.style<ATELIER_TOON || material.pattern<ATELIER_PLAIN ||
        !isfinite(material.pattern_scale) || material.pattern_scale<0 || material.pattern_scale>1000 ||
        !isfinite(material.pattern_amount) || material.pattern_amount<0 || material.pattern_amount>1)
        return false;
    r->surfaces[r->surface_count++] = (AtelierSurfaceBinding){name,material}; return true;
}
bool atelier_model(Atelier *r, const AtelierModel *model) {
    if (!r||!model||!name_valid(model->name)||!model->parts||!model->count||
        model->count>LEAF_ATELIER_LIMIT||r->model_count>=LEAF_ATELIER_LIMIT||find_model(r,model->name))
        return false;
    for (size_t i=0;i<model->count;++i) {
        const char *n=model->parts[i].name;
        if (!name_valid(n)) return false;
        for (size_t j=0;j<i;++j) if (!strcmp(n,model->parts[j].name)) return false;
    }
    r->models[r->model_count++] = model; return true;
}
AtelierPart atelier_mirror_x(AtelierPart p, const char *name, const char *parent,
                              const char *from, const char *to) {
    p.name=name; p.parent=parent; p.from=from; p.to=to;
    p.transform.translation.x *= -1;
    p.transform.rotation.y *= -1;
    p.transform.rotation.z *= -1;
    return p;
}
static Vec3 point(Mat4 m, Vec3 v) {
    return V3(m.m[0]*v.x+m.m[4]*v.y+m.m[8]*v.z+m.m[12],
              m.m[1]*v.x+m.m[5]*v.y+m.m[9]*v.z+m.m[13],
              m.m[2]*v.x+m.m[6]*v.y+m.m[10]*v.z+m.m[14]);
}
static bool valid_vec(Vec3 v) { return isfinite(v.x)&&isfinite(v.y)&&isfinite(v.z); }
static bool valid_transform(Transform t) {
    return valid_vec(t.translation)&&valid_vec(t.scale)&&t.scale.x>0&&t.scale.y>0&&t.scale.z>0&&
           isfinite(t.rotation.x)&&isfinite(t.rotation.y)&&isfinite(t.rotation.z)&&isfinite(t.rotation.w);
}
static int part_index(const AtelierModel *m, const char *name, size_t before) {
    for (size_t i=0;name&&i<before;++i) if (!strcmp(name,m->parts[i].name)) return (int)i;
    return -1;
}
typedef struct {
    const Atelier *registry;
    const AtelierModel *stack[16];
    AtelierPlacement placements[LEAF_ATELIER_PLACEMENTS];
    AtelierPart resolved[LEAF_ATELIER_PLACEMENTS];
    AtelierPoseFn pose;void *pose_context;
    size_t count;
    char *error;
} Build;
static bool rejected(Build *b, const char *reason, const char *name) {
    if (b->error) snprintf(b->error,128,"%s: %.55s",reason,name?name:"(none)");
    return false;
}
static bool plan(Build *b, const AtelierModel *model, Mat4 root, Color tint,
                 const AtelierSurface *inherited, size_t depth) {
    if (depth==16) return rejected(b,"Nested model depth exceeded",model->name);
    for (size_t i=0;i<depth;++i) if (b->stack[i]==model)
        return rejected(b,"Nested model cycle",model->name);
    b->stack[depth]=model;
    const AtelierSurface *surface=inherited;
    if (model->default_surface) {
        surface=find_surface(b->registry,model->default_surface);
        if (!surface) return rejected(b,"Unknown model surface",model->default_surface);
    }
    Mat4 joint[LEAF_ATELIER_LIMIT];
    for (size_t i=0;i<model->count;++i) {
        const AtelierPart *base=&model->parts[i];
        AtelierPart resolved=*base;
        if(b->pose&&!b->pose(model->name,base,&resolved,b->pose_context))
            return rejected(b,"Pose rejected part",base->name);
        /* Structural links are immutable even when a callback changes a mesh
           or animation. This keeps the validated hierarchy deterministic. */
        resolved.name=base->name;resolved.parent=base->parent;resolved.kind=base->kind;
        resolved.from=base->from;resolved.to=base->to;
        const AtelierPart *p=b->pose?&resolved:base;
        int parent=part_index(model,p->parent,i);
        if (parent<0&&p->parent) return rejected(b,"Parent must be an earlier part",p->parent);
        if (!valid_transform(p->transform)) return rejected(b,"Invalid part transform",p->name);
        Transform t=p->transform;
        t.scale=V3(1,1,1);  /* Exact Lisp part semantics: children's axes don't inherit scale. */
        joint[i]=mat_mul(parent>=0?joint[parent]:mat_identity(),transform_matrix(t));
        if (p->hidden||p->kind==ATELIER_JOINT) continue;
        const AtelierSurface *material=p->surface ? find_surface(b->registry,p->surface) : surface;
        if (!material) return rejected(b,"Unknown part surface",p->surface);
        Mat4 part_matrix=mat_mul(root,mat_mul(joint[i],transform_matrix((Transform){.scale=p->transform.scale})));
        Color color=multiply(tint,p->tint);
        if (p->kind==ATELIER_INSTANCE) {
            const AtelierModel *child=find_model(b->registry,p->asset);
            if (!child) return rejected(b,"Unknown nested model",p->asset);
            if (!plan(b,child,part_matrix,color,material,depth+1)) return false;
            continue;
        }
        if (b->count==LEAF_ATELIER_PLACEMENTS) return rejected(b,"Placement limit reached",p->name);
        if(b->pose){b->resolved[b->count]=resolved;p=&b->resolved[b->count];}
        AtelierPlacement place={.part=p,.surface=material,.matrix=part_matrix,.tint=color};
        if (p->kind==ATELIER_LIMB) {
            int from=part_index(model,p->from,i), to=part_index(model,p->to,i);
            if (from<0||to<0||from==to||!isfinite(p->radius)||p->radius<=0||
                !isfinite(p->radius_end)||p->radius_end<0)
                return rejected(b,"Invalid limb endpoints or radii",p->name);
            place.from=point(joint[from],V3(0,0,0)); place.to=point(joint[to],V3(0,0,0));
            if (vlen(vsub(place.to,place.from))<1e-5f) return rejected(b,"Zero length limb",p->name);
            place.matrix=root;
        } else if (p->kind==ATELIER_MESH) {
            place.mesh=find_mesh(b->registry,p->asset);
            if (!place.mesh) return rejected(b,"Unknown mesh",p->asset);
        } else return rejected(b,"Invalid part type",p->name);
        b->placements[b->count++]=place;
    }
    return true;
}
bool atelier_visit_pose(const Atelier *r,const char *name,Transform root,
                        AtelierPoseFn pose,void *pose_context,AtelierVisitor visitor,
                        void *context,char error[128]) {
    if (error) error[0]=0;
    const AtelierModel *model=r ? find_model(r,name) : NULL;
    if (!model||!visitor||!valid_transform(root)) {
        if (error) snprintf(error,128,"Unknown model, visitor or root transform");
        return false;
    }
    Build *b=malloc(sizeof *b);
    if (!b) { if (error) snprintf(error,128,"Model planning allocation failed"); return false; }
    b->registry=r; b->count=0; b->error=error; b->pose=pose; b->pose_context=pose_context;
    bool ok=plan(b,model,transform_matrix(root),RGB(1,1,1),&fallback,0);
    for (size_t i=0;ok&&i<b->count;++i) {
        ok=visitor(&b->placements[i],context);
        if (!ok) rejected(b,"Placement visitor rejected part",b->placements[i].part->name);
    }
    free(b);
    return ok;
}

bool atelier_visit(const Atelier *r,const char *name,Transform root,
                   AtelierVisitor visitor,void *context,char error[128]){
    return atelier_visit_pose(r,name,root,NULL,NULL,visitor,context,error);
}
static bool continuous_limb(Mesh *out,Vec3 a,Vec3 b,float ra,float rb,bool muscle){
    if(rb>ra){Vec3 p=a;a=b;b=p;float r=ra;ra=rb;rb=r;}
    float length=vlen(vsub(b,a));if(length<=fabsf(ra-rb)+1e-5f)return false;
    Vec3 axis=vmul(vsub(b,a),1/length);float ratio=fmaxf(.01f,rb/ra);
    LeafIndexedMesh limb={0};Mesh local={0};
    bool ok=indexed_limb(&limb,length/ra+1+ratio,ratio,muscle,14)&&indexed_to_mesh(&local,&limb);
    if(ok){
        Vec3 up=V3(0,1,0),cross=vcross(up,axis);float d=clampf(vdot(up,axis),-1,1);
        Quat rot=vlen(cross)<1e-5f?quat_axis(V3(1,0,0),d>0?0:LEAF_PI):quat_axis(vunit(cross),acosf(d));
        Transform t={vsub(a,vmul(axis,ra)),V3(ra,ra,ra),rot};
        mesh_append_pose(out,&local,t,RGB(1,1,1));ok=!out->failed;
    }
    indexed_free(&limb);mesh_free(&local);return ok;
}
static bool bake_placement(const AtelierPlacement *p, void *user) {
    Mesh *out=user, limb={0};
    const Mesh *source=p->mesh;
    if (!source) {
        float r0=p->part->radius, r1=p->part->radius_end;
        if(!continuous_limb(&limb,p->from,p->to,r0,r1,p->part->muscle)){
            /* If one ball contains the other, the containing ellipsoid is
               the only visible surface of the limb. */
            Vec3 center=r0>=r1?p->from:p->to;float radius=fmaxf(r0,r1);
            mesh_ellipsoid(&limb,center,V3(radius,radius,radius),0,14,10,RGB(1,1,1));
        }
        source=&limb;
    }
    const size_t max_vertices=1500000;
    if (source->failed || source->count>max_vertices-out->count) {
        mesh_free(&limb); return false;
    }
    Mat4 t=p->matrix;
    Vec3 a=V3(t.m[0],t.m[1],t.m[2]), b=V3(t.m[4],t.m[5],t.m[6]), c=V3(t.m[8],t.m[9],t.m[10]);
    /* Inverse transpose up to sign/scale, including nonuniform nested transforms. */
    Vec3 nx=vcross(b,c), ny=vcross(c,a), nz=vcross(a,b);
    size_t first=out->count;
    for (size_t i=0;i<source->count;i+=3) {
        Vertex v[3];
        for (int j=0;j<3;++j) {
            Vertex s=source->v[i+j];
            Vec3 n=s.normal, pos=point(t,s.position);
            if (!valid_vec(pos)) { mesh_free(&limb); return false; }
            v[j]=(Vertex){.position=pos,
                          .normal=vunit(vadd(vmul(nx,n.x),vadd(vmul(ny,n.y),vmul(nz,n.z)))),
                          .color=atelier_pigment(p->surface,s.position,multiply(s.color,p->tint))};
        }
        mesh_triangle(out,v[0],v[1],v[2]);
    }
    const AtelierSurface *s=p->surface;
    const LeafSurface runtime={.roughness=s->roughness,.metalness=s->metalness,
                               .emission=s->emission,.smooth=s->style==ATELIER_SMOOTH,
                               .specular=s->specular,.reflection=s->reflection,
                               .fuzz=s->fuzz,.translucency=s->translucency};
    mesh_surface_range(out,first,&runtime,false);
    mesh_free(&limb);
    return !out->failed;
}
bool atelier_bake_pose(Mesh *dst,const Atelier *registry,const char *name,Transform root,AtelierPoseFn pose,void *pose_context,char error[128]) {
    if (!dst) return false;
    Mesh built={0};
    if (!atelier_visit_pose(registry,name,root,pose,pose_context,bake_placement,&built,error)) {
        mesh_free(&built);
        return false;
    }
    mesh_free(dst); *dst=built;
    return true;
}
bool atelier_bake(Mesh *dst,const Atelier *registry,const char *name,Transform root,char error[128]){
    return atelier_bake_pose(dst,registry,name,root,NULL,NULL,error);
}
typedef struct {
    const AtelierRing *rings;
    int count;
    const AtelierSurface *surface;
} Loft;
static LEAF_SURFACE(loft_profile) {
    const Loft *loft=user;
    float s=clampf(v,0,1)*(loft->count-1);
    int i=(int)s;
    if (i>=loft->count-1) i=loft->count-2;
    float p=s-i,a=u*LEAF_TAU;
    const AtelierRing *r=&loft->rings[i], *q=&loft->rings[i+1];
    return V3(lerpf(r->center_x,q->center_x,p)+cosf(a)*lerpf(r->radius_x,q->radius_x,p),
              lerpf(r->y,q->y,p),
              lerpf(r->center_z,q->center_z,p)+sinf(a)*lerpf(r->radius_z,q->radius_z,p));
}
static LEAF_PAINT(loft_paint) {
    (void)normal; (void)u; (void)v;
    return atelier_pigment(((const Loft*)user)->surface,p,RGB(1,1,1));
}
bool atelier_loft(Mesh *out, const AtelierRing *profile, int count, int sides, int steps,
                  bool cap, const AtelierSurface *surface) {
    if (!out||!profile||count<2||count>32||sides<3||sides>128||steps<1||steps>8||
        (count-1)*steps>160) return false;
    for (int i=0;i<count;++i) {
        const AtelierRing *r=&profile[i];
        if (!isfinite(r->y)||!isfinite(r->center_x)||!isfinite(r->center_z)||
            !isfinite(r->radius_x)||!isfinite(r->radius_z)||r->radius_x<=0||r->radius_z<=0||
            (i&&r->y<=profile[i-1].y)) return false;
    }
    Mesh built={0};
    Loft loft={profile,count,surface};
    int rings=(count-1)*steps;
    if (!mesh_parametric(&built,loft_profile,loft_paint,&loft,sides,rings<2?2:rings)) {
        mesh_free(&built); return false;
    }
    if (cap) for (int end=0;end<=1;++end) {
        const AtelierRing *r=&profile[end?count-1:0];
        Vec3 normal=V3(0,end?1:-1,0), center=V3(r->center_x,r->y,r->center_z);
        Vertex mid={.position=center,.normal=normal,
                    .color=atelier_pigment(surface,center,RGB(1,1,1))};
        for (int k=0;k<sides;++k) {
            Vec3 p=loft_profile((float)k/sides,(float)end,&loft),
                 q=loft_profile((float)(k+1)/sides,(float)end,&loft);
            Vertex a={.position=p,.normal=normal,.color=atelier_pigment(surface,p,RGB(1,1,1))},
                   b={.position=q,.normal=normal,.color=atelier_pigment(surface,q,RGB(1,1,1))};
            if (end) mesh_triangle(&built,mid,b,a); else mesh_triangle(&built,mid,a,b);
        }
    }
    if (built.failed) { mesh_free(&built); return false; }
    mesh_free(out); *out=built;
    return true;
}

/* Authored reference prop: a taper-foot, column, collar and cup beneath a
   four-sided stone roof. The frame is a reusable nested model. Two recipes
   share the stonework; their opening contains either soot or a live flame. */
static Transform at(Vec3 p, Vec3 s) {
    return ATELIER_XFORM(p,((Quat){0,0,0,1}),s);
}
bool atelier_lantern(Mesh *out, bool lit) {
    if (!out) return false;
    static const AtelierRing pedestal[]={{0,.61f,.61f,0,0},{.055f,.60f,.60f,0,0},
        {.18f,.46f,.46f,0,0},{.245f,.37f,.37f,0,0},{.26f,.35f,.35f,0,0}};
    static const AtelierRing cup[]={{0,.29f,.29f,0,0},{.035f,.32f,.32f,0,0},
        {.12f,.42f,.42f,0,0},{.14f,.42f,.42f,0,0}};
    Mesh foot={0}, basin={0}, tube={0}, collar={0}, block={0}, roof={0}, drop={0};
    Atelier db={0};
    AtelierSurface gray=atelier_surface(ATELIER_MATTE), bronze=atelier_surface(ATELIER_GOLD),
                   paper=atelier_surface(ATELIER_PAPER), flame=atelier_surface(ATELIER_PAPER);
    gray.pigment=RGB(.58f,.55f,.51f); gray.pattern=ATELIER_GRAIN; gray.pattern_color=RGB(.32f,.29f,.28f);
    gray.pattern_scale=8; gray.pattern_amount=.30f; gray.seed=271;
    bronze.pigment=RGB(.89f,.71f,.36f); paper.pigment=RGB(.77f,.46f,.24f);
    flame.pattern=ATELIER_PLAIN; flame.emission=.9f; flame.style=ATELIER_SMOOTH;
    bool ok=atelier_loft(&foot,pedestal,5,24,2,true,NULL)&&
            atelier_loft(&basin,cup,4,24,2,true,NULL);
    mesh_tube(&tube,V3(0,0,0),V3(0,1,0),1,1,24,RGB(1,1,1));
    mesh_ring(&collar,V3(0,0,0),1,.18f,28,RGB(1,1,1));
    mesh_box(&block,V3(0,0,0),V3(1,1,1),0,RGB(1,1,1));
    mesh_roof(&roof,V3(0,0,0),1,1,.8f,0,RGB(1,1,1));
    mesh_ellipsoid(&drop,V3(0,0,0),V3(1,1,1),0,22,14,RGB(1,1,1));
    ok=ok&&atelier_mesh(&db,"foot",&foot)&&atelier_mesh(&db,"cup",&basin)&&
        atelier_mesh(&db,"tube",&tube)&&atelier_mesh(&db,"collar",&collar)&&
        atelier_mesh(&db,"box",&block)&&atelier_mesh(&db,"roof",&roof)&&atelier_mesh(&db,"drop",&drop)&&
        atelier_material(&db,"stone",gray)&&atelier_material(&db,"bronze",bronze)&&
        atelier_material(&db,"paper",paper)&&atelier_material(&db,"flame",flame);
    AtelierPart chamber[]={
        {ATELIER_PART("chamber",ATELIER_JOINT,NULL,ATELIER_IDENTITY)},
        {ATELIER_PART("upright-nw",ATELIER_MESH,"chamber",at(V3(-.27f,0,-.27f),V3(.042f,.25f,.042f))),.asset="box"},
        {ATELIER_PART("upright-ne",ATELIER_MESH,"chamber",at(V3(.27f,0,-.27f),V3(.042f,.25f,.042f))),.asset="box"},
        {ATELIER_PART("upright-sw",ATELIER_MESH,"chamber",at(V3(-.27f,0,.27f),V3(.042f,.25f,.042f))),.asset="box"},
        {ATELIER_PART("upright-se",ATELIER_MESH,"chamber",at(V3(.27f,0,.27f),V3(.042f,.25f,.042f))),.asset="box"},
        {.name="lamp",.kind=ATELIER_MESH,.parent="chamber",
         .transform=at(V3(0,-.02f,0),lit?V3(.16f,.22f,.16f):V3(.23f,.18f,.23f)),
         .asset=lit?"drop":"box",.surface=lit?"flame":"paper",
         .tint=lit?RGB(1,.72f,.30f):RGB(.28f,.27f,.33f)}
    };
    const AtelierModel housing={"window","stone",chamber,sizeof chamber/sizeof *chamber};
    AtelierPart parts[]={
        {ATELIER_PART("plinth",ATELIER_MESH,NULL,ATELIER_IDENTITY),.asset="foot"},
        {ATELIER_PART("post",ATELIER_MESH,NULL,at(V3(0,.25f,0),V3(.17f,1.02f,.17f))),.asset="tube"},
        {ATELIER_PART("collar",ATELIER_MESH,NULL,at(V3(0,.94f,0),V3(.19f,.24f,.19f))),.asset="collar"},
        {ATELIER_PART("cup",ATELIER_MESH,NULL,at(V3(0,1.24f,0),V3(1,1,1))),.asset="cup"},
        {ATELIER_PART("housing",ATELIER_INSTANCE,NULL,at(V3(0,1.60f,0),V3(1,1,1))),.asset="window"},
        {.name="roof",.kind=ATELIER_MESH,.transform=at(V3(0,1.84f,0),V3(.47f,.42f,.47f)),
         .asset="roof",.tint=RGB(.48f,.37f,.49f)},
        {ATELIER_PART("jewel",ATELIER_MESH,"roof",at(V3(0,.35f,0),V3(.07f,.085f,.07f))),
         .asset="drop",.surface="bronze"}
    };
    const AtelierModel lantern={"shrine-lantern","stone",parts,sizeof parts/sizeof *parts};
    ok=ok&&atelier_model(&db,&housing)&&atelier_model(&db,&lantern)&&
       atelier_bake(out,&db,"shrine-lantern",ATELIER_IDENTITY,NULL);
    mesh_free(&drop);mesh_free(&roof);mesh_free(&block);mesh_free(&collar);
    mesh_free(&tube);mesh_free(&basin);mesh_free(&foot);
    return ok;
}
