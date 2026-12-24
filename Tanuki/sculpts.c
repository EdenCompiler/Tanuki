#include "../Leaf/mesh_pack.h"
#include "sculpts.h"
#include "../Leaf/mesh_bank.h"
#include "../Leaf/solid.h"
#include "../Leaf/shapes.h"
#include "../Leaf/organic.h"
#include "../Leaf/surface.h"
#include "../Leaf/forge.h"
#include "../Leaf/foundry.h"
#include "../Leaf/atelier.h"
#include <string.h>
#include <stdlib.h>

static const char *names[SC_COUNT]={"foundry-gate","foundry-arch-trim","foundry-crest","foundry-lattice",
    "foundry-lantern-cage","foundry-lotus","foundry-stone-foot","sculptor-moon-relief","sculptor-vine-panel",
    "sculptor-lantern-cap","sculptor-finial","sculptor-stone-base","creature-beast-body","creature-insect-body",
    "creature-cloth-body","creature-paw","creature-fist","creature-hoof","creature-boot","creature-wing",
    "organic-human-head","organic-hand-l","organic-hand-r","organic-leaf","village-gate","frontier-lantern",
    "organic-hare-body","organic-hare-ear","organic-bird-body","organic-hawk-body","organic-garden-tree","organic-wing-rest"};
const char *game_sculpt_name(GameSculpt id){return id>=0&&id<SC_COUNT?names[id]:"unknown";}
static const Color white={1,1,1,1};
static Transform transform(Vec3 p,Vec3 scale,float yaw){
    return (Transform){p,scale,quat_axis(V3(0,1,0),yaw)};
}
static bool arch(LeafContour *c,float w,float h,float bottom,unsigned seg){
    return contour_arch(c,w,h,seg)&&contour_transform(c,c,1,1,0,0,bottom+h*.5f);
}
static bool aperture(GameSculpt id,Mesh *out,bool lite){
    LeafContour outside={0},holes[6]={{0}};bool ok=false;size_t count=1;float depth=.14f;
    if(id==SC_GATE||id==SC_ARCH_TRIM){
        bool trim=id==SC_ARCH_TRIM;
        depth=trim?.13f:.72f;
        ok=arch(&outside,trim?7.25f:9.6f,trim?7.52f:8.3f,trim?.06f:0,lite?20:40)&&
           arch(holes,6.4f,7.1f,.18f,lite?20:40);
    }else if(id==SC_CREST){
        depth=.15f;ok=contour_circle(&outside,.52f,lite?24:40)&&contour_star(holes,.33f,.145f,5);
    }else if(id==SC_HALL_SCREEN){
        ok=contour_round_rect(&outside,3,2.12f,.12f,lite?2:4);
        count=6;
        for(int i=0;i<6&&ok;i++){
            ok=arch(holes+i,.64f,.78f,i%2?.05f:-.85f,lite?9:18)&&
               contour_transform(holes+i,holes+i,1,1,0,-.9f+(i/2)*.9f,0);
        }
    }else{
        depth=.04f;count=3;
        ok=contour_round_rect(&outside,.43f,.72f,.045f,lite?2:4)&&contour_star(holes,.145f,.070f,5)&&
           contour_ngon(holes+1,.074f,4)&&contour_transform(holes+1,holes+1,1,1,0,0,.23f)&&
           contour_ngon(holes+2,.074f,4)&&contour_transform(holes+2,holes+2,1,1,0,0,-.23f);
    }
    Mesh panel={0};
    if(ok)ok=foundry_extrude(&panel,&outside,holes,count,depth,true,white);
    contour_free(&outside);for(size_t i=0;i<count;i++)contour_free(holes+i);
    if(!ok){mesh_free(&panel);return false;}
    if(id==SC_LANTERN_CAGE){
        for(int i=0;i<6;i++){
            float a=LEAF_TAU*i/6;
            mesh_append_pose(out,&panel,transform(rotate_y(V3(0,0,.38f),a),V3(1,1,1),a),white);
        }
        mesh_free(&panel);return !out->failed;
    }
    mesh_free(out);*out=panel;return true;
}
static bool lotus(Mesh *out,bool lite){
    const float rows[][3]={{.035f,.010f,.18f},{.27f,.11f,.43f},{.31f,.31f,.61f},{.025f,.55f,.43f}};
    const float f[]={-1,-.34f,.34f,1};Vec3 g[4][4];
    for(int i=0;i<4;i++)for(int j=0;j<4;j++)
        g[i][j]=V3(rows[i][0]*f[j],rows[i][1]+.055f*fabsf(f[j]),rows[i][2]-.07f*f[j]*f[j]);
    Mesh petal={0};if(!foundry_bezier_shell(&petal,g,lite?4:8,lite?5:10,.045f,RGB(.86f,.47f,.58f)))return false;
    for(int i=0;i<6;i++)mesh_append_pose(out,&petal,transform(V3(0,0,0),V3(1,1,1),LEAF_TAU*i/6),white);
    mesh_free(&petal);return !out->failed;
}
static float ring_line(float x,float y,float r,float w,float h){
    float d=fmaxf(0,1-fabsf(hypotf(x,y)-r)/w);return h*d*d;
}
static float stroke(float x,float y,float ax,float ay,float bx,float by,float width,float height){
    Vec3 path[]={V3(ax,ay,0),V3(bx,by,0)};return relief_stroke(x,y,path,2,width,height);
}
static float moon_relief(float x,float y,void *user){
    (void)user;
    float outer=.39f-hypotf(x+.065f,y-.05f),inner=hypotf(x-.12f,y-.16f)-.34f;
    float h=.095f*smoothstep(0,.045f,fminf(outer,inner));
    h=fmaxf(h,ring_line(x,y,.57f,.027f,.065f));h=fmaxf(h,ring_line(x,y,.425f,.018f,.025f));
    for(int s=-1;s<=1;s+=2){
        Vec3 points[21];
        for(int i=0;i<=20;i++){float a=LEAF_PI*i/20;points[i]=V3(s*(.21f+.23f*cosf(a)),-.33f+.07f*sinf(2*a),0);}
        h=fmaxf(h,relief_stroke(x,y,points,21,.035f,.052f));
    }
    const float stars[][3]={{.27f,.33f,.085f},{.37f,.08f,.055f},{-.33f,.38f,.045f}};
    for(int i=0;i<3;i++){
        float a=stars[i][0],b=stars[i][1],r=stars[i][2];
        h=fmaxf(h,stroke(x,y,a-r,b,a+r,b,.023f,.055f));
        h=fmaxf(h,stroke(x,y,a,b-r,a,b+r,.023f,.055f));
    }
    /* Only the two nearest bead angles can contribute at this spacing. */
    float a=atan2f(y,x)/LEAF_TAU*24;
    for(int i=-1;i<=1;i++){float t=(roundf(a)+i)*LEAF_TAU/24;
        h=fmaxf(h,relief_stamp(x,y,.48f*cosf(t),.48f*sinf(t),.035f,.060f));}
    return h;
}
static float vine_relief(float x,float y,void *user){
    (void)user;
    float h=0;
    h=fmaxf(h,stroke(x,y,-.36f,-1.45f,.36f,-1.45f,.047f,.075f));
    h=fmaxf(h,stroke(x,y,.36f,-1.45f,.36f,1.45f,.047f,.075f));
    h=fmaxf(h,stroke(x,y,.36f,1.45f,-.36f,1.45f,.047f,.075f));
    h=fmaxf(h,stroke(x,y,-.36f,1.45f,-.36f,-1.45f,.047f,.075f));
    int k=(int)floorf((y+1.325f)/2.65f*72);
    for(int i=k-2;i<=k+2;i++)if(i>=0&&i<72){
        float a=-1.325f+2.65f*i/72,b=-1.325f+2.65f*(i+1)/72;
        h=fmaxf(h,stroke(x,y,.145f*sinf(4.8f*a),a,.145f*sinf(4.8f*b),b,.044f,.075f));
    }
    for(int i=0;i<8;i++){
        float yy=-1.07f+i*.31f,xx=.145f*sinf(4.8f*yy),s=i%2?-1:1;
        if(fabsf(y-yy)>.28f)continue;
        float tx=xx+s*.22f,ty=yy+.19f;
        Vec3 leaf[]={V3(xx,yy,0),V3(xx+s*.16f,yy+.04f,0),V3(tx,ty,0),V3(xx+s*.035f,yy+.16f,0),V3(xx,yy,0)};
        h=fmaxf(h,relief_stroke(x,y,leaf,5,.033f,.065f));
        h=fmaxf(h,stroke(x,y,xx,yy,tx,ty,.026f,.04f));
        h=fmaxf(h,relief_stamp(x,y,tx,ty,.045f,.07f));
    }
    return h;
}
static Color ramp(float t,const float *stops,const Color *colors,int n){
    if(t<=stops[0])return colors[0];
    for(int i=1;i<n;i++)if(t<=stops[i])return color_mix(colors[i-1],colors[i],clampf((t-stops[i-1])/(stops[i]-stops[i-1]),0,1));
    return colors[n-1];
}
static Color relief_paint(Vec3 p,Vec3 n,float u,float v,void *user){
    (void)n;(void)u;(void)v;bool vine=*(bool*)user;
    const float moon_z[]={-.10f,.002f,.025f,.095f},vine_z[]={-.1f,.003f,.035f,.075f};
    const Color moon[]={RGB(.23,.16,.21),RGB(.21,.32,.34),RGB(.72,.47,.22),RGB(1,.85,.48)};
    const Color leaves[]={RGB(.24,.13,.12),RGB(.35,.19,.14),RGB(.68,.42,.20),RGB(.97,.77,.41)};
    return ramp(p.z,vine?vine_z:moon_z,vine?leaves:moon,4);
}
static bool relief(Mesh *out,bool vine,bool lite){
    return vine?mesh_relief_panel(out,.86f,3.05f,.075f,lite?16:42,lite?54:144,vine_relief,relief_paint,&vine):
        mesh_relief_medallion(out,.62f,.095f,lite?48:144,lite?20:56,moon_relief,relief_paint,&vine);
}
static float roof_flute(float a,float y,void *user){(void)user;return cosf(12*a)*smoothstep(.02f,.12f,y)*(1-smoothstep(.33f,.47f,y));}
static bool lantern_cap(Mesh *out,bool lite){
    LeafLatheRing p[]={{0,0,true},{.48f,0,true},{.55f,.065f,true},{.51f,.14f,false},{.35f,.23f,false},
        {.22f,.34f,false},{.10f,.45f,false},{.10f,.50f,true},{0,.50f,true}};
    LeafIndexedMesh indexed={0};Mesh base={0};
    bool ok=indexed_lathe(&indexed,p,sizeof p/sizeof *p,lite?24:48,false)&&
        indexed_to_mesh(&base,&indexed)&&mesh_radial_relief(out,&base,roof_flute,NULL,.12f);
    indexed_free(&indexed);mesh_free(&base);if(!ok)return false;
    const float y[]={0,.065f,.13f,.34f,.50f};
    const Color colors[]={RGB(.85,.56,.25),RGB(.93,.68,.33),RGB(.32,.48,.44),RGB(.57,.71,.62),RGB(.96,.73,.34)};
    for(size_t i=0;i<out->count;i++)out->v[i].color=ramp(out->v[i].position.y,y,colors,5);
    mesh_surface_range(out,0,leaf_surface_preset("jade"),false);return true;
}
static Color finial_paint(Vec3 p,Vec3 n,float u,float v,void *user){
    (void)n;(void)u;(void)v;(void)user;return color_mix(RGB(.54,.32,.13),RGB(1,.85,.42),clampf(p.y/.60f,0,1));
}
static bool finial(Mesh *out,bool lite){
    const float rows[][4]={{0,.10f,.10f,0},{.09f,.16f,.16f,.12f},{.22f,.25f,.22f,.16f},
        {.43f,.14f,.12f,.09f},{.60f,.024f,.024f,0}};
    Vec3 pts[5*32];unsigned seg=lite?16:32;
    for(int i=0;i<5;i++)for(unsigned j=0;j<seg;j++){
        float a=j*LEAF_TAU/seg,f=1+rows[i][3]*cosf(8*a);
        pts[i*seg+j]=V3(rows[i][1]*f*sinf(a),rows[i][0],rows[i][2]*f*cosf(a));
    }
    bool ok=mesh_morph_loft(out,pts,5,seg,lite?3:5,true,finial_paint,NULL);
    if(ok)mesh_surface_range(out,0,leaf_surface_preset("gold"),false);return ok;
}
static float stone_noise(Vec3 p,const void *user){(void)user;return sinf(p.x*7+p.z*3)*.6f+cosf(p.y*8-p.z*4)*.4f;}
static bool stone(Mesh *out,bool base,bool lite){
    LeafIndexedMesh m={0};bool ok=leaf_unit_named(&m,"sphere")&&
        indexed_subdivide(&m,&m,lite?0:1)&&indexed_displace(&m,&m,stone_noise,NULL,.035f,.0001f);
    if(ok){
        Mat4 t=transform_matrix(transform(V3(0,.26f,0),V3(base?.92f:.72f,.26f,base?.92f:.72f),0));
        ok=indexed_transform(&m,&m,t)&&indexed_to_mesh(out,&m);
    }
    indexed_free(&m);if(ok){
        for(size_t i=0;i<out->count;i++)out->v[i].color=RGB(.58,.53,.49);
        mesh_surface_range(out,0,leaf_surface_preset("stone"),true);
    }return ok;
}
static const AnatomyStation beast[]={{-1.40,.08,.10,0,0},{-1.18,.61,.61,0,0},{-.72,.87,.83,0,.03},
    {-.16,.71,.76,0,.06},{.40,.86,.91,0,-.035},{.84,.76,.82,0,-.12},{1.13,.49,.54,0,-.26},{1.36,.06,.07,0,-.26}};
static const AnatomyStation insect[]={{-1,.045,.05,0,0},{-.90,.38,.32,0,0},{-.57,.86,.61,0,.03},
    {-.28,.82,.64,0,.02},{.02,.49,.37,0,0},{.37,.69,.49,0,.025},{.76,.57,.39,0,.035},{1,.04,.04,0,0}};
static const AnatomyStation cloth[]={{-1,.07,.07,0,0},{-.91,.82,.68,0,0},{-.67,.96,.74,0,-.04},
    {-.19,.72,.65,0,0},{.19,.75,.71,0,.035},{.55,.94,.76,0,.045},{.76,.89,.64,0,0},{.92,.52,.42,0,0},{1,.12,.11,0,0}};
static const AnatomyStation hoof[]={{-.72,.69,.70,0,.10},{-.57,.79,.82,0,.13},{.08,.61,.62,0,.04},{.52,.44,.46,0,-.10},{.68,.38,.40,0,-.12}};
static bool anatomy(Mesh *out,GameSculpt id,bool lite){
    const AnatomyStation *p=id==SC_BEAST_BODY?beast:id==SC_INSECT_BODY?insect:id==SC_CLOTH_BODY?cloth:hoof;
    size_t n=id==SC_CLOTH_BODY?9:id==SC_HOOF?5:8;
    if(!mesh_anatomy_loft(out,p,n,lite?12:32,lite?2:5,NULL,NULL))return false;
    if(id==SC_BEAST_BODY){
        Transform t={V3(0,0,0),V3(1,1,1),quat_axis(V3(1,0,0),LEAF_PI*.5f)};
        return mesh_transform(out,out,transform_matrix(t));
    }
    return true;
}
static SolidId ell(SolidGraph *g,Vec3 p,Vec3 r){return solid_move(g,solid_ellipsoid(g,r,white),p);}
static SolidId join(SolidGraph *g,SolidId a,Vec3 p,Vec3 r,float b){return solid_union(g,a,ell(g,p,r),b);}
static bool creature_solid(Mesh *out,GameSculpt id,int cells){
    SolidGraph g;solid_graph_init(&g);SolidId s=0;
    Bounds bounds={V3(-1.15f,-1.15f,-1.2f),V3(1.15f,1.15f,1.35f)};
    if(id==SC_PAW){
        s=ell(&g,V3(0,.03,-.13),V3(.73,.60,.61));s=join(&g,s,V3(0,.14,-.49),V3(.47,.48,.39),.095f);
        for(int i=0;i<4;i++)s=join(&g,s,V3(-.51f+i*.34f,-.13f,(i==0||i==3)?.45f:.63f),V3(.245,.39,.44),.095f);
    }else if(id==SC_FIST){
        s=ell(&g,V3(0,.05,-.08),V3(.70,.70,.68));s=join(&g,s,V3(-.56,-.09,.20),V3(.31,.46,.42),.09f);
        for(int i=0;i<4;i++)s=join(&g,s,V3(-.43f+i*.2867f,-.22,.40),V3(.26,.36,.38),.09f);
    }else if(id==SC_BOOT){
        s=ell(&g,V3(0,-.19,.30),V3(.64,.53,.88));s=join(&g,s,V3(0,.25,-.28),V3(.57,.63,.51),.10f);
    }else if(id==SC_HUMAN_HEAD){
        s=ell(&g,V3(0,.025,-.01),V3(.184,.222,.174));
        s=join(&g,s,V3(0,-.115,.022),V3(.148,.13,.142),.028f);
        s=join(&g,s,V3(0,-.171,.047),V3(.096,.065,.101),.028f);
        s=join(&g,s,V3(0,.009,.167),V3(.032,.065,.044),.028f);
        s=join(&g,s,V3(0,-.040,.184),V3(.046,.042,.052),.028f);
        for(int i=-1;i<=1;i+=2)s=join(&g,s,V3(i*.182f,-.018,-.018),V3(.044,.078,.045),.028f);
        for(int i=-1;i<=1;i+=2)s=solid_subtract(&g,s,ell(&g,V3(i*.079f,.027,.165),V3(.060,.034,.040)),.009f);
        bounds=(Bounds){V3(-.28,-.30,-.24),V3(.28,.31,.30)};
    }else{
        s=ell(&g,V3(0,-.20,.02),V3(.36,.40,.19));const float ends[]={-.80f,-.94f,-.91f,-.78f};
        for(int i=0;i<4;i++){
            float x=-.273f+i*.182f,y=ends[i];Vec3 p[]={V3(x,-.38,.025),V3(x*1.025f,y+.13f,.05),V3(x*1.04f,y,.08)};
            float rad[]={.103f,.075f,.065f};s=solid_union(&g,s,solid_chain(&g,p,rad,3,.021f,white),.07f);
        }
        Vec3 thumb[]={V3(-.27,-.12,.03),V3(-.43,-.35,.10),V3(-.48,-.51,.15)};float rad[]={.13f,.105f,.09f};
        s=solid_union(&g,s,solid_chain(&g,thumb,rad,3,.021f,white),.07f);
        s=solid_union(&g,s,solid_round_cone(&g,V3(0,.23,0),V3(0,-.04,0),.15f,.20f,white),.07f);
        bounds=(Bounds){V3(-.80,-1.20,-.4),V3(.7,.55,.45)};
    }
    if(!solid_mesh(out,&g,s,bounds,cells))return false;
    if(id==SC_HUMAN_HAND_R){
        Mat4 x=mat_identity();x.m[0]=-1;return mesh_transform(out,out,x);
    }
    return true;
}
static Vec3 leaf_path(float u,void *user){(void)user;return V3(0,.78f*u,.18f*u*u);}
static Vec3 leaf_section(float u,float a,void *user){
    (void)user;float s=sinf(LEAF_PI*u),w=.012f+.20f*s*(.93f+.07f*cosf(10*LEAF_PI*u));
    return V3(w*cosf(a),(.006f+.022f*s)*sinf(a),0);
}
static Color leaf_paint(Vec3 p,Vec3 n,float u,float v,void *user){
    (void)n;(void)u;(void)v;(void)user;
    float vein=1-smoothstep(.006f,.035f,fabsf(p.x));
    vein=fmaxf(vein,.46f*(1-smoothstep(.09f,.22f,fabsf(sinf(28*p.y+18*fabsf(p.x))-1))));
    return color_mix(RGB(.39,.61,.30),RGB(.75,.85,.49),vein);
}
/* The original organic sculpts: volumes are fused before tessellation.
   Pigment stays in local model coordinates, including the hare's belly and
   the hawk's feather mottling. High tier follows the R2 source resolution. */
typedef struct {Vec3 p,r;} OrganicLobe;
static const OrganicLobe wildlife_shapes[3][5]={
    {{{0,.012f,-.095f},{.245f,.235f,.350f}},{{0,.075f,.155f},{.175f,.235f,.230f}},
     {{0,.24f,.29f},{.205f,.205f,.195f}},{{0,.19f,.424f},{.135f,.095f,.12f}},{{0,.015f,-.405f},{.105f,.105f,.105f}}},
    {{{0,0,-.025f},{.191f,.178f,.315f}},{{0,.055f,.21f},{.133f,.15f,.17f}},{{0,.092f,.316f},{.144f,.142f,.147f}}},
    {{{0,-.02f,-.08f},{.235f,.222f,.35f}},{{0,.075f,.20f},{.17f,.19f,.18f}},{{0,.15f,.32f},{.152f,.156f,.17f}}}
};
static Color wildlife_paint(Vec3 p,Vec3 n,float u,float v,void *data){
    (void)n;(void)u;(void)v;int kind=*(int*)data;
    if(kind==0)return color_mix(RGB(.78,.67,.52),RGB(.98,.91,.78),
        fmaxf(1-smoothstep(-.22f,-.02f,p.y),fmaxf(.95f*smoothstep(.38f,.51f,p.z),1-smoothstep(-.49f,-.37f,p.z))));
    if(kind==1)return color_mix(RGB(.37,.53,.63),RGB(.90,.91,.83),
        fmaxf(.9f*(1-smoothstep(-.15f,-.01f,p.y)),smoothstep(.24f,.40f,p.z)));
    return color_mix(RGB(.35,.24,.16),RGB(.91,.77,.57),(1-smoothstep(-.16f,.01f,p.y))*(.78f+.22f*cosf(p.x*53)));
}
static bool wildlife(Mesh *out,int kind,bool lite){
    SolidGraph g;solid_graph_init(&g);SolidId root=0;
    for(int i=0;i<(kind==0?5:3);i++){
        OrganicLobe p=wildlife_shapes[kind][i];
        root=i?join(&g,root,p.p,p.r,kind==0?.055f:.045f):ell(&g,p.p,p.r);
        if(!root)return false;
    }
    static const Bounds bounds[]={{{-.38,-.43,-.62},{.38,.53,.65}},{{-.27,-.26,-.43},{.27,.32,.54}},{{-.32,-.34,-.50},{.32,.40,.59}}};
    root=solid_paint(&g,root,wildlife_paint,&kind);
    return solid_mesh(out,&g,root,bounds[kind],lite?(kind==0?18:16):(kind==0?50:42));
}
static Vec3 hare_ear_path(float u,void *user){(void)user;return V3(.009f*u*u,.43f*u,-.055f*powf(u,1.25f));}
static Vec3 hare_ear_section(float u,float a,void *user){(void)user;
    float w=.012f+.063f*sinf(LEAF_PI*powf(u,.8f)),d=.009f+.035f*sinf(LEAF_PI*u);
    return V3(w*cosf(a),d*sinf(a),0);
}
static Color hare_ear_paint(Vec3 p,Vec3 n,float u,float v,void *user){
    (void)n;(void)u;(void)v;(void)user;
    float k=smoothstep(-.032f,.004f,p.z)*smoothstep(.025f,.10f,p.y)*
      (1-smoothstep(.32f,.40f,p.y))*(1-smoothstep(.025f,.055f,fabsf(p.x)));
    return color_mix(RGB(.78,.67,.52),RGB(.93,.62,.63),k);
}
static Color tree_paint(Vec3 p,Vec3 n,float u,float v,void *data){
    (void)n;(void)u;(void)v;(void)data;
    float k=leaf_fbm(p.x*4.5f+p.y*.6f,p.z*4.5f+p.y*1.6f,3);
    return color_mix(RGB(.45,.28,.18),RGB(.75,.52,.32),k);
}
static bool garden_tree(Mesh *out,bool lite){
    static const LeafArmatureNode nodes[]={
        {{0,.14,0},.25},{{.06,.75,.04},.20},{{-.08,1.41,.03},.16},{{.09,2,-.04},.12},{{.15,2.68,.02},.075},
        {{-.62,1.82,-.04},.10},{{-1.05,2.15,.15},.065},{{.65,1.63,.13},.12},{{1.01,2.02,.28},.075},
        {{.12,1.84,-.54},.10},{{.37,2.13,-.88},.066},{{.35,2.27,.31},.095},{{.65,2.51,.64},.064},
        {{-.42,2.17,.26},.10},{{-.62,2.48,.49},.064}};
    static const LeafArmatureEdge edges[]={{0,1},{1,2},{2,3},{3,4},{2,5},{5,6},{2,7},{7,8},{2,9},{9,10},{3,11},{11,12},{3,13},{13,14}};
    if(!mesh_armature(out,nodes,sizeof nodes/sizeof *nodes,edges,sizeof edges/sizeof *edges,.075f,lite?33:50,white,tree_paint,NULL))return false;
    Bounds bounds;if(!mesh_bounds(out,&bounds))return false;
    for(size_t i=0;i<out->count;i++)out->v[i].position.y-=bounds.min.y;
    mesh_plant_pigment(out,0,1,0);return true;
}
static Color bird_wing_paint(Vec3 p,Vec3 n,float u,float v,void *user){
    (void)n;(void)u;(void)v;(void)user;
    float k=smoothstep(-.03f,.02f,p.y)*(.15f+.7f*(1-smoothstep(.22f,.65f,p.x)))*(.5f+.5f*sinf(33*p.x+12*p.z));
    return color_mix(RGB(.34,.50,.62),RGB(.64,.77,.77),k);
}
static bool bird_wing(Mesh *out,bool lite){
    SolidGraph g;solid_graph_init(&g);
    SolidId root=ell(&g,V3(.22,0,-.025),V3(.285,.10,.135));
    root=solid_union(&g,root,solid_round_cone(&g,V3(.10,0,.012),V3(.66,0,-.09),.105f,.04f,white),.026f);
    const float x[]={.09,.17,.25,.33,.41,.49},tx[]={.18,.31,.44,.55,.63,.69},tz[]={-.19,-.24,-.27,-.25,-.20,-.13};
    for(int i=0;i<6;i++)root=solid_union(&g,root,solid_round_cone(&g,V3(x[i],0,-.055),V3(tx[i],0,tz[i]),.075f,.038f,white),.026f);
    root=solid_stretch(&g,root,V3(1,.64f,1));root=solid_paint(&g,root,bird_wing_paint,NULL);
    return solid_mesh(out,&g,root,(Bounds){V3(-.16,-.12,-.39),V3(.80,.12,.23)},lite?16:40);
}
bool game_sculpt_build(Mesh *out,GameSculpt id,bool lite){
    if(!out||id<0||id>=SC_COUNT)return false;
    Mesh m={0};bool ok=false;
    switch(id){
    case SC_GATE:case SC_ARCH_TRIM:case SC_CREST:case SC_HALL_SCREEN:case SC_LANTERN_CAGE:ok=aperture(id,&m,lite);break;
    case SC_LOTUS:ok=lotus(&m,lite);break;
    case SC_STONE_FOOT:case SC_STONE_BASE:ok=stone(&m,id==SC_STONE_BASE,lite);break;
    case SC_MOON_RELIEF:case SC_VINE_PANEL:ok=relief(&m,id==SC_VINE_PANEL,lite);break;
    case SC_LANTERN_CAP:ok=lantern_cap(&m,lite);break;
    case SC_FINIAL:ok=finial(&m,lite);break;
    case SC_BEAST_BODY:case SC_INSECT_BODY:case SC_CLOTH_BODY:case SC_HOOF:ok=anatomy(&m,id,lite);break;
    case SC_PAW:case SC_FIST:case SC_BOOT:case SC_HUMAN_HEAD:case SC_HUMAN_HAND_L:case SC_HUMAN_HAND_R:
        ok=creature_solid(&m,id,lite?20:36);break;
    case SC_WING:{
        LathePoint p[]={{0,0},{.16,.07},{.48,.30},{.68,.60},{.53,.86},{.22,1.10},{0,1.19}};
        ok=mesh_sculpted_profile(&m,p,7,lite?16:44,lite?2:4,.12f,5,.05f,0,.16f,NULL,NULL);break;}
    case SC_VILLAGE_GATE:case SC_FRONTIER_LANTERN:ok=game_scene_model(&m,id,lite,0);break;
    case SC_HARE_BODY:ok=wildlife(&m,0,lite);break;
    case SC_SONGBIRD_BODY:ok=wildlife(&m,1,lite);break;
    case SC_HAWK_BODY:ok=wildlife(&m,2,lite);break;
    case SC_HARE_EAR:ok=mesh_flex_sweep(&m,hare_ear_path,hare_ear_section,NULL,lite?12:24,lite?12:24,true,false,hare_ear_paint,NULL);break;
    case SC_GARDEN_TREE:ok=garden_tree(&m,lite);break;
    case SC_BIRD_WING:ok=bird_wing(&m,lite);break;
    case SC_ORGANIC_LEAF:ok=mesh_flex_sweep(&m,leaf_path,leaf_section,NULL,lite?12:32,lite?8:16,true,false,leaf_paint,NULL);break;
    default:break;
    }
    if(!ok||m.failed||!m.count){mesh_free(&m);return false;}
    mesh_free(out);*out=m;return true;
}
static Mesh cache[SC_COUNT][2],economy_cache[SC_COUNT][2];static bool economy_attempt[SC_COUNT][2],economy_sculpts;
void game_sculpt_economy(bool enabled){economy_sculpts=enabled;}
static const Mesh *game_sculpt_full(GameSculpt id,bool lite){
    if(id<0||id>=SC_COUNT)return NULL;
    Mesh *m=&cache[id][lite?1:0];
    if(m->count)return m;
    /* Reference poses with matching local coordinates. Keep procedural low
       tiers when the reference does not supply a truly low-detail mesh. */
    const char *source=NULL;
    if(lite){
        switch(id){
        case SC_LANTERN_CAGE:source="LITE-LANTERN-CAGE";break;
        case SC_LOTUS:source="LITE-LOTUS";break;
        case SC_MOON_RELIEF:source="LITE-MOON-RELIEF";break;
        case SC_VINE_PANEL:source="LITE-VINE-PANEL";break;
        case SC_LANTERN_CAP:source="LITE-LANTERN-CAP";break;
        case SC_FINIAL:source="LITE-FINIAL";break;
        case SC_STONE_BASE:source="LITE-STONE-BASE";break;
        case SC_HUMAN_HEAD:source="ORGANIC-HUMAN-HEAD-LOW";break;
        case SC_HUMAN_HAND_L:source="ORGANIC-HAND-L-LOW";break;
        case SC_HUMAN_HAND_R:source="ORGANIC-HAND-R-LOW";break;
        case SC_HARE_BODY:source="ORGANIC-HARE-BODY-LOW";break;
        case SC_SONGBIRD_BODY:source="ORGANIC-BIRD-BODY-LOW";break;
        default:break;
        }
    }else if(id!=SC_VILLAGE_GATE&&id!=SC_FRONTIER_LANTERN&&id!=SC_BIRD_WING)
        source=game_sculpt_name(id);
    if(source&&leaf_reference_mesh(source,m))return m;
    if(!game_sculpt_build(m,id,lite))return NULL;return m;
}
const Mesh *game_sculpt_mesh(GameSculpt id,bool lite){
    const Mesh *base=game_sculpt_full(id,lite);if(!base||!economy_sculpts)return base;
    /* Keep the existing bird-wing deformation cache topology intact;
       compact immutable sculpt assets, not animation correspondence. */
    if(id==SC_BIRD_WING||id==SC_VILLAGE_GATE||id==SC_FRONTIER_LANTERN)return base;
    unsigned k=lite?1:0;
    if(!economy_attempt[id][k]){
        economy_attempt[id][k]=true;
        leaf_mesh_reduce_relative(base,id==SC_HUMAN_HEAD?.035f:.065f,&economy_cache[id][k]);
    }
    return economy_cache[id][k].count?&economy_cache[id][k]:base;
}
/* A third tier for sub-pixel pads/knuckles in ink-foe encounters.
   Same smooth CSG tree, bounds and normals as detailed anatomy. */
static Mesh compact_digits[2];
const Mesh *game_sculpt_compact(GameSculpt id){
    if(id!=SC_PAW&&id!=SC_FIST)return game_sculpt_mesh(id,true);
    Mesh *m=&compact_digits[id==SC_FIST];
    if(!m->count&&!creature_solid(m,id,12))return game_sculpt_mesh(id,true);
    return m;
}
bool game_sculpt_part(Mesh *out,GameSculpt id,bool lite,ModelRoot root,Vec3 offset,Vec3 size,Color tint){
    const Mesh *m=game_sculpt_mesh(id,lite);if(!m)return false;
    mesh_append_pose(out,m,transform(model_point(root,offset),vmul(size,root.scale),root.yaw),tint);
    return !out->failed;
}
static bool scene_pose(const char *model,const AtelierPart *base,AtelierPart *resolved,void *context){
    (void)model;float time=*(float*)context;
    if(!strcmp(base->name,"lamp")){
        float pulse=.90f+.10f*sinf(time*.2f);
        resolved->tint=shade(resolved->tint,pulse);
        resolved->transform.scale=vmul(resolved->transform.scale,.98f+.02f*sinf(time*2));
    }
    return true;
}
static AtelierPart scene_part(const char *name,const char *asset,const char *surface,
                             Vec3 at,Vec3 scale,float yaw,Color color){
    return (AtelierPart){.name=name,.kind=ATELIER_MESH,.asset=asset,.surface=surface,
        .transform=transform(at,scale,yaw),.tint=color};
}
bool game_scene_model(Mesh *out,GameSculpt model,bool lite,float time){
    if(!out||!isfinite(time)||(model!=SC_VILLAGE_GATE&&model!=SC_FRONTIER_LANTERN))return false;
    Atelier db={0};
    AtelierSurface timber=atelier_surface(ATELIER_TIMBER),stone=atelier_surface(ATELIER_MATTE),
        glaze=atelier_surface(ATELIER_GOLD),paper=atelier_surface(ATELIER_PAPER);
    timber.pattern_amount=.10f;glaze.roughness=.48f;glaze.metalness=.26f;paper.emission=.72f;
    bool ok=atelier_material(&db,"timber",timber)&&atelier_material(&db,"stone",stone)&&
        atelier_material(&db,"glaze",glaze)&&atelier_material(&db,"paper",paper);
    const GameSculpt assets[]={SC_GATE,SC_ARCH_TRIM,SC_CREST,SC_MOON_RELIEF,SC_VINE_PANEL,
        SC_FINIAL,SC_STONE_BASE,SC_LANTERN_CAGE,SC_LOTUS,SC_LANTERN_CAP};
    for(size_t i=0;ok&&i<sizeof assets/sizeof *assets;i++){
        const Mesh *asset=game_sculpt_mesh(assets[i],lite);
        ok=asset&&atelier_mesh(&db,game_sculpt_name(assets[i]),asset);
    }
    Mesh unit[3]={{0}};const char *keys[]={"box","egg","cylinder"};
    for(int i=0;ok&&i<3;i++){
        LeafIndexedMesh indexed={0};
        ok=leaf_unit_named(&indexed,keys[i])&&indexed_to_mesh(unit+i,&indexed)&&atelier_mesh(&db,keys[i],unit+i);
        indexed_free(&indexed);
    }
    AtelierPart parts[15];size_t n=0;
    const Vec3 one=V3(1,1,1),zero=V3(0,0,0);
#define PART(N,A,S,P,H,Y,C) parts[n++]=scene_part(N,A,S,P,H,Y,C)
    if(model==SC_VILLAGE_GATE){
        PART("arch","foundry-gate","timber",zero,one,0,RGB(.52,.25,.37));
        PART("trim-front","foundry-arch-trim","timber",V3(0,0,.41),one,0,RGB(.78,.60,.37));
        PART("trim-back","foundry-arch-trim","timber",V3(0,0,-.41),one,0,RGB(.78,.60,.37));
        PART("plinth-l","box","stone",V3(-4.02,.20,0),V3(.86,.22,.58),0,RGB(.57,.50,.45));
        parts[n]=atelier_mirror_x(parts[n-1],"plinth-r",NULL,NULL,NULL);n++;
        PART("crest-front","foundry-crest","glaze",V3(0,7.73,.50),one,0,RGB(.90,.71,.37));
        PART("crest-back","sculptor-moon-relief","glaze",V3(0,7.73,-.50),one,LEAF_PI,white);
        PART("vine-l","sculptor-vine-panel","timber",V3(-4.14,2.12,.47),one,0,white);
        parts[n]=atelier_mirror_x(parts[n-1],"vine-r",NULL,NULL,NULL);n++;
        PART("vine-back-l","sculptor-vine-panel","timber",V3(-4.14,2.12,-.47),one,LEAF_PI,white);
        parts[n]=atelier_mirror_x(parts[n-1],"vine-back-r",NULL,NULL,NULL);n++;
        PART("finial-l","sculptor-finial","glaze",V3(-3.95,5.51,.30),V3(.74,.74,.74),0,white);
        parts[n]=atelier_mirror_x(parts[n-1],"finial-r",NULL,NULL,NULL);n++;
        PART("lantern-l","egg","paper",V3(-4,3.45,.63),V3(.28,.36,.28),0,RGB(1,.67,.35));
        parts[n]=atelier_mirror_x(parts[n-1],"lantern-r",NULL,NULL,NULL);n++;
    }else{
        PART("base","sculptor-stone-base","stone",zero,one,0,white);
        PART("post","cylinder","timber",V3(0,.35,0),V3(.12,2,.12),0,RGB(.34,.22,.15));
        PART("lamp","egg","paper",V3(0,2.62,0),V3(.34,.38,.34),0,RGB(1,.74,.32));
        PART("cage","foundry-lantern-cage","timber",V3(0,2.62,0),one,0,RGB(.43,.29,.20));
        PART("lotus","foundry-lotus","glaze",V3(0,2.14,0),one,0,RGB(.85,.68,.64));
        PART("cap","sculptor-lantern-cap","glaze",V3(0,2.99,0),one,0,white);
        PART("finial","sculptor-finial","glaze",V3(0,3.48,0),V3(.38,.38,.38),0,white);
    }
#undef PART
    AtelierModel recipe={game_sculpt_name(model),"stone",parts,n};
    if(ok)ok=atelier_model(&db,&recipe)&&atelier_bake_pose(out,&db,recipe.name,ATELIER_IDENTITY,scene_pose,&time,NULL);
    for(int i=0;i<3;i++)mesh_free(unit+i);return ok;
}
static Mesh wing_poses[2][2][9];
const Mesh *game_bird_wing(bool right,bool lite,float bend){
    int i=(int)lroundf(4+4*clampf(bend,-1,1));Mesh *m=&wing_poses[right][lite][i];
    if(m->count)return m;
    const Mesh *base=game_sculpt_mesh(SC_BIRD_WING,lite);if(!base)return NULL;
    if(right){
        const Mesh *left=game_bird_wing(false,lite,bend);Mat4 mirror=mat_identity();mirror.m[0]=-1;
        if(!left||!mesh_transform(m,left,mirror))return NULL;return m;
    }
    const Vec3 pivot=V3(.31,0,-.035);
    SkinBone bones[]={{V3(0,0,0),pivot},{pivot,V3(.64,.02,-.15)}};
    SkinBinding binding={0};if(!mesh_bind_skin(&binding,base,bones,2,2,3.2f,.07f))return NULL;
    Mat4 turn=transform_matrix((Transform){V3(0,0,0),V3(1,1,1),quat_axis(V3(0,0,1),.36f*(i-4)/4.f)});
    Mat4 a=mat_identity(),b=mat_identity();a.m[12]=pivot.x;a.m[13]=pivot.y;a.m[14]=pivot.z;
    b.m[12]=-pivot.x;b.m[13]=-pivot.y;b.m[14]=-pivot.z;
    Mat4 matrices[]={mat_identity(),mat_mul(a,mat_mul(turn,b))};
    bool ok=mesh_pose_skin(m,&binding,matrices,2);skin_binding_free(&binding);
    return ok?m:NULL;
}
void game_sculpt_destroy(void){for(int i=0;i<2;i++)mesh_free(&compact_digits[i]);for(int i=0;i<SC_COUNT;i++)for(int j=0;j<2;j++){mesh_free(&cache[i][j]);mesh_free(&economy_cache[i][j]);economy_attempt[i][j]=false;}economy_sculpts=false;
    for(int side=0;side<2;side++)for(int lite=0;lite<2;lite++)for(int i=0;i<9;i++)mesh_free(&wing_poses[side][lite][i]);}
