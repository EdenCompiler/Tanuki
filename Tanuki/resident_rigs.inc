/* r2 culture and animal rigs. Use the same +Z model convention and preserve
   actual contact feet; citizen clothes and implements are geometry, not tint. */
typedef struct { Vec3 p,x,y,z; int detail; } ResidentJoint;
typedef struct { Color fur,coat,accent,hair,iris,boot; unsigned style,clothes,item,hat; } ResidentLook;
static Vec3 res_vector(ResidentJoint a,Vec3 p) {
    return vadd(vadd(vmul(a.x,p.x),vmul(a.y,p.y)),vmul(a.z,p.z));
}
static Vec3 res_point(ResidentJoint a,Vec3 p) { return vadd(a.p,res_vector(a,p)); }
static Vec3 res_rotate(Vec3 p, Vec3 a) {
    float x=cosf(a.x),sx=sinf(a.x),z=cosf(a.z),sz=sinf(a.z);
    p=rotate_y(V3(p.x,p.y*x-p.z*sx,p.y*sx+p.z*x),a.y);
    return V3(p.x*z-p.y*sz,p.x*sz+p.y*z,p.z);
}
static ResidentJoint res_node(ResidentJoint a,Vec3 p,Vec3 turn) {
    return (ResidentJoint){res_point(a,p),res_vector(a,res_rotate(V3(1,0,0),turn)),
           res_vector(a,res_rotate(V3(0,1,0),turn)),res_vector(a,res_rotate(V3(0,0,1),turn)),a.detail};
}
static void res_transform(Mesh *m,size_t n,ResidentJoint j) {
    for (;n<m->count;++n) {
        m->v[n].position=res_point(j,m->v[n].position);
        m->v[n].normal=vunit(res_vector(j,m->v[n].normal));
    }
}
static void res_egg(Mesh *m,ResidentJoint j,Vec3 p,Vec3 scale,Color c) {
    size_t n=m->count;
    mesh_ellipsoid(m,p,scale,0,(int[]){6,9,12}[j.detail],(int[]){4,5,7}[j.detail],c);
    res_transform(m,n,j);
}
static void res_box(Mesh *m,ResidentJoint j,Vec3 p,Vec3 size,Color c) {
    size_t n=m->count;
    mesh_box(m,p,size,0,c);
    res_transform(m,n,j);
}
static void res_bone(Mesh *m,ResidentJoint j,Vec3 a,Vec3 b,float ra,float rb,Color c) {
    size_t n=m->count;
    mesh_tube(m,a,b,ra,rb,(int[]){5,7,9}[j.detail],c);
    res_transform(m,n,j);
}
/* The original Lisp limb profile is a loft, not a tapered cylinder.
   Seven rings provide a round shoulder, muscle belly and soft joint. */
static void res_muscle(Mesh *m,ResidentJoint j,Vec3 a,Vec3 b,float ra,float rb,Color c) {
    const float u[]={-.18f,-.04f,.16f,.43f,.72f,.98f,1.13f};
    const float profile[]={.26f,.89f,1.05f,1.02f,.95f,.88f,.24f};
    Vec3 axis=vsub(b,a),p[7];
    float radius[7];
    for(int k=0;k<7;++k) {
        p[k]=vadd(a,vmul(axis,u[k]));
        radius[k]=profile[k]*lerpf(ra,rb,clampf(u[k],0,1));
    }
    size_t start=m->count;
    mesh_sweep(m,p,radius,7,(int[]){6,9,12}[j.detail],c);
    res_transform(m,start,j);
}
static void res_ring(Mesh *m,ResidentJoint j,float r,float width,float depth,Color c) {
    size_t n=m->count;
    mesh_ring(m,V3(0,0,0),r,width,(int[]){9,15,23}[j.detail],c);
    j.z=vmul(j.z,depth);
    res_transform(m,n,j);
}
static Color res_cloth_paint(Vec3 p,Vec3 n,float u,float v,void *user) {
    (void)p;
    Color c=*(Color *)user;
    return shade(c,.86f+.12f*sinf(LEAF_TAU*u*7+.4f*v)+.06f*n.z);
}
static void res_cloth(Mesh *m,ResidentJoint j,Vec3 size,Color c,bool skirt) {
    if(!skirt&&j.detail==2){
        const Mesh *asset=game_sculpt_mesh(SC_CLOTH_BODY,true);
        if(asset){
            size_t first=m->count;
            mesh_append_pose(m,asset,(Transform){V3(0,0,0),size,{0,0,0,1}},c);
            res_transform(m,first,j);
            mesh_surface_range(m,first,leaf_surface_preset("cloth"),true);
            return;
        }
    }
    const float widths[]={.03f,.72f,.87f,1,.91f,.51f,.03f};
    const float skirt_widths[]={.03f,1.f,.98f,.86f,.73f,.60f,.03f};
    Vec3 spine[7], radius[7];
    for(int i=0;i<7;++i) {
        float k=i/6.f,w=skirt?skirt_widths[i]:widths[i];
        spine[i]=V3(0,(2*k-1)*size.y,.027f*sinf(k*LEAF_PI));
        radius[i]=V3(size.x*w,size.z*w,0);
    }
    size_t n=m->count;
    mesh_sweep_painted(m,spine,radius,7,(int[]){8,12,18}[j.detail],res_cloth_paint,&c);
    res_transform(m,n,j);
    mesh_surface_range(m,n,leaf_surface_preset("cloth"),false);
}
static unsigned res_index(uint32_t seed,unsigned stream,unsigned count) {
    return leaf_hash(seed+stream*0x9e3779b9u)%count;
}

static ResidentLook res_look(const Creature *c) {
    static const Color tones[]={{.90f,.73f,.57f,1},{.73f,.51f,.31f,1},{.64f,.43f,.30f,1},
                                {.44f,.26f,.16f,1},{.82f,.63f,.44f,1}};
    static const Color hairs[]={{.22f,.12f,.08f,1},{.24f,.21f,.23f,1},{.43f,.25f,.12f,1},
                                {.18f,.14f,.17f,1},{.56f,.50f,.45f,1}};
    Biome theme=c->town>=0&&c->town<TOWN_COUNT ? town_defs[c->town].biome : MEADOW;
    uint32_t seed=c->seed;
    bool human=c->species==HUMAN;
    unsigned shift=res_index(seed,3,5);
    float variation=.91f+.042f*c->appearance;
    /* roof-tint, frontier-data.lisp: regional color continuity follows
       the same architecture palette rather than arbitrary town indexes. */
    Color base=theme==ORCHARD?RGB(.52f,.25f,.37f):
        theme==STEPPE?RGB(.70f,.31f,.17f):theme==SNOW?RGB(.67f,.80f,.87f):RGB(.19f,.37f,.36f);
    if(c->job==JOB_GATE) base=shade(base,.77f);
    else if(c->job==JOB_GARDEN) base=color_mix(base,RGB(.35f,.44f,.25f),.24f);
    Color fur=human?tones[res_index(seed,2,5)]:hide(c->species);
    if(c->species==TANUKI) fur=RGB(.56f,.40f,.28f);
    if(c->species==FOX) fur=RGB(.83f,.45f,.19f);
    if(c->species==HARE) fur=RGB(.87f,.80f,.68f);
    if(c->species==SERPENT) fur=RGB(.44f,.65f,.31f);
    unsigned item = c->job==JOB_GARDEN ? 1 : c->job==JOB_MARKET ? 2 :
                    c->job==JOB_HALL ? 3 : c->job==JOB_GATE ? 4 :
                    c->job==JOB_WORKSHOP ? 5 : res_index(seed,9,4);
    return (ResidentLook){
        .fur=shade(fur,human?1:variation),.coat=shade(base,variation),
        .accent=theme==SNOW?RGB(.60f,.77f,.78f):RGB(.88f,.64f,.38f),
        .hair=hairs[shift],.iris=shift==2?RGB(.31f,.45f,.30f):RGB(.13f,.095f,.075f),
        .boot=RGB(.24f,.16f,.12f),.style=res_index(seed,11,5),.clothes=res_index(seed,12,4),
        .item=item,.hat=theme==SNOW?2:theme==STEPPE?1:res_index(seed,3,7)==2?3:0
    };
}

static void res_basket(Mesh *m,ResidentJoint a,float s,Color c) {
    res_bone(m,a,V3(0,-.15f*s,0),V3(0,0,0),.125f*s,.17f*s,shade(c,.83f));
    for(int i=0;i<4;++i)
        res_ring(m,res_node(a,V3(0,-.12f*s+.039f*s*i,0),V3(0,0,0)),(.14f+.012f*i)*s,.011f*s,1,c);
    Vec3 points[11];float widths[11];
    for(int i=0;i<11;++i) {
        float n=i*LEAF_PI/10;
        points[i]=res_point(a,V3(.16f*cosf(n)*s,.15f*sinf(n)*s,0));
        widths[i]=vlen(a.x)*s*.016f;
    }
    mesh_sweep(m,points,widths,11,7,c);
}
static void res_cap(Mesh *m,ResidentJoint a,ResidentLook f,bool human) {
    float h=human?.22f:.35f;
    if(f.hat==1) {
        float r=human?.41f:.48f;
        res_bone(m,a,V3(0,h,0),V3(0,h+.05f,0),r,r*.91f,RGB(.65f,.49f,.30f));
        res_bone(m,a,V3(0,h+.05f,0),V3(0,h+.28f,0),r*.91f,.07f,RGB(.79f,.61f,.36f));
        for(int i=0;i<4;++i)
            res_ring(m,res_node(a,V3(0,h+.06f+i*.043f,0),V3(0,0,0)),r*(.9f-i*.17f),.011f,1,
                     RGB(.72f,.54f,.32f));
    } else if(f.hat==2) {
        res_egg(m,a,V3(0,h,0),V3(.22f,.15f,.19f),f.coat);
        res_ring(m,res_node(a,V3(0,h-.035f,0),V3(0,0,0)),.219f,.045f,.88f,f.accent);
        res_egg(m,a,V3(0,h+.15f,0),V3(.056f,.06f,.053f),f.accent);
    } else if(f.hat==3) {
        res_ring(m,res_node(a,V3(0,h-.025f,0),V3(0,0,0)),human?.196f:.30f,.025f,.84f,f.accent);
    }
}

static float res_head_sdf(Vec3 p,void *user) {
    (void)user;
    float d=sdf_ellipsoid(p,V3(0,.025f,-.01f),V3(.184f,.222f,.174f));
    d=sdf_smooth_union(d,sdf_ellipsoid(p,V3(0,-.115f,.022f),V3(.148f,.13f,.142f)),.028f);
    d=sdf_smooth_union(d,sdf_ellipsoid(p,V3(0,-.171f,.047f),V3(.096f,.065f,.101f)),.028f);
    d=sdf_smooth_union(d,sdf_ellipsoid(p,V3(0,.009f,.167f),V3(.032f,.065f,.044f)),.028f);
    d=sdf_smooth_union(d,sdf_ellipsoid(p,V3(0,-.040f,.184f),V3(.046f,.042f,.052f)),.028f);
    for(int i=-1;i<=1;i+=2) {
        d=sdf_smooth_union(d,sdf_ellipsoid(p,V3(.182f*i,-.018f,-.018f),V3(.044f,.078f,.045f)),.028f);
        d=sdf_subtract(d,sdf_ellipsoid(p,V3(.079f*i,.027f,.165f),V3(.060f,.034f,.040f)),.009f);
    }
    return d;
}
static Color res_human_paint(Vec3 p,Vec3 n,float u,float v,void *user) {
    (void)n;(void)u;(void)v;(void)user;
    float cheek=expf(-powf((fabsf(p.x)-.105f)/.07f,2)-powf((p.y+.065f)/.045f,2));
    return color_mix(RGB(1,.98f,.95f),RGB(.90f,.76f,.70f),
        cheek*smoothstep(.09f,.16f,p.z));
}
static void res_human_head(Mesh *m,ResidentJoint a,ResidentLook f,float t,float voice,uint32_t seed,float eye_blink) {
    static Mesh bases[3];
    static bool ready[3];
    Mesh *base=&bases[a.detail];
    if(!ready[a.detail]) {
        ready[a.detail]=true;
        mesh_isosurface(base,res_head_sdf,res_human_paint,NULL,(Bounds){V3(-.28f,-.30f,-.24f),V3(.28f,.31f,.30f)},(int[]){9,14,20}[a.detail]);
    }
    const Mesh *head_asset=a.detail==2?game_sculpt_mesh(SC_HUMAN_HEAD,true):NULL;
    if(!head_asset)head_asset=base;
    for(size_t i=0;i+2<head_asset->count;i+=3) {
        Vertex v[3];
        for(int k=0;k<3;++k) {
            v[k]=head_asset->v[i+k];
            if(a.detail==2&&head_asset!=base)v[k].color=res_human_paint(v[k].position,v[k].normal,0,0,NULL);
            v[k].position=res_point(a,v[k].position);
            v[k].normal=vunit(res_vector(a,v[k].normal));
            v[k].color=RGB(f.fur.r*v[k].color.r,f.fur.g*v[k].color.g,f.fur.b*v[k].color.b);
        }
        mesh_triangle(m,v[0],v[1],v[2]);
    }
    bool longhair=f.style==2||f.style==4;
    res_egg(m,a,V3(0,.055f,-.077f),V3(.193f,longhair?.255f:.175f,.127f),f.hair);
    res_egg(m,a,V3(0,.18f,-.015f),V3(.188f,f.style==0?.085f:.112f,.158f),f.hair);
    if(f.style>0)
        res_egg(m,res_node(a,V3(-.066f,.123f,.127f),V3(.10f,0,-.5f)),V3(0,0,0),V3(.11f,.07f,.043f),f.hair);
    if(f.style==3)
        res_egg(m,a,V3(0,.221f,-.15f),V3(.106f,.085f,.083f),f.hair);
    if(longhair)
        for(int sign=-1;sign<=1;sign+=2) {
            Vec3 top=V3(sign*.16f,.105f,-.045f),b=V3(sign*.16f,-.103f,-.07f),end=V3(sign*.12f,-.20f,-.085f);
            res_muscle(m,a,top,b,.050f,.046f,f.hair);
            res_muscle(m,a,b,end,.046f,.011f,f.hair);
            if(f.style==4)
                for(int k=0;k<4;++k)
                    res_egg(m,a,V3(sign*.135f,-.19f-k*.04f,-.07f),V3(.034f,.046f,.033f),f.hair);
        }
    float blink=1-.86f*eye_blink;
    for(int sign=-1;sign<=1;sign+=2) {
        res_egg(m,a,V3(sign*.080f,.025f,.164f),V3(.038f,.026f*blink,.019f),RGB(.95f,.95f,.88f));
        res_egg(m,a,V3(sign*.076f,.022f,.180f),V3(.017f,.020f*blink,.011f),f.iris);
        res_egg(m,a,V3(sign*.080f,.072f,.165f),V3(.038f,.011f,.012f),f.hair);
        if(res_index(seed,13,4)==0)
            res_ring(m,res_node(a,V3(sign*.080f,.026f,.193f),V3(LEAF_PI/2,0,0)),
                     .048f,.005f,1.03f,RGB(.38f,.31f,.23f));
    }
    if(res_index(seed,13,4)==0)
        res_box(m,a,V3(0,.026f,.203f),V3(.036f,.004f,.006f),RGB(.38f,.31f,.23f));
    if(res_index(seed,14,6)==0)
        res_egg(m,a,V3(0,-.126f,.101f),V3(.105f,.082f,.042f),f.hair);
    res_egg(m,a,V3(0,-.105f,.148f),V3(.053f,.014f+.019f*voice,.019f),RGB(.51f,.26f,.23f));
    res_cap(m,a,f,true);
}

/* Small reusable organic-hand sculpt. Palm, wrist and all five digits
   share one implicit surface, as in the Lisp resident-avatar meshes. */
static float res_hand_sdf(Vec3 p,void *user) {
    float grip=*(float *)user;
    float d=sdf_ellipsoid(p,V3(0,-.20f,.02f),V3(.36f,.40f,.19f));
    d=sdf_smooth_union(d,sdf_capsule(p,V3(0,.12f,0),V3(0,-.06f,0),.17f),.07f);
    const float tips[]={-.80f,-.94f,-.91f,-.78f};
    for(int i=0;i<4;++i) {
        float x=(i-1.5f)*.182f;
        Vec3 a=V3(x,-.36f,.025f);
        Vec3 b=V3(x*1.025f,tips[i]+.13f+.09f*grip,.05f+.13f*grip);
        Vec3 c=V3(x*1.04f,tips[i]+.23f*grip,.08f+.30f*grip);
        d=sdf_smooth_union(d,sdf_capsule(p,a,b,.103f),.045f);
        d=sdf_smooth_union(d,sdf_capsule(p,b,c,.072f),.036f);
    }
    d=sdf_smooth_union(d,sdf_capsule(p,V3(-.27f,-.12f,.03f),V3(-.43f,-.35f,.10f),.112f),.055f);
    return sdf_smooth_union(d,sdf_capsule(p,V3(-.43f,-.35f,.10f),V3(-.48f,-.51f,.15f),.086f),.035f);
}
static void res_hands(Mesh *m,ResidentJoint wrist,Color fur,bool human,float grip,int side) {
    static Mesh hands[3][2];
    static bool attempted[3][2];
    const int pose=grip>.45f;
    if(!attempted[wrist.detail][pose]) {
        attempted[wrist.detail][pose]=true;
        float curl=pose?1.f:0.f;
        mesh_isosurface(&hands[wrist.detail][pose],res_hand_sdf,NULL,&curl,
           (Bounds){V3(-.65f,-1.12f,-.30f),V3(.55f,.35f,.58f)},(int[]){8,12,16}[wrist.detail]);
    }
    Vec3 scale=human?V3(.13f,.13f,.13f):V3(.17f,.145f,.20f);
    /* Mirror the same hand for the opposite arm, correcting winding. */
    scale.x*=side;
    const Mesh *src=human&&wrist.detail==2&&!pose?game_sculpt_mesh(SC_HUMAN_HAND_L,true):NULL;
    if(!src)src=&hands[wrist.detail][pose];
    for(size_t i=0;i+2<src->count;i+=3) {
        Vertex v[3];
        for(int k=0;k<3;++k) {
            v[k]=src->v[i+k];
            Vec3 p=v[k].position,n=v[k].normal;
            v[k].position=res_point(wrist,V3(p.x*scale.x,p.y*scale.y,p.z*scale.z));
            v[k].normal=vunit(res_vector(wrist,V3(n.x/scale.x,n.y/scale.y,n.z/scale.z)));
            v[k].color=shade(fur,.94f+.06f*smoothstep(-1,.2f,p.y));
        }
        mesh_triangle(m,v[0],v[side>0?1:2],v[side>0?2:1]);
    }
}
static Vec3 res_foot(float cycle,float phase,float stride,float lift,float speed) {
    return leaf_stride_target(cycle+phase,.62f,stride*.5f,lift,speed);
}

/* Smooth resident-specific skull for rounded species. The tanuki warp
   and hare muzzle come directly from the Lisp sculpts, not cheek balls. */
static float res_round_avatar_sdf(Vec3 p,void *user) {
    Species s=*(Species *)user;
    if(s==TANUKI) {
        float x=p.x/1.22f,y=p.y/1.24f,z=p.z/1.24f;
        float cheek=1+.085f*expf(-powf((y+.075f)/.135f,2));
        float muzzle=.087f*expf(-powf(x/.155f,2)-powf((y+.069f)/.105f,2))*
            smoothstep(.045f,.25f,z);
        return sdf_ellipsoid(V3(x/cheek,y,z-muzzle),V3(0,0,0),V3(.307f,.253f,.263f));
    }
    return sdf_smooth_union(sdf_ellipsoid(p,V3(0,0,0),V3(.33f,.34f,.29f)),
       sdf_ellipsoid(p,V3(0,-.095f,.17f),V3(.23f,.17f,.20f)),.075f);
}
static float res_round_depth(Species s,float x,float y) {
    float lo=.03f,hi=.52f;
    for(int i=0;i<12;++i) {
        float z=(lo+hi)*.5f;
        if(res_round_avatar_sdf(V3(x,y,z),&s)<0) lo=z; else hi=z;
    }
    return (lo+hi)*.5f;
}
static Color res_round_paint(Vec3 p,Vec3 n,float u,float v,void *user) {
    (void)n;(void)u;(void)v;
    Species s=*(Species *)user;
    float cheek=smoothstep(.09f,.33f,p.z)*(1-smoothstep(-.03f,.14f,p.y));
    float mask=0;
    if(s==TANUKI) {
        float x=fabsf(p.x)/1.22f,y=p.y/1.24f;
        float oval=powf((x-.148f)/.113f,2)+powf((y-.042f-.22f*(x-.15f))/.112f,2);
        mask=(1-smoothstep(.78f,1.22f,oval))*smoothstep(.045f,.148f,p.z);
    }
    return RGB(cheek,mask,0);
}
static void res_round_avatar(Mesh *m,ResidentJoint a,Species s,Color fur,float scale) {
    static Mesh heads[3][2];static bool ready[3][2];
    int id=s==TANUKI?0:1;
    if(!ready[a.detail][id]) {
        ready[a.detail][id]=true;
        mesh_isosurface(&heads[a.detail][id],res_round_avatar_sdf,res_round_paint,&s,
          (Bounds){V3(-.44f,-.41f,-.38f),V3(.44f,.41f,.49f)},(int[]){9,14,20}[a.detail]);
    }
    Mesh *src=&heads[a.detail][id];
    for(size_t i=0;i+2<src->count;i+=3) {
        Vertex v[3];
        for(int k=0;k<3;++k) {
            v[k]=src->v[i+k];
            v[k].position=res_point(a,vmul(v[k].position,scale));
            v[k].normal=vunit(res_vector(a,v[k].normal));
            v[k].color=color_mix(color_mix(fur,cream,v[k].color.r),shade(fur,.39f),v[k].color.g);
        }
        mesh_triangle(m,v[0],v[1],v[2]);
    }
}
static void res_animal_head(Mesh *m,ResidentJoint a,Species s,ResidentLook f,float t,float voice,bool quad,float eye_blink) {
    float scale=quad?.83f:1;
    bool hare=s==HARE, fox=s==FOX||s==WOLF, deer=s==DEER;
    size_t n=m->count;
    if(fox||deer||s==OTTER) {
        int k=s==FOX?0:s==WOLF?1:deer?2:3;
        if(resident_face_detail(m,k,(ModelRoot){V3(0,0,0),0,scale},f.fur,a.detail))
            res_transform(m,n,a);
        else res_egg(m,a,V3(0,0,0),vmul(V3(.35f,.30f,.31f),scale),f.fur);
    } else if(s==TANUKI||hare) {
        res_round_avatar(m,a,s,f.fur,scale);
    } else {
        res_egg(m,a,V3(0,0,0),vmul(V3(.35f,.30f,.31f),scale),f.fur);
    }
    float blink=1-.90f*eye_blink;
    for(int sign=-1;sign<=1;sign+=2) {
        if(fox||hare||deer) {
            float h=hare?.54f:deer?.27f:.23f;
            ResidentJoint ear=res_node(a,V3(sign*.235f,.225f,-.041f),
                                      V3(.11f*sinf(t*4.1f),0,-sign*(deer?.38f:.17f)));
            res_egg(m,ear,V3(0,h*.41f,0),V3(hare?.078f:.112f,h*.64f,.066f),f.fur);
            res_egg(m,ear,V3(0,h*.42f,.049f),V3(hare?.045f:.062f,h*.50f,.022f),shade(f.fur,1.45f));
        } else {
            res_egg(m,a,V3(sign*.244f,.218f,-.05f),V3(.125f,.13f,.085f),f.fur);
            res_egg(m,a,V3(sign*.244f,.227f,.018f),V3(.079f,.088f,.024f),shade(f.fur,.66f));
        }
        float ex=sign*(quad?.135f:.15f), ey=.073f;
        float ez=fox||s==OTTER||deer?
          scale*resident_face_depth(s==FOX?0:s==WOLF?1:deer?2:3,ex/scale,ey/scale)-.004f:
          (s==TANUKI||hare)?scale*res_round_depth(s,ex/scale,ey/scale)-.003f:scale*.289f;
        res_egg(m,a,V3(ex,ey,ez),V3(.045f,.052f*blink,.021f),f.iris);
        if(blink>.5f)
            res_egg(m,a,V3(ex-.010f,.093f,ez+.020f),V3(.010f,.011f,.006f),RGB(.99f,.94f,.82f));
        if(deer) {
            Vec3 top=V3(sign*.23f,.55f,-.082f);
            res_bone(m,a,V3(sign*.095f,.17f,-.02f),top,.030f,.014f,RGB(.70f,.59f,.43f));
            res_bone(m,a,V3(sign*.164f,.34f,-.04f),V3(sign*.068f,.426f,.08f),.025f,.008f,RGB(.70f,.59f,.43f));
        }
    }
    float nz=(fox||deer||s==OTTER)?scale*resident_face_depth(s==FOX?0:s==WOLF?1:deer?2:3,0,-.07f):
      (s==TANUKI||hare)?scale*res_round_depth(s,0,-.07f):scale*.416f;
    res_egg(m,a,V3(0,-.07f,nz),V3(.046f,.034f,.022f),RGB(.13f,.08f,.07f));
    if(voice>0)
        res_egg(m,a,V3(0,-.145f,nz-.053f),V3(.069f,.010f+.021f*voice,.021f),RGB(.21f,.10f,.085f));
    res_cap(m,a,f,false);
}
static void res_cape(Mesh *m,ResidentJoint a,Color c,float t,bool human) {
    float w=human?.27f:.37f, h=human?.78f:.59f;
    for(int i=0;i<9;++i) {
        float v0=i/9.f,v1=(i+1)/9.f,x0=w*(v0*2-1),x1=w*(v1*2-1);
        Vec3 p=res_point(a,V3(x0*.62f,0,-.119f)),q=res_point(a,V3(x1*.62f,0,-.119f));
        Vec3 z=res_point(a,V3(x0,-h,-.28f+.05f*sinf(t*3+i*.76f)));
        Vec3 y=res_point(a,V3(x1,-h,-.28f+.05f*sinf(t*3+(i+1)*.76f)));
        Color paint=shade(c,.76f+.13f*sinf(i*2.3f));
        mesh_flat(m,p,z,y,paint);mesh_flat(m,p,y,q,paint);
        mesh_flat(m,y,z,p,paint);mesh_flat(m,q,y,p,paint);
    }
}
static void res_props(Mesh *m,ResidentJoint torso,ResidentJoint wrist,
                      ResidentLook f,int side,bool human) {
    switch(f.item) {
    case 1:
        if(side>0) res_basket(m,res_node(wrist,V3(0,-.15f,.07f),V3(0,0,0)),human?.84f:1.12f,f.accent);
        break;
    case 2:
        if(side>0) {
            res_egg(m,torso,V3(human?.29f:.36f,-.03f,-.16f),
                    V3(.17f,.23f,.15f),RGB(.59f,.39f,.23f));
            res_bone(m,torso,V3(-.20f,human?.69f:.36f,.21f),
                    V3(.26f,-.06f,.25f),.025f,.025f,wood);
        }
        break;
    case 3:
        if(side>0) {
            res_box(m,wrist,V3(.02f,-.09f,.065f),V3(.111f,.137f,.037f),wood);
            res_box(m,wrist,V3(.019f,-.086f,.095f),V3(.099f,.125f,.015f),cream);
            res_box(m,wrist,V3(.021f,-.086f,.112f),V3(.104f,.133f,.009f),f.accent);
        }
        break;
    case 4:
        if(side<0) {
            res_bone(m,wrist,V3(0,-.51f,.047f),V3(.013f,.63f,.068f),.027f,.037f,wood);
            res_egg(m,wrist,V3(.013f,.635f,.068f),V3(.048f,.057f,.043f),shade(wood,1.3f));
        }
        break;
    case 5:
        if(side>0) {
            res_box(m,torso,V3(0,-.08f,human?.224f:.347f),V3(.142f,.24f,.024f),f.accent);
            res_box(m,torso,V3(0,-.20f,human?.251f:.373f),V3(.097f,.064f,.016f),shade(f.accent,.73f));
        }
        break;
    }
}
static void res_biped(Mesh *m,ResidentJoint body,const Creature *c,ResidentLook f,float t,
                      ResidentPose pose) {
    bool human=c->species==HUMAN;
    float speed=pose.move;
    float cycle=c->phase/LEAF_TAU;
    float step=sinf(c->phase)*speed,bob=pose.bob,voice=pose.voice;
    float height=human?.83f:.72f;
    ResidentJoint hips=res_node(body,V3(0,height+bob,0),
                                V3(pose.lean+(human?0:.028f*sinf(t*2.5f)),human?0:.11f*step,human?0:.064f*step));
    if(human) {
        res_cloth(m,res_node(hips,V3(0,.39f,0),V3(0,0,0)),V3(.31f,.48f,.27f),f.coat,false);
        res_cloth(m,res_node(hips,V3(0,f.clothes==1?-.27f:-.08f,0),V3(0,0,.04f*sinf(t*3.2f+.6f))),
                  V3(.32f,f.clothes==1?.38f:.26f,.30f),f.coat,true);
        if(f.clothes==2) res_egg(m,hips,V3(0,.36f,.075f),V3(.25f,.34f,.16f),f.accent);
        res_ring(m,res_node(hips,V3(0,.10f,0),V3(0,0,0)),.29f,.031f,.78f,wood);
        res_box(m,hips,V3(0,.10f,.23f),V3(.063f,.042f,.025f),gold);
        res_bone(m,hips,V3(0,.70f,0),V3(0,.94f,0),.085f,.080f,f.fur);
        for(int i=-1;i<=1;i+=2)
            res_egg(m,res_node(hips,V3(i*.085f,.74f,.14f),V3(0,0,-i*.45f)),
                    V3(0,0,0),V3(.065f,.16f,.06f),cream);
        if(f.hat==2)
            res_ring(m,res_node(hips,V3(0,.75f,0),V3(0,0,0)),.159f,.044f,1,f.accent);
    } else {
        res_cloth(m,hips,V3(.46f,f.clothes==1?.51f:.58f,.44f),f.coat,true);
        if(f.clothes==2) res_egg(m,hips,V3(0,.06f,.13f),V3(.39f,.42f,.22f),f.accent);
        res_ring(m,res_node(hips,V3(0,-.09f,0),V3(0,0,0)),.415f,.052f,.80f,f.accent);
        res_egg(m,hips,V3(0,.43f,.025f),V3(.21f,.24f,.22f),f.fur);
        if(c->species!=HARE)
            res_egg(m,res_node(body,V3(0,.48f,-.50f),V3(.60f,pose.tail,0)),
                    V3(0,0,0),V3(c->species==FOX?.22f:.13f,.38f,.32f),f.fur);
        else
            res_egg(m,body,V3(0,.48f,-.49f),V3(.135f,.16f,.17f),cream);
    }
    if(f.clothes==3) res_cape(m,res_node(hips,V3(0,human?.72f:.36f,-.03f),V3(0,0,0)),f.accent,t,human);
    ResidentJoint head_joint=res_node(hips,V3(0,human?1.f:.60f,human?.025f:.06f),
                                    V3(pose.head_pitch,pose.head_yaw,pose.head_roll));
    if(human) res_human_head(m,head_joint,f,t,voice,c->seed,pose.blink);
    else res_animal_head(m,head_joint,c->species,f,t,voice,false,pose.blink);
    for(int i=-1;i<=1;i+=2) {
        float width=human?.13f:.23f, leg=human?.40f:.24f;
        Vec3 g=res_foot(cycle,i<0?.5f:0,human?.24f:.25f,human?.105f:.125f,speed);
        Vec3 foot=V3(i*width,(human?.10f:.115f)+g.y,g.z);
        Vec3 hip=human?V3(i*width,height+bob,0):V3(i*width,.40f+bob,0);
        LeafTwoBone solution=leaf_solve_two_bone(hip,foot,vadd(hip,V3(0,0,1)),leg,leg);
        Vec3 knee=solution.knee;foot=solution.ankle;
        res_muscle(m,body,hip,knee,human?.115f:.13f,.096f,human?RGB(.24f,.28f,.31f):f.coat);
        res_muscle(m,body,knee,foot,.092f,.075f,human?f.boot:f.fur);
        res_egg(m,body,vadd(foot,V3(0,human?-.018f:-.04f,.05f)),
                V3(human?.15f:.14f,human?.090f:.08f,.19f),human?f.boot:f.fur);
        float gesture=i>0?pose.gesture_l:pose.gesture_r;
        ResidentJoint shoulder=res_node(hips,V3(i*(human?.285f:.37f),human?.66f:.28f,.015f),
                                       V3(-i*.63f*step-(i>0?.65f:.85f)*gesture,0,
                                           i*((human?.12f:.48f)+.92f*gesture)));
        Vec3 elbow_point=V3(0,human?-.30f:-.255f,.025f);
        ResidentJoint elbow=res_node(shoulder,elbow_point,V3(-.13f-.22f*fmaxf(0,i*step)-.75f*gesture,0,.10f*i));
        Vec3 wrist_point=V3(0,human?-.24f:-.20f,.02f);
        ResidentJoint wrist=res_node(elbow,wrist_point,V3(0,0,0));
        res_muscle(m,shoulder,V3(0,0,0),elbow_point,human?.10f:.14f,human?.085f:.105f,f.coat);
        res_muscle(m,elbow,V3(0,0,0),wrist_point,human?.085f:.105f,human?.053f:.070f,
                 human?f.coat:f.accent);
        res_hands(m,wrist,f.fur,human,f.item>0?.8f:gesture,i);
        res_props(m,hips,wrist,f,i,human);
    }
}

static Color res_scale_paint(Vec3 p,Vec3 n,float u,float v,void *user) {
    (void)u;
    (void)v;
    Color f=*(Color *)user;
    if(n.y<-.24f) return shade(f,1.14f);
    float wave=.76f+.24f*smoothstep(-.15f,.35f,cosf(p.z*18));
    return shade(f,wave);
}
static void res_snake(Mesh *m,ResidentJoint body,const Creature *c,ResidentLook f,float t,
                      ResidentPose pose) {
    float speed=pose.move;bool speaking=pose.voice>.01f;
    Vec3 points[37], radii[37];
    for(unsigned i=0;i<37;++i) {
        float u=i/36.f;
        float wiggle=lerpf(.10f*sinf(LEAF_TAU*u),.26f*sinf(LEAF_PI*u)*sinf(2*LEAF_TAU*u+c->phase),speed);
        points[i]=V3(wiggle,.045f+.105f*sinf(.5f*LEAF_PI*u)+.18f*powf(u,8),-1.83f+1.98f*u);
        float r=.022f+.12f*powf(u,.45f);
        radii[i]=V3(r,r,0);
    }
    size_t start=m->count;
    mesh_sweep_painted(m,points,radii,37,(int[]){7,10,14}[body.detail],res_scale_paint,&f.fur);
    res_transform(m,start,body);
    ResidentJoint hj=res_node(body,V3(0,.34f,.18f),V3(pose.head_pitch,pose.head_yaw,pose.head_roll));
    res_egg(m,hj,V3(0,0,.049f),V3(.183f,.123f,.215f),f.fur);
    res_egg(m,hj,V3(0,-.058f,.19f),V3(.149f,.066f,.153f),shade(f.fur,1.37f));
    res_egg(m,hj,V3(0,-.011f,.22f),V3(.151f,.060f,.148f),f.fur);
    float eye=lerpf(.046f,.015f,pose.blink);
    for(int i=-1;i<=1;i+=2) {
        res_egg(m,hj,V3(i*.142f,.055f,.20f),V3(.051f,eye,.025f),RGB(.95f,.79f,.32f));
        res_egg(m,hj,V3(i*.162f,.055f,.214f),V3(.015f,eye*.84f,.012f),RGB(.09f,.08f,.045f));
        res_egg(m,hj,V3(i*.16f,.073f,.225f),V3(.008f,.012f,.006f),RGB(1,.96f,.84f));
        res_egg(m,hj,V3(i*.074f,-.002f,.352f),V3(.011f,.008f,.006f),RGB(.16f,.19f,.09f));
    }
    res_ring(m,res_node(body,V3(0,.30f,.11f),V3(LEAF_PI/2,0,0)),.145f,.023f,1,f.coat);
    res_egg(m,body,V3(0,.42f,.135f),V3(.055f,.025f,.055f),f.accent);
    res_egg(m,res_node(body,V3(.125f,.31f,.08f),V3(.20f,0,.8f)),V3(.038f,-.105f,0),
            V3(.040f,.135f,.027f),f.coat);
    if(speaking&&sinf(t*6)>.75f)
        res_bone(m,hj,V3(0,-.06f,.33f),V3(0,-.069f,.48f),.018f,.007f,RGB(.72f,.29f,.33f));
}

/* Screen-space approximation in world units: larger inhabitants keep
   detailed silhouettes farther away. Near actors always retain full art. */
int resident_render_detail(float distance,float scale,bool low) {
    float normalized=distance/fmaxf(.5f,scale);
    return normalized < (low?8.f:14.f) ? 2 :
           normalized < (low?17.f:30.f) ? 1 : 0;
}

/* Geometry tiers use the same articulated rig, pigments and contact pose.
   Only sampling density changes; the full-detail Workshop stays untouched. */
bool model_resident_motion(Mesh *m,const Creature *c,ModelRoot root,float t,ResidentPose pose,int detail) {
    bool speaking=pose.voice>.01f;
    detail=detail<0?0:detail>2?2:detail;
    if(speaking) detail=2;
    if(!c->sapient||c->hostile||c->soldier) return false;
    ResidentLook f=res_look(c);
    const float build=.93f+.034f*res_index(c->seed,15,6);
    ResidentJoint a={root.origin,vmul(rotate_y(V3(1,0,0),root.yaw),root.scale*build),
                     V3(0,root.scale,0),vmul(rotate_y(V3(0,0,1),root.yaw),root.scale*build),detail};
    float speed=pose.move;
    if(c->species==SERPENT) {
        if(!c->handborn) res_snake(m,a,c,f,t,pose);
        else {
            size_t start=m->count;
            const uint8_t outfit[3]={4,0,0}; /* bare head, no borrowed hero identity */
            model_serpent_hero_outfit(m,root,t,speed,0,0,0,speaking,outfit);
            /* The established serpentfolk lower anatomy remains intact;
               only the cobalt tunic is recolored to regional civic cloth. */
            for(size_t k=start;k<m->count;++k) {
                Vertex *v=&m->v[k];
                float blue=v->color.b-fmaxf(v->color.r,v->color.g);
                if(blue>.045f&&v->position.y-root.origin.y>.48f*root.scale)
                    v->color=color_mix(v->color,f.coat,.73f);
            }
        }
        return true;
    }
    if(c->species==FROG){
        model_margin_folk_pose(m,root,FOLK_GAMA,t,speaking?1.f:0.f,detail<2);
        return true;
    }
    if(c->species==CRANE) {
        model_character(m,CRANE,root,t,speed,0,false,false);
        res_egg(m,a,V3(0,1.27f,.30f),V3(.113f,.059f,.092f),f.coat);
        res_egg(m,a,V3(0,1.247f,.387f),V3(.042f,.050f,.024f),f.accent);
        res_basket(m,res_node(a,V3(.25f,.82f,-.12f),V3(0,0,-.16f)),.67f,f.accent);
        return true;
    }
    if(c->species!=HUMAN&&!c->handborn) {
        if(c->species!=TANUKI&&c->species!=FOX&&c->species!=DEER&&c->species!=OTTER&&c->species!=WOLF)
            return false;
        QuadRig q=quad_rig(c->species);
        float cycle=c->phase/LEAF_TAU;
        float bob=speed*.035f*fabsf(sinf(c->phase))+.012f*sinf(t*2.5f);
        const float y=q.spine+bob;
        quadruped(m,root,c->species,t,speed,cycle,f.fur,&pose,detail,NULL);
        res_ring(m,res_node(a,V3(0,y+.02f,.30f),V3(LEAF_PI/2,0,0)),
                 c->species==DEER?.27f:.32f,.026f,1.15f,f.coat);
        res_egg(m,a,V3(0,y-.28f,.37f),V3(.065f,.075f,.035f),f.accent);
        if(f.item==1||f.item==2||f.item==5) {
            res_egg(m,a,V3(0,y+.27f,-.16f),V3(.29f,.10f,.34f),f.coat);
            for(int i=-1;i<=1;i+=2) {
                ResidentJoint pannier=res_node(a,V3(.31f*i,y+.08f,-.16f),V3(0,0,i*-.12f));
                if(f.item==1) res_basket(m,pannier,.83f,f.accent);
                else {
                    res_egg(m,pannier,V3(0,0,0),V3(.12f,.19f,.22f),wood);
                    res_egg(m,pannier,V3(.016f,.09f,.014f),V3(.133f,.09f,.223f),f.coat);
                    res_box(m,pannier,V3(.12f,.015f,.014f),V3(.032f,.055f,.045f),gold);
                }
            }
        } else if(f.item==3) {
            res_box(m,a,V3(0,y+.31f,-.10f),V3(.20f,.055f,.27f),f.coat);
            res_box(m,a,V3(0,y+.33f,-.10f),V3(.17f,.06f,.23f),cream);
        } else if(f.item==4) {
            res_bone(m,a,V3(0,y+.23f,-.43f),V3(0,y+.24f,.20f),.14f,.14f,f.coat);
            res_egg(m,a,V3(0,y+.32f,-.11f),V3(.12f,.024f,.12f),f.accent);
        }
        return true;
    }
    res_biped(m,a,c,f,t,pose);
    return true;
}

bool model_resident_quality(Mesh *m,const Creature *c,ModelRoot root,float t,float gait,bool speaking,int detail) {
    ResidentActivity act=speaking?RES_SPEAK:gait>.15f?RES_WALK:RES_IDLE;
    return model_resident_motion(m,c,root,t,resident_pose(t,c->phase*.25f,gait,c->job,act,.4f,c->seed),detail);
}
bool model_resident(Mesh *m,const Creature *c,ModelRoot root,float t,float gait,bool speaking) {
    return model_resident_quality(m,c,root,t,gait,speaking,2);
}

bool model_wildlife_detail(Mesh *m,const Creature *c,ModelRoot root,float t,float gait,int detail,const Terrain *terrain) {
    detail=detail<0?0:detail>2?2:detail;bool lite=detail<2;
    if(c->sapient||!c->habitat) return false;
    /* Juveniles use the original r2 .62 size on the same body plan, not a
       separate creature rig. Wild hawks are larger than woodland birds. */
    if(!ecology_adult(c)) root.scale*=.62f;
    if(terrain&&terrain->reference_grid){
        root.scale*=c->species==DEER?1.15f:c->species==WOLF?1.02f:c->species==HAWK?1.55f:1.f;
        return model_source_wildlife(m,c->species,root,t,gait>.001f?1.f:0.f,c->phase*.25f,detail);
    }
    switch(c->species) {
    case FOX: case WOLF: case DEER: {
        Color fur=c->species==FOX?RGB(.85f,.37f,.13f):
                  c->species==WOLF?RGB(.37f,.40f,.43f):RGB(.65f,.40f,.24f);
        quadruped(m,root,c->species,t,gait,c->phase/4.f*(1.65f/1.5f),fur,NULL,detail,terrain);
        return true;
    }
    case HAWK:
        root.scale*=1.55f;
        wildlife_bird(m,root,t,gait,true,lite);
        return true;
    case SONGBIRD: wildlife_bird(m,root,t,gait,false,lite);return true;
    case HARE: wildlife_hare(m,root,t,gait,lite);return true;
    default: return false;
    }
}

bool model_wildlife_terrain(Mesh *m,const Creature *c,ModelRoot root,float t,float gait,bool lite,const Terrain *terrain){return model_wildlife_detail(m,c,root,t,gait,lite?0:2,terrain);}

bool model_wildlife_quality(Mesh *m,const Creature *c,ModelRoot root,float t,float gait,bool lite){return model_wildlife_terrain(m,c,root,t,gait,lite,NULL);}

bool model_wildlife(Mesh *m,const Creature *c,ModelRoot root,float t,float gait){return model_wildlife_quality(m,c,root,t,gait,false);}
