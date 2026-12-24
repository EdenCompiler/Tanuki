#ifndef TANUKI_MODELS_H
#define TANUKI_MODELS_H
#include "world.h"
#include "actor_pose.h"
bool model_fox_head(Mesh *m,ModelRoot root,Color fur,bool lite);
void model_character(Mesh *m, Species species, ModelRoot root, float time, float gait,
                     float casting, bool hostile, bool upright);
void model_building_view(Mesh *m, const Building *b, int floor);
bool model_resident(Mesh *m,const Creature *c,ModelRoot root,float t,float gait,bool speaking);
int resident_render_detail(float distance,float scale,bool low);
bool model_resident_motion(Mesh *m,const Creature *c,ModelRoot root,float t,ResidentPose pose,int detail);
bool model_resident_quality(Mesh *m,const Creature *c,ModelRoot root,float t,float gait,bool speaking,int detail);
typedef bool (*WildPartSink)(void *,const Mesh *,Transform,Color);
void model_wildlife_part_sink(WildPartSink sink,void *user);
void model_wildlife_cache_destroy(void);
const Mesh*model_source_wild_head_mesh(Species,int detail);
bool model_source_wildlife(Mesh*,Species,ModelRoot,float clock,float moving,float walk,int detail);
bool model_wildlife_detail(Mesh *m,const Creature *c,ModelRoot root,float t,float gait,int detail,const Terrain *terrain);
bool model_wildlife_terrain(Mesh *m,const Creature *c,ModelRoot root,float t,float gait,bool lite,const Terrain *terrain);
bool model_wildlife_quality(Mesh *m,const Creature *c,ModelRoot root,float t,float gait,bool lite);
bool model_wildlife(Mesh *m,const Creature *c,ModelRoot root,float t,float gait);
void model_building(Mesh *m, const Building *b, bool inside);
void model_tree(Mesh *m, ModelRoot root, Biome biome, uint32_t seed, int detail);
void model_opening_lantern(Mesh *m, ModelRoot r);
void model_puzzle_stone(Mesh *,ModelRoot,float time);
void model_puzzle_stone_base(Mesh *,ModelRoot);
void model_puzzle_stone_glow(Mesh *,ModelRoot,float time);
void model_moon_pool(Mesh *,ModelRoot,float time);
void model_stone_lantern_base(Mesh *m,ModelRoot r,float lit);
void model_stone_lantern_flame(Mesh *m,ModelRoot r,float time,float lit);
void model_stone_lantern(Mesh *m,ModelRoot r,float time,float lit);
void model_stone_lantern_roof(Mesh *m,ModelRoot r,Vec3 scale,Color color);
void model_shrine(Mesh *m, ModelRoot root, float time, int colours);
void model_shrine_base(Mesh *m,ModelRoot root);
void model_shrine_glow(Mesh *m,ModelRoot root,float time);
typedef struct {unsigned motes,flames,rings,wind,beam;float fade;} WeaveArt;
WeaveArt model_source_weave(Mesh *shell,Mesh *volume,const Field *f,const Terrain *terrain,float age,bool low,bool reduced);
void model_field(Mesh *m, const Field *f, float time);
typedef struct {float fade,radius,height;unsigned clouds,ribbons,material_bits,debris,smoke;} VortexArt;
VortexArt model_source_vortex(Mesh *paint,Mesh *cloud,Mesh *volume,Mesh *glow,
                              const Field *f,float age,Vec3 right,Vec3 up,bool low,bool reduced);
void model_atmospheric_view(Mesh *pigment,Mesh *volume,const Field *f,float time,Vec3 eye,bool low);
void model_field_view(Mesh *m, const Field *f, float time, Vec3 eye, bool low);
void model_field_quality(Mesh *m, const Field *f, float time, bool low);
void model_weave_lattice_view(Mesh *m,const Field *f,const Terrain *terrain,float time,
                            bool low,float completion,Vec3 player,Vec3 carrier,Vec3 up);
void model_weave_lattice(Mesh *m, const Field *f, const Terrain *terrain, float time,
                         bool low, float completion, Vec3 thread_origin);
bool model_loom_preview(Field *f, const char *source, Vec3 origin, float yaw,
                        const Terrain *terrain, float *completion);
void model_spell_particles(Mesh *m, const Game *g, Vec3 eye, Vec3 aim, Vec3 focus,
                           const char *source, School school, bool drawing, float motion,
                           bool low, bool reduced);
void model_spell_residue_view(Mesh *pigment,Mesh *volume,const Game *g,Vec3 focus,float range,bool low);
void model_spell_residue(Mesh *m, const Game *g, Vec3 focus, float range, bool low);
bool model_source_projectile(Mesh *body,Mesh *glow,const Projectile *shot,float time,bool low);
void model_projectile_view(Mesh *pigment,Mesh *volume,const Projectile *s,float time,bool low);
void model_projectile_quality(Mesh *m, const Projectile *s, float time, bool low);
void model_projectile(Mesh *m, const Projectile *s, float time);
void model_loom(Mesh *m, ModelRoot root, float time, float activity);
void model_loom_animated(Mesh *m,Vec3 eye,Vec3 aim,float fov,float time,bool casting,
                         bool programmer,const char *source,size_t caret,LeafRitualPose motion);
void model_loom_closeup(Mesh *m, Vec3 eye, Vec3 aim, float fov, float time, bool casting,
                        bool programmer, const char *source, size_t caret);
size_t model_mandala_animated(Mesh *m,ModelRoot root,float time,float activity,const char *source,
                              size_t caret,bool low,LeafRitualPose motion);
size_t model_mandala_parts(Mesh *m,ModelRoot root,float time,float activity,const char *source,size_t caret,bool low);
void model_mandala_quality(Mesh *m, ModelRoot root, float time, float activity,
                           const char *source, size_t caret, bool low);
void model_mandala_source(Mesh *m, ModelRoot root, float time, float activity,
                          const char *source, size_t caret);
void model_mandala(Mesh *m, ModelRoot root, float time, float activity);
float opening_walk_distance(float x, float z);
float opening_road_rise(float x,float z);
void model_opening_road(Mesh *m,const Terrain *t,Vec3 focus,float range);
void model_opening_road_profile(Mesh *m,const Terrain *t,Vec3 focus,float range,bool low);
void opening_pigments(float x, float z, float *wear, float *court);
void model_ground_shadow(Mesh *m,const Terrain *t,Vec3 p,float rx,float rz,float yaw,float alpha);
void model_opening_shadows(Mesh *m,const Terrain *t,Vec3 focus,float range,uint32_t seed);
bool opening_prop_blocks(const Terrain *terrain, Vec3 point, float radius);
/* The same generated scene feeds visual camera clearance, not player collision.
   Cache modest world-space boxes for tall opaque props, independent of frame rate. */
#define SCENERY_OCCLUDER_LIMIT 1024
typedef struct {Vec3 min,max;size_t first,count;Vec3 base_min,base_max;bool has_base;} SceneryOccluder;
typedef struct {SceneryOccluder boxes[SCENERY_OCCLUDER_LIMIT];size_t count;} SceneryOccluders;
typedef bool (*SceneryExclusion)(void *user,float x,float z,float radius);
bool model_scenery_chunk(Mesh *m,const Terrain *t,int cx,int cz,unsigned level,SceneryOccluders *o,SceneryExclusion exclusion,void *user);
void model_scenery_extras(Mesh *m,const Terrain *t,Vec3 p,float range,uint32_t seed,SceneryOccluders *o,SceneryExclusion exclusion,void *user);
void model_terrain_detail_filtered(Mesh *m,const Terrain *t,Vec3 p,float range,uint32_t seed,SceneryOccluders *o,SceneryExclusion exclusion,void *user);
void model_terrain_detail_occluders(Mesh *m,const Terrain *t,Vec3 p,float range,uint32_t seed,SceneryOccluders *occluders);
void model_terrain_detail(Mesh *m, const Terrain *t, Vec3 p, float range, uint32_t seed);
void model_ruin(Mesh *m, ModelRoot root, int theme, bool claimed);
void model_cave(Mesh *m, ModelRoot root, int theme, bool claimed);
void model_harbour(Mesh *m, ModelRoot root, int theme);

#endif
