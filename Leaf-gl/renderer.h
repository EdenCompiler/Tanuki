#ifndef LEAF_GL_RENDERER_H
#define LEAF_GL_RENDERER_H
#include "../Leaf/model.h"
#include "../Leaf/lighting.h"
#include "../Leaf/indexed.h"
#include "../Leaf/shader.h"
#include "../Leaf/animation.h"
#include "../Leaf/reference_paint.h"
#include <stdint.h>
typedef void *(*GlProc)(const char *name);
typedef struct {
    uint32_t id;
    int count;
    uint32_t index,index_type;bool compact;
    size_t unique_count,upload_bytes;
    uint64_t revision;Vec3 minimum,maximum;
} GpuMesh;
typedef struct {GpuMesh *tiles,*lod_tiles;size_t count;float lod_cell;} GpuCluster;
typedef struct { uint32_t vertex, index; int count; } GpuIndexedMesh;
typedef struct { uint32_t maps[3]; float repeat, normal_strength; bool triplanar; } GpuMaterial;
enum { LEAF_CUSTOM_PIPELINES=16, LEAF_CUSTOM_TEXTURES=16 };
typedef struct {uint64_t key;uint32_t program,shadow;int locs[48],display[8],shadow_vp,shadow_time;} LeafCustomPipeline;
typedef struct {uint64_t key;GpuMaterial material;} LeafCustomTexture;
typedef enum { LEAF_CUSTOM_OPAQUE, LEAF_CUSTOM_ALPHA, LEAF_CUSTOM_GLOW } LeafCustomBlend;
typedef struct {
    float x, y, u, v;
    Color color;
} UiVertex;
typedef struct LeafDraw LeafDraw;
typedef struct LeafRigidCache LeafRigidCache;
typedef struct LeafRigidInstance LeafRigidInstance;
typedef struct {uint32_t vbo;UiVertex *copy;size_t count,capacity;bool valid;} LeafUiCache;
typedef struct {unsigned key;size_t first,count;} LeafUiRun;
enum { LEAF_RENDER_LIGHTS = 8, LEAF_PIGMENT_ZONES = 16 };
typedef struct {
    float exposure, contrast, saturation, vignette, grain;
    Color shadow_tint, highlight_tint;
} LeafColorGrade;
typedef struct {
    float position_radius[4], pigment_core[4], distance2;
} LeafPointLight;
typedef struct {
    LeafCustomPipeline custom_pipelines[LEAF_CUSTOM_PIPELINES];
    LeafCustomTexture custom_textures[LEAF_CUSTOM_TEXTURES];
    uint32_t scene_program,terrain_program,scene_active_program,terrain_lattice,mobile_forward_program,mobile_terrain_program,mobile_paint_texture,opaque_program,outline_program,reference_paint_texture;
    int mobile_forward_locs[48],mobile_display_locs[8],mobile_paint_location,mobile_terrain_locs[48],mobile_terrain_display[8],mobile_terrain_paint,opaque_locs[48],outline_locs[48],opaque_display[8],outline_display[8];bool mobile_fast_active,mobile_sky_deferred;
    int terrain_lattice_location;bool authored_mobile,display_fused,display_ready,display_allowed;char gpu_name[48];
    int fused_scene_locs[8],fused_terrain_locs[8],fused_sky_locs[8];
    uint32_t timer_queries[4][4];uint8_t timer_pending[4];bool timer_active,timer_sample,timer_invalid[4];
    unsigned timer_lane,timer_phase,timer_frame,timer_serial[4],gpu_serial;uint8_t timer_used,timer_variant[4],gpu_variant;
    float gpu_time_ms,gpu_phase_ms[4];bool gpu_timing;int thermal_status;float thermal_headroom;unsigned mobile_pressure,mobile_shader_mode;bool mobile_shader_probe_done;
    unsigned transient_discards;
    int scene_general_locations[48],scene_terrain_locations[48];bool scene_shadow_active;
    uint32_t ui_program, sky_program, scene_vbo, ui_vbo, font_texture;
    int scene_reference_paint,scene_reference_available;
    int scene_mvp, scene_eye, scene_fog, scene_time, scene_water, scene_light, scene_terrain,
        scene_quality, scene_haze, scene_fx, scene_viewport, scene_outline, sky_quality, sky_fog,
        sky_time, sky_light, ui_size, ui_font;
    int scene_native_grade, scene_mapped, scene_albedo, scene_normal_map, scene_orm, scene_map_repeat, scene_normal_strength;
    int sky_origin, sky_forward, sky_right, sky_up, sky_cloud, scene_season;
    int scene_sun, sky_sun;
    LeafAtmosphere atmosphere;
    bool source_atmosphere,linear_scene_active;
    int scene_authored,scene_linear,scene_sun_color,scene_ambient_color,scene_fog_layer,scene_source_density,scene_source_exposure;
    int sky_authored,sky_linear,sky_sun_color,sky_horizon,sky_zenith,sky_clouds,sky_celestial,sky_source_exposure;
    int post_linear,bloom_linear,post_source_art,post_source_viewport,post_focus,post_shock,post_bloom_far,post_bloom_far_weight;
    float photo_focus[2],photo_shock[4];
    bool post_hdr,bloom_source_exact;
    float moon_time,source_flash;
    Vec3 sun_direction; /* zero selects the engine default; game may set an authored sun */
    float season_weights[4]; /* spring/summer/autumn/winter */
    float cloud_amount; /* local atmosphere: 0 clear, 1 dense rain/snow */
    int scene_zones, scene_zone_patches, scene_blighter, sky_blighter, post_grade, post_ink_shadow,
        post_ink_highlight, post_grain;
    LeafColorGrade grade;
    Color photo_tint; /* zero alpha selects neutral */
    float photo_radial,photo_aberration;
    int post_photo_tint,post_photo_effect;
    /* Position x,z, current radius and cached camera-to-edge distance. */
    float pigment_zones[LEAF_PIGMENT_ZONES][4];
    Vec3 pigment_interest;
    int zone_count;
    bool blighted;
    int scene_lights, scene_light_pos, scene_light_pigment, scene_moonlight, sky_moonlight,
        post_moonlight;
    LeafPointLight point_lights[LEAF_RENDER_LIGHTS];
    Vec3 light_interest;
    int light_count, light_limit;
    /* 0 = warm sunlight, 1 = indigo moonlight. */
    float moonlight;
    uint32_t shadow_program, shadow_fbo, shadow_texture, shadow_depth, screen_vbo;
    uint32_t post_program, post_fbo, post_texture, post_depth;
    int post_color, post_light, post_width, post_height;
    uint32_t bloom_program, bloom_fbo[4], bloom_texture[4];
    int bloom_source, bloom_axis, bloom_extract, post_bloom, post_bloom_strength, post_scene_texel,
        post_aa_strength,post_aa_only;
    /* 0 disables bloom (e.g. reduced flashes), otherwise scale 0..1. */
    float bloom_strength, aa_strength;
    bool low_aa, low_aa_active, low_illustration_grade;
    bool low_shadow; /* opt-in source 512-square shadow profile */
    int shadow_resolution, shadow_draws, shadow_triangles; /* optional native-resolution AA only, no bloom or grade */
    int scene_shadow, scene_shadow_vp, scene_shadow_step, shadow_vp_location,shadow_time,shadow_instanced;
    Mat4 vp, shadow_vp,cached_shadow_vp;
    uint64_t shadow_signature;unsigned shadow_cache_age,shadow_reuses;bool shadow_cache_valid;
    LeafDraw *commands;
    size_t command_count, command_capacity;
    Vertex *stream;
    size_t stream_count, stream_capacity;void *compact_stream;size_t compact_capacity;
    bool frame_active, immediate;
    bool mobile_direct, index_static;
    unsigned mobile_resolution_tier; /* 0 native; 1=87.5%, 2=75%. */
    unsigned mobile_graphics_profile;
    uint32_t mobile_fbo,mobile_texture,mobile_depth,mobile_resolve_program;
    int mobile_width,mobile_height,mobile_color;
    bool mobile_scaled;
    uint32_t stream_vbos[3];unsigned stream_lane;
    size_t scene_upload_bytes,static_vertex_count,static_unique_count;
    unsigned scene_uploads;
    bool instancing_supported;
    int scene_instanced;
    uint32_t instance_vbos[3];
    LeafRigidCache *rigid_cache;size_t rigid_count,rigid_capacity;
    LeafRigidInstance *instances;size_t instance_count,instance_capacity;
    size_t rigid_instances,rigid_vertices,lod_triangles_saved;
    unsigned scenery_triangles,scenery_budget,scenery_culled;
    Vec3 eye;
    Color fog;
    float time, light;
    /* Zero selects the ordinary 57-degree view. Cinematic overrides use radians. */
    float fov, shadow_extent; /* 0 = world default; small authored studio uses a tighter light box. */
    Vec3 forward, right, up;
    float ray_half_height, ray_half_width;
    int width, height;
    bool low_end;
    UiVertex *ui,*ui_uploaded;
    size_t ui_count,ui_cap,ui_uploaded_count,ui_uploaded_cap;
    bool ui_upload_valid,ui_failed;
    size_t ui_upload_bytes;unsigned ui_uploads,ui_reuses;
    LeafUiCache ui_cache[32];LeafUiRun ui_runs[32];unsigned ui_run_count;size_t ui_run_start;
    int draws, triangles;
    uint8_t glyph_left[256], glyph_width[256];
    /* 0 = entirely colorless world, 1 = full color; UI is independent. */
    float fog_density, saturation;
    int scene_saturation, sky_saturation, post_saturation;
} Renderer;
/* Load one source RGB atlas without changing the draw batching. */
bool renderer_reference_paint_load(Renderer *r,LeafPaintLoader loader,void *context);
bool renderer_init(Renderer *r, GlProc proc);
/* Low-end direct rendering with batched streaming, exact indexed static meshes and native HUD. */
void renderer_mobile_direct(Renderer *r,bool enabled);
/* Static local-space mesh, complete material, one transform/tint per instance. */
bool renderer_rigid_submit(Renderer *r,const Mesh *src,Transform transform,Color tint,const char *surface,float emission,float retention);
/* Utilize already-painted immutable geometry: 0=plain, 1=illustrated,
   2=actor outline, 3=hero outline and reference retention. */
bool renderer_rigid_prepainted(Renderer *r,const Mesh *source,Transform transform,Color tint,unsigned style);
void renderer_rigid_commit(Renderer *r);
/* Compile and link a caller-authored effect DSL at context initialization. */
bool renderer_init_effect(Renderer *r,GlProc proc,const char *source,LeafShader *diagnostic);
bool renderer_init_pipeline(Renderer *r,GlProc proc,LeafShaderSources sources,LeafShader *diagnostic);
bool renderer_init_pipeline_profile(Renderer *r,GlProc proc,LeafShaderSources sources,LeafShader *diagnostic,bool authored_mobile);
void renderer_destroy(Renderer *r);
void renderer_gpu_profile_begin(Renderer *r);
void renderer_gpu_profile_end(Renderer *r);
/* Submit before renderer_begin. Profiles retain respectively 2, 4, 8, 8
   nearest lights. Pigment RGB is intensity; alpha is emissive core radius. */
/* A blighted scene with no zones starts completely desaturated. Add
   growing/mature circles after clearing and before renderer_begin. */
void renderer_clear_pigment(Renderer *r, bool blighted, Vec3 interest);
bool renderer_add_pigment(Renderer *r, float x, float z, float current_radius);
void renderer_clear_lights(Renderer *r, Vec3 interest, int graphics_profile);
bool renderer_add_light(Renderer *r, Vec3 position, float radius, Color pigment);
/* Opt-in to the original scene-linear illustrated lighting pipeline. */
void renderer_set_atmosphere(Renderer *r,const LeafAtmosphere *atmosphere);
void renderer_begin(Renderer *r, int width, int height, Vec3 eye, Vec3 focus, Color fog, float time,
                    float light);
bool gpu_mesh_upload(GpuMesh *mesh, const Mesh *src);
void gpu_mesh_free(GpuMesh *mesh);
bool gpu_cluster_upload(GpuCluster *cluster,const Mesh *source,float cell_size);
void gpu_cluster_free(GpuCluster *cluster);
void renderer_cluster(Renderer *r,const GpuCluster *cluster,bool ink);
void renderer_scenery_chunk(Renderer *r,const GpuMesh *mesh,const GpuMesh *coarse,bool important);
/* GPU assets remain alive through renderer_ui_begin (deferred draw). GLES2
   uses 16-bit index buffers; large authoring meshes can be split by the caller. */
bool gpu_indexed_upload(GpuIndexedMesh *out,const LeafIndexedMesh *src);
void gpu_indexed_free(GpuIndexedMesh *mesh);
/* All three RGBA8 maps share power-of-two dimensions and tile seamlessly. */
bool gpu_material_upload(GpuMaterial *out,const uint8_t *albedo,const uint8_t *normal,
                         const uint8_t *orm,unsigned width,unsigned height,float repeat,float strength);
void gpu_material_free(GpuMaterial *mat);
void renderer_indexed(Renderer *r,const GpuIndexedMesh *mesh,const GpuMaterial *material);
/* Per-draw bounded, validated Leaf shader programs and triplanar maps. Returned
   handles are renderer-context-local, cached and freed with renderer_destroy. */
unsigned renderer_custom_pipeline(Renderer *,uint64_t key,LeafShaderSources,LeafShader *diagnostic);
const GpuMaterial *renderer_custom_texture_find(const Renderer *,uint64_t key);
const GpuMaterial *renderer_custom_texture_upload(Renderer *,uint64_t key,const uint8_t *albedo,const uint8_t *normal,const uint8_t *orm,unsigned width,unsigned height,float repeat,float strength);
void renderer_custom_mesh(Renderer *,const Mesh *,unsigned pipeline,const GpuMaterial *,LeafCustomBlend);
void renderer_draw(Renderer *r, const GpuMesh *mesh, bool water);
void renderer_terrain(Renderer *r, const GpuMesh *mesh);
void renderer_inked_mesh(Renderer *r,const GpuMesh *mesh);
void renderer_dynamic(Renderer *r, const Mesh *mesh, bool water);
void renderer_effects(Renderer *r, const Mesh *mesh);
/* Unlit ground pigment: alpha composited, never shaded as a magic effect. */
void renderer_ground_shadow(Renderer *r,const Mesh *mesh);
void renderer_ground_shadow_static(Renderer *r,const GpuMesh *mesh);
/* Request the silhouette pass even in the economical profile. */
void renderer_illustrated(Renderer *r,const Mesh *mesh);
void renderer_character_ink(Renderer *r,const Mesh *mesh,bool hero);
/* Original Leaf shell/glow additive pass, separate from smoke and water. */
void renderer_magic_glow(Renderer *r,const Mesh *mesh);
void renderer_shell(Renderer *r,const Mesh *mesh);
void renderer_vortex(Renderer *r,const Mesh *mesh);
void renderer_flat_glow(Renderer *r,const Mesh *mesh);
void renderer_atlas_particles(Renderer *r,const Mesh *mesh);
void renderer_spell_volume(Renderer *r,const Mesh *mesh);
void renderer_ui_begin(Renderer *r);
/* End a contiguous ordered UI layer with a stable semantic cache key. */
void renderer_ui_checkpoint(Renderer *r,unsigned key);
bool renderer_ui_append(Renderer *r,const UiVertex *vertices,size_t count);
void ui_rect(Renderer *r, float x, float y, float w, float h, Color c);
void ui_gradient(Renderer *r, float x, float y, float w, float h, Color a, Color b, Color c,
                 Color d);
void ui_round(Renderer *r, float x, float y, float w, float h, float radius, Color c);
void ui_stroke(Renderer *r, float x1, float y1, float x2, float y2, float width, Color c);
void ui_solid_triangle(Renderer *r, float x1, float y1, float x2, float y2, float x3, float y3,
                       Color c);
/* Reference Leaf: fixed 6/8-em advance and original atlas baseline. */
void ui_text_storybook(Renderer *r, float x, float y, float size, const char *text, Color c, bool display);
void ui_text_mono(Renderer *r, float x, float y, float size, const char *text, Color c);
void ui_text_handwriting(Renderer *r, float x, float y, float size, const char *text, Color color);
float ui_handwriting_width(Renderer *r, float size, const char *text);
float ui_text_width(Renderer *r, float size, const char *text);
void ui_text(Renderer *r, float x, float y, float size, const char *text, Color c);
void renderer_ui_end(Renderer *r);
bool renderer_capture(Renderer *r, const char *ppm);
#endif
