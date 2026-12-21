/* Articulated procedural translations of the r2 authored bestiary. A part's
 * position and rotation are local to its named parent, including its paint. */
typedef struct { Vec3 p, x, y, z; bool lite; } BeastJoint;
static Vec3 joint_direction(BeastJoint j, Vec3 p) {
    return vadd(vadd(vmul(j.x,p.x),vmul(j.y,p.y)),vmul(j.z,p.z));
}
static Vec3 joint_point(BeastJoint j, Vec3 p) { return vadd(j.p,joint_direction(j,p)); }
static Vec3 rig_rotate(Vec3 p, Vec3 r) {
    float cx=cosf(r.x),sx=sinf(r.x),cz=cosf(r.z),sz=sinf(r.z);
    p = V3(p.x,p.y*cx-p.z*sx,p.y*sx+p.z*cx);
    p = rotate_y(p,r.y);
    return V3(p.x*cz-p.y*sz,p.x*sz+p.y*cz,p.z);
}
static BeastJoint joint(BeastJoint parent, Vec3 p, Vec3 turns) {
    return (BeastJoint){joint_point(parent,p),
        joint_direction(parent,rig_rotate(V3(1,0,0),turns)),
        joint_direction(parent,rig_rotate(V3(0,1,0),turns)),
        joint_direction(parent,rig_rotate(V3(0,0,1),turns)),parent.lite};
}
static void joint_finish(Mesh *m, size_t first, BeastJoint j) {
    for (size_t k=first;k<m->count;++k) {
        m->v[k].position=joint_point(j,m->v[k].position);
        m->v[k].normal=vunit(joint_direction(j,m->v[k].normal));
    }
}
static void rig_egg(Mesh *m, BeastJoint j, Vec3 p, Vec3 size, Color color) {
    size_t start=m->count;
    mesh_ellipsoid(m,p,size,0,16,9,color);
    joint_finish(m,start,j);
}
/* Reuse the original game-authored sculpt catalogue at each joint, not
   generic balls for a thorax, paw, wing or open hand. Models stay procedural
   and the high/lite caches are reused by gameplay and the Workshop. */
typedef struct {Mesh mesh;const LeafSurface *material;} BeastPainted;
static BeastPainted painted_sculpts[SC_COUNT][2];
static Mesh sentinel_skulls[2];
static void rig_sculpt_material(Mesh *m,BeastJoint j,GameSculpt shape,Vec3 p,Vec3 scale,Color c,const LeafSurface *material){
    const Mesh *src=game_sculpt_mesh(shape,j.lite);
    if(!src){rig_egg(m,j,p,scale,c);return;}
    /* Bake procedural material marks once in model space. The shader sees
       immutable pigment/optics while the rig only applies its transforms. */
    if(material){
        BeastPainted *cached=&painted_sculpts[shape][j.lite?1:0];
        if(cached->material!=material){
            mesh_free(&cached->mesh);cached->material=material;
            mesh_append_pose(&cached->mesh,src,(Transform){V3(0,0,0),V3(1,1,1),quat_axis(V3(0,1,0),0)},RGB(1,1,1));
            mesh_surface_range(&cached->mesh,0,material,true);
        }
        if(cached->mesh.count&&!cached->mesh.failed)src=&cached->mesh;
    }
    size_t first=m->count;
    mesh_append_pose(m,src,(Transform){p,scale,quat_axis(V3(0,1,0),0)},c);
    joint_finish(m,first,j);
}
static void rig_sculpt(Mesh *m,BeastJoint j,GameSculpt shape,Vec3 p,Vec3 scale,Color c){
    rig_sculpt_material(m,j,shape,p,scale,c,NULL);
}
static void rig_glow(Mesh *m,BeastJoint j,Vec3 p,Vec3 size,Color color,float energy){
    size_t first=m->count;rig_egg(m,j,p,size,color);
    LeafSurface surface=*leaf_surface_preset("glow");
    surface.emission=clampf(energy,0,1);
    mesh_surface_range(m,first,&surface,false);mesh_retain_color(m,first,1);
}
static void rig_box(Mesh *m, BeastJoint j, Vec3 p, Vec3 size, Color color) {
    size_t start=m->count;
    mesh_beveled_box(m,p,size,fminf(.04f,fminf(size.x,fminf(size.y,size.z))*.24f),0,color);
    joint_finish(m,start,j);
}
static void rig_bone(Mesh *m, BeastJoint j, Vec3 a,Vec3 b,float r,float tip,Color color) {
    size_t start=m->count;
    if(r>.065f&&tip>.045f){
        const Vec3 points[]={a,vlerp(a,b,.22f),vlerp(a,b,.48f),vlerp(a,b,.76f),b};
        const float radius[]={r*.94f,lerpf(r,tip,.22f)*1.09f,lerpf(r,tip,.48f)*1.06f,lerpf(r,tip,.76f),tip};
        mesh_sweep(m,points,radius,5,j.lite?9:15,color);
    }else mesh_tube(m,a,b,r,tip,j.lite?8:12,color);
    joint_finish(m,start,j);
}
static void rig_ring(Mesh *m, BeastJoint j, float radius, float width, Color color) {
    size_t start=m->count;
    mesh_ring(m,V3(0,0,0),radius,width,26,color);
    joint_finish(m,start,j);
}
/* Radial cloth profiles with the folds and leaning centerline from r2.
 * Smooth normals are emitted by the swept-surface builder, not disconnected
 * flat panels. The inner layer sits behind the outer surface at its rim. */
static void rig_profile(Mesh *m, BeastJoint j, const float shape[][2], unsigned n,
                        Vec3 scale, float folds,float depth,float twist,float lean,Color c) {
    Vec3 path[12], radii[12];
    if (n>12) return;
    for (unsigned i=0;i<n;++i) {
        path[i]=V3(0,shape[i][1]*scale.y,lean*shape[i][1]);
        radii[i]=V3(fmaxf(.003f,shape[i][0]*scale.x),fmaxf(.003f,shape[i][0]*scale.z),0);
    }
    size_t start=m->count;
    mesh_sweep_painted(m,path,radii,(int)n,32,NULL,NULL);
    for (size_t i=start;i<m->count;++i) {
        Vertex *v=&m->v[i];
        float angle=atan2f((v->position.z-lean*v->position.y)/scale.z,v->position.x/scale.x);
        float pleat=sinf(angle*folds+twist*v->position.y);
        v->position.z+=(v->position.z-lean*v->position.y)*depth*pleat;
        v->position.x+=v->position.x*depth*pleat;
        v->color=shade(c,.88f+.12f*pleat+.06f*cosf(angle*2));
    }
    joint_finish(m,start,j);
}
static void rig_crest(Mesh *m, BeastJoint j, float radius, Color gold) {
    rig_ring(m,j,radius,.037f,gold);
    for (int i=0;i<8;++i) {
        float a=i*LEAF_TAU/8;
        Vec3 p=V3(radius*cosf(a),0,radius*sinf(a));
        rig_egg(m,j,p,V3(.045f,.041f,.045f),gold);
    }
}
static void rig_crescent(Mesh *m, BeastJoint j, Color gold) {
    Vec3 points[45], radii[45];
    for (unsigned i=0;i<45;++i) {
        float u=i/44.f,a=(-.8f+1.6f*u)*LEAF_PI;
        points[i]=V3(-.52f*cosf(a),.72f+.66f*sinf(a),.045f*sinf(LEAF_PI*u));
        float r=.035f+.10f*powf(fmaxf(0,sinf(LEAF_PI*u)),.65f);
        radii[i]=V3(r,.70f*r,0);
    }
    size_t start=m->count;
    mesh_sweep_painted(m,points,radii,45,12,NULL,NULL);
    for (size_t i=start;i<m->count;++i) m->v[i].color=shade(gold,.86f+.18f*m->v[i].normal.z);
    joint_finish(m,start,j);
}
#define J(P,R) joint(body,(P),(R))
#define E(JO,P,S,C) rig_egg(m,(JO),(P),(S),(C))
#define B(JO,A,T,R,TIP,C) rig_bone(m,(JO),(A),(T),(R),(TIP),(C))
#define H(JO,P,S,C) rig_box(m,(JO),(P),(S),(C))
static void rig_redactor(Mesh *m, BeastJoint body, const Creature *c, float t,float speed,
                         float cr,float lu) {
    static const float robe[][2]={{0,-.02f},{1.04f,.02f},{1,.17f},{.86f,.44f},{.61f,1.04f},{.50f,1.45f},{0,1.54f}};
    static const float hoodie[][2]={{0,-.55f},{.43f,-.50f},{.63f,-.15f},{.66f,.26f},{.51f,.62f},{.20f,.83f},{0,.94f}};
    static const float torso[][2]={{0,-.62f},{.40f,-.56f},{.51f,-.20f},{.75f,.25f},{.80f,.51f},{.50f,.68f},{.27f,.78f},{0,.81f}};
    static const float shaft[][2]={{0,-1.46f},{.13f,-1.43f},{.11f,-1.33f},{.085f,-.97f},{.10f,-.58f},{.11f,-.28f},{.1f,.13f},{.087f,.68f},{.10f,1.06f},{.15f,1.22f},{.11f,1.32f},{0,1.37f}};
    Color ink=RGB(.14f,.055f,.22f), plum=RGB(.33f,.12f,.28f), dark=RGB(.22f,.08f,.22f),
          ivory=RGB(.97f,.87f,.69f), gold=RGB(.99f,.65f,.24f), rose=RGB(1,.29f,.46f);
    unsigned stage=c->combat_stage+1;
    bool active=cr+lu>0, slam=active&&c->attack_kind==ATTACK_SLAM,
         sweep=active&&c->attack_kind==ATTACK_SLASH, charge=active&&c->attack_kind==ATTACK_CHARGE,
         cast=active&&(c->attack_kind==ATTACK_EDICT||c->attack_kind==ATTACK_ANNULUS||c->attack_kind==ATTACK_FAN);
    float hip_y=1.72f+.045f*sinf(t*2.2f)-.18f*cr-.55f*slam*lu;
    float twist=sweep*(-1.05f*cr+1.16f*lu);
    BeastJoint hip=J(V3(0,hip_y,0),V3(0,0,0));
    BeastJoint mantle=joint(hip,V3(0,-.04f,0),V3(-.13f*charge*lu+.08f*sinf(t*3.1f),0,.06f*speed*sinf(c->phase)));
    rig_profile(m,joint(mantle,V3(0,-1.43f,-.02f),V3(0,0,0)),robe,7,V3(1.28f,1,.75f),10,.085f,1.8f,-.12f,ink);
    rig_profile(m,joint(mantle,V3(0,-1.23f,-.01f),V3(0,0,0)),robe,7,V3(1.20f,.88f,.765f),10,.085f,1.8f,-.12f,plum);
    rig_ring(m,joint(hip,V3(0,.15f,0),V3(0,0,0)),.65f,.063f,gold);
    BeastJoint chest=joint(hip,V3(0,.72f,.01f),V3(-.38f*slam*lu-.22f*charge*lu+.1f*cr,twist,.035f*sinf(t*2)));
    rig_profile(m,chest,torso,8,V3(1.04f,1.15f,.64f),6,.06f,0,0,plum);
    rig_crest(m,joint(chest,V3(0,.30f,.48f),V3(LEAF_PI/2,0,0)),.43f,gold);
    rig_glow(m,chest,V3(0,.30f,.51f),V3(.17f,.27f,.13f),rose,.45f+.30f*cr);
    E(chest,V3(0,.92f,0),V3(.30f,.40f,.25f),dark);
    rig_ring(m,joint(chest,V3(0,.88f,0),V3(0,0,0)),.57f,.065f,gold);
    BeastJoint skull=joint(chest,V3(0,1.56f,.01f),V3(-.14f*cr+.24f*slam*lu-.13f*cast*cr,-.34f*twist,.055f*sinf(t*2.1f+.8f)));
    rig_profile(m,skull,hoodie,7,V3(.99f,1.12f,.835f),5,.04f,0,-.16f,ink);
    E(skull,V3(0,.02f,.47f),stage<3?V3(.54f,.62f,.16f):V3(.47f,.54f,.14f),stage<3?ivory:dark);
    rig_crest(m,joint(skull,V3(0,.24f,-.18f),V3(LEAF_PI/2,0,0)),1.08f,gold);
    for (int i=0;i<7;++i) {
        float a=i*.89f;
        B(skull,V3(.89f*sinf(a),.30f+.89f*cosf(a),-.21f),V3(1.28f*sinf(a),.30f+1.28f*cosf(a),-.23f),.14f,.006f,gold);
    }
    for (int side=-1;side<=1;side+=2) {
        E(joint(skull,V3(side*.19f,.21f,.59f),V3(0,0,-side*.30f)),V3(0,0,0),V3(.22f,.054f,.058f),dark);
        rig_glow(m,skull,V3(side*.21f,.13f,.61f),V3(.093f,.12f+.07f*cr,.038f),rose,.7f+.30f*cr);
        Vec3 step=leaf_stride_target(c->phase/LEAF_TAU+(side<0?.5f:0),.62f,.48f,.24f,speed);
        Vec3 leg_hip=V3(side*.38f,hip_y-.1f,0),target=V3(side*.43f,.19f+step.y,.06f+step.z);
        LeafTwoBone leg=leaf_solve_two_bone(leg_hip,target,vadd(leg_hip,V3(0,-.4f,1)),.81f,.70f);
        Vec3 knee=leg.knee,foot=leg.ankle;
        B(body,leg_hip,knee,.29f,.22f,dark);
        B(body,knee,foot,.21f,.25f,ink);
        E(body,foot,V3(.35f,.19f,.60f),dark);
        Vec3 shoulder=V3(side*.76f,.74f,0);
        Vec3 hand=side<0?V3(-.91f-.52f*sweep*cr-.36f*sweep*lu-.16f*cast*cr,
                            .28f+1.25f*slam*cr-.98f*slam*lu+.88f*cast*cr+.40f*sweep*cr,
                            .32f-.88f*sweep*cr+.78f*sweep*lu+.88f*slam*lu+.65f*cast*lu+.35f*charge*lu)
                       :V3(.92f+.40f*cast*cr,-.15f+1.18f*cast*cr+.25f*lu,.25f+.72f*cast*lu-.24f*sweep*lu);
        float upper=side<0?.95f:.83f,lower=side<0?.96f:.88f;
        LeafTwoBone arm_ik=leaf_solve_two_bone(shoulder,hand,vadd(shoulder,V3((float)side,-.15f,-.30f)),upper,lower);
        Vec3 elbow=arm_ik.knee;hand=arm_ik.ankle;
        B(chest,shoulder,elbow,.32f,.24f,plum);
        B(chest,elbow,hand,.24f,.17f,ink);
        E(chest,shoulder,V3(.41f,.30f,.40f),gold);
        float angle=sweep?1.40f+.32f*cr+.12f*lu:slam?.16f-.65f*cr+2.13f*lu:
                    charge?.35f+.40f*cr+1.32f*lu:cast?.13f-.42f*cr+.66f*lu:.28f;
        BeastJoint wrist=joint(chest,hand,V3(side<0?angle:-.9f,sweep*.45f*lu,side>0?.34f:0));
        if(side>0)rig_sculpt(m,wrist,SC_HUMAN_HAND_L,V3(0,0,0),V3(.30f,.30f,.30f),ivory);
        else rig_sculpt(m,wrist,SC_FIST,V3(0,0,0),V3(.27f,.26f,.24f),ivory);
        if (side>0) continue;
        BeastJoint staff=joint(wrist,V3(0,.46f,0),V3(0,0,0));
        rig_profile(m,staff,shaft,12,V3(1,1.12f,.94f),6,.05f,2,0,RGB(.28f,.13f,.09f));
        for (int i=0;i<6;++i)
            rig_ring(m,joint(staff,V3(0,.10f*i-.72f,0),V3(0,0,.18f)),.114f,.021f,RGB(.76f,.59f,.40f));
        for (int i=0;i<3;++i)
            rig_ring(m,joint(staff,V3(0,1.04f+.15f*i,0),V3(0,0,0)),.17f,.031f,gold);
        B(staff,V3(0,-1.48f,0),V3(0,-1.76f,0),.17f,.035f,gold);
        B(staff,V3(0,1.36f,0),V3(.14f,1.76f,0),.18f,.095f,gold);
        BeastJoint crown=joint(staff,V3(.19f,1.59f,0),V3(0,0,0));
        rig_crescent(m,crown,gold);
        Vec3 glyph[19], glyph_r[19];
        for (int i=0;i<19;++i) {
            float q=-1.12f+2.24f*i/18;
            glyph[i]=V3(-.40f+.27f*cosf(q),.72f+.38f*sinf(q),.04f*sinf(t*3));
            glyph_r[i]=V3(.025f,.025f,0);
        }
        size_t first=m->count;
        mesh_sweep_painted(m,glyph,glyph_r,19,7,NULL,NULL);
        for (size_t i=first;i<m->count;++i) m->v[i].color=rose;
        joint_finish(m,first,crown);
        BeastJoint charm=joint(staff,V3(.18f,1.35f,-.03f),V3(.38f*sinf(t*3.8f+.6f),0,.25f*sinf(t*3.9f)));
        B(charm,V3(0,0,0),V3(.15f,-.8f,.14f),.032f,.021f,RGB(.80f,.25f,.25f));
        H(charm,V3(.15f,-.85f,.14f),V3(.12f,.22f,.027f),ivory);
        H(charm,V3(.15f,-.85f,.17f),V3(.035f,.14f,.008f),ink);
    }
    if (stage<3) H(skull,V3(0,-.23f,.60f),V3(.24f,.028f,.027f),dark);
    if (stage==2) H(joint(skull,V3(.16f,.01f,.61f),V3(0,0,-.46f)),V3(0,0,0),V3(.025f,.33f,.024f),dark);
    for (int i=0;i<5;++i) {
        BeastJoint paper=joint(chest,V3(.46f*sinf(i*.7f+.3f),.07f-.06f*i,.48f),
                              V3(.20f*sinf(t*4.3f+i*.7f),0,-.2f+.10f*i));
        H(paper,V3(0,-.34f,0),V3(.09f,.34f,.025f),ivory);
        H(paper,V3(0,-.34f,.03f),V3(.035f,.20f,.006f),dark);
    }
    for (int i=0;i<8&&stage>1;++i) {
        float a=t*1.15f+i*LEAF_TAU/8, rad=1.44f+.45f*cr;
        BeastJoint paper=joint(chest,V3(rad*cosf(a),1.2f+.64f*sinf(t*2.8f+i),rad*sinf(a)),
                              V3(.55f*sinf(t*4.1f+i),t*.7f+i,.22f));
        H(paper,V3(0,0,0),V3(.21f,.38f,.022f),ivory);
    }
}
static void rig_moth(Mesh *m, BeastJoint body, float t,float cr,float lu) {
    Color gold=RGB(1,.63f,.18f), ink=RGB(.21f,.19f,.35f), cream=RGB(.92f,.81f,.53f);
    float beat=(.72f+.24f*cr)*sinf(t*15);
    BeastJoint f=J(V3(0,1.34f+.20f*sinf(t*4),0),V3(-.45f*lu+.12f*sinf(t*4),0,.10f*sinf(t*3+.5f)));
    rig_sculpt(m,joint(f,V3(0,0,0),V3(LEAF_PI*.5f,0,0)),SC_INSECT_BODY,V3(0,0,0),V3(.29f,.38f,.34f),ink);
    E(f,V3(0,.06f,.33f),V3(.30f,.28f,.26f),cream);
    rig_glow(m,f,V3(0,-.10f,-.43f),V3(.34f,.32f,.43f),gold,.23f+.28f*cr);
    for (int i=0;i<6;++i) {
        float angle=i*LEAF_TAU/6;
        Vec3 p=V3(.32f*cosf(angle),-.10f+.31f*sinf(angle),-.49f);
        B(f,V3(0,-.10f,-.12f),p,.019f,.019f,ink);
        B(f,p,V3(0,-.10f,-.85f),.019f,.015f,ink);
    }
    for (int i=-1;i<=1;i+=2) {
        E(f,V3(i*.14f,.12f,.55f),V3(.08f,.10f,.05f),RGB(.045f,.027f,.024f));
        Vec3 tip=V3(i*(.15f+.08f*sinf(t*5.1f)),.52f+.065f*sinf(t*5.1f+.8f),.33f);
        B(f,V3(i*.12f,.25f,.34f),tip,.025f,.014f,ink);
        E(f,tip,V3(.07f,.08f,.07f),gold);
        BeastJoint wing=joint(f,V3(i*.20f,.14f,-.03f),V3(0,i*.25f*cr,i*(.16f+beat)));
        /* Long sculpted profile runs from the wing root toward its tip. The
           basis maps the original loft's Y-axis to the wing span. Both
           mirrored wings preserve handedness so outline normals stay valid. */
        BeastJoint lifted=joint(wing,V3(i*.08f,.04f,-.06f),V3(0,0,i*.52f));
        BeastJoint feather={lifted.p,
            joint_direction(lifted,V3(0,0,-i)),joint_direction(lifted,V3(i,0,0)),
            joint_direction(lifted,V3(0,-1,0)),wing.lite};
        size_t first=m->count;
        const Mesh *src=game_sculpt_mesh(SC_WING,wing.lite);
        if(src){
            mesh_append_pose(m,src,(Transform){V3(0,0,0),V3(.69f,1.13f,.82f),quat_axis(V3(0,1,0),0)},cream);
            for(size_t k=first;k<m->count;k++){
                Vertex *v=&m->v[k];
                float q=v->position.x/.26f,h=(v->position.y-.91f)/.22f,mask=1-smoothstep(.75f,1.1f,q*q+h*h);
                float q2=v->position.x/.105f,h2=(v->position.y-.91f)/.09f;
                v->color=color_mix(v->color,ink,mask);
                v->color=color_mix(v->color,gold,1-smoothstep(.72f,1.1f,q2*q2+h2*h2));
            }
            mesh_surface_range(m,first,leaf_surface_preset("paper"),false);
            joint_finish(m,first,feather);
        }else E(wing,V3(i*.54f,.04f,.045f),V3(.66f,.043f,.40f),cream);
        E(joint(wing,V3(i*.47f,-.025f,-.40f),V3(0,i*.37f,-i*.10f)),V3(0,0,0),V3(.49f,.055f,.33f),gold);
        B(wing,V3(i*.02f,.055f,0),V3(i*.46f,.075f,.25f),.012f,.006f,shade(gold,.75f));
    }
}
static void rig_briar(Mesh *m, BeastJoint body, float t,float cr,float lu) {
    Color green=RGB(.16f,.32f,.21f), leaf=RGB(.41f,.70f,.29f), petal=RGB(.92f,.31f,.44f),
          gold=RGB(1,.63f,.18f), ink=RGB(.11f,.07f,.16f), ivory=RGB(.91f,.86f,.69f);
    float sway=.14f*sinf(t*2.8f);
    E(body,V3(0,.22f+.20f*lu,0),V3(.43f,.30f,.40f),green);
    B(body,V3(0,.32f,0),V3(.5f*sway,.66f,.10f*lu),.19f,.15f,green);
    B(body,V3(.5f*sway,.66f,.10f*lu),V3(sway,.87f+.18f*cr,.20f*lu),.15f,.13f,green);
    BeastJoint head=J(V3(sway,1+.18f*cr,.20f*lu),V3(-.18f*lu,0,sway));
    E(head,V3(0,0,0),V3(.55f,.43f,.52f),green);
    E(head,V3(0,.02f,.43f),V3(.32f,.14f+.20f*cr,.13f),ink);
    E(head,V3(0,-.01f,.52f),V3(.12f,.12f,.04f),gold);
    E(joint(head,V3(0,.34f,.03f),V3(-.3f,0,0)),V3(0,0,0),V3(.33f,.19f,.42f),petal);
    for (int i=-1;i<=1;i+=2) {
        BeastJoint jaw=joint(head,V3(i*.36f,0,.19f),V3(0,-i*(.2f+cr+.8f*lu),-i*.25f));
        E(joint(jaw,V3(i*.18f,.04f,.14f),V3(0,0,-i*.28f)),V3(0,0,0),V3(.25f,.40f,.12f),petal);
        B(jaw,V3(i*.27f,.15f,.23f),V3(i*.04f,.23f,.28f),.08f,.006f,ivory);
        E(head,V3(i*.18f,.21f,.43f),V3(.09f,.09f,.05f),gold);
        E(J(V3(i*.40f,.12f,.02f),V3(0,i*.38f,-i*1.2f)),V3(0,0,0),V3(.12f,.48f,.12f),green);
        B(body,V3(i*.31f,.18f,-.24f),V3(i*.56f,.05f,-.54f),.14f,.012f,green);
        E(J(V3(i*.42f,.30f,-.02f),V3(.3f+.24f*sinf(t*3.8f),i*.2f,i*(-1+.17f*sinf(t*3.2f+.5f)))),
          V3(0,.13f,0),V3(.20f,.46f,.06f),leaf);
    }
}
static void rig_mantis(Mesh *m, BeastJoint body, const Creature *c, float t,float speed,float cr,float lu) {
    Color paper=RGB(.91f,.86f,.69f),ink=RGB(.21f,.19f,.35f),rose=RGB(.92f,.31f,.44f);
    BeastJoint f=J(V3(0,.84f-.16f*cr,.15f*lu),V3(-.50f*lu,0,0));
    E(f,V3(0,-.16f,-.22f),V3(.25f,.35f,.37f),ink);
    rig_sculpt(m,f,SC_INSECT_BODY,V3(0,.18f,.03f),V3(.28f,.48f,.29f),paper);
    E(joint(f,V3(0,.57f,.13f),V3(.12f*sinf(t*3.4f+.7f),0,0)),V3(0,0,0),V3(.36f,.26f,.29f),paper);
    for (int i=-1;i<=1;i+=2) {
        rig_glow(m,f,V3(i*.24f,.62f,.29f),V3(.10f,.12f,.07f),rose,.40f+.35f*cr);
        B(f,V3(i*.15f,.75f,.06f),V3(i*.27f,1.04f,.06f),.085f,.006f,ink);
        BeastJoint arm=joint(f,V3(i*.31f,.26f,.05f),V3(-lu,0,i*(-.65f+.8f*cr)));
        Vec3 elbow=V3(i*.30f,-.16f,.20f);
        B(arm,V3(0,0,0),elbow,.085f,.06f,ink);
        /* The sickle is a single tapered, bent sculpt attached to its elbow.
           A closed swept surface replaces disconnected triangle fragments. */
        Vec3 blade[]={vadd(elbow,V3(i*.03f,.03f,.08f)),vadd(elbow,V3(i*.07f,.00f,.22f)),
                     vadd(elbow,V3(i*.10f,-.10f,.40f)),vadd(elbow,V3(i*.07f,-.23f,.60f)),
                     vadd(elbow,V3(-i*.04f,-.39f,.79f)),vadd(elbow,V3(-i*.15f,-.51f,.83f))};
        Vec3 radius[]={V3(.062f,.11f,0),V3(.07f,.15f,0),V3(.063f,.13f,0),
                       V3(.045f,.10f,0),V3(.022f,.052f,0),V3(.002f,.002f,0)};
        size_t start=m->count;mesh_sweep_painted(m,blade,radius,6,arm.lite?8:14,NULL,NULL);
        for(size_t k=start;k<m->count;k++)m->v[k].color=shade(paper,.84f+.16f*fabsf(m->v[k].normal.y));
        mesh_surface_range(m,start,leaf_surface_preset("paper"),false);joint_finish(m,start,arm);
        for(int rear=0;rear<2;++rear) {
            Vec3 step=leaf_stride_target(c->phase/LEAF_TAU+(rear^(i<0)?.5f:0),.62f,.28f,.20f,speed);
            Vec3 hip=V3(i*(rear?.12f:.19f),rear?-.21f:-.18f,rear?-.31f:.09f),
                 target=V3(i*(rear?.62f:.65f),-.78f+step.y,(rear?-.46f:.29f)+step.z);
            LeafTwoBone leg=leaf_solve_two_bone(hip,target,vadd(hip,V3(i*.5f,.26f,0)),.43f,.40f);
            Vec3 knee=leg.knee,foot=leg.ankle;
            B(f,hip,knee,.08f,.055f,ink);
            B(f,knee,foot,.055f,.027f,paper);
            E(f,foot,V3(.12f,.05f,.19f),ink);
        }
    }
}
static void rig_glass(Mesh *m, BeastJoint body, float t,float cr) {
    Color cyan=RGB(.36f,.84f,.91f), blue=RGB(.20f,.35f,.57f), ivory=RGB(.91f,.86f,.69f);
    BeastJoint f=J(V3(0,1.3f+.17f*sinf(t*2.4f),0),V3(0,0,0));
    E(f,V3(0,0,0),V3(.39f,.54f,.36f),cyan);
    E(f,V3(0,.01f,.26f),V3(.32f,.39f,.16f),ivory);
    E(f,V3(0,-.12f,.42f),V3(.08f,.03f,.02f),blue);
    E(f,V3(0,-.57f,0),V3(.20f,.36f,.20f),blue);
    rig_crest(m,joint(f,V3(0,.58f,0),V3(.2f,t*(.75f+cr),0)),.54f,cyan);
    for (int i=-1;i<=1;i+=2)
        E(f,V3(i*.13f,.09f,.40f),V3(.06f,.12f,.025f),blue);
    for (int i=0;i<4;++i) {
        float rad=i%2?.64f:.66f+.26f*cr;
        BeastJoint orbit=joint(f,V3(0,0,0),V3(0,t*(.75f+cr)+i*LEAF_PI/2,0));
        Vec3 p=V3(rad,i%2?-.17f:0,0);
        size_t first=m->count;
        mesh_tube(m,vadd(p,V3(-.10f,-.27f,0)),vadd(p,V3(.12f,.45f,0)),.144f,.005f,4,i%2?cyan:blue);
        joint_finish(m,first,orbit);
    }
}
static void rig_shield(Mesh *m,BeastJoint j,Vec3 center,Color stone,Color gold){
    size_t first=m->count;rig_egg(m,j,center,V3(.53f,.71f,.18f),stone);
    mesh_surface_range(m,first,leaf_surface_preset("stone"),false);
    /* Inlaid stone panel seams follow the shield's elliptical face. */
    for(int axis=0;axis<2;axis++)for(int row=-1;row<=1;row++){
        Vec3 points[11];float widths[11];
        for(int k=0;k<=10;k++){
            float t=-.86f+1.72f*k/10.f,offset=.41f*row,s=.7071068f;
            float u=(axis?t+offset:t-offset)*s,v=(axis?t-offset:t+offset)*s;
            float q=u*u+v*v;
            points[k]=vadd(center,V3(u*.53f,v*.71f,.18f*sqrtf(fmaxf(0,1-q))+.012f));
            widths[k]=.013f;
        }
        size_t seam=m->count;mesh_sweep(m,points,widths,11,6,shade(stone,.52f));joint_finish(m,seam,j);
    }
    first=m->count;
    rig_crest(m,joint(j,vadd(center,V3(0,.02f,.18f)),V3(LEAF_PI/2,0,0)),.39f,gold);
    LeafSurface trim=*leaf_surface_preset("gold");trim.emission=.11f;
    mesh_surface_range(m,first,&trim,false);mesh_retain_color(m,first,.95f);
}
static void rig_warden(Mesh *m, BeastJoint body,const Creature *c,float t,float speed,float cr,float lu) {
    Color jade=RGB(.41f,.70f,.29f),forest=RGB(.16f,.32f,.21f),gold=RGB(1,.63f,.18f),
          paper=RGB(.91f,.86f,.69f);
    BeastJoint f=J(V3(0,1.02f-.23f*cr+.035f*sinf(t*2.2f),0),V3(0,0,0));
    E(f,V3(0,0,0),V3(.46f,.29f,.36f),forest);
    rig_sculpt_material(m,f,SC_CLOTH_BODY,V3(0,.52f,.03f),V3(.72f,.57f,.61f),jade,leaf_surface_preset("stone"));
    E(f,V3(0,.54f,.43f),V3(.51f,.36f,.15f),forest);
    rig_crest(m,joint(f,V3(0,.54f,.58f),V3(LEAF_PI/2,0,0)),.29f,gold);
    rig_glow(m,f,V3(0,.54f,.56f),V3(.14f,.14f,.13f),gold,.45f+.25f*cr);
    E(f,V3(0,1.19f,.03f),V3(.48f,.38f,.37f),forest);
    E(f,V3(0,1.19f,.30f),V3(.40f,.32f,.14f),paper);
    for(int i=-1;i<=1;i+=2) {
        rig_glow(m,f,V3(i*.17f,1.23f,.43f),V3(.075f,.10f,.035f),gold,.24f+.28f*cr);
        B(f,V3(i*.33f,1.43f,.01f),V3(i*.46f,1.85f,.12f),.105f,.008f,jade);
        BeastJoint arm=joint(f,V3(i*.64f,.79f,.03f),V3(i>0?-1.7f*cr+1.9f*lu:c->shield?-.6f:0,0,-i*.22f));
        Vec3 elbow=V3(i*.07f,-.47f,.08f), fist=vadd(elbow,V3(0,i>0?-.40f:-.29f,i>0?.05f:.23f));
        E(arm,V3(0,0,0),V3(.31f,.26f,.33f),jade);
        B(arm,V3(0,0,0),elbow,.20f,.15f,forest);
        B(arm,elbow,fist,.19f,.23f,jade);
        rig_sculpt(m,arm,SC_FIST,fist,i>0?V3(.27f,.31f,.28f):V3(.20f,.21f,.20f),forest);
        if(i<0&&c->combat_stage<2) {
            Vec3 center=vadd(elbow,V3(-.09f,-.16f,.35f));
            rig_shield(m,arm,center,forest,gold);
        }
        Vec3 step=leaf_stride_target(c->phase/LEAF_TAU+(i<0?.5f:0),.62f,.24f,.18f,speed);
        Vec3 hip=V3(i*.25f,-.12f,0),target=V3(i*.32f,-.85f+step.y,.13f+step.z);
        LeafTwoBone leg=leaf_solve_two_bone(hip,target,vadd(hip,V3(0,0,1)),.39f,.39f);
        Vec3 knee=leg.knee,foot=leg.ankle;
        B(f,hip,knee,.19f,.14f,jade);
        B(f,knee,foot,.14f,.21f,forest);
        rig_sculpt(m,f,SC_BOOT,foot,V3(.24f,.14f,.36f),forest);
    }
}
static LEAF_SOLID(sentinel_skull){
    (void)user;
    float head=sdf_ellipsoid(p,V3(0,.025f,-.055f),V3(.37f,.32f,.35f));
    head=sdf_smooth_union(head,sdf_ellipsoid(p,V3(0,-.07f,.26f),V3(.26f,.18f,.37f)),.11f);
    return sdf_smooth_union(head,sdf_ellipsoid(p,V3(0,-.08f,.47f),V3(.19f,.115f,.19f)),.065f);
}
static void rig_wolf_skull(Mesh *m,BeastJoint j,Color c){
    Mesh *part=&sentinel_skulls[j.lite?1:0];
    if(!part->count){
        mesh_isosurface(part,sentinel_skull,NULL,NULL,(Bounds){V3(-.47f,-.38f,-.46f),V3(.47f,.42f,.70f)},j.lite?20:34);
        mesh_surface_range(part,0,leaf_surface_preset("iron"),true);
    }
    if(!part->count){rig_egg(m,j,V3(0,0,0),V3(.47f,.36f,.44f),c);return;}
    size_t first=m->count;mesh_append_pose(m,part,(Transform){V3(0,0,0),V3(1,1,1),quat_axis(V3(0,1,0),0)},c);
    joint_finish(m,first,j);
}
static void rig_sentinel(Mesh *m, BeastJoint body,const Creature *c,float t,float speed,float cr,float lu) {
    Color red=RGB(.58f,.16f,.12f),dark=RGB(.23f,.08f,.14f),paper=RGB(.91f,.86f,.69f),gold=RGB(1,.63f,.18f);
    BeastJoint f=J(V3(0,.98f-.26f*cr,0),V3(-.20f*lu,0,0));
    rig_sculpt_material(m,f,SC_BEAST_BODY,V3(0,0,0),V3(.67f,.60f,.89f),red,leaf_surface_preset("iron"));
    E(f,V3(0,.43f,-.18f),V3(.50f,.16f,.65f),gold);
    BeastJoint head=joint(f,V3(0,.49f,.94f),V3(-.32f*lu,0,0));
    rig_wolf_skull(m,head,red);
    E(head,V3(0,-.08f,.59f),V3(.13f,.08f,.08f),dark);
    BeastJoint tail=joint(f,V3(0,.10f,-.78f),V3(0,.4f*sinf(5*t),0));
    B(tail,V3(0,0,0),V3(0,.22f,-.35f),.27f,.18f,red);
    B(tail,V3(0,.22f,-.35f),V3(0,.45f,-.66f),.18f,.07f,red);
    E(tail,V3(0,.45f,-.66f),V3(.14f,.18f,.20f),gold);
    for (int i=-1;i<=1;i+=2) {
        rig_glow(m,head,V3(i*.27f,.08f,.32f),V3(.095f,.075f,.055f),gold,.6f+.32f*cr);
        Vec3 horn=V3(i*.31f,.25f,-.10f),bend=V3(i*.44f,.54f,-.23f);
        B(head,horn,bend,.105f,.065f,paper);
        B(head,bend,V3(i*.56f,.98f,-.43f),.065f,.008f,paper);
        for(int k=-1;k<=1;k+=2) {
            Vec3 step=leaf_stride_target(c->phase/LEAF_TAU+(i*k<0?.5f:0),.62f,.32f,.21f,speed);
            Vec3 hip=V3(i*.41f,-.12f,k*.53f),target=V3(i*.51f,-.84f+step.y,k*.59f+step.z);
            LeafTwoBone leg=leaf_solve_two_bone(hip,target,vadd(hip,V3(0,0,k>0?-1:1)),.39f,.38f);
            Vec3 knee=leg.knee,foot=leg.ankle;
            B(f,hip,knee,k>0?.19f:.23f,.13f,red);
            B(f,knee,foot,.13f,.15f,dark);
            rig_sculpt_material(m,f,SC_PAW,foot,V3(.19f,.15f,.28f),dark,leaf_surface_preset("iron"));
        }
        if(c->combat_stage>0)
            E(joint(f,V3(i*.40f,.40f,-.43f),V3(-.5f,0,i*.2f)),V3(0,.16f,0),V3(.21f,.46f,.23f),gold);
    }
}
static void rig_astronomer(Mesh *m, BeastJoint body,const Creature *c,float t,float cr) {
    static const float gown[][2]={{0,0},{.80f,.01f},{.78f,.23f},{.62f,.69f},{.39f,1.05f},{0,1.37f}};
    Color blue=RGB(.20f,.35f,.57f),ink=RGB(.21f,.19f,.35f),ivory=RGB(.91f,.86f,.69f),
          cyan=RGB(.36f,.84f,.91f),gold=RGB(1,.63f,.18f);
    float spin=t*(.65f+.25f*c->combat_stage);
    BeastJoint f=J(V3(0,1.65f+.13f*sinf(1.7f*t),0),V3(.10f*sinf(t*2),0,.12f*sinf(t*1.8f+.6f)));
    rig_profile(m,joint(f,V3(0,-1.42f,0),V3(0,0,0)),gown,6,V3(.85f,.96f,.79f),8,.09f,1.1f,0,blue);
    E(f,V3(0,-.07f,0),V3(.46f,.46f,.35f),blue);
    E(f,V3(0,.56f,0),V3(.59f,.67f,.50f),ink);
    E(f,V3(0,.54f,.40f),V3(.40f,.46f,.16f),ivory);
    rig_crest(m,joint(f,V3(0,.57f,.27f),V3(LEAF_PI/2,0,0)),.57f,gold);
    for(int side=-1;side<=1;side+=2) {
        E(f,V3(side*.16f,.63f,.55f),V3(.07f,.12f,.04f),cyan);
        BeastJoint arm=joint(f,V3(side*.33f,.05f,0),V3(0,0,side*(-.4f-.90f*cr)));
        Vec3 hand=V3(side*.52f,-.40f,.10f);
        B(arm,V3(0,0,0),hand,.22f,.10f,blue);
        E(arm,hand,V3(.15f,.19f,.14f),ivory);
    }
    BeastJoint orbit=joint(f,V3(0,.22f,0),V3(0,spin,.5f));
    rig_crest(m,orbit,1.25f,gold);
    rig_crest(m,joint(orbit,V3(0,0,0),V3(LEAF_PI/2,0,0)),1.36f,cyan);
    if(c->combat_stage>0)
        rig_crest(m,joint(orbit,V3(0,0,0),V3(0,0,LEAF_PI/2)),1.52f,gold);
    for(int side=-1;side<=1;side+=2)
        E(orbit,V3(side*1.24f,0,0),V3(.16f,.16f,.16f),cyan);
    B(orbit,V3(0,1.27f,0),V3(0,1.72f,0),.16f,.006f,gold);
}
#undef J
#undef E
#undef B
#undef H

static bool authored_beast(Mesh *m,const Creature *c,ModelRoot root,float t,float speed,bool lite,FoePose pose) {
    float crouch=pose.crouch,lunge=pose.lunge;
    BeastJoint world={root.origin,vmul(rotate_y(V3(1,0,0),root.yaw),root.scale),V3(0,root.scale,0),
                                  vmul(rotate_y(V3(0,0,1),root.yaw),root.scale),lite};
    switch(c->species) {
    case LANTERN_MOTH: rig_moth(m,world,t,crouch,lunge); break;
    case BRIAR_MAW: rig_briar(m,world,t,crouch,lunge); break;
    case PAPER_MANTIS: rig_mantis(m,world,c,t,speed,crouch,lunge); break;
    case GLASS_WISP: rig_glass(m,world,t,crouch); break;
    case ARCHIVE_WARDEN: rig_warden(m,world,c,t,speed,crouch,lunge); break;
    case RED_SENTINEL: rig_sentinel(m,world,c,t,speed,crouch,lunge); break;
    case ASTRONOMER: rig_astronomer(m,world,c,t,crouch); break;
    case REDACTOR: rig_redactor(m,world,c,t,speed,crouch,lunge); break;
    default: return false;
    }
    return true;
}
