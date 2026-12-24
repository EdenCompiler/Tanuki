#ifndef TANUKI_APP_H
#define TANUKI_APP_H
#include "world.h"
#include "landmarks.h"
#include "camera.h"
#include "photo.h"
#include "workshop.h"
#include "editor.h"
#include "training.h"
#include "story.h"
#include "creative.h"
#include "settings.h"
#include "deeds.h"
#include "magic.h"
#include "mod_api.h"
#include "models.h"
#include "hero_models.h"
#include "railway.h"
#include "../Leaf/input.h"
#include "../Leaf/frame_plan.h"
#include "../Leaf-gl/renderer.h"
typedef enum {
    TITLE,
    SEED_SELECT,
    CHARACTER_SELECT,
    PLAY,
    PAUSE,
    GRIMOIRE,
    MAP,
    LEDGER,
    INVENTORY,
    MODS,
    OPTIONS,
    SKILLS,
    DIALOGUE,
    MARKET,
    FAITH,
    CRAFT,
    OUTFIT,
    RAIL_MENU,
    MOD_SPELLS,
    JOURNAL,
    EXTRAS,
    TRAINING_MENU,
    TRIAL_SELECT,
    SPELL_ARCHIVE,
    SPELL_NAME,
    SAVE_SLOTS,
    LOAD_SLOTS,
    GRAPHICS,
    AUDIO_OPTIONS,
    CONTROLS,
    PHOTO,
    MODEL_WORKSHOP,
    CREATIVE_TOOLS,
    LORE_VIEW,
    ACHIEVEMENTS,
    TRIAL_LOADOUT,
    MOD_LORE,
    INTRO_CINEMATIC,
    LESSON_SELECT,
    RIVAL_SELECT,
    FRONT_MENU,
    ARTIFACT_MENU,
    MOD_DIALOGUE,
    PILGRIMAGE_DIALOGUE,
    CREATIVE_SPAWN,
    PATTERNS,
    COMPENDIUM,
    WITNESS_CHOICE,
    MOD_SHOP,
    FOLK_DIALOGUE,
    WARDROBE,
    FORTRESS_MENU,
    STORY_CARD, CAMPAIGN_COMPLETE, MOD_STORY, MOD_LESSON_SELECT
} Screen;
typedef struct {
    GpuMesh gpu,water;
    int gx, gz,cells;
    uint32_t frame;
    bool live, fine;
} TerrainCache;
typedef struct {GpuMesh gpu,coarse;SceneryOccluder boxes[96];size_t occluder_count;int cx,cz;unsigned tier;uint32_t revision,last;bool live;} FloraChunk;
enum {FLORA_CHUNK_CAP=36};
typedef struct SideSession SideSession;
typedef struct {
    Game game;
    Terrain terrain;
    Railway railway;
    Renderer renderer;
    ModRegistry *mods;
    Mesh scratch, dynamic, water, fx_cloud, fx_shell;
    GpuMesh flora,flora_near,civic,mobile_lamps,mobile_static_props,mobile_shrine,mobile_ground_contact;
    int contact_x,contact_z;uint32_t contact_revision;bool contact_valid;
    uint64_t mobile_prop_signature;bool mobile_props_valid;float mobile_shrine_y;bool mobile_shrine_valid;
    GpuCluster flora_tiles,flora_near_tiles,civic_tiles;
    uint64_t mobile_lamp_signature;
    bool mobile_lamps_valid;
    GpuIndexedMesh forge_gpu;
    GpuMaterial forge_material;
    int forge_gpu_key;
    uint32_t civic_signature;
    int civic_x, civic_z, inside_building;
    TerrainCache chunks[36];
    FloraChunk flora_chunks[FLORA_CHUNK_CAP];unsigned active_flora_chunks,loaded_flora_chunks,chunk_uploads,active_terrain_chunks,terrain_uploads;
    uint32_t frame;
    int flora_x, flora_z, economy_turn;
    uint32_t flora_land_revision;
    SceneryOccluders flora_occluders,extra_occluders;
    Screen screen, options_back, menu_back, book_back;
    Settings settings;
    PlayMode mode;
    School editor_school;
    Species species;
    int selection, recipe, hud, visiting_town, talking_to, inventory_tab, rail_from;
    bool market_buy;
    float dialogue_reveal, dialogue_pause;
    char dialogue[512];
    char resident_intro[16][512];
    uint8_t resident_intro_count,resident_intro_page,resident_social_phase;
    uint8_t story_card_kind,story_card_page;
    bool resident_shop_open;
    bool debug, low_end, cheap_shadows, ptbr, show_keyboard, mobile, scene_ready, quit, editing;
    Input mobile_input; /* Last sampled touch state, used only for visual feedback. */
    float cast_motion, apparatus_clock, hero_idle, hero_hurt, source_hurt_at, hero_landing, hero_air, hero_glide, hero_talk_age;
    PokoContacts poko_contacts;
    ActorMotion actor_motion[MAX_CREATURES];
    LeafFrameLod actor_lod[MAX_CREATURES];
    LeafFrameStats actor_stats;
    bool actor_motion_ready;
    float actor_motion_clock;
    School cast_visual_school;
    char seed_text[9], source[SPELL_MAX_SOURCE], status[160], save_path[256];
    uint32_t chosen_seed;
    size_t caret;
    bool select_all, save_select, photo_capture, capture_clean;
    bool legacy_test_controls; /* recorded routes using pre-source C bindings */
    bool classic_visual_reference; /* stock pre-campaign camera fixture only */
    int trial_choice, trial_preset, workshop_model, archive_page, archive_bind, lore_selection;
    WorkshopView workshop;
    int journal_tab,history_filter;
    Training training;
    unsigned training_events;
    char training_cast_source[SPELL_MAX_SOURCE];
    int training_lesson,mod_lesson_page;
    char selected_mod_lesson[48];
    bool training_sequence, training_talk;
    uint8_t launch_story_kind,launch_difficulty;
    uint8_t cho_asks[8];
    int visiting_front, visiting_fortress, creative_spawn_group;
    const ModDialogue *mod_dialogue;
    int mod_shop_page;
    int folk_dialogue, folk_line;
    SourceFolkTalk source_talk;bool source_shop_active;
    bool ledger_research;
    int ledger_town;
    EditorHistory spell_history;
    PaletteTab palette_tab;
    int palette_selected;
    bool palette_focus, editor_check_valid, editor_check_cached, editor_trial_ran;
    School editor_check_school, editor_trial_school;
    char palette_query[48], editor_check_source[SPELL_MAX_SOURCE], editor_trial_source[SPELL_MAX_SOURCE];
    SpellError editor_check_error;
    char editor_trial_result[160];
    bool history_replaying, book_cast_selected;
    SideSession *side;
    RewindSnapshot rewind;
    const ModLore *mod_lore;
    bool cast_pending;
    float cast_wait,cast_wait_total,cast_recovery;
    School queued_school;
    char queued_source[SPELL_MAX_SOURCE];
    bool recovering_spell;
    SpellRecovery spell_recovery;
    School recovery_school;
    float recovery_number;
    char recovery_source[SPELL_MAX_SOURCE];
    PhotoMode photo;
    /* R38 retained vector atlas. The screen-space vertices are invalidated by
       exact layout, viewport, terrain/road revisions and discovery bitset. */
    struct {
        UiVertex *vertices;size_t count,capacity;
        float x,y,w,h,range;Vec3 anchor;
        uint32_t seed,land_revision,road_revision;
        uint64_t chart[DEED_CHART_WORDS];
        int width,height;bool full,sandbox,valid;
        unsigned rebuilds,hits;
    } atlas;
    float fps,present_fps,frame_sim_ms,frame_render_ms,frame_swap_ms,frame_build_ms,frame_submit_ms,frame_hud_ms;
    CameraRig camera;
    float camera_shake, intro_time;
    /* Visual-only interpolation; saved stage owns completed circles. */
    float pigment_stamp, pigment_clock;
    unsigned pigment_progress;
    int pattern_index, compendium_page;
    int spell_clipboard_request; /* 1 = copy, 2 = paste; platform consumes */
    char page_name[25];
} App;
bool app_init(App *a, GlProc gl, const char *save_path, bool mobile);
bool app_init_effect(App *a,GlProc proc,const char *save,bool mobile,const char *shader,LeafShader *diagnostic);
bool app_init_pipeline(App *a,GlProc proc,const char *save,bool mobile,LeafShaderSources shaders,LeafShader *diagnostic);
void app_destroy(App *a);
void app_update(App *a, const Input *input, float dt);
void app_editor_paste(App *a, School school, const char *source);
const char *app_spell_clipboard_source(const App *a, School *school);
void app_spell_clipboard_paste(App *a, School school, const char *source);
void app_render(App *a, int width, int height);
void app_start(App *a, PlayMode mode, Species species, uint32_t seed);
bool app_resume_autosave(App *a);
#endif
