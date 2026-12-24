#ifndef TANUKI_HERO_MODELS_H
#define TANUKI_HERO_MODELS_H
#include "../Leaf/animation.h"
#include "world.h"
#include "poses.h"
bool hero_models_init(void);
/* Seven source tail morphs, cached during model initialization. */
int poko_tail_pose_index(float phase,float wag,float curl);
const Mesh *poko_tail_pose_mesh(int index);
void hero_models_destroy(void);
void hero_models_economy(bool enabled);
void model_poko(Mesh *mesh, ModelRoot root, float time, float gait, float cast, float strike,
                float roll, bool talking);
void model_serpent_hero(Mesh *mesh, ModelRoot root, float time, float gait, float cast,
                        float strike, float roll, bool talking);
/* R9 wardrobe item indices: leaf/kasa/band/mask; bare/scarf/bell; gourd/lantern/none. */
/* Persistent world-space anchors in rear-left, rear-right, front-left,
   front-right order. Rendering state intentionally excluded from saves. */
typedef struct { Vec3 point,origin; bool stance; } PawContact;
typedef struct {
    PawContact feet[4];
    SourcePokoContacts source; /* independent R39 anchor history */
    Vec3 last_root;
    const Terrain *terrain;
    float phase,last_yaw,turn,lean,last_speed;
    bool ready,grounded;
} PokoContacts;
void poko_contacts_step(PokoContacts *rig,const Terrain *terrain,ModelRoot root,
                        Vec3 velocity,bool grounded,bool free_walk,float dt);
void poko_contacts_step_source(PokoContacts *rig,const Terrain *terrain,SourcePokoBody old,SourcePokoBody next,
                               float time,float dt,bool waterwalk,bool free_walk);
/* Additional native pose channels, separate from the gameplay timers. */
typedef struct {
    float air, vertical_speed, glide, landing, slash_progress, drum_progress, dodge_progress,stride,hurt,speed,talk_age,swim;
    unsigned combo;
    bool drumming, dodging, portable_loom, high_detail,has_stride,source_rig;
    uint8_t equipped[3]; /* same zero/default, recipe+1 encoding as Hero */
    const PokoContacts *contacts;
    const PokoPose *scripted_pose; /* optional immutable cinematic override */
    Vec3 *strike_contact; /* optional solved paw/wrist in world space */
} HeroMotion;
void model_poko_motion(Mesh *mesh, ModelRoot root, float time, float gait, float cast, float strike,
                       float roll, bool talking, const uint8_t outfit[3], float rest, float hurt,
                       HeroMotion motion);
void model_poko_animated(Mesh *mesh, ModelRoot root,float time,float gait,float cast,float strike,
                         float roll,bool talking,const uint8_t outfit[3],float rest,float hurt);
void model_poko_outfit(Mesh *mesh, ModelRoot root, float time, float gait, float cast, float strike,
                       float roll, bool talking, const uint8_t outfit[3]);
void model_serpent_hero_outfit(Mesh *mesh, ModelRoot root, float time, float gait, float cast,
                               float strike, float roll, bool talking, const uint8_t outfit[3]);
void model_serpent_grounded(Mesh *mesh, ModelRoot root, float time, float gait, float cast,
                            float strike, float roll, bool talking, const uint8_t outfit[3],
                            HeroMotion motion, HeightFn floor, const void *floor_ctx, bool grounded);
const char *hero_outfit_name(int slot, int value);
int hero_outfit_count(int slot);
void model_cho(Mesh *, ModelRoot, float time, float glow);
/* Split body and silk so the latter can be rendered as alpha geometry. */
void model_cho_body(Mesh *, ModelRoot, float time, float glow);
void model_cho_wings(Mesh *, ModelRoot, float time, float glow);
ModelRoot cho_orbit(Vec3 player, float time, bool drawing);
ModelRoot cho_arena_orbit(Vec3 player,float time,bool drawing);
void model_source_wisp(Mesh *,ModelRoot,float time,float calm,bool enemy,float swell);
void model_source_moth(Mesh *body,Mesh *glow,ModelRoot,float time,float perched);
void model_cho_source(Mesh *body,Mesh *glow,ModelRoot root,float time,float speaking_glow);
typedef bool (*FolkPartSink)(void *user,const Mesh *source,Transform transform,Color tint,const char *surface,float emission,float retention);
void hero_folk_part_sink(FolkPartSink sink,void *user);
typedef bool (*PokoPartSink)(void *,const Mesh *,Transform,Color);
void hero_poko_part_sink(PokoPartSink sink,void *user);
void model_bunbuku(Mesh *, ModelRoot, float time, float talk, float ajar);
void model_ume(Mesh *, ModelRoot, float time, float talk);
typedef enum { FOLK_GAMA, FOLK_KON, FOLK_DARUMA, FOLK_FUKURO } MarginFolk;
void model_margin_folk_pose(Mesh *, ModelRoot, MarginFolk, float time,float talk,bool lite);
void model_margin_folk(Mesh *, ModelRoot, MarginFolk, float time);
#endif
