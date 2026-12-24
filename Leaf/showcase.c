#include "precision.h"
#include "showcase.h"
#include "forge.h"
#include "solid.h"
#include "foundry.h"
#include "organic.h"
#include "painting.h"
#include "surface.h"
#include "grammar.h"
#include "profile.h"
#include <string.h>

static const char *names[]={"Hollow clay chalice","Pierced shrine screen","Brass torus knot",
    "Curved roof shell","Asymmetric jade sculpt","Petal array","Painted moonstone","Grammar-built arcade","Enamel sun seal","Fluted spiral horn","Beveled machine gear","Carved fluted column","Staggered masonry panel"};
int leaf_showcase_count(void){return (int)(sizeof names/sizeof names[0]);}
const char *leaf_showcase_name(int i){return i>=0&&i<leaf_showcase_count()?names[i]:"Unknown";}
static bool ground(Mesh *m){
    ForgeStep step={.op=FORGE_GROUND};return forge_mesh(m,m,&step,1);
}
static bool chalice(Mesh *m){
    SolidGraph g;solid_graph_init(&g);
    Color clay=RGB(.63f,.32f,.19f),gold=RGB(.80f,.52f,.23f);
    SolidId foot=solid_move(&g,solid_cylinder(&g,.43f,.12f,.06f,gold),V3(0,.14f,0));
    SolidId stem=solid_move(&g,solid_ellipsoid(&g,V3(.20f,.45f,.20f),clay),V3(0,.49f,0));
    SolidId bowl=solid_move(&g,solid_ellipsoid(&g,V3(.76f,.65f,.76f),clay),V3(0,1.04f,0));
    SolidId joined=solid_union(&g,solid_union(&g,foot,stem,.12f),bowl,.18f);
    SolidId hollow=solid_move(&g,solid_ellipsoid(&g,V3(.61f,.69f,.61f),RGB(.83f,.53f,.31f)),V3(0,1.37f,0));
    SolidId cup=solid_subtract(&g,joined,hollow,.026f);
    /* Level the mouth so the thin inner/outer ellipsoids do not meet at
       a razor edge. A rounded thrown lip is a separate smooth CSG join. */
    cup=solid_intersect(&g,cup,solid_plane(&g,V3(0,1,0),1.34f,clay),.014f);
    SolidId rim=solid_move(&g,solid_torus(&g,.645f,.042f,gold),V3(0,1.34f,0));
    cup=solid_union(&g,cup,rim,.026f);
    if(!solid_mesh(m,&g,cup,(Bounds){V3(-.92f,-.05f,-.92f),V3(.92f,1.84f,.92f)},44))return false;
    LeafSurface wax=*leaf_surface_preset("lacquer");wax.roughness=.62f;wax.specular=.22f;
    mesh_surface_range(m,0,&wax,false);return ground(m);
}
static bool shrine_screen(Mesh *m){
    LeafContour panel={0},holes[2]={{0}};
    bool ok=contour_round_rect(&panel,2.8f,3.f,.16f,6)&&
        contour_arch(&holes[0],1.27f,1.72f,28)&&
        contour_transform(&holes[0],&holes[0],1,1,0,0,-.36f)&&
        contour_circle(&holes[1],.25f,36)&&contour_transform(&holes[1],&holes[1],1,1,0,0,.99f)&&
        foundry_extrude(m,&panel,holes,2,.21f,true,RGB(.61f,.47f,.32f));
    contour_free(&panel);contour_free(&holes[0]);contour_free(&holes[1]);
    if(!ok)return false;
    LeafPaint grain={.kind=LEAF_PAINT_NOISE,.a=RGB(.4f,.28f,.23f),.b=RGB(.83f,.66f,.46f),.scale=3.5f,.octaves=3,.seed=17};
    if(!mesh_paint_apply(m,&grain,LEAF_PAINT_MULTIPLY,LEAF_UV_BOX,V3(0,0,0),V3(2.8f,3,.21f)))return false;
    mesh_surface_range(m,0,leaf_surface_preset("wood"),false);return ground(m);
}
static bool knot(Mesh *m){
    ForgePrimitive a={.kind=FORGE_TORUS_KNOT,.size=V3(1.5f,.125f,0),
        .color=RGB(.81f,.56f,.22f),.p=2,.q=3,.segments=160,.sides=16};
    ForgeStep s[]={{.op=FORGE_TURN,.value=V3(.76f,0,.11f)},{.op=FORGE_GROUND}};
    if(!forge_build(m,a,s,2))return false;
    mesh_surface_range(m,0,leaf_surface_preset("gold"),false);return true;
}
static bool roof(Mesh *m){
    Vec3 controls[4][4];
    for(int j=0;j<4;j++)for(int i=0;i<4;i++){
        float u=(float)i/3,v=(float)j/3;
        controls[j][i]=V3(-1.45f+2.9f*u,.24f+1.3f*(1-fabsf(2*u-1))+
            .27f*powf(fabsf(2*v-1),3),-1.1f+2.2f*v);
    }
    if(!foundry_bezier_shell(m,controls,32,20,.13f,RGB(.42f,.30f,.29f)))return false;
    LeafSurface tiles=*leaf_surface_preset("cobble");tiles.amount=.22f;
    mesh_surface_range(m,0,&tiles,true);return ground(m);
}
static bool jade(Mesh *m){
    AnatomyStation st[]={{0,.24f,.19f,0,0},{.26f,.42f,.32f,-.04f,.01f},
        {.62f,.76f,.44f,-.08f,-.06f},{1.04f,.63f,.53f,.08f,.03f},
        {1.44f,.34f,.29f,.21f,.06f},{1.90f,.24f,.25f,.12f,-.06f},
        {2.10f,.12f,.14f,.06f,-.08f}};
    LeafPaint stops={.kind=LEAF_PAINT_GRADIENT,.a=RGB(.12f,.46f,.39f),.b=RGB(.62f,.81f,.59f),
        .axis=V3(0,1,0),.low=0,.high=2.1f};
    if(!mesh_anatomy_loft(m,st,sizeof st/sizeof st[0],36,8,leaf_paint_callback,&stops))return false;
    LeafSurface glaze=*leaf_surface_preset("jade");glaze.roughness=.45f;glaze.reflection=.25f;
    mesh_surface_range(m,0,&glaze,false);return ground(m);
}
static bool petals(Mesh *m){
    ForgePrimitive petal={.kind=FORGE_ELLIPSOID,.size=V3(.21f,.13f,.56f),.segments=24,.sides=12,
        .color=RGB(.88f,.45f,.55f)};
    ForgeStep s[]={{.op=FORGE_TURN,.value=V3(-.40f,0,0)},
                   {.op=FORGE_COPIES_Y,.value=V3(0,.28f,.73f),.count=9},
                   {.op=FORGE_GROUND}};
    if(!forge_build(m,petal,s,3))return false;
    mesh_surface_range(m,0,leaf_surface_preset("wax"),false);
    return true;
}
static bool moonstone(Mesh *m){
    ForgePrimitive primitive={.kind=FORGE_ICOSPHERE,.size=V3(1,0,0),.detail=3,.color=RGB(1,1,1)};
    ForgeStep s[]={{.op=FORGE_SCALE,.value=V3(1.1f,.72f,.94f)},{.op=FORGE_GROUND}};
    if(!forge_build(m,primitive,s,2))return false;
    LeafPaint base={.kind=LEAF_PAINT_NOISE,.a=RGB(.25f,.30f,.43f),.b=RGB(.74f,.67f,.82f),
        .scale=4.2f,.octaves=4,.seed=101};
    LeafPaint moss={.kind=LEAF_PAINT_SLOPE,.a=RGB(.30f,.34f,.46f),.b=RGB(.66f,.78f,.42f),
        .axis=V3(0,1,0),.low=.10f,.high=.92f};
    if(!mesh_paint_apply(m,&base,LEAF_PAINT_OVER,LEAF_UV_BOX,V3(0,0,0),V3(2,2,2))||
       !mesh_paint_apply(m,&moss,LEAF_PAINT_MULTIPLY,LEAF_UV_BOX,V3(0,0,0),V3(2,2,2))||
       !mesh_cavity_shade(m,.0001f,1.0f,.22f,.12f))return false;
    mesh_surface_range(m,0,leaf_surface_preset("stone"),false);return true;
}
static bool arcade(Mesh *m){
    LeafGrammar window={.kind=GRAMMAR_MODULE,.as.name="window"};
    LeafGrammar row[]={{.kind=GRAMMAR_MODULE,.as.name="pier"},
        {.kind=GRAMMAR_REPEAT,.as.repeat={2,2,&window}},
        {.kind=GRAMMAR_MODULE,.as.name="arch"},{.kind=GRAMMAR_MODULE,.as.name="pier"}};
    LeafGrammar rule={.kind=GRAMMAR_SEQ,.as.seq={row,4}};
    const LeafGrammarModule modules[]={{"pier",.65f,.45f,.85f},{"window",1.25f,1.10f,1.6f},{"arch",1.7f,1.4f,2.0f}};
    LeafGrammarLayout layout={0};
    if(!grammar_layout(&rule,modules,3,5.5f,74,8,&layout))return false;
    LeafOpening openings[3];size_t n=0;
    for(size_t i=0;i<layout.count;i++){
        LeafModuleSpan s=layout.spans[i];
        float x=s.start+s.width*.5f-2.75f;
        if(!strcmp(s.name,"window"))openings[n++]=(LeafOpening){OPENING_ROUND,x,.44f,s.width*.64f,s.width*.64f,24};
        if(!strcmp(s.name,"arch"))openings[n++]=(LeafOpening){OPENING_ARCH,x,-.22f,s.width*.72f,2.0f,28};
    }
    if(!geo_wall_panel(m,5.5f,3.1f,.28f,openings,n,RGB(.64f,.50f,.39f)))return false;
    mesh_surface_range(m,0,leaf_surface_preset("stone"),true);return ground(m);
}
static Vec3 horn_path(float u,void *unused){
    (void)unused; float a=u*2.75f+.15f;
    return V3(1.05f*cosf(a),.35f+u*2.1f,.55f*sinf(a));
}
static float horn_scale(float u,void *unused){(void)unused;return lerpf(1,.22f,u);}
static float horn_twist(float u,void *unused){(void)unused;return u*1.65f;}
bool leaf_showcase_indexed(LeafIndexedMesh *out,int i){
    if(!out||i<8||i>12)return false;
    if(i>=10){
        LeafIndexedMesh m={0};bool ok=i==10?
            precision_gear(&m,(LeafGearSpec){1.1f,.82f,.31f,.24f,.033f,20},RGB(.72f,.45f,.23f)):
            i==11?precision_fluted(&m,(LeafFlutedSpec){.48f,2.6f,.14f,.14f,12,24,72},RGB(.65f,.57f,.46f)):
            precision_masonry_panel(&m,(LeafMasonrySpec){2.8f,1.9f,.52f,.29f,.17f,.026f,.02f,42},RGB(.74f,.44f,.33f));
        if(!ok)return false;
        float low=m.vertices[0].vertex.position.y;
        for(size_t j=1;j<m.vertex_count;j++)low=fminf(low,m.vertices[j].vertex.position.y);
        for(size_t j=0;j<m.vertex_count;j++)m.vertices[j].vertex.position.y-=low;
        indexed_free(out);*out=m;return true;
    }
    LeafContour s={0},smooth={0};LeafIndexedMesh m={0};bool ok=false;
    if(i==8){
        /* Rounded eight-point outline, thick rolled enamel rim. */
        ok=contour_star(&s,1.25f,.96f,8)&&contour_smooth(&smooth,&s,5)&&
           profile_extrude(&m,&smooth,.34f,.085f,6,3,.72f,true,RGB(1,1,1));
    }else{
        ok=contour_star(&s,.43f,.37f,7)&&contour_smooth(&smooth,&s,4)&&
           profile_sweep(&m,&smooth,horn_path,(LeafSweepOptions){72,.72f,true,horn_scale,horn_twist},
                         RGB(1,1,1),NULL);
    }
    contour_free(&s);contour_free(&smooth);
    if(!ok){indexed_free(&m);return false;}
    Vec3 lo=m.vertices[0].vertex.position,hi=lo;
    for(size_t j=0;j<m.vertex_count;j++){
        Vec3 p=m.vertices[j].vertex.position;
        lo=V3(fminf(lo.x,p.x),fminf(lo.y,p.y),fminf(lo.z,p.z));
        hi=V3(fmaxf(hi.x,p.x),fmaxf(hi.y,p.y),fmaxf(hi.z,p.z));
        Vertex *v=&m.vertices[j].vertex;
        v->surface[0]=108;v->surface[1]=i==8?150:80;v->surface[3]=144;
        v->optics[0]=200;v->optics[1]=105;
    }
    Vec3 base=V3((lo.x+hi.x)*.5f,lo.y,(lo.z+hi.z)*.5f);
    for(size_t j=0;j<m.vertex_count;j++)m.vertices[j].vertex.position=vsub(m.vertices[j].vertex.position,base);
    indexed_free(out);*out=m;return true;
}
/* Engraved stylized flower and ring motif on a celadon ground. The same
   periodic scalar field drives pigment and the engraved normal map. */
static float seal_engraving(float u,float v,uint32_t seed){
    float x=u-floorf(u)-.5f,y=v-floorf(v)-.5f;
    float r=hypotf(x,y),a=atan2f(y,x);
    float petals=.205f+.095f*cosf(a*8.f);
    float flower=1-smoothstep(.008f,.023f,fabsf(r-petals));
    float circle=1-smoothstep(.006f,.022f,fabsf(r-.365f));
    float inner=1-smoothstep(.008f,.020f,fabsf(r-.085f));
    float small=1-smoothstep(.008f,.024f,fabsf(r-.41f)+.045f*fabsf(sinf(a*8)));
    float border=1-smoothstep(.015f,.032f,fabsf(r-.465f));
    float n=.5f+.5f*leaf_tile_noise(u,v,12,seed);
    return clampf(.24f+.18f*n+.67f*fmaxf(fmaxf(flower,circle),fmaxf(inner,fmaxf(small,border))),0,1);
}
bool leaf_showcase_maps(LeafMaterialMaps *out,int i){
    if(i<8||i>9)return false;
    TextureField cloud={.op=TEX_FBM,.period=5,.octaves=4,.seed=671},
        relief={.op=TEX_CUSTOM,.custom=seal_engraving,.seed=91},
        grain={.op=TEX_STRIPES,.x=7,.y=1,.softness=.28f,.variation=.12f},
        warp={.op=TEX_WARP,.a=&grain,.b=&cloud,.c=&cloud,.x=.075f},
        weight={.op=TEX_CONSTANT,.x=i==8?.96f:.72f},
        blend={.op=TEX_MIX,.a=&cloud,.b=i==8?&relief:&warp,.c=&weight},
        ao={.op=TEX_REMAP,.a=&blend,.x=.7f,.y=1.f},
        rough={.op=TEX_REMAP,.a=&cloud,.x=.29f,.y=.57f},
        metal={.op=TEX_CONSTANT,.x=i==8?.56f:.17f};
    TextureStop enamel[]={{0,RGB(.10f,.22f,.23f)},{.28f,RGB(.16f,.42f,.40f)},
        {.63f,RGB(.29f,.65f,.56f)},{.81f,RGB(.76f,.52f,.22f)},{1,RGB(.97f,.82f,.47f)}};
    TextureStop horn[]={{0,RGB(.23f,.10f,.13f)},{.30f,RGB(.40f,.22f,.25f)},
        {.60f,RGB(.69f,.38f,.30f)},{.84f,RGB(.90f,.67f,.38f)},{1,RGB(.98f,.85f,.59f)}};
    LeafMaterialRecipe r={&blend,i==8?&relief:&warp,&ao,&rough,&metal,i==8?enamel:horn,5,1.1f};
    return leaf_material_bake(out,&r,256,256);
}
bool leaf_showcase(Mesh *out,int i){
    if(!out||i<0||i>=leaf_showcase_count())return false;
    Mesh m={0};bool ok=false;
    switch(i){case 0:ok=chalice(&m);break;case 1:ok=shrine_screen(&m);break;case 2:ok=knot(&m);break;
        case 3:ok=roof(&m);break;case 4:ok=jade(&m);break;case 5:ok=petals(&m);break;case 6:ok=moonstone(&m);break;case 7:ok=arcade(&m);break;
        case 8:case 9:{LeafIndexedMesh asset={0};ok=leaf_showcase_indexed(&asset,i)&&indexed_to_mesh(&m,&asset);
            indexed_free(&asset);break;}
        case 10:case 11:case 12:{
            LeafIndexedMesh asset={0};
            ok=leaf_showcase_indexed(&asset,i)&&indexed_to_mesh(&m,&asset);
            indexed_free(&asset);
            if(ok)mesh_surface_range(&m,0,leaf_surface_preset(i==10?"iron":"stone"),false);
            break;
        }}
    if(!ok||m.failed||!m.count){mesh_free(&m);return false;}
    mesh_free(out);*out=m;return true;
}
