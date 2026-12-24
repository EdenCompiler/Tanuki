#include "../Tanuki/reference_scenery.h"
#include "../Leaf/mesh_bank.h"
#include "../Tanuki/reference_terrain.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/soundscape.h"
#include "../Tanuki/journal.h"
#include "../Tanuki/chronicle.h"
#include "../Tanuki/land_use.h"
#include "../Tanuki/caravans.h"
#include "../Tanuki/hydrology.h"
#include "../Tanuki/water_magic.h"
#include "../Tanuki/kinetics.h"
#include "../Tanuki/economy.h"
#include "../Tanuki/refugees.h"
#include "../Tanuki/resources.h"
#include "../Tanuki/projectile_trace.h"
#include "../Tanuki/tactics.h"
#include "../Tanuki/elemental.h"
#include "../Tanuki/woodland.h"
#include "../Tanuki/foe_ai.h"
#include "../Tanuki/resident_mind.h"
#include "../Tanuki/life.h"
#include "../Tanuki/city.h"
#include "../Tanuki/roads.h"
#include "../Tanuki/matter_props.h"
#include "../Tanuki/room_doors.h"
#include "../Tanuki/room_contents.h"
#include "../Tanuki/ecology.h"
#include "../Tanuki/bestiary.h"
#include "../Tanuki/rivals.h"
#include "../Tanuki/combat.h"
#include "../Tanuki/room_plan.h"
#include "sdl_compat.h"
#include "../Tanuki/app.h"
#include "../Leaf/audio.h"
#include "../Tanuki/climate.h"
#include "../Tanuki/community.h"
#include "../Tanuki/encounters.h"
#include "../Tanuki/dungeons.h"
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* SDL supplies only platform I/O and the OpenGL context. Leaf owns all
   model, terrain, physics, animation, audio and game implementation. */
static const int scans[KEY_COUNT] = {82,  81, 80, 79, 40, 41, 42, 26, 4,  22, 7,  20, 8,  44, 225,
                                     224, 14, 16, 12, 43, 60, 62, 65, 66, 30, 31, 32, 33, 34, 35,
                                     6,   25, 63, 64, 13, 76, 74, 77, 58, 59, 61, 67, 68, 69, 19,
                                     21,  5,  10, 23, 29, 28, 11, 9,  24, 27, 39, 36, 37, 38};
static void poll(Input *in, bool editing) {
    bool old[KEY_COUNT];
    memcpy(old, in->down, sizeof old);
    memset(in, 0, sizeof *in);
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT)
            in->quit = true;
        if (e.type == SDL_TEXTINPUT && editing) {
            size_t n = strlen(in->text);
            strncat(in->text, e.text.text, sizeof in->text - n - 1);
        }
        if (e.type == SDL_MOUSEBUTTONDOWN) {
            in->click = true;
            in->mx = e.button.x;
            in->my = e.button.y;
            if (e.button.button == SDL_BUTTON_LEFT)
                in->attack = true;
            if (e.button.button == SDL_BUTTON_RIGHT)
                in->cast = true;
        }
        if (e.type == SDL_MOUSEMOTION) {
            in->mouse_dx += e.motion.xrel;
            in->mouse_dy += e.motion.yrel;
        }
    }
    int n;
    const Uint8 *key = SDL_GetKeyboardState(&n);
    for (int j = 0; j < KEY_COUNT; j++) {
        in->down[j] = scans[j] < n && key[scans[j]];
        in->pressed[j] = in->down[j] && !old[j];
    }
    if (!in->click) {
        int x, y;
        SDL_GetMouseState(&x, &y);
        in->mx = x;
        in->my = y;
    }
    if (!(SDL_GetMouseState(NULL, NULL) & 4))
        in->mouse_dx = in->mouse_dy = 0;
}
static bool read_shader_file(const char *path,char source[LEAF_SHADER_SOURCE_MAX],LeafShader *checked){
    FILE *f=fopen(path,"rb");
    if(!f){fprintf(stderr,"Cannot open shader %s\n",path);return false;}
    size_t n=fread(source,1,LEAF_SHADER_SOURCE_MAX,f);bool error=ferror(f);fclose(f);
    if(error||n>=LEAF_SHADER_SOURCE_MAX||memchr(source,0,n)){
        fprintf(stderr,"%s: invalid or oversized shader source\n",path);return false;}
    source[n]=0;
    if(!leaf_shader_compile(source,checked)){
        fprintf(stderr,"%s:%u:%u: %s\n",path,checked->line,checked->column,checked->error);return false;}
    return true;
}
static SoundView audio_view(const App *a){
    SoundScreen screen=SOUND_MENU;
    switch(a->screen){
    case TITLE: screen=SOUND_TITLE;break;
    case INTRO_CINEMATIC:screen=SOUND_INTRO;break;
    case PLAY:screen=SOUND_PLAY;break;
    case GRIMOIRE:screen=SOUND_DRAW;break;
    case DIALOGUE:case FOLK_DIALOGUE:case MOD_DIALOGUE:case PILGRIMAGE_DIALOGUE:screen=SOUND_TALK;break;
    case JOURNAL:case MAP:case SPELL_ARCHIVE:case SPELL_NAME:case PATTERNS:case COMPENDIUM:screen=SOUND_JOURNAL;break;
    case MARKET:case MOD_SHOP:case ARTIFACT_MENU:screen=SOUND_SHOP;break;
    default:break;
    }
    return (SoundView){.screen=screen,.selection=a->selection,.reveal=a->dialogue_reveal,
        .intro=a->intro_time,.camera_yaw=a->camera.yaw,.casting=a->cast_pending,
        .instant_dialogue=a->settings.dialogue_speed==3};
}
int main(int argc, char **argv) {
    int mod_command = mod_cli(argc, argv);
    if (mod_command >= 0)
        return mod_command;
    bool parity_start=false,mobile_bench=false;
    bool test = false, hidden = false, normal_quality = false,compile_shader_only=false,no_aa=false,cheap_shadows=false;
    int requested_w=0,requested_h=0;
    const char *capture = NULL, *record = NULL, *audio_path = NULL, *scenario = "valley",
               *user_mod[MOD_MAX],*shader_path=NULL,*surface_path=NULL,*vertex_path=NULL;
    int mod_count = 0;
    uint32_t seed = 12345678;
    int frames=120, resident_subject=-1;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--mobile-benchmark")){mobile_bench=true;hidden=true;}
        else if (!strcmp(argv[i], "--parity-start")){parity_start=true;hidden=true;}
        else if (!strcmp(argv[i], "--playtest"))
            test = true;
        else if (!strcmp(argv[i], "--hidden"))
            hidden = true;
        else if(!strcmp(argv[i],"--effect-shader")&&i+1<argc)shader_path=argv[++i];
        else if(!strcmp(argv[i],"--surface-shader")&&i+1<argc)surface_path=argv[++i];
        else if(!strcmp(argv[i],"--vertex-shader")&&i+1<argc)vertex_path=argv[++i];
        else if(!strcmp(argv[i],"--compile-shader")&&i+1<argc){shader_path=argv[++i];compile_shader_only=true;}
        else if (!strcmp(argv[i], "--normal-quality"))
            normal_quality = true;
        else if(!strcmp(argv[i],"--no-aa"))no_aa=true;
        else if(!strcmp(argv[i],"--cheap-shadows"))cheap_shadows=true;
        else if(!strcmp(argv[i],"--resolution")&&i+1<argc){
            char extra;
            if(sscanf(argv[++i],"%dx%d%c",&requested_w,&requested_h,&extra)!=2||
               requested_w<640||requested_w>3840||requested_h<360||requested_h>2160){
                fprintf(stderr,"Resolution must be WIDTHxHEIGHT (640x360 to 3840x2160).\n");return 2;
            }
        }
        else if (!strcmp(argv[i], "--audio-record") && i + 1 < argc)
            audio_path = argv[++i];
        else if (!strcmp(argv[i], "--scenario") && i + 1 < argc)
            scenario = argv[++i];
        else if (!strcmp(argv[i], "--capture") && i + 1 < argc)
            capture = argv[++i];
        else if (!strcmp(argv[i], "--mod") && i + 1 < argc && mod_count < MOD_MAX)
            user_mod[mod_count++] = argv[++i];
        else if (!strcmp(argv[i], "--record") && i + 1 < argc)
            record = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc)
            frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc)
            leaf_parse_seed(argv[++i], &seed);
    }
    char shader_source[3][LEAF_SHADER_SOURCE_MAX];
    LeafShaderSources shaders={0};
    const char *shader_paths[]={shader_path,surface_path,vertex_path};
    const char **dest[]={&shaders.effect,&shaders.surface,&shaders.vertex};
    for(unsigned k=0;k<3;k++)if(shader_paths[k]){
        LeafShader checked;
        if(!read_shader_file(shader_paths[k],shader_source[k],&checked))return 2;
        if(compile_shader_only&&k==0){puts(checked.glsl);return 0;}
        if(checked.stage!=(LeafShaderStage)k){fprintf(stderr,"%s: wrong shader stage\n",shader_paths[k]);return 2;}
        *dest[k]=shader_source[k];
    }
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL video: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    int width=requested_w?requested_w:test?960:1280,height=requested_h?requested_h:test?540:720;
    SDL_Window *win = SDL_CreateWindow(
        "Tanuki and the Quoted Moon | Leaf C", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        width, height,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (hidden ? SDL_WINDOW_HIDDEN : 0));
    if (!win) {
        fprintf(stderr, "Window: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_GLContext gl = SDL_GL_CreateContext(win);
    if (!gl) {
        SDL_DestroyWindow(win);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, 0);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
        win = SDL_CreateWindow("Tanuki and the Quoted Moon | Leaf C", SDL_WINDOWPOS_CENTERED,
                               SDL_WINDOWPOS_CENTERED, width, height,
                               SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI |
                                   (hidden ? SDL_WINDOW_HIDDEN : 0));
        if (win)
            gl = SDL_GL_CreateContext(win);
    }
    if (!gl) {
        fprintf(stderr, "GL context: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetSwapInterval(test ? 0 : 1);
    App *a = calloc(1, sizeof *a);
    LeafShader diagnostic={0};
    if(!getenv("LEAF_DISABLE_REFERENCE_ASSETS")) {
        const char *bank=getenv("LEAF_REFERENCE_BANK");
        if(leaf_reference_open(bank?bank:"assets/reference-sculpts.lmf6"))
            fprintf(stderr,"Leaf: %zu exact reference meshes available.\n",leaf_reference_count());
        if(reference_terrain_open("assets/reference-terrain.ltg"))fprintf(stderr,"Leaf: exact R38 10m world grid available.\n");
        if(reference_terrain_open("assets/reference-terrain-desktop.ltg"))fprintf(stderr,"Leaf: exact R38 5m desktop grid available.\n");
        reference_scenery_open("assets/reference-scenery-mobile.lsc",false);
        reference_scenery_open("assets/reference-scenery-desktop.lsc",true);
    }
    if (!a || !app_init_pipeline(a,SDL_GL_GetProcAddress,"tanuki-save.bin",mobile_bench,shaders,&diagnostic)) {
        if(diagnostic.error[0])fprintf(stderr,"Effect shader: %s\n",diagnostic.error);
        fprintf(stderr, "Leaf init failed\n");
        return 1;
    }
    for (int k = 0; k < mod_count; k++) {
        char err[160];
        if (!mod_load_file(a->mods, user_mod[k], err))
            fprintf(stderr, "Mod %s: %s\n", user_mod[k], err);
    }
    a->renderer.low_aa=!no_aa;a->cheap_shadows=cheap_shadows;
    a->renderer.aa_strength=no_aa?0.f:.86f;
    if(parity_start){
        app_start(a,STORY,TANUKI,seed);a->low_end=false;a->settings.graphics=1;
        app_render(a,width,height);
        bool ok=!capture||renderer_capture(&a->renderer,capture);
        printf("Parity start: seed %u pos %.5f %.5f %.5f, ink %.2f/%.2f, source scenery %zu\n",seed,
               a->game.hero.body.pos.x,a->game.hero.body.pos.y,a->game.hero.body.pos.z,
               a->game.hero.ink,a->game.hero.max_ink,reference_scenery_instances(&a->terrain));
        app_destroy(a);free(a);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(win);SDL_Quit();return ok?0:2;
    }
    if(mobile_bench){
        app_start(a,STORY,TANUKI,seed);a->mobile=true;a->low_end=true;a->settings.graphics=1;a->settings.meter=true;
        const char *tier=getenv("TANUKI_BENCH_RESOLUTION_TIER");if(tier)a->renderer.mobile_resolution_tier=(unsigned)atoi(tier);
        bool traverse=getenv("TANUKI_BENCH_CHUNK_WALK")!=NULL;const char *pressure=getenv("TANUKI_BENCH_PRESSURE");if(pressure)a->renderer.mobile_pressure=(unsigned)atoi(pressure);
        Vec3 start_pos=a->game.hero.body.pos;
        typedef void (*Finish)(void);Finish finish=NULL;void *fn=SDL_GL_GetProcAddress("glFinish");memcpy(&finish,&fn,sizeof finish);
        double start=0,total_render=0,total_gpu=0,build_ms=0,submit_ms=0,hud_ms=0;uint64_t timer_freq=SDL_GetPerformanceFrequency();
        for(int n=0;n<frames+3;n++){
            if(traverse&&n%15==0){
                Vec3 p=start_pos;p.x+=(n/15)%4*26.f;p.z+=((n/15)%3)*25.f;
                p.y=terrain_height(&a->terrain,p.x,p.z);a->game.hero.body.pos=p;camera_reset_game(&a->camera,&a->game);
            }
            Input in={0};in.mobile=true;
            app_update(a,&in,1.f/30.f);
            uint64_t t=SDL_GetPerformanceCounter();
            renderer_gpu_profile_begin(&a->renderer);app_render(a,width,height);renderer_gpu_profile_end(&a->renderer);
            uint64_t mid=SDL_GetPerformanceCounter();
            if(traverse&&n%5==0)printf("CHUNK frame %d flora %u/%u terrain %u uploads %u/%u budget %u/%u\n",n,a->active_flora_chunks,a->loaded_flora_chunks,a->active_terrain_chunks,a->chunk_uploads,a->terrain_uploads,a->renderer.scenery_triangles,a->renderer.scenery_budget);
            if(traverse&&(a->loaded_flora_chunks>25||a->active_terrain_chunks>25)){fprintf(stderr,"Chunk cache limit breached\n");return 3;}
            if(finish)finish();
            SDL_GL_SwapWindow(win);uint64_t end=SDL_GetPerformanceCounter();
            double frame_seconds=(double)(end-t)/timer_freq;
            if(frame_seconds>0){a->fps=(float)(1.0/frame_seconds);}
            if(n>=3){if(n==3)start=(double)t/timer_freq;total_render+=(double)(mid-t)/timer_freq;total_gpu+=(double)(end-mid)/timer_freq;build_ms+=a->frame_build_ms;submit_ms+=a->frame_submit_ms;hud_ms+=a->frame_hud_ms;}
        }
        printf("MOBILE PROFILE: %dx%d, %d frames, submit %.2f ms, finish/swap %.2f ms, %.2f fps, %d draws, %d triangles, UI %zu bytes, stream %zu vertices\n",width,height,frames,1000*total_render/frames,1000*total_gpu/frames,
            frames/(total_gpu+total_render),a->renderer.draws,a->renderer.triangles,a->renderer.ui_upload_bytes,a->renderer.stream_count);
        printf("GPU paths: scene uploads %u/%zu bytes; static indexed %zu/%zu; rigid %zu instances/%zu vertices; supported %d\n",a->renderer.scene_uploads,a->renderer.scene_upload_bytes,a->renderer.static_unique_count,a->renderer.static_vertex_count,a->renderer.rigid_instances,a->renderer.rigid_vertices,a->renderer.instancing_supported);
        printf("CPU frame phases: build %.2f, submit %.2f, HUD %.2f ms\n",build_ms/frames,submit_ms/frames,hud_ms/frames);
        printf("GPU timer %.2f ms (available=%d); transient depth discards %u; fused display %d\n",a->renderer.gpu_time_ms,a->renderer.gpu_timing,a->renderer.transient_discards,a->renderer.display_ready);
        printf("GPU sample phases: shadow %.2f solid %.2f fx %.2f ui %.2f; pressure %u; shader %s\n",a->renderer.gpu_phase_ms[0],a->renderer.gpu_phase_ms[1],a->renderer.gpu_phase_ms[2],a->renderer.gpu_phase_ms[3],a->renderer.mobile_pressure,a->renderer.mobile_fast_active?"eco":"canonical");
        printf("Shadow cache: %u reuses, final frame %d shadow tris\n",a->renderer.shadow_reuses,a->renderer.shadow_triangles);
        printf("LOD reduction: %zu triangles avoided; world scenery %u/%u triangles, %u distant chunks culled; chunks %u flora/%u terrain\n",a->renderer.lod_triangles_saved,a->renderer.scenery_triangles,a->renderer.scenery_budget,a->renderer.scenery_culled,a->loaded_flora_chunks,a->active_terrain_chunks);
        (void)start;if(capture)renderer_capture(&a->renderer,capture);
        app_destroy(a);free(a);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(win);SDL_Quit();return 0;
    }
    int wildlife_subject=-1;float wildlife_phase=0;
    bool weave_forms=!strcmp(scenario,"weave-forms"),weave_scene=!strcmp(scenario,"weave-parity")||weave_forms;unsigned weave_wind=0,weave_ink=0,weave_fire=0,weave_moving=0,weave_water=0,weave_steam=0;float weave_damage=0;int weave_subject=-1;
    bool glyph_scene=!strcmp(scenario,"glyph-progression");unsigned glyph_rank_seen=0,glyph_empty=0,glyph_locked=0;float glyph_start=0,glyph_low=100;int glyph_pots=0;
    bool defence_scene=!strcmp(scenario,"defence-parity");unsigned defence_ward=0,defence_mirror=0,defence_block=0,defence_burn=0;
    bool aura_scene=!strcmp(scenario,"aura-parity");unsigned ward_frames=0,mirror_frames=0,marked_frames=0,burn_frames=0,aura_wet_frames=0,aura_ice_frames=0;
    bool pattern_scene=!strcmp(scenario,"pattern-casting");bool elemental_scene=false;unsigned elemental_arc_frames=0,elemental_ice_frames=0;float elemental_initial_ink=0;
    bool squad_test=false;unsigned squad_max_melee=0,squad_max_ranged=0,squad_wait_frames=0;uint32_t squad_attacked=0;int squad_ids[8]={0};
    int shot_front=-1,shot_rear=-1;float shot_front_hp=0,shot_rear_hp=0;unsigned shot_impact_frames=0,shot_flight_frames=0;
    unsigned camera_visible=0,camera_checked=0,camera_avoid=0;float camera_min=100;
    int resource_site=-1,resource_stock=0,resource_wood=0;unsigned resource_empty_frames=0,resource_replanted_frames=0;
    bool rail_trip=false;int rail_coins=0;unsigned rail_menu_frames=0,rail_arrival_frames=0;
    int refugee_group=-1,refugee_target=-1,refugee_rice=0,refugee_pop=0;Vec3 refugee_start={0};unsigned refugee_walk_frames=0,refugee_aid_frames=0;bool refugee_arrived=false;uint32_t refugee_identity=0;char refugee_name[48]={0};
    int market_stage_shop=-1,market_initial=0,market_after=0;unsigned market_empty_frames=0,market_restock_frames=0;
    int crisis_hall=-1,crisis_before=0;unsigned crisis_ledger_frames=0;bool crisis_advanced=false;
    bool kinetic_scene=false,kinetic_break_scene=false;int kinetic_pot=-1;Vec3 kinetic_pot_start={0};float pot_travel=0;unsigned broken_frames=0;
    int kinetic_stone=-1,kinetic_log=-1;float kinetic_bottom=0,kinetic_peak=-100;unsigned kinetic_float=0,kinetic_light=0;
    bool water_scene=false,water_magic_scene=false;unsigned draw_frames=0,ice_frames=0,ice_stand_frames=0,water_field_frames=0,steam_field_frames=0;Vec3 water_target={0};unsigned wet_frames=0,tide_frames=0,shallow_frames=0;float water_peak=0;
    int wagon_slot=-1;unsigned wagon_repair_frames=0,wagon_travel_frames=0;float wagon_start=0;
    Vec3 clearing_tree={0};bool clearing_scene=false;unsigned clearing_before=0,clearing_after=0;
    int history_town=-1;unsigned history_frames=0,history_local_frames=0;
    int adaptive_subject=-1,adaptive_ranged=-1;float adaptive_roll_habit=0;unsigned adaptive_flank_frames=0,adaptive_volley=0;
    int mind_subject=-1,mind_neighbor=-1;unsigned mind_social_frames=0,mind_fear_frames=0,mind_derived_frames=0;
    int life_subject=-1,life_home=0;unsigned life_inside_frames=0,life_open_frames=0,life_closed_frames=0,life_child_frames=0;
    int city_subject=-1;unsigned city_build_frames=0,city_finished_frames=0,city_count=0;Vec3 city_goal={0};
    int road_town=-1;unsigned road_steps=0,road_stages=0;Vec3 road_end={0};
    int matter_subject=-1;Vec3 matter_start={0};float matter_peak=0,matter_travel=0;unsigned matter_states=0;
    int room_subject=-1;unsigned room_frames=0,service_frames=0,door_open_frames=0,door_closed_frames=0,door_reclosed_frames=0;bool door_close_sent=false;
    bool vortex_fight=!strcmp(scenario,"vortex-fight");
    int vortex_subject=-1;float vortex_damage=0,vortex_drift=0,vortex_push=0;
    Vec3 vortex_origin={0};bool vortex_origin_seen=false;
    bool locomotion_reference=!strcmp(scenario,"locomotion-reference");
    bool action_reference=!strcmp(scenario,"action-reference");
    bool population_stream=!strcmp(scenario,"population-stream");
    int cold_initial=0;unsigned nearby_population_peak=0;
    bool imp_reference=!strcmp(scenario,"imp-reference");
    bool arena_reference=!strcmp(scenario,"arena-reference")||imp_reference||locomotion_reference||action_reference;
    bool arena_parity=!strcmp(scenario,"arena-parity");
    bool punctuation_fight=!strcmp(scenario,"punctuation-fight");
    bool source_strikes=!strcmp(scenario,"source-strikes");unsigned moving_frames=0,crash_frames=0;
    bool rival_rain=!strcmp(scenario,"rival-rain");
    bool rival_scene=!strcmp(scenario,"rival-gama")||!strcmp(scenario,"rival-fukuro")||rival_rain;
    unsigned rival_strike_frames=0,rival_pulse_max=0;float rival_apex=0;
    if (test) {
        bool adaptive=!strcmp(scenario,"adaptive-ai")||!strcmp(scenario,"tactics-squad"),combat_parity=!strcmp(scenario,"combat-parity")||!strcmp(scenario,"combat-serpent"),boss = !strcmp(scenario, "boss"), village = !strcmp(scenario, "village") || !strcmp(scenario,"village-human") || !strcmp(scenario,"resident-motion"),
             selection = !strcmp(scenario, "selection"), ruin = !strcmp(scenario, "ruin"),
             training = !strcmp(scenario, "training"), story = !strcmp(scenario, "story"),
             creative = !strcmp(scenario, "creative"), shop = !strcmp(scenario, "shop"),
             bell = !strcmp(scenario, "bell"), interior = !strcmp(scenario, "interior")||!strcmp(scenario,"room-shop")||!strcmp(scenario,"room-human-shop"),
             upstairs = !strcmp(scenario, "upstairs");
        a->training_lesson = 0;
        app_start(a,
                  (arena_parity||arena_reference)?WAVES:(source_strikes||punctuation_fight||boss||combat_parity||adaptive||rival_scene||weave_scene||vortex_fight) ? ARENA
                  : (training||!strcmp(scenario,"shot-lane")) ? TRAINING
                  : (village || ruin || story || shop || (!strcmp(scenario,"elemental-mastery") || pattern_scene || aura_scene || defence_scene || glyph_scene) || !strcmp(scenario,"resource-grove") || !strcmp(scenario,"rail-trip") || !strcmp(scenario,"refugee-journey") || !strcmp(scenario,"market-supply") || bell || !strcmp(scenario,"interior") || upstairs ||
                     (!strcmp(scenario, "folk")||!strcmp(scenario,"ui-secondary")||!strcmp(scenario,"illustrated-valley")||!strcmp(scenario,"living-opening")||!strcmp(scenario,"source-hud")||!strcmp(scenario,"source-tree")||!strcmp(scenario,"source-moth")||!strcmp(scenario,"ritual-art")))
                      ? STORY
                      : SANDBOX,
                  (boss||!strcmp(scenario,"combat-serpent")) ? SERPENT : TANUKI, seed);
        a->classic_visual_reference=!strcmp(scenario,"illustrated-valley");
        a->legacy_test_controls=strcmp(scenario,"source-hud")!=0&&strcmp(scenario,"source-tree")!=0&&strcmp(scenario,"source-moth")!=0;
        a->low_end = !normal_quality;
        a->settings.graphics = normal_quality ? 2 : 0;
        if(source_strikes){
            Game *g=&a->game;trial_start(g,TRIAL_GAUNTLET,TRIAL_NORMAL,4);g->trial.phase=TRIAL_FIGHT;
            g->hero.body.pos=V3(0,terrain_height(g->terrain,0,0),0);g->hero.yaw=0;
            game_spawn(g,DASH,V3(0,0,4),true,false,-1);
            game_spawn(g,DAGGER,V3(5,0,0),true,false,-1);
            game_spawn(g,IMP,V3(-3,0,3),true,false,-1);
            camera_reset_game(&a->camera,g);
        }
        if(punctuation_fight){
            Game *g=&a->game;trial_start(g,TRIAL_GAUNTLET,TRIAL_NORMAL,4);g->trial.phase=TRIAL_FIGHT;
            g->hero.body.pos=V3(0,terrain_height(g->terrain,0,-6),-6);g->hero.yaw=0;
            Vec3 center=V3(0,terrain_height(g->terrain,0,9),9);
            game_spawn(g,KAKKO_BODY,center,false,false,-1);
            Creature *head=game_spawn(g,OPEN_PARENTHESIS,V3(0,0,2),true,false,-1);
            if(!head)return 2;beast_anchor_head(head,center);
            game_spawn(g,GREAT_ASTERISK,V3(7,0,2),true,false,-1);
            game_spawn(g,AMPERSAND,V3(-7,0,1),true,false,-1);
            game_spawn(g,COMMA,V3(-3,0,-3),true,false,-1);
            game_spawn(g,TILDE,V3(3,0,-3),true,false,-1);
            game_spawn(g,DAGGER,V3(5,0,0),true,false,-1);
            camera_reset_game(&a->camera,g);
        }
        if(population_stream){
            Game *g=&a->game;
            for(int k=0;k<TOWN_COUNT;k++){g->towns[k].turns=2;g->towns[k].population=96;life_reconcile_town(g,k);}
            city_households(g);
            cold_initial=life_cold_count(g,5);
            g->hero.body.pos=town_defs[5].pos;g->hero.body.pos.y=terrain_height(g->terrain,g->hero.body.pos.x,g->hero.body.pos.z);
            g->hero.body.grounded=true;g->hero.yaw=0;g->time=1;camera_reset_game(&a->camera,g);
            game_notice_for(g,"576 residents in six settlements; nearby residents stream in.",3.5f);
        }
        if(arena_parity||arena_reference){trial_start(&a->game,TRIAL_SIEGE,TRIAL_NORMAL,1);camera_reset_game(&a->camera,&a->game);}
        if(rival_scene){
            Game *g=&a->game;trial_start(g,!strcmp(scenario,"rival-gama")?TRIAL_GAMA:TRIAL_FUKURO,TRIAL_NORMAL,0);
            if(rival_rain){g->hero.body.pos=V3(0,terrain_height(g->terrain,0,-1.6f),-1.6f);g->hero.body.grounded=true;}
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"history-archive")||!strcmp(scenario,"history-destroy")){
            Game *g=&a->game;
            for(int n=0;n<220&&history_town<0;n++){
                g->time+=20;game_economy(g);
                for(int t=0;t<TOWN_COUNT;t++)if(g->chronicle.monuments[t].placed){history_town=t;break;}
            }
            if(history_town<0)return 2;
            HistoryMonument *m=&g->chronicle.monuments[history_town];Vec3 p=vadd(m->pos,rotate_y(V3(0,0,4.8f),m->yaw));
            p.y=terrain_height(g->terrain,p.x,p.z);g->hero.body.pos=p;g->hero.yaw=atan2f(m->pos.x-p.x,m->pos.z-p.z);g->hero.body.grounded=true;
            a->journal_tab=JOURNAL_HISTORY;a->history_filter=history_town+2;
            camera_reset_game(&a->camera,g);
        }
        if(vortex_fight){
            Game *g=&a->game;g->trial.phase=TRIAL_FIGHT;g->trial.remaining=60;g->hero.rank=5;g->hero.ink=g->hero.max_ink=30;
            for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
            g->hero.body.pos=V3(0,terrain_height(g->terrain,0,-6),-6);g->hero.yaw=0;g->hero.body.grounded=true;
            Vec3 p=V3(1.3f,terrain_height(g->terrain,1.3f,-2),-2);
            Creature *c=game_spawn(g,IMP,p,true,false,-1);if(!c)return 2;c->recover=30;c->hp=c->max_hp=100;vortex_subject=(int)(c-g->creatures);
            camera_reset_game(&a->camera,g);
        }
        if(weave_scene){
            Game *g=&a->game;g->trial.phase=TRIAL_FIGHT;g->trial.remaining=60;g->hero.rank=5;g->hero.ink=g->hero.max_ink=30;g->hero.school=LOOM;a->editor_school=LOOM;
            for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
            g->hero.body.pos=V3(0,terrain_height(g->terrain,0,-6),-6);g->hero.yaw=0;g->hero.body.grounded=true;
            Creature *c=game_spawn(g,IMP,V3(0,0,-1),true,false,-1);if(!c)return 2;c->recover=30;c->hp=c->max_hp=120;weave_subject=c-g->creatures;
            camera_reset_game(&a->camera,g);
        }
        if(glyph_scene){
            Game *g=&a->game;for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
            float x=shrine_defs[0].x,z=shrine_defs[0].z;g->hero.body.pos=V3(x,terrain_height(g->terrain,x,z),z);
            g->hero.yaw=0;g->hero.body.grounded=true;glyph_start=g->hero.max_ink;glyph_pots=g->hero.pots;
            Vec3 q=V3(x,terrain_height(g->terrain,x,z+4),z+4);
            Creature *c=game_spawn(g,IMP,q,true,false,-1);if(!c)return 2;c->recover=30;c->hp=c->max_hp=40;
            camera_reset_game(&a->camera,g);
        }
        if(defence_scene){
            Game *g=&a->game;for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
            g->hero.body.pos=V3(0,terrain_height(g->terrain,0,-3),-3);g->hero.yaw=0;g->hero.body.grounded=true;g->hero.rank=5;g->hero.ink=g->hero.max_ink=100;
            Vec3 p=V3(0,terrain_height(g->terrain,0,-1.6f),-1.6f);Creature *c=game_spawn(g,SHELL,p,true,false,-1);if(!c)return 2;c->hp=c->max_hp=100;c->shield=true;
            /* Start inside the live Shellback wind-up to reproduce an incoming blow. */
            c->attack=.72f;c->attack_duration=.95f;c->attack_kind=ATTACK_SLAM;c->tele_origin=c->body.pos;c->aim=V3(0,0,-1);
            Vec3 q=V3(-2.2f,terrain_height(g->terrain,-2.2f,-1.8f),-1.8f);Creature *b=game_spawn(g,IMP,q,true,false,-1);if(!b)return 2;b->hp=b->max_hp=100;
            b->recover=1.35f;
            camera_reset_game(&a->camera,g);
        }
        if(aura_scene){
            Game *g=&a->game;for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
            g->hero.body.pos=V3(0,terrain_height(g->terrain,0,-4),-4);g->hero.yaw=0;g->hero.body.grounded=true;g->hero.rank=5;g->hero.ink=g->hero.max_ink=100;
            Vec3 p=V3(0,terrain_height(g->terrain,0,0),0);Creature *c=game_spawn(g,SHELL,p,true,false,-1);if(!c)return 2;c->recover=30;c->hp=c->max_hp=65;
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"elemental-mastery")||pattern_scene){
            Game *g=&a->game;elemental_scene=true;
            for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
            Vec3 p=V3(0,terrain_height(g->terrain,0,-6),-6);
            g->hero.body.pos=p;g->hero.yaw=0;g->hero.body.grounded=true;g->hero.rank=5;g->hero.ink=g->hero.max_ink=150;elemental_initial_ink=g->hero.max_ink;
            for(int k=0;k<3;k++){
                Vec3 q=V3(k==0?0:k==1?2.8f:-2.8f,0,k==0?0:2.6f);q.y=terrain_height(g->terrain,q.x,q.z);
                Creature *c=game_spawn(g,k==0?ARCHIVE_WARDEN:IMP,q,true,false,-1);if(!c)return 2;c->recover=30;c->hp=c->max_hp=65;
            }
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"tactics-squad")){
            Game *g=&a->game;squad_test=true;g->trial.phase=TRIAL_FIGHT;g->trial.remaining=60;
            for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
            g->hero.body.pos=V3(0,terrain_height(g->terrain,0,0),0);g->hero.yaw=0;g->hero.body.grounded=true;
            g->hero.rank=5;g->hero.ink=g->hero.max_ink=90;
            for(int i=0;i<8;i++){
                float theta=i*LEAF_TAU/8,range=i>=6?7:3.5f;
                Vec3 p=V3(range*sinf(theta),0,range*cosf(theta));p.y=terrain_height(g->terrain,p.x,p.z);
                Creature *c=game_spawn(g,i>=6?SPITTER:i%3==0?SHELL:IMP,p,true,false,-1);
                if(!c)return 2;squad_ids[i]=c-g->creatures;
            }
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"shot-lane")){
            Game *g=&a->game;
            for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
            g->object_count=0;g->hero.body.pos=V3(0,terrain_height(g->terrain,0,-6),-6);g->hero.yaw=0;g->hero.body.grounded=true;
            g->hero.rank=5;g->hero.ink=g->hero.max_ink=90;
            Creature *back=game_spawn(g,WOLF,V3(0,terrain_height(g->terrain,0,5),5),true,false,-1);
            Creature *first=game_spawn(g,ARCHIVE_WARDEN,V3(0,terrain_height(g->terrain,0,0),0),true,false,-1);
            if(!back||!first)return 2;
            first->recover=back->recover=20;first->boss_anchored=true;back->boss_anchored=true;
            shot_front=first-g->creatures;shot_rear=back-g->creatures;shot_front_hp=first->hp;shot_rear_hp=back->hp;
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"resource-grove")){
            Game *g=&a->game;resource_site=0;ResourcePatch *p=&g->resources[0];
            if(!p->initialized)return 2;
            g->hero.materials[BRIAR_FIBER]=1;resource_stock=p->stock;resource_wood=g->polity.research[0].wood;
            Vec3 mark=vadd(p->pos,V3(0,0,-3.2f));mark.y=terrain_height(g->terrain,mark.x,mark.z);
            g->hero.body.pos=mark;g->hero.body.grounded=true;g->hero.yaw=0;camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"rail-trip")){
            Game *g=&a->game;rail_trip=true;g->time=.5f;g->hero.coins=20;rail_coins=g->hero.coins;
            g->towns[1].road_level=g->towns[2].road_level=g->towns[4].road_level=2;
            g->towns[1].trust=g->towns[2].trust=g->towns[4].trust=20;
            Vec3 p=rail_stations[0].pos;p.z+=4.5f;p.y=railway_station_height(&a->railway,0)+.4f;
            g->hero.body.pos=p;g->hero.body.grounded=true;g->hero.yaw=LEAF_PI;
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"refugee-journey")){
            Game *g=&a->game;g->towns[4].population=3;g->towns[2].food=120;g->towns[2].population=4;
            for(int k=0;k<g->building_count;k++){
                Building *b=&g->buildings[k];
                if(b->town==4&&b->role==HALL)b->hp=0;
                if(b->town==2&&b->role==HOME){b->built=true;b->hp=b->max_hp;}
            }
            game_economy(g);
            for(int k=0;k<MAX_REFUGEE_GROUPS;k++)if(g->refugees[k].active&&g->refugees[k].from==4){refugee_group=k;break;}
            if(refugee_group<0)return 2;
            RefugeeJourney *j=&g->refugees[refugee_group];refugee_target=j->to;
            if(refugee_target<0)return 2;
            refugee_pop=g->towns[refugee_target].population;refugee_rice=g->hero.rice;refugee_start=j->pos;
            const Creature *person=life_journey_person(g,j->serial,0);
            if(person){refugee_identity=g->life[person-g->creatures].id;snprintf(refugee_name,sizeof refugee_name,"%s",resident_name(person));}
            Vec3 p=vadd(j->pos,rotate_y(V3(1.8f,0,-2.4f),j->yaw));
            p.y=terrain_height(g->terrain,p.x,p.z);
            g->hero.body.pos=p;g->hero.body.grounded=true;g->hero.yaw=atan2f(j->pos.x-p.x,j->pos.z-p.z);
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"market-supply")){
            Game *g=&a->game;g->hero.coins=180;
            for(int k=0;k<g->building_count;k++){
                Building *b=&g->buildings[k];
                if(b->town==0&&b->role==SHOP){b->built=true;b->hp=b->max_hp;market_stage_shop=k;break;}
            }
            if(market_stage_shop<0)return 2;
            Building *b=&g->buildings[market_stage_shop];RoomSlot slot;
            if(!room_service_slot(b,0,&slot))return 2;
            g->hero.body.pos=room_world(b,V3(0,0,slot.z+slot.depth*.5f+.72f));
            g->hero.yaw=b->yaw+LEAF_PI;g->hero.body.grounded=true;camera_reset_game(&a->camera,g);
            market_initial=market_stock(g,0,TRADE_GLASS);
        }
        if(!strcmp(scenario,"trade-crisis")){
            Game *g=&a->game;
            for(int j=0;j<g->building_count;j++){Building *b=&g->buildings[j];if(b->town==4&&b->role==FARM){b->built=true;b->hp=b->max_hp=100;}}
            g->towns[4].population=12;g->towns[4].food=100;g->towns[4].tools=30;g->towns[1].population=24;g->towns[1].food=12;
            for(int j=0;j<3;j++){g->time+=20;game_economy(g);}
            crisis_before=g->towns[1].population;a->ledger_town=1;
            for(int j=0;j<g->building_count;j++)if(g->buildings[j].town==4&&g->buildings[j].role==HALL&&g->buildings[j].built){crisis_hall=j;break;}
            if(crisis_hall<0)return 2;
            Building *hall=&g->buildings[crisis_hall];hall->hp=6;
            Vec3 p=vadd(hall->pos,V3(0,0,hall->length*.5f+3));p.y=terrain_height(g->terrain,p.x,p.z);g->hero.body.pos=p;
            g->hero.yaw=LEAF_PI;g->hero.body.grounded=true;camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"kinetics-break")){
            Game *g=&a->game;kinetic_break_scene=true;
            Vec3 p=V3(0,terrain_height(g->terrain,0,0),0);g->hero.body.pos=p;g->hero.yaw=0;g->hero.body.grounded=true;
            for(int i=0;i<g->object_count;i++)if(g->objects[i].movable&&xzdist(g->objects[i].body.pos,p)<12)g->objects[i].active=false;
            if(g->object_count>=MAX_OBJECTS)g->object_count=MAX_OBJECTS-1;
            kinetic_pot=g->object_count++;kinetic_pot_start=V3(0,terrain_height(g->terrain,0,3.5f),3.5f);
            matter_configure(&g->objects[kinetic_pot],OBJECT_POT,kinetic_pot_start);camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"water-pool")||!strcmp(scenario,"water-river")||!strcmp(scenario,"water-magic")||!strcmp(scenario,"kinetics-water")){
            Game *g=&a->game;bool river=!strcmp(scenario,"water-river");water_magic_scene=!strcmp(scenario,"water-magic");kinetic_scene=!strcmp(scenario,"kinetics-water");
            water_target=river?V3(1160,0,-555):V3(-112,0,96);
            for(int j=0;j<24&&!water_scene;j++){
                float yaw=j*LEAF_TAU/24;
                for(float distance=4;distance<(river?100:14);distance+=.5f){
                    Vec3 p=vsub(water_target,V3(distance*sinf(yaw),0,distance*cosf(yaw)));
                    p.y=terrain_height(g->terrain,p.x,p.z);
                    if(p.y<WATER_LEVEL+.28f)continue;
                    if(kinetic_scene){Vec3 target=vadd(p,V3(4*sinf(yaw),0,4*cosf(yaw)));if(water_sample(g->terrain,target.x,target.z).depth<1.1f)continue;}
                    if(water_magic_scene){Vec3 target=vadd(p,V3(2*sinf(yaw),0,2*cosf(yaw)));if(water_sample(g->terrain,target.x,target.z).depth<.25f)continue;}

                    bool clear=true;for(int k=0;k<14;k++){Vec3 q=vlerp(p,water_target,k/14.f);q.y=terrain_height(g->terrain,q.x,q.z);
                        if(woodland_blocks(g->terrain,q,.5f)){clear=false;break;}}
                    if(!clear)break;
                    g->hero.body.pos=p;g->hero.yaw=yaw;g->hero.body.grounded=true;water_scene=true;break;
                }
            }
            if(!water_scene)return 2;
            if(kinetic_scene){
                Vec3 p=g->hero.body.pos;float yaw=g->hero.yaw;
                Vec3 stone=vadd(p,V3(4*sinf(yaw),0,4*cosf(yaw))),log=vadd(stone,rotate_y(V3(1.8f,0,.7f),yaw));
                stone.y=terrain_height(g->terrain,stone.x,stone.z);log.y=WATER_LEVEL-.1f;
                if(g->object_count+2>MAX_OBJECTS)g->object_count=MAX_OBJECTS-2;
                for(int i=0;i<g->object_count;i++)if(g->objects[i].movable&&xzdist(g->objects[i].body.pos,p)<5)g->objects[i].active=false;
                kinetic_stone=g->object_count++;kinetic_log=g->object_count++;
                matter_configure(&g->objects[kinetic_stone],OBJECT_STONE,stone);
                matter_configure(&g->objects[kinetic_log],OBJECT_LOG,log);
                kinetic_bottom=stone.y;
            }
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"caravan-repair")){
            Game *g=&a->game;g->hero.materials[1]=2;
            if(!community_caravan_ship(g,4,1,12,3,0,0))return 2;
            wagon_slot=0;Caravan *c=&g->caravans[0];CaravanJourney *j=&g->journeys[0];j->serial=1;
            g->hero.body.pos=V3(1700,0,1700);caravan_advance(g,j->length/12*.42f);
            Vec3 p=vadd(c->pos,rotate_y(V3(3.6f,0,-.7f),j->yaw));p.y=terrain_height(g->terrain,p.x,p.z);
            g->hero.body.pos=p;g->hero.yaw=atan2f(c->pos.x-p.x,c->pos.z-p.z);g->hero.body.grounded=true;
            wagon_start=c->progress;camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"land-clearing")){
            Game *g=&a->game;const WoodlandLayout *w=woodland_layout(g->terrain);
            for(size_t k=0;k<w->count&&!clearing_scene;k++){
                const WoodlandPlant *plant=&w->plants[k];if(plant->kind!=WOOD_QUOTE||plant->position.y<WATER_LEVEL+.5f)continue;
                for(int j=0;j<12;j++){
                    float yaw=j*LEAF_TAU/12;Vec3 p=vsub(plant->position,V3(4*sinf(yaw),0,4*cosf(yaw)));
                    p.y=terrain_height(g->terrain,p.x,p.z);
                    if(p.y<WATER_LEVEL+.5f||woodland_blocks(g->terrain,p,.6f))continue;
                    g->hero.body.pos=p;g->hero.yaw=yaw;g->hero.body.grounded=true;clearing_tree=plant->position;clearing_scene=true;break;
                }
            }
            if(!clearing_scene)return 2;camera_reset_game(&a->camera,g);
        }
        if(adaptive&&!strcmp(scenario,"adaptive-ai")){
            Game *g=&a->game;g->trial.phase=TRIAL_FIGHT;g->trial.remaining=60;
            for(int k=0;k<g->creature_count;k++)g->creatures[k].alive=false;
            g->hero.body.pos=V3(0,terrain_height(&a->terrain,0,-6),-6);g->hero.yaw=0;g->hero.body.grounded=true;
            Creature *c=game_spawn(g,ARCHIVE_WARDEN,V3(0,0,-2.8f),true,false,-1);
            Creature *r=game_spawn(g,SPITTER,V3(4,0,0),true,false,-1);
            if(!c||!r)return 2;adaptive_subject=c-g->creatures;adaptive_ranged=r-g->creatures;
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"combat-parity")||!strcmp(scenario,"combat-serpent")){
            /* Practice duel on the real trial floor. The actors run the
               complete live AI and the only attacks below are input keys. */
            Game *g=&a->game;g->trial.phase=TRIAL_FIGHT;g->trial.remaining=60;
            for(int k=0;k<g->creature_count;k++)g->creatures[k].alive=false;
            g->hero.body.pos=V3(0,terrain_height(&a->terrain,0,-6),-6);
            g->hero.body.grounded=true;g->hero.yaw=0;
            const Vec3 points[]={{0,0,-3.2f},{-2.1f,0,-2.8f},{2.6f,0,-1.8f},{1,0,2}};
            const Species kinds[]={IMP,IMP,SHELL,SPITTER};
            for(int k=0;k<4;k++){Vec3 q=points[k];q.y=terrain_height(&a->terrain,q.x,q.z);game_spawn(g,kinds[k],q,true,false,-1);}
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"ritual-art")){
            Game *g=&a->game;g->hero.rank=5;g->hero.ink=200;g->hero.school=LOOM;
            g->hero.body.pos=V3(-12,terrain_height(&a->terrain,-12,-12),-12);
            g->hero.body.grounded=true;g->hero.yaw=0;a->editor_school=LOOM;
            snprintf(a->source,sizeof a->source,"%s",spell_recipe(LOOM,0));a->caret=strlen(a->source);
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"slope-motion")) {
            /* Pick an actual moderately sloping heightfield triangle near
               the original motion fixture, rather than a synthetic ramp. */
            Vec3 best=V3(-85,0,-46);float best_score=0,best_yaw=0;
            for(int z=-110;z<=-40;z+=5) for(int x=-125;x<=-65;x+=5) {
                float y=terrain_height(&a->terrain,x,z);
                if(y<WATER_LEVEL+2||game_nearest_town(V3(x,y,z),40)>=0)continue;
                float dx=(terrain_height(&a->terrain,x+2,z)-terrain_height(&a->terrain,x-2,z))/4;
                float dz=(terrain_height(&a->terrain,x,z+2)-terrain_height(&a->terrain,x,z-2))/4;
                float grade=hypotf(dx,dz);
                if(grade>.10f&&grade<.55f) {
                    float score=1-fabsf(grade-.35f);
                    if(score>best_score) {best=V3(x,y,z);best_score=score;best_yaw=atan2f(dx,dz);}
                }
            }
            best.y=terrain_height(&a->terrain,best.x,best.z);
            a->game.hero.body.pos=best;a->game.hero.body.grounded=true;
            a->game.hero.yaw=best_yaw;
            camera_reset_game(&a->camera,&a->game);
        }
        if(!strcmp(scenario,"resident-social")||!strcmp(scenario,"resident-alarm")){
            Game *g=&a->game;
            for(int j=0;j<g->creature_count;j++)if(g->creatures[j].town==0&&life_record(g,&g->creatures[j])){
                if(mind_subject<0)mind_subject=j;else {mind_neighbor=j;break;}
            }
            if(mind_neighbor<0)return 2;
            Creature *c=&g->creatures[mind_subject],*q=&g->creatures[mind_neighbor];
            g->time=74;
            Vec3 p=resident_destination(g,c),s=resident_destination(g,q);
            c->body.pos=p;q->body.pos=s;c->body.velocity=q->body.velocity=V3(0,0,0);
            if(!strcmp(scenario,"resident-alarm")){
                q->body.pos=vadd(p,V3(2.3f,0,0));
                q->body.pos.y=terrain_height(g->terrain,q->body.pos.x,q->body.pos.z);
            }
            Vec3 at=vadd(p,V3(0,0,-3.6f));at.y=terrain_height(g->terrain,at.x,at.z);
            g->hero.body.pos=at;g->hero.yaw=0;g->hero.body.grounded=true;
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"resident-home")||!strcmp(scenario,"resident-child")){
            Game *g=&a->game;
            if(!strcmp(scenario,"resident-child")){
                for(int n=0;n<110&&life_subject<0;n++){
                    g->time+=20;game_economy(g);
                    for(int j=0;j<g->creature_count;j++){
                        const Creature *c=&g->creatures[j];const ResidentLife *l=life_record(g,c);
                        if(l&&l->stage==LIFE_CHILD&&c->town==0){life_subject=j;break;}
                    }
                }
                if(life_subject<0)return 2;
                Creature *c=&g->creatures[life_subject];Vec3 p=vadd(c->body.pos,V3(0,0,-3.8f));
                p.y=terrain_height(g->terrain,p.x,p.z);g->hero.body.pos=p;g->hero.yaw=0;
            }else{
                for(int j=0;j<g->creature_count;j++)if(g->creatures[j].town==0&&g->households[j].home){life_subject=j;break;}
                if(life_subject<0)return 2;
                Creature *c=&g->creatures[life_subject];life_home=g->households[life_subject].home;
                const Building *b=&g->buildings[life_home-1];RoomPlan plan=room_plan(b);
                c->body.pos=room_world(b,V3(0,0,room_front(plan,false)+1.35f));
                c->body.pos.y=terrain_height(g->terrain,c->body.pos.x,c->body.pos.z);c->body.velocity=V3(0,0,0);
                Vec3 p=room_world(b,V3(3.1f,0,room_front(plan,false)+5.4f));
                p.y=terrain_height(g->terrain,p.x,p.z);g->hero.body.pos=p;
                g->hero.yaw=atan2f(c->body.pos.x-p.x,c->body.pos.z-p.z);g->time=1;
            }
            g->hero.body.grounded=true;camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"city-growth")||!strcmp(scenario,"city-build")){
            Game *g=&a->game;int town=!strcmp(scenario,"city-growth")?1:0;
            bool construction=!strcmp(scenario,"city-build");
            for(int n=0;n<180;n++){
                g->time+=20;game_economy(g);
                CityProject *p=&g->city_projects[town];
                if(construction&&p->active&&p->work+1==p->required&&p->builder&&
                    resident_schedule_kind(g,&g->creatures[p->builder-1])==1){
                    city_subject=p->slot-1;g->economy_time=18.5f;break;
                }
                if(!construction&&city_district_count(g,town,0)>=5){
                    for(int j=0;j<g->building_count;j++)if(g->buildings[j].town==town&&g->city_lots[j].assigned&&g->buildings[j].built){
                        city_subject=j;if(g->buildings[j].role==SHOP||g->buildings[j].role==WORKSHOP)break;
                    }
                    break;
                }
            }
            if(city_subject<0)return 2;
            const Building *b=construction?&g->city_projects[town].building:&g->buildings[city_subject];
            city_count=city_district_count(g,town,0);
            RoomPlan plan=room_plan(b);Vec3 p=room_world(b,V3(0,0,room_front(plan,false)+6.2f));
            city_goal=room_world(b,V3(0,0,room_front(plan,false)+2.6f));
            p.y=terrain_height(g->terrain,p.x,p.z);g->hero.body.pos=p;
            g->hero.yaw=atan2f(b->pos.x-p.x,b->pos.z-p.z);g->hero.body.grounded=true;
            camera_reset_game(&a->camera,g);
            printf("City route town %d population %d completed districts %u plot %d\n",town,g->towns[town].population,city_count,city_subject);
        }
        if(!strcmp(scenario,"road-growth")||!strcmp(scenario,"road-culture")){
            Game *g=&a->game;road_town=!strcmp(scenario,"road-culture")?1:0;
            CivicRoadPlan *plan=&g->civic_roads[road_town];
            /* Fast-forward the regular paid construction simulation to a
               settlement after many days. Keep the live new-world layout. */
            for(int n=0;n<180;n++){
                g->time+=20;game_economy(g);
                if(plan->count>=5&&g->towns[road_town].road_level>=(road_town==1?3:2))break;
            }
            printf("Road town %d population %d road count %d stage %d.\n",road_town,g->towns[road_town].population,plan->count,g->towns[road_town].road_level);
            if(!plan->count)return 2;
            const CivicRoad *r=&plan->built[0];
            for(int i=0;i<plan->count;i++){
                road_stages|=1u<<plan->built[i].stage;
                if(plan->built[i].stage>r->stage)r=&plan->built[i];
            }
            Vec3 start=V3(r->ax,0,r->az);road_end=V3(r->bx,0,r->bz);
            Vec3 delta=vunit(vsub(road_end,start));start=vadd(start,vmul(delta,.35f));
            g->hero.body.pos=V3(start.x,terrain_height(g->terrain,start.x,start.z),start.z);
            g->hero.yaw=atan2f(delta.x,delta.z);g->hero.body.grounded=true;
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"matter-play")||!strcmp(scenario,"element-matter")){
            Game *g=&a->game;float best=1000;
            for(int i=0;i<g->object_count;i++){
                WorldObject *o=&g->objects[i];
                if(o->kind!=OBJECT_CRATE||!o->active)continue;
                float d=xzdist(o->body.pos,V3(0,0,5));
                if(d<best){best=d;matter_subject=i;}
            }
            if(matter_subject<0)return 2;
            matter_start=g->objects[matter_subject].body.pos;
            Vec3 p=vadd(matter_start,V3(0,0,-2.8f));p.y=terrain_height(&a->terrain,p.x,p.z);
            g->hero.body.pos=p;g->hero.yaw=0;g->hero.body.grounded=true;
            g->shrine_solved=(1u<<8)-1u;g->hero.school=MANDALA;a->editor_school=MANDALA;
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"wildlife-walk")){
            Game *g=&a->game;float nearest=1e9f;
            for(int k=0;k<g->creature_count;k++){
                Creature *c=&g->creatures[k];
                if(!c->alive||!c->habitat||c->sapient||c->species!=DEER||!ecology_adult(c))continue;
                float d=xzdist(c->body.pos,V3(-111,0,109));
                if(d<nearest){nearest=d;wildlife_subject=k;}
            }
            if(wildlife_subject<0){fprintf(stderr,"No live deer in generated world\n");return 2;}
            Creature *c=&g->creatures[wildlife_subject];Vec3 pos=c->body.pos;
            Vec3 start=vadd(pos,V3(-3.2f,0,-3.3f));
            start.y=terrain_height(&a->terrain,start.x,start.z);
            g->hero.body.pos=start;g->hero.body.grounded=true;g->hero.yaw=atan2f(pos.x-start.x,pos.z-start.z);
            wildlife_phase=c->phase;g->shrine_solved=(1u<<8)-1u;
            camera_reset_game(&a->camera,g);
        }
        if (!strcmp(scenario,"painted-valley") || !strcmp(scenario,"painted-valley-play") ||
            !strcmp(scenario,"season-autumn") || !strcmp(scenario,"season-winter")) {
            a->game.hero.body.pos=V3(-111,terrain_height(&a->terrain,-111,109),109);
            a->game.hero.yaw=-1.25f;
            camera_reset_game(&a->camera,&a->game);
            a->game.shrine_solved=(1u<<8)-1u;
            if(!strcmp(scenario,"season-autumn"))a->game.time=600.f;
            if(!strcmp(scenario,"season-winter"))a->game.time=780.f;
            if(!strcmp(scenario,"painted-valley")) {
                a->screen=PHOTO;photo_begin(&a->photo,&a->camera);a->photo.yaw=.14f;a->photo.distance=7.83f;
                a->photo.pitch=.29f;a->capture_clean=true;
            }
        }
        if (!strncmp(scenario,"portrait",8)) {
            a->screen=MODEL_WORKSHOP;workshop_reset(&a->workshop);
            a->workshop.gallery=true;a->workshop.overlay=0;
            if(!strncmp(scenario,"portrait-sculpt-",16)){
                int index=atoi(scenario+16);a->workshop.group=6;a->workshop_model=index>=0&&index<workshop_sculpt_count()?index:0;
            }
            if(!strncmp(scenario,"portrait-unit-",14)){
                int index=atoi(scenario+14);a->workshop.group=5;a->workshop_model=index>=0&&index<workshop_unit_count()?index:0;
            }
            if(!strncmp(scenario,"portrait-forge-",15)){
                int index=atoi(scenario+15);
                a->workshop.group=4;a->workshop_model=index>=0&&index<workshop_forge_count()?index:0;
            }
            if(!strncmp(scenario,"portrait-beast-",15)){
                int index=atoi(scenario+15);
                a->workshop_model=index>=LANTERN_MOTH&&index<=REDACTOR?index:LANTERN_MOTH;
            }
            if(!strcmp(scenario,"portrait-imp"))a->workshop_model=IMP;
            else if(!strcmp(scenario,"portrait-shell"))a->workshop_model=SHELL;
            else if(!strcmp(scenario,"portrait-spitter"))a->workshop_model=SPITTER;
            else if(!strcmp(scenario,"portrait-dash"))a->workshop_model=DASH;
            if(!strcmp(scenario,"portrait-deer"))a->workshop_model=DEER;
            else if(!strcmp(scenario,"portrait-fox"))a->workshop_model=FOX;
            else if(!strcmp(scenario,"portrait-hare"))a->workshop_model=HARE;
            else if(!strcmp(scenario,"portrait-wolf"))a->workshop_model=WOLF;
            else if(!strcmp(scenario,"portrait-lantern")||!strcmp(scenario,"portrait-lantern-unlit")){a->workshop.group=2;a->workshop_model=!strcmp(scenario,"portrait-lantern-unlit");}
            if(!strcmp(scenario,"portrait-human")){a->workshop.group=3;a->workshop_model=0;}
            else if(!strcmp(scenario,"portrait-handborn")){a->workshop.group=3;a->workshop_model=2;}
            else if(!strcmp(scenario,"portrait-firstborn")){a->workshop.group=3;a->workshop_model=7;}
            else if(!strcmp(scenario,"portrait-serpentfolk")){a->workshop.group=3;a->workshop_model=6;}
            a->workshop.clock=a->workshop.group==3?.55f:1.f;
            a->workshop.gallery_yaw=!strcmp(scenario,"portrait-side")?1.57f:!strcmp(scenario,"portrait")?0:.65f;
            a->workshop.gallery_pitch=a->workshop.group>=4?.34f:!strcmp(scenario,"portrait")?.08f:.13f;
            a->workshop.pose=!strcmp(scenario,"portrait-cast")?2:!strcmp(scenario,"portrait-trot")?1:
                 !strcmp(scenario,"portrait-sit")?5:!strcmp(scenario,"portrait-hurt")?6:
                 !strcmp(scenario,"portrait-leap")?7:!strcmp(scenario,"portrait-fall")?8:
                 !strcmp(scenario,"portrait-land")?9:!strcmp(scenario,"portrait-glide")?10:
                 !strcmp(scenario,"portrait-claw-right")?11:!strcmp(scenario,"portrait-claw-left")?12:
                 !strcmp(scenario,"portrait-tail-spin")?13:!strcmp(scenario,"portrait-drum")?14:0;
            a->capture_clean=true;
        }
        if (story) {
            pilgrimage_start(&a->game, &a->game.pilgrimage);
            a->game.hero.body.pos = pilgrimage_target(&a->game, &a->game.pilgrimage);
        }
        if (creative)
            a->screen = CREATIVE_TOOLS;
        if (shop) {
            a->game.hero.body.pos = V3(-52, terrain_height(&a->terrain, -52, -2), -2);
            a->game.hero.coins = 72;
        }
        if (bell)
            a->game.hero.body.pos = V3(0, terrain_height(&a->terrain, 0, 5.1f), 5.1f);

        if (boss) {
            for (int k = 0; k < a->game.creature_count; k++)
                a->game.creatures[k].alive = false;
            a->game.trial.phase = TRIAL_FIGHT;
            game_spawn(&a->game, REDACTOR, V3(0, 0, 7), true, false, -1);
            a->game.hero.rank = 5;
            a->game.hero.ink = a->game.hero.max_ink = 90;
        }
        if(!strcmp(scenario,"ui-secondary")) {
            /* Stage a real village merchant entrance; the recording uses the
               normal interaction, buy/sell and wardrobe navigation inputs. */
            Game *g=&a->game;
            g->hero.coins=30;
            g->deeds.purchases=4; /* one purchase from unlocking the bell */
            for(int k=0;k<g->building_count;k++){
                Building *b=&g->buildings[k];
                if(b->town!=0||b->role!=SHOP)continue;
                b->built=true;
                RoomPlan rp=room_plan(b);RoomSlot slot;room_service_slot(b,0,&slot);
                Vec3 p=room_world(b,V3(0,rp.deck,slot.z+1.15f));
                g->hero.body.pos=p;g->hero.yaw=b->yaw+LEAF_PI;
                break;
            }
            /* Clear the doorway for the merchant interaction rather than
               accidentally initiating the nearby resident's talk menu. */
            for(int k=0;k<g->creature_count;k++){
                Creature *c=&g->creatures[k];
                if(c->sapient&&xzdist(c->body.pos,g->hero.body.pos)<5)
                    c->body.pos=vadd(c->body.pos,V3(10,0,0));
            }
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"source-moth")){
            Game *g=&a->game;
            g->hero.body.pos=V3(-56,terrain_height(g->terrain,-56,-10),-10);
            g->hero.yaw=0;g->hero.rank=3;g->hero.ink=g->hero.max_ink=10;
            g->shrine_solved|=1u<<2;
            snprintf(g->hero.spell_slots[1],sizeof g->hero.spell_slots[1],"inscribe Meadow\nhum all-lanterns\nlure all-moths");
            camera_reset_game(&a->camera,g);
        }
        if(!strcmp(scenario,"source-tree")){
            Game *g=&a->game;
            g->hero.body.pos=V3(-16,terrain_height(g->terrain,-16,-17),-17);
            g->hero.yaw=0;g->hero.rank=3;g->hero.ink=g->hero.max_ink=10;
            snprintf(g->hero.spell_slots[1],sizeof g->hero.spell_slots[1],"inscribe BloomTree\ngrowth of nearest-tree becomes 1");
            camera_reset_game(&a->camera,g);
        }
        if (!strcmp(scenario, "folk")) {
            a->game.hero.body.pos = V3(5, terrain_height(&a->terrain, 5, 4.6f), 4.6f);
        }
        if (upstairs) {
            const Building *hall = &a->game.buildings[0];
            RoomPlan p = room_plan(hall);
            Vec3 start = room_stair(p);
            start.y = p.deck;
            start.z += .60f;
            a->game.hero.body.pos = room_world(hall, start);
            a->game.hero.yaw = LEAF_PI;
        }
        if(!strcmp(scenario,"room-shop")||!strcmp(scenario,"room-human-shop")){
            int town=!strcmp(scenario,"room-human-shop");Game *g=&a->game;
            for(int i=0;i<25;i++)game_economy(g);
            for(int i=0;i<g->building_count;i++)if(g->buildings[i].town==town&&g->buildings[i].role==SHOP&&g->buildings[i].built){room_subject=i;break;}
            if(room_subject<0){fprintf(stderr,"No built shop\n");return 2;}
            const Building *b=&g->buildings[room_subject];RoomPlan p=room_plan(b);
            Vec3 start=room_world(b,V3(0,0,room_front(p,false)+1.52f));
            start.y=terrain_height(&a->terrain,start.x,start.z);
            g->hero.body.pos=start;g->hero.yaw=b->yaw+LEAF_PI;g->hero.body.grounded=true;
            g->shrine_solved=(1u<<8)-1u;camera_reset_game(&a->camera,g);
        }else if (interior) {
            Building *shop_building = &a->game.buildings[3];
            if (shop_building->town == 0 && shop_building->role == SHOP) {
                shop_building->built = true;
                a->game.hero.body.pos =
                    vadd(shop_building->pos, V3(0, 0, shop_building->length * .25f));
                a->game.hero.yaw = LEAF_PI;
            }
        }
        if(!strcmp(scenario,"heritage")) {
            a->game.time=25;
            a->game.towns[0].population=8;
            if(heritage_worker_index(&a->game,1)<0)community_spawn_resident(&a->game,0,4);
            int k=heritage_worker_index(&a->game,1);
            Vec3 site=heritage_site_position(&a->game,1),target=heritage_work_position(&a->game,1);
            if(k>=0) {
                Vec3 start=vadd(target,V3(-3,0,0));
                a->game.creatures[k].body.pos=V3(start.x,terrain_height(&a->terrain,start.x,start.z),start.z);
                a->game.creatures[k].body.velocity=V3(0,0,0);
            }
            Vec3 p=vadd(site,V3(0,0,-5));
            a->game.hero.body.pos=V3(p.x,terrain_height(&a->terrain,p.x,p.z),p.z);
            a->game.hero.yaw=0;
            camera_reset_game(&a->camera,&a->game);
        }
        if(!strcmp(scenario,"rail-precision")){
            a->game.time=1.75f;
            RailTrainPose train_pose=railway_train_pose(&a->railway.routes[0],a->game.time,0);Vec3 train=train_pose.pos,axis=V3(sinf(train_pose.yaw),0,cosf(train_pose.yaw));
            Vec3 side=vunit(V3(axis.z,0,-axis.x));
            Vec3 mark=vsub(train,vmul(side,5.8f));
            mark.y=terrain_height(&a->terrain,mark.x,mark.z);
            a->game.hero.body.pos=mark;
            a->game.hero.yaw=atan2f(train.x-mark.x,train.z-mark.z);camera_reset_game(&a->camera,&a->game);
        }
        if(!strcmp(scenario,"precision-village")){
            for(int k=0;k<25;k++)game_economy(&a->game);
            const Building *work=NULL;
            for(int k=0;k<a->game.building_count;k++){
                const Building *b=&a->game.buildings[k];
                if(b->town==1&&b->role==WORKSHOP&&b->built&&b->hp>0){work=b;break;}
            }
            if(work){
                Vec3 p=community_artifact_position(&a->game,1);
                Vec3 at=vadd(p,rotate_y(V3(2.4f,0,4.6f),work->yaw));
                at.y=terrain_height(&a->terrain,at.x,at.z);
                a->game.hero.body.pos=at;a->game.hero.yaw=atan2f(p.x-at.x,p.z-at.z);
                community_artifact_operate(&a->game,1);
            }
            camera_reset_game(&a->camera,&a->game);
        }
        if (village) {
            for (int k = 0; k < 25; k++)
                game_economy(&a->game);
            float x=!strcmp(scenario,"village-human")?320.f:-300.f;
            float z=!strcmp(scenario,"village-human")?77.f:-118.f;
            a->game.hero.body.pos = V3(x, terrain_height(&a->terrain,x,z),z);
            a->game.hero.yaw = -.40f;
        }
        if(!strcmp(scenario,"resident-motion")) {
            Game *g=&a->game;
            g->time=45.f;g->shrine_solved=(1u<<8)-1u;
            for(int k=0;k<g->creature_count;k++) {
                Creature *c=&g->creatures[k];
                if(!c->alive||!c->citizen||c->hostile||c->soldier||c->species!=HUMAN||
                   c->job!=JOB_WORKSHOP||resident_schedule_kind(g,c)!=1)continue;
                resident_subject=k;Vec3 work=resident_destination(g,c);
                c->body.pos=work;c->body.velocity=V3(0,0,0);c->body.grounded=true;
                Vec3 mark=vadd(work,V3(0,0,-2.4f));mark.y=terrain_height(g->terrain,mark.x,mark.z);
                g->hero.body.pos=mark;g->hero.body.grounded=true;g->hero.yaw=0;
                camera_reset_game(&a->camera,g);break;
            }
        }
        if (ruin) {
            Vec3 p = vadd(ruin_defs[0].pos, V3(0, 0, 25));
            p.y = terrain_height(&a->terrain, p.x, p.z);
            a->game.hero.body.pos = p;
            a->game.hero.yaw = LEAF_PI;
        }
        if (!strcmp(scenario, "menus") || !strcmp(scenario, "ui-visual"))
            a->screen = TITLE;
        if (!strcmp(scenario, "ui-programmer"))
            a->settings.hud = 3;
        if (!strcmp(scenario, "ui-book"))
            a->screen = GRIMOIRE;
        if (!strcmp(scenario, "ui-workshop")||!strcmp(scenario,"forge-gallery")||!strcmp(scenario,"forge-materials")||!strcmp(scenario,"unit-gallery")||!strcmp(scenario,"sculpt-gallery")||!strcmp(scenario,"sculpt-assembly")) {
            a->screen = MODEL_WORKSHOP;
            workshop_reset(&a->workshop);
            if(!strcmp(scenario,"sculpt-gallery")||!strcmp(scenario,"sculpt-assembly")){
                a->workshop.group=6;a->workshop_model=!strcmp(scenario,"sculpt-assembly")?24:7;a->workshop.overlay=3;a->selection=1;
            }else if(!strcmp(scenario,"unit-gallery")){
                a->workshop.group=5;a->workshop_model=15;a->workshop.overlay=3;a->selection=1;
            }else if(!strcmp(scenario,"forge-gallery")||!strcmp(scenario,"forge-materials")){
                a->workshop.group=4;a->workshop_model=!strcmp(scenario,"forge-materials")?8:0;
                a->workshop.overlay=3;a->selection=1;
            }
        }
        if (!strcmp(scenario, "ui-journal"))
            a->screen = PLAY;
        if (!strcmp(scenario, "ui-mods"))
            a->screen = MODS;

        if (!strcmp(scenario, "archive"))
            a->screen = GRIMOIRE;
        if (selection) {
            a->mode = STORY;
            a->chosen_seed = seed;
            a->screen = CHARACTER_SELECT;
        }
    }
    SDL_AudioDeviceID device = 0;
    FILE *audio_record = audio_path ? fopen(audio_path, "wb") : NULL;
    LeafAudio audio = {0};
    float audio_buf[1470 * 2];
    unsigned audio_counts[LEAF_CUE_COUNT]={0};
    if (!test && SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
        SDL_AudioSpec want = {.freq = 44100,
                              .format = AUDIO_F32SYS,
                              .channels = 2,
                              .samples = 1024},
                      got;
        device = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);
        if (device) {
            leaf_score_valley(&audio.score, 0, false);
            SDL_PauseAudioDevice(device, 0);
        }
    }
    Input in = {0};
    uint64_t start = SDL_GetPerformanceCounter(), last = start,
             freq = SDL_GetPerformanceFrequency();
    bool was_edit = false;
    Vec3 initial = a->game.hero.body.pos;
    int n = 0;
    unsigned ritual_loom=0,ritual_mandala=0,ritual_field=0,ritual_shot=0;
    unsigned motion_observed=0,live_plants=0,live_swings=0,foe_wind=0,foe_strike=0,foe_recover=0,foe_hit=0,foe_death=0,resident_work=0,resident_dialogue=0;
    bool saw_natural_vortex=false,saw_water_vortex=false;
    bool saw_projectile=false,saw_vortex=false,saw_fire_vortex=false,saw_water=false,saw_steam=false,saw_heritage=false;
    bool trial_recorded = false;
    TrialScorebook scores = {0};
    if (!test)
        trial_scorebook_load(&scores, "tanuki-trials.dat");
    while (!a->quit) {
        uint64_t now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / freq;
        last = now;
        if (test)
            dt = 1.f / 30;
        else
            dt = clampf(dt, .001f, .05f);
        bool edit = a->screen == GRIMOIRE || a->screen == SEED_SELECT || a->screen == SPELL_NAME;
        if (edit != was_edit) {
            if (edit)
                SDL_StartTextInput();
            else
                SDL_StopTextInput();
            was_edit = edit;
        }
        poll(&in, edit);
        if(!test){int lw,lh,dw,dh;SDL_GetWindowSize(win,&lw,&lh);SDL_GL_GetDrawableSize(win,&dw,&dh);
            if(lw>0&&lh>0){in.mx=in.mx*dw/lw;in.my=in.my*dh/lh;}
        }
        bool spell_page = a->screen == GRIMOIRE || a->screen == SPELL_ARCHIVE ||
                          a->screen == PATTERNS || a->screen == COMPENDIUM ||
                          a->screen == SPELL_NAME;
        int clipboard_request = a->spell_clipboard_request;
        a->spell_clipboard_request = 0;
        if (spell_page && (in.down[KEY_CTRL] || clipboard_request)) {
            if (in.pressed[KEY_C] || clipboard_request == 1) {
                char share[SPELL_MAX_SOURCE + 32];
                School school = a->editor_school;
                const char *source = app_spell_clipboard_source(a, &school);
                if (source && *source) {
                    spell_share_encode(school, source, share);
                    SDL_SetClipboardText(share);
                    snprintf(a->status, sizeof a->status, "Spell copied to clipboard.");
                }
            }
            if (in.pressed[KEY_V] || clipboard_request == 2) {
                char *p = SDL_GetClipboardText();
                if (p) {
                    School school = a->editor_school;
                    char decoded[SPELL_MAX_SOURCE];
                    if (spell_share_decode(p, &school, decoded))
                        app_spell_clipboard_paste(a, school, decoded);
                    else
                        app_spell_clipboard_paste(a, a->editor_school, p);
                    SDL_free(p);
                }
                in.text[0] = 0;
            }
        }
        if (test) {
            memset(&in, 0, sizeof in);
            if(rival_rain){
                if(n>=70&&n<91)in.down[KEY_D]=true;
                if(n>=105&&n<130)in.down[KEY_A]=true;
                if(n==119)in.dodge=true;
                if(n==150)in.attack=true;
            }else if(source_strikes){
                if(n>=21&&n<45)in.down[KEY_D]=true;
                if(n>=55&&n<70)in.down[KEY_S]=true;
                if(n>=100&&n<126)in.down[KEY_A]=true;
                if(n==30||n==85||n==140)in.dodge=true;
                if(n==94||n==155)in.pressed[KEY_1]=true;
                if(n==65||n==170)in.pressed[KEY_4]=true;
                if(n==52||n==135||n==185)in.attack=true;
            }else if(punctuation_fight){
                in.down[KEY_W]=n>=5&&n<38;
                in.down[KEY_D]=n>=44&&n<90;
                in.down[KEY_A]=n>=132&&n<172;
                if(n==12||n==130)in.pressed[KEY_1]=true;
                if(n==40||n==162)in.pressed[KEY_4]=true;
                if(n==88)in.pressed[KEY_Z]=true;
                if(n==55||n==152)in.dodge=true;
                if(n==45||n==100||n==142||n==180)in.attack=true;
            }else if(population_stream){
                in.down[KEY_W]=n>8&&n<95;
                in.down[KEY_RIGHT]=n>=95&&n<121;
                in.down[KEY_W]|=n>=121&&n<180;
            }else if(arena_reference){
                /* Same no-input wave clock as the original reference. */
                if(locomotion_reference){
                    if(n==69)for(int k=0;k<a->game.creature_count;k++){a->game.creatures[k].rooting=1;a->game.creatures[k].status_time=1000;}
                    int k=n-69;
                    if(k>=0&&k<15)in.down[KEY_W]=true;
                    if(k>=25&&k<37){in.down[KEY_W]=true;in.down[KEY_SHIFT]=true;}
                    if(k==47){in.down[KEY_S]=true;in.dodge=true;}
                    if(k==75)in.pressed[KEY_SPACE]=true;
                    if(k>=77&&k<88)in.down[KEY_W]=true;
                }
                if(action_reference){
                    if(n==69)for(int j=0;j<a->game.creature_count;j++){
                        a->game.creatures[j].body.pos=V3(10,0,10);
                        a->game.creatures[j].rooting=1;a->game.creatures[j].status_time=1000;
                    }
                    int k=n-69;
                    if(k==0||k==17||k==26){in.attack=true;in.down[KEY_W]=true;}
                    if(k==2){in.dodge=true;in.down[KEY_S]=true;}
                    if(k==35)in.pressed[KEY_G]=true;
                    if(k==70)in.pressed[KEY_SPACE]=true;
                    if(k>=72&&k<83)in.down[KEY_W]=true;
                }
                if(imp_reference&&n==69&&a->game.creature_count==3){
                    a->game.creatures[1].alive=false;a->game.creatures[2].alive=false;
                }
            }else if(arena_parity){
                if(n>75&&n<115)in.down[KEY_W]=true;
                if(n==92||n==218)in.pressed[KEY_2]=true;
                if(n==145)in.pressed[KEY_1]=true;
                if(n==169||n==245)in.dodge=true;
                if(n==190)in.pressed[KEY_Z]=true;
                if(n>180&&n<212)in.down[KEY_D]=true;
                if(n==120||n==163||n==252)in.attack=true;
            }else if(rival_scene){
                if(n>75&&n<110)in.down[KEY_W]=true;
                if(n>145&&n<169)in.down[KEY_D]=true;
                if(n==156||n==225)in.dodge=true;
                if(n==185||n==245)in.attack=true;
                if(!strcmp(scenario,"rival-gama")&&n==195)in.pressed[KEY_5]=true;
            }else if (!strcmp(scenario,"painted-valley") || !strncmp(scenario,"portrait",8)) {
                /* Deterministic capture only. */
             } else if(!strcmp(scenario,"photo-parity")){
                if(n==12)in.pressed[KEY_P]=true;
                if(n==30||n==49||n==68||n==87||n==106)in.pressed[KEY_TAB]=true;
                if(n==40||n==60||n==80)in.pressed[KEY_T]=true;
                if(n==53)in.pressed[KEY_V]=true;
                if(n>=24&&n<48)in.down[KEY_RIGHT]=true;
                if(n>=72&&n<95)in.down[KEY_R]=true;
                if(n>=90&&n<106)in.down[KEY_Z]=true;
                if(n==116||n==144)in.pressed[KEY_ENTER]=true;
                if(n==137)in.pressed[KEY_H]=true;
                if(n==169)in.pressed[KEY_P]=true;
            } else if(mind_subject>=0){
                Creature *c=&a->game.creatures[mind_subject];Vec3 p=a->game.hero.body.pos;
                float delta=remainderf(atan2f(c->body.pos.x-p.x,c->body.pos.z-p.z)-a->game.hero.yaw,LEAF_TAU);
                in.down[KEY_LEFT]=delta>.10f;in.down[KEY_RIGHT]=delta<-.10f;
                if(!strcmp(scenario,"resident-alarm")&&n==12){
                    a->editor_school=MANDALA;a->game.hero.school=MANDALA;
                    snprintf(a->source,sizeof a->source,"seal Test { emit fire 1 12; }");in.pressed[KEY_Q]=true;
                }else if(!strcmp(scenario,"resident-social")){
                    in.down[KEY_W]=n>40&&n<110&&fabsf(delta)<.2f&&xzdist(p,c->body.pos)>4.5f;
                }
            } else if(life_subject>=0){
                Creature *c=&a->game.creatures[life_subject];Vec3 p=a->game.hero.body.pos;
                if(!life_home){
                    float delta=remainderf(atan2f(c->body.pos.x-p.x,c->body.pos.z-p.z)-a->game.hero.yaw,LEAF_TAU);
                    in.down[KEY_LEFT]=delta>.1f;in.down[KEY_RIGHT]=delta<-.1f;
                    in.down[KEY_W]=fabsf(delta)<.26f&&xzdist(p,c->body.pos)>4.2f;
                }else in.down[KEY_W]=n>8&&n<22;
            } else if(city_subject>=0){
                Vec3 p=a->game.hero.body.pos;
                float delta=remainderf(atan2f(city_goal.x-p.x,city_goal.z-p.z)-a->game.hero.yaw,LEAF_TAU);
                in.down[KEY_LEFT]=delta>.1f;in.down[KEY_RIGHT]=delta<-.1f;
                in.down[KEY_W]=(n>20&&n<110&&fabsf(delta)<.25f&&xzdist(p,city_goal)>.4f);
            } else if(road_town>=0){
                Vec3 p=a->game.hero.body.pos;
                float delta=remainderf(atan2f(road_end.x-p.x,road_end.z-p.z)-a->game.hero.yaw,LEAF_TAU);
                in.down[KEY_LEFT]=delta>.10f;in.down[KEY_RIGHT]=delta<-.10f;
                in.down[KEY_W]=fabsf(delta)<.22f&&xzdist(p,road_end)>.65f;
            } else if(!strcmp(scenario,"element-matter")){
                Vec3 p=a->game.hero.body.pos,q=a->game.objects[matter_subject].body.pos;
                float target=atan2f(q.x-p.x,q.z-p.z),delta=remainderf(target-a->game.hero.yaw,LEAF_TAU);
                in.down[KEY_LEFT]=delta>.07f;in.down[KEY_RIGHT]=delta<-.07f;
                in.down[KEY_W]=n>15&&n<290&&fabsf(delta)<.2f&&xzdist(p,q)>3.4f;
                const char *program=n==5?"seal Fire { emit fire 1 8; }":
                    n==50?"seal Water { emit water 1 8; }":
                    n==95?"seal Wet { emit water 1 8; }":
                    n==140?"seal Cold { emit cold 1 8; }":
                    n==195?"seal Charge { emit charge 1 8; }":
                    n==240?"seal Conduct { emit water 1 8; }":NULL;
                if(program){
                    a->editor_school=MANDALA;a->game.hero.school=MANDALA;
                    snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;
                }
            } else if(!strcmp(scenario,"matter-play")){
                in.down[KEY_W]=n<39;
                if(n==47||n==110){
                    a->editor_school=MANDALA;a->game.hero.school=MANDALA;
                    snprintf(a->source,sizeof a->source,"%s",n==47?"seal Lift { rewrite nearest-object.lift = 5; }":"seal Push { rewrite nearest-object.momentum = 6; }");
                    in.pressed[KEY_Q]=true;
                }
                in.down[KEY_S]=n>=80&&n<100;
            } else if(!strcmp(scenario,"wildlife-walk")){
                const Creature *c=&a->game.creatures[wildlife_subject];
                Vec3 p=a->game.hero.body.pos;
                float delta=remainderf(atan2f(c->body.pos.x-p.x,c->body.pos.z-p.z)-a->game.hero.yaw,LEAF_TAU);
                in.down[KEY_LEFT]=delta>.12f;in.down[KEY_RIGHT]=delta<-.12f;
                in.down[KEY_W]=fabsf(delta)<.48f&&xzdist(p,c->body.pos)>3.6f;
            } else if(!strcmp(scenario,"rail-precision")){
                Vec3 p=a->game.hero.body.pos;
                Vec3 train=railway_train_pose(&a->railway.routes[0],a->game.time,0).pos;
                float delta=remainderf(atan2f(train.x-p.x,train.z-p.z)-a->game.hero.yaw,LEAF_TAU);
                in.down[KEY_LEFT]=delta>.13f;in.down[KEY_RIGHT]=delta<-.13f;
                in.down[KEY_W]=n>12&&fabsf(delta)<.55f&&xzdist(p,train)>7.5f;
            } else if(!strcmp(scenario,"precision-village")){
                in.down[KEY_A]=n>=10&&n<48;
                in.down[KEY_RIGHT]=n>=48&&n<68;
                in.down[KEY_W]=n>=68&&n<100;
            } else if (!strcmp(scenario,"painted-valley-play")||!strcmp(scenario,"season-autumn")||
                        !strcmp(scenario,"season-winter")) {
                in.down[KEY_W]=n<70;in.down[KEY_A]=n>=70&&n<125;in.down[KEY_LEFT]=n>=70&&n<125;
            } else if (!strcmp(scenario,"slope-motion")) {
                in.down[KEY_W]=n<90;
                in.down[KEY_LEFT]=n>=90&&n<118;
                in.down[KEY_W]|=n>=118&&n<175;
            } else if(pattern_scene){
                if(n==2)in.pressed[KEY_F1]=true;
                if(n==6){in.click=true;in.mx=720;in.my=475;}
                if(n>=10&&n<=28&&(n-10)%3==0){in.click=true;in.mx=135;in.my=434;}
                if(n==31||n==33)in.pressed[KEY_DOWN]=true;
                if(n==38)in.pressed[KEY_T]=true;
                if(n==57)in.pressed[KEY_ENTER]=true;
                if(n==68){in.down[KEY_CTRL]=true;in.pressed[KEY_Q]=true;}
                const char *program=n==102?"inscribe Ice\nfrost-state of nearest-wet becomes 1":
                    n==138?"inscribe Crack\nfracture of nearest-frozen becomes 1":
                    n==174?"inscribe Chain\nmonsoon of nearest-foe becomes 1\nconduction of nearest-wet becomes 1":
                    n==210?"inscribe Storm\nmonsoon of nearest-foe becomes 1\ntempest of nearest-wet becomes 1":NULL;
                if(program){a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
            } else if(vortex_fight){
                const char *program=n==5?"seal Manifest { conjure vortex; }":n==34?"seal Flame { emit fire 2 16; }":NULL;
                if(program){a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
                in.down[KEY_S]=n>=65&&n<85;
            } else if(weave_scene){
                const char *program=weave_forms?(n==5?"warp 1 3 2 thread wind form beam flow jet 2 hold 4 slide 4 bind":
                    n==40?"warp 3 3 3 thread ink form ring flow updraft 6 hold 4 bind":
                    n==67?"dye ink water":n==102?"dye ink fire":n==135?"cast-off 8 0":NULL):
                    (n==5?"warp 1 2 2 thread wind form disc flow jet 2 hold 4 slide 6 bind":
                    n==40?"warp 3 3 2 thread ink form disc flow orbit 6 hold 4 bind":
                    n==67?"dye ink fire":n==135?"cast-off 8 0":NULL);
                if(program){a->editor_school=LOOM;a->game.hero.school=LOOM;snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
                in.down[KEY_W]=n>=88&&n<101;
            } else if(glyph_scene){
                const char *program=n==2?"seal Lanterns { repeat 3 { rewrite nearest-lantern.radiance = 1; } }":
                    n==42?"seal Flame { emit fire 1 16; }":
                    n==132?"inscribe MoonBolt\nsend ink with 1 across 16":NULL;
                if(program){a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
                if(n==95||n==105)in.pressed[KEY_Z]=true;
            } else if(defence_scene){
                if(n==45){
                    /* Begin a second ordinary Shellback wind-up while the
                       player reads Mirror. No impact is injected. */
                    Game *g=&a->game;
                    for(int k=0;k<g->creature_count;k++){
                        Creature *c=&g->creatures[k];if(!c->alive||c->species!=SHELL)continue;
                        c->recover=0;c->attack=.95f;c->attack_duration=.95f;c->attack_kind=ATTACK_SLAM;
                        c->tele_origin=c->body.pos;c->aim=vunit(vsub(g->hero.body.pos,c->body.pos));break;
                    }
                }
                /* Regular player inputs against live enemies, with no
                   fabricated impact or direct HP changes during the run. */
                const char *program=n==1?"inscribe Ward\nprotection of self becomes 1":
                    n==45?"inscribe Mirror\nreflection of self becomes 1":
                    n==105?"inscribe Mark\nsignature of nearest-foe becomes 1":
                    n==135?"inscribe Flame\nheat of nearest-foe becomes 1":
                    n==170?"inscribe Ward\nprotection of self becomes 1":
                    n==215?"inscribe Mirror\nreflection of self becomes 1":NULL;
                if(program){a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
                if(n==94||n==153||n==195||n==252)in.attack=true;
                if(n==192)in.pressed[KEY_CTRL]=true;
                in.down[KEY_W]=(n>=85&&n<94)||(n>=185&&n<192);
            } else if(aura_scene){
                const char *program=n==4?"inscribe Ward\nprotection of self becomes 1":
                    n==30?"inscribe Mirror\nreflection of self becomes 1":
                    n==55?"inscribe Mark\nsignature of nearest-foe becomes 1":
                    n==89?"inscribe Rain\nwetness of nearest-foe becomes 1":
                    n==123?"inscribe Rime\nfrost-state of nearest-wet becomes 1":
                    n==159?"inscribe Crack\nfracture of nearest-frozen becomes 1":
                    n==192?"inscribe Flame\nheat of nearest-foe becomes 1":NULL;
                if(program){a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
                in.down[KEY_D]=n>=66&&n<75;
            } else if(elemental_scene){
                const char *program=n==4?"inscribe Ice\nwetness of nearest-foe becomes 1\nfrost-state of nearest-wet becomes 1":
                    n==40?"inscribe Crack\nfracture of nearest-frozen becomes 1":
                    n==75?"inscribe Chain\nwetness of all-foes becomes 1\nconduction of nearest-wet becomes 1":
                    n==119?"inscribe Storm\nwetness of all-foes becomes 1\ntempest of nearest-wet becomes 1":NULL;
                if(program){a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
                if(n==158){a->journal_tab=JOURNAL_MAGIC;in.pressed[KEY_J]=true;}
            } else if(squad_test){
                if(n==12||n==54||n==96||n==138){in.down[KEY_D]=true;in.pressed[KEY_CTRL]=true;}
                if(n==27||n==37||n==72||n==85||n==119||n==155)in.attack=true;
                if(n==105){a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"seal Flame { emit fire 2 16; }");in.pressed[KEY_Q]=true;}
                in.down[KEY_D]|=n>=0&&n<18;in.down[KEY_S]=n>=58&&n<78;
                in.down[KEY_A]=n>=120&&n<145;
            } else if(shot_front>=0){
                if(n==8||n==60||n==112){
                    a->editor_school=MANDALA;a->game.hero.school=MANDALA;
                    snprintf(a->source,sizeof a->source,n==60?"seal Water { emit water 2 16; }":"seal Flame { emit fire 2 16; }");in.pressed[KEY_Q]=true;
                }
                in.down[KEY_D]=n>=137&&n<160;
            } else if(resource_site>=0){
                if(n==5||n==15||n==25||n==35||n==45||n==55||n==65||n==75||n==105)in.pressed[KEY_E]=true;
                if(n==132){a->ledger_town=0;in.pressed[KEY_F8]=true;}
                if(n==164)in.pressed[KEY_ESC]=true;
                in.down[KEY_A]=n>=165&&n<190;
            } else if(rail_trip){
                if(n<32){in.down[KEY_LEFT]=n<12;in.down[KEY_W]=n>=12&&n<28;}
                if(n==35)in.pressed[KEY_E]=true;
                if(n==70)in.pressed[KEY_2]=true;
                if(n==72){camera_reset_game(&a->camera,&a->game);a->game.hero.yaw=LEAF_PI;}
                in.down[KEY_A]=n>=85&&n<115;
                in.down[KEY_RIGHT]=n>=115&&n<140;
            } else if(refugee_group>=0){
                Game *g=&a->game;RefugeeJourney *j=&g->refugees[refugee_group];
                if(n==2)in.pressed[KEY_E]=true;
                if(n>2&&n<100&&j->active){
                    Vec3 p=g->hero.body.pos;float delta=remainderf(atan2f(j->pos.x-p.x,j->pos.z-p.z)-g->hero.yaw,LEAF_TAU);
                    in.down[KEY_LEFT]=delta>.15f;in.down[KEY_RIGHT]=delta<-.15f;
                    in.down[KEY_W]=fabsf(delta)<.75f&&xzdist(p,j->pos)>3;
                }
                if(n==102){a->ledger_town=4;in.pressed[KEY_F8]=true;}
                if(n==134)in.pressed[KEY_ESC]=true;
                if(n==140){
                    refugee_advance(g,1200);
                    refugee_arrived=!j->active&&g->towns[refugee_target].population>refugee_pop;
                    a->ledger_town=refugee_target;
                }
                if(n==146)in.pressed[KEY_F8]=true;
            } else if(market_stage_shop>=0){
                Game *g=&a->game;
                if(n==3||n==88||n==149)in.pressed[KEY_E]=true;
                if(n==10||n==12||n==14||n==91||n==93||n==95||n==156||n==158||n==160)in.pressed[KEY_DOWN]=true;
                if(n==24||n==38||n==50||n==190)in.pressed[KEY_ENTER]=true;
                if(n==70||n==130)in.pressed[KEY_ESC]=true;
                if(n==85){
                    g->time+=181;market_dispatch(g);
                    game_notice(g,"The old imports sold out; Whitepine sends fresh glass.");
                }
                if(n==140){
                    /* Accelerate the journey, not the stocking transaction. */
                    caravan_advance(g,600);community_deliver_cargo(g);
                    market_after=market_stock(g,0,TRADE_GLASS);
                    game_notice(g,"Trade delivery arrived from Whitepine.");
                }
            } else if(crisis_hall>=0){
                if(n==5||n==91)in.pressed[KEY_F8]=true;
                if(n==31||n==151)in.pressed[KEY_ESC]=true;
                if(n==40||n==60){a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"seal Ruin { emit fire 4 16; }");in.pressed[KEY_Q]=true;}
                if(n==89&&a->game.buildings[crisis_hall].hp<=0){
                    Game *g=&a->game;
                    for(int k=0;k<13;k++){g->time+=20;caravan_advance(g,20);game_economy(g);}
                    crisis_advanced=true;a->ledger_town=1;game_notice(g,"Thirteen economy turns later: food supply interrupted.");
                }
                in.down[KEY_W]=n>=154&&n<190;
            } else if(kinetic_break_scene){
                const char *program=n==10?"inscribe Push\nmomentum of nearest-natural becomes 4":n==45?"seal Impact { emit ink 8 16; }":n==75?"seal Impact { emit ink 8 16; }":NULL;
                if(program){a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
                in.down[KEY_W]=n>=82&&n<125;
            } else if(kinetic_scene){
                const char *program=n==20?"inscribe Feather\nmass of nearest-natural becomes 0.4":n==100?"inscribe Drift\nside-momentum of nearest-natural becomes 1":NULL;
                if(program){a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
                in.down[KEY_W]=n>=70&&n<90;
            } else if(water_magic_scene){
                const char *program=n==5?"inscribe CreekBolt\ndraw water with 2 across 12":n==35?"seal Frost { lay cold; }":
                    n==85?"warp 1 2 2 thread wind form disc flow orbit 2 hold 4 bind dye wind water":
                    n==128?"dye ink fire":NULL;
                if(program){a->editor_school=n<85?MANDALA:LOOM;a->game.hero.school=a->editor_school;
                    snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
                in.down[KEY_W]=n>=43&&n<64;
            } else if(water_scene){
                in.down[KEY_W]=n>=12&&n<135;
                if(n==78&&!strcmp(scenario,"water-pool")){
                    a->editor_school=MANDALA;a->game.hero.school=MANDALA;snprintf(a->source,sizeof a->source,"seal Tide { travel tidewalk; }");
                    in.pressed[KEY_Q]=true;
                }
            } else if(wagon_slot>=0){
                if(n==35)in.pressed[KEY_E]=true;
                if(n>=35){
                    Vec3 p=a->game.hero.body.pos,q=a->game.caravans[wagon_slot].pos;
                    float delta=remainderf(atan2f(q.x-p.x,q.z-p.z)-a->game.hero.yaw,LEAF_TAU);
                    in.down[KEY_LEFT]=delta>.08f;in.down[KEY_RIGHT]=delta<-.08f;
                    in.down[KEY_W]=fabsf(delta)<.7f;in.down[KEY_SHIFT]=in.down[KEY_W];
                }
            } else if(clearing_scene){
                if(n==25){a->editor_school=MANDALA;a->game.hero.school=MANDALA;
                    snprintf(a->source,sizeof a->source,"seal Clearing { conjure vortex; }");in.pressed[KEY_Q]=true;}
                in.down[KEY_W]=n>=85&&n<135;
            } else if(history_town>=0){
                bool destroy=!strcmp(scenario,"history-destroy");
                if(!destroy){
                    in.down[KEY_W]=n<16;
                    if(n==30)in.pressed[KEY_E]=true;
                    if(n==65||n==85||n==105)in.pressed[KEY_DOWN]=true;
                    if(n==125||n==140||n==155)in.pressed[KEY_F]=true;
                }else{
                    if(n==10||n==65){
                        a->editor_school=MANDALA;a->game.hero.school=MANDALA;
                        snprintf(a->source,sizeof a->source,"seal Demolish { emit fire 4 12; }");in.pressed[KEY_Q]=true;
                    }
                    if(n==125)in.pressed[KEY_J]=true;
                    if(n==145||n==165)in.pressed[KEY_DOWN]=true;
                }
            } else if(adaptive_subject>=0){
                Game *g=&a->game;Creature *c=&g->creatures[adaptive_subject];
                if(!c->alive)c=&g->creatures[adaptive_ranged];
                Vec3 p=g->hero.body.pos,q=c->body.pos;
                float delta=remainderf(atan2f(q.x-p.x,q.z-p.z)-g->hero.yaw,LEAF_TAU);
                in.down[KEY_LEFT]=delta>.12f;in.down[KEY_RIGHT]=delta<-.12f;
                float distance=xzdist(p,q);
                bool evade=c->attack>0&&c->attack<.29f&&distance<5;
                if(evade){in.down[(c->attack_index%2)?KEY_D:KEY_A]=true;in.pressed[KEY_CTRL]=true;}
                else if(distance>3.1f&&fabsf(delta)<.36f)in.down[KEY_W]=true;
                else if(distance<3.4f&&c->recover>.25f&&n%12==0)in.attack=true;
                if(n%68==37&&distance<6){in.down[KEY_D]=true;in.pressed[KEY_CTRL]=true;}
            } else if(!strcmp(scenario,"combat-parity")||!strcmp(scenario,"combat-serpent")){
                /* Approach, right/left/spin combo, roll, drum, then cast. */
                in.down[KEY_W]=n<8;
                if(n==9||n==14||n==24||n==38||n==53||n==70||n==151||n==172)in.attack=true;
                if(n==81||n==182)in.pressed[KEY_CTRL]=true;
                in.down[KEY_D]=n>=80&&n<98;
                if(n==101)in.pressed[KEY_G]=true;
                if(n==137){a->editor_school=MANDALA;snprintf(a->source,sizeof a->source,"seal Flame { emit fire 2 16; }");in.pressed[KEY_Q]=true;}
                if(n>=150&&n<175)in.down[KEY_W]=true;
            } else if (!strcmp(scenario,"motion")) {
                in.down[KEY_W]=n<28;
                if(n==30) in.pressed[KEY_SPACE]=true;
                if(n==72||n==84||n==96) in.attack=true;
                if(n==120) in.pressed[KEY_G]=true;
                if(n==158) in.pressed[KEY_CTRL]=true;
            } else if (!strcmp(scenario, "training")) {
                Vec3 mark;
                int step = a->training.index;
                if (a->screen == DIALOGUE) {
                    if (n % 20 == 0)
                        in.pressed[KEY_ENTER] = true;
                } else if (step == 0)
                    in.down[KEY_RIGHT] = true;
                else if (training_marker(&a->training, &a->game, &mark)) {
                    Vec3 p = a->game.hero.body.pos;
                    float delta = remainderf(atan2f(mark.x - p.x, mark.z - p.z) - a->game.hero.yaw,
                                             2 * LEAF_PI);
                    in.down[KEY_LEFT] = delta > .12f;
                    in.down[KEY_RIGHT] = delta < -.12f;
                    if (fabsf(delta) < .35f)
                        in.down[KEY_W] = true;
                    if (step == 4 && xzdist(p, mark) < 3.8f && n % 10 == 0)
                        in.pressed[KEY_E] = true;
                } else if (step == 2) {
                    in.down[KEY_W] = true;
                    in.down[KEY_SHIFT] = true;
                } else if (step == 3 && n % 20 == 0)
                    in.pressed[KEY_SPACE] = true;
            } else if (!strcmp(scenario, "story")) {
                if (n % 24 == 5 && a->game.pilgrimage.stage == 0)
                    in.pressed[KEY_ENTER] = true;
                if (n >= 270 && a->screen == PLAY)
                    in.down[KEY_W] = true;
            } else if(!strcmp(scenario,"source-tree")||!strcmp(scenario,"source-moth")){
                if(n==60)in.pressed[KEY_2]=true;
            } else if(!strcmp(scenario,"source-hud")){
                if(n<60)in.down[KEY_W]=true;
                if(n==64)in.pressed[KEY_3]=true;
                if(n==105)in.pressed[KEY_B]=true;
                if(n>=115&&n<145)in.down[KEY_A]=true;
                if(n==152)in.pressed[KEY_E]=true;
                if(n==170&&a->screen==GRIMOIRE)in.pressed[KEY_ESC]=true;
            } else if(!strcmp(scenario,"illustrated-valley")||!strcmp(scenario,"living-opening")){
                in.down[KEY_W]=n<90;
                if(n>=170){
                    /* Turn toward the western garden path instead of walking
                       into Bunbuku's pavilion after the casting demonstration. */
                    Vec3 p=a->game.hero.body.pos,goal=V3(-5,0,10);
                    float delta=remainderf(atan2f(goal.x-p.x,goal.z-p.z)-a->game.hero.yaw,LEAF_TAU);
                    in.down[KEY_LEFT]=delta>.12f;in.down[KEY_RIGHT]=delta<-.12f;
                    in.down[KEY_W]=fabsf(delta)<.52f && xzdist(p,goal)>1.f;
                }
                if(n==100)in.pressed[KEY_F1]=true;
                if(n==125){in.down[KEY_CTRL]=true;in.pressed[KEY_Q]=true;}
                if(n==160&&a->screen==GRIMOIRE)in.pressed[KEY_ESC]=true;
            } else if(!strcmp(scenario,"ui-secondary")) {
                if(n==12)in.pressed[KEY_E]=true;
                if(n==50)in.pressed[KEY_ENTER]=true;
                if(n==84)in.pressed[KEY_TAB]=true;
                if(n==111)in.pressed[KEY_ENTER]=true;
                if(n==138)in.pressed[KEY_ESC]=true;
                if(n==156)in.pressed[KEY_I]=true;
                if(n==164)in.pressed[KEY_TAB]=true;
                if(n==178)in.pressed[KEY_RIGHT]=true;
                if(n==204)in.pressed[KEY_DOWN]=true;
                if(n==215)in.pressed[KEY_RIGHT]=true;
                if(n==238||n==246)in.pressed[KEY_ESC]=true;
                if(n>=255)in.down[KEY_W]=true;
            } else if (!strcmp(scenario, "shop")) {
                if (n == 5)
                    in.pressed[KEY_E] = true;
                if (n == 55)
                    in.pressed[KEY_TAB] = true;
                if (n == 80 || n == 115 || n == 140 || n == 165 || n == 190 || n == 215)
                    in.pressed[KEY_ENTER] = true;
            } else if (!strcmp(scenario, "bell")) {
                if (n == 5)
                    in.pressed[KEY_E] = true;
                if (n == 60 || n == 90 || n == 135 || n == 165)
                    in.pressed[KEY_ENTER] = true;
                if (n >= 175 && a->screen == PLAY)
                    in.down[KEY_W] = true;
            } else if (!strcmp(scenario, "creative")) {
                if (n == 10) {
                    in.click = true;
                    in.mx = 360;
                    in.my = 181;
                } /* climate profile */
                if (n == 22) {
                    in.click = true;
                    in.mx = 360;
                    in.my = 181;
                }
                if (n == 40) {
                    in.click = true;
                    in.mx = 360;
                    in.my = 294;
                } /* spawn */
                if (n == 60) {
                    in.pressed[KEY_TAB] = true;
                }
                if (n == 75) {
                    in.click = true;
                    in.mx = 360;
                    in.my = 190;
                } /* stone */
                if (n == 100) {
                    a->editor_school = MANDALA;
                    snprintf(a->source, sizeof a->source, "seal Rock { conjure boulder; }");
                    in.pressed[KEY_Q] = true;
                }
                if (n >= 120 && n < 195)
                    in.down[KEY_W] = true;
            } else if (!strcmp(scenario,"sculpt-gallery")||!strcmp(scenario,"sculpt-assembly")) {
                if(n&&n%48==0)in.pressed[KEY_RIGHT]=true;
            } else if (!strcmp(scenario,"unit-gallery")) {
                if(n&&n%48==0)in.pressed[KEY_RIGHT]=true;
            } else if (!strcmp(scenario,"forge-materials")) {
                if(n==72)in.pressed[KEY_RIGHT]=true;
            } else if (!strcmp(scenario,"forge-gallery")) {
                if(n>0&&n%48==0)in.pressed[KEY_RIGHT]=true;
            } else if (!strcmp(scenario, "ui-workshop")) {
                if (n == 20 || n == 105 || n == 110)
                    in.pressed[KEY_DOWN] = true;
                if (n == 6 || n == 12) in.pressed[KEY_RIGHT] = true;
                if (n == 55 || n == 107 || n == 109 || n == 125)
                    in.pressed[KEY_RIGHT] = true;
            } else if (!strcmp(scenario, "ui-map-tree")) {
                if (n == 8)
                    in.pressed[KEY_M] = true;
                if (n == 60)
                    in.pressed[KEY_ESC] = true;
                if (n == 78)
                    in.pressed[KEY_F1] = true;
                if (n == 100) {
                    in.click = true;
                    in.mx = 728;
                    in.my = 435;
                }
                if (n == 158)
                    in.pressed[KEY_TAB] = true;
            } else if (!strcmp(scenario, "folk")) {
                if (n == 15)
                    in.pressed[KEY_E] = true;
                if (n == 70 || n == 110 || n == 150)
                    in.pressed[KEY_ENTER] = true;
            } else if (!strcmp(scenario, "ui-journal")) {
                if (n == 8)
                    in.pressed[KEY_J] = true;
                if (n == 40 || n == 75 || n == 110 || n == 145)
                    in.pressed[KEY_TAB] = true;
            } else if (!strcmp(scenario, "ui-mods")) {
                if (n == 30 || n == 65 || n == 90)
                    in.pressed[KEY_DOWN] = true;
            } else if (!strcmp(scenario, "ui-visual")) {

                if (n == 35) {
                    in.click = true;
                    in.mx = 150;
                    in.my = 380;
                }
                if (n == 100)
                    in.pressed[KEY_ESC] = true;
                if (n == 130) {
                    in.click = true;
                    in.mx = 150;
                    in.my = 335;
                }
            } else if (!strcmp(scenario,"ui-author")) {
                in.down[KEY_W]=(n<25)||(n>=220&&n<260);
                if(n==30||n==124)in.pressed[KEY_F1]=true;
                if(n==38||n==134){in.click=true;in.mx=890;in.my=472;} /* clear */
                if(n==44){in.down[KEY_CTRL]=true;in.pressed[KEY_F]=true;}
                if(n==48)snprintf(in.text,sizeof in.text,"inscribe");
                if(n==58)in.pressed[KEY_ENTER]=true;
                if(n==65)snprintf(in.text,sizeof in.text,"Lantern\nradiance of nearest-lantern becomes 1");
                if(n==80||n==195){in.down[KEY_CTRL]=true;in.pressed[KEY_T]=true;}
                if(n==100||n==210){in.down[KEY_CTRL]=true;in.pressed[KEY_Q]=true;}
                if(n==128)in.pressed[KEY_TAB]=true;
                if(n==142)snprintf(in.text,sizeof in.text,"warp 2 2 2\nthread ");
                if(n==155){in.click=true;in.mx=65;in.my=382;} /* choose wind */
                if(n==166)snprintf(in.text,sizeof in.text,"\nform disc\nflow orbit 2\nhold 3\nbind");
            } else if (!strcmp(scenario, "ui-programmer")) {
                in.down[KEY_W] = n >= 35 && n < 100;
                if (n == 30)
                    in.pressed[KEY_Q] = true;
                if (n == 115) {
                    in.pressed[KEY_TAB] = true;
                }
                if (n == 125)
                    in.pressed[KEY_Q] = true;
            } else if (!strcmp(scenario, "ui-book")) {
                if (n == 65)
                    in.pressed[KEY_TAB] = true;
                if (n == 110)
                    in.pressed[KEY_F1] = true;
            } else if (!strcmp(scenario, "menus")) {
                if (n >= 15 && n <= 75 && (n - 15) % 15 == 0)
                    in.pressed[KEY_DOWN] = true;
                if (n == 90)
                    in.pressed[KEY_ENTER] = true;
                if (n == 140)
                    in.pressed[KEY_ESC] = true;
                if (n == 160)
                    in.pressed[KEY_DOWN] = true;
                if (n == 175)
                    in.pressed[KEY_UP] = true;
            } else if (!strcmp(scenario, "archive")) {
                if (n == 15) {
                    in.click = true;
                    in.mx = 221;
                    in.my = 342;
                }
                if (n == 40) {
                    in.click = true;
                    in.mx = 190;
                    in.my = 520;
                }
                if (n == 65)
                    snprintf(in.text, sizeof in.text, "River Spell");
                if (n == 80)
                    in.pressed[KEY_ENTER] = true;
                if (n == 110) {
                    in.click = true;
                    in.mx = 420;
                    in.my = 367;
                }
            } else if (!strcmp(scenario, "selection")) {
                if (n == 30)
                    in.pressed[KEY_RIGHT] = true;
                if (n == 55)
                    in.pressed[KEY_LEFT] = true;
                if (n == 100)
                    in.pressed[KEY_ENTER] = true;
                if (n > 100 && n < 170)
                    in.down[KEY_W] = true;
            } else if (!strcmp(scenario, "upstairs")) {
                in.pressed[KEY_E] = n == 5;
                in.down[KEY_LEFT] = n >= 10 && n < 32;
                in.down[KEY_W] = n >= 35 && n < 42;
            } else if (!strcmp(scenario,"room-shop")||!strcmp(scenario,"room-human-shop")){
                if(a->screen==MARKET){if(service_frames>23)in.pressed[KEY_ESC]=true;}
                else if(!service_frames){
                    BuildingKind role;const Building *service=room_service_at(&a->game,&role);
                    if(n==2)in.pressed[KEY_E]=true;
                    else if(n>18){
                        if(service&&role==SHOP&&!room_door_near(&a->game))in.pressed[KEY_E]=true;
                        else in.down[KEY_W]=true;
                    }
                }else if(!door_close_sent){
                    const Building *b=&a->game.buildings[room_subject];RoomPlan p=room_plan(b);
                    Vec3 q=room_local(b,a->game.hero.body.pos);
                    if(q.z>room_front(p,false)+.83f&&room_door_near(&a->game)==b){
                        in.pressed[KEY_E]=true;door_close_sent=true;
                    }else in.down[KEY_S]=true;
                }
            } else if (!strcmp(scenario, "interior")) {
                in.down[KEY_W] = n >= 4 && n < 16;
                in.down[KEY_RIGHT] = n >= 33 && n < 71;
            } else if (!strcmp(scenario,"heritage")) {
                in.down[KEY_W]=n<18;
                if(n==100||n==170||n==230)in.pressed[KEY_E]=true;
            } else if(!strcmp(scenario,"resident-motion")) {
                if(n==50)in.pressed[KEY_E]=true;
                if(n==126)in.pressed[KEY_ENTER]=true;
                if(n==145)in.pressed[KEY_ESC]=true;
                in.down[KEY_D]=n>150&&n<180;
            } else if (!strcmp(scenario, "village")||!strcmp(scenario,"village-human")) {
                in.down[KEY_W] = n < 65;
                in.down[KEY_LEFT] = n >= 65 && n < 95;
                in.down[KEY_D] = n >= 95 && n < 135;
                if (n == 140)
                    in.pressed[KEY_F8] = true;
                if (n == 190)
                    in.pressed[KEY_ESC] = true;
                if (n >= 195 && n < 240)
                    in.down[KEY_W] = true;
            } else if (!strcmp(scenario, "ruin")) {
                in.down[KEY_W] = n < 106 || (n >= 170 && n < 224);
                in.down[KEY_A] = n >= 106 && n < 136;
                if (n == 72 || n == 145 || n == 191)
                    in.pressed[KEY_Q] = true;
                if (n == 153 || n == 217)
                    in.pressed[KEY_CTRL] = true;
            } else if(!strcmp(scenario,"ritual-art")){
                if(n==5)in.pressed[KEY_F1]=true;
                if(n==35){in.down[KEY_CTRL]=true;in.pressed[KEY_Q]=true;}
                if(n==85){a->editor_school=MANDALA;a->game.hero.school=MANDALA;
                    snprintf(a->source,sizeof a->source,"seal Flame { emit fire 2 12; }");a->caret=strlen(a->source);
                    in.pressed[KEY_F1]=true;}
                if(n==110){in.down[KEY_CTRL]=true;in.pressed[KEY_Q]=true;}
                in.down[KEY_S]=n>=150&&n<185;
            } else if(!strcmp(scenario,"vortex-natural")||!strcmp(scenario,"vortex-water")){
                bool natural=!strcmp(scenario,"vortex-natural");
                const char *program=n==5?(natural?
                    "seal Borrowed { rewrite air.humidity = 0.8; rewrite air.pressure -= 24; rewrite air.temperature += 6; rewrite air.wind = 20; }":
                    "seal Manifest { conjure vortex; }"):n==30&&!natural?"seal Tide { emit water 2 16; }":NULL;
                if(program){a->editor_school=MANDALA;a->game.hero.school=MANDALA;
                    snprintf(a->source,sizeof a->source,"%s",program);in.pressed[KEY_Q]=true;}
                in.down[KEY_S]=n>=15&&n<70;
            } else if (!strcmp(scenario, "spell-art")) {
                /* Real cast input, no render-only effect insertion. */
                in.down[KEY_S]=n>=15&&n<85;
                const char *program = n==5 ? "seal Vortex { conjure vortex; }" :
                    n==30 ? "seal Flame { emit fire 2 16; }" :
                    n==181 ? "seal Rain { lay water; }" :
                    n==205 ? "seal Steam { lay fire; }" : NULL;
                if(program) {
                    a->editor_school=MANDALA;
                    snprintf(a->source,sizeof a->source,"%s",program);
                    in.pressed[KEY_Q]=true;
                }
            } else if (!strcmp(scenario, "boss")) {
                in.down[KEY_W] = n < 38 || (n >= 125 && n < 155);
                in.down[KEY_D] = (n >= 65 && n < 95) || (n >= 190 && n < 230);
                if (n == 40 || n == 134 || n == 210)
                    in.pressed[KEY_CTRL] = true;
                if (n == 49) {
                    a->editor_school = LOOM;
                    snprintf(
                        a->source, sizeof a->source,
                        "warp 3 3 3 thread ink form disc flow orbit 3 hold 5 bind dye ink fire");
                    in.pressed[KEY_Q] = true;
                }
                if (n == 96 || n == 175) {
                    a->editor_school = MANDALA;
                    const char *program =
                        n == 96 ? "seal Flame { let power = 3 + 2; emit fire power 16; }"
                                : "seal Scout { report count all-foes; }";
                    snprintf(a->source, sizeof a->source, "%s", program);
                    in.pressed[KEY_Q] = true;
                }
                if (n == 151 || n == 160)
                    in.attack = true;
            } else {
                in.down[KEY_W] = n < 40 || (n >= 105 && n < 145) || (n >= 205 && n < 240);
                in.down[KEY_D] = n >= 40 && n < 85;
                in.down[KEY_RIGHT] = n >= 105 && n < 145;
                if (n == 155)
                    in.pressed[KEY_K] = true;
                if (n == 190)
                    in.pressed[KEY_ESC] = true;
                if (n == 45) {
                    a->editor_school = LOOM;
                    snprintf(
                        a->source, sizeof a->source,
                        "warp 3 3 3 thread ink form disc flow orbit 3 hold 5 bind dye ink fire");
                    in.pressed[KEY_Q] = true;
                }
                if (n == 85) {
                    a->editor_school = MANDALA;
                    snprintf(a->source, sizeof a->source, "seal Flame { emit fire 2 16; }");
                    in.pressed[KEY_Q] = true;
                }
            }
        }
        SoundObservation audio_before=sound_observe(&a->game,audio_view(a));
        Vec3 prev = a->game.hero.body.pos;
        PokoContacts old_paws=a->poko_contacts;
        if(test&&requested_w&&in.click){int dw,dh;SDL_GL_GetDrawableSize(win,&dw,&dh);
            in.mx=in.mx*dw/960;in.my=in.my*dh/540;}
        app_update(a, &in, dt);
        if(test&&source_strikes){
            for(int k=0;k<a->game.creature_count;k++){
                Creature *c=&a->game.creatures[k];
                if(c->species!=DASH&&c->species!=DAGGER)continue;
                moving_frames+=c->alive&&c->attack<0;
                crash_frames+=c->alive&&c->rooting>0;
            }
        }
        if(test&&rival_scene){
            for(int k=0;k<a->game.creature_count;k++){
                Creature *c=&a->game.creatures[k];if(!c->alive||!rival_species(c->species))continue;
                if(c->attack<0)rival_strike_frames++;
                rival_apex=fmaxf(rival_apex,c->body.pos.y-terrain_height(a->game.terrain,c->body.pos.x,c->body.pos.z));
                rival_pulse_max=(unsigned)fmaxf(rival_pulse_max,a->game.rival_strikes[k].pulses);
            }
        }
        if(test&&vortex_fight){
            Game *g=&a->game;
            for(int k=0;k<MAX_FIELDS;k++){
                const Field *f=&g->fields[k];if(!f->active||!f->atmospheric)continue;
                if(!vortex_origin_seen){vortex_origin=f->pos;vortex_origin_seen=true;}
                vortex_drift=fmaxf(vortex_drift,xzdist(f->pos,vortex_origin));
                vortex_push=fmaxf(vortex_push,hypotf(g->hero.body.velocity.x,g->hero.body.velocity.z));
                saw_fire_vortex|=f->element==FIRE;
            }
            vortex_damage=fmaxf(vortex_damage,100-g->creatures[vortex_subject].hp);
        }
        if(test&&weave_scene){
            Game *g=&a->game;
            for(int k=0;k<MAX_FIELDS;k++){
                const Field *f=&g->fields[k];if(!f->active||f->atmospheric)continue;
                weave_wind+=f->source==NATURAL;weave_ink+=f->source==ARCANE;
                weave_fire+=f->element==FIRE;weave_water+=f->element==WATER;weave_steam+=f->element==STEAM;weave_moving+=f->source==ARCANE&&f->speed>0;
            }
            weave_damage=fmaxf(weave_damage,120-g->creatures[weave_subject].hp);
        }
        if(test&&glyph_scene){
            const Game *g=&a->game;glyph_rank_seen=(unsigned)fmaxf(glyph_rank_seen,g->hero.rank);
            glyph_low=fminf(glyph_low,g->hero.ink);glyph_empty+=g->hero.ink<.05f;
            glyph_locked+=g->glyph_clock.paid&&magic_combat_threat(g)&&magic_ink_regen_rate(g,true)==0;
        }
        if(test&&defence_scene){
            const Game *g=&a->game;
            for(int k=0;k<COMBAT_IMPACT_LIMIT;k++){
                const CombatImpact *e=&g->combat.impacts[k];if(g->time-e->born>.05f||g->time<e->born)continue;
                defence_ward+=e->kind==COMBAT_LABEL_WARD;defence_mirror+=e->kind==COMBAT_LABEL_MIRROR;
                defence_block+=e->kind==COMBAT_LABEL_BLOCK;defence_burn+=e->kind==COMBAT_LABEL_BURN;
            }
        }
        if(test&&aura_scene){
            Game *g=&a->game;ward_frames+=g->hero.ward_until>g->time;mirror_frames+=g->hero.mirror_until>g->time;
            for(int k=0;k<g->creature_count;k++){Creature *c=&g->creatures[k];if(!c->alive)continue;
                marked_frames+=c->signature>0;burn_frames+=elemental_burning(g,c);aura_wet_frames+=elemental_wet(g,c);aura_ice_frames+=elemental_frozen(g,c);
            }
        }
        if(test&&elemental_scene){
            unsigned arc=0,ice=0;
            for(int k=0;k<24;k++)arc+=a->game.elemental_arcs[k].active&&a->game.time-a->game.elemental_arcs[k].born<.65f;
            for(int k=0;k<a->game.creature_count;k++)if(a->game.creatures[k].alive)ice+=elemental_frozen(&a->game,&a->game.creatures[k]);
            elemental_arc_frames+=arc>0;elemental_ice_frames+=ice>0;
        }
        if(test&&squad_test){
            unsigned melee=0,ranged=0,waiting=0;
            for(int k=0;k<8;k++){
                const Creature *c=&a->game.creatures[squad_ids[k]];
                if(c->alive&&c->attack>0){squad_attacked|=1u<<k;if(beast_tactical_role(c)==TACTIC_MELEE)melee++;else if(beast_tactical_role(c)==TACTIC_RANGED)ranged++;}
                Vec3 goal;if(c->alive&&c->attack<=0&&tactics_flank_goal(&a->game,c,&goal))waiting++;
            }
            if(melee>squad_max_melee)squad_max_melee=melee;if(ranged>squad_max_ranged)squad_max_ranged=ranged;squad_wait_frames+=waiting>0;
        }
        if(test&&shot_front>=0){
            unsigned flying=0,impact=0;
            for(int k=0;k<MAX_PROJECTILES;k++)flying+=a->game.shots[k].active&&!a->game.shots[k].enemy;
            for(int k=0;k<COMBAT_IMPACT_LIMIT;k++)impact+=a->game.combat.impacts[k].kind>=5&&a->game.time-a->game.combat.impacts[k].born<.27f;
            shot_flight_frames+=flying>0;shot_impact_frames+=impact>0;
        }
        if(test&&resource_site>=0){
            ResourcePatch *p=&a->game.resources[resource_site];
            resource_empty_frames+=p->stock==0;
            resource_replanted_frames+=n>105&&p->stock>0&&p->stock<resource_stock;
        }
        if(test&&rail_trip){
            rail_menu_frames+=a->screen==RAIL_MENU;
            rail_arrival_frames+=a->screen==PLAY&&xzdist(a->game.hero.body.pos,rail_stations[1].pos)<18;
        }
        if(test&&refugee_group>=0){
            RefugeeJourney *j=&a->game.refugees[refugee_group];
            if(j->active)refugee_walk_frames+=xzdist(j->pos,refugee_start)>1;
            refugee_aid_frames+=j->rations>0;
        }
        if(test&&market_stage_shop>=0&&a->screen==MARKET){
            market_empty_frames+=market_stock(&a->game,0,TRADE_GLASS)==0;
            market_restock_frames+=n>149&&market_stock(&a->game,0,TRADE_GLASS)>0;
        }
        if(test&&crisis_hall>=0&&crisis_advanced)crisis_ledger_frames+=a->screen==LEDGER;
        if(test&&kinetic_break_scene){
            WorldObject *pot=&a->game.objects[kinetic_pot];pot_travel=fmaxf(pot_travel,xzdist(pot->body.pos,kinetic_pot_start));broken_frames+=!pot->active;
        }
        if(test&&kinetic_scene){
            WorldObject *rock=&a->game.objects[kinetic_stone],*log=&a->game.objects[kinetic_log];
            kinetic_peak=fmaxf(kinetic_peak,rock->body.pos.y);
            kinetic_light+=rock->body.mass<.5f;kinetic_float+=log->body.pos.y>WATER_LEVEL-.8f;
        }
        if(test&&water_scene){Vec3 p=a->game.hero.body.pos;WaterSample ws=water_sample(a->game.terrain,p.x,p.z);
            wet_frames+=ws.wet;shallow_frames+=ws.wet&&ws.depth<.38f;tide_frames+=ws.wet&&a->game.time<a->game.hero.tidewalk_until&&fabsf(p.y-WATER_LEVEL)<.02f;
            water_peak=fmaxf(water_peak,vlen(ws.current));
            if(water_magic_scene){
                bool shot=false,ice=false,field=false,steam=false;
                for(int k=0;k<MAX_PROJECTILES;k++)shot|=a->game.shots[k].active&&a->game.shots[k].element==WATER;
                for(int k=0;k<MAX_DOSES;k++)ice|=a->game.doses[k].life>0&&a->game.doses[k].element==ICE;
                for(int k=0;k<MAX_FIELDS;k++){field|=a->game.fields[k].active&&a->game.fields[k].element==WATER;steam|=a->game.fields[k].active&&a->game.fields[k].element==STEAM;}
                draw_frames+=shot;ice_frames+=ice;water_field_frames+=field;steam_field_frames+=steam;
                ice_stand_frames+=water_ice_at(&a->game,p)&&a->game.hero.body.grounded;
            }}
        if(test&&wagon_slot>=0){
            const CaravanJourney *j=&a->game.journeys[wagon_slot];wagon_repair_frames+=j->event==CARAVAN_REPAIR;
            wagon_travel_frames+=j->outcome==1&&a->game.caravans[wagon_slot].progress>wagon_start;
        }
        if(test&&clearing_scene){
            bool blocked=woodland_blocks(a->game.terrain,clearing_tree,.1f);
            clearing_before+=blocked;clearing_after+=!blocked;
        }
        if(test&&history_town>=0){
            history_frames+=a->screen==JOURNAL&&a->journal_tab==JOURNAL_HISTORY;
            history_local_frames+=a->screen==JOURNAL&&a->history_filter==history_town+2;
        }
        if(test&&adaptive_subject>=0){
            Creature *c=&a->game.creatures[adaptive_subject];const FoeMind *m=foe_ai_memory(&a->game,c);
            adaptive_roll_habit=fmaxf(adaptive_roll_habit,foe_ai_habit(&a->game,c,FOE_ROLL));
            adaptive_flank_frames+=m&&m->reposition_until>a->game.time;
            const FoeMind *r=foe_ai_memory(&a->game,&a->game.creatures[adaptive_ranged]);
            if(r)adaptive_volley= r->experiences>adaptive_volley?r->experiences:adaptive_volley;
        }
        if(test&&mind_subject>=0){
            const Creature *c=&a->game.creatures[mind_subject],*q=&a->game.creatures[mind_neighbor];
            float yaw;if(resident_mind_social(&a->game,c,&yaw)||resident_mind_social(&a->game,q,&yaw))mind_social_frames++;
            mind_fear_frames+=resident_mind_fear(&a->game,c);
            mind_derived_frames+=resident_mind_fear(&a->game,q)&&a->game.resident_minds[mind_neighbor].derived;
        }
        if(test&&population_stream){
            unsigned active=0;for(int j=0;j<a->game.creature_count;j++)if(life_record(&a->game,&a->game.creatures[j])&&a->game.creatures[j].town==5)active++;
            if(active>nearby_population_peak)nearby_population_peak=active;
        }
        if(test&&life_subject>=0){
            const ResidentLife *l=life_record(&a->game,&a->game.creatures[life_subject]);
            if(l&&life_home){
                const Building *b=&a->game.buildings[life_home-1];
                if(fabsf(room_door_angle(&a->game,b))>1)life_open_frames++;
                if(l->room==life_home){
                    life_inside_frames++;
                    if(fabsf(room_door_angle(&a->game,b))<.1f)life_closed_frames++;
                }
            }else if(l&&l->stage==LIFE_CHILD)life_child_frames++;
        }
        if(test&&city_subject>=0){
            if(a->game.buildings[city_subject].built)city_finished_frames++;else city_build_frames++;
        }
        if(test&&road_town>=0){
            Vec3 p=a->game.hero.body.pos;
            if(a->game.hero.body.grounded&&civic_road_rise(a->game.terrain,p.x,p.z)>.025f)road_steps++;
        }
        if(test&&matter_subject>=0){
            Vec3 p=a->game.objects[matter_subject].body.pos;
            if(a->game.objects[matter_subject].element_time>0)matter_states|=1u<<a->game.objects[matter_subject].element;
            matter_peak=fmaxf(matter_peak,p.y-terrain_height(&a->terrain,p.x,p.z));
            matter_travel=fmaxf(matter_travel,xzdist(p,matter_start));
        }
        if(test&&room_subject>=0){
            float da=fabsf(room_door_angle(&a->game,&a->game.buildings[room_subject]));
            if(da>1.4f)door_open_frames++;if(da<.1f){door_closed_frames++;if(door_close_sent)door_reclosed_frames++;}
            if(game_room_at(&a->game,a->game.hero.body.pos,NULL)==&a->game.buildings[room_subject])room_frames++;
            if(a->screen==MARKET)service_frames++;
        }
        if(test&&(!strcmp(scenario,"motion")||!strcmp(scenario,"slope-motion"))) {
            const Hero *h=&a->game.hero;
            if(a->hero_air>.5f&&h->body.velocity.y>1)motion_observed|=1;
            if(a->hero_air>.5f&&h->body.velocity.y<-.5f)motion_observed|=2;
            if(a->hero_landing>.5f)motion_observed|=4;
            if(h->attack_cd>0&&!drum_busy(&a->game)&&h->combo>=1&&h->combo<=3)
                motion_observed|=1u<<(2+h->combo);
            if(drum_busy(&a->game))motion_observed|=64;
            if(h->dodge>0)motion_observed|=128;
            if(a->poko_contacts.grounded&&xzdist(prev,h->body.pos)>.02f) {
                for(int k=0;k<4;k++) {
                    PawContact old=old_paws.feet[k],now=a->poko_contacts.feet[k];
                    if(old_paws.ready&&old.stance&&now.stance&&vlen(vsub(now.point,old.point))<.001f)
                        live_plants++;
                    if(!now.stance) live_swings++;
                }
            }
        }
        if(test&&(!strcmp(scenario,"combat-parity")||!strcmp(scenario,"combat-serpent")||!strcmp(scenario,"boss"))) {
            for(int k=0;k<a->game.creature_count;k++){
                Creature *c=&a->game.creatures[k];
                if(!beast_spec(c->species))continue;
                ActorMotion *state=&a->actor_motion[k];
                if(!c->alive&&!actor_motion_dying(state,c,a->game.time))continue;
                FoePose p=foe_pose_sample(state,c,a->game.time,0);
                foe_wind+=p.crouch>.2f;foe_strike+=p.lunge>.7f;foe_recover+=p.recover>.2f&&p.recover<.9f;
                foe_hit+=p.flash>.1f;foe_death+=p.dying>.05f;
            }
        }
        if(test&&!strcmp(scenario,"resident-motion")&&resident_subject>=0){
            Creature *c=&a->game.creatures[resident_subject];
            resident_work+=a->screen==PLAY&&hypotf(c->body.velocity.x,c->body.velocity.z)<.45f&&resident_schedule_kind(&a->game,c)==1&&
                xzdist(c->body.pos,resident_destination(&a->game,c))<resident_arrival_radius(c)+.25f;
            resident_dialogue+=a->screen==DIALOGUE&&a->talking_to==resident_subject;
        }
        if(test&&!strcmp(scenario,"heritage"))saw_heritage|=heritage_attended(&a->game,1);
        if(test && (!strcmp(scenario,"illustrated-valley")||!strcmp(scenario,"living-opening")))
            for(int k=0;k<MAX_PROJECTILES;k++)saw_projectile|=a->game.shots[k].active&&!a->game.shots[k].enemy;
        if(test&&!strcmp(scenario,"ritual-art")){
            ritual_loom+=a->cast_pending&&a->queued_school==LOOM;
            ritual_mandala+=a->cast_pending&&a->queued_school==MANDALA;
            for(int k=0;k<MAX_FIELDS;k++)ritual_field+=a->game.fields[k].active&&!a->game.fields[k].atmospheric;
            for(int k=0;k<MAX_PROJECTILES;k++)ritual_shot+=a->game.shots[k].active&&!a->game.shots[k].enemy&&a->game.shots[k].element==FIRE;
        }
        if(test && (!strcmp(scenario,"spell-art")||!strcmp(scenario,"vortex-natural")||!strcmp(scenario,"vortex-water"))) {
            for(int k=0;k<MAX_FIELDS;++k) if(a->game.fields[k].active&&a->game.fields[k].atmospheric) {
                saw_vortex=true;
                saw_fire_vortex|=a->game.fields[k].element==FIRE;
                saw_natural_vortex|=a->game.fields[k].source==NATURAL;
                saw_water_vortex|=a->game.fields[k].element==WATER;
            }
            for(int k=0;k<MAX_DOSES;++k) if(a->game.doses[k].life>0) {
                saw_water|=a->game.doses[k].element==WATER;
                saw_steam|=a->game.doses[k].element==STEAM;
            }
        }

        if (!test) {
            if (trial_finished(&a->game) && !trial_recorded) {
                trial_record_add(&scores, &a->game);
                trial_scorebook_save(&scores, "tanuki-trials.dat");
                trial_recorded = true;
            } else if (!trial_finished(&a->game))
                trial_recorded = false;
        }
        if (device || audio_record) {
            SoundCues sounded=sound_mix(&audio,&a->game,audio_view(a),&audio_before,&a->settings);
            if(audio_record)for(int k=0;k<sounded.count;k++)audio_counts[sounded.cues[k].kind]++;
            if (audio_record) {
                leaf_audio_render(&audio, audio_buf, 1470, 44100);
                fwrite(audio_buf, sizeof(float), 2940, audio_record);
            }
        }
        int w, h;
        SDL_GL_GetDrawableSize(win, &w, &h);
        if (w > 0 && h > 0) {
            app_render(a, w, h);
            if(test&&resource_site>=0&&a->screen==PLAY){
                camera_checked++;camera_visible+=a->camera.visible_fraction>.99f;
                camera_avoid+=fabsf(a->camera.shoulder)>.1f||a->camera.obstruction_distance<9;
                camera_min=fminf(camera_min,a->camera.obstruction_distance);
            }
            if (a->photo_capture) {
                char path[128];
#ifdef _WIN32
                _mkdir("photos");
#else
                mkdir("photos",0755);
#endif
                unsigned serial=a->photo.count+1;
                do {
                    snprintf(path,sizeof path,"photos/tanuki-%llu-%03u.png",(unsigned long long)time(NULL),serial++);
                    FILE *existing=fopen(path,"rb");
                    if(!existing)break;
                    fclose(existing);
                }while(serial<100000);
                bool saved=renderer_capture(&a->renderer,path);
                a->photo_capture=false;
                if(saved)++a->photo.count;
                printf("PHOTO %s %s\n",saved?"saved":"failed",path);
                game_notice(&a->game,saved?"Photograph saved as PNG.":"Could not save photograph.");
            }
            if (test && n == frames - 1 && capture)
                renderer_capture(&a->renderer, capture);
            if (test && record) {
                char path[256];
                snprintf(path, sizeof path, "%s/frame-%04d.ppm", record, n);
                renderer_capture(&a->renderer, path);
            }
            SDL_GL_SwapWindow(win);
        }
        /* Refill by queue depth, not a fixed block per rendered frame.
           At low graphics FPS one 1024-sample block would underrun. */
        if(device){
            const unsigned target=(unsigned)(44100*clampf(.035f+1.4f/fmaxf(a->fps,1),.065f,.2f))*2*sizeof(float);
            unsigned queued=SDL_GetQueuedAudioSize(device);
            for(int k=0;k<6&&queued<target;k++){
                unsigned chunk=(target-queued)/(2*sizeof(float));
                if(chunk>1470)chunk=1470;
                if(!chunk)break;
                leaf_audio_render(&audio,audio_buf,(int)chunk,44100);
                unsigned bytes=chunk*2*sizeof(float);
                if(SDL_QueueAudio(device,audio_buf,bytes)<0)break;
                queued+=bytes;
            }
        }
        n++;
        if (test && n >= frames)
            break;
    }
    if (test) {
        double seconds = (double)(SDL_GetPerformanceCounter() - start) / freq;
        printf("PLAYTEST: %d frames, %.2f sec, %.1f FPS, moved %.2f m, seed %08u, %d draws, %d "
               "triangles, %s\n",
               n, seconds, n / seconds, xzdist(initial, a->game.hero.body.pos), a->game.seed,
               a->renderer.draws, a->renderer.triangles, a->status);
        printf("Renderer: %s; stream %zu vertices\n",a->renderer.immediate?"immediate fallback or low":"full deferred",a->renderer.stream_count);
        printf("Actor frame: %u subjects, %u inked, %zu ink vertices, %zu plain vertices, detail %u/%u/%u, %u offscreen.\n",a->actor_stats.subjects,a->actor_stats.inked,a->actor_stats.ink_vertices,a->actor_stats.plain_vertices,a->actor_stats.detail[0],a->actor_stats.detail[1],a->actor_stats.detail[2],a->actor_stats.offscreen);
        printf("Shadow pass: %d square, %d draws, %d triangles; near flora %d vertices, far flora %d vertices.\n",
            a->renderer.shadow_resolution,a->renderer.shadow_draws,a->renderer.shadow_triangles,a->flora_near.count,a->flora.count);
        if(!strcmp(scenario,"combat-parity")||!strcmp(scenario,"combat-serpent")){
            printf("Combat timeline: %u resolved strikes, %u enemy contacts, %u swats.\n",a->game.combat.strikes,a->game.combat.connections,a->game.combat.swats);
            if(a->game.combat.strikes<3||a->game.combat.connections<1)return 2;
        }
        if(!strcmp(scenario,"combat-parity")||!strcmp(scenario,"combat-serpent")||!strcmp(scenario,"boss")){
            printf("Live foe pose samples: %u windup, %u committed strike, %u recovery, %u hit recoil, %u death.\n",
                   foe_wind,foe_strike,foe_recover,foe_hit,foe_death);
            if(!foe_wind||!foe_strike||!foe_recover)return 2;
        }
        if(vortex_fight){
            printf("Vortex live combat: %.2fm drift, %.2fm/s hero momentum, %.1f target damage, fire %d.\n",vortex_drift,vortex_push,vortex_damage,saw_fire_vortex);
            if(vortex_drift<1||vortex_push<.1f||vortex_damage<8||!saw_fire_vortex)return 2;
        }
        if(weave_scene){
            printf("Weave live: %u natural, %u arcane, %u fire, %u launched arcane frames; %.1f target damage.\n",weave_wind,weave_ink,weave_fire,weave_moving,weave_damage);
            if(weave_forms)printf("Forms: %u water, %u steam frames.\n",weave_water,weave_steam);
            if(!weave_wind||!weave_ink||(!weave_forms&&!weave_fire)||(weave_forms&&(!weave_water||!weave_steam))||!weave_moving||weave_damage<=0)return 2;
        }
        if(glyph_scene){
            printf("Glyph progression live: capacity %.0f -> %.0f, rank %u, minimum Ink %.2f, %u empty and %u regen-blocked frames, pots %d -> %d.\n",glyph_start,a->game.hero.max_ink,glyph_rank_seen,glyph_low,glyph_empty,glyph_locked,glyph_pots,a->game.hero.pots);
            if(glyph_start!=4||glyph_rank_seen<2||!glyph_empty||!glyph_locked||a->game.hero.pots!=glyph_pots-1)return 2;
        }
        if(defence_scene){
            printf("Defence live: %u absorbed, %u reflected, %u shield blocks, %u burn pulse samples.\n",defence_ward,defence_mirror,defence_block,defence_burn);
            if(!defence_ward||!defence_mirror||!defence_burn)return 2;
        }
        if(aura_scene){
            printf("AURA live: %u ward, %u mirror, %u mark, %u burning, %u wet and %u frozen frames.\n",ward_frames,mirror_frames,marked_frames,burn_frames,aura_wet_frames,aura_ice_frames);
            if(!ward_frames||!mirror_frames||!marked_frames||!burn_frames||!aura_wet_frames||!aura_ice_frames)return 2;
        }
        if(elemental_scene){
            printf("Elemental live: mastery %d, max Ink %.0f -> %.0f, %u frozen frames, %u chain frames.\n",elemental_mastery(&a->game),elemental_initial_ink,a->game.hero.max_ink,elemental_ice_frames,elemental_arc_frames);
            if(elemental_mastery(&a->game)<3||a->game.hero.max_ink!=elemental_initial_ink+1||!elemental_ice_frames||!elemental_arc_frames)return 2;
        }
        if(squad_test){
            unsigned turns=0;for(int k=0;k<8;k++)turns+=(squad_attacked>>k)&1;
            printf("Squad tactics: %u distinct attackers, maximum %u melee / %u ranged commitments, %u flank frames.\n",turns,squad_max_melee,squad_max_ranged,squad_wait_frames);
            if(turns<4||squad_max_melee>2||squad_max_ranged>1||!squad_wait_frames)return 2;
        }
        if(shot_front>=0){
            printf("Live spell contacts: %u projectile frames, %u impact frames, front HP %.1f -> %.1f, rear %.1f -> %.1f.\n",shot_flight_frames,shot_impact_frames,shot_front_hp,a->game.creatures[shot_front].hp,shot_rear_hp,a->game.creatures[shot_rear].hp);
            if(!shot_flight_frames||!shot_impact_frames||a->game.creatures[shot_front].hp>=shot_front_hp)return 2;
        }
        if(resource_site>=0){
            printf("Camera grove: %u/%u fully visible samples, %u obstacle responses, minimum boom %.2fm.\n",camera_visible,camera_checked,camera_avoid,camera_min);
            printf("Resource gameplay: timber %d -> %u, %u depleted frames, %u replanted frames, grove %u/%u.\n",resource_wood,a->game.polity.research[0].wood,resource_empty_frames,resource_replanted_frames,a->game.resources[0].stock,a->game.resources[0].capacity);
            if(!resource_empty_frames||!resource_replanted_frames||a->game.polity.research[0].wood<resource_wood+resource_stock||a->game.hero.materials[BRIAR_FIBER]!=0)return 2;
        }
        if(rail_trip){
            printf("Rail trip: %u ticket menu frames, %u arrival frames, %d mon paid.\n",rail_menu_frames,rail_arrival_frames,rail_coins-a->game.hero.coins);
            if(!rail_menu_frames||!rail_arrival_frames||rail_coins-a->game.hero.coins!=5)return 2;
        }
        if(refugee_group>=0){
            printf("Refugee gameplay: %u walking frames, %u aided frames, destination %d people %d -> %d.\n",refugee_walk_frames,refugee_aid_frames,refugee_target,refugee_pop,a->game.towns[refugee_target].population);
            bool identity=false;
            for(int i=0;i<a->game.creature_count;i++){
                const Creature *c=&a->game.creatures[i];const ResidentLife *l=life_record(&a->game,c);
                if(l&&l->id==refugee_identity&&c->town==refugee_target&&!strcmp(resident_name(c),refugee_name))identity=true;
            }
            printf("Refugee identity %u (%s) retained after arrival: %s.\n",refugee_identity,refugee_name,identity?"yes":"no");
            if(!identity)return 2;
            if(!refugee_arrived||!refugee_walk_frames||!refugee_aid_frames||a->game.hero.rice>=refugee_rice)return 2;
        }
        if(market_stage_shop>=0){
            printf("Market supply: initial %d, delivered %d, %u sold-out frames, %u renewed frames; bag %d glass.\n",market_initial,market_after,market_empty_frames,market_restock_frames,market_held(&a->game,TRADE_GLASS));
            if(!market_empty_frames||!market_restock_frames||market_after<=0||market_held(&a->game,TRADE_GLASS)<market_initial+1)return 2;
        }
        if(crisis_hall>=0){
            printf("Civic crisis: source hall hp %.1f, Sunreed %d -> %d, displaced %u, %u crisis ledger frames.\n",a->game.buildings[crisis_hall].hp,crisis_before,a->game.towns[1].population,a->game.economy[1].displaced,crisis_ledger_frames);
            if(!crisis_advanced||!crisis_ledger_frames||!a->game.towns[4].destroyed||a->game.towns[1].population>=crisis_before||!a->game.economy[1].displaced)return 2;
        }
        if(kinetic_break_scene){printf("Physical pot: travel %.2fm, %u shattered frames.\n",pot_travel,broken_frames);if(pot_travel<.3f||!broken_frames)return 2;}
        if(water_scene){
            printf("Water live: %u wet frames, %u shallow, %u Tidewalk, peak current %.2f m/s.\n",wet_frames,shallow_frames,tide_frames,water_peak);
            if(!kinetic_scene&&(!wet_frames||(!strcmp(scenario,"water-pool")&&!tide_frames)||(!strcmp(scenario,"water-river")&&water_peak<.5f)))return 2;
            if(kinetic_scene){printf("Kinetic live: rock rose %.2fm, %u lightened frames, %u floating log frames.\n",kinetic_peak-kinetic_bottom,kinetic_light,kinetic_float);
                if(kinetic_peak-kinetic_bottom<.6f||!kinetic_light||!kinetic_float)return 2;}

            if(water_magic_scene){printf("Water magic: %u drawn shot frames, %u ice frames, %u standing on ice, %u natural dyed field, %u steam frames.\n",draw_frames,ice_frames,ice_stand_frames,water_field_frames,steam_field_frames);
                if(!draw_frames||!ice_frames||!ice_stand_frames||!water_field_frames||!steam_field_frames)return 2;}

        }
        if(wagon_slot>=0){
            printf("Caravan live: %u repair frames, %u resumed travel frames, fiber remaining %d.\n",wagon_repair_frames,wagon_travel_frames,a->game.hero.materials[1]);
            if(!wagon_repair_frames||!wagon_travel_frames||a->game.hero.materials[1])return 2;
        }
        if(clearing_scene){
            printf("Land clearing live: %u intact frames, %u cleared collider frames, %u permanent scars.\n",clearing_before,clearing_after,a->game.scar_count);
            if(!clearing_before||!clearing_after||!a->game.scar_count)return 2;
        }
        if(history_town>=0){
            HistoryMonument *m=&a->game.chronicle.monuments[history_town];
            printf("History live: %u archive frames, %u local archive frames, %u permanent events, monument hp %.1f.\n",
                history_frames,history_local_frames,a->game.chronicle.landmark_count,m->hp);
            if(!history_frames||!history_local_frames||(!strcmp(scenario,"history-destroy")&&m->hp>0))return 2;
        }
        if(adaptive_subject>=0){
            const FoeMind *m=foe_ai_memory(&a->game,&a->game.creatures[adaptive_subject]);
            printf("Adaptive combat: %u resolved attacks, %u hits, %u misses, roll memory %.2f, %u flank frames, %u projectile volley outcomes.\n",
                m?m->experiences:0,m?m->hits:0,m?m->misses:0,adaptive_roll_habit,adaptive_flank_frames,adaptive_volley);
            if(!m||!m->misses||adaptive_roll_habit<.5f||!adaptive_flank_frames||!adaptive_volley)return 2;
        }
        if(mind_subject>=0){
            printf("Resident minds live: %u social, %u direct warning, %u nearby derived warning frames.\n",mind_social_frames,mind_fear_frames,mind_derived_frames);
            if(!strcmp(scenario,"resident-social")?!mind_social_frames:(!mind_fear_frames||!mind_derived_frames))return 2;
        }
        if(life_subject>=0){
            printf("Resident life live: %u opened, %u inside, %u closed after entry, %u child frames.\n",life_open_frames,life_inside_frames,life_closed_frames,life_child_frames);
            if(life_home?(!life_open_frames||!life_inside_frames||!life_closed_frames):!life_child_frames)return 2;
        }
        if(city_subject>=0){
            printf("City live: %u construction / %u completed building frames; finished districts %d.\n",city_build_frames,city_finished_frames,
                city_district_count(&a->game,a->game.buildings[city_subject].town,0));
            if(city_finished_frames<20||(!strcmp(scenario,"city-build")&&!city_build_frames))return 2;
        }
        if(road_town>=0){
            printf("Live road traversal: %u raised-surface frames, stage mask %x.\n",road_steps,road_stages);
            if(road_steps<20||!road_stages||(road_town==1&&!(road_stages&(1u<<3))))return 2;
        }
        if(matter_subject>=0){
            printf("Matter live: crate traveled %.2f m, peak %.2f m, casts %u.\n",matter_travel,matter_peak,a->game.deeds.casts);
            if(!strcmp(scenario,"element-matter")){
                printf("Element matter: states %02x fire %d steam %d wet %d ice %d conductive %d.\n",matter_states,
                    !!(matter_states&(1u<<FIRE)),!!(matter_states&(1u<<STEAM)),!!(matter_states&(1u<<WATER)),!!(matter_states&(1u<<ICE)),!!(matter_states&(1u<<CONDUCTIVE)));
                unsigned required=(1u<<FIRE)|(1u<<STEAM)|(1u<<WATER)|(1u<<ICE)|(1u<<CONDUCTIVE);
                if((matter_states&required)!=required)return 2;
            }else if(matter_travel<.25f||matter_peak<.3f||!a->game.deeds.casts)return 2;
        }
        if(!strcmp(scenario,"wildlife-walk")){
            const Creature *c=&a->game.creatures[wildlife_subject];
            printf("Live deer: phase traveled %.2f; distance to player %.2f m; alive %d.\n",c->phase-wildlife_phase,xzdist(c->body.pos,a->game.hero.body.pos),c->alive);
            if(!c->alive||c->phase-wildlife_phase<.5f)return 2;
        }
        if(!strcmp(scenario,"resident-motion")){
            printf("Live resident: %u work samples, %u dialogue samples, subject %d.\n",resident_work,resident_dialogue,resident_subject);
            if(!resident_work||!resident_dialogue)return 2;
        }
        if(!strcmp(scenario,"motion")&&motion_observed!=255) {
            fprintf(stderr,"Motion scenario missed pose bits: 0x%x\n",motion_observed);
            return 2;
        }
        if(!strcmp(scenario,"motion")||!strcmp(scenario,"slope-motion")) {
            printf("Live paw history: %u fixed stance contacts, %u swings\n",live_plants,live_swings);
            if(live_plants<5||live_swings<10) return 2;
        }
        if(!strcmp(scenario,"heritage")) {
            printf("Heritage live attendance %d, stock %d, discovered %d\n",saw_heritage,
                   heritage_stock(&a->game,1),(a->game.heritage_seen&(1u<<1))!=0);
            if(!saw_heritage||!(a->game.heritage_seen&(1u<<1)))return 2;
        }
        if (!strcmp(scenario, "training") && !a->training.finished) {
            fprintf(stderr, "Training first lesson not completed\n");
            return 2;
        }
        if (!strcmp(scenario, "story") && a->game.pilgrimage.stage == 0) {
            fprintf(stderr, "Story dialogue did not advance\n");
            return 2;
        }
        if (!strcmp(scenario, "creative") &&
            (!a->game.creative.spawn_count || !strstr(a->status, "successfully"))) {
            fprintf(stderr, "Creative spawn or spell failed\n");
            return 2;
        }
        if(!strcmp(scenario,"ui-secondary")&&(a->screen!=PLAY||a->game.hero.coins>=30||
            market_held(&a->game,TRADE_MOTH)!=0||!deeds_earned(&a->game,DEED_CUSTOMER)||a->game.hero.outfit[1]!=2)){
            fprintf(stderr,"Market/wardrobe route failed (screen %d, coins %d, dust %d)\n",
                    a->screen,a->game.hero.coins,market_held(&a->game,TRADE_MOTH));return 2;
        }
        if (!strcmp(scenario, "shop") && (a->screen != MOD_SHOP || a->game.hero.coins != 12)) {
            fprintf(stderr, "Old Wick purchase or sold-out behavior failed: %d mon left\n",
                    a->game.hero.coins);
            return 2;
        }
        if (!strcmp(scenario, "bell") &&
            (!a->game.pilgrimage.witness || a->game.pilgrimage.stage != 1)) {
            fprintf(stderr, "Bell was not discovered or dialogue did not advance\n");
            return 2;
        }
        if(!strcmp(scenario,"source-moth")){
            bool restored=false;int perched=0;
            for(int i=0;i<a->mods->quest_count;i++)if(a->mods->quests[i].goal==QUEST_SANCTUARY)
                restored|=mod_quest_complete(&a->game,&a->mods->quests[i]);
            for(int i=0;i<a->game.creature_count;i++)if(a->game.creatures[i].species==MOTH_SPIRIT&&a->game.creatures[i].harmony>=1)perched++;
            if(!restored||perched!=2||!a->game.deeds.casts){fprintf(stderr,"Source Meadow route failed: sanctuary %d perched %d\n",restored,perched);return 2;}
            printf("Source Moth Meadow route: HUM, LURE, %d perched, sanctuary restored.\n",perched);
        }
        if(!strcmp(scenario,"source-tree")){
            bool bloom=false;for(int i=0;i<a->game.object_count;i++){
                WorldObject *o=&a->game.objects[i];
                if(o->kind==OBJECT_WITHERED&&xzdist(o->body.pos,V3(-16,0,-14))<.01f&&o->growth>=1)bloom=true;
            }
            if(!bloom||!a->game.deeds.casts||a->screen!=PLAY){fprintf(stderr,"Source tree bloom route failed\n");return 2;}
            printf("Source tree bloom via direct spell slot succeeded.\n");
        }
        if(!strcmp(scenario,"source-hud")){
            if(!a->game.deeds.casts||a->screen!=PLAY||a->legacy_test_controls||a->game.pilgrimage.enabled){
                fprintf(stderr,"Source-keymap gameplay failed: casts %u screen %d\n",a->game.deeds.casts,a->screen);return 2;
            }
            printf("Source-keymap route: %u casts, range %d, no mandatory goal.\n",a->game.deeds.casts,a->settings.minimap_range);
        }
        if((!strcmp(scenario,"illustrated-valley")||!strcmp(scenario,"living-opening"))&&(!saw_projectile||a->game.deeds.casts<1||a->renderer.blighted!=a->classic_visual_reference||a->screen!=PLAY)){
            fprintf(stderr,"Illustrated valley route did not render a player projectile or the blighted world\n");return 2;
        }
        if(!strcmp(scenario,"ui-author")&&(a->screen!=PLAY||a->game.deeds.casts<2||!a->editor_trial_ran)) {
            fprintf(stderr,"Authoring route failed: %d, casts %u, %s, source %s\n",a->screen,a->game.deeds.casts,a->status,a->source);return 2;
        }
        if (!strcmp(scenario, "archive") && !a->game.hero.spell_page_names[0][0]) {
            fprintf(stderr, "Archive test did not inscribe a spell\n");
            return 2;
        }
        if (!strcmp(scenario, "ruin") && (dungeon_phase(&a->game, 0) < RUIN_GUARDS ||
                                          dungeon_near(a->game.hero.body.pos, 0) != 0)) {
            fprintf(stderr, "Ruin route failed to enter and awaken the courtyard\n");
            return 2;
        }
        if (!strcmp(scenario, "ui-map-tree") && a->screen != SKILLS) {
            fprintf(stderr, "Atlas/tree UI route failed\n");
            return 2;
        }
        if (!strcmp(scenario, "folk") && a->screen != FOLK_DIALOGUE) {
            fprintf(stderr, "Named folk dialogue failed\n");
            return 2;
        }
        if(!strcmp(scenario,"sculpt-assembly")&&(!a->workshop.report_valid||a->workshop.group!=6||a->workshop_model!=25||!a->workshop.topology.watertight)){
            fprintf(stderr,"Game assembly route failed\n");return 2;
        }
        if(!strcmp(scenario,"sculpt-gallery")&&(!a->workshop.report_valid||!a->workshop.topology.watertight||
           a->workshop.group!=6||a->workshop_model!=(7+(frames-1)/48)%workshop_sculpt_count())){
            fprintf(stderr,"Game sculpt route failed\n");return 2;
        }
        if(!strcmp(scenario,"unit-gallery")&&(!a->workshop.report_valid||!a->workshop.topology.watertight||
           a->workshop.group!=5||a->workshop_model!=(15+(frames-1)/48)%workshop_unit_count())){
            fprintf(stderr,"Unit library route failed\n");return 2;
        }
        if(!strcmp(scenario,"forge-materials")&&
           (!a->workshop.report_valid||!a->workshop.topology.watertight||a->workshop.group!=4||
            a->workshop_model!=9||a->forge_gpu_key!=10)){
            fprintf(stderr,"Indexed material Workshop route failed\n");return 2;
        }
        if(!strcmp(scenario,"forge-gallery")&&
           (!a->workshop.report_valid||!a->workshop.topology.watertight||a->workshop.group!=4||
            a->workshop_model!=(frames-1)/48%workshop_forge_count())) {
            fprintf(stderr,"Forge Gallery navigation/topology failed, subject %d\n",a->workshop_model);return 2;
        }
        if (!strcmp(scenario, "ui-workshop") &&
            (!a->workshop.report_valid || a->workshop_model < 1)) {
            fprintf(stderr, "Workshop catalogue/mesh report failed\n");
            return 2;
        }
        if (!strcmp(scenario, "ui-journal") && (a->screen != JOURNAL || a->journal_tab != 4)) {
            fprintf(stderr, "Journal tab navigation failed\n");
            return 2;
        }
        if (!strcmp(scenario, "ui-visual") && a->screen != EXTRAS) {
            fprintf(stderr, "Illustrated title/settings hit targets failed\n");
            return 2;
        }
        if(room_subject>=0){
            printf("Live shop: building %d, %u frames inside, %u market service frames; %u closed / %u open samples, %u reclosed.\n",room_subject,room_frames,service_frames,door_closed_frames,door_open_frames,door_reclosed_frames);
            if(!room_frames||!service_frames||!door_open_frames||!door_closed_frames||!door_reclosed_frames)return 2;
        }
        if (!strcmp(scenario, "upstairs")) {
            int floor = -1;
            const Building *visited = game_room_at(&a->game, a->game.hero.body.pos, &floor);
            if (visited != &a->game.buildings[0] || floor != 1) {
                fprintf(
                    stderr,
                    "Upstairs playtest failed to reach or retain Petalbrook hall's upper floor\n");
                return 2;
            }
        }
        if(!strcmp(scenario,"ritual-art")){
            printf("Real ritual: %u Loom preparation, %u Mandala preparation, %u field, %u fire projectile frames.\n",
                ritual_loom,ritual_mandala,ritual_field,ritual_shot);
            if(!ritual_loom||!ritual_mandala||!ritual_field||!ritual_shot)return 2;
        }
        if(!strcmp(scenario,"vortex-natural")||!strcmp(scenario,"vortex-water")){
            printf("Live source vortex: natural %d, water-infused %d, active %d.\n",saw_natural_vortex,saw_water_vortex,saw_vortex);
            if(!saw_vortex||(!strcmp(scenario,"vortex-natural")?!saw_natural_vortex:!saw_water_vortex))return 2;
        }
        if(!strcmp(scenario,"spell-art")) {
            printf("Spell art: vortex %d, fire vortex %d, water %d, steam %d\n",
                   saw_vortex,saw_fire_vortex,saw_water,saw_steam);
            if(!saw_vortex || !saw_fire_vortex || (frames>205&&(!saw_water||!saw_steam))) return 2;
        }
        if(source_strikes){printf("SOURCE CHARGES: %u committed movement frames, %u crash/stun frames.\n",moving_frames,crash_frames);if(moving_frames<10)return 2;}
        if(punctuation_fight){printf("PUNCTUATION live: %u successful spells, %d creature slots.\n",a->game.duel_stats.casts,a->game.creature_count);if(!a->game.duel_stats.casts)return 2;}
        if(arena_reference){printf("ARENA reference: clock %.3f, %d creature slots, spawn age %.3f.\n",a->game.time,a->game.creature_count,trial_spawn_age(&a->game,&a->game.creatures[0]));if(a->game.creature_count!=3|| (imp_reference&&fabsf(a->game.hero.hp-80)> .1f))return 2;
            if(imp_reference)printf("SOURCE IMP contact fixture: hero HP %.1f, foe Z %.3f.\n",a->game.hero.hp,a->game.creatures[0].body.pos.z);}
        if(population_stream){
            int total=0;for(int k=0;k<TOWN_COUNT;k++)total+=life_citizen_count(&a->game,k);
            printf("Population streaming: %d total residents, Ironvale cold %d -> %d, peak active %u, actor slots %d.\n",total,cold_initial,life_cold_count(&a->game,5),nearby_population_peak,a->game.creature_count);
            if(total!=576||life_cold_count(&a->game,5)>=cold_initial||a->game.creature_count>MAX_CREATURES)return 2;
        }
        if(arena_parity){printf("ARENA live %u casts, %u waves cleared, %.2f fight seconds, %.2f ink.\n",a->game.duel_stats.casts,a->game.trial.cleared,a->game.trial.elapsed,a->game.hero.ink);if(a->game.duel_stats.casts<2)return 2;}
        if(rival_scene){printf("RIVAL live strike %u frames; jump apex %.2f; rain pulses %u\n",rival_strike_frames,rival_apex,rival_pulse_max);if(rival_strike_frames<5||(rival_rain&&rival_pulse_max!=3))return 2;}
        if(!strcmp(scenario,"photo-parity")&&(a->photo.count!=2||a->screen!=PLAY||a->photo.filter!=PHOTO_DREAM||!a->photo.cast_pose))return 2;
        if (!population_stream&&!vortex_fight&&!source_strikes&&!punctuation_fight&&!arena_parity&&!arena_reference&&!rival_scene&&strcmp(scenario,"photo-parity")&&!elemental_scene&&!aura_scene&&!defence_scene&&!glyph_scene&&!weave_scene&&!squad_test&&shot_front<0&&resource_site<0&&!rail_trip&&refugee_group<0&&market_stage_shop<0&&room_subject<0&&history_town<0&&adaptive_subject<0&&mind_subject<0&&life_subject<0&&strcmp(scenario,"element-matter")&&strcmp(scenario,"spell-art") && strcmp(scenario,"vortex-natural") && strcmp(scenario,"vortex-water") && strcmp(scenario,"painted-valley") && strncmp(scenario,"portrait",8) &&
            strcmp(scenario, "ui-map-tree") && strcmp(scenario, "folk") && strcmp(scenario,"source-tree") && strcmp(scenario,"source-moth") &&
            strcmp(scenario, "upstairs") && strcmp(scenario, "selection") &&
            strcmp(scenario, "menus") && strcmp(scenario, "ui-workshop") && strcmp(scenario,"forge-gallery") && strcmp(scenario,"forge-materials") && strcmp(scenario,"unit-gallery") && strcmp(scenario,"sculpt-gallery") && strcmp(scenario,"sculpt-assembly") &&
            strcmp(scenario, "ui-journal") && strcmp(scenario, "ui-mods") && strcmp(scenario,"ui-secondary") &&
            strcmp(scenario, "ui-visual") && strcmp(scenario, "ui-programmer") &&
            strcmp(scenario, "ui-book") && strcmp(scenario, "archive") &&
            strcmp(scenario, "story") && strcmp(scenario, "creative") &&
            strcmp(scenario, "training") && strcmp(scenario, "shop") && strcmp(scenario, "bell") &&
            xzdist(initial, a->game.hero.body.pos) < 1) {
            fprintf(stderr, "Movement test failed\n");
            return 2;
        }
    }
    if (audio_record){
        fclose(audio_record);
        printf("Live audio: water %u ice %u shatter %u lightning %u fire %u strike %u dodge %u step %u drum %u speech %u.\n",
            audio_counts[LEAF_CUE_WATER],audio_counts[LEAF_CUE_ICE],audio_counts[LEAF_CUE_SHATTER],
            audio_counts[LEAF_CUE_LIGHTNING],audio_counts[LEAF_CUE_FIRE],audio_counts[LEAF_CUE_STRIKE],
            audio_counts[LEAF_CUE_DODGE],audio_counts[LEAF_CUE_STEP_GRASS]+audio_counts[LEAF_CUE_STEP_STONE]+audio_counts[LEAF_CUE_STEP_SAND]+audio_counts[LEAF_CUE_STEP_SNOW]+audio_counts[LEAF_CUE_STEP_WATER],
            audio_counts[LEAF_CUE_DRUM],audio_counts[LEAF_CUE_SPEECH]);
    }
    if (device)
        SDL_CloseAudioDevice(device);
    app_destroy(a);
    free(a);
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
