#include "sculpts.h"
#include "quad_anatomy.h"
#include "../Leaf/shapes.h"
#include "../Leaf/atelier.h"
#include "../Leaf/showcase.h"
#include "../Leaf/surface.h"
#include "workshop.h"
#include "models.h"
#include "community.h"
#include "hero_models.h"
#include "bestiary.h"
#include "../Leaf/geometry.h"
#include "../Leaf/architecture.h"
#include <math.h>
#include <string.h>

void workshop_reset(WorkshopView *v) {
    *v = (WorkshopView){.spin = true,
                        .overlay = 1,
                        .low = {-1, 0, -1},
                        .high = {1, 2, 1},
                        .report_subject = -1,
                        .report_pose = -1};
}
const char *workshop_species_name(Species s) {
    const BeastSpec *b = beast_spec(s);
    if (b)
        return b->name;
    static const char *names[] = {"Tanuki",
                                  "Serpent",
                                  "Human",
                                  "Fox",
                                  "Deer",
                                  "Crane",
                                  "Wolf",
                                  "Wisp",
                                  "Guardian",
                                  "Otter",
                                  "Lantern Moth",
                                  "Briar Maw",
                                  "Paper Mantis",
                                  "Glass Wisp",
                                  "Archive Warden",
                                  "Red Sentinel",
                                  "Astronomer",
                                  "Redactor",
                                  "Imp",
                                  "Shell",
                                  "Spitter",
                                  "Dash",
                                  "Open Parenthesis",
                                  "Gama",
                                  "Kon",
                                  "Fukuro",
                                  "Daruma",
                                  "Hare",
                                  "Songbird",
                                  "Hawk",
                                  "Great Asterisk",
                                  "Kakko",
                                  "Comma",
                                  "Tilde",
                                  "Dagger",
                                  "Ampersand","Meadow Moth"};
    return (unsigned)s < sizeof names / sizeof names[0] ? names[s] : "Unknown";
}
const char *workshop_pose_name(int p) {
    static const char *names[] = {"Idle", "Walk", "Cast", "Strike", "Roll", "Sit", "Hurt", "Leap", "Fall", "Land", "Glide", "Right claw", "Left claw", "Tail spin", "Belly drum"};
    return names[p >= 0 && p < WORKSHOP_POSE_COUNT ? p : 0];
}
const char *workshop_light_name(int l) {
    static const char *names[] = {"Studio", "Day", "Dusk", "Night"};
    return names[l >= 0 && l < 4 ? l : 0];
}
const char *workshop_overlay_name(int o) {
    static const char *names[] = {"None", "Statistics", "Bounds", "Topology"};
    return names[o >= 0 && o < 4 ? o : 0];
}
void workshop_subject(Mesh *m, Species s, int pose, float time, const uint8_t outfit[3]) {
    ModelRoot root = {V3(0, 0, 0), 0, 1};
    float gait = pose == 1 ? .85f : 0, cast = pose == 2 ? .9f : 0, strike = pose == 3 ? .8f : 0,
          roll = pose == 4 ? .55f : 0;
    if (s == TANUKI)
        model_poko_motion(m,root,time,gait,cast,strike,roll,false,outfit,pose==5?1:0,pose==6?.8f:0,
            (HeroMotion){.air=pose==7||pose==8||pose==10,.vertical_speed=pose==7?6:-3,
             .landing=pose==9?.8f:0,.glide=pose==10?1:0,
             .combo=pose>=11&&pose<=13?pose-10:0,.slash_progress=.46f,
             .drumming=pose==14,.drum_progress=.39f,.dodging=pose==4,.dodge_progress=.42f,.high_detail=true});
    else if (s == SERPENT)
        model_serpent_hero_outfit(m, root, time, gait, cast, strike, roll, false, outfit);
    else if (beast_spec(s)) {
        Creature c = {
            .species = s, .alive = true, .hp = 100, .max_hp = 100, .attack = pose == 3 ? .4f : 0,.shield=s==ARCHIVE_WARDEN||s==REDACTOR};
        beast_model_quality(m,&c,root,time,gait,false);
    } else
        model_character(m, s, root, time, gait, strike, false, s == HUMAN);
}
/* Inspect the same resident rigs that towns actually instantiate, rather
   than exposing only unadorned generic wildlife in the model catalogue. */
typedef struct {const char *name;Species species;int town,job;bool handborn;} ResidentSample;
static const ResidentSample resident_samples[]={
    {"Sunreed / human smith",HUMAN,1,JOB_WORKSHOP,true},
    {"Whitepine / human trader",HUMAN,2,JOB_MARKET,true},
    {"Petalbrook / Handborn fox",FOX,0,JOB_MARKET,true},
    {"Petalbrook / Firstborn tanuki",TANUKI,0,JOB_HALL,false},
    {"Lotus / Handborn otter",OTTER,3,JOB_GARDEN,true},
    {"Lotus / Firstborn serpent",SERPENT,3,JOB_WELL,false},
    {"Lotus / serpentfolk",SERPENT,3,JOB_HALL,true},
    {"Goldgrain / Firstborn deer",DEER,4,JOB_GATE,false},
    {"Ironvale / Firstborn wolf",WOLF,5,JOB_WORKSHOP,false},
    {"Lotus / crane",CRANE,3,JOB_MARKET,false}
};
int workshop_resident_count(void) {return sizeof resident_samples/sizeof *resident_samples;}
const char *workshop_resident_name(int i) {return i>=0&&i<workshop_resident_count()?resident_samples[i].name:"Unknown";}
void workshop_resident_subject(Mesh *mesh,int i,int pose,float time) {
    if(i<0||i>=workshop_resident_count())return;
    const ResidentSample *s=&resident_samples[i];
    Creature c={.species=s->species,.town=s->town,.job=s->job,.sapient=true,.citizen=true,
      .alive=true,.hp=100,.max_hp=100,.handborn=s->handborn,.seed=4187u+(unsigned)i*157u,
      .phase=time*3,.appearance=(unsigned)i%5};
    float gait=pose==1?.85f:0;
    if(!model_resident(mesh,&c,(ModelRoot){V3(0,0,0),0,1},time,gait,pose==2))
        workshop_subject(mesh,s->species,pose,time,NULL);
}
void workshop_mod_subject(Mesh *m, const ModModel *model) {
    for (int i = 0; i < model->count; i++) {
        const ModPart p = model->parts[i];
        switch (p.shape) {
        case MOD_BOX:
            mesh_box(m, p.at, p.size, 0, p.color);
            break;
        case MOD_ELLIPSOID:
            mesh_ellipsoid(m, p.at, p.size, 0, 18, 9, p.color);
            break;
        case MOD_TUBE:
            mesh_tube(m, p.at, vadd(p.at, V3(0, p.size.y, 0)), p.size.x, p.size.z, 14, p.color);
            break;
        case MOD_ARCH:
            mesh_arch(m, (ModelRoot){p.at, 0, 1}, V3(0, 0, 0), p.size.x, p.size.y, .20f, p.size.z,
                      16, p.color);
            break;
        case MOD_ROOF:
            mesh_profile_roof(m, (ModelRoot){p.at, 0, 1}, p.size.x, p.size.z, p.size.y, ROOF_SWEPT,
                              p.color);
            break;
        case MOD_LEAF:
            mesh_leaf(m, (ModelRoot){p.at, 0, 1}, p.size.x, p.size.z, p.size.y, p.color);
            break;
        }
    }
    if (m->count) {
        Vec3 lo = m->v[0].position, hi = lo;
        for (size_t j = 1; j < m->count; j++) {
            Vec3 p = m->v[j].position;
            lo = V3(fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z));
            hi = V3(fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z));
        }
        Vec3 base = V3((lo.x + hi.x) * .5f, lo.y, (lo.z + hi.z) * .5f);
        for (size_t j = 0; j < m->count; j++)
            m->v[j].position = vsub(m->v[j].position, base);
    }
}
static Mesh atelier_lantern_cache[2];
void workshop_atelier_subject(Mesh *m, bool lit) {
    Mesh *cached = &atelier_lantern_cache[lit ? 1 : 0];
    if (!cached->count) model_stone_lantern(cached,(ModelRoot){V3(0,0,0),0,1},0,lit?.65f:0);
    mesh_append_pose(m, cached, ATELIER_IDENTITY, RGB(1, 1, 1));
}
/* Bake each closed example only once, then pose a copy for the Workshop.
   The exporter uses the same engine functions without the renderer. */
static Mesh modelling_cache[13];
static LeafModelCatalogue forge_catalogue;
static int mapped_ids[]={8,9};
static bool forge_model_factory(LeafIndexedMesh *out,void *context){
    return leaf_showcase_indexed(out,*(int*)context);
}
static bool forge_material_factory(LeafMaterialMaps *out,void *context){
    return leaf_showcase_maps(out,*(int*)context);
}
bool workshop_forge_asset(int index,const LeafIndexedMesh **mesh,const LeafMaterialMaps **maps){
    if(index<8||index>9||!mesh||!maps)return false;
    if(!forge_catalogue.count){
        for(int i=0;i<2;i++)if(!catalogue_register(&forge_catalogue,leaf_showcase_name(mapped_ids[i]),
                forge_model_factory,forge_material_factory,mapped_ids+i)){
            catalogue_destroy(&forge_catalogue);return false;
        }
    }
    const char *key=leaf_showcase_name(index);
    *mesh=catalogue_mesh(&forge_catalogue,key);*maps=catalogue_material(&forge_catalogue,key);
    return *mesh&&*maps;
}
int workshop_forge_count(void){return leaf_showcase_count();}
const char *workshop_forge_name(int i){return leaf_showcase_name(i);}
void workshop_forge_subject(Mesh *m,int i){
    if(i<0||i>=leaf_showcase_count()||i>=(int)(sizeof modelling_cache/sizeof *modelling_cache))return;
    Mesh *asset=&modelling_cache[i];
    if(!asset->count){
        if(i>=8&&i<=9){const LeafIndexedMesh *indexed;const LeafMaterialMaps *maps;
            if(!workshop_forge_asset(i,&indexed,&maps)||!indexed_to_mesh(asset,indexed))return;
        }else if(!leaf_showcase(asset,i))return;
    }
    mesh_append_pose(m,asset,ATELIER_IDENTITY,RGB(1,1,1));
}
static LeafModelCatalogue unit_catalogue;
static LeafIndexedMesh mapped_rock;
static LeafMaterialMaps rock_maps;
bool workshop_rock_asset(const LeafIndexedMesh **mesh,const LeafMaterialMaps **maps){
    if(!mesh||!maps)return false;
    if(!mapped_rock.vertex_count){
        LeafIndexedMesh m={0};Mesh soup={0};Bounds bounds;
        if(!leaf_unit_named(&m,"rock")||!indexed_to_mesh(&soup,&m)||!mesh_bounds(&soup,&bounds)){
            indexed_free(&m);mesh_free(&soup);return false;
        }
        mesh_free(&soup);
        Transform t={V3(-(bounds.min.x+bounds.max.x)*.5f,-bounds.min.y,-(bounds.min.z+bounds.max.z)*.5f),
            V3(1,1,1),{0,0,0,1}};
        bool ok=indexed_transform(&mapped_rock,&m,transform_matrix(t));indexed_free(&m);if(!ok)return false;
    }
    if(!rock_maps.albedo){
        TextureField large={.op=TEX_FBM,.period=3,.octaves=4,.seed=92},
            pits={.op=TEX_CELLS,.period=13,.seed=17},weight={.op=TEX_CONSTANT,.x=.35f},
            field={.op=TEX_MIX,.a=&large,.b=&pits,.c=&weight},
            rough={.op=TEX_CONSTANT,.x=.78f},ao={.op=TEX_REMAP,.a=&pits,.x=.58f,.y=1};
        TextureStop colors[]={{0,RGB(.20,.25,.25)},{.30,RGB(.29,.38,.38)},{.57,RGB(.57,.62,.61)},
            {.72,RGB(.77,.77,.68)},{1,RGB(.91,.87,.72)}};
        LeafMaterialRecipe recipe={&field,&pits,&ao,&rough,NULL,colors,5,1.3f};
        if(!leaf_material_bake(&rock_maps,&recipe,256,256))return false;
    }
    *mesh=&mapped_rock;*maps=&rock_maps;return true;
}
static char unit_key[64];
static Mesh unit_preview;
static int unit_preview_index=-1;
int workshop_unit_count(void){return LEAF_UNIT_COUNT;}
const char *workshop_unit_name(int index){const char *key=leaf_unit_name((unsigned)index,unit_key);return key?key:"unknown";}
void workshop_unit_subject(Mesh *m,int index){
    if(index<0||index>=LEAF_UNIT_COUNT)return;
    if(!unit_catalogue.count&&!leaf_unit_catalogue(&unit_catalogue))return;
    if(unit_preview_index!=index){
        const LeafIndexedMesh *asset=catalogue_mesh(&unit_catalogue,workshop_unit_name(index));
        if(!asset)return;
        Mesh model={0};Bounds bounds;
        if(!indexed_to_mesh(&model,asset)||!mesh_bounds(&model,&bounds)){mesh_free(&model);return;}
        /* Neutral painted clay, centered on the inspection stage. */
        Vec3 origin=V3(-(bounds.min.x+bounds.max.x)*.5f,-bounds.min.y,-(bounds.min.z+bounds.max.z)*.5f);
        Transform t={origin,V3(1,1,1),{0,0,0,1}};
        Color c=index==15?RGB(.86,.55,.43):index==16||index==17||index==20?RGB(.38,.65,.34):
            index==19?RGB(.58,.61,.70):index>=21?RGB(.76,.53,.37):RGB(.76,.65,.49);
        mesh_clear(&unit_preview);mesh_append_pose(&unit_preview,&model,t,c);mesh_free(&model);
        if(unit_preview.failed)return;
        unit_preview_index=index;
    }
    mesh_append_pose(m,&unit_preview,ATELIER_IDENTITY,RGB(1,1,1));
}
int workshop_sculpt_count(void){return SC_COUNT;}
const char *workshop_sculpt_name(int index){return game_sculpt_name(index);}
void workshop_sculpt_subject(Mesh *m,int index){
    if(index<0||index>=SC_COUNT)return;
    const Mesh *asset=game_sculpt_mesh(index,false);Bounds b;
    if(!asset||!mesh_bounds(asset,&b))return;
    /* A whole gate and a small carving are framed at their real dimensions
       (larger art is normalized only for the preview stage). */
    Vec3 extent=vsub(b.max,b.min);
    float size=fmaxf(extent.x,fmaxf(extent.y,extent.z));
    float scale=size<1.5f?2.f/fmaxf(size,.1f):size>4.f?3.5f/size:1;
    Vec3 p=vmul(V3(-(b.min.x+b.max.x)*.5f,-b.min.y,-(b.min.z+b.max.z)*.5f),scale);
    mesh_append_pose(m,asset,(Transform){p,V3(scale,scale,scale),{0,0,0,1}},RGB(1,1,1));
}
void workshop_destroy(void) {
    game_sculpt_destroy();
    quad_anatomy_destroy();
    catalogue_destroy(&forge_catalogue);
    catalogue_destroy(&unit_catalogue);
    mesh_free(&unit_preview);unit_preview_index=-1;
    indexed_free(&mapped_rock);leaf_material_free(&rock_maps);
    for(size_t i=0;i<sizeof modelling_cache/sizeof *modelling_cache;i++)mesh_free(&modelling_cache[i]);
    mesh_free(&atelier_lantern_cache[0]);
    mesh_free(&atelier_lantern_cache[1]);
}
int workshop_surface_count(void) {
    return (int)leaf_surface_count() + 1;
}
const char *workshop_surface_name(int surface) {
    const LeafSurface *s = surface > 0 ? leaf_surface_at((size_t)(surface - 1)) : NULL;
    return s ? s->name : "Its own";
}
void workshop_surface(Mesh *m, int surface) {
    const LeafSurface *s = surface > 0 ? leaf_surface_at((size_t)(surface - 1)) : NULL;
    if (s)
        mesh_surface_range(m, 0, s, true);
}
bool workshop_measure(WorkshopView *v, const Mesh *m, int subject) {
    if (!m || !m->count || m->failed)
        return false;
    Vec3 lo = m->v[0].position, hi = lo;
    for (size_t i = 1; i < m->count; i++) {
        Vec3 p = m->v[i].position;
        lo = V3(fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z));
        hi = V3(fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z));
    }
    v->low = lo;
    v->high = hi;
    v->triangles = m->count / 3;
    if (subject != v->report_subject || v->pose != v->report_pose || !v->report_valid) {
        v->report_valid = mesh_topology(m, 1e-4f, &v->topology);
        v->report_subject = subject;
        v->report_pose = v->pose;
    }
    return true;
}
void workshop_camera(const WorkshopView *v, Vec3 *eye, Vec3 *aim) {
    Vec3 centre = vmul(vadd(v->low, v->high), .5f), size = vsub(v->high, v->low);
    float radius = fmaxf(.3f, .5f * vlen(size)), fov = .62f;
    float distance = (v->gallery ? .94f : v->overlay == 3 ? 1.85f : 1.15f) * radius / sinf(fov * .5f);
    float yaw = v->gallery?v->gallery_yaw:v->spin?.45f*v->clock:.6f, pitch=v->gallery?v->gallery_pitch:.26f;
    Vec3 right = V3(cosf(yaw), 0, -sinf(yaw));
    float shift = v->gallery ? 0.f : (v->overlay == 3 ? .42f : .30f) * distance * tanf(fov * .5f) * 16 / 9;
    *aim = vsub(centre, vmul(right, shift));
    *eye = vadd(*aim, V3(distance * cosf(pitch) * sinf(yaw), distance * sinf(pitch),
                         distance * cosf(pitch) * cosf(yaw)));
}
void workshop_stage(Mesh *m, const WorkshopView *v) {
    static const Color floors[] = {
        {.68f, .66f, .70f, 1}, {.74f, .79f, .81f, 1}, {.56f, .40f, .43f, 1}, {.34f, .30f, .42f, 1}};
    Color floor = v->gallery ? RGB(.83f,.81f,.86f) : floors[v->light >= 0 && v->light < 4 ? v->light : 0];
    float radius = fmaxf(1.4f, .35f + .5f * fmaxf(v->high.x - v->low.x, v->high.z - v->low.z));
    mesh_box(m, V3(0, -.16f, 0), V3(60, .12f, 60), 0, floor);
    if (v->gallery) return;
    mesh_tube(m, V3(0, -.041f, 0), V3(0, -.002f, 0), radius, radius, 64, shade(floor, 1.18f));
    if (v->overlay != 2)
        return;
    const Vec3 lo = v->low, hi = v->high;
    Color edge = RGB(1, .85f, .40f);
    float r = .004f * fmaxf(1, vlen(vsub(hi, lo)));
    for (int j = 0; j < 8; j++) {
        Vec3 p = V3((j & 1) ? hi.x : lo.x, (j & 2) ? hi.y : lo.y, (j & 4) ? hi.z : lo.z);
        if (!(j & 1))
            mesh_tube(m, p, V3(hi.x, p.y, p.z), r, r, 5, edge);
        if (!(j & 2))
            mesh_tube(m, p, V3(p.x, hi.y, p.z), r, r, 5, edge);
        if (!(j & 4))
            mesh_tube(m, p, V3(p.x, p.y, hi.z), r, r, 5, edge);
    }
}
