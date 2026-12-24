#include "mod_material_render.h"
#include "../Leaf/mesh_pack.h"
#include "sculpts.h"
#include "../Leaf/shapes.h"
#include "reference_scenery.h"
#include "../Leaf/mesh_bank.h"
#include "reference_terrain.h"
#include "hud_state.h"
#include "patterns.h"
#include "elemental.h"
#include "chronicle.h"
#include "resident_mind.h"
#include "life.h"
#include "city.h"
#include "roads.h"
#include "economy.h"
#include "refugees.h"
#include "resources.h"
#include "hydrology.h"
#include "caravans.h"
#include "room_doors.h"
#include "room_contents.h"
#include "../Leaf/scene_batch.h"
#include "../Leaf/volume_fx.h"
#include "combat.h"
#include "military.h"
#include "conquest.h"
#include "model_military.h"
#include "model_architecture.h"
#include "source_vfx.h"
#include "source_postfx.h"
#include "../Leaf/precision.h"
#include "../Leaf/showcase.h"
#include "village_plan.h"
#include "room_plan.h"
#include "dungeons.h"
#include "app.h"
#include "../Leaf-mobile/touch_layout.h"
#include "../Leaf/vfx.h"
#include "hero_models.h"
#include "gear.h"
#include "community.h"
#include "objects.h"
#include "bestiary.h"
#include "rivals.h"
#include "localization.h"
#include "settings.h"
#include "climate.h"
#include "encounters.h"
#include "landmarks.h"
#include "deeds.h"
#include "intro.h"
#include "training.h"
#include "story.h"
#include "creative.h"
#include "editor.h"
#include "journal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
static const Color paper = {.95f, .89f, .74f, 1}, ink = {.16f, .13f, .12f, 1},
                   teal = {.14f, .29f, .29f, 1}, gold = {.88f, .59f, .20f, 1},
                   red = {.68f, .25f, .20f, 1};
/* Side modes are disposable: preserve the live adventure exactly until the
   player leaves the practice/arena/creative session. No save slot is touched. */
struct SideSession {
    Game game;
    Terrain terrain;
    School school;
    int recipe;
    char source[SPELL_MAX_SOURCE];
    size_t caret;
    RewindSnapshot rewind;
};
static bool app_mod_material(void*ctx,const Mesh*m,const char*id){App*a=ctx;return mod_material_submit(&a->mods->materials,mod_active_mask(a->mods),&a->renderer,m,id);}
static const char *mod_text(const App*a,const char*source){
    return a->mods?mod_ext_translate(&a->mods->extension,mod_active_mask(a->mods),a->ptbr?"pt-br":"en",source):source;
}
static void keep_side_session(App *a) {
    if (a->side || a->game.mode != STORY || a->menu_back != PAUSE)
        return;
    SideSession *saved = malloc(sizeof *saved);
    if (!saved) {
        snprintf(a->status, sizeof a->status, "Not enough memory for a separate practice session.");
        return;
    }
    saved->game = a->game;
    saved->terrain = a->terrain;
    saved->school = a->editor_school;
    saved->recipe = a->recipe;
    snprintf(saved->source, sizeof saved->source, "%s", a->source);
    saved->caret = a->caret;
    saved->rewind = a->rewind;
    a->side = saved;
}
static void reset_cache(App *a) {
    a->atlas.valid=false;
    for (int i = 0; i < 36; i++) {
        gpu_mesh_free(&a->chunks[i].gpu);
        gpu_mesh_free(&a->chunks[i].water);
        a->chunks[i].live = false;
    }
    for(int i=0;i<FLORA_CHUNK_CAP;i++){gpu_mesh_free(&a->flora_chunks[i].gpu);gpu_mesh_free(&a->flora_chunks[i].coarse);a->flora_chunks[i].live=false;}
    a->active_flora_chunks=a->loaded_flora_chunks=a->chunk_uploads=0;
    gpu_mesh_free(&a->flora);
    gpu_mesh_free(&a->flora_near);
    gpu_cluster_free(&a->flora_tiles);gpu_cluster_free(&a->flora_near_tiles);
    gpu_mesh_free(&a->civic);gpu_cluster_free(&a->civic_tiles);
    gpu_mesh_free(&a->mobile_lamps);a->mobile_lamps_valid=false;
    gpu_mesh_free(&a->mobile_static_props);a->mobile_props_valid=false;gpu_mesh_free(&a->mobile_ground_contact);a->contact_valid=false;gpu_mesh_free(&a->mobile_shrine);a->mobile_shrine_valid=false;
    a->civic_x = a->civic_z = 99999;
    a->inside_building = -2;
    a->civic_signature = 0;
    a->flora_x = 99999;
    a->flora_occluders.count=a->extra_occluders.count=0;
    a->flora_z = 99999;
    a->economy_turn = -1;
}
static void load_mods(App *a) {
    const char *paths[] = {"mods/paper-crane/mod.mc", "mods/salt-flats/mod.mc",
                           "mods/lantern-moth/mod.mc", "mods/tea-house/mod.mc"};
    char err[160];
    for (unsigned i = 0; i < sizeof paths / sizeof *paths; i++)
        if (!mod_load_file(a->mods, paths[i], err) && !a->mobile)
            fprintf(stderr, "%s: %s\n", paths[i], err);
}
bool app_init(App *a,GlProc proc,const char *save,bool mobile){
    return app_init_effect(a,proc,save,mobile,leaf_default_effect_source(),NULL);
}
bool app_init_effect(App *a,GlProc proc,const char *save,bool mobile,const char *shader,LeafShader *diagnostic) {
    return app_init_pipeline(a,proc,save,mobile,(LeafShaderSources){.effect=shader},diagnostic);
}
bool app_init_pipeline(App *a,GlProc proc,const char *save,bool mobile,LeafShaderSources shaders,LeafShader *diagnostic) {
    memset(a, 0, sizeof *a);
    a->mods = calloc(1, sizeof *a->mods);
    if (!a->mods || !renderer_init_pipeline_profile(&a->renderer,proc,shaders,diagnostic,mobile) || !hero_models_init())
        return false;
    renderer_reference_paint_load(&a->renderer,leaf_reference_paint_file,NULL);
    a->mobile = mobile;
    settings_defaults(&a->settings);
    if (!mobile)
        settings_read(&a->settings, "tanuki-settings.cfg");
    a->low_end = a->settings.graphics == 0 || (mobile && a->settings.graphics == 1);
    a->ptbr = a->settings.language == 1;
    a->hud = a->settings.hud;
    snprintf(a->seed_text, 9, "00000000");
    snprintf(a->save_path, sizeof a->save_path, "%s", save ? save : "tanuki-save.bin");
    load_mods(a);
    if (!a->mobile)
        mod_discover(a->mods, "mods");
    app_start(a, STORY, TANUKI, 0);
    a->screen = TITLE;
    return true;
}
void app_destroy(App *a) {
    spell_mod_library_context(NULL,0);mod_combat_activate(NULL,0);mod_ext_cache_clear();
    reset_cache(a);
    mesh_free(&a->scratch);
    mesh_free(&a->dynamic);
    mesh_free(&a->water);
    mesh_free(&a->fx_cloud);mesh_free(&a->fx_shell);
    free(a->atlas.vertices);
    free(a->mods);
    free(a->side);
    gpu_indexed_free(&a->forge_gpu);
    gpu_material_free(&a->forge_material);
    workshop_destroy();
    precision_release_cache();
    beast_models_destroy();
    hero_models_destroy();model_wildlife_cache_destroy();model_military_cache_destroy();model_architecture_cache_destroy();
    reference_scenery_close();
    leaf_reference_close();
    reference_terrain_close();
    leaf_volume_release();
    renderer_destroy(&a->renderer);
}
void app_start(App *a, PlayMode mode, Species species, uint32_t seed) {
    if(a->mods){spell_mod_library_context(&a->mods->spell_extensions,mod_active_mask(a->mods));mod_combat_activate(&a->mods->combat_ext,mod_active_mask(a->mods));}
    unsigned difficulty=a->screen==CHARACTER_SELECT?a->launch_difficulty:a->settings.difficulty;
    reset_cache(a);
    a->classic_visual_reference=false;a->legacy_test_controls=false;
    ModLessonProgress lessons=a->game.mod_lessons;
    game_init(&a->game, &a->terrain, seed, species, mode);
    if(mode==TRAINING)a->game.mod_lessons=lessons;
    if(mode==STORY||mode==SANDBOX)conquest_enable(&a->game);
    if(mode==STORY)game_set_adventure_difficulty(&a->game,difficulty);
    railway_generate(&a->railway, &a->terrain);
    if (mode == STORY || mode == SANDBOX)
        mod_apply(a->mods, &a->game);
    a->scene_ready = true;
    a->training_events = 0;
    memset(a->cho_asks, 0, sizeof a->cho_asks);
    a->training_cast_source[0] = 0;
    a->rewind.valid = false;
    a->cast_pending = false;
    a->cast_recovery = 0;
    a->hero_idle=a->hero_hurt=a->hero_landing=a->hero_air=a->hero_glide=0;a->source_hurt_at=-10;
    a->poko_contacts=(PokoContacts){0};
    memset(a->actor_motion,0,sizeof a->actor_motion);memset(a->actor_lod,0,sizeof a->actor_lod);a->actor_motion_ready=false;
    editor_history_reset(&a->spell_history);
    a->book_cast_selected = false;
    if(mode==TRAINING){
        const ModLesson*custom=a->selected_mod_lesson[0]?mod_lesson_find(&a->mods->lessons,mod_active_mask(a->mods),a->selected_mod_lesson):NULL;
        if(custom){a->training.custom_done=a->game.mod_lessons;training_start_custom(&a->training,&a->game,custom);}
        else training_start(&a->training,&a->game,a->training_lesson,a->training_sequence);
    }
    if(mode==STORY||mode==SANDBOX)camera_opening(&a->camera,&a->game.hero);
    else camera_reset_game(&a->camera,&a->game);
    a->screen = PLAY;
    a->mode = mode;
    a->species = species;
    a->chosen_seed = seed;
    a->editor_school = MANDALA;
    a->recipe = 0;
    snprintf(a->source, sizeof a->source, "%s", spell_recipe(MANDALA, 0));
    a->caret = strlen(a->source);
}
/* Original loadout order includes the three permanent default items. */
static const int source_loadout[]={-1,REED_BRUSH,EMBER_QUILL,STORM_BRUSH,-2,JADE_CHARM,MOON_BELL,GLASS_TALISMAN,-3,WANDERER_SASH,WARDEN_WRAP,INKWEAVER_MANTLE};
static const char *source_loadout_names[]={"Ordinary brush","No charm","Bare fur"};
static int loadout_count(const Game *g){return g->terrain->reference_grid&&g->mode==STORY?12:RICE_BALL;}
static int loadout_item(const Game *g,int row){return loadout_count(g)==12?source_loadout[row]:row;}
static bool loadout_equip(Game *g,int row){
    int id=loadout_item(g,row);
    return id<0?gear_equip_default(g,(GearSlot)(-1-id)):gear_equip(g,(GearId)id);
}
static void screen(App *a, Screen s) {
    if(s==CHARACTER_SELECT)a->launch_difficulty=(uint8_t)a->settings.difficulty;
    if(s==SPELL_ARCHIVE && a->screen==PLAY) a->book_back=PLAY;
    else if(s==GRIMOIRE) {
        a->book_back=GRIMOIRE;
        if(a->screen!=GRIMOIRE) {a->palette_tab=PALETTE_ALL;a->palette_selected=0;a->palette_query[0]=0;a->palette_focus=false;}
    }
    if(s==INVENTORY && a->screen!=CRAFT && a->screen!=OUTFIT && a->screen!=INVENTORY) a->inventory_tab=0;
    a->screen = s;
    a->selection = 0;
    a->editing = false;
}
static bool restore_side_session(App *a) {
    SideSession *saved = a->side;
    if (!saved)
        return false;
    ModLessonProgress finished=a->game.mod_lessons;
    a->game = saved->game;
    mod_lesson_progress_merge(&a->game.mod_lessons,&finished);
    a->terrain = saved->terrain;
    a->game.terrain = &a->terrain;
    if(a->game.mode==STORY&&finished.count)game_save(&a->game,a->save_path);
    a->mode = a->game.mode;
    a->species = a->game.hero.species;
    a->editor_school = saved->school;
    a->recipe = saved->recipe;
    snprintf(a->source, sizeof a->source, "%s", saved->source);
    a->caret = saved->caret;
    a->rewind = saved->rewind;
    a->side = NULL;
    free(saved);
    reset_cache(a);
    if(a->game.mode==SANDBOX||(a->game.mode==STORY&&(!a->game.pilgrimage.enabled||(a->game.pilgrimage.witness&&!pilgrimage_witness_demo(&a->game.pilgrimage)))))conquest_enable(&a->game);
    railway_generate(&a->railway, &a->terrain);
    a->cast_pending = false;
    a->cast_recovery = 0;
    a->book_cast_selected = false;
    editor_history_reset(&a->spell_history);
    camera_reset(&a->camera,&a->game.hero);
    screen(a, PLAY);
    game_notice(&a->game, "Returned to your adventure.");
    return true;
}
static void editor_restore(App *a, const EditorSnapshot *saved) {
    a->editor_school = saved->school;
    a->game.hero.school = saved->school;
    snprintf(a->source, sizeof a->source, "%s", saved->source);
    a->caret = saved->caret;
    a->select_all = false;
    a->book_cast_selected = false;
}
void app_editor_paste(App *a, School school, const char *source) {
    EditorSnapshot before, after;
    editor_snapshot(&before, a->editor_school, a->source, a->caret);
    editor_snapshot(&after, school, source, strlen(source));
    editor_history_record(&a->spell_history, &before, school, source);
    a->history_replaying = true;
    editor_restore(a, &after);
}
static void editor_redo_action(App *a, bool redo) {
    EditorSnapshot current, after;
    editor_snapshot(&current, a->editor_school, a->source, a->caret);
    bool ok = redo ? editor_history_redo(&a->spell_history, &current, &after)
                   : editor_history_undo(&a->spell_history, &current, &after);
    if (ok) {
        editor_restore(a, &after);
        a->history_replaying = true;
        a->training_events |= redo ? TRAIN_REDO : TRAIN_UNDO;
        snprintf(a->status, sizeof a->status, redo ? "Redo" : "Undo");
    }
}
static void editor_preview(App *a) {
    a->editor_trial_ran=true;a->editor_trial_school=a->editor_school;
    snprintf(a->editor_trial_source,sizeof a->editor_trial_source,"%s",a->source);
    Spell program;
    SpellError error = {0};
    SpellPreview preview = {0};
    if (spell_compile_with_library(&a->game.hero,a->editor_school, a->source, &program, &error) &&
        spell_preview(&a->game, &program, &preview, &error)) {
        snprintf(a->status, sizeof a->status, "Valid / Ink %.1f / %d paid words", preview.ink_cost,
                 preview.paid_words);
        a->training_events |= TRAIN_PREVIEW;
    } else
        snprintf(a->status, sizeof a->status, "%.140s", error.message);
    snprintf(a->editor_trial_result,sizeof a->editor_trial_result,"%s",a->status);
}
static void set_recipe(App *a, int r) {
    a->recipe = (r + 6) % 6;
    snprintf(a->source, sizeof a->source, "%s", spell_recipe(a->editor_school, a->recipe));
    a->caret = strlen(a->source);
    a->select_all = false;
    a->book_cast_selected = false;
}
enum { BOOK_NAME_LINES = 4, EDIT_COLS = 44, EDIT_LINES = 10 };
/* Logical 1280x720 canvas; shared by drawing and hit-testing. */
enum { WB_PALETTE_X=16, WB_PALETTE_Y=502, WB_PALETTE_ROW=21, WB_PALETTE_ROWS=7,
       WB_PALETTE_W=316, WB_CODE_X=348, WB_CODE_Y=472, WB_CODE_ROW=19,
       WB_CODE_CELL=12, WB_SEARCH_X=20, WB_SEARCH_Y=472, WB_SEARCH_W=312,
       WB_TAB_X=20, WB_TAB_Y=448, WB_TAB_W=51 };
typedef enum { WB_TEST,WB_KEEP,WB_CAST,WB_CLOSE,WB_UNDO,WB_REDO,WB_BOOK } WorkbenchAction;
static const struct {float x,w;const char *key,*label;WorkbenchAction action;} wb_actions[]={
    {12,155,"Ctrl+T","Test",WB_TEST},{171,173,"Ctrl+S","Keep word",WB_KEEP},
    {348,155,"Ctrl+Q","Cast",WB_CAST},{507,116,"ESC","Close",WB_CLOSE},
    {627,168,"Ctrl+Z","Undo",WB_UNDO},{799,168,"Ctrl+Y","Redo",WB_REDO},
    {971,296,"Ctrl+K","Grimoire",WB_BOOK}
};
static const char *const wb_tabs[]={"ALL","FORMS","VERBS","NOUNS","MINE","RECIPES"};
typedef struct {GlyphEntry items[GLYPH_PALETTE_MAX];int indices[GLYPH_PALETTE_MAX];int count,start,selected;} WorkbenchView;
static const char *const mandala_recipe_names[6] = {"Moon bolt", "Mending",  "Light lantern",
                                                    "Weight",    "Judgment", "Ward"};
static const char *const loom_recipe_names[6] = {"Borrowed whirlwind", "Arcane fire tornado",
                                                 "Moving field",       "Feed fire",
                                                 "Shift field",        "Cut field"};
static const char *const loom_recipe_hints[6] = {
    "Borrow local wind and bind it into an orbit.",
    "Manifest a stronger field from Ink and feed it fire.",
    "Send a moving jet of natural wind.",
    "Mix fire into an existing wind field.",
    "Move the nearest woven field.",
    "Release the nearest woven field."};
static const char *book_source(const App *a, School *school) {
    *school = a->editor_school;
    if (a->screen == SPELL_ARCHIVE) {
        unsigned i = (unsigned)a->selection;
        if (i >= SPELL_PAGE_COUNT || !a->game.hero.spell_page_names[i][0])
            return "";
        *school = a->game.hero.spell_page_school[i];
        return a->game.hero.spell_pages[i];
    }
    if (a->screen == PATTERNS) {
        SpellPattern p = spell_catalogue(a->selection, school);
        return p.source ? p.source : "";
    }
    return a->source;
}
const char *app_spell_clipboard_source(const App *a, School *school) {
    return book_source(a, school);
}
void app_spell_clipboard_paste(App *a,School school,const char *source){
    if(!source)return;
    const char *begin=source;while(isspace((unsigned char)*begin))begin++;
    if((toupper((unsigned char)begin[0])=='T'&&toupper((unsigned char)begin[1])=='Q')||*begin=='('){
        snprintf(a->status,sizeof a->status,"Use the native Mandala or Loom language.");return;
    }
    if(!strncmp(begin,"ASL1:",5)||!strncmp(begin,"LOOM1:",6)){
        char decoded[SPELL_MAX_SOURCE];Spell program;SpellError error={0};
        if(!spell_share_decode(begin,&school,decoded)||!spell_compile_with_library(&a->game.hero,school,decoded,&program,&error)){
            snprintf(a->status,sizeof a->status,"Import blocked: %.125s",error.message[0]?error.message:"Invalid spell code");return;
        }
        app_editor_paste(a,school,decoded);screen(a,GRIMOIRE);snprintf(a->status,sizeof a->status,"Shared spell imported. Review or inscribe it.");return;
    }
    if(strlen(source)>=SPELL_MAX_SOURCE){snprintf(a->status,sizeof a->status,"Import blocked: page exceeds editor capacity.");return;}
    app_editor_paste(a,school,source);screen(a,GRIMOIRE);
}

static void book_test(App *a) {
    School school;
    const char *source = book_source(a, &school);
    Spell spell;
    SpellPreview report;
    SpellError error = {0};
    if (*source && spell_compile_with_library(&a->game.hero,school, source, &spell, &error) &&
        spell_preview(&a->game, &spell, &report, &error))
        snprintf(a->status, sizeof a->status, "Valid / Ink %.1f / %d paid words", report.ink_cost,
                 report.paid_words);
    else
        snprintf(a->status, sizeof a->status, "%s", *source ? error.message : "Empty page.");
}
static unsigned book_preview_line(const char **source, char line[46]) {
    const char *p = *source;
    unsigned n = 0, space = 0;
    while (p[n] && p[n] != '\n' && n < 43) {
        if (p[n] == ' ')
            space = n;
        ++n;
    }
    if (n == 43 && p[n] && p[n] != ' ' && p[n] != '\n' && space)
        n = space;
    memcpy(line, p, n);
    line[n] = 0;
    p += n;
    while (*p == ' ')
        ++p;
    if (*p == '\n')
        ++p;
    *source = p;
    return n;
}
static int book_leaf_count(const char *source) {
    int lines = 0;
    char line[46];
    while (*source) {
        book_preview_line(&source, line);
        ++lines;
    }
    return lines ? (lines + BOOK_NAME_LINES - 1) / BOOK_NAME_LINES : 1;
}
static bool click_at(const App *a, const Input *i, float x, float y, float w, float h) {
    if (!i->click)
        return false;
    float px = i->mx * 1280 / fmaxf(1, a->renderer.width),
          py = i->my * 720 / fmaxf(1, a->renderer.height);
    return px >= x && px <= x + w && py >= y && py <= y + h;
}
static bool row_clicked(App *a, const Input *i, int *row, int n, float x, float y, float w,
                        float height) {
    for (int r = 0; r < n; r++)
        if (click_at(a, i, x, y + r * height, w, height - 5)) {
            *row = r;
            return true;
        }
    return false;
}
static void cast_execute(App *a, School school, const char *source) {
    if (!trial_can_act(&a->game)) {
        game_notice(&a->game, "Wait for the next round.");
        return;
    }
    Spell spell;
    SpellError err = {0};
    bool resuming=a->recovering_spell;
    if(!resuming){memset(&a->spell_recovery,0,sizeof a->spell_recovery);a->recovery_number=0;
        a->recovery_school=school;snprintf(a->recovery_source,sizeof a->recovery_source,"%s",source);}
    snprintf(a->training_cast_source, sizeof a->training_cast_source, "%s", source);
    if (!spell_compile_with_library(&a->game.hero,school, source, &spell, &err)) {
        a->recovering_spell=false;
        char repaired[SPELL_MAX_SOURCE];
        if(a->screen==GRIMOIRE&&!strcmp(source,a->source)&&spell_repair_source(school,source,repaired)){
            app_editor_paste(a,school,repaired);a->editor_check_cached=false;
            snprintf(a->status,sizeof a->status,"Ink blot: structural repair applied. Review and cast again.");
            game_notice(&a->game,a->status);a->training_events|=TRAIN_CAST_FAILED;return;
        }
        snprintf(a->status, sizeof a->status, "L%d:%d %.125s", err.line, err.column, err.message);
        a->training_events |= TRAIN_CAST_FAILED;
        game_notice(&a->game, a->status);
        return;
    }
    RewindSnapshot previous = {0};
    rewind_capture(&previous, &a->game);
    uint8_t old_practice[2][3];memcpy(old_practice,a->game.hero.skill_practice,sizeof old_practice);
    char old_notice[sizeof a->game.notice];memcpy(old_notice,a->game.notice,sizeof old_notice);
    if (!spell_cast_recoverable(&a->game,&spell,&a->spell_recovery,&err)) {
        a->training_events |= TRAIN_CAST_FAILED;
        a->recovering_spell=a->spell_recovery.recoverable;
        snprintf(a->status, sizeof a->status, "Ink blot: %.140s", err.message);
        game_notice(&a->game, a->status);
        return;
    }
    a->recovering_spell=false;
    a->rewind = previous;
    snprintf(a->status, sizeof a->status, "Cast %s successfully.", spell.name);
    if(spell_is_library(&spell)&&a->game.mode!=TRAINING){
        char name[25];snprintf(name,sizeof name,"%.24s",spell.name);
        int page=spell_page_put(&a->game.hero,name,school,source,false,&err);
        if(page>=0){snprintf(a->status,sizeof a->status,"Archived definition %s. Import it by name.",name);a->editor_check_cached=false;
            if(a->game.mode==STORY)game_save(&a->game,a->save_path);}
        else snprintf(a->status,sizeof a->status,"Definition ready; archive manually: %.105s",err.message);
        game_notice(&a->game,a->status);
    }
    a->cast_motion = 1;
    a->cast_visual_school = school;
    a->training_events |= TRAIN_CAST;
    if (a->book_cast_selected)
        deeds_note(&a->game, DEED_EVENT_BOOK_CAST, 0);
    a->cast_recovery = magic_cooldown_remaining(&a->game);
    if(a->game.terrain->reference_grid&&a->game.mode==STORY){
        if(memcmp(old_practice,a->game.hero.skill_practice,sizeof old_practice))game_save(&a->game,a->save_path);
        if(!strcmp(old_notice,a->game.notice))game_notice(&a->game,a->status);
    }else game_notice(&a->game,a->status);
}
static void cast_program(App *a,School school,const char *source) {
    if (a->recovering_spell||a->cast_pending || magic_cooldown_remaining(&a->game)>0)
        return;
    float windup = magic_cast_windup_for(&a->game,school);
    if (windup <= 0) {
        cast_execute(a,school,source);
        return;
    }
    a->queued_school=school;
    snprintf(a->queued_source,sizeof a->queued_source,"%s",source);
    a->cast_pending = true;
    a->cast_wait=a->cast_wait_total=windup;
    a->cast_motion = 1;
    game_notice(&a->game, "Preparing the spell...");
}
static void cast(App *a){cast_program(a,a->editor_school,a->source);}
static void switch_school(App *a) {
    snprintf(a->game.hero.drafts[a->editor_school], GAME_SPELL_SOURCE, "%s", a->source);
    a->editor_school = a->editor_school == LOOM ? MANDALA : LOOM;
    a->game.hero.school = a->editor_school;
    if (a->game.hero.drafts[a->editor_school][0]) {
        snprintf(a->source, sizeof a->source, "%s", a->game.hero.drafts[a->editor_school]);
        a->caret = strlen(a->source);
    } else
        set_recipe(a, 0);
    game_notice(&a->game, a->editor_school == LOOM ? "Margin Weaver discipline"
                                                   : "Covenant Scribe discipline");
}
static void slot_path(const App *a, int slot, char out[320]) {
    if (slot == 0)
        snprintf(out, 320, "%s", a->save_path);
    else
        snprintf(out, 320, "%s.%d", a->save_path, slot);
}
static bool slot_exists(const App *a, int slot) {
    char path[320];
    slot_path(a, slot, path);
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    fclose(f);
    return true;
}
static bool load_slot(App *a, int slot) {
    char path[320];
    slot_path(a, slot, path);
    memset(a->actor_motion,0,sizeof a->actor_motion);memset(a->actor_lod,0,sizeof a->actor_lod);a->actor_motion_ready=false;
    if (!game_load(&a->game, &a->terrain, path)) {
        snprintf(a->status, sizeof a->status, "No compatible C save found.");
        return false;
    }
    if(a->game.mode==SANDBOX||(a->game.mode==STORY&&(!a->game.pilgrimage.enabled||(a->game.pilgrimage.witness&&!pilgrimage_witness_demo(&a->game.pilgrimage)))))conquest_enable(&a->game);
    reset_cache(a);
    railway_generate(&a->railway, &a->terrain);
    a->rewind.valid = false;
    a->cast_pending = false;
    editor_history_reset(&a->spell_history);
    a->book_cast_selected = false;
    a->mode = a->game.mode;
    a->species = a->game.hero.species;
    a->editor_school = a->game.hero.school;
    if (a->game.hero.drafts[a->editor_school][0]) {
        snprintf(a->source, sizeof a->source, "%s", a->game.hero.drafts[a->editor_school]);
        a->caret = strlen(a->source);
    } else
        set_recipe(a, 0);
    camera_reset(&a->camera,&a->game.hero);
    screen(a, PLAY);
    return true;
}
bool app_resume_autosave(App *a){return a&&load_slot(a,0);}
static void settings_apply(App *a) {
    a->hud = a->settings.hud;
    a->ptbr = a->settings.language != 0;
    bool low = a->settings.graphics == 0 || (a->mobile && a->settings.graphics == 1);
    if (low != a->low_end) {
        a->low_end = low;
        reset_cache(a);
    }
    if (!a->mobile)
        settings_write(&a->settings, "tanuki-settings.cfg");
}
static void title_action(App *a, int row) {
    a->menu_back = TITLE;
    switch (row) {
    case 0:
        if (!load_slot(a, 0))
            for (int j = 1; j <= 3; j++)
                if (slot_exists(a, j) && load_slot(a, j))
                    break;
        break;
    case 1:
        a->mode = STORY;
        screen(a, SEED_SELECT);
        break;
    case 2:
        screen(a, LOAD_SLOTS);
        break;
    case 3:
        screen(a, TRAINING_MENU);
        break;
    case 4:
        screen(a, EXTRAS);
        break;
    case 5:
        a->options_back = TITLE;
        screen(a, OPTIONS);
        break;
    case 6:
        a->quit = true;
        break;
    }
}
static int hud_layout(const App *a) {
    return a->settings.hud ? a->settings.hud : (trial_active(&a->game) ? 2 : 1);
}
enum { COMPACT_MAP_X=1036, COMPACT_MAP_Y=16, COMPACT_MAP_W=228, COMPACT_MAP_H=208 };
typedef struct {int x,w;const char *key,*label;} HudLink;
static const HudLink hud_links[]={
    {16,116,"F1","Spells"},{136,119,"J","Journal"},{259,93,"M","Map"},
    {356,119,"","Help"},{479,111,"Esc","Pause"},{610,108,"X","Rice"},{722,104,"Z","Ink"},
    {836,128,"I","Satchel"},{974,145,"K","Grimoire"}
};
static bool source_world_controls(const App *a){
    return !a->legacy_test_controls&&!a->mobile&&!trial_active(&a->game)&&
           (a->game.mode==STORY||a->game.mode==SANDBOX);
}
static bool hud_show_slots(const App *a,int layout){
    return layout!=1||(a->game.mode==STORY&&!a->classic_visual_reference)||a->game.mode==SANDBOX||
           a->game.hero.hp<99.9f||trial_active(&a->game);
}
static const char *hud_link_key(const App *a,int link){
    if(source_world_controls(a)){
        if(link==0)return "E";
        if(link==3)return "F9";
        if(link==5)return "Q";
    }
    return hud_links[link].key;
}
static const char *hud_slot_source(const App *a, int slot, School *school) {
    const Hero *h = &a->game.hero;
    *school = (School)h->spell_slot_school[slot];
    return h->spell_slots[slot];
}
static float option_row_y(Screen screen, int row) {
    return screen == OPTIONS ? 174 + row * 34 + (row >= 3 ? 22 : 0) + (row >= 8 ? 22 : 0)
                             : 165 + row * 41;
}
static bool choose_option(App *a, const Input *i, Screen screen, int count, int *row) {
    if (i->pressed[KEY_UP])
        a->selection = (a->selection + count - 1) % count;
    if (i->pressed[KEY_DOWN])
        a->selection = (a->selection + 1) % count;
    *row = a->selection;
    for (int k = 0; k < count; k++)
        if (click_at(a, i, 400, option_row_y(screen, k), 480, screen == OPTIONS ? 32 : 39)) {
            *row = a->selection = k;
            return true;
        }
    return i->pressed[KEY_ENTER];
}
static bool choose_row(App *a, const Input *i, int count, float x, float y, float w, float h,
                       int *row) {
    if (i->pressed[KEY_UP])
        a->selection = (a->selection + count - 1) % count;
    if (i->pressed[KEY_DOWN])
        a->selection = (a->selection + 1) % count;
    *row = a->selection;
    if (row_clicked(a, i, row, count, x, y, w, h)) {
        a->selection = *row;
        return true;
    }
    return i->pressed[KEY_ENTER];
}
enum { MOD_SHOP_ROWS = 5 };
static int mod_shop_count(const App *a) {
    int count = 0;
    while (count < MOD_SHOP_ROWS &&
           mod_find_offer(a->mods, &a->game, 3.5f, a->mod_shop_page * MOD_SHOP_ROWS + count))
        count++;
    return count;
}
static void mod_shop_open(App *a) {
    a->source_shop_active=false;
    a->mod_shop_page = 0;
    screen(a, MOD_SHOP);
}
static void editor_insert(App *a, const char *text) {
    if (!text || !*text)
        return;
    size_t n = strlen(a->source);
    if (a->select_all) {
        a->source[0] = 0;
        a->caret = 0;
        a->select_all = false;
        n = 0;
    }
    if (a->caret > n)
        a->caret = n;
    for (; *text && n + 1 < sizeof a->source; text++)
        if ((unsigned char)*text >= 32 || *text == '\n') {
            memmove(a->source + a->caret + 1, a->source + a->caret, n - a->caret + 1);
            a->source[a->caret++] = *text;
            n++;
        }
}
static void editor_delete(App *a, bool forward) {
    size_t n = strlen(a->source);
    if (a->select_all) {
        a->source[0] = 0;
        a->caret = 0;
        a->select_all = false;
        return;
    }
    if (a->caret > n)
        a->caret = n;
    if (forward && a->caret < n)
        memmove(a->source + a->caret, a->source + a->caret + 1, n - a->caret);
    else if (!forward && a->caret > 0) {
        memmove(a->source + a->caret - 1, a->source + a->caret, n - a->caret + 1);
        a->caret--;
    }
}
static bool contains_query(const char *name,const char *query) {
    if(!*query)return true;
    for(;*name;++name) {const char *n=name,*q=query;
        while(*n&&*q&&tolower((unsigned char)*n)==tolower((unsigned char)*q)){++n;++q;}
        if(!*q)return true;
    }
    return false;
}
static WorkbenchView workbench_view(App *a) {
    WorkbenchView v={0};const Hero *h=&a->game.hero;
    if(a->palette_tab==PALETTE_RECIPES) {
        bool loom=a->editor_school==LOOM;
        for(int k=0;k<6;++k) {
            const char *name=loom?loom_recipe_names[k]:mandala_recipe_names[k];
            if(!contains_query(name,a->palette_query))continue;
            v.items[v.count]=(GlyphEntry){name,loom?loom_recipe_hints[k]:"Optional example. Click to load it into the draft.",GLYPH_RECIPE,0};
            v.indices[v.count++]=k;
        }
    } else if(a->palette_tab==PALETTE_MINE) {
        for(int k=0;k<SPELL_PAGE_COUNT;++k) if(h->spell_page_names[k][0]&&h->spell_page_school[k]==a->editor_school&&contains_query(h->spell_page_names[k],a->palette_query)) {
            v.items[v.count]=(GlyphEntry){h->spell_page_names[k],"Load your archived spell into the draft.",GLYPH_SAVED,0};
            v.indices[v.count++]=k;
        }
    } else {
        const GlyphEntry *entries[GLYPH_PALETTE_MAX];
        v.count=editor_palette(a->editor_school,a->palette_tab,a->source,a->caret,a->palette_query,entries,GLYPH_PALETTE_MAX);
        for(int k=0;k<v.count;++k)v.items[k]=*entries[k];
    }
    v.selected=v.count?(int)clampf(a->palette_selected,0,v.count-1):0;
    v.start=(int)clampf(v.selected-3,0,v.count>WB_PALETTE_ROWS?v.count-WB_PALETTE_ROWS:0);
    return v;
}
static void workbench_accept(App *a,const WorkbenchView *v,int index) {
    if(index<0||index>=v->count)return;
    const GlyphEntry *entry=v->items+index;
    if(entry->kind==GLYPH_RECIPE)set_recipe(a,v->indices[index]);
    else if(entry->kind==GLYPH_SAVED)app_editor_paste(a,a->editor_school,a->game.hero.spell_pages[v->indices[index]]);
    else {
        size_t n=strlen(a->source);
        if(a->caret>n)a->caret=n;
        if(a->select_all){a->source[0]=0;a->caret=0;a->select_all=false;}
        if(a->caret&&!isspace((unsigned char)a->source[a->caret-1]))editor_insert(a," ");
        if(a->editor_school==MANDALA&&(!strcmp(entry->name,"end")||!strcmp(entry->name,"otherwise")||!strcmp(entry->name,"echo"))) {
            if(a->caret&&a->source[a->caret-1]!='\n')editor_insert(a,"\n");
            editor_insert(a,entry->name);editor_insert(a,"\n");
        } else {editor_insert(a,entry->name);editor_insert(a," ");}
    }
    a->palette_query[0]=0;a->palette_selected=0;a->palette_focus=false;
}
static void workbench_search(App *a,const Input *i) {
    size_t n=strlen(a->palette_query);
    if(i->pressed[KEY_BACKSPACE]&&n)a->palette_query[--n]=0;
    if(i->pressed[KEY_DELETE])a->palette_query[0]=0;
    if(!i->down[KEY_CTRL])for(const char *p=i->text;*p&&n+1<sizeof a->palette_query;++p)
        if((unsigned char)*p>=32&&(unsigned char)*p<127){a->palette_query[n++]=*p;a->palette_query[n]=0;a->palette_selected=0;}
    WorkbenchView v=workbench_view(a);
    if(i->pressed[KEY_UP])a->palette_selected=v.count?(v.selected+v.count-1)%v.count:0;
    if(i->pressed[KEY_DOWN])a->palette_selected=v.count?(v.selected+1)%v.count:0;
    if(i->pressed[KEY_ENTER])workbench_accept(a,&v,v.selected);
}
static void workbench_check(App *a) {
    if(a->editor_check_cached&&a->editor_check_school==a->editor_school&&!strcmp(a->editor_check_source,a->source))return;
    a->editor_check_cached=true;a->editor_check_school=a->editor_school;
    snprintf(a->editor_check_source,sizeof a->editor_check_source,"%s",a->source);
    Spell compiled;
    a->editor_check_valid=spell_compile_with_library(&a->game.hero,a->editor_school,a->source,&compiled,&a->editor_check_error);
}
typedef struct {const char *title;const char *pages[5];} OpeningStoryCard;
static const OpeningStoryCard opening_story_cards[]={
    {"An Unwritten Life",{"A failed border shrine ritual drew you from another world into a body of this valley. You owe no king, god or prophecy a service. Learn the land, make friends or rivals, and decide whose history you will write."}},
    {"Chapter I: The Colors of the Covenant",{
      "Before the first morning, the Moon Scribe wrote the world inside parentheses. Then the closing parenthesis vanished.",
      "The First Speaking awakened some animals without changing their bodies. Centuries later the Shape Accord gave willing families inherited upright or hand-bearing forms. Both peoples can wield magic; neither is more sapient.",
      "Your brush knows two traditions: the licensed Covenant Scribes edit existing clauses, while outlawed Margin Weavers compose moving fields. Field weaving is forbidden under the Covenant. It holds four ink and cannot stop time in battle. The Redactor has scraped the colors out of the old covenant. The valley is turning into blank paper. Poko must reunite four pigments before the surviving promises disappear.",
      "You are Firstborn: a tanuki with the old shape, speech and magic. Walk to the bell. Follow the paths, restore lost color and learn why the human and animal villages forgot their friendship."}},
    {"The Lantern Accord",{
      "Every spring, the animal lanternmakers of Petalbrook lend a single moon lantern to the human caravan village of Sunreed. Its light keeps the trade road safe.",
      "Tonight the lantern is gone. The humans fear animal spells, and the animals remember human axes and traps. Ink stains the empty lantern hook.",
      "Poko wakes beneath the Moon Scribe's tree. Cho flutters in his ear: 'Somebody has left a sentence open. Let's find out who.'"}}
};
static const char *opening_card_page(const App *a){
    if(a->story_card_kind>=3||a->story_card_page>=5)return NULL;
    if(a->story_card_kind==1&&a->story_card_page==3&&a->game.hero.species==SERPENT)
        return "A Handborn serpent, descended from the Shape Accord rather than a forbidden transformation. A reed-born exile with a forbidden family name, you must follow the witnesses to discover why the Covenant erased your heritage. Your path starts with a different western ambush and archive ritual.";
    return opening_story_cards[a->story_card_kind].pages[a->story_card_page];
}
static Screen story_return_screen(const Game *g){
    return g->pilgrimage.finished&&(!g->pilgrimage.witness||pilgrimage_witness_demo(&g->pilgrimage))?CAMPAIGN_COMPLETE:PLAY;
}
static size_t dialogue_length(const App *a, const char *line) {
    return line ? strlen(tanuki_localize(line, a->ptbr)) : 0;
}
typedef struct {
    const char *name;
    Vec3 pos;
    const char *lines[4];
} NamedFolk;
static const NamedFolk named_folk[] = {
    {"Bunbuku",
     {5, 0, 3},
     {"Well, well. A young traveler with a scroll and a brush. Hold still. Let me look at you.",
      "Hm. Good drum. Dreadful handwriting. You will do.",
      "Cho is your footnote. Press H whenever you are lost. A sentence wants an ending."}},
    {"Ume",
     {-8, 0, 7.5f},
     {"I am the plum who remembers. Those grey trees are not dead; they only stopped believing in "
      "spring.",
      "Restore the sprouts nearby and the Hollow gives you its thanks: praise."}},
    {"Gama",
     {-142, 0, -30},
     {"Ribbit. Mind the mud, young tanuki. I am Gama, scribe of the Comma Marsh. I write down "
      "everything that happens here. Mostly it is mud.",
      "The Reed Court is just here, sunk in the reeds. Its four stones have wandered off in four "
      "directions."}},
    {"Kon",
     {146, 0, 28},
     {"Welcome, welcome! Kon, merchant of the Ellipsis Dunes, finest goods this side of a mirage.",
      "The mirage, well. You get what you see. The Mirage Garden is just past my stall. Do not "
      "trust the one that moves."}},
    {"Daruma",
     {-30, 0, 150},
     {"... Oh. A visitor. I am Daruma. I have been sitting here with one eye since the first "
      "snowfall.",
      "A wish is half painted when it is made. The other eye waits until it comes true. Mine is "
      "that the Quiet Bell rings again."}},
    {"Fukuro",
     {-100, 0, 100},
     {"Hoo. A student! Sit. Not there, that is a stump. Also a student. Sit anyway.",
      "Mind the parentheses. Every quote that is opened must be closed. That is the whole of the "
      "Wood's teaching, and also of the Hollow's."}}};
static int named_folk_near(const Game *g) {
    if (g->mode != STORY && g->mode != SANDBOX)
        return -1;
    int best = -1;
    float d = g->terrain->reference_grid?3.4f:2.6f;
    const PilgrimageStage *st = pilgrimage_current(&g->pilgrimage);
    for (unsigned k = 0; k < sizeof named_folk / sizeof named_folk[0]; k++) {
        if (k == 0 && st && st->speaker && !strcmp(st->speaker, "Old Bunbuku"))
            continue;
        float q = xzdist(g->hero.body.pos, named_folk[k].pos);
        if (q < d) {
            best = (int)k;
            d = q;
        }
    }
    return best;
}
static void dialogue_progress(App *a,const char *line,float dt){
    if(!line)return;
    line=tanuki_localize(line,a->ptbr);
    size_t length=strlen(line);
    if(a->dialogue_reveal>=(float)length)return; /* Confirm-reveal remains latched. */
    a->dialogue_reveal=(float)resident_dialogue_count(line,a->dialogue_pause,a->settings.dialogue_speed);
    a->dialogue_pause+=fmaxf(0,dt);
}
enum { ATLAS_X = 146, ATLAS_Y = 139, ATLAS_SPAN = 452, ATLAS_ROWS = 10 };
static int atlas_waystones(const Game *g, Waystone *out) {return landmarks_waystones(g,out);}
static int atlas_row_start(int selected, int count) {
    return (int)clampf(selected - 4, 0, fmaxf(0, count - ATLAS_ROWS));
}
static const float tree_centers[3][3][2] = {{{410, 417}, {310, 326}, {222, 220}},
                                            {{640, 382}, {640, 272}, {640, 165}},
                                            {{870, 417}, {970, 326}, {1058, 220}}};
static const char *tree_state_name(SkillState state) {
    switch (state) {
    case SKILL_LEARNED:
        return "LEARNED";
    case SKILL_AVAILABLE:
        return "1 POINT";
    case SKILL_PREREQUISITE:
        return "PREVIOUS NODE";
    case SKILL_RANK_LOCKED:
        return "GLYPH RANK";
    case SKILL_PRACTICE_LOCKED:
        return "PRACTICE";
    case SKILL_POINTS_LOCKED:
        return "NO POINTS";
    default:
        return "LOCKED";
    }
}
static void open_tree(App *a) {
    a->pattern_index = a->editor_school;
    a->status[0] = 0;
    screen(a, SKILLS);
}
static void app_update_inner(App *a, const Input *i, float dt) {
    Game *g = &a->game;
    if(a->recovering_spell){
        if(i->quit){a->quit=true;return;}
        if(i->pressed[KEY_ESC]||click_at(a,i,510,500,260,55)){
            a->recovering_spell=false;memset(&a->spell_recovery,0,sizeof a->spell_recovery);
            if(g->mode==TRAINING)a->training_events|=TRAIN_CAST_FAILED;
            game_notice(g,"Spell dismissed; no staged effects or Ink committed.");return;
        }
        if(i->pressed[KEY_LEFT]||click_at(a,i,462,375,80,42))a->recovery_number=fmaxf(-10000,a->recovery_number-1);
        if(i->pressed[KEY_RIGHT]||click_at(a,i,738,375,80,42))a->recovery_number=fminf(10000,a->recovery_number+1);
        int choice=-1;
        if(i->pressed[KEY_R]||click_at(a,i,215,432,200,55))choice=SPELL_RETRY;
        else if(i->pressed[KEY_S]||click_at(a,i,432,432,200,55))choice=SPELL_SKIP;
        else if(a->spell_recovery.expression&&(i->pressed[KEY_U]||click_at(a,i,649,432,200,55)))choice=SPELL_SUBSTITUTE_NUMBER;
        else if(a->spell_recovery.expression&&(i->pressed[KEY_B]||click_at(a,i,866,432,200,55)))choice=SPELL_SUBSTITUTE_SELF;
        if(choice>=0&&spell_recovery_choose(&a->spell_recovery,(SpellRestart)choice,a->recovery_number))
            cast_execute(a,a->recovery_school,a->recovery_source);
        return;
    }
    snprintf(g->hero.drafts[a->editor_school], GAME_SPELL_SOURCE, "%s", a->source);
    bool accept = i->pressed[KEY_ENTER];
    int row = a->selection;
    if (i->quit) {
        a->quit = true;
        return;
    }
    if (i->pressed[KEY_F3] && a->screen != GRIMOIRE && a->screen != SPELL_ARCHIVE &&
        (!source_world_controls(a)||g->mode==SANDBOX||i->down[KEY_CTRL]))
        a->debug = !a->debug;
    a->cast_motion = fmaxf(0, a->cast_motion - dt * 1.6f);
    if(a->screen==GRIMOIRE||a->cast_pending||a->cast_motion>0)a->apparatus_clock+=dt;
    a->camera_shake = fmaxf(0, a->camera_shake - dt * 3.f);
    if (a->screen == GRIMOIRE)
        camera_step(&a->camera,g,dt,true,false,true);
    if (a->screen == PLAY || a->screen == GRIMOIRE) {
        a->cast_recovery = magic_cooldown_remaining(g);
        if (a->cast_pending) {
            a->cast_wait -= dt;
            if (a->cast_wait <= 0) {
                a->cast_pending = false;
                cast_execute(a, a->queued_school, a->queued_source);
            }
        }
    }
    if(a->recovering_spell)return;
    a->fps = a->fps > 0 ? a->fps * .94f + .06f / fmaxf(.001f, dt) : 1 / fmaxf(.001f, dt);
    if (a->screen == TITLE) {
        if (choose_row(a, i, 7, 70, 242, 470, 48, &row))
            title_action(a, row);
        return;
    }
    if (a->screen == EXTRAS) {
        if (i->pressed[KEY_ESC]) {
            screen(a, a->menu_back);
            return;
        }
        if (choose_row(a, i, 10, 70, 260, 470, 35, &row)) {
            if (row == 0) {
                a->mode = ARENA;
                screen(a, TRIAL_SELECT);
            } else if (row == 1) {
                a->mode = WAVES;
                a->trial_choice = 4;
                screen(a, TRIAL_LOADOUT);
            } else if (row == 2) {
                a->mode = SANDBOX;
                screen(a, SEED_SELECT);
            } else if (row == 3) {
                a->workshop_model = 0;
                workshop_reset(&a->workshop);
                screen(a, MODEL_WORKSHOP);
            } else if (row == 4)
                screen(a, MODS);
            else if (row == 5) {
                keep_side_session(a);
                app_start(a, STORY, TANUKI, a->chosen_seed);
                a->intro_time = 0;
                screen(a, INTRO_CINEMATIC);
            } else if (row == 6 || row == 7 || row == 8) {
                a->launch_story_kind = (uint8_t)(row - 5);
                a->mode = STORY;
                screen(a, CHARACTER_SELECT);
            } else
                screen(a, a->menu_back);
        }
        return;
    }
    if (a->screen == INTRO_CINEMATIC) {
        a->intro_time = intro_advance(a->intro_time, dt, accept, i->pressed[KEY_ESC]);
        if (a->intro_time >= INTRO_DURATION) {
            intro_finish(g);
            camera_opening(&a->camera,&g->hero);
            a->camera.focus=intro_handoff(g).target;
            screen(a, PLAY);
        }
        return;
    }
    if (a->screen == TRAINING_MENU) {
        if (i->pressed[KEY_ESC]) {
            screen(a, a->menu_back);
            return;
        }
        if (choose_row(a, i, 3, 450, 240, 380, 78, &row)) {
            if (row == 0) {
                a->mode = TRAINING;
                screen(a, LESSON_SELECT);
            } else if (row == 1) {
                a->mode = ARENA;
                screen(a, RIVAL_SELECT);
            } else
                screen(a, a->menu_back);
        }
        return;
    }
    if (a->screen == MOD_LESSON_SELECT) {
        unsigned total=mod_lesson_count(&a->mods->lessons,mod_active_mask(a->mods)),offset=(unsigned)a->mod_lesson_page*8;
        unsigned rows=total>offset?total-offset:0;if(rows>8)rows=8;
        if(i->pressed[KEY_ESC]||click_at(a,i,822,610,150,42)){screen(a,LESSON_SELECT);return;}
        if((i->pressed[KEY_LEFT]||click_at(a,i,305,610,150,42))&&a->mod_lesson_page>0){a->mod_lesson_page--;a->selection=0;return;}
        if((i->pressed[KEY_RIGHT]||click_at(a,i,465,610,150,42))&&offset+8<total){a->mod_lesson_page++;a->selection=0;return;}
        if(rows&&choose_row(a,i,(int)rows,305,140,670,54,&row)){
            const ModLesson*lesson=mod_lesson_at(&a->mods->lessons,mod_active_mask(a->mods),offset+(unsigned)row);
            if(lesson){snprintf(a->selected_mod_lesson,sizeof a->selected_mod_lesson,"%s",lesson->id);a->training_sequence=false;a->training_lesson=0;screen(a,CHARACTER_SELECT);}
        }return;
    }
    if (a->screen == LESSON_SELECT) {
        if(mod_lesson_count(&a->mods->lessons,mod_active_mask(a->mods))&&(i->pressed[KEY_TAB]||click_at(a,i,789,53,235,44))){a->mod_lesson_page=0;screen(a,MOD_LESSON_SELECT);return;}
        if (i->pressed[KEY_ESC]) {
            screen(a, TRAINING_MENU);
            return;
        }
        if (choose_row(a, i, TRAINING_LESSON_COUNT + 2, 305, 115, 670, 46, &row)) {
            if (row == TRAINING_LESSON_COUNT + 1)
                screen(a, TRAINING_MENU);
            else {
                a->selected_mod_lesson[0]=0;
                a->training_sequence = row == 0;
                a->training_lesson = row == 0 ? 0 : row - 1;
                screen(a, CHARACTER_SELECT);
            }
        }
        return;
    }
    if (a->screen == RIVAL_SELECT) {
        if (i->pressed[KEY_ESC]) {
            screen(a, TRAINING_MENU);
            return;
        }
        if (choose_row(a, i, 5, 260, 170, 760, 90, &row)) {
            if (row == 4) {
                screen(a, TRAINING_MENU);
                return;
            }
            TrialScorebook scores = {0};
            trial_scorebook_load(&scores, "tanuki-trials.dat");
            TrialKind rival = (TrialKind)(TRIAL_GAMA + row);
            if (trial_rival_unlocked(&scores, rival)) {
                a->trial_choice = rival;
                a->trial_preset = 0;
                screen(a, CHARACTER_SELECT);
            } else
                snprintf(a->status, sizeof a->status, "Win against the other three rivals first.");
        }
        return;
    }
    if (a->screen == TRIAL_SELECT) {
        if (i->pressed[KEY_ESC]) {
            screen(a, EXTRAS);
            return;
        }
        if (choose_row(a, i, 5, 230, 175, 820, 88, &row)) {
            if (row == 4)
                screen(a, EXTRAS);
            else {
                a->trial_choice = row;
                screen(a, TRIAL_LOADOUT);
            }
        }
        return;
    }
    if (a->screen == TRIAL_LOADOUT) {
        if (i->pressed[KEY_ESC]) {
            screen(a, EXTRAS);
            return;
        }
        if (choose_row(a, i, 6, 355, 165, 570, 67, &row)) {
            if (row == 5)
                screen(a, EXTRAS);
            else {
                a->trial_preset = row;
                screen(a, CHARACTER_SELECT);
            }
        }
        return;
    }
    if (a->screen == SAVE_SLOTS || a->screen == LOAD_SLOTS) {
        bool save = a->screen == SAVE_SLOTS;
        if (i->pressed[KEY_ESC]) {
            screen(a, save ? PAUSE : TITLE);
            return;
        }
        if (choose_row(a, i, 5, 330, 170, 620, 82, &row)) {
            if (row == 4)
                screen(a, save ? PAUSE : TITLE);
            else if (save) {
                char path[320];
                slot_path(a, row, path);
                game_notice(g, game_save(g, path) ? "World saved." : "Save failed.");
                screen(a, PAUSE);
            } else
                load_slot(a, row);
        }
        return;
    }
    if (a->screen == SEED_SELECT) {
        if (i->pressed[KEY_ESC]) {
            screen(a, a->mode == SANDBOX ? EXTRAS : TITLE);
            return;
        }
        if (i->pressed[KEY_BACKSPACE]) {
            size_t n = strlen(a->seed_text);
            if (n)
                a->seed_text[n - 1] = 0;
        }
        for (const char *p = i->text; *p; p++)
            if (isdigit((unsigned char)*p) && strlen(a->seed_text) < 8) {
                size_t n = strlen(a->seed_text);
                a->seed_text[n] = *p;
                a->seed_text[n + 1] = 0;
            }
        if (click_at(a, i, 520, 300, 240, 45)) {
            snprintf(a->seed_text, 9, "%08u",
                     leaf_hash((uint32_t)time(NULL) + a->frame) % 100000000u);
        }
        if (click_at(a, i, 520, 245, 240, 43))
            a->seed_text[0] = 0;
        if (click_at(a, i, 520, 355, 240, 45) || accept) {
            uint32_t seed;
            if (leaf_parse_seed(a->seed_text, &seed)) {
                a->chosen_seed = seed;
                screen(a, CHARACTER_SELECT);
            } else
                snprintf(a->status, sizeof a->status, "Enter 1 to 8 digits.");
        }
        if (a->mobile) {
            for (int k = 0; k < 10; k++)
                if (click_at(a, i, 425 + (k % 5) * 88, 432 + (k / 5) * 45, 80, 40) &&
                    strlen(a->seed_text) < 8) {
                    size_t n = strlen(a->seed_text);
                    a->seed_text[n] = '0' + k;
                    a->seed_text[n + 1] = 0;
                }
            if (click_at(a, i, 520, 532, 240, 40)) {
                size_t n = strlen(a->seed_text);
                if (n)
                    a->seed_text[n - 1] = 0;
            }
        }
        return;
    }
    if (a->screen == CHARACTER_SELECT) {
        if(a->mode==STORY)for(int k=0;k<3;k++)if(click_at(a,i,48+134*k,216,130,38)||i->pressed[KEY_1+k])a->launch_difficulty=(uint8_t)k;
        if (i->pressed[KEY_ESC]) {
            a->launch_story_kind = 0;
            screen(a, a->menu_back);
            return;
        }
        if (i->pressed[KEY_LEFT] || i->pressed[KEY_RIGHT] || i->pressed[KEY_UP] ||
            i->pressed[KEY_DOWN])
            a->selection = 1 - a->selection;
        if (click_at(a, i, 48, 260, 400, 58) || click_at(a, i, 565, 160, 330, 390))
            a->selection = 0;
        if (click_at(a, i, 48, 321, 400, 58) || click_at(a, i, 895, 160, 340, 390))
            a->selection = 1;
        if (click_at(a, i, 48, 443, 400, 48)) {
            screen(a, a->menu_back);
            return;
        }
        if (accept || click_at(a, i, 48, 382, 400, 58)) {
            keep_side_session(a);
            uint8_t optional = a->launch_story_kind;
            a->launch_story_kind = 0;
            app_start(a, a->mode, a->selection ? SERPENT : TANUKI,
                      a->mode == STORY || a->mode == SANDBOX ? a->chosen_seed : 0);
            if (optional == 1)
                pilgrimage_start(g, &g->pilgrimage);
            if (optional == 2)
                lantern_accord_start(g, &g->pilgrimage);
            if (optional == 3)
                witness_start(g, &g->pilgrimage);
            if(optional)g->conquest=(ConquestState){0};
            if(a->mode==STORY&&optional!=3){a->story_card_kind=optional;a->story_card_page=0;screen(a,STORY_CARD);}
            if (a->mode == ARENA || a->mode == WAVES) {
                trial_start(g, (TrialKind)a->trial_choice, (TrialDifficulty)a->settings.difficulty,
                            a->trial_preset);
                camera_reset_game(&a->camera,g);
                if(trial_is_duel(g))trial_duel_book(g,a->side?&a->side->game.hero:NULL);
                for(int j=0;j<5;j++)if(g->hero.spell_slots[j][0]){
                    a->editor_school=g->hero.spell_slot_school[j];g->hero.school=a->editor_school;
                    snprintf(a->source,sizeof a->source,"%s",g->hero.spell_slots[j]);
                    a->caret=strlen(a->source);break;
                }
            }
        }
        return;
    }
    if(a->screen==STORY_CARD){
        if(a->story_card_kind==2)a->camera.yaw+=.17f*dt;
        if(i->pressed[KEY_ESC]||accept||i->click||i->interact){
            if(i->pressed[KEY_ESC]||(++a->story_card_page,!opening_card_page(a))){screen(a,PLAY);if(g->mode==STORY)game_save(g,a->save_path);}
        }return;
    }
    if(a->screen==CAMPAIGN_COMPLETE){
        if(i->pressed[KEY_ESC]){screen(a,PLAY);return;}
        if(choose_row(a,i,2,350,355,580,75,&row)){
            if(row==0)screen(a,PLAY);
            else screen(a,TITLE);
        }return;
    }
    if (a->screen == PLAY) {
        if((g->mode==STORY||g->mode==SANDBOX)&&(g->mod_story.active||mod_story_poll(&a->mods->stories,mod_active_mask(a->mods),g,&g->mod_story))){a->dialogue_reveal=a->dialogue_pause=0;screen(a,MOD_STORY);return;}
        if(pilgrimage_dialogue(&g->pilgrimage)){a->dialogue_reveal=a->dialogue_pause=0;screen(a,PILGRIMAGE_DIALOGUE);return;}
        if (witness_choice_pending(&g->pilgrimage)) {
            screen(a, WITNESS_CHOICE);
            return;
        }
        if (g->mode == TRAINING && a->training.finished && (accept||(a->mobile&&i->interact))) {
            if(a->training.custom){if(!restore_side_session(a))screen(a,MOD_LESSON_SELECT);return;}
            if (a->training.lesson + 1 < TRAINING_LESSON_COUNT)
                training_start(&a->training, g, a->training.lesson + 1, false);
            else if (!restore_side_session(a))
                screen(a, TRAINING_MENU);
            return;
        }
        if (trial_finished(g) && (i->pressed[KEY_ENTER] || i->pressed[KEY_R] || (a->mobile&&i->attack))) {
            Hero previous=g->hero;
            trial_start(g, (TrialKind)g->trial.kind, (TrialDifficulty)g->trial.difficulty,
                        g->trial.preset);
            camera_reset_game(&a->camera,g);
            if(trial_is_duel(g))trial_duel_book(g,&previous);
            a->cast_pending=false;a->cast_recovery=0;
            return;
        }
        if(trial_active(g)&&!trial_can_act(g)){
            if(i->pressed[KEY_ESC])screen(a,PAUSE);
            else if(!trial_finished(g)){a->cast_pending=false;game_step(g,(MoveInput){0},dt);}
            return;
        }
        int display = hud_layout(a);
        if (i->click && a->settings.hud_detail != 2) {
            if (display == 1) {
                for (int k=0;k<9;++k) if (click_at(a,i,hud_links[k].x,671,hud_links[k].w,33)) {
                    switch(k) {
                    case 0: screen(a,GRIMOIRE); break;
                    case 8: a->archive_page=a->compendium_page=0;screen(a,SPELL_ARCHIVE);break;
                    case 1: a->journal_tab=0; screen(a,JOURNAL); break;
                    case 2: screen(a,MAP); break;
                    case 3: a->menu_back=PLAY; screen(a,CONTROLS); break;
                    case 4: screen(a,PAUSE); break;
                    case 5: gear_use(g,false); break;
                    case 6: gear_use(g,true); break;
                    case 7: screen(a,INVENTORY); break;
                    }
                    return;
                }
            }
            if (display != 1 && click_at(a, i, 1061, 609, 203, 32)) {
                if(trial_active(g)&&i->mx*1280.f/fmaxf(1,a->renderer.width)<1160)screen(a,GRIMOIRE);
                else {a->archive_page=a->compendium_page=0;screen(a,SPELL_ARCHIVE);}
                return;
            }
            if (display != 1 && click_at(a, i, 1061, 642, 203, 33)) {
                screen(a, PAUSE);
                return;
            }
            if (display != 1 && !trial_is_duel(g) && click_at(a, i, 16, 609, 198, 31)) {
                gear_use(g, false);
                return;
            }
            if (display != 1 && !trial_is_duel(g) && click_at(a, i, 16, 642, 198, 33)) {
                gear_use(g, true);
                return;
            }
            for (int k=0;k<5&&hud_show_slots(a,display);k++) {
                float x = display == 1 ? 16 + k * 160 : 232 + k * 165;
                if (click_at(a, i, x, display==1?630:609, display==1?154:157, display==1?33:66)) {
                    School school;
                    const char *program = hud_slot_source(a, k, &school);
                    if (program && *program) {
                        a->editor_school = school;
                        g->hero.school = school;
                        snprintf(a->source, sizeof a->source, "%s", program);
                        a->caret = strlen(a->source);
                        a->book_cast_selected = true;
                        cast(a);
                    } else
                        game_notice(g, "Unwritten spell slot.");
                    return;
                }
            }
        }
        if (i->pressed[KEY_ESC] || (display == 1 && click_at(a, i, 1225, 21, 35, 30))) {
            screen(a, PAUSE);
            return;
        }
        if(i->pressed[KEY_K]) { a->archive_page=a->compendium_page=0; screen(a,SPELL_ARCHIVE); return; }
        bool source_keys=source_world_controls(a);
        if(source_keys){
            if(i->pressed[KEY_E]){screen(a,GRIMOIRE);return;}
            if(i->pressed[KEY_F9]&&!i->down[KEY_CTRL]){a->menu_back=PLAY;screen(a,CONTROLS);return;}
            const Key keys[]={KEY_F1,KEY_F2,KEY_F3,KEY_F4,KEY_F5};
            for(int slot=0;slot<5;slot++)if(i->pressed[keys[slot]]&&!i->down[KEY_CTRL]&&!i->down[KEY_SHIFT]&&
                !(g->mode==SANDBOX&&(slot==2))) {
                School school;const char *program=hud_slot_source(a,slot,&school);
                if(program&&*program){app_editor_paste(a,school,program);a->book_cast_selected=true;screen(a,GRIMOIRE);}
                else game_notice(g,"Unwritten spell slot. Shift+F1-F5 binds a page in the workbench.");
                return;
            }
        }
        if ((i->pressed[KEY_F1] && (a->mobile||!i->down[KEY_SHIFT]))||(trial_active(g)&&i->pressed[KEY_E])) {
            screen(a, GRIMOIRE);
            return;
        }
        if (i->pressed[KEY_M] ||
            (display == 1 && a->settings.minimap && click_at(a,i,COMPACT_MAP_X,COMPACT_MAP_Y,COMPACT_MAP_W,COMPACT_MAP_H))) {
            screen(a, MAP);
            return;
        }
        if (i->pressed[KEY_P]) {
            photo_begin(&a->photo,&a->camera);
            screen(a, PHOTO);
            return;
        }
        if (i->pressed[KEY_J]) {
            screen(a, JOURNAL);
            if(g->terrain->reference_grid){a->journal_tab=JOURNAL_QUESTS;a->selection=journal_current_objective(g);if(a->selection<0)a->selection=0;}
            return;
        }
        if (i->pressed[KEY_I]) {
            screen(a, INVENTORY);
            return;
        }
        if (i->pressed[KEY_F8]) {
            screen(a, LEDGER);
            return;
        }
        if (g->mode == SANDBOX && i->pressed[KEY_F6]) {
            if (g->creative_flight)
                creative_teleport(g, g->hero.body.pos);
            else {
                g->creative_flight = true;
                game_notice(g, "Flight: Space up, Ctrl down.");
            }
        }
        if (g->mode == SANDBOX && i->pressed[KEY_F7]) {
            if (i->down[KEY_SHIFT]) {
                for (int k = 0; k < 6; k++)
                    game_economy(g);
            } else {
                screen(a, CREATIVE_TOOLS);
                return;
            }
        }
        if (i->pressed[KEY_B]||i->pressed[KEY_F10])
            a->settings.minimap_range = (a->settings.minimap_range + 1) % 3;
        if (i->pressed[KEY_BACKSPACE] && rewind_apply(&a->rewind, g))
            a->training_events |= TRAIN_REWIND;
        if (i->pressed[KEY_H]) {
            a->training_events |= TRAIN_HINT;
            JournalEntry objective;int quest=journal_current_objective(g);
            if(quest>=0&&journal_entry(g,a->mods,JOURNAL_QUESTS,quest,&objective)){char line[560];snprintf(line,sizeof line,"Cho: %s",objective.detail);game_notice_for(g,line,9);}
            else game_notice(g, g->pilgrimage.enabled ? pilgrimage_hint(&g->pilgrimage)
                           : g->mode == SANDBOX  ? "Cho: F3 debug, F6 fly, F7 tools."
                                                 : hud_living_world(g,a->classic_visual_reference)?"Cho: This is your life. Explore, trade, study glyphs, visit a temple or choose how to face the border wars.":training_cho_hint(g,a->cho_asks));
        }
        if (i->pressed[KEY_Z])
            gear_use(g, true);
        if (i->pressed[KEY_X]||(source_keys&&i->pressed[KEY_Q]&&!i->down[KEY_CTRL]))
            gear_use(g, false);
        if (i->pressed[KEY_TAB])
            switch_school(a);
        if ((i->pressed[KEY_Q]&&(!source_keys||i->down[KEY_CTRL]))||i->cast)
            cast(a);
        if(source_keys&&(i->pressed[KEY_G]||i->pressed[KEY_R]||i->pressed[KEY_T])){
            a->book_cast_selected=false;
            cast_program(a,MANDALA,i->pressed[KEY_G]?"inscribe Tidewalk\nwalk tidewalk":i->pressed[KEY_R]?"inscribe Windstep\nwalk windstep":"inscribe Seekpath\nwalk seekpath");
        }
        if (i->pressed[KEY_F5] && g->mode == STORY && !a->side&&(!source_keys||i->down[KEY_CTRL]))
            game_notice(g, game_save(g, a->save_path) ? "World saved." : "Save failed.");
        if (i->pressed[KEY_F9] && g->mode == STORY && !a->side&&(!source_keys||i->down[KEY_CTRL]))
            load_slot(a, 0);
        for (int n = 0; n < 6; n++)
            if (i->pressed[KEY_1 + n]) {
                if (n < 5 && g->hero.spell_slots[n][0] && (a->mobile||!i->down[KEY_SHIFT])) {
                    a->editor_school = (School)g->hero.spell_slot_school[n];
                    g->hero.school = a->editor_school;
                    snprintf(a->source, sizeof a->source, "%s", g->hero.spell_slots[n]);
                    a->caret = strlen(a->source);
                    a->book_cast_selected = true;
                    a->training_events |= TRAIN_SLOT;
                    if(trial_active(g)||source_keys||a->mobile){cast(a);continue;}
                } else if((source_keys||a->mobile)&&n<5&&(a->mobile||!i->down[KEY_SHIFT])){game_notice(g,"Unwritten spell slot.");continue;}
                else set_recipe(a,n);
                game_notice(g,"Prepared recipe selected.");
            }
        if(source_keys&&i->pressed[KEY_Y]&&gear_forage(g)){if(g->mode==STORY)game_save(g,a->save_path);return;}
        if ((!source_keys&&i->pressed[KEY_E]) || accept || i->interact) {
            if (room_door_interact(g)||game_room_stairs(g))
                return;
            if(g->terrain->reference_grid&&dungeon_near(g->hero.body.pos,0)>=0&&dungeon_interact(g)){
                if(g->mode==STORY)game_save(g,a->save_path);
                return;
            }
            BuildingKind service_role;
            const Building *service=room_service_at(g,&service_role);
            if(service){
                a->visiting_town=service->town;
                switch(service_role){
                case SHOP:a->market_buy=true;screen(a,MARKET);break;
                case WORKSHOP:screen(a,!g->terrain->reference_grid&&town_defs[service->town].human?ARTIFACT_MENU:CRAFT);break;
                case HALL:screen(a,LEDGER);break;
                case STOREHOUSE:{
                    char note[128];snprintf(note,sizeof note,"%s stores: %d food, %d tools.",town_defs[service->town].name,
                            g->towns[service->town].food,g->towns[service->town].tools);game_notice(g,note);break;}
                default:g->hero.hp=fminf(100,g->hero.hp+2);g->hero.ink=fminf(g->hero.max_ink,g->hero.ink+1);
                    g->time+=10;game_notice(g,"Rested a little.");break;
                }
                return;
            }
            if (witness_discover(g, &g->pilgrimage) ||
                (g->pilgrimage.enabled && pilgrimage_interact(g, &g->pilgrimage))) {
                if(g->terrain->reference_grid)game_save(g,a->save_path);
                if(witness_choice_pending(&g->pilgrimage)){screen(a,WITNESS_CHOICE);return;}
                if (pilgrimage_dialogue(&g->pilgrimage)) {
                    a->dialogue_reveal = 0;
                    a->dialogue_pause = 0;
                    screen(a, PILGRIMAGE_DIALOGUE);
                }
                return;
            }
            if (g->mode == TRAINING) {
                int npc = training_npc(&a->training, g);
                if (npc >= 0 && xzdist(g->hero.body.pos, g->creatures[npc].body.pos) < 4) {
                    a->training_talk = true;
                    a->talking_to = npc;
                    a->dialogue_reveal = 0;
                    a->dialogue_pause = 0;
                    snprintf(a->dialogue, sizeof a->dialogue,
                             "Bunbuku: Welcome, young wanderer. Each glyph is a little sentence. "
                             "Try it, and the grove will show you what changed.");
                    screen(a, DIALOGUE);
                    return;
                }
            }
            if(mod_story_begin_near(&a->mods->stories,mod_active_mask(a->mods),g,&g->mod_story,3.5f)){a->dialogue_reveal=a->dialogue_pause=0;screen(a,MOD_STORY);return;}
            const ModDialogue *md = mod_find_dialogue(a->mods, g, 3.5f);
            if (md) {
                a->mod_dialogue = md;
                a->dialogue_reveal = 0;
                a->dialogue_pause = 0;
                screen(a, MOD_DIALOGUE);
                return;
            }
            if (mod_find_offer(a->mods, g, 3.5f, 0)) {
                mod_shop_open(a);
                return;
            }
            int folk = named_folk_near(g);
            if (folk >= 0) {
                a->source_talk=(SourceFolkTalk){0};
                source_folk_begin(g,folk,&a->source_talk);
                a->folk_dialogue = folk;
                a->folk_line = 0;
                a->dialogue_reveal = 0;
                a->dialogue_pause = 0;
                screen(a, FOLK_DIALOGUE);
                return;
            }
            if(g->terrain->reference_grid&&gear_forage(g)){if(g->mode==STORY)game_save(g,a->save_path);return;}
            if(resources_interact(g))return;
            int displaced=refugee_near(g,4.2f);
            if(displaced>=0){refugee_aid(g,displaced);return;}
            int wagon=caravan_near(g,4.2f);
            if(wagon>=0){if(!caravan_interact(g,wagon)){a->visiting_town=g->caravans[wagon].from;a->market_buy=true;screen(a,MARKET);}return;}
            int archive=chronicle_near(g,3.6f);
            if(archive>=0){a->journal_tab=JOURNAL_HISTORY;a->history_filter=archive+2;screen(a,JOURNAL);return;}
            int fortress=conquest_near(g,5.2f);
            if(fortress>=0){a->visiting_fortress=fortress;screen(a,FORTRESS_MENU);return;}
            int front = community_near_front(g, 6);
            if (front >= 0) {
                a->visiting_front = front;
                screen(a, FRONT_MENU);
                return;
            }
            int page = landmarks_collect(g,g->terrain->reference_grid?1.7f:3.2f);
            if (page >= 0) {
                a->lore_selection = page;
                screen(a, LORE_VIEW);
                return;
            }
            int heritage = heritage_near(g, 3.2f);
            if (heritage >= 0) {
                heritage_interact(g, heritage);
                return;
            }
            const ModLore *lore = mod_find_lore(a->mods, g, 3);
            if (lore) {
                a->mod_lore = lore;
                screen(a, MOD_LORE);
                return;
            }
            int station = railway_near_station(g, 6);
            if (station >= 0) {
                a->rail_from = station;
                screen(a, RAIL_MENU);
                return;
            }
            int artifact=community_near_artifact(g,3.4f);
            if(artifact>=0){a->visiting_town=artifact;screen(a,ARTIFACT_MENU);return;}
            int who = community_nearest_resident(g, 3.5f),
                shop = community_near_building(g, SHOP, 3.4f),
                shrine = community_near_building(g, SHRINE, 4.3f),
                workshop = community_near_building(g, WORKSHOP, 3.4f);
            if (who >= 0) {
                a->training_talk = false;
                a->talking_to = who;
                a->resident_social_phase=0;a->resident_intro_page=0;
                a->resident_intro_count=g->terrain->reference_grid?resident_source_intro(g,who,a->resident_intro,16):0;
                a->resident_shop_open=g->terrain->reference_grid&&resident_source_shop(g,who);
                a->dialogue_reveal = 0;
                a->dialogue_pause = 0;
                snprintf(a->dialogue, sizeof a->dialogue, "%s, the %s, looks at you.",
                         resident_name(&g->creatures[who]), resident_job(&g->creatures[who]));
                if(a->resident_intro_count)snprintf(a->dialogue,sizeof a->dialogue,"%s",a->resident_intro[0]);
                screen(a, DIALOGUE);
                return;
            }
            if (shop >= 0) {
                a->visiting_town = shop;
                a->market_buy = true;
                g->notice_time=0;
                screen(a, MARKET);
                return;
            }
            if (shrine >= 0) {
                a->visiting_town = shrine;
                screen(a, FAITH);
                return;
            }
            if (workshop >= 0) {
                a->visiting_town = workshop;
                screen(a, !g->terrain->reference_grid&&town_defs[workshop].human ? ARTIFACT_MENU : CRAFT);
                return;
            }
        }
        float look_turn=(i->down[KEY_LEFT]-i->down[KEY_RIGHT])*1.8f*dt -
                        i->touch_turn*dt - i->mouse_dx*.0042f;
        float look_tilt=(i->down[KEY_DOWN]-i->down[KEY_UP])*dt+i->mouse_dy*.0035f;
        MoveInput m = {.forward = i->down[KEY_W] - i->down[KEY_S] + i->touch_y,
                       .strafe = i->down[KEY_D] - i->down[KEY_A] + i->touch_x,
                       .turn = camera_look(&a->camera,g->hero.yaw,look_turn,look_tilt,dt),
                       .vertical = (i->down[KEY_SPACE] ? 1.f : 0) - (i->down[KEY_CTRL] ? 1.f : 0),
                       .sprint = i->down[KEY_SHIFT],
                       .dodge = i->pressed[KEY_CTRL] || i->pressed[KEY_C] || i->dodge,
                       .jump = i->pressed[KEY_SPACE],
                       .attack = i->attack || i->pressed[KEY_F],
                       .drum = (!source_keys&&i->pressed[KEY_G]) || i->pressed[KEY_U] || i->pressed[KEY_V],
                       .interact = (!source_keys&&i->pressed[KEY_E]) || accept || i->interact};
        /* A temporary avoidance orbit changes the screen's forward vector,
           not the player's spell aim. Walking still follows the visible view. */
        if(!m.attack&&!a->cast_pending&&fabsf(a->camera.shoulder)>.001f){
            Vec3 v=rotate_y(V3(-m.strafe,0,m.forward),a->camera.shoulder);
            m.strafe=-v.x;m.forward=v.z;
        }
        if (a->cast_pending) {
            m.forward = m.strafe = 0;
            m.attack = m.drum = false;
        }
        float old_hp = g->hero.hp;
        uint32_t old_falls = g->deeds.falls;
        bool was_grounded=g->hero.body.grounded;
        float fall=g->hero.body.velocity.y;
        uint8_t old_ruin[3];memcpy(old_ruin,g->ruin_state,sizeof old_ruin);
        uint8_t old_travel=g->hero.travel_found;
        if(a->recovering_spell)return;
        game_step(g, m, dt);
        if(g->terrain->reference_grid&&g->mode==STORY){
            if(old_travel!=g->hero.travel_found)game_save(g,a->save_path);
            for(int j=0;j<3;j++){
                unsigned old=old_ruin[j],now=g->ruin_state[j];
                if(((old^now)&0x80u)||((old&7u)!=(now&7u)&&((now&7u)==RUIN_READY||(now&7u)==RUIN_DONE))){
                    game_save(g,a->save_path);break;
                }
            }
        }
        if (g->pilgrimage.enabled && g->deeds.falls > old_falls)
            pilgrimage_retry(g, &g->pilgrimage);
        if (g->hero.hp < old_hp - .1f)
            a->camera_shake = a->settings.reduced_flashes ? .2f : .85f;
        if (g->pilgrimage.enabled){
            unsigned prior_stage=g->pilgrimage.stage,prior_page=g->pilgrimage.page;
            pilgrimage_tick(g, &g->pilgrimage);
            if(g->terrain->reference_grid){
                if(prior_stage!=g->pilgrimage.stage || prior_page!=g->pilgrimage.page)game_save(g,a->save_path);
                if(pilgrimage_dialogue(&g->pilgrimage)){a->dialogue_reveal=0;a->dialogue_pause=0;screen(a,PILGRIMAGE_DIALOGUE);return;}
            }
        }
        mod_step(a->mods, g);
        camera_step(&a->camera,g,dt,a->cast_pending||a->cast_motion>.24f,
                    !was_grounded&&g->hero.body.grounded&&fall<-3.0f,
                    m.attack||m.dodge||a->cast_pending||a->cast_motion>.1f||drum_busy(g)||
                    g->hero.dodge>.03f||g->hero.attack_cd>.1f);
        deeds_refresh(g);
        return;
    }
    if (a->screen == MAP) {
        if (i->pressed[KEY_ESC] || i->pressed[KEY_M] || click_at(a, i, 997, 624, 156, 41)) {
            screen(a, PLAY);
            return;
        }
        Waystone stones[1 + SHRINE_COUNT + TOWN_COUNT];
        int count = atlas_waystones(g, stones);
        a->selection = (int)clampf(a->selection, 0, count - 1);
        if (i->pressed[KEY_UP])
            a->selection = (a->selection + count - 1) % count;
        if (i->pressed[KEY_DOWN])
            a->selection = (a->selection + 1) % count;
        int start = atlas_row_start(a->selection, count);
        for (int k = start; k < count && k < start + ATLAS_ROWS; ++k)
            if (click_at(a, i, 657, 193 + (k - start) * 33, 484, 29))
                a->selection = k;
        if (g->mode == SANDBOX && click_at(a, i, ATLAS_X, ATLAS_Y, ATLAS_SPAN, ATLAS_SPAN)) {
            const float x = i->mx * 1280.f / fmaxf(1, a->renderer.width);
            const float y = i->my * 720.f / fmaxf(1, a->renderer.height);
            Vec3 p = V3(((x - ATLAS_X) / ATLAS_SPAN - .5f) * TERRAIN_SIZE, 0,
                        (.5f - (y - ATLAS_Y) / ATLAS_SPAN) * TERRAIN_SIZE);
            if (creative_teleport(g, p))
                screen(a, PLAY);
            return;
        }
        if (accept || click_at(a, i, 657, 540, 484, 34)) {
            if(g->terrain->reference_grid){
                if(landmarks_waystone_travel(g,a->selection))screen(a,PLAY);
                return;
            }
            if (g->mode == STORY && game_nearest_foe(g, 16)) {
                game_notice(g, "You cannot use a waystone while foes are nearby.");
                return;
            }
            if (g->mode != STORY && g->mode != SANDBOX) {
                game_notice(g, "Waystones are unavailable in this mode.");
                return;
            }
            Vec3 p = stones[a->selection].pos;
            p.y = terrain_height(&a->terrain, p.x, p.z);
            if (p.y >= WATER_LEVEL - .1f) {
                g->hero.body.pos = p;
                g->hero.body.velocity = V3(0, 0, 0);
                g->hero.body.grounded = true;
                screen(a, PLAY);
            }
        }
        return;
    }
    if (a->screen == RAIL_MENU) {
        if (i->pressed[KEY_ESC] || click_at(a, i, 900, 565, 200, 50)) {
            screen(a, PLAY);
            return;
        }
        for (int k=0,row=0;k<3;k++){
            if(g->terrain->reference_grid&&k==a->rail_from)continue;
            if(click_at(a,i,300,220+row*80,680,60)||i->pressed[KEY_1+row]){
                if(railway_ride(g,a->rail_from,k)){camera_reset_game(&a->camera,g);screen(a,PLAY);}
                return;
            }
            row++;
        }
        return;
    }
    if (a->screen == PILGRIMAGE_DIALOGUE) {
        const char *line = pilgrimage_dialogue(&g->pilgrimage);
        if (!line) {
            screen(a, PLAY);
            return;
        }
        dialogue_progress(a, line, dt);
        if(g->pilgrimage.accord&&pilgrimage_dialogue_is_story(&g->pilgrimage))a->camera.yaw+=.17f*dt;
        if (i->pressed[KEY_ESC]) {
            pilgrimage_skip_dialogue(g,&g->pilgrimage);
            a->dialogue_reveal=a->dialogue_pause=0;
            if(g->mode==STORY)game_save(g,a->save_path);
            if(witness_choice_pending(&g->pilgrimage))screen(a,WITNESS_CHOICE);
            else if(!pilgrimage_dialogue(&g->pilgrimage))screen(a,story_return_screen(g));
            return;
        }
        if (accept || i->click) {
            if (!pilgrimage_dialogue_is_story(&g->pilgrimage)&&a->dialogue_reveal < dialogue_length(a, line))
                a->dialogue_reveal = (float)dialogue_length(a, line);
            else {
                pilgrimage_interact(g, &g->pilgrimage);
                if(g->terrain->reference_grid)game_save(g,a->save_path);
                a->dialogue_reveal = 0;
                a->dialogue_pause = 0;
                if (witness_choice_pending(&g->pilgrimage))
                    screen(a, WITNESS_CHOICE);
                else if (!pilgrimage_dialogue(&g->pilgrimage))
                    screen(a,story_return_screen(g));
            }
        }
        return;
    }
    if (a->screen == WITNESS_CHOICE) {
        if (choose_row(a, i, 2, 350, 350, 580, 75, &row) &&
            witness_choose(g, &g->pilgrimage, row == 0)) {
            if(g->terrain->reference_grid)game_save(g,a->save_path);
            a->dialogue_reveal = 0;
            a->dialogue_pause = 0;
            screen(a, PILGRIMAGE_DIALOGUE);
        }
        return;
    }
    if (a->screen == LEDGER) {
        if (i->pressed[KEY_ESC] || accept || click_at(a, i, 1015, 630, 165, 50))
            screen(a, PLAY);
        else if (i->pressed[KEY_TAB] || click_at(a, i, 740, 630, 230, 50))
            a->ledger_research = !a->ledger_research;
        else if(!a->ledger_research){
            if(i->pressed[KEY_UP])a->ledger_town=(a->ledger_town+TOWN_COUNT-1)%TOWN_COUNT;
            if(i->pressed[KEY_DOWN])a->ledger_town=(a->ledger_town+1)%TOWN_COUNT;
            for(int k=0;k<TOWN_COUNT;k++)if(click_at(a,i,105,146+k*56,506,50))a->ledger_town=k;
        }
        return;
    }
    if (a->screen == MOD_SHOP) {
        if(a->source_shop_active){
            if(i->pressed[KEY_ESC]||click_at(a,i,930,587,165,40)){a->source_shop_active=false;screen(a,PLAY);return;}
            if(i->pressed[KEY_UP])a->selection=(a->selection+SOURCE_SHOP_COUNT-1)%SOURCE_SHOP_COUNT;
            if(i->pressed[KEY_DOWN])a->selection=(a->selection+1)%SOURCE_SHOP_COUNT;
            row_clicked(a,i,&a->selection,SOURCE_SHOP_COUNT,184,211,542,58);
            if(accept||click_at(a,i,750,509,344,40))source_shop_buy(g,a->selection);
            return;
        }
        if (i->pressed[KEY_ESC] || click_at(a, i, 930, 587, 165, 40)) {
            screen(a, PLAY);
            return;
        }
        if ((i->pressed[KEY_LEFT] || click_at(a, i, 184, 584, 140, 42)) && a->mod_shop_page > 0) {
            a->mod_shop_page--;
            a->selection = 0;
        } else if ((i->pressed[KEY_RIGHT] || click_at(a, i, 335, 584, 140, 42)) &&
                   mod_find_offer(a->mods, g, 3.5f, (a->mod_shop_page + 1) * MOD_SHOP_ROWS)) {
            a->mod_shop_page++;
            a->selection = 0;
        }
        int count = mod_shop_count(a);
        if (count) {
            if (i->pressed[KEY_UP])
                a->selection = (a->selection + count - 1) % count;
            if (i->pressed[KEY_DOWN])
                a->selection = (a->selection + 1) % count;
            row_clicked(a, i, &a->selection, count, 184, 211, 542, 58);
            if (accept || click_at(a, i, 750, 509, 344, 40)) {
                const ModOffer *offer = mod_find_offer(
                    a->mods, g, 3.5f, a->mod_shop_page * MOD_SHOP_ROWS + a->selection);
                if (offer && !mod_buy_offer(a->mods, g, offer)) {
                    if (!mod_offer_remaining(g, offer))
                        game_notice(g, "Sold out.");
                    else if (g->hero.coins < offer->price)
                        game_notice(g, "Not enough mon.");
                    else
                        game_notice(g, "Cannot use this offer right now.");
                }
            }
        }
        return;
    }
    if (a->screen == FOLK_DIALOGUE) {
        const NamedFolk *folk = &named_folk[a->folk_dialogue];
        bool source=a->source_talk.count>0;
        const char *line=source?a->source_talk.lines[a->folk_line].text:folk->lines[a->folk_line];
        dialogue_progress(a,line,dt);
        if (i->pressed[KEY_ESC]) {
            bool shop=source&&source_folk_finish(g,&a->source_talk);
            if(source&&g->mode==STORY)game_save(g,a->save_path);
            a->source_shop_active=shop;screen(a,shop?MOD_SHOP:PLAY);return;
        }
        if (accept || i->click) {
            if (a->dialogue_reveal < dialogue_length(a, line))
                a->dialogue_reveal = (float)dialogue_length(a, line);
            else if (source?a->folk_line+1>=a->source_talk.count:(a->folk_line==3||!folk->lines[a->folk_line+1])){
                bool shop=source&&source_folk_finish(g,&a->source_talk);
                if(source&&g->mode==STORY)game_save(g,a->save_path);
                a->source_shop_active=shop;screen(a,shop?MOD_SHOP:PLAY);
            }else {
                a->folk_line++;
                a->dialogue_reveal = 0;
                a->dialogue_pause = 0;
            }
        }
        return;
    }
    if(a->screen==MOD_STORY){
        ModStoryView v;if(!mod_story_view(&a->mods->stories,mod_active_mask(a->mods),g,&g->mod_story,&v)){mod_story_cancel(&g->mod_story);screen(a,PLAY);return;}
        if(i->pressed[KEY_ESC]||click_at(a,i,490,610,185,44)){
            ModStoryResult result=mod_story_dismiss(&a->mods->stories,mod_active_mask(a->mods),g,&g->mod_story);
            if(result==MOD_STORY_REJECTED)return;if(g->mode==STORY)game_save(g,a->save_path);
            if(result==MOD_STORY_SHOP&&mod_find_offer(a->mods,g,3.5f,0))mod_shop_open(a);else screen(a,PLAY);return;}
        const char*line=mod_text(a,v.text);if(!v.conversation&&!v.nchoices)a->dialogue_reveal=(float)dialogue_length(a,line);else dialogue_progress(a,line,dt);
        if(a->dialogue_reveal<dialogue_length(a,line)){if(accept||i->click)a->dialogue_reveal=(float)dialogue_length(a,line);return;}
        int choice=-1;bool advanced=false;
        if(v.nchoices){if(choose_row(a,i,(int)v.nchoices,265,430,750,43,&row)){choice=row;advanced=true;}}
        else if(accept||(!v.conversation&&i->click)||click_at(a,i,815,610,200,44)){advanced=true;choice=-1;}
        if(advanced){ModStoryResult result=mod_story_advance(&a->mods->stories,mod_active_mask(a->mods),g,&g->mod_story,choice);
            if(result==MOD_STORY_NEXT){a->selection=0;a->dialogue_reveal=a->dialogue_pause=0;}
            else if(result==MOD_STORY_CLOSED||result==MOD_STORY_SHOP){if(g->mode==STORY)game_save(g,a->save_path);if(result==MOD_STORY_SHOP&&mod_find_offer(a->mods,g,3.5f,0))mod_shop_open(a);else screen(a,PLAY);}
        }return;
    }
    if (a->screen == MOD_DIALOGUE) {
        if ((i->pressed[KEY_TAB] || click_at(a, i, 835, 645, 160, 36)) &&
            mod_find_offer(a->mods, g, 3.5f, 0)) {
            mod_shop_open(a);
            return;
        }
        dialogue_progress(a, mod_text(a,a->mod_dialogue->text), dt);
        bool advance = accept || click_at(a, i, 1010, 645, 135, 36);
        if (i->pressed[KEY_ESC] ||
            (advance && a->dialogue_reveal >= dialogue_length(a, mod_text(a,a->mod_dialogue->text))))
            screen(a, PLAY);
        else if (advance || i->click)
            a->dialogue_reveal = (float)dialogue_length(a, mod_text(a,a->mod_dialogue->text));
        return;
    }
    if(a->screen==FORTRESS_MENU){
        if(i->pressed[KEY_ESC]){screen(a,PLAY);return;}
        if(choose_row(a,i,7,350,279,580,45,&row)){
            if(row==6)screen(a,PLAY);
            else {bool changed=conquest_action(g,a->visiting_fortress,(FortAction)row);
                if(changed&&g->mode==STORY)game_save(g,a->save_path);
                if(changed&&(row==FORT_CHANNEL||row==FORT_RESTORE))screen(a,PLAY);}
        }return;
    }
    if (a->screen == FRONT_MENU) {
        if (i->pressed[KEY_ESC]) {
            screen(a, PLAY);
            return;
        }
        int rows=g->terrain->reference_grid?5:4;
        if (choose_row(a, i, rows, 350, 285, 580, 60, &row)) {
            if (row == 0)
                community_front_aid(g, a->visiting_front, false);
            else if (row == 1)
                community_front_aid(g, a->visiting_front, true);
            else if (row == 2)
                community_front_negotiate(g, a->visiting_front);
            else if(row==3&&rows==5){
                g->polity.allegiance=0;game_notice(g,"You chose to remain neutral.");
            }else screen(a, PLAY);
        }
        return;
    }
    if (a->screen == ARTIFACT_MENU) {
        if (i->pressed[KEY_ESC]) {
            screen(a, PLAY);
            return;
        }
        if (choose_row(a, i, 3, 350, 330, 580, 70, &row)) {
            if (row == 0)
                community_artifact_operate(g, a->visiting_town);
            else if (row == 1)
                screen(a, CRAFT);
            else
                screen(a, PLAY);
        }
        return;
    }
    if (a->screen == DIALOGUE) {
        if(a->talking_to<0||a->talking_to>=g->creature_count){screen(a,PLAY);return;}
        Creature *c=&g->creatures[a->talking_to];
        if(g->terrain->reference_grid&&!a->training_talk&&a->resident_intro_count){
            int phase=a->resident_social_phase;
            if(i->pressed[KEY_ESC]){
                if(phase==2){a->resident_social_phase=1;a->selection=0;}
                else {if(g->mode==STORY)game_save(g,a->save_path);screen(a,PLAY);}
                return;
            }
            if(phase==0||phase==3){
                dialogue_progress(a,a->dialogue,dt);
                if(accept||i->click){
                    if(a->dialogue_reveal<dialogue_length(a,a->dialogue)){a->dialogue_reveal=dialogue_length(a,a->dialogue);return;}
                    if(phase==0&&a->resident_intro_page+1<a->resident_intro_count){
                        a->resident_intro_page++;snprintf(a->dialogue,sizeof a->dialogue,"%s",a->resident_intro[a->resident_intro_page]);
                    }else{
                        if(phase==0)resident_source_introduce(g,a->talking_to);
                        a->resident_social_phase=1;a->selection=0;
                    }
                    a->dialogue_reveal=a->dialogue_pause=0;
                }return;
            }
            int n=phase==2?4:5, row=-1;float top=phase==2?500:470;
            if(i->pressed[KEY_UP])a->selection=(a->selection+n-1)%n;
            if(i->pressed[KEY_DOWN])a->selection=(a->selection+1)%n;
            for(int k=0;k<n;k++)if(i->pressed[KEY_1+k]||click_at(a,i,140,top+36*k,1000,32))row=k;
            if(accept)row=a->selection;
            if(row<0)return;
            if(row==0){
                if(phase==2){a->resident_social_phase=1;a->selection=0;return;}
                if(g->mode==STORY)game_save(g,a->save_path);
                if(a->resident_shop_open){a->visiting_town=c->town;a->market_buy=true;screen(a,MARKET);}
                else screen(a,PLAY);
                return;
            }
            if(phase==1&&row==4&&!c->social_stance){a->resident_social_phase=2;a->selection=0;return;}
            if(phase==1&&row==4)snprintf(a->dialogue,sizeof a->dialogue,"%s",resident_source_stance_response(c));
            else{
                SocialAction action=phase==2?(SocialAction)(SOCIAL_BRIDGE+row-1):row==1?SOCIAL_TALK:row==2?SOCIAL_ACCEPT:SOCIAL_GIFT;
                resident_action(g,a->talking_to,action,a->dialogue);
            }
            a->resident_social_phase=3;a->dialogue_reveal=a->dialogue_pause=0;a->selection=0;return;
        }
        dialogue_progress(a, a->dialogue, dt);
        if (i->pressed[KEY_ESC] || click_at(a, i, 1010, 650, 135, 36)) {
            screen(a, PLAY);
            return;
        }
        bool complete = a->dialogue_reveal >= dialogue_length(a, a->dialogue);
        if ((accept || i->click) && !complete) {
            a->dialogue_reveal = (float)dialogue_length(a, a->dialogue);
            return;
        }
        if (a->training_talk) {
            if (accept || i->click) {
                a->training_events |= TRAIN_TALK;
                a->training_talk = false;
                screen(a, PLAY);
            }
            return;
        }
        int action = -1;
        if (i->pressed[KEY_UP])
            a->selection = (a->selection + 6) % 7;
        if (i->pressed[KEY_DOWN])
            a->selection = (a->selection + 1) % 7;
        for (int k = 0; k < 7; k++) {
            if (click_at(a, i, 140 + (k % 2) * 510, 485 + (k / 2) * 39, 490, 36) ||
                i->pressed[k < 5 ? KEY_1 + k : (k == 5 ? KEY_6 : KEY_7)])
                action = k;
        }
        if (accept)
            action = a->selection;
        if (action >= 0) {
            a->selection = action;
            resident_action(g, a->talking_to, (SocialAction)action, a->dialogue);
            a->dialogue_reveal = 0;
            a->dialogue_pause = 0;
        }
        return;
    }
    if (a->screen == MARKET) {
        if (i->pressed[KEY_ESC] || click_at(a,i,1000,633,132,34)) {
            screen(a,PLAY);
            return;
        }
        bool buy=a->market_buy;
        if(i->pressed[KEY_TAB]) buy=!buy;
        if(click_at(a,i,122,156,248,38)) buy=true;
        if(click_at(a,i,380,156,248,38)) buy=false;
        if(buy!=a->market_buy){a->market_buy=buy;a->selection=0;}
        int count=market_row_count(a->visiting_town,buy);
        if(count) {
            if(i->pressed[KEY_UP]) a->selection=(a->selection+count-1)%count;
            if(i->pressed[KEY_DOWN]) a->selection=(a->selection+1)%count;
            row_clicked(a,i,&a->selection,count,124,226,520,48);
            TradeItem selected=market_row_item(a->visiting_town,buy,a->selection);
            if(accept||click_at(a,i,710,551,418,40))
                market_trade(g,a->visiting_town,selected,buy);
            for(int k=0;k<count&&k<6;k++)
                if(i->pressed[KEY_1+k]) market_trade(g,a->visiting_town,market_row_item(a->visiting_town,buy,k),buy);
        }
        return;
    }
    if (a->screen == FAITH) {
        if (i->pressed[KEY_ESC] || click_at(a, i, 780, 535, 200, 55)) {
            screen(a, PLAY);
            return;
        }
        if (accept || click_at(a, i, 300, 535, 360, 55))
            faith_offer(g, a->visiting_town);
        if (click_at(a, i, 300, 435, 360, 48))
            faith_follow(g, a->visiting_town);
        if (click_at(a, i, 690, 435, 270, 48))
            faith_follow(g, -1);
        return;
    }
    if (a->screen == INVENTORY || a->screen == CRAFT || a->screen == OUTFIT) {
        if (i->pressed[KEY_ESC] || click_at(a, i, 1000, 634, 133, 34)) {
            screen(a, PLAY);
            return;
        }
        int active=a->screen==CRAFT?2:a->screen==OUTFIT?1:a->inventory_tab==3?3:0;
        int next=i->pressed[KEY_TAB]?(active+1)%4:-1;
        for(int k=0;k<4;++k) if(click_at(a,i,127+254*k,119,244,38)) next=k;
        if(next>=0&&next!=active) {
            screen(a,next==2?CRAFT:next==1?OUTFIT:INVENTORY);
            a->inventory_tab=next;return;
        }
        if(a->screen==INVENTORY&&a->inventory_tab!=3) {
            if(i->pressed[KEY_UP]) a->selection=(a->selection+5)%6;
            if(i->pressed[KEY_DOWN]) a->selection=(a->selection+1)%6;
            for(int k=0;k<6;++k) if(click_at(a,i,132,179+40*k,500,38)) a->selection=k;
            if(i->pressed[KEY_1]) gear_use(g,false);
            else if(i->pressed[KEY_2]) gear_use(g,true);
            else if(accept||click_at(a,i,700,549,425,38)) {
                if(a->selection<2) gear_use(g,a->selection==1);
                else if(a->selection<5) {screen(a,OUTFIT);a->inventory_tab=1;}
                else {a->inventory_tab=3;a->selection=0;}
            }
        }
        if (a->screen == CRAFT) {
            if (i->pressed[KEY_UP])
                a->selection = (a->selection + RECIPE_COUNT - 1) % RECIPE_COUNT;
            if (i->pressed[KEY_DOWN])
                a->selection = (a->selection + 1) % RECIPE_COUNT;
            for (int k = 0; k < RECIPE_COUNT; k++)
                if (click_at(a, i, 126, 179 + k * 29, 515, 27))
                    a->selection = k;
            if (accept || click_at(a, i, 700, 549, 425, 38))
                if(gear_craft(g,(GearId)a->selection)&&g->terrain->reference_grid&&g->mode==STORY)game_save(g,a->save_path);
        }
        if (a->screen == OUTFIT) {
            int count=loadout_count(g),pitch=count==12?29:36;
            if(i->pressed[KEY_UP]) a->selection=(a->selection+count-1)%count;
            if(i->pressed[KEY_DOWN]) a->selection=(a->selection+1)%count;
            if(accept&&loadout_equip(g,a->selection)&&g->terrain->reference_grid&&g->mode==STORY)game_save(g,a->save_path);
            if(i->pressed[KEY_RIGHT]||click_at(a,i,700,549,425,38)) {screen(a,WARDROBE);return;}
            for(int k=0;k<count;k++)
                if(click_at(a,i,126,179+k*pitch,515,pitch-2)){
                    a->selection=k;if(loadout_equip(g,k)&&g->terrain->reference_grid&&g->mode==STORY)game_save(g,a->save_path);
                }
        }
        return;
    }
    if(a->screen==WARDROBE) {
        if(i->pressed[KEY_ESC]) {screen(a,OUTFIT);return;}
        if(i->pressed[KEY_UP]) a->selection=(a->selection+3)%4;
        if(i->pressed[KEY_DOWN]) a->selection=(a->selection+1)%4;
        for(int k=0;k<4;k++) if(click_at(a,i,50,144+k*50,440,43)) {
            a->selection=k;
            if(k==3){screen(a,OUTFIT);return;}
            deeds_outfit_next(g,k,1);
        }
        if(a->selection==3&&accept){screen(a,OUTFIT);return;}
        if(a->selection<3&&(accept||i->pressed[KEY_LEFT]||i->pressed[KEY_RIGHT]))
            deeds_outfit_next(g,a->selection,i->pressed[KEY_LEFT]?-1:1);
        return;
    }
    if (a->screen == MOD_SPELLS) {
        if (i->pressed[KEY_ESC] || click_at(a, i, 1030, 630, 190, 50)) {
            screen(a, GRIMOIRE);
            return;
        }
        int mod_row = 0;
        for (int k = 0; k < a->mods->count; k++) {
            ModMetadata *m = &a->mods->mods[k];
            if (!m->enabled)
                continue;
            for (int j = 0; j < m->spell_count && mod_row < 10; j++, mod_row++) {
                ModSpell *s = &a->mods->spells[m->spell_first + j];
                if (click_at(a, i, 150, 150 + mod_row * 46, 950, 40) ||
                    (mod_row < 6 && i->pressed[KEY_1 + mod_row])) {
                    a->editor_school = s->school;
                    snprintf(a->source, sizeof a->source, "%s", s->source);
                    a->caret = strlen(a->source);
                    screen(a, GRIMOIRE);
                    return;
                }
            }
        }
        return;
    }
    if (a->screen == MOD_LORE) {
        if (accept || i->pressed[KEY_ESC] || i->click)
            screen(a, PLAY);
        return;
    }
    if (a->screen == ACHIEVEMENTS) {
        if (accept || i->pressed[KEY_ESC] || i->click)
            screen(a, JOURNAL);
        return;
    }
    if (a->screen == LORE_VIEW) {
        if (i->pressed[KEY_ESC] || accept || click_at(a, i, 1020, 625, 170, 55))
            screen(a, PLAY);
        if (i->pressed[KEY_LEFT] || i->pressed[KEY_RIGHT]) {
            int dir = i->pressed[KEY_LEFT] ? -1 : 1;
            for (int q = 1; q <= landmarks_lore_total(g); q++) {
                int k = (a->lore_selection + landmarks_lore_total(g) + dir * q) % landmarks_lore_total(g);
                if (landmarks_lore_found(g,k)) {
                    a->lore_selection = k;
                    break;
                }
            }
        }
        return;
    }
    if (a->screen == JOURNAL) {
        if (i->pressed[KEY_ESC] || i->pressed[KEY_J] || click_at(a, i, 1000, 634, 133, 34)) {
            screen(a, PLAY);
            return;
        }
        if (i->pressed[KEY_TAB] || i->pressed[KEY_RIGHT] || i->pressed[KEY_LEFT]) {
            int dir = i->pressed[KEY_LEFT] ? -1 : 1;
            a->journal_tab = (a->journal_tab + JOURNAL_TAB_COUNT + dir) % JOURNAL_TAB_COUNT;
            a->selection = 0;
        }
        for (int k = 0; k < JOURNAL_TAB_COUNT; k++)
            if (click_at(a, i, 122 + (1032/JOURNAL_TAB_COUNT)*k, 77, (1032/JOURNAL_TAB_COUNT)-4, 55)) {
                a->journal_tab = k;
                a->selection = 0;
            }
        if(a->journal_tab==JOURNAL_HISTORY&&(i->pressed[KEY_F]||click_at(a,i,680,553,440,44))){
            a->history_filter=(a->history_filter+1)%8;a->selection=0;
        }
        int count = a->journal_tab==JOURNAL_HISTORY?journal_history_count(g,a->history_filter):journal_count(g,a->mods,a->journal_tab);
        if (count) {
            if(i->pressed[KEY_UP])a->selection--;
            if(i->pressed[KEY_DOWN])a->selection++;
            if(i->pressed[KEY_HOME])a->selection=0;
            if(i->pressed[KEY_END])a->selection=count-1;
            a->selection = clampf(a->selection, 0, count - 1);
            int start = (int)clampf(a->selection - 6, 0, count > 13 ? count - 13 : 0);
            for (int k = 0; k < 13 && k + start < count; k++)
                if (click_at(a, i, 136, 148 + 34 * k, 490, 32))
                    a->selection = start + k;
        }
        if (a->journal_tab == JOURNAL_MAP && (accept || click_at(a, i, 680, 548, 440, 42)))
            screen(a, MAP);
        if(a->journal_tab==JOURNAL_MAGIC&&a->selection>=12&&a->selection<=14&&(accept||click_at(a,i,680,548,440,42))){
            int k=a->selection-12;
            static const char *pages[]={"inscribe Tidewalk\nwalk tidewalk","inscribe Windstep\nwalk windstep","inscribe Seekpath\nwalk seekpath"};
            screen(a,PLAY);cast_program(a,MANDALA,pages[k]);
        }
        return;
    }
    if (a->screen == MODS) {
        if (i->pressed[KEY_ESC] || click_at(a, i, 1010, 625, 180, 50)) {
            screen(a, EXTRAS);
            return;
        }
        int n = a->mods->count;
        if (!n)
            return;
        if (i->pressed[KEY_UP])
            a->selection = (a->selection + n - 1) % n;
        if (i->pressed[KEY_DOWN])
            a->selection = (a->selection + 1) % n;
        if (i->pressed[KEY_LEFT])
            a->selection = (int)fmaxf(0, a->selection - 9);
        if (i->pressed[KEY_RIGHT])
            a->selection = (int)fminf(n - 1, a->selection + 9);
        int start = (int)clampf(a->selection - 4, 0, n > 9 ? n - 9 : 0);
        for (int k = 0; k < 9 && start + k < n; k++)
            if (click_at(a, i, 127, 153 + k * 47, 437, 43))
                a->selection = k + start;
        if (accept || click_at(a, i, 620, 541, 310, 40))
            a->mods->mods[a->selection].enabled = !a->mods->mods[a->selection].enabled;
        return;
    }
    if (a->screen == GRIMOIRE) {
        if (trial_active(g) && !trial_finished(g)) {
            TrialPhase before = (TrialPhase)g->trial.phase;
            MoveInput none = {0};
            game_step(g, none, dt * .35f);
            if (before == TRIAL_FIGHT && g->trial.phase == TRIAL_FIGHT)
                trial_tick(g, dt * .65f, false);
        }
        int action=-1;
        for(unsigned k=0;k<sizeof wb_actions/sizeof *wb_actions;++k)
            if(click_at(a,i,wb_actions[k].x,680,wb_actions[k].w,34))action=wb_actions[k].action;
        if(i->pressed[KEY_ESC]||action==WB_CLOSE){screen(a,PLAY);return;}
        if(i->pressed[KEY_TAB]||click_at(a,i,905,648,112,23)) {
            switch_school(a);a->palette_query[0]=0;a->palette_selected=0;a->palette_focus=false;return;
        }
        if((i->down[KEY_CTRL]&&i->pressed[KEY_K])||action==WB_BOOK){
            a->archive_page=a->compendium_page=0;screen(a,SPELL_ARCHIVE);return;
        }
        if(click_at(a,i,1130,648,130,23)){screen(a,MOD_SPELLS);return;}
        if(click_at(a,i,1019,648,109,23)){open_tree(a);return;}
        if(click_at(a,i,905,623,112,23)){a->archive_page=a->compendium_page=0;screen(a,PATTERNS);return;}
        if(click_at(a,i,1019,623,109,23)){a->compendium_page=0;screen(a,COMPENDIUM);return;}
        if(click_at(a,i,1130,623,130,23)){a->source[0]=0;a->caret=0;a->select_all=false;return;}
        if((i->down[KEY_CTRL]&&i->pressed[KEY_Z])||action==WB_UNDO){editor_redo_action(a,false);return;}
        if((i->down[KEY_CTRL]&&i->pressed[KEY_Y])||action==WB_REDO){editor_redo_action(a,true);return;}
        if((i->down[KEY_CTRL]&&i->pressed[KEY_T])||action==WB_TEST){editor_preview(a);return;}
        if((i->down[KEY_CTRL]&&i->pressed[KEY_S])||action==WB_KEEP){
            a->compendium_page=0;a->page_name[0]=0;screen(a,SPELL_NAME);return;
        }
        if((i->pressed[KEY_Q]&&i->down[KEY_CTRL])||action==WB_CAST){cast(a);screen(a,PLAY);return;}
        for(int k=0;k<PALETTE_COUNT;++k)if(click_at(a,i,WB_TAB_X+k*WB_TAB_W,WB_TAB_Y,WB_TAB_W-2,19)){
            a->palette_tab=(PaletteTab)k;a->palette_selected=0;a->palette_query[0]=0;return;
        }
        if(click_at(a,i,WB_SEARCH_X,WB_SEARCH_Y,WB_SEARCH_W,22)||(i->down[KEY_CTRL]&&i->pressed[KEY_F])) {
            a->palette_focus=true;return;
        }
        WorkbenchView palette=workbench_view(a);
        for(int k=0;k<WB_PALETTE_ROWS;++k)if(click_at(a,i,WB_PALETTE_X,WB_PALETTE_Y+k*WB_PALETTE_ROW,WB_PALETTE_W,WB_PALETTE_ROW)){
            workbench_accept(a,&palette,palette.start+k);return;
        }
        if(click_at(a,i,WB_CODE_X,WB_CODE_Y,WB_CODE_CELL*EDIT_COLS,WB_CODE_ROW*EDIT_LINES)) {
            a->palette_focus=false;
            float px=i->mx*1280.f/fmaxf(1,a->renderer.width),py=i->my*720.f/fmaxf(1,a->renderer.height);
            unsigned code_row,col;editor_visual_coords(a->source,a->caret,EDIT_COLS,&code_row,&col);
            unsigned top=code_row>=EDIT_LINES?code_row-EDIT_LINES+1:0;
            a->caret=editor_visual_position(a->source,top+(unsigned)fmaxf(0,(py-WB_CODE_Y)/WB_CODE_ROW),
                    (unsigned)fmaxf(0,(px-WB_CODE_X)/WB_CODE_CELL),EDIT_COLS);
            a->select_all=false;return;
        }
        if(a->palette_focus){workbench_search(a,i);return;}
        if (i->pressed[KEY_F1] && !i->down[KEY_SHIFT] && g->mode == TRAINING) {
            const TrainingStep *step = training_step(&a->training);
            if (step && step->recipe) {
                if(a->training.custom)a->editor_school=training_recipe_school(&a->training);
                snprintf(a->source, sizeof a->source, "%s", step->recipe);
                a->caret = strlen(a->source);
            }
        }
        const int spell_keys[] = {KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5};
        for (int slot = 0; slot < 5; ++slot) {
            if ((i->pressed[spell_keys[slot]]||click_at(a,i,8+254*slot,415,250,22)) && i->down[KEY_SHIFT]) {
                SpellError error = {0};
                if (spell_slot_put(&g->hero, slot, a->editor_school, a->source, &error)) {
                    a->training_events |= TRAIN_SLOT;
                    snprintf(a->status, sizeof a->status, "Bound to slot %d.", slot + 1);
                } else
                    snprintf(a->status, sizeof a->status, "%s", error.message);
                break;
            }
            if ((i->pressed[spell_keys[slot]] && !i->down[KEY_CTRL] &&
                 !(slot == 0 && g->mode == TRAINING)) ||
                click_at(a, i, 8 + 254 * slot, 414, 250, 22)) {
                if (g->hero.spell_slots[slot][0]) {
                    app_editor_paste(a, g->hero.spell_slot_school[slot], g->hero.spell_slots[slot]);
                    return;
                }
            }
        }
        if (i->pressed[KEY_UP])
            a->caret = editor_vertical(a->source, a->caret, -1);
        if (i->pressed[KEY_DOWN])
            a->caret = editor_vertical(a->source, a->caret, 1);
        if (i->down[KEY_CTRL] && i->pressed[KEY_A])
            a->select_all = true;
        if (i->pressed[KEY_LEFT] && a->caret > 0) {
            a->caret--;
            a->select_all = false;
        }
        if (i->pressed[KEY_RIGHT] && a->caret < strlen(a->source)) {
            a->caret++;
            a->select_all = false;
        }
        if (i->pressed[KEY_HOME]) {
            if (i->down[KEY_CTRL])
                a->caret = 0;
            while (a->caret > 0 && a->source[a->caret - 1] != '\n')
                a->caret--;
            a->select_all = false;
        }
        if (i->pressed[KEY_END]) {
            if (i->down[KEY_CTRL])
                a->caret = strlen(a->source);
            while (a->source[a->caret] && a->source[a->caret] != '\n')
                a->caret++;
            a->select_all = false;
        }
        if (i->pressed[KEY_BACKSPACE])
            editor_delete(a, false);
        if (i->pressed[KEY_DELETE])
            editor_delete(a, true);
        if (!i->down[KEY_CTRL])
            editor_insert(a, i->text);
        if (i->pressed[KEY_ENTER])
            editor_insert(a, "\n");
        if (a->show_keyboard) {
            static const char keys[] = "1234567890qwertyuiopasdfghjkl;zxcvbnm-_.{}=+<>/";
            for (int k = 0; keys[k]; k++)
                if (click_at(a, i, 438 + (k % 15) * 51, 446 + (k / 15) * 44, 48, 40)) {
                    char s[2] = {keys[k], 0};
                    editor_insert(a, s);
                }
            if (click_at(a, i, 438, 580, 125, 40))
                editor_insert(a, " ");
            if (click_at(a, i, 568, 580, 125, 40))
                editor_insert(a, "\n");
            if (click_at(a, i, 698, 580, 140, 40)) {
                size_t n = strlen(a->source);
                if (n)
                    a->source[n - 1] = 0;
            }
        }
        return;
    }
    if (a->screen == SPELL_ARCHIVE || a->screen == PATTERNS || a->screen == SPELL_NAME ||
        a->screen == COMPENDIUM) {
        const Screen tabs[] = {SPELL_ARCHIVE, SPELL_NAME, PATTERNS, COMPENDIUM};
        int tab = a->screen == SPELL_ARCHIVE ? 0
                  : a->screen == SPELL_NAME  ? 1
                  : a->screen == PATTERNS    ? 2
                                             : 3;
        if(i->pressed[KEY_K]&&!i->down[KEY_CTRL]) {screen(a,PLAY);return;}
        if (i->pressed[KEY_ESC] || click_at(a, i, 1000, 633, 134, 34)) {
            screen(a,a->book_back==PLAY?PLAY:GRIMOIRE);
            return;
        }
        int next = i->pressed[KEY_TAB] ? (tab + 1) % 4 : -1;
        for (int j = 0; j < 4; ++j)
            if (click_at(a, i, 122 + 259 * j, 122, 248, 40))
                next = j;
        if (next >= 0 && next != tab) {
            a->archive_page = a->compendium_page = 0;
            a->status[0] = 0;
            if (next == 1)
                a->page_name[0] = 0;
            screen(a, tabs[next]);
            return;
        }
        if (a->screen == COMPENDIUM) {
            if (i->pressed[KEY_UP] || i->pressed[KEY_LEFT])
                a->selection = (a->selection + 5) % 6;
            if (i->pressed[KEY_DOWN] || i->pressed[KEY_RIGHT])
                a->selection = (a->selection + 1) % 6;
            row_clicked(a, i, &a->selection, 6, 122, 184, 520, 44);
            if (accept || click_at(a, i, 688, 549, 446, 42)) {
                if (a->selection < 2) {
                    if (a->editor_school != (School)a->selection)
                        switch_school(a);
                    screen(a, GRIMOIRE);
                } else
                    open_tree(a);
            }
            if (i->pressed[KEY_T] || click_at(a, i, 688, 502, 446, 36))
                open_tree(a);
            return;
        }
        if (click_at(a, i, 688, 414, 218, 34))
            a->spell_clipboard_request = 1;
        if (click_at(a, i, 916, 414, 218, 34))
            a->spell_clipboard_request = 2;
        int total = a->screen == PATTERNS ? spell_catalogue_count() : SPELL_PAGE_COUNT;
        int rows = a->screen == PATTERNS ? 6 : 8;
        if (a->screen != SPELL_NAME) {
            int old = a->selection;
            if (i->pressed[KEY_UP])
                a->selection = (a->selection + total - 1) % total;
            if (i->pressed[KEY_DOWN])
                a->selection = (a->selection + 1) % total;
            int clicked = 0;
            if (row_clicked(a, i, &clicked, rows, 122, 184, 520, 44))
                a->selection = (int)fminf(total-1,a->archive_page * rows + clicked);
            if (a->screen==PATTERNS && click_at(a,i,370,564,104,35))
                a->selection=(a->archive_page>0?a->archive_page-1:(total-1)/rows)*rows;
            if (click_at(a, i, 122, 564, 235, 35))
                a->selection = (a->archive_page+1)*rows<total?(a->archive_page+1)*rows:0;
            if (old != a->selection) {
                a->editing = false;
                a->archive_page = a->selection / rows;
                a->compendium_page = 0;
                a->status[0] = 0;
            }
        }
        School school;
        const char *source = book_source(a, &school);
        int leaf_total = book_leaf_count(source);
        if (i->pressed[KEY_LEFT] || click_at(a, i, 1017, 320, 54, 25))
            a->compendium_page = a->compendium_page > 0 ? a->compendium_page - 1 : 0;
        if (i->pressed[KEY_RIGHT] || click_at(a, i, 1080, 320, 54, 25))
            a->compendium_page =
                a->compendium_page + 1 < leaf_total ? a->compendium_page + 1 : leaf_total - 1;
        if (i->pressed[KEY_T] || click_at(a, i, 688, 502, 446, 36))
            book_test(a);
        bool use = accept || click_at(a, i, 688, 549, 446, 42);
        if (a->screen == SPELL_NAME) {
            size_t n = strlen(a->page_name);
            if (i->pressed[KEY_BACKSPACE] && n)
                a->page_name[--n] = 0;
            bool changed = false;
            for (const unsigned char *p = (const unsigned char *)i->text; *p && n < 24; ++p)
                if (isalnum(*p) || *p == ' ' || *p == '-' || *p == '_') {
                    a->page_name[n++] = (char)*p;
                    changed = true;
                }
            a->page_name[n] = 0;
            if (changed || i->pressed[KEY_BACKSPACE])
                a->editing = false;
            if (use) {
                SpellError error = {0};
                int slot = spell_page_put(&g->hero, a->page_name, a->editor_school, a->source,
                                          a->editing, &error);
                if (slot >= 0) {a->editor_check_cached=false;
                    a->training_events |= TRAIN_PAGE;
                    screen(a, SPELL_ARCHIVE);
                    a->selection = slot;
                    a->archive_page = slot / 8;
                    a->compendium_page = 0;
                    snprintf(a->status, sizeof a->status, "Page inscribed.");
                } else {
                    a->editing = strstr(error.message, "confirm replacement") != NULL;
                    snprintf(a->status, sizeof a->status, "%s", error.message);
                }
            }
            return;
        }
        if (a->screen == SPELL_ARCHIVE && *source) {
            const int fn[] = {KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5};
            for (int j = 0; j < 5; ++j)
                if (i->pressed[fn[j]] || click_at(a, i, 691 + j * 88, 455, 80, 35)) {
                    SpellError error = {0};
                    if (spell_slot_put(&g->hero, j, school, source, &error)) {
                        a->training_events |= TRAIN_SLOT;
                        snprintf(a->status, sizeof a->status, "Bound to slot %d.", j + 1);
                    } else
                        snprintf(a->status, sizeof a->status, "%s", error.message);
                }
            if (i->pressed[KEY_DELETE]) {
                if (a->editing) {
                    spell_page_remove(&g->hero, a->selection);a->editor_check_cached=false;
                    snprintf(a->status, sizeof a->status, "Page removed.");
                } else
                    snprintf(a->status, sizeof a->status,
                             "Press Delete again to remove this archive page.");
                a->editing = !a->editing;
                return;
            }
            if (i->pressed[KEY_UP] || i->pressed[KEY_DOWN] || i->click)
                a->editing = false;
        }
        if (use && *source)
            app_spell_clipboard_paste(a, school, source);
        return;
    }
    if (a->screen == SKILLS) {
        if (i->pressed[KEY_ESC] || i->pressed[KEY_K] || click_at(a, i, 1030, 642, 150, 42)) {
            screen(a, COMPENDIUM);
            return;
        }
        School school = (School)a->pattern_index;
        if (i->pressed[KEY_TAB])
            school = school == LOOM ? MANDALA : LOOM;
        if (click_at(a, i, 100, 72, 260, 36))
            school = MANDALA;
        if (click_at(a, i, 920, 72, 260, 36))
            school = LOOM;
        if (school != (School)a->pattern_index) {
            a->pattern_index = school;
            a->selection = 0;
            a->status[0] = 0;
            return;
        }
        int idx = (int)clampf(a->selection, 0, 8);
        if (i->pressed[KEY_LEFT])
            idx = (idx + 6) % 9;
        if (i->pressed[KEY_RIGHT])
            idx = (idx + 3) % 9;
        if (i->pressed[KEY_UP] && idx % 3 < 2)
            ++idx;
        if (i->pressed[KEY_DOWN] && idx % 3 > 0)
            --idx;
        for (int b = 0; b < 3; ++b)
            for (int t = 0; t < 3; ++t)
                if (click_at(a, i, tree_centers[b][t][0] - 109, tree_centers[b][t][1] - 38, 218,
                             76))
                    idx = b * 3 + t;
        if (idx != a->selection)
            a->status[0] = 0;
        a->selection = idx;
        int branch = idx / 3 + 1, tier = idx % 3 + 1;
        bool attune = i->pressed[KEY_A] || click_at(a, i, 660, 642, 178, 42);
        bool learn = accept || click_at(a, i, 850, 642, 166, 42);
        if (attune || learn) {
            SkillState state = magic_skill_state(g, school, branch, tier);
            bool ok = attune ? magic_specialize(g, school, branch)
                             : magic_skill_unlock(g, school, branch, tier);
            if (ok) {
                if(g->mode==STORY&&g->terrain->reference_grid)game_save(g,a->save_path);
                if (a->editor_school != school)
                    switch_school(a);
                snprintf(a->status, sizeof a->status, "%s",
                         attune ? "Specialization attuned."
                                : "Leaf learned; specialization attuned.");
            } else
                snprintf(a->status, sizeof a->status, "%s",
                         attune ? "Specializations require glyph rank 3." : tree_state_name(state));
        }
        return;
    }
    if (a->screen == PAUSE) {
        if (i->pressed[KEY_ESC]) {
            screen(a, PLAY);
            return;
        }
        int count = a->game.mode == STORY && !a->side ? 9 : 7;
        if (choose_row(a, i, count, 400, 140, 480, 39, &row)) {
            switch (row) {
            case 0:
                screen(a, PLAY);
                break;
            case 1:
                screen(a, GRIMOIRE);
                break;
            case 2:
                screen(a, INVENTORY);
                break;
            case 3:
                screen(a, LEDGER);
                break;
            case 4:
                a->options_back = PAUSE;
                screen(a, OPTIONS);
                break;
            case 5:
                if (a->game.mode == STORY && !a->side)
                    screen(a, SAVE_SLOTS);
                else if (!restore_side_session(a))
                    screen(a, TITLE);
                break;
            case 6:
                if (a->game.mode == STORY && !a->side) {
                    a->menu_back = PAUSE;
                    screen(a, TRAINING_MENU);
                } else if (!restore_side_session(a))
                    screen(a, TITLE);
                break;
            case 7:
                a->menu_back = PAUSE;
                screen(a, EXTRAS);
                break;
            case 8:
                screen(a, TITLE);
                break;
            }
        }
        return;
    }
    if (a->screen == OPTIONS || a->screen == GRAPHICS || a->screen == AUDIO_OPTIONS ||
        a->screen == CONTROLS) {
        if (a->screen==CONTROLS) {
            if (i->pressed[KEY_ESC] || accept || click_at(a,i,506,618,268,37))
                screen(a,a->menu_back==PLAY?PLAY:OPTIONS);
            return;
        }
        if (i->pressed[KEY_ESC]) {
            screen(a, a->screen == OPTIONS ? a->options_back : OPTIONS);
            return;
        }
        Settings *t = &a->settings;
        Screen current = a->screen;
        int count = current == OPTIONS ? 11 : 5;
        if (choose_option(a, i, current, count, &row) || i->pressed[KEY_LEFT] ||
            i->pressed[KEY_RIGHT]) {
            int dir = i->pressed[KEY_LEFT] ? -1 : 1;
            if (current == OPTIONS) {
                switch (row) {
                case 0:
                    if(a->options_back==PAUSE&&g->mode==STORY){
                        game_set_adventure_difficulty(g,(game_adventure_difficulty(g)+3+dir)%3);
                        game_save(g,a->save_path);
                        game_notice(g,"Adventure difficulty updated; existing foes retain their original health.");
                    }else if(a->options_back==PAUSE&&trial_active(g))game_notice(g,"Difficulty is locked for this scored trial.");
                    else t->difficulty=(t->difficulty+3+dir)%3;
                    break;
                case 1:
                    t->shake = !t->shake;
                    break;
                case 2:
                    t->dialogue_speed = (t->dialogue_speed + 4 + dir) % 4;
                    break;
                case 3:
                    t->minimap = !t->minimap;
                    break;
                case 4:
                    t->language = !t->language;
                    break;
                case 5:
                    t->hud = (t->hud + 4 + dir) % 4;
                    break;
                case 6:
                    screen(a, GRAPHICS);
                    break;
                case 7:
                    screen(a, AUDIO_OPTIONS);
                    break;
                case 8:
                    t->hud_detail = (t->hud_detail + 3 + dir) % 3;
                    break;
                case 9:
                    a->menu_back=OPTIONS;
                    screen(a, CONTROLS);
                    break;
                case 10:
                    screen(a, a->options_back);
                    break;
                }
            } else if (current == GRAPHICS) {
                switch (row) {
                case 0:
                    t->graphics = (t->graphics + 4 + dir) % 4;
                    break;
                case 1:
                    t->meter = !t->meter;
                    break;
                case 2:
                    t->weather = !t->weather;
                    break;
                case 3:
                    t->reduced_flashes = !t->reduced_flashes;
                    break;
                case 4:
                    screen(a, OPTIONS);
                    break;
                }
            } else {
                int *v[] = {&t->master, &t->music, &t->ambience, &t->effects};
                if (row == 4)
                    screen(a, OPTIONS);
                else
                    *v[row] = (int)clampf(*v[row] + dir * 10, 0, 100);
            }
            settings_apply(a);
        }
        return;
    }
    if (a->screen == CREATIVE_TOOLS) {
        if (i->pressed[KEY_ESC]) {
            screen(a, PLAY);
            return;
        }
        if (choose_row(a, i, 12, 320, 100, 640, 47, &row)) {
            switch (row) {
            case 0:
                creative_set_ink(g, !g->creative.infinite_ink);
                break;
            case 1:
                g->creative.invulnerable = !g->creative.invulnerable;
                break;
            case 2:
                g->creative.ai_paused = !g->creative.ai_paused;
                break;
            case 3:
                creative_cycle_climate(g, i->down[KEY_SHIFT] ? -1 : 1);
                break;
            case 4:
                g->creative.colour = !g->creative.colour;
                break;
            case 5:
                g->creative_flight = !g->creative_flight;
                break;
            case 6:
                screen(a, CREATIVE_SPAWN);
                a->creative_spawn_group = 0;
                break;
            case 7:
                creative_clear_placements(g);
                break;
            case 8:
                creative_reset_effects(g);
                a->rewind.valid = false;
                break;
            case 9:
                creative_demolish(g);
                break;
            case 10:
                game_economy(g);
                break;
            case 11:
                screen(a, PLAY);
                break;
            }
        }
        return;
    }
    if (a->screen == CREATIVE_SPAWN) {
        if (i->pressed[KEY_ESC]) {
            screen(a, CREATIVE_TOOLS);
            return;
        }
        if (i->pressed[KEY_TAB]) {
            a->creative_spawn_group = 1 - a->creative_spawn_group;
            a->selection = 0;
        }
        int count = a->creative_spawn_group ? 10 : 11;
        if (choose_row(a, i, count, 350, 135, 580, 49, &row)) {
            if (row == count - 1) {
                screen(a, CREATIVE_TOOLS);
                return;
            }
            if (a->creative_spawn_group)
                creative_place_object(g, row<6?(ObjectKind)row:(ObjectKind)(OBJECT_CRATE+row-6));
            else {
                Species creatures[] = {IMP,   LANTERN_MOTH, REDACTOR, GREAT_ASTERISK,
                                       SHELL, WISP,         WOLF,     DEER,
                                       FOX,   HAWK};
                creative_place_creature(g, creatures[row], row < 7);
            }
            screen(a, PLAY);
        }
        return;
    }
    if (a->screen == PHOTO) {
        photo_step(&a->photo,i,dt);
        if (i->pressed[KEY_ESC]||i->pressed[KEY_P]) {
            screen(a,PLAY);
        } else if (accept||i->pressed[KEY_SPACE]) {
            a->photo_capture=true;
        }
        return;
    }
    if (a->screen == MODEL_WORKSHOP) {
        WorkshopView *w = &a->workshop;
        w->clock += dt;
        if (i->pressed[KEY_ESC]) {
            screen(a, EXTRAS);
            return;
        }
        if (choose_row(a, i, 9, 50, 145, 460, 45, &row) || i->pressed[KEY_LEFT] ||
            i->pressed[KEY_RIGHT]) {
            int dir = i->pressed[KEY_LEFT] ? -1 : 1;
            switch (row) {
            case 0:
                w->group = (w->group + 7 + dir) % 7;
                if (w->group == 1 && !a->mods->model_count)
                    w->group = dir > 0 ? 2 : 0;
                a->workshop_model = 0;
                w->report_valid = false;
                break;
            case 1: {
                int n = w->group == 6 ? workshop_sculpt_count() : w->group == 5 ? workshop_unit_count() : w->group == 4 ? workshop_forge_count() : w->group == 3 ? workshop_resident_count() : w->group == 2 ? 2 : w->group == 1 ? a->mods->model_count : AMPERSAND + 1;
                if (n)
                    a->workshop_model = (a->workshop_model + n + dir) % n;
                w->report_valid = false;
                break;
            }
            case 2:
                w->surface = (w->surface + workshop_surface_count() + dir) % workshop_surface_count();
                break;
            case 3:
                w->pose = (w->pose + WORKSHOP_POSE_COUNT + dir) % WORKSHOP_POSE_COUNT;
                w->report_valid = false;
                break;
            case 4:
                w->outfit = (w->outfit + 3 + dir) % 3;
                w->report_valid = false;
                break;
            case 5:
                w->light = (w->light + 4 + dir) % 4;
                break;
            case 6:
                w->overlay = (w->overlay + 4 + dir) % 4;
                break;
            case 7:
                w->spin = !w->spin;
                break;
            case 8:
                screen(a, EXTRAS);
                break;
            }
        }
        return;
    }
    if (i->pressed[KEY_ESC] || accept || click_at(a, i, 1080, 630, 165, 55))
        screen(a, a->screen == MODS ? TITLE : PLAY);
}
void app_update(App *a, const Input *input, float dt) {
    if(a->mods){spell_mod_library_context(&a->mods->spell_extensions,mod_active_mask(a->mods));mod_combat_activate(&a->mods->combat_ext,mod_active_mask(a->mods));}
    Input mobile_adjusted;
    if(a->mobile){
        a->mobile_input=*input;
        if(a->screen!=PLAY&&a->screen!=TITLE&&input->click&&a->renderer.width>0&&a->renderer.height>0&&
           touch_contains(touch_back_target(),input->mx*1280/a->renderer.width,input->my*720/a->renderer.height)){
            mobile_adjusted=*input;mobile_adjusted.click=false;mobile_adjusted.pressed[KEY_ESC]=true;
            input=&mobile_adjusted;
        }
    }
    EditorSnapshot before;
    Screen old_screen = a->screen;
    bool record = old_screen == GRIMOIRE || old_screen == SPELL_ARCHIVE || old_screen == PATTERNS;
    if (record)
        editor_snapshot(&before, a->editor_school, a->source, a->caret);
    a->history_replaying = false;
    a->training_events = 0;
    float before_hp=a->game.hero.hp;
    bool was_grounded=a->game.hero.body.grounded;
    SourcePokoBody old_contact={a->game.hero.body.pos,V3(a->game.hero.body.velocity.x,0,a->game.hero.body.velocity.z),a->game.hero.yaw,was_grounded};
    float before_vy=a->game.hero.body.velocity.y;
    float old_reveal=a->dialogue_reveal;
    app_update_inner(a, input, dt);
    if(a->game.mode==STORY&&a->cast_pending&&a->game.hero.hp<before_hp-.1f){a->cast_pending=false;a->cast_wait=0;a->cast_motion=0;game_notice(&a->game,"The blow interrupted the spell.");}
    if(a->game.time<a->actor_motion_clock) {
        memset(a->actor_motion,0,sizeof a->actor_motion);memset(a->actor_lod,0,sizeof a->actor_lod);a->actor_motion_ready=false;
    }
    for(int i=0;i<a->game.creature_count;i++)
        actor_motion_observe(&a->actor_motion[i],&a->game.creatures[i],a->game.time,a->actor_motion_ready);
    a->actor_motion_ready=true;a->actor_motion_clock=a->game.time;

    if(a->screen==DIALOGUE||a->screen==FOLK_DIALOGUE||a->screen==PILGRIMAGE_DIALOGUE||a->screen==MOD_DIALOGUE) {
        if(old_screen!=a->screen||a->dialogue_reveal<old_reveal)a->hero_talk_age=0;
        a->hero_talk_age+=dt;
    } else a->hero_talk_age=0;
    if(a->screen==PLAY) {
        Hero *h=&a->game.hero;
        bool airborne=!h->body.grounded;
        bool gliding=airborne&&input->down[KEY_SPACE]&&h->body.velocity.y<=1.f&&
            (magic_travel_wind(&a->game)||(a->game.source_folk_flags&SOURCE_LEAF))&&(a->game.mode==STORY||a->game.mode==SANDBOX);
        a->hero_air=clampf(a->hero_air+(airborne?1:-1)*dt*11,0,1);
        a->hero_glide=clampf(a->hero_glide+(gliding?1:-1)*dt*8,0,1);
        if(!was_grounded&&!airborne&&before_vy<-.3f) a->hero_landing=1;
        else a->hero_landing=fmaxf(0,a->hero_landing-dt/.30f);
        bool still=hypotf(a->game.hero.body.velocity.x,a->game.hero.body.velocity.z)<.12f&&
            a->game.hero.body.grounded&&!a->cast_pending&&a->cast_motion<.05f&&a->game.hero.attack_cd<.05f&&a->game.hero.dodge<.05f;
        a->hero_idle=still?fminf(12,a->hero_idle+dt):fmaxf(0,a->hero_idle-dt*20);
        if(a->game.hero.hp<before_hp-.1f){a->hero_hurt=1.f;a->source_hurt_at=a->game.time;}
        if(h->species==TANUKI) {
            bool walking=h->attack_cd<=.01f&&h->dodge<=.01f&&a->cast_motion<.2f&&!drum_busy(&a->game);
            if(a->terrain.reference_grid)poko_contacts_step_source(&a->poko_contacts,&a->terrain,old_contact,
                (SourcePokoBody){h->body.pos,V3(h->body.velocity.x,0,h->body.velocity.z),h->yaw,h->body.grounded},a->game.time,dt,a->game.time<h->tidewalk_until,walking);
            else poko_contacts_step(&a->poko_contacts,&a->terrain,
                (ModelRoot){h->body.pos,a->camera.body_yaw,POKO_WORLD_SCALE},h->body.velocity,
                h->body.grounded,walking,dt);
        }
    } else {
        a->hero_idle=a->hero_landing=a->hero_air=a->hero_glide=0;
        a->poko_contacts.ready=false;
    }
    a->hero_hurt=fmaxf(0,a->hero_hurt-dt*3);
    if (record && !a->history_replaying &&
        editor_history_record(&a->spell_history, &before, a->editor_school, a->source))
        a->book_cast_selected = false;
    if (a->game.mode == TRAINING&&!a->recovering_spell) {
        TrainingView view = a->screen == PLAY       ? TRAIN_PLAY
                            : a->screen == GRIMOIRE ? TRAIN_DRAW
                            : a->screen == JOURNAL  ? TRAIN_JOURNAL
                            : a->screen == MAP      ? TRAIN_MAP
                            : a->screen == PAUSE    ? TRAIN_PAUSE
                                                    : TRAIN_OTHER;
        if (input->pressed[KEY_F11])
            a->training_events |= TRAIN_SKIP;
        if (input->pressed[KEY_F12])
            a->training_events |= TRAIN_SKIP_LESSON;
        TrainingFrame frame = {.view = view,
                               .source = a->source,
                               .cast_source = a->training_cast_source,
                               .caret = a->caret,
                               .view_yaw = a->game.hero.yaw,
                               .events = a->training_events};
        training_update(&a->training, &a->game, &frame, dt);
        if(a->training.custom){mod_lesson_progress_merge(&a->game.mod_lessons,&a->training.custom_done);
            if(a->training.custom_clear_page){a->source[0]=0;a->caret=0;a->editor_school=training_recipe_school(&a->training);a->training.custom_clear_page=false;}}

    }
    snprintf(a->game.hero.drafts[a->editor_school], GAME_SPELL_SOURCE, "%s", a->source);
}
static TerrainCache *terrain_chunk(App *a, int gx, int gz, int cells,bool fine,bool allow_build) {
    if(a->terrain.reference_grid)fine=false;
    for (int i = 0; i < 36; i++)
        if (a->chunks[i].live && a->chunks[i].gx == gx && a->chunks[i].gz == gz &&
            a->chunks[i].fine == fine && a->chunks[i].cells==cells) {
            a->chunks[i].frame = a->frame;
            return &a->chunks[i];
        }
    if(!allow_build)return NULL;
    int slot = 0;
    for (int i = 0; i < 36; i++) {
        if (!a->chunks[i].live) {
            slot = i;
            break;
        }
        if (a->chunks[i].frame < a->chunks[slot].frame)
            slot = i;
    }
    TerrainCache *c = &a->chunks[slot];
    mesh_clear(&a->scratch);
    terrain_tile_detail(&a->terrain, &a->scratch, gx, gz, cells, fine);
    if (!gpu_mesh_upload(&c->gpu, &a->scratch))
        return NULL;
    mesh_clear(&a->water);
    water_surface_mesh(&a->water,&a->scratch);
    if(a->water.count){if(!gpu_mesh_upload(&c->water,&a->water))return NULL;}
    else gpu_mesh_free(&c->water);
    c->gx = gx;
    c->gz = gz;
    c->fine = fine;c->cells=cells;
    c->live = true;
    c->frame = a->frame;a->terrain_uploads++;
    return c;
}
/* Authored character-room-frame from the original Lisp game. True solid
   floor, wall, exposed timber and two raised platforms; no world scenery. */
static bool title_scene(const App *a) {
    return a->screen == TITLE || a->screen == EXTRAS || a->screen == SEED_SELECT ||
           ((a->screen == OPTIONS || a->screen == GRAPHICS || a->screen == AUDIO_OPTIONS ||
             a->screen == CONTROLS) &&
            a->options_back == TITLE);
}
static Vec3 visual_hero_position(const App *a) {
    if (title_scene(a))
        return V3(0, terrain_height(&a->terrain, 0, 8), 8);
    return a->game.hero.body.pos;
}
static void draw_character_room(App *a) {
    Mesh *m = &a->dynamic;
    mesh_clear(m);
    mesh_box(m, V3(0, -.11f, 0), V3(8, .10f, 6), 0, RGB(.43f, .36f, .30f));
    mesh_box(m, V3(0, 2.1f, -2.75f), V3(8, 2.1f, .12f), 0, RGB(.47f, .37f, .30f));
    mesh_box(m, V3(0, .16f, -2.55f), V3(8, .13f, .13f), 0, RGB(.70f, .53f, .33f));
    mesh_box(m, V3(0, 3.70f, -2.55f), V3(8, .15f, .19f), 0, RGB(.70f, .53f, .33f));
    const float beam[] = {-.95f, 1.55f, 4.05f};
    for (int k = 0; k < 3; k++) {
        mesh_box(m, V3(beam[k], 1.65f, -2.51f), V3(.09f, 1.6f, .11f), 0, RGB(.74f, .57f, .36f));
        mesh_tube(m, V3(beam[k], 3.0f, -2.30f), V3(beam[k], 2.81f, -2.30f), .025f, .025f, 10,
                  RGB(.42f, .28f, .16f));
        mesh_ellipsoid(m, V3(beam[k], 2.63f, -2.30f), V3(.15f, .22f, .13f), 0, 16, 8,
                       RGB(1, .82f, .43f));
    }
    const float platform[] = {.35f, 2.70f};
    for (int k = 0; k < 2; k++) {
        Color c = k == a->selection ? RGB(.89f, .68f, .34f) : RGB(.49f, .46f, .40f);
        mesh_tube(m, V3(platform[k], .01f, 0), V3(platform[k], .15f, 0), 1.05f, 1.05f, 48, c);
        mesh_ring(m, V3(platform[k], .158f, 0), .99f, .023f, 48, shade(c, .65f));
    }
    const uint8_t outfit[] = {1, 0, 1};
    model_poko_outfit(m, (ModelRoot){V3(.35f, .18f, 0), .22f, 1.f}, a->frame * .016f, 0, 0, 0, 0,
                      false, outfit);
    model_serpent_hero_outfit(m, (ModelRoot){V3(2.70f, .18f, 0), -.92f, 1.f}, a->frame * .016f, 0,
                              0, 0, 0, false, outfit);
    renderer_dynamic(&a->renderer, m, false);
}
static bool dialogue_subject(const App *a,Vec3 *pos,float *height) {
    const Game *g=&a->game;
    *height=1.1f;
    if(a->screen==FOLK_DIALOGUE) {
        *pos=named_folk[a->folk_dialogue].pos;
        pos->y=terrain_height(g->terrain,pos->x,pos->z);
        return true;
    }
    if(a->screen==DIALOGUE&&a->talking_to>=0&&a->talking_to<g->creature_count) {
        const Creature *c=&g->creatures[a->talking_to];
        *pos=c->body.pos;
        *height=c->species==HUMAN?1.92f:c->handborn?1.40f:.96f;
        return true;
    }
    if(a->screen==MOD_DIALOGUE&&a->mod_dialogue) {
        for(int i=0;i<g->creature_count;++i) {
            const Creature *c=&g->creatures[i];
            if(c->alive&&mod_actor_matches(c,a->mod_dialogue->actor)) {
                *pos=c->body.pos;
                *height=.95f;
                return true;
            }
        }
    }
    if(a->screen==PILGRIMAGE_DIALOGUE) {
        const PilgrimageStage *s=pilgrimage_dialogue_stage(&g->pilgrimage);
        if(!s||pilgrimage_dialogue_is_story(&g->pilgrimage)) return false;
        *pos=pilgrimage_dialogue_position(g,&g->pilgrimage);
        const char *speaker=pilgrimage_dialogue_speaker(&g->pilgrimage);
        if(speaker&&!strcmp(speaker,"Cho")) {
            /* Cho is framed where the 3D companion flies, not at a witness prop. */
            const ModelRoot cho=cho_orbit(g->hero.body.pos,g->time,false);
            *pos=cho.origin;
            pos->y-=.6f;
            *height=.79f;
        }
        return true;
    }
    return false;
}
static float actor_bearing(Vec3 here,Vec3 there,float otherwise) {
    return xzdist(here,there)>.1f?atan2f(there.x-here.x,there.z-here.z):otherwise;
}
static Vec3 dialogue_player_mark(const Game *g,Vec3 other,float height) {
    Vec3 hero=g->hero.body.pos;
    Vec3 back=vsub(hero,other);
    back.y=0;
    float separation=vlen(back);
    if(game_room_at(g,hero,NULL)) return hero;
    /* The teapot's muzzle extends well outside its root. Reserve modest
       space between the speaker marks so a close interact cannot hide it. */
    float wanted=height<1.25f?2.92f:2.40f;
    if(separation>.08f&&separation<wanted) {
        hero=vadd(hero,vmul(back,(wanted-separation)/separation));
        hero.y+=terrain_height(g->terrain,hero.x,hero.z)-
                terrain_height(g->terrain,g->hero.body.pos.x,g->hero.body.pos.z);
    }
    return hero;
}

/* Far actors behind the camera do not need per-frame procedural mesh
   construction. Retain nearby/offscreen actors to preserve contact shadows
   and rapid camera turns; generous sphere margins cover tall models. */
static bool actor_visible(const Renderer *r,Vec3 focus,Vec3 actor,float extent) {
    if(xzdist(focus,actor)<14.f)return true;
    Vec3 center=vadd(actor,V3(0,extent*.55f,0));
    return screen_sphere_visible(r->eye,r->forward,r->right,r->up,
        r->ray_half_width,r->ray_half_height,center,extent+4.f);
}
/* Thin painted ripples over the actual water plane. Terrain clips
   shoreline segments; no new water simulation or collision is introduced. */
static void water_ripple(Mesh *m,const Terrain *terrain,Vec3 at,float rad,float width,float alpha,bool low) {
    int sides=low?24:48;
    Color ink=RGBA(.76f,.94f,.89f,alpha),edge=ink;edge.a=0;
    Vec3 n=V3(0,1,0);at.y=WATER_LEVEL+.035f;
    for(int j=0;j<sides;j++) {
        float a=j*LEAF_TAU/sides,b=(j+1)*LEAF_TAU/sides;
        Vec3 u=V3(cosf(a),0,sinf(a)),v=V3(cosf(b),0,sinf(b));
        Vec3 aa=vadd(at,vmul(u,rad)),bb=vadd(at,vmul(v,rad));
        if(terrain_height(terrain,aa.x,aa.z)>WATER_LEVEL-.06f||
           terrain_height(terrain,bb.x,bb.z)>WATER_LEVEL-.06f)continue;
        for(int side=-1;side<=1;side+=2) {
            Vec3 ap=vadd(at,vmul(u,rad+side*width)),bp=vadd(at,vmul(v,rad+side*width));
            mesh_triangle(m,(Vertex){aa,n,ink},(Vertex){bb,n,ink},(Vertex){bp,n,edge});
            mesh_triangle(m,(Vertex){aa,n,ink},(Vertex){bp,n,edge},(Vertex){ap,n,edge});
        }
    }
}
static void visible_water_ripples(Mesh *m,const Game *g,Vec3 focus,bool low) {
    /* The two small Quote Grove pools are authored scene features. */
    const Vec3 ponds[]={ {-112,0,96},{-103,0,87} };
    for(int p=0;p<2;p++)if(xzdist(focus,ponds[p])<32.f) {
        for(int k=0;k<2;k++) {
            float phase=fmodf(g->time*.16f+k*.5f+p*.21f,1);
            water_ripple(m,g->terrain,ponds[p],.6f+phase*2.9f,.035f+.035f*phase,
                .36f*sinf(LEAF_PI*phase),low);
        }
    }
    Vec3 hero=g->hero.body.pos;
    if(terrain_height(g->terrain,hero.x,hero.z)<WATER_LEVEL-.1f&&
        fabsf(hero.y-WATER_LEVEL)<1.2f&&vlen(g->hero.body.velocity)>.3f) {
        float p=fmodf(g->time*1.2f,1);
        water_ripple(m,g->terrain,hero,.28f+p*1.2f,.035f,.5f*(1-p),low);
    }
}
static bool railway_scenery_exclusion(void *user,float x,float z,float radius){
    App *a=user;return railway_clearance(&a->railway,&a->game,x,z,radius)||resources_clearance(&a->game,x,z,radius);
}
static bool rigid_folk_sink(void *user,const Mesh *source,Transform transform,Color tint,const char *surface,float emission,float retention){
    return renderer_rigid_submit(user,source,transform,tint,surface,emission,retention);
}
typedef struct{Renderer *renderer;unsigned style;} WildSinkContext;
static bool wildlife_gpu_sink(void *user,const Mesh *source,Transform t,Color tint){
    WildSinkContext *c=user;return renderer_rigid_prepainted(c->renderer,source,t,tint,c->style);
}
static bool render_wildlife_cached(App *a,Mesh *m,const Creature *c,ModelRoot root,float gait,int detail,bool ink){
    WildSinkContext context={&a->renderer,ink?2:0};
    bool eligible=a->renderer.mobile_direct&&a->renderer.instancing_supported&&c->habitat&&!c->sapient&&!c->soldier&&combat_hit_flash(&a->game,c)<=.001f;
    if(eligible)model_wildlife_part_sink(wildlife_gpu_sink,&context);
    bool ok=model_wildlife_detail(m,c,root,a->game.time,gait,detail,a->game.terrain);
    if(eligible)model_wildlife_part_sink(NULL,NULL);
    return ok;
}
static void render_character_cached(App *a,Mesh *m,const Creature *c,ModelRoot root,float gait,bool ink){
    WildSinkContext context={&a->renderer,ink?2:0};
    bool eligible=a->renderer.mobile_direct&&a->renderer.instancing_supported&&!c->sapient&&!c->soldier&&
        (c->species==HARE||c->species==SONGBIRD||c->species==HAWK)&&combat_hit_flash(&a->game,c)<=.001f;
    if(eligible)model_wildlife_part_sink(wildlife_gpu_sink,&context);
    model_character(m,c->species,root,a->game.time+c->seed%100*.12f,gait,c->attack>0?1:0,c->hostile,c->handborn||c->species==HUMAN);
    if(eligible)model_wildlife_part_sink(NULL,NULL);
}
/* Stable 24m chunks, sorted by nearest ring. Keep small metadata globally,
   load geometry only in a 5x5 active window. Position crosses a boundary
   without rebuilding all the adjoining scenery. */
static void stream_flora(App *a,Vec3 focus){
    Renderer *r=&a->renderer;int cx=(int)floorf(focus.x/24.f),cz=(int)floorf(focus.z/24.f);
    uint32_t revision=a->terrain.land_revision;
    a->flora_occluders.count=0;a->active_flora_chunks=a->loaded_flora_chunks=a->chunk_uploads=0;
    for(int i=0;i<FLORA_CHUNK_CAP;i++)if(a->flora_chunks[i].live)a->loaded_flora_chunks++;
    unsigned budget=!a->loaded_flora_chunks?9:2;
    /* Exact neighboring geometry is retained; outer rings get the source
       far model and then a compact mesh. No global scenery upload. */
    for(int ring=0;ring<=2;ring++)for(int z=-ring;z<=ring;z++)for(int x=-ring;x<=ring;x++){
        if((abs(x)>abs(z)?abs(x):abs(z))!=ring)continue;
        int tx=cx+x,tz=cz+z;unsigned tier=ring==0?1:ring==1?2:3;
        if(a->settings.graphics==0&&ring==2)continue;
        FloraChunk *c=NULL,*slot=NULL;
        for(int j=0;j<FLORA_CHUNK_CAP;j++){FloraChunk *v=a->flora_chunks+j;
            if(v->live&&v->cx==tx&&v->cz==tz){c=v;break;}
            if(!v->live){slot=v;continue;}
            if((abs(v->cx-cx)>2||abs(v->cz-cz)>2)&&(!slot||slot->live&&v->last<slot->last))slot=v;
        }
        bool regenerate=!c||(c->revision!=revision)||(c->tier!=tier&&(ring==0||ring==2));
        /* Reuse a still-valid coarser mesh until its turn; no world holes. */
        if(regenerate&&budget&&(c||slot)){
            FloraChunk *dest=c?c:slot;Mesh m={0};SceneryOccluders oc={0};
            if(model_scenery_chunk(&m,&a->terrain,tx,tz,tier,&oc,railway_scenery_exclusion,a)){
                /* At a given tier, reduce dense geometry as a whole rather
                   than blindly truncating triangles. Preserve material seams. */
                size_t target=(ring==0?10000u:ring==1?4000u:1800u)*3;
                if(m.count>target){Mesh reduced={0};float cell=ring==0?.12f:ring==1?.20f:.35f;
                    for(unsigned j=0;j<3&&m.count>target;j++,cell*=1.5f){
                        if(leaf_mesh_cluster(&m,cell,&reduced)&&reduced.count<m.count){mesh_free(&m);m=reduced;reduced=(Mesh){0};}
                        mesh_free(&reduced);
                    }
                }
                GpuMesh gpu={0},coarse={0};bool ok=!m.count||gpu_mesh_upload(&gpu,&m);
                if(ok&&m.count>6000){
                    Mesh reduced={0};if(leaf_mesh_cluster(&m,ring==0?.24f:.55f,&reduced)&&reduced.count<m.count*4/5)gpu_mesh_upload(&coarse,&reduced);mesh_free(&reduced);
                }
                if(ok){gpu_mesh_free(&dest->gpu);gpu_mesh_free(&dest->coarse);*dest=(FloraChunk){.gpu=gpu,.coarse=coarse,.cx=tx,.cz=tz,.tier=tier,.revision=revision,.last=a->frame,.live=true};
                    dest->occluder_count=oc.count<96?oc.count:96;memcpy(dest->boxes,oc.boxes,dest->occluder_count*sizeof *dest->boxes);c=dest;budget--;a->chunk_uploads++;}
            }
            mesh_free(&m);
        }
        if(!c||!c->live)continue;c->last=a->frame;a->active_flora_chunks++;
        /* Frustum culling remains in renderer. Camera collision uses near
           occluder AABBs independent of mesh visibility. */
        renderer_scenery_chunk(r,&c->gpu,&c->coarse,ring==0);
        if(ring<=1)for(size_t j=0;j<c->occluder_count&&a->flora_occluders.count<SCENERY_OCCLUDER_LIMIT;j++)
            a->flora_occluders.boxes[a->flora_occluders.count++]=c->boxes[j];
    }
    a->loaded_flora_chunks=0;
    for(int i=0;i<FLORA_CHUNK_CAP;i++){FloraChunk *v=a->flora_chunks+i;if(!v->live)continue;
        if(abs(v->cx-cx)>2||abs(v->cz-cz)>2){gpu_mesh_free(&v->gpu);gpu_mesh_free(&v->coarse);v->live=false;}
        else a->loaded_flora_chunks++;
    }
}
static double render_clock_ms(void);
static void draw_world(App *a, Vec3 eye, Vec3 aim, Vec3 focus) {
    bool trace=getenv("LEAF_WORLD_PROFILE")&&a->frame>3&&a->frame<12;
    double mark=trace?render_clock_ms():0;
#define MARK(label,vertices) do{if(trace){double now=render_clock_ms();fprintf(stderr,"WORLD %-14s %7.2f ms %zu verts\n",label,now-mark,(size_t)(vertices));mark=now;}}while(0)
    Game *g = &a->game;
    Renderer *r = &a->renderer;
    int cells=r->mobile_direct&&a->low_end?8:16;
    int gx=(int)((focus.x+1800)/(cells*10)),gz=(int)((focus.z+1800)/(cells*10));
    int range=r->mobile_direct&&a->low_end?2:a->low_end?1:a->settings.graphics==1?1:2;
    float render_range = a->low_end ? 58 : (float[]){58, 88, 105, 140}[a->settings.graphics];
    Vec3 visible_residents[MAX_CREATURES];
    size_t resident_count=0;
    bool is_intro=a->screen==INTRO_CINEMATIC;IntroFrame intro_scene={0};
    if(is_intro)intro_frame(g,a->intro_time,&intro_scene);
    {
        for(int k=0;k<g->creature_count;k++) {
            const Creature *c=&g->creatures[k];
            if(c->alive && c->sapient && (!is_intro||!intro_hide_actor(g,&intro_scene,c)) && xzdist(focus,c->body.pos)<=render_range*.75f &&
               actor_visible(r,focus,c->body.pos,fmaxf(3.f,c->body.radius*2.5f)))
                visible_residents[resident_count++]=c->body.pos;
        }
    }
    a->active_terrain_chunks=a->terrain_uploads=0;
    bool mobile_tiles=r->mobile_direct&&a->low_end;
    unsigned terrain_budget=mobile_tiles?3:36;
    for(int ring=0;ring<=range;ring++)for(int z=gz-ring;z<=gz+ring;z++)for(int x=gx-ring;x<=gx+ring;x++){
        if((abs(x-gx)>abs(z-gz)?abs(x-gx):abs(z-gz))!=ring)continue;
        if(x<0||z<0||x*cells>=360||z*cells>=360)continue;
        bool fine=terrain_tile_wants_fine(x*cells,z*cells,cells,focus,visible_residents,resident_count);
        /* Near ring is always resident. Outer terrain streams at bounded
           upload rate, while prior tiles remain until they leave radius. */
        TerrainCache *c=terrain_chunk(a,x*cells,z*cells,cells,fine,!mobile_tiles||ring<=1||a->terrain_uploads<terrain_budget);
        if(c){a->active_terrain_chunks++;renderer_terrain(r,&c->gpu);if(c->water.count)renderer_draw(r,&c->water,true);}
    }
    if(mobile_tiles)for(int i=0;i<36;i++){TerrainCache *c=a->chunks+i;if(!c->live)continue;
        if(c->cells!=cells||abs(c->gx/cells-gx)>range||abs(c->gz/cells-gz)>range){gpu_mesh_free(&c->gpu);gpu_mesh_free(&c->water);c->live=false;}
    }
    bool chunked=r->mobile_direct&&a->low_end&&!trial_active(g)&&(reference_scenery_active(&a->terrain)||g->seed);
    if(chunked)stream_flora(a,focus);
    int cell=chunked?24:10;
    int flora_x = (int)floorf(focus.x / cell), flora_z = (int)floorf(focus.z / cell),
        turn = g->towns[0].turns;
    if (flora_x != a->flora_x || flora_z != a->flora_z || a->economy_turn != turn || a->flora_land_revision!=g->terrain->land_revision) {
        mesh_clear(&a->scratch);
        if(chunked){
            /* Only handcrafted landmarks/road decorations use the old
               cache; reference/procedural vegetation is now chunked. */
            a->extra_occluders.count=0;model_scenery_extras(&a->scratch,&a->terrain,focus,43.f,g->seed,&a->extra_occluders,railway_scenery_exclusion,a);
        }else if (!trial_active(g))
            model_terrain_detail_filtered(&a->scratch, &a->terrain, focus,
                                 a->low_end ? 43 : (float[]){43, 57, 70, 88}[a->settings.graphics],
                                 g->seed,&a->flora_occluders,railway_scenery_exclusion,a);
        if(!trial_active(g))model_opening_road_profile(&a->scratch,&a->terrain,focus,render_range,chunked);
        Mesh foreground={0};
        LeafSceneRange ranges[SCENERY_OCCLUDER_LIMIT];
        for(size_t k=0;!chunked&&k<a->flora_occluders.count;k++){
            SceneryOccluder o=a->flora_occluders.boxes[k];
            ranges[k]=(LeafSceneRange){o.first,o.count,vlerp(o.min,o.max,.5f)};
        }
        if(leaf_scene_partition(&a->scratch,&foreground,ranges,chunked?0:a->flora_occluders.count,focus,24.f,
                                a->low_end?145000:240000)){
            if(r->mobile_direct&&gpu_cluster_upload(&a->flora_near_tiles,&foreground,16.f))gpu_mesh_free(&a->flora_near);
            else{gpu_cluster_free(&a->flora_near_tiles);gpu_mesh_upload(&a->flora_near,&foreground);}
        }else{gpu_mesh_free(&a->flora_near);gpu_cluster_free(&a->flora_near_tiles);}
        mesh_free(&foreground);
        if(r->mobile_direct&&gpu_cluster_upload(&a->flora_tiles,&a->scratch,16.f))gpu_mesh_free(&a->flora);
        else{gpu_cluster_free(&a->flora_tiles);gpu_mesh_upload(&a->flora,&a->scratch);}
        a->flora_x = flora_x;
        a->flora_z = flora_z;
        a->economy_turn = turn;
        a->flora_land_revision=g->terrain->land_revision;
    }
    if(chunked)for(size_t j=0;j<a->extra_occluders.count&&a->flora_occluders.count<SCENERY_OCCLUDER_LIMIT;j++)
        a->flora_occluders.boxes[a->flora_occluders.count++]=a->extra_occluders.boxes[j];
    mesh_clear(&a->scratch);
    for (int k = 0; k < g->creature_count; k++) {
        Creature *c = &g->creatures[k];
        if (!c->alive || xzdist(focus, c->body.pos) > 40 ||
            !actor_visible(r,focus,c->body.pos,fmaxf(2.f,c->body.radius*2.f)))
            continue;
        float body = c->body.radius;
        float altitude =
            fmaxf(0, c->body.pos.y - terrain_height(&a->terrain, c->body.pos.x, c->body.pos.z));
        model_ground_shadow(&a->scratch, &a->terrain, vadd(c->body.pos, V3(.17f, 0, .22f)),
                       body * (1.4f + altitude * .12f), body * (1.8f + altitude * .12f), c->yaw,
                       .35f / (1 + altitude * .25f));
    }
    Hero *player = &g->hero;
    model_ground_shadow(&a->scratch, &a->terrain, vadd(visual_hero_position(a), V3(.22f, 0, .27f)),
                   player->species == TANUKI ? .55f : .65f,
                   player->species == TANUKI ? .79f : 1.27f, player->yaw, .47f);
    if(a->low_end&&(r->immediate||((!r->shadow_fbo||!r->low_shadow)&&r->mobile_direct))&&!trial_active(g)){
        if(r->mobile_direct){
            int cx=(int)floorf(focus.x/24.f),cz=(int)floorf(focus.z/24.f);
            if(!a->contact_valid||cx!=a->contact_x||cz!=a->contact_z||a->contact_revision!=a->terrain.land_revision){
                /* Immutable opening contacts only regenerate when a chunk or
                   land revision changes, not every frame under heat pressure. */
                Mesh contacts={0};Vec3 center=V3((cx+.5f)*24.f,focus.y,(cz+.5f)*24.f);
                model_opening_shadows(&contacts,&a->terrain,center,55.f,g->seed);
                if(!contacts.failed&&gpu_mesh_upload(&a->mobile_ground_contact,&contacts)){
                    a->contact_x=cx;a->contact_z=cz;a->contact_revision=a->terrain.land_revision;a->contact_valid=true;
                }else{mesh_append_vertices(&a->scratch,contacts.v,contacts.count);a->contact_valid=false;}
                mesh_free(&contacts);
            }
            if(a->contact_valid)renderer_ground_shadow_static(r,&a->mobile_ground_contact);
        }else model_opening_shadows(&a->scratch,&a->terrain,focus,43.f,g->seed);
    }
    if(r->mobile_direct&&r->low_end&&!trial_active(g)){
        Vec3 elder=V3(5,0,3),ume=V3(-8,0,7.5f);
        const PilgrimageStage *stage=g->pilgrimage.enabled?pilgrimage_current(&g->pilgrimage):NULL;
        if(stage&&stage->speaker&&!strcmp(stage->speaker,"Old Bunbuku"))elder=V3(stage->x,0,stage->z);
        if(xzdist(focus,elder)<render_range*.75f)model_ground_shadow(&a->scratch,&a->terrain,elder,.95f,.85f,0,.42f);
        if(xzdist(focus,ume)<render_range*.75f)model_ground_shadow(&a->scratch,&a->terrain,ume,.55f,.68f,0,.38f);
    }
    renderer_ground_shadow(r,&a->scratch);
    if(a->flora_near_tiles.count)renderer_cluster(r,&a->flora_near_tiles,true);
    else renderer_inked_mesh(r,&a->flora_near);
    if(a->flora_tiles.count)renderer_cluster(r,&a->flora_tiles,false);
    else renderer_draw(r,&a->flora,false);
    Mesh *m = &a->dynamic;
    mesh_clear(m);
    Vec3 strike_contact=V3(NAN,NAN,NAN);
    bool show_cho_wings=false;ModelRoot cho_root={0};float cho_clock=0,cho_glow=0;
    if (!trial_active(g) && xzdist(focus,V3(0,0,0))<render_range &&
        !(a->screen==WARDROBE && xzdist(focus,V3(0,0,0))<10)) {
        ModelRoot shrine={V3(0,terrain_height(&a->terrain,0,5.1f),5.1f),0,1};
        if(r->mobile_direct){
            if(!a->mobile_shrine_valid||a->mobile_shrine_y!=shrine.origin.y){
                mesh_clear(&a->scratch);model_shrine_base(&a->scratch,shrine);
                a->mobile_shrine_valid=gpu_mesh_upload(&a->mobile_shrine,&a->scratch);
                a->mobile_shrine_y=shrine.origin.y;mesh_clear(&a->scratch);
            }
            if(a->mobile_shrine_valid){renderer_inked_mesh(r,&a->mobile_shrine);model_shrine_glow(m,shrine,g->time);}
            else model_shrine(m,shrine,g->time,g->colours);
        }else model_shrine(m,shrine,g->time,g->colours);
    }
    MARK("terrain/flora",r->stream_count);
    int cx = (int)floorf(focus.x / 12), cz = (int)floorf(focus.z / 12), inside_index = -1;
    uint32_t signature =
        leaf_hash(g->seed + (a->low_end ? 1u : (unsigned)a->settings.graphics + 2));
    if (trial_active(g))
        signature = leaf_hash(signature + 100 + g->trial.kind);
    for (int j = 0; j < g->building_count; ++j) {
        const Building *b = &g->buildings[j];
        signature = leaf_hash(signature + (b->built ? j + 1 : 0) + (b->hp <= 0 ? 300u : 0u));
        if(g->terrain->reference_grid&&b->built&&b->hp>0&&room_is_source(b)&&xzdist(g->hero.body.pos,b->pos)<23.f)signature=leaf_hash(signature+(uint32_t)(j+1)*1213u);
        if(g->terrain->reference_grid&&b->built&&b->hp>0&&b->role==FARM&&xzdist(b->pos,focus)<render_range)signature=leaf_hash(signature+(uint32_t)(g->time/20.f));
    }
    uint32_t civic_candidates[MAX_BUILDINGS];
    int floor = -1;
    const Building *room = game_room_at(g, g->hero.body.pos, &floor);
    if (room)
        inside_index = (int)(room - g->buildings) * 2 + floor;
    size_t count;
    for (int j=0;j<TOWN_COUNT;j++){
        const HistoryMonument *memorial=&g->chronicle.monuments[j];
        if(memorial->placed)signature=leaf_hash(signature+1234+j*13+(memorial->hp<=0?5:0));
        const CityProject *project=&g->city_projects[j];
        if(project->active)signature=leaf_hash(signature+project->building.seed*13+project->work);
        const CivicRoadPlan *p=&g->civic_roads[j];
        signature=leaf_hash(signature+p->count+g->towns[j].road_level+g->civic_stalls[j]*103u+g->civic_plot_mask[j]*109u+(p->active?p->project.key*19+1:0));
        for(int k=0;k<p->count;k++)signature=leaf_hash(signature+p->built[k].key*7+p->built[k].stage);
        if(g->terrain->reference_grid){signature=leaf_hash(signature+g->source_well_damage[j]+17*g->civic_workbenches[j]);
            for(int k=0;k<32;k++)if(g->source_plot_damage[j][k])signature=leaf_hash(signature+13*k+g->source_plot_damage[j][k]);}
    }
    for (int j = 0; j < 3; j++)
        signature = leaf_hash(signature + g->ruin_state[j] + 2 * g->cave_state[j]);
    if (cx != a->civic_x || cz != a->civic_z || signature != a->civic_signature ||
        inside_index != a->inside_building) {
        Mesh *dynamic = m;
        m = &a->scratch;
        mesh_clear(m);
        if (trial_active(g))
            trial_mesh(m, g);
        else {
            for (int k = 0; k < 3; k++) {
                Vec3 p = ruin_defs[k].pos;
                if (xzdist(focus, p) < render_range + 25)
                    dungeon_static_mesh(m, k);
                p = cave_defs[k].pos;
                if (xzdist(focus, p) < render_range + 15)
                    cavern_static_mesh(m, k, &a->terrain);
            }
            for (int k = 0; k < 4; k++) {
                Vec3 p = harbour_defs[k].pos;
                if (xzdist(focus, p) < render_range) {
                    p.y = terrain_height(&a->terrain, p.x, p.z);
                    model_harbour(m, (ModelRoot){p, 0, 1}, k);
                }
            }
            RectXZ district = {focus.x - render_range, focus.z - render_range,
                               focus.x + render_range, focus.z + render_range};
            count = game_building_candidates(g, district, civic_candidates, MAX_BUILDINGS);
            for (size_t i = 0; i < count; ++i) {
                uint32_t j = civic_candidates[i];
                Building *b = &g->buildings[j];
                if (b->built && xzdist(focus, b->pos) < render_range){
                    bool field=g->terrain->reference_grid&&b->role==FARM&&b->hp>0&&model_source_structure(m,(ModelRoot){b->pos,b->yaw,1},SOURCE_FARM,b->town,g->time);
                    if(!field)model_building_view(m,b,inside_index>=0&&inside_index/2==(int)j?floor:-1);
                    if(!field&&g->terrain->reference_grid&&b->hp>0&&room_is_source(b)&&(inside_index<0||inside_index/2!=(int)j)&&xzdist(g->hero.body.pos,b->pos)<23.f){
                        model_source_room_furniture(m,b,0);if(room_plan(b).upper)model_source_room_furniture(m,b,1);
                    }
                }
            }
            for (int t = 0; t < TOWN_COUNT; t++) {
                Town *v = &g->towns[t];
                Vec3 p = town_defs[t].pos;
                if ((!g->terrain->reference_grid&&!g->civic_roads[t].count&&!g->civic_roads[t].active&&!g->civic_stalls[t]) || xzdist(focus, p) > render_range + 90)
                    continue;
                village_streetscape(m,g,t,focus,render_range);
                civic_roads_model(m,g,t,focus,render_range,a->low_end);
            }
            city_construction_model(m,g,focus,render_range);
            chronicle_models(m,g,focus,render_range);
            railway_generate(&a->railway, &a->terrain);
            railway_render_track(&a->railway, g, m, focus, render_range);
        }
        if(r->mobile_direct&&a->low_end&&gpu_cluster_upload(&a->civic_tiles,m,24.f))gpu_mesh_free(&a->civic);
        else{gpu_cluster_free(&a->civic_tiles);gpu_mesh_upload(&a->civic,m);}
        m = dynamic;
        a->civic_x = cx;
        a->civic_z = cz;
        a->civic_signature = signature;
        a->inside_building = inside_index;
    }
    if(a->civic_tiles.count)renderer_cluster(r,&a->civic_tiles,true);else renderer_inked_mesh(r,&a->civic);MARK("civic",r->stream_count);
    if(trial_active(g)){
        mesh_clear(&a->scratch);mesh_clear(&a->fx_shell);mesh_clear(&a->fx_cloud);
        trial_inlays(&a->scratch,g,a->low_end);
        trial_spawn_art(&a->scratch,&a->fx_shell,&a->fx_cloud,g,r->right,r->up,a->low_end,a->settings.reduced_flashes);
        renderer_flat_glow(r,&a->scratch);renderer_shell(r,&a->fx_shell);renderer_atlas_particles(r,&a->fx_cloud);
        mesh_clear(&a->scratch);mesh_clear(&a->fx_shell);mesh_clear(&a->fx_cloud);
    }

    /* Door leaves are dynamic, not part of the cached static building.
       Only visible/near doors are emitted; their transforms match physics. */
    if(!trial_active(g)){
        for(int j=0;j<g->building_count;j++){
            const Building *b=&g->buildings[j];
            if(room==b&&floor==1)continue;
            if(room_door_valid(b)&&xzdist(focus,b->pos)<render_range*.8f)
                model_room_door(m,b,room_door_angle(g,b));
        }
    }

    if (!trial_active(g))
        railway_render_trains(&a->railway, g, m, focus, render_range);
    if (!trial_active(g))
        dungeon_dynamic_mesh(m, g, focus);
    /* Original named story folk are visual anchors; the training Grove
       below reuses its existing interactable Bunbuku actor. */
    if (!trial_active(g) && a->screen != INTRO_CINEMATIC &&
        (g->mode == STORY || g->mode == SANDBOX)) {
        if(r->mobile_direct&&r->instancing_supported)hero_folk_part_sink(rigid_folk_sink,r);
        Vec3 elder = V3(5, 0, 3), ume = V3(-8, 0, 7.5f);
        elder.y = terrain_height(g->terrain, elder.x, elder.z);
        ume.y = terrain_height(g->terrain, ume.x, ume.z);
        const PilgrimageStage *stage =
            g->pilgrimage.enabled ? pilgrimage_current(&g->pilgrimage) : NULL;
        bool talking = a->screen == PILGRIMAGE_DIALOGUE || a->screen == FOLK_DIALOGUE;
        /* Join the existing archivist interaction at its own authored anchor. */
        if (stage && stage->speaker && !strcmp(stage->speaker, "Old Bunbuku")) {
            elder = V3(stage->x, 0, stage->z);
            elder.y = terrain_height(g->terrain, elder.x, elder.z);
        }
        if (xzdist(focus, elder) < render_range * .75f&&(!r->mobile_direct||actor_visible(r,focus,elder,3.f)))
            model_bunbuku(m, (ModelRoot){elder, atan2f(-elder.x,8.f-elder.z), 1.f}, g->time,
                          talking && xzdist(g->hero.body.pos, elder) < 5 ? 1 : 0, 0);
        if (xzdist(focus, ume) < render_range * .75f&&(!r->mobile_direct||actor_visible(r,focus,ume,4.f)))
            model_ume(m, (ModelRoot){ume, atan2f(-ume.x,8.f-ume.z), 1.f}, g->time,
                      talking && xzdist(g->hero.body.pos, ume) < 5 ? 1 : 0);
        static const Vec3 margins[] = {{-142, 0, -30}, {146, 0, 28}, {-30, 0, 150}, {-100, 0, 100}};
        for (int i = 0; i < 4; ++i) {
            Vec3 p = margins[i];
            if (xzdist(focus, p) > render_range * .75f)
                continue;
            p.y = terrain_height(g->terrain, p.x, p.z);
            bool speaking=a->screen==FOLK_DIALOGUE&&a->folk_dialogue==i;
            float yaw=speaking?actor_bearing(p,g->hero.body.pos,0):atan2f(-p.x,-p.z);
            model_margin_folk_pose(m,(ModelRoot){p,yaw,1},(MarginFolk)i,g->time+(speaking?a->hero_talk_age:0),speaking?1:0,a->low_end);
        }
        hero_folk_part_sink(NULL,NULL);renderer_rigid_commit(r);
    }
    /* The reference uses a heavier outline around living subjects than on
       landscape geometry. Keep the near actor batch independent of scenery
       and the far batch, so large forests cannot disable creature contours. */
    if(m->count){if(m->count<=180000)renderer_illustrated(r,m);else renderer_dynamic(r,m,false);}
    mesh_clear(m);mesh_clear(&a->scratch);
    MARK("named folk",r->stream_count);
    Mesh *actor_near=m,*actor_far=&a->scratch,*actor_glow=&a->fx_cloud;
    mesh_clear(actor_glow);
    int training_host = g->mode == TRAINING ? training_npc(&a->training, g) : -1;
    LeafFrameSubject subjects[MAX_CREATURES];size_t subject_count=0;
    LeafFrameView view={eye,r->forward,r->right,r->up,r->ray_half_width,r->ray_half_height,r->height};
    a->actor_stats=leaf_frame_budget(a->low_end);if(r->mobile_direct&&a->low_end){a->actor_stats.ink_budget=65000;a->actor_stats.detail_budget=75000;a->actor_stats.total_budget=115000;}
    float actor_x[MAX_CREATURES],actor_z[MAX_CREATURES],actor_distance[MAX_CREATURES];
    uint32_t actor_ids[MAX_CREATURES],in_range[MAX_CREATURES];size_t active=0;
    for(int i=0;i<g->creature_count;i++){
        Creature *c=&g->creatures[i];if(is_intro&&intro_hide_actor(g,&intro_scene,c))continue;ActorMotion *actor=&a->actor_motion[i];
        bool dying=beast_spec(c->species)&&(source_foe_dying_age(g,c)>=0||actor_motion_dying(actor,c,g->time));
        if(!c->alive&&!dying){a->actor_lod[i].ready=false;continue;}
        actor_x[active]=c->body.pos.x;actor_z[active]=c->body.pos.z;actor_ids[active++]=(uint32_t)i;
    }
    size_t accepted=leaf_near_xz(actor_x,actor_z,active,focus.x,focus.z,
                                render_range*.75f,false,in_range,actor_distance,MAX_CREATURES);
    for(size_t candidate=0;candidate<accepted;candidate++){
        int i=(int)actor_ids[in_range[candidate]];Creature *c=&g->creatures[i];
        bool social=(a->screen==DIALOGUE&&a->talking_to==i)||
            (a->screen==MOD_DIALOGUE&&a->mod_dialogue&&mod_actor_matches(c,a->mod_dialogue->actor));
        float size=c->species==HARE?.59f:c->species==SONGBIRD?.46f:
                   c->species==DEER?1.22f:(c->species==FOX||c->species==WOLF)?1.04f:
                   fmaxf(.85f,c->body.radius*1.55f);
        if(c->sapient)size=fmaxf(size,1.1f);
        if(beast_spec(c->species))size=fmaxf(size,1.65f);
        LeafFrameSubject subject={.id=(uint32_t)i,.key=c->seed^((uint32_t)c->species<<24),
            .center=vadd(c->body.pos,V3(0,size*.65f,0)),.radius=size,
            .important=social||i==training_host,.urgent=c->hostile&&c->attack>0};
        leaf_frame_subject(&subject,view);
        /* Offscreen neighbors only matter as shadow casters, not for art. */
        if(!subject.visible&&!subject.important&&(r->mobile_direct||actor_distance[candidate]>9.f))continue;
        subjects[subject_count++]=subject;
    }
    leaf_frame_sort(subjects,subject_count);
    for(size_t si=0;si<subject_count;si++){
        LeafFrameSubject *subject=&subjects[si];int i=(int)subject->id;Creature *c=&g->creatures[i];
        ActorMotion *actor=&a->actor_motion[i];
        int detail=leaf_frame_detail(subject,&a->actor_lod[i],a->low_end,actor_near->count+actor_far->count);
        bool wants_ink=leaf_frame_wants_ink(subject,&a->actor_stats);
        if(((c->species>=IMP&&c->species<=DASH)||c->species==COMMA)&&detail==2){
            /* Sculpted paws/fists are the most expensive starter-foe parts.
               Favor their lower-resolution identical contours over losing
               the whole character's ink outline to the frame budget. */
            size_t estimated=c->species==IMP?225000:c->species==COMMA?120000:c->species==DASH?95000:42000;
            size_t left=a->actor_stats.ink_budget-a->actor_stats.ink_vertices;
            if(a->low_end||(wants_ink&&estimated>left))detail=1;
        }
        if(c->habitat&&!c->sapient&&!subject->important){
            /* The source sculpts for a tiny rabbit/bird are surprisingly
               expensive (four sculpted paws / two skinned wings). Retain
               their contour on screen before spending on microscopic detail. */
            bool small=c->species==HARE||c->species==HAWK||c->species==SONGBIRD;
            const size_t quad_cost[]={13500,28000,57000},small_cost[]={36500,36500,210000};
            const size_t *cost=small?small_cost:quad_cost;
            if(small&&detail==2&&subject->pixels<240)detail=1;
            if(wants_ink){
                size_t remain=a->actor_stats.ink_budget-a->actor_stats.ink_vertices;
                while(detail>0&&cost[detail]>remain)detail--;
            }
        }
        m=wants_ink?actor_near:actor_far;
        float gait = clampf(hypotf(c->body.velocity.x, c->body.velocity.z) / 3, 0, 1);
        ModelRoot root = {c->body.pos, c->yaw,
                          c->species == DEER    ? 1.15f
                          : c->species == HUMAN ? 1.1f
                                                : .88f};

        size_t start = m->count;double actor_start=trace?render_clock_ms():0;
        bool social=(a->screen==DIALOGUE&&a->talking_to==i)||
            (a->screen==MOD_DIALOGUE&&a->mod_dialogue&&mod_actor_matches(c,a->mod_dialogue->actor));
        bool speaker=social&&a->dialogue_reveal<dialogue_length(a,a->screen==MOD_DIALOGUE?mod_text(a,a->mod_dialogue->text):a->dialogue);
        if(social)root.yaw=actor_bearing(c->body.pos,g->hero.body.pos,root.yaw);
        root.scale *= (.86f+c->appearance*.042f)*life_stature(g,c);
        if(g->terrain->reference_grid&&c->habitat&&!c->sapient)root.scale=1.f;
        if((c->species>=IMP&&c->species<=OPEN_PARENTHESIS)||(c->species>=GREAT_ASTERISK&&c->species<=AMPERSAND))root.scale=1;
        if(c->mod_actor&&mod_ext_render_actor_key_materials(&a->mods->extension,mod_active_mask(a->mods),c->mod_actor,m,(ModelRoot){root.origin,root.yaw,1},g->time,app_mod_material,a)){
            /* A registered, active native ModC rig owns the actor's appearance. */
        }else if(c->citizen&&c->soldier&&c->town>=0&&c->town<TOWN_COUNT){
            bool striking=military_guard_striking(g,c);
            float walk=military_walk_angle(g->time,source_actor_identity(g,c),striking);
            float swing=military_guard_strike_progress(g,c);
            const Town *town=&g->towns[c->town];
            root.scale=1.f;
            if(!striking&&town->alarm_until<=g->time&&xzdist(c->body.pos,g->hero.body.pos)>18.f)
                model_military_soldier_shared(m,root,c->town,town_defs[c->town].human,
                    c->role<town->armor,c->role<town->weapons,walk,detail<2);
            else model_military_soldier(m,root,c->town,town_defs[c->town].human,
                    c->role<town->armor,c->role<town->weapons,walk,swing,detail<2);
        }else if(c->species==MOTH_SPIRIT){
            root.scale=1;model_source_moth(m,actor_glow,root,g->time,c->harmony);
        }else if(c->species==WISP&&(c->mod_actor||c->shrine)){
            root.scale=1;
            model_source_wisp(actor_glow,root,g->time,c->harmony,c->hostile,
                              c->attack>0?clampf(1-c->attack/.4f,0,1):0);
        }else if (i == training_host) {
            root.scale = .80f;
            model_bunbuku(m, root, g->time, a->training_talk && a->screen == DIALOGUE ? 1 : 0, 0);
        } else if (mod_actor_matches(c, "lantern-moth.wick")) {
            root.scale = .88f;
            model_ume(m, root, g->time,
                      a->screen == MOD_DIALOGUE && a->mod_dialogue &&
                              !strcmp(a->mod_dialogue->actor, "lantern-moth.wick")
                          ? 1
                          : 0);
        } else if (beast_spec(c->species)){
            if(g->terrain->reference_grid&&c->species>=LANTERN_MOTH&&c->species<=REDACTOR)root.scale=1.f;
            FoePose pose=foe_pose_sample(actor,c,g->time,gait);
            float born=trial_spawn_age(g,c);
            if(born>=0){pose.emerge=smoothstep(0,.9f,born);if(born<.9f)pose.walk=pose.lunge=pose.crouch=0;}
            float srcage=source_foe_emerge_age(g,c),death=source_foe_dying_age(g,c);
            if(srcage>=0){float duration=source_foe_emerge_duration(c);pose.emerge=smoothstep(0,duration,srcage);if(srcage<duration)pose.walk=pose.lunge=pose.crouch=0;}
            if(death>=0){pose.dying=clampf(death/.8f,0,1);pose.walk=pose.lunge=pose.crouch=pose.guard=0;}
            const SourceBeastAttack *phase=g->terrain->reference_grid&&g->mode==STORY?beast_source_profile(c->species,c->combat_stage,(AttackKind)c->attack_kind):NULL;
            if(phase&&c->attack<0){float progress=clampf(1+c->attack/phase->strike,0,1);pose.crouch=1-smoothstep(0,.46f,progress);pose.lunge=smoothstep(.02f,.46f,progress)*(1-smoothstep(.75f,1,progress));pose.walk=0;}
            if(g->terrain->reference_grid&&c->species==REDACTOR)pose=beast_redactor_pose(g,c,pose);
            beast_model_render_pose(m,c,root,pose,detail<2);
        }
        else {
            ResidentActivity activity=speaker?RES_SPEAK:social?RES_SOCIAL:gait>.15f?RES_WALK:RES_IDLE;
            if(activity==RES_IDLE&&c->citizen&&!c->soldier&&c->town>=0) {
                int schedule=resident_schedule_kind(g,c);
                float friend_yaw;
                if(resident_mind_social(g,c,&friend_yaw)){activity=RES_SOCIAL;root.yaw=friend_yaw;}
                else if(schedule==0)activity=RES_REST;
                else if(schedule==1&&xzdist(focus,c->body.pos)<22&&
                    xzdist(resident_destination(g,c),c->body.pos)<=resident_arrival_radius(c)+.25f)activity=RES_WORK;
            }
            float clock=g->time+c->seed%100*.12f;
            ResidentPose resident=resident_pose(clock,c->phase*.25f,social?0:gait,c->job,activity,a->hero_talk_age,c->seed);
            if(model_resident_motion(m,c,root,clock,resident,
                                detail)) {
            /* The resident rig owns its clothing and occupational accessories. */
        } else if (render_wildlife_cached(a,m,c,root,gait,detail,wants_ink)) {
            /* Age and species are part of the wildlife silhouette. */
        } else if (c->species == TANUKI && !c->handborn)
            model_poko(m, root, g->time + c->seed % 100 * .12f, gait, 0, c->attack > 0 ? 1 : 0, 0,
                       a->screen == DIALOGUE && a->talking_to == i &&
                           a->dialogue_reveal < dialogue_length(a, a->dialogue));
        else if (c->species == SERPENT)
            model_serpent_hero(m, root, g->time + c->seed % 100 * .12f, gait, 0,
                               c->attack > 0 ? 1 : 0, 0, false);
        else
            render_character_cached(a,m,c,root,gait,wants_ink);
        }
        float flash=combat_hit_flash(g,c)*(a->settings.reduced_flashes?.24f:.60f);
        if(flash>.001f)for(size_t i=start;i<m->count;i++)m->v[i].color=color_mix(m->v[i].color,RGB(1,.90f,.64f),flash);
        /* The original grounds every living foe and NPC after articulation.
           In particular this cancels the below-floor displacement during ink
           emergence while retaining the gradual scale-up of the whole rig. */
        if(c->alive&&(beast_spec(c->species)||c->sapient||c->soldier))
            actor_ground_pose(m,start,root.origin,terrain_height,g->terrain);

        if(trace)fprintf(stderr,"ACTOR %d species %d habitat %d detail %d verts %zu %.2f ms\n",i,c->species,c->habitat,detail,m->count-start,render_clock_ms()-actor_start);
        if(c->species==IMP||c->species==REDACTOR)beast_imp_glow_extract(m,start,actor_glow);
        if(!leaf_frame_commit(&a->actor_stats,actor_near,actor_far,m,start,detail,subject)){
            /* Preserve prior complete actors if a bounded allocation fails. */
            m->count=start;m->failed=false;
        }

    }
    renderer_rigid_commit(r);
    if(actor_near->count)renderer_character_ink(r,actor_near,false);MARK("wild actors",r->stream_count);
    if(actor_far->count)renderer_dynamic(r,actor_far,false);
    if(actor_glow->count)renderer_flat_glow(r,actor_glow);mesh_clear(actor_glow);
    mesh_clear(actor_near);mesh_clear(actor_far);m=actor_near;
    /* Source shell warnings are separate from opaque actors and rival tells. */
    Mesh *legacy=&a->scratch;mesh_clear(legacy);
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=&g->creatures[i];if(!c->alive||!c->hostile||xzdist(focus,c->body.pos)>32)continue;
        if(rival_species(c->species)){
            rival_tell_mesh(legacy,g,c,foe_pose_sample(&a->actor_motion[i],c,g->time,0));
            if(c->attack<0){rival_strike_visual(legacy,g,c);continue;}
        }
        if(c->attack<=0)continue;
        if(!mod_combat_warning(g,c,m)&&beast_spec(c->species))beast_warning(m,g,c,a->low_end);
        else mesh_ring(legacy,vadd(c->body.pos,V3(0,.10f,0)),c->species==GUARDIAN?3.5f:1.7f,.095f,48,RGBA(.89f,.32f,.13f,.7f));
    }
    renderer_shell(r,m);renderer_magic_glow(r,legacy);mesh_clear(m);mesh_clear(legacy);
    if (a->screen == INTRO_CINEMATIC) {
        IntroFrame frame;
        intro_frame(g, a->intro_time, &frame);
        mesh_clear(&a->scratch);intro_models_split(g,&frame,m,&a->scratch);renderer_flat_glow(r,&a->scratch);mesh_clear(&a->scratch);
    } else if (a->screen == MODEL_WORKSHOP) {
        ModelRoot stage = {V3(0, terrain_height(&a->terrain, 0, -2), -2), a->frame * .012f, 1.4f};
        Species s = (Species)a->workshop_model;
        if (s == TANUKI)
            model_poko_outfit(m, stage, g->time, 0, 0, 0, 0, false, g->hero.outfit);
        else if (s == SERPENT)
            model_serpent_hero_outfit(m, stage, g->time, 0, 0, 0, 0, false, g->hero.outfit);
        else {
            Creature c = {.species = s, .hp = 100, .max_hp = 100, .alive = true};
            if (beast_spec(s))
                beast_model(m, &c, stage, g->time, 0);
            else
                model_character(m, s, stage, g->time, 0, 0, false, s == HUMAN);
        }
    } else if (a->screen == CHARACTER_SELECT) {
        model_poko(m, (ModelRoot){V3(-1.85f, .08f, -2), .14f, 1.55f}, a->frame * .016f, 0, 0, 0, 0,
                   false);
        model_serpent_hero(m, (ModelRoot){V3(1.85f, .08f, -2), -.14f, 1.35f}, a->frame * .016f, 0,
                           0, 0, 0, false);
    } else {
        Hero *h = &g->hero;
        float gait = clampf(hypotf(h->body.velocity.x, h->body.velocity.z) / 5, 0, 1),
              strike = fmaxf(drum_motion(g),g->combat.slashing?1-combat_slash_progress(g):0),
              roll = g->combat.rolling?1-combat_roll_progress(g):0;
        Vec3 npc;
        float npc_height;
        float body_yaw = a->screen==PLAY?combat_action_yaw(g,a->camera.body_yaw):h->yaw;
        Vec3 hero_mark=visual_hero_position(a);
        bool hero_talking=dialogue_subject(a,&npc,&npc_height);
        if (hero_talking) {
            body_yaw=actor_bearing(h->body.pos,npc,body_yaw);
            if (a->screen != PILGRIMAGE_DIALOGUE ||
                xzdist(h->body.pos,npc)>1.40f)
                hero_mark=dialogue_player_mark(g,npc,npc_height);
        }
        WaterSample hero_water=water_sample(g->terrain,h->body.pos.x,h->body.pos.z);
        float swim=hero_water.wet&&h->body.pos.y<WATER_LEVEL+.04f&&g->time>=h->tidewalk_until?
            smoothstep(.28f,.66f,hero_water.depth):0;
        float pose_cast=a->screen==GRIMOIRE?fmaxf(a->camera.close,a->cast_motion):a->cast_motion;
        if(a->cast_pending)pose_cast=smoothstep(0,.35f,1-a->cast_wait/fmaxf(.001f,a->cast_wait_total));
        float pose_clock=g->time;
        if(a->screen==PHOTO){gait=strike=roll=0;pose_cast=a->photo.cast_pose?1:0;pose_clock+=a->photo.clock;}

        if(m->count<=180000)renderer_illustrated(r,m);else renderer_dynamic(r,m,false);
        mesh_clear(m);
        size_t hero_first=m->count;
        if (h->species == TANUKI){
            WildSinkContext hero_context={r,3};
            bool gpu_hero=r->mobile_direct&&r->instancing_supported;
            if(gpu_hero)hero_poko_part_sink(wildlife_gpu_sink,&hero_context);
            model_poko_motion(m,(ModelRoot){hero_mark,title_scene(a)?OPENING_YAW:body_yaw,POKO_WORLD_SCALE},
                pose_clock,gait,pose_cast,strike,roll,hero_talking,h->outfit,
                smoothstep(5,6.4f,a->hero_idle),a->hero_hurt,(HeroMotion){
                   .air=a->hero_air*(1-swim),.vertical_speed=h->body.velocity.y,.glide=a->hero_glide*(1-swim),.swim=swim,
                   .landing=a->hero_landing,.combo=g->combat.slashing&&!drum_busy(g)?g->combat.slash_index:0,
                   .slash_progress=combat_slash_progress(g),
                   .drumming=drum_busy(g),.drum_progress=1-(g->deeds.drum_end-g->time)/.95f,
                   .dodging=g->combat.rolling,.dodge_progress=combat_roll_progress(g),.strike_contact=&strike_contact,
                   .source_rig=g->terrain->reference_grid,.equipped={h->equipped[0],h->equipped[1],h->equipped[2]},.portable_loom=h->school==LOOM,.talk_age=a->hero_talk_age,.has_stride=true,.stride=g->combat.stride,.speed=hypotf(h->body.velocity.x,h->body.velocity.z)/(g->terrain->reference_grid?7.f:5.f),.high_detail=!a->low_end||a->screen==WARDROBE||a->screen==GRIMOIRE,.contacts=a->screen==PLAY?&a->poko_contacts:NULL});
            if(gpu_hero){hero_poko_part_sink(NULL,NULL);renderer_rigid_commit(r);}
        }else
            model_serpent_grounded(m, (ModelRoot){hero_mark, body_yaw, g->terrain->reference_grid?1.f:1.15f},
                                  pose_clock, gait, pose_cast, strike, roll,hero_talking,h->outfit,
                                  (HeroMotion){.air=a->hero_air,.landing=a->hero_landing,
                                     .combo=g->combat.slashing&&!drum_busy(g)?g->combat.slash_index:0,
                                     .slash_progress=combat_slash_progress(g),
                                     .drumming=drum_busy(g),.drum_progress=1-(g->deeds.drum_end-g->time)/.95f,
                                     .dodging=g->combat.rolling,.dodge_progress=combat_roll_progress(g),.strike_contact=&strike_contact,.source_rig=g->terrain->reference_grid,.equipped={h->equipped[0],h->equipped[1],h->equipped[2]},.portable_loom=h->school==LOOM,.talk_age=a->hero_talk_age,.has_stride=true,.stride=g->combat.stride,.speed=hypotf(h->body.velocity.x,h->body.velocity.z)/(g->terrain->reference_grid?7.f:5.f),.hurt=a->hero_hurt,.vertical_speed=h->body.velocity.y},
                                  terrain_height,g->terrain,h->body.grounded);
        for(size_t i=hero_first;i<m->count;i++)
            if(m->v[i].art[2]!=188&&m->v[i].art[2]!=184)m->v[i].art[0]=(uint8_t)(h->species==TANUKI?230:214);
        renderer_character_ink(r,m,true);mesh_clear(m);MARK("hero",r->stream_count);
        bool on_title = title_scene(a);
        if (on_title ||
            (a->screen!=WARDROBE && (trial_active(g)||g->mode == STORY || g->mode == TRAINING || g->mode == SANDBOX))) {
            float clock = on_title ? a->frame * .016f : g->time;
            const PilgrimageStage *stage =
                g->pilgrimage.enabled ? pilgrimage_current(&g->pilgrimage) : NULL;
            bool speaking = (g->notice_time > 0 && !strncmp(g->notice, "Cho:", 4)) ||
                            (a->screen == PILGRIMAGE_DIALOGUE && stage && stage->speaker &&
                             !strcmp(stage->speaker, "Cho"));
            cho_root=cho_orbit(visual_hero_position(a),clock,a->screen==GRIMOIRE||a->cast_motion>0);
            if(trial_active(g))cho_root=cho_arena_orbit(visual_hero_position(a),clock,a->screen==GRIMOIRE||a->cast_motion>0);
            if(room){
                /* Cho perches ahead to one shoulder in tight interiors;
                   don't orbit directly between the room camera and Poko. */
                Vec3 player=visual_hero_position(a);
                Vec3 ahead=vunit(V3(player.x-eye.x,0,player.z-eye.z));
                Vec3 side=V3(ahead.z,0,-ahead.x);
                Vec3 p=vadd(player,vadd(vmul(ahead,.55f),vadd(vmul(side,.80f),V3(0,1.15f,0))));
                if(!room_contains(room_plan(room),floor==1,room_local(room,p),-.12f))
                    p=vsub(p,vmul(side,1.50f));
                cho_root.origin=p;cho_root.scale=1.30f;
            }
            cho_clock=clock;cho_glow=speaking?1.4f:.2f;show_cho_wings=true;
            if(trial_active(g)){
                mesh_clear(&a->scratch);
                model_cho_source(m,&a->scratch,cho_root,cho_clock,cho_glow);
                renderer_illustrated(r,m);renderer_flat_glow(r,&a->scratch);
                mesh_clear(m);mesh_clear(&a->scratch);show_cho_wings=false;
            }else{
                size_t first=m->count;model_cho_body(m,cho_root,cho_clock,cho_glow);mesh_retain_color(m,first,.92f);
            }
        }
    }

    mesh_clear(&a->scratch);
    typedef struct {Vec3 p;float lit,time;} VisibleLamp;
    VisibleLamp lamps_visible[MAX_OBJECTS+8];unsigned lamp_count=0;
    bool keep_lamps=r->mobile_direct;
    unsigned static_props[MAX_OBJECTS],static_count=0;
    if(!g->seed&&(g->mode==STORY||g->mode==SANDBOX)){
        static const float lamps[][2]={{-4,8},{4.8f,7.6f},{-7.5f,2},{9,-2},{11.5f,18.5f},{18.5f,21},{20.5f,32.5f},{24,38.5f}};
        for(unsigned k=0;k<8;k++){
            Vec3 p=V3(lamps[k][0],terrain_height(g->terrain,lamps[k][0],lamps[k][1]),lamps[k][1]);
            if(p.y>-.8f&&xzdist(p,focus)<render_range&&actor_visible(r,focus,p,3.f)){
                if(keep_lamps)lamps_visible[lamp_count++]=(VisibleLamp){p,.65f,0};
                else model_stone_lantern(&a->scratch,(ModelRoot){p,0,1},0,.65f);
            }
        }
    }
    for(int k=0;k<g->object_count;k++){
        const WorldObject *object=&g->objects[k];
        if(is_intro&&intro_hide_object(&intro_scene,object))continue;
        if(a->screen==WARDROBE&&xzdist(focus,object->body.pos)<6.f)continue;
        if(xzdist(focus,object->body.pos)<render_range&&actor_visible(r,focus,object->body.pos,3.f)&&object->role!=SHRINE_PLINTH){
            if(keep_lamps&&object->kind==OBJECT_LANTERN){
                if(object->active)lamps_visible[lamp_count++]=(VisibleLamp){object->body.pos,object->radiance,g->time};
            }else if(r->mobile_direct&&world_object_static_base(object)){
                static_props[static_count++]=(unsigned)k;model_world_object_detail(m,object,g->time);
            }else model_world_object_pose(object->kind==OBJECT_LANTERN?&a->scratch:m,object,g->object_rotation[k],g->time);
        }
    }
    if(keep_lamps){
        uint64_t sig=UINT64_C(1469598103934665603);
        for(unsigned i=0;i<lamp_count;i++){
            uint32_t bits[4];memcpy(bits,&lamps_visible[i].p,12);bits[3]=lamps_visible[i].lit<.5f;
            for(unsigned j=0;j<4;j++)sig=(sig^bits[j])*UINT64_C(1099511628211);
        }
        sig=(sig^lamp_count)*UINT64_C(1099511628211);
        if(!a->mobile_lamps_valid||a->mobile_lamp_signature!=sig){
            for(unsigned i=0;i<lamp_count;i++)model_stone_lantern_base(&a->scratch,(ModelRoot){lamps_visible[i].p,0,1},lamps_visible[i].lit);
            a->mobile_lamps_valid=gpu_mesh_upload(&a->mobile_lamps,&a->scratch);
            a->mobile_lamp_signature=sig;
            if(a->mobile_lamps_valid)mesh_clear(&a->scratch);
        }
        if(a->mobile_lamps_valid)renderer_inked_mesh(r,&a->mobile_lamps);
        for(unsigned i=0;i<lamp_count;i++)model_stone_lantern_flame(&a->scratch,(ModelRoot){lamps_visible[i].p,0,1},lamps_visible[i].time,lamps_visible[i].lit);
    }
    if(a->scratch.count)renderer_illustrated(r,&a->scratch);
    mesh_clear(&a->scratch);
    if(r->mobile_direct){
        uint64_t sig=UINT64_C(1469598103934665603);
        for(unsigned i=0;i<static_count;i++){
            unsigned k=static_props[i];const WorldObject *o=g->objects+k;
            uint32_t bits[11]={0};memcpy(bits,&o->body.pos,12);
            if(o->kind==OBJECT_STONE&&!o->shrine||o->kind==OBJECT_CRATE||o->kind==OBJECT_BARREL||o->kind==OBJECT_POT)memcpy(bits+3,&g->object_rotation[k],16);
            memcpy(bits+7,&o->body.radius,4);
            if(o->kind==OBJECT_WITHERED||o->kind==OBJECT_SPROUT)memcpy(bits+8,&o->growth,4);
            bits[9]=(unsigned)o->kind|((unsigned)o->element<<8)|((unsigned)o->shrine<<16)|((unsigned)o->role<<24);bits[10]=k;
            for(unsigned j=0;j<11;j++)sig=(sig^bits[j])*UINT64_C(1099511628211);
        }
        sig=(sig^static_count)*UINT64_C(1099511628211);
        if(!a->mobile_props_valid||a->mobile_prop_signature!=sig){
            for(unsigned i=0;i<static_count;i++){unsigned k=static_props[i];model_world_object_base(&a->scratch,g->objects+k,g->object_rotation[k]);}
            a->mobile_props_valid=gpu_mesh_upload(&a->mobile_static_props,&a->scratch);a->mobile_prop_signature=sig;
            if(!a->mobile_props_valid)mesh_append_vertices(m,a->scratch.v,a->scratch.count);
        }
        if(a->mobile_props_valid)renderer_draw(r,&a->mobile_static_props,false);
        mesh_clear(&a->scratch);
    }
    MARK("world props",m->count);
    landmarks_draw(m, g, focus, render_range);
    if(!trial_active(g)){landmark_fragment_glow(&a->scratch,g,focus,render_range);
        renderer_flat_glow(r,&a->scratch);mesh_clear(&a->scratch);}
    if (g->mode == TRAINING) {
        Vec3 mark;
        if (training_marker(&a->training, g, &mark)) {
            mesh_ring(m, vadd(mark, V3(0, .06f, 0)), .9f, .055f, 42, RGB(.96f, .77f, .32f));
            mesh_tube(m, vadd(mark, V3(0, .65f, 0)),
                      vadd(mark, V3(0, .9f + .15f * sinf(g->time * 3), 0)), .13f, .025f, 10,
                      RGB(.98f, .86f, .48f));
        }
    }
    if(g->mode==STORY||g->mode==SANDBOX){
        if(magic_travel_tide(g))mesh_ring(m,vadd(g->hero.body.pos,V3(0,.08f,0)),.95f,.025f,24,RGB(.35f,.72f,.94f));
        if(magic_travel_wind(g))mesh_ring(m,vadd(g->hero.body.pos,V3(0,.33f,0)),.66f,.025f,18,RGB(.48f,.88f,.48f));
        for(int k=0;k<TRAVEL_CACHE_COUNT;k++){
            if(!(g->hero.travel_known&(1u<<k))||(g->hero.travel_found&(1u<<k)))continue;
            const TravelCache *c=magic_travel_caches+k;Vec3 p=V3(c->x,0,c->z);
            if(xzdist(p,focus)>fminf(render_range,100))continue;
            p.y=terrain_height(g->terrain,p.x,p.z)+.09f;
            Color hue=k==0||k==6?RGB(.35f,.72f,.94f):k==1||k==4?RGB(.48f,.88f,.48f):k==5?RGB(.67f,.85f,1):RGB(.98f,.79f,.32f);
            mesh_ring(m,p,1.55f,.035f,24,hue);
            mesh_ring(m,vadd(p,V3(0,.04f,0)),.84f,.03f,18,hue);
            mesh_ellipsoid(m,vadd(p,V3(0,1.35f+.22f*sinf(g->time*2),0)),V3(.26f,.41f,.26f),g->time,4,2,hue);
            for(int j=0;j<4;j++)mesh_ring(m,vadd(p,V3(0,2+j*1.4f,0)),.48f+.22f*j,.018f,12,hue);
        }
    }
    MARK("landmarks",m->count);
    pilgrimage_draw(m, g, &g->pilgrimage, focus, render_range);
    if (!trial_active(g)) {
        heritage_draw(m, g, focus, render_range);
        community_artifact_draw(m,g,focus,render_range);
        community_front_draw(m, g, focus, render_range);
        conquest_models(m,g,focus,render_range);
        if(g->terrain->reference_grid&&g->mode==STORY&&!g->pilgrimage.accord)for(int t=0;t<TOWN_COUNT;t++){
            Vec3 p=community_source_beacon(g,t);if(xzdist(p,focus)>render_range)continue;
            Color hue=(g->source_raid_active&(1u<<t))?RGB(.88f,.26f,.25f):RGB(.91f,.66f,.27f);
            mesh_tube(m,p,vadd(p,V3(0,1.7f,0)),.17f,.12f,8,RGB(.51f,.40f,.37f));
            mesh_ellipsoid(m,vadd(p,V3(0,1.74f,0)),V3(.30f,.39f,.30f),0,8,4,hue);
            mesh_ring(m,vadd(p,V3(0,.06f,0)),1.1f,.04f,16,hue);
        }
    }
    MARK("heritage",m->count);
    for(unsigned k=0;k<MAX_SOURCE_REWARDS;k++){
        const SourceReward *d=g->source_rewards+k;if(!d->active||xzdist(focus,d->pos)>50)continue;
        float age=g->time-d->born;if(age>=32&&sinf(age*18)<=0)continue;
        float appear=smoothstep(0,.35f,age);if(appear<.01f)continue;
        Vec3 p=vadd(d->pos,V3(0,(d->kind==REWARD_INK?.62f:.75f)+.10f*sinf(g->time*3),0));
        if(d->kind==REWARD_MON){
            float yaw=g->time*3.2f;Vec3 axis=V3(sinf(yaw),0,cosf(yaw));
            Vec3 span=vmul(axis,.05f*appear);Color c=RGB(.98f,.79f,.31f);
            mesh_tube(m,vsub(p,span),vadd(p,span),.30f*appear,.30f*appear,12,c);
            mesh_tube(m,vsub(p,vmul(axis,.057f*appear)),vadd(p,vmul(axis,.057f*appear)),.09f*appear,.09f*appear,8,RGB(.45f,.30f,.12f));
        }else if(d->kind==REWARD_INK){
            mesh_ellipsoid(m,p,vmul(V3(.17f,.21f,.17f),appear),0,10,6,RGB(.16f,.23f,.58f));
            mesh_ellipsoid(m,vadd(p,V3(.06f,.04f,.12f)),vmul(V3(.05f,.05f,.05f),appear),0,6,4,RGB(.60f,.90f,1));
        }else{
            float a=appear*(1+.12f*fmaxf(0,sinf(g->time*7)));Color c=RGB(.92f,.22f,.32f);
            mesh_ellipsoid(m,vadd(p,V3(.10f,0,0)),vmul(V3(.14f,.14f,.12f),a),0,8,4,c);
            mesh_ellipsoid(m,vadd(p,V3(-.10f,0,0)),vmul(V3(.14f,.14f,.12f),a),0,8,4,c);
            mesh_tube(m,vadd(p,V3(0,-.28f*a,0)),p,.015f*a,.19f*a,8,c);
        }
    }
    for (int k = 0; k < MAX_LOOT; k++) {
        Loot *l = &g->loot[k];
        if (l->active && xzdist(focus, l->pos) < 50) {
            Vec3 p = vadd(l->pos, V3(0, .24f + .05f * sinf(g->time * 4), 0));
            mesh_ellipsoid(m, p, V3(.12f, .17f, .12f), g->time, 10, 5, RGB(.92f, .78f, .42f));
        }
    }
    for (int k = 0; !trial_active(g) && k < gear_forage_count(g); k++) {
        Vec3 p = gear_forage_def(g,k)->pos;
        if (gear_forage_ready(g,k) <= g->time && xzdist(focus, p) < 40) {
            p.y = terrain_height(g->terrain, p.x, p.z) + .18f;
            mesh_ellipsoid(m, p, V3(.18f, .23f, .16f), 0, 14, 7, RGB(.38f, .74f, .53f));
            mesh_ring(m, vsub(p, V3(0, .16f, 0)), .42f, .028f, 30, RGB(.8f, .73f, .34f));
        }
    }
    for (int k = 0; k < MAX_CARAVANS; k++) {
        Caravan *c = &g->caravans[k];
        if (!c->active || xzdist(focus, c->pos) > render_range)
            continue;
        caravan_model(m,g,k);
    }
    if(!trial_active(g)){refugee_draw(m,g,focus,render_range,a->low_end);resources_draw(m,g,focus,render_range,a->low_end);}
    MARK("resources",m->count);
    if (!trial_active(g)){
        mod_render(a->mods,m,focus);
        mod_ext_render_placements_materials(&a->mods->extension,mod_active_mask(a->mods),m,focus,g->time,terrain_height,g->terrain,app_mod_material,a);
        for(int mi=0;mi<a->mods->count;mi++)if(mod_is_active(a->mods,mi)){
            const ModMetadata*d=&a->mods->mods[mi];for(int j=0;j<d->model_count;j++){const ModModel*model=&a->mods->models[d->model_first+j];if(!model->material[0])continue;
                Mesh part={0};mod_render_model(model,&part,focus);if(part.count&&!app_mod_material(a,&part,model->material))mesh_append_vertices(m,part.v,part.count);mesh_free(&part);}
        }
    }
    MARK("mods",m->count);
    bool casting=a->cast_pending||a->cast_motion>0;
    bool drawing=a->screen==GRIMOIRE;
    LeafRitualPose ritual=leaf_ritual_pose(a->apparatus_clock,a->cast_pending,a->cast_wait,
        a->cast_wait_total,casting,a->cast_motion);
    School visual = a->cast_pending ? a->queued_school
                    : casting       ? a->cast_visual_school
                                    : a->editor_school;
    const char *page = a->cast_pending ? a->queued_source
                       : casting       ? a->training_cast_source
                                       : a->source;
    float fov = r->fov > 0 ? r->fov : 57 * LEAF_PI / 180;
    if ((drawing || casting) && visual == LOOM && (a->screen == PLAY || drawing))
        model_loom_animated(m,eye,aim,fov,a->apparatus_clock,casting,hud_layout(a)==3,page,a->caret,ritual);
    renderer_dynamic(r, m, false);
    mesh_clear(m);
    MARK("world stream",r->stream_count);
    if(show_cho_wings) model_cho_wings(m,cho_root,cho_clock,cho_glow);
    if(!trial_active(g))visible_water_ripples(m,g,focus,a->low_end);
    if (a->screen == PLAY || drawing) {
        if ((drawing || casting) && visual == MANDALA) {
            float yaw = atan2f(aim.x - eye.x, aim.z - eye.z);
            renderer_effects(r,m);mesh_clear(m);
            size_t cut=model_mandala_animated(m,(ModelRoot){g->hero.body.pos,yaw,1},a->apparatus_clock,
                                  casting?fmaxf(.2f,ritual.glow):0,page,a->caret,a->low_end,ritual);
            Mesh shell={.v=m->v,.count=cut},pigment={.v=m->v+cut,.count=m->count-cut};
            renderer_magic_glow(r,&shell);renderer_effects(r,&pigment);mesh_clear(m);
        } else if ((drawing || casting) && visual == LOOM) {
            Field preview;
            float completion;
            if (model_loom_preview(&preview, page, g->hero.body.pos, g->hero.yaw, g->terrain,
                                   &completion))
                {
                    Vec3 forward=vunit(vsub(aim,eye)),right=vunit(vcross(forward,V3(0,1,0))),up=vcross(right,forward);
                    float hh=tanf(fov*.5f);
                    Vec3 carrier=vadd(vadd(eye,forward),vadd(vmul(right,hh*(hud_layout(a)==3?.12f:-.27f)),vmul(up,hh*.16f)));
                    renderer_effects(r,m);mesh_clear(m);
                    model_weave_lattice_view(m,&preview,g->terrain,a->apparatus_clock,a->low_end,completion*ritual.reveal,
                                             vadd(g->hero.body.pos,V3(0,.85f,0)),carrier,up);
                    renderer_magic_glow(r,m);mesh_clear(m);
                }
        }
    }
    renderer_effects(r,m);mesh_clear(m);mesh_clear(&a->scratch);
    for(int i=0;i<MAX_PROJECTILES;i++)model_source_projectile(m,&a->scratch,g->shots+i,g->time,a->low_end);
    if(m->count)renderer_character_ink(r,m,false);
    renderer_shell(r,&a->scratch);mesh_clear(m);mesh_clear(&a->scratch);
    for (int i = 0; i < MAX_PROJECTILES; ++i)
        if(g->shots[i].element!=NONE)model_projectile_view(m,&a->scratch,&g->shots[i],g->time,a->low_end);
    model_spell_residue_view(m,&a->scratch,g,focus,render_range,a->low_end);
    renderer_effects(r,m);renderer_spell_volume(r,&a->scratch);mesh_clear(m);mesh_clear(&a->scratch);
    for(int i=0;i<MAX_FIELDS;i++){
        const Field *field=&g->fields[i];if(!field->active)continue;
        if(field->atmospheric){
            mesh_clear(&a->fx_cloud);mesh_clear(&a->fx_shell);
            float age=clampf(g->time-g->weave_born[i],0,8);
            model_source_vortex(m,&a->fx_cloud,&a->scratch,&a->fx_shell,field,age,r->right,r->up,a->low_end,a->settings.reduced_flashes);
            renderer_vortex(r,&a->fx_cloud);renderer_spell_volume(r,&a->scratch);
            renderer_effects(r,m);renderer_shell(r,&a->fx_shell);
            mesh_clear(m);mesh_clear(&a->scratch);continue;
        }
        mesh_clear(&a->scratch);
        float age=clampf(g->time-g->weave_born[i],0,8);
        model_source_weave(m,&a->scratch,field,g->terrain,age,a->low_end,a->settings.reduced_flashes);
        renderer_spell_volume(r,&a->scratch);renderer_shell(r,m);mesh_clear(m);mesh_clear(&a->scratch);
        if(g->hero.school==LOOM||(casting&&visual==LOOM)){
            model_weave_lattice(m,field,g->terrain,g->time,a->low_end,-1,V3(0,0,0));
            renderer_magic_glow(r,m);mesh_clear(m);
        }
    }
    model_spell_particles(m, g, eye, aim, focus, page, visual, drawing, a->cast_motion, a->low_end,
                          a->settings.reduced_flashes);
    drum_effect_model(g, m);
    if (a->screen == INTRO_CINEMATIC) {
        IntroFrame frame;
        intro_frame(g, a->intro_time, &frame);
        intro_particles(g, &frame, m);
    }
    renderer_effects(r,m);
    /* Leaf VFX graphs are instanced from real simulation objects and spells.
       A single low-end budget spans the scene; no particles change gameplay. */
    mesh_clear(m);mesh_clear(&a->scratch);
    combat_effects(g,&a->scratch,strike_contact,isfinite(strike_contact.x),a->settings.reduced_flashes);
    elemental_effects(&a->scratch,g,a->settings.reduced_flashes);
    LeafVfxPass fx;leaf_vfx_begin(&fx,eye,aim,a->low_end,a->low_end?72:196,42.f);
    if(!a->settings.reduced_flashes&&a->screen!=WARDROBE){
        if(show_cho_wings){
            /* The original companion has a warm halo. A single feathered
               camera-facing disk avoids double blending a transparent sphere. */
            Vec3 normal=vunit(vsub(eye,cho_root.origin)),right=vunit(vcross(V3(0,1,0),normal));
            Vec3 up=vcross(normal,right);float radius=.30f*cho_root.scale;
            Color warm=RGBA(1,.93f,.65f,.15f+.10f*clampf(cho_glow,0,1));
            Vertex core={cho_root.origin,normal,warm};
            for(int j=0;j<24;j++){
                float angle=j*LEAF_TAU/24,b=(j+1)*LEAF_TAU/24;
                Vec3 u=vadd(cho_root.origin,vadd(vmul(right,radius*cosf(angle)),vmul(up,radius*sinf(angle))));
                Vec3 v=vadd(cho_root.origin,vadd(vmul(right,radius*cosf(b)),vmul(up,radius*sinf(b))));
                Vertex p={u,normal,RGBA(1,.93f,.65f,0)},q={v,normal,RGBA(1,.93f,.65f,0)};
                mesh_triangle(&a->scratch,core,p,q);
            }
        }
        for(int i=0;i<MAX_PROJECTILES&&fx.particles.remaining;i++){
            const Projectile *p=g->shots+i;if(!p->active||p->element==NONE)continue;
            Color col=p->element==FIRE?RGB(1,.43f,.13f):p->element==WATER?RGB(.34f,.68f,1):
                p->element==COLD?RGB(.68f,.9f,1):p->element==CHARGE?RGB(.76f,.62f,1):RGB(.94f,.76f,.35f);
            LeafParticleKind kind=p->element==FIRE?LEAF_EMBER:p->element==WATER?LEAF_DROPLET:p->element==COLD?LEAF_ICEFLAKE:LEAF_RUNE;
            LeafVfxGraph graph=leaf_vfx_spell(col,kind);
            LeafVfxInstance inst={p->pos,0,.7f,1.f,(unsigned)i+75};
            leaf_vfx_paint(&graph,&inst,&fx,m,&a->scratch,g->time);
        }
        if(!trial_active(g)){
            LeafVfxGraph graph=leaf_vfx_lantern(RGB(1,.75f,.32f));
            for(int i=0;i<g->object_count;i++){
                const WorldObject *o=g->objects+i;
                if(!o->active||o->kind!=OBJECT_LANTERN||o->radiance<.5f||xzdist(focus,o->body.pos)>24.f)continue;
                Vec3 p=vadd(o->body.pos,V3(0,1.53f,0));
                /* Source depicts warm soft illumination around the exposed
                   lamp, including on low hardware without a bloom target. */
                Vec3 normal=vunit(vsub(eye,p)),right=vunit(vcross(V3(0,1,0),normal)),up=vcross(normal,right);
                if(vlen(right)<.1f)right=V3(1,0,0),up=vcross(normal,right);
                p=vadd(p,vmul(normal,.23f));
                float radius=.40f+.13f*clampf(o->radiance,0,1);
                Vertex centre={p,normal,RGBA(1,.85f,.54f,.22f*o->radiance)};
                for(int j=0;j<20;j++){
                    float angle=j*LEAF_TAU/20,b=(j+1)*LEAF_TAU/20;
                    Vec3 p0=vadd(p,vadd(vmul(right,radius*cosf(angle)),vmul(up,radius*sinf(angle))));
                    Vec3 p1=vadd(p,vadd(vmul(right,radius*cosf(b)),vmul(up,radius*sinf(b))));
                    mesh_triangle(&a->scratch,centre,(Vertex){p0,normal,RGBA(1,.8f,.43f,0)},(Vertex){p1,normal,RGBA(1,.8f,.43f,0)});
                }
                if(fx.particles.remaining){
                    LeafVfxInstance inst={vadd(o->body.pos,V3(0,1.53f,0)),0,1,.50f,(unsigned)i+180};
                    leaf_vfx_paint(&graph,&inst,&fx,m,&a->scratch,g->time);
                }
            }
        }
    }
    renderer_effects(r,m);renderer_magic_glow(r,&a->scratch);
    mesh_clear(m);mesh_clear(&a->scratch);mesh_clear(&a->fx_shell);
    source_vfx_paint(g,&fx,&a->fx_shell,m,&a->scratch,focus,a->settings.reduced_flashes);
    renderer_shell(r,&a->fx_shell);renderer_effects(r,m);renderer_magic_glow(r,&a->scratch);mesh_clear(&a->fx_shell);
    mesh_clear(&a->scratch);source_vfx_toon(g,&a->scratch,focus,a->low_end);renderer_dynamic(r,&a->scratch,false);
    mesh_clear(&a->scratch);source_vfx_volumes(g,&a->scratch,focus,a->low_end,a->settings.reduced_flashes);renderer_spell_volume(r,&a->scratch);
    mesh_clear(m);mesh_clear(&a->scratch);
    elemental_auras_view(m,&a->scratch,g,focus,r->right,r->up,a->low_end,a->settings.reduced_flashes);
    renderer_spell_volume(r,m);mesh_clear(m);
    combat_shell_effects(g,&a->scratch,a->low_end,a->settings.reduced_flashes);renderer_shell(r,&a->scratch);mesh_clear(&a->scratch);
    MARK("effects",r->stream_count);
#undef MARK
}
static float sx(App *a, float x) {
    return x * a->renderer.width / 1280.f;
}
static float sy(App *a, float y) {
    return y * a->renderer.height / 720.f;
}
static void rect(App *a, float x, float y, float w, float h, Color c) {
    ui_rect(&a->renderer, sx(a, x), sy(a, y), sx(a, w), sy(a, h), c);
}
static void rounded(App *a, float x, float y, float w, float h, float rad, Color c) {
    ui_round(&a->renderer, sx(a, x), sy(a, y), sx(a, w), sy(a, h), sy(a, rad), c);
}
static void txt(App *a, float x, float y, float s, const char *t, Color c) {
    ui_text(&a->renderer, sx(a, x), sy(a, y), sy(a, s), tanuki_localize(t, a->ptbr), c);
}
/* Lisp Leaf used fixed-width atlas cells, not proportional label advances.
   Keep that typography opt-in: the code editor still uses its own metrics. */
static float story_width(const char *s, float size) {
    unsigned n=0;
    for (; *s; ++s) if (((unsigned char)*s & 0xc0u)!=0x80u) ++n;
    return n*size*.75f;
}
static void story_text(App *a,float x,float y,float size,const char *t,Color c,bool display) {
    ui_text_storybook(&a->renderer,sx(a,x),sy(a,y),sy(a,size),tanuki_localize(t,a->ptbr),c,display);
}
static void story_fit(App *a,float x,float y,float w,float size,const char *t,Color c,bool display) {
    float actual=story_width(tanuki_localize(t,a->ptbr),size);
    if(actual>w) size*=w/actual;
    story_text(a,x,y,size,t,c,display);
}
static void story_center(App *a,float x,float y,float w,float size,const char *t,Color c,bool display) {
    float actual=story_width(tanuki_localize(t,a->ptbr),size);
    if(actual>w) {size*=w/actual;actual=w;}
    story_text(a,x+(w-actual)*.5f,y,size,t,c,display);
}
/* Original illustrated skin: asymmetric cut-paper silhouette and
   restrained lacquer accents from the Lisp reference's ui-skin.lisp. */
static const Color brush_ink = {.24f, .14f, .20f, 1}, cream = {.98f, .90f, .75f, 1},
                   plum = {.39f, .23f, .37f, 1}, petal = {.92f, .70f, .69f, 1},
                   ochre = {.95f, .79f, .52f, 1}, frost = {.78f, .86f, .91f, 1},
                   moss = {.79f, .84f, .62f, 1}, lacquer = {.97f, .85f, .68f, 1};
static const Color vermilion={.56f,.23f,.20f,1};
static void cut_paper(App *a, float x, float y, float w, float h, float cut, Color col) {
    float r = fmaxf(.6f, fminf(cut, fminf(w * .14f, h * .23f)));
    const float p[8][2] = {{x + r * .35f, y + r * .9f},
                           {x + r * 1.6f, y + r * .18f},
                           {x + w - r * 1.2f, y},
                           {x + w - r * .12f, y + r * 1.1f},
                           {x + w, y + h - r * 1.2f},
                           {x + w - r * 1.4f, y + h - r * .16f},
                           {x + r, y + h},
                           {x, y + h - r * 1.5f}};
    for (int i = 0; i < 8; i++)
        ui_solid_triangle(&a->renderer, sx(a, x + w * .5f), sy(a, y + h * .5f), sx(a, p[i][0]),
                          sy(a, p[i][1]), sx(a, p[(i + 1) % 8][0]), sy(a, p[(i + 1) % 8][1]), col);
}
typedef enum {SKIN_PAPER,SKIN_LACQUER,SKIN_WOVEN,SKIN_CHARM,SKIN_COMBAT,SKIN_INKWORK} SkinMaterial;
static Color paint_mix(Color a,Color b,float t) {
    return RGBA(lerpf(a.r,b.r,t),lerpf(a.g,b.g,t),lerpf(a.b,b.b,t),1);
}
static void skin_dot(App *a,float x,float y,float r,Color c) {
    rounded(a,x-r,y-r,2*r,2*r,r,c);
}
static void painted_sheet(App *a,float x,float y,float w,float h,Color fill,float cut,
                          SkinMaterial material,bool selected) {
    Color rim=selected?vermilion:(Color[]){brush_ink,RGB(.37f,.16f,.13f),RGB(.32f,.24f,.19f),
        RGB(.33f,.30f,.20f),RGB(.40f,.19f,.16f),RGB(.33f,.30f,.20f)}[material];
    float edge=selected?2:2.5f;
    cut_paper(a,x+2.5f,y+4,w,h,cut,RGBA(.22f,.12f,.20f,.42f));
    cut_paper(a,x,y,w,h,cut,rim);
    cut_paper(a,x+edge,y+edge,w-2*edge,h-2*edge,cut,fill);
    if(w>180&&h>85) {
        rect(a,x+9,y+14,3,h-28,RGBA(.82f,.60f,.41f,.20f));
        rect(a,x+12,y+h-7,w-24,1.5f,RGBA(.48f,.27f,.20f,.22f));
    }
    for(int i=0;i<(int)fminf(36,w*h/6900);++i) {
        float px=x+9+((17+47*i+(int)x)%103)/103.f*fmaxf(0,w-36);
        float py=y+9+((29+61*i+(int)y)%107)/107.f*fmaxf(0,h-18);
        rect(a,px,py,7+(i*11)%15,.55f+.22f*(i%3),RGBA(.45f,.29f,.26f,.13f));
    }
    if(w>100&&h>28) {
        if(material==SKIN_LACQUER) {
            rect(a,x+7,y+4,w-14,1.6f,RGBA(.87f,.56f,.29f,.65f));
            rect(a,x+7,y+h-5,w-14,1.4f,RGBA(.48f,.22f,.12f,.55f));
            if(h>85) for(int i=0;i<2;++i) {
                skin_dot(a,x+8+8*i,y+11,2,RGB(.68f,.40f,.18f));
                skin_dot(a,x+w-8-8*i,y+11,2,RGB(.68f,.40f,.18f));
            }
        } else if(material==SKIN_WOVEN) {
            for(float i=13;i<w-10;i+=fmaxf(14,floorf(w/30))) {
                rect(a,x+i,y+5,6,1.2f,RGBA(.36f,.26f,.18f,.5f));
                rect(a,x+i,y+h-7,6,1.2f,RGBA(.36f,.26f,.18f,.5f));
            }
        } else if(material==SKIN_CHARM||material==SKIN_INKWORK||material==SKIN_COMBAT) {
            skin_dot(a,x+7,y+8,2.4f,RGBA(.58f,.37f,.21f,.7f));
            skin_dot(a,x+w-7,y+8,2.4f,RGBA(.58f,.37f,.21f,.7f));
        }
    }
    if(selected) rect(a,x+5,y+h-5,w-10,1.8f,RGBA(.67f,.33f,.22f,.55f));
}
static void folio(App *a,float x,float y,float w,float h,Color fill,float cut) {
    painted_sheet(a,x,y,w,h,fill,cut,SKIN_PAPER,false);
}
static void panel(App *a,float x,float y,float w,float h) {
    painted_sheet(a,x,y,w,h,lacquer,11,SKIN_LACQUER,false);
}
static void script_text(App *a, float x, float y, float size, const char *t, Color c) {
    ui_text_handwriting(&a->renderer, sx(a, x), sy(a, y), sy(a, size), tanuki_localize(t, a->ptbr),
                        c);
}
static void center_text(App *a, float x, float y, float w, float size, const char *t, Color col) {
    const char *v = tanuki_localize(t, a->ptbr);
    float width = ui_text_width(&a->renderer, sy(a, size), v);
    txt(a, x + (w - width * 1280 / a->renderer.width) * .5f, y, size, t, col);
}
static void stamp(App *a,float x,float y,float r,bool serpent) {
#define D(dx,dy,rr,c) skin_dot(a,x+(dx)*r,y+(dy)*r,(rr)*r,c)
    if(serpent) {
        D(0,0,.91f,brush_ink); D(0,.05f,.78f,RGB(.37f,.63f,.48f));
        D(0,.32f,.43f,RGB(.94f,.79f,.48f));
        for(int j=-1;j<=1;j+=2) {
            D(j*.36f,-.08f,.21f,RGB(.98f,.73f,.24f));
            rounded(a,x+(j*.36f-.033f)*r,y-.19f*r,.065f*r,.23f*r,.02f*r,brush_ink);
            D(j*.15f,.22f,.04f,brush_ink);
        }
        rect(a,x-.11f*r,y+.51f*r,.22f*r,.05f*r,brush_ink);
    } else {
        Color fur=RGB(.72f,.43f,.29f),mask=RGB(.36f,.21f,.23f),muzzle=RGB(1,.89f,.68f);
        for(int j=-1;j<=1;j+=2) {D(j*.56f,-.55f,.37f,brush_ink);D(j*.56f,-.55f,.25f,fur);}
        D(0,.05f,.87f,brush_ink);D(0,.05f,.76f,fur);
        D(-.29f,.15f,.40f,mask);D(.29f,.15f,.40f,mask);D(0,.39f,.40f,muzzle);
        for(int j=-1;j<=1;j+=2) {D(j*.29f,.05f,.075f,brush_ink);D(j*.50f,.29f,.09f,RGB(.93f,.49f,.45f));}
        ui_solid_triangle(&a->renderer,sx(a,x-.13f*r),sy(a,y+.25f*r),sx(a,x+.13f*r),sy(a,y+.25f*r),sx(a,x),sy(a,y+.38f*r),brush_ink);
        skin_dot(a,x,y+.56f*r,.06f*r,brush_ink);
    }
#undef D
}
static void petal_seal(App *a,float x,float y,float r){
    for(int k=0;k<5;k++){
        float ang=-LEAF_PI*.5f+2*LEAF_PI*k/5;
        float px=x+cosf(ang)*r*.53f,py=y+sinf(ang)*r*.53f;
        skin_dot(a,px,py,r*.56f,brush_ink);
        skin_dot(a,px,py,r*.49f,RGB(.83f,.45f,.49f));
    }
    skin_dot(a,x,y,r*.32f,brush_ink);
    skin_dot(a,x,y,r*.25f,ochre);
}
static void menu_row(App *a,float x,float y,float w,float h,const char *label,const char *value,bool selected) {
    bool book=a->screen==JOURNAL;
    if(selected) {
        painted_sheet(a,x-14,y,w+28,h-3,paint_mix(cream,ochre,.37f),7,
                      book?SKIN_PAPER:SKIN_LACQUER,true);
        skin_dot(a,x-6,y+h*.44f,3.5f,ochre);
    } else rect(a,x,y+h-2,w,.9f,RGBA(.35f,.20f,.18f,.32f));
    float size=book?16:24, value_size=16;
    float vw=value?story_width(tanuki_localize(value,a->ptbr),value_size):0;
    story_fit(a,x+7,y+(h-size)*.40f,w-vw-26,size,label,brush_ink,!book);
    if(value) story_fit(a,x+w-vw-6,y+(h-value_size)*.46f,vw,value_size,value,brush_ink,false);
}
static void title_page(App *a) {
    painted_sheet(a,0,0,572,720,lacquer,13,SKIN_LACQUER,false);
    painted_sheet(a,12,12,548,201,RGB(.43f,.19f,.16f),13,SKIN_LACQUER,false);
    story_fit(a,70,38,446,14,"A  GLYPHCRAFT  ADVENTURE",cream,false);
    story_text(a,70,76,76,"TANUKI",cream,true);
    story_fit(a,70,156,440,26,"and the Quoted Moon",cream,true);
    rect(a, 70, 202, 440, 1.5f, ochre);
    stamp(a, 512, 101, 34, false);
    for (int j = 0; j < 3; j++) {
        rounded(a, 527 + j * 7, 140 + j * 3, 8, 7, 3, petal);
        rounded(a, 22+j*8, 188-j*3, 9, 6, 3, ochre);
    }
    story_text(a,740,622,18,"A sentence wants an ending.",cream,false);
    story_text(a,740,657,12,"THE LIVING WORLD / YOUR OWN HISTORY",cream,false);
}
/* Painted-book geometry from the original folio: carved leather, layered
   uneven paper edges, a stitched fold, brass corners and woven bookmark. */
static void book_poly(App *a, const float (*p)[2], unsigned n, Color color) {
    for (unsigned k = 1; k + 1 < n; ++k)
        ui_solid_triangle(&a->renderer, sx(a, p[0][0]), sy(a, p[0][1]), sx(a, p[k][0]),
                          sy(a, p[k][1]), sx(a, p[k + 1][0]), sy(a, p[k + 1][1]), color);
}
static void book_diamond(App *a, float x, float y, float r, Color c) {
    const float p[][2] = {{x, y - r}, {x + r, y}, {x, y + r}, {x - r, y}};
    book_poly(a, p, 4, c);
}
static void book_line(App *a, float x, float y, float xx, float yy, float w, Color c) {
    ui_stroke(&a->renderer, sx(a, x), sy(a, y), sx(a, xx), sy(a, yy), sy(a, w), c);
}
static void book_rule(App *a, float x, float y, float w) {
    book_line(a, x, y, x + w, y + .7f, 1.2f, RGBA(.49f, .30f, .22f, .38f));
}
static void book_panel(App *a) {
    const float x = 94, y = 48, w = 1092, h = 626, c = 640, b = 674, r = 1186;
    const Color edge = RGB(.64f, .43f, .27f), leaf = RGB(.98f, .91f, .76f),
                cover = RGB(.26f, .14f, .19f);
    rect(a, 0, 0, 1280, 720, RGBA(.08f, .03f, .10f, .78f));
    rounded(a, x + 4, y + 7, w, h, 17, RGBA(.06f, .04f, .06f, .69f));
    rounded(a, x, y, w, h, 17, cover);
    rounded(a, x + 8, y + 8, w - 16, h - 17, 13, edge);
    for (int k = 0; k < 4; ++k) {
        float t = .28f + .16f * k;
        Color layer =
            RGB(lerpf(edge.r, leaf.r, t), lerpf(edge.g, leaf.g, t), lerpf(edge.b, leaf.b, t));
        rounded(a, x + 12 + k * 2, y + 9 - k, 531 - k * 2, h - 23 + k, 9, layer);
        rounded(a, c + 3, y + 9 - k, 531 - k * 2, h - 23 + k, 9, layer);
    }
    const float left[][2] = {{x + 18, y + 7}, {c - 50, y + 12}, {c, y + 25},
                             {c, b - 14},     {c - 55, b - 26}, {x + 18, b - 19}};
    const float right[][2] = {{c, y + 25},      {c + 50, y + 12}, {r - 18, y + 7},
                              {r - 18, b - 19}, {c + 55, b - 26}, {c, b - 14}};
    book_poly(a, left, 6, leaf);
    book_poly(a, right, 6, leaf);
    const float fold_left[][2] = {{c - 25, y + 20}, {c, y + 25}, {c, b - 14}, {c - 25, b - 20}};
    const float fold_right[][2] = {{c, y + 25}, {c + 24, y + 19}, {c + 24, b - 20}, {c, b - 14}};
    book_poly(a, fold_left, 4, RGBA(.66f, .44f, .28f, .20f));
    book_poly(a, fold_right, 4, RGBA(.57f, .37f, .27f, .15f));
    book_line(a, c, y + 25, c, b - 15, 3.4f, RGBA(.41f, .24f, .20f, .65f));
    for (int k = 0; k < 13; ++k)
        rounded(a, c - 4, y + 45 + k * 43, 8, 11, 2, RGBA(.36f, .22f, .18f, .65f));
    const float ribbon[][2] = {
        {c + 9, b - 50}, {c + 24, b - 51}, {c + 27, b + 8}, {c + 18, b + 2}, {c + 10, b + 10}};
    book_poly(a, ribbon, 5, RGB(.55f, .18f, .25f));
    for (unsigned k = 0; k < 100; ++k) {
        uint32_t u = leaf_hash(17 * k + 239u);
        float xx = 121 + (u & 511u), yy = 74 + (u >> 10u) % 566u;
        if (xx < 608) {
            book_line(a, xx, yy, xx + 5 + (float)(u % 7u), yy + .5f, 1,
                      RGBA(.46f, .30f, .19f, .07f));
            book_line(a, 1250 - xx, yy + 1, 1255 - xx, yy + 2, 1, RGBA(.46f, .30f, .19f, .07f));
        }
    }
    for (int k = 0; k < 2; ++k) {
        float xx = k ? r - 17 : x + 7;
        book_diamond(a, xx, y + 13, 7, edge);
        book_diamond(a, xx, b - 12, 7, edge);
    }
}
static void book_sigil(App *a, School school, float x, float y, float r, unsigned count) {
    Color diagram_ink = RGBA(.43f, .28f, .32f, .82f), brass = RGBA(.68f, .43f, .17f, .87f);
    if (school == LOOM) {
        Color wood = RGB(.47f, .25f, .15f);
        rounded(a, x - r, y - r * .68f, r * .12f, r * 1.36f, 1, wood);
        rounded(a, x + r * .88f, y - r * .68f, r * .12f, r * 1.36f, 1, wood);
        rounded(a, x - r * 1.1f, y - r * .68f, r * 2.2f, r * .19f, 2, brass);
        rounded(a, x - r * 1.1f, y + r * .49f, r * 2.2f, r * .19f, 2, brass);
        rect(a, x - r * .79f, y + r * .23f, r * 1.58f, r * .26f, diagram_ink);
        for (int k = -4; k <= 4; ++k)
            book_line(a, x + k * r * .19f, y - r * .49f, x + k * r * .19f, y + r * .49f, 1,
                      diagram_ink);
        const float shuttle[][2] = {
            {x - r * .42f, y}, {x - r * .22f, y - r * .12f}, {x + r * .22f, y - r * .12f},
            {x + r * .42f, y}, {x + r * .22f, y + r * .12f}, {x - r * .22f, y + r * .12f}};
        book_poly(a, shuttle, 6, brass);
        for (unsigned k = 0; k < count && k < 12; ++k)
            book_diamond(a, x + ((int)(k % 6) - 2.5f) * r * .24f, y + (.28f + .12f * (k / 6)) * r,
                         1.4f, brass);
        return;
    }
    for (int ring = 0; ring < 3; ++ring) {
        float rr = r * (float[]){1, .68f, .38f}[ring];
        for (int k = 0; k < 36; ++k) {
            float t = LEAF_TAU * k / 36, u = LEAF_TAU * (k + 1) / 36;
            book_line(a, x + rr * cosf(t), y + rr * sinf(t), x + rr * cosf(u), y + rr * sinf(u),
                      1.2f, ring == 1 ? brass : diagram_ink);
        }
    }
    count = count < 3 ? 3 : count > 12 ? 12 : count;
    for (unsigned k = 0; k < count; ++k) {
        float t = LEAF_TAU * k / count;
        book_diamond(a, x + r * cosf(t), y + r * sinf(t), k % 2 ? 2 : 3.2f,
                     k % 2 ? diagram_ink : brass);
    }
    book_diamond(a, x, y, r * .19f, brass);
    book_diamond(a, x, y, 2, diagram_ink);
}
static void book_button(App *a, float x, float y, float w, float h, const char *key,
                        const char *label, bool primary) {
    rounded(a, x, y, w, h, 5,
            primary ? RGBA(.65f, .36f, .28f, .95f) : RGBA(.67f, .50f, .33f, .55f));
    rounded(a, x + 2, y + 2, w - 4, h - 4, 4,
            primary ? RGB(.94f, .73f, .46f) : RGB(.97f, .88f, .68f));
    float key_width = ui_text_width(&a->renderer, sy(a, 16), key) / fmaxf(.01f, sx(a, 1));
    float lx = x + 9 + key_width + (*key ? 7 : 0);
    float size = 18,
          measured = ui_text_width(&a->renderer, sy(a, size), tanuki_localize(label, a->ptbr));
    if (measured > sx(a, x + w - lx - 5))
        size *= sx(a, x + w - lx - 5) / measured;
    txt(a, x + 8, y + (h - 16) * .46f, 16, key, RGB(.55f, .18f, .17f));
    txt(a, lx, y + (h - size) * .46f, size, label, ink);
}
static void book_ribbon(App *a, int j, const char *name, bool active) {
    float x = 122 + 259 * j, y = 122, w = 248, b = y + (active ? 40 : 34);
    const Color colors[] = {RGB(.83f, .64f, .38f), RGB(.70f, .82f, .68f), RGB(.66f, .78f, .86f),
                            RGB(.82f, .59f, .63f)};
    const float outer[][2] = {{x, y}, {x + w, y}, {x + w, b}, {x + w / 2, b - 6}, {x, b}};
    const float inner[][2] = {
        {x + 2, y + 1}, {x + w - 2, y + 1}, {x + w - 2, b - 3}, {x + w / 2, b - 8}, {x + 2, b - 3}};
    book_poly(a, outer, 5, RGBA(.35f, .19f, .17f, .9f));
    book_poly(a, inner, 5, colors[j]);
    book_diamond(a, x + 15, y + 16, active ? 5 : 3, ink);
    story_text(a,x+28,y+7,16,name,brush_ink,false);
}
static void button(App *a, float x, float y, float w, float h, const char *label, bool selected) {
    folio(a, x, y, w, h, selected ? petal : cream, 7);
    if (selected)
        rect(a, x + 4, y + 6, 3, h - 12, ochre);
    float size = 22;
    float measured = ui_text_width(&a->renderer, sy(a, size), tanuki_localize(label, a->ptbr));
    if (measured > sx(a, w - 22))
        size *= sx(a, w - 22) / measured;
    txt(a, x + 12, y + (h - size) * .46f, size, label, brush_ink);
}
static void wrap(App *a, float x, float y, float size, int max, const char *s, Color color,
                 int lines) {
    s = tanuki_localize(s ? s : "", a->ptbr);
    char buf[160];
    int line = 0;
    while (*s && line < lines) {
        while (*s == ' ')
            s++;
        int n = 0, lastspace = -1;
        while (s[n] && s[n] != '\n' && n < max && n < (int)sizeof(buf) - 1) {
            if (s[n] == ' ')
                lastspace = n;
            n++;
        }
        if (s[n] && s[n] != '\n' && s[n] != ' ' && lastspace > 0)
            n = lastspace;
        while (n > 0 && ((unsigned char)s[n] & 0xc0u) == 0x80u)
            n--;
        if (n == 0) {
            if (*s == '\n') {
                s++;
                line++;
                continue;
            }
            break;
        }
        memcpy(buf, s, n);
        buf[n] = 0;
        txt(a, x, y + line * size * 1.18f, size, buf, color);
        s += n;
        if (*s == '\n')
            s++;
        line++;
    }
}
/* Wrap the complete translated line before the typewriter reveals it.
   This stops complete words from jumping to a different line mid-sentence. */
static void dialogue_wrap(App *a,float x,float y,float size,int max,const char *line,Color color,int lines) {
    const char *full=tanuki_localize(line?line:"",a->ptbr),*s=full;
    size_t reveal=(size_t)fmaxf(0,a->dialogue_reveal);
    if(!reveal&&*full)reveal=resident_dialogue_count(full,0,a->settings.dialogue_speed);
    for(int row=0;row<lines&&*s;row++) {
        while(*s==' ')s++;
        size_t start=(size_t)(s-full);
        if(start>=reveal)return;
        int n=0,space=-1;
        while(s[n]&&s[n]!='\n'&&n<max&&n<158) {if(s[n]==' ')space=n;n++;}
        if(s[n]&&s[n]!='\n'&&s[n]!=' '&&space>0)n=space;
        while(n>0&&((unsigned char)s[n]&0xc0)==0x80)n--;
        if(!n){if(*s=='\n'){s++;continue;}return;}
        int show=(int)fminf(n,reveal-start);
        while(show>0&&((unsigned char)s[show]&0xc0)==0x80)show--;
        char text[160];memcpy(text,s,show);text[show]=0;
        story_text(a,x,y+row*size*1.18f,size,text,color,false);
        s+=n;if(*s=='\n')s++;
    }
}
/* Source story pages are instant, full paragraphs. Split by complete words,
 * not pixel-measured fragments, then center every line like R39 HUD-STORY. */
static unsigned story_paragraph(const char *text,unsigned width,char lines[20][256]){
    unsigned row=0,chars=0;size_t bytes=0;
    for(const char *p=text?text:"";*p;){
        while(*p&&isspace((unsigned char)*p))p++;
        if(!*p)break;
        const char *start=p;unsigned len=0;
        while(*p&&!isspace((unsigned char)*p)){if(((unsigned char)*p&0xc0)!=0x80)len++;p++;}
        size_t n=(size_t)(p-start);
        if(bytes&&((chars+1+len)>width||bytes+1+n>=256)){lines[row][bytes]=0;row++;bytes=chars=0;if(row>=20)return 20;}
        if(bytes){lines[row][bytes++]=' ';chars++;}
        if(n>255-bytes)n=255-bytes;
        while(n&&((unsigned char)start[n]&0xc0)==0x80)n--;
        memcpy(lines[row]+bytes,start,n);bytes+=n;chars+=len;lines[row][bytes]=0;
    }
    return row+(bytes>0);
}
static void story_moon(App*a,float x,float y,float r){
    rounded(a,x-r,y-r,r*2,r*2,r,brush_ink);
    rounded(a,x-r+3,y-r+3,r*2-6,r*2-6,r-3,cream);
    rounded(a,x-r*.63f,y-r*.63f,r*1.26f,r*1.26f,r*.63f,brush_ink);
    rounded(a,x-r*.24f,y-r*.82f,r*1.26f,r*1.26f,r*.63f,cream);book_diamond(a,x+r*.42f,y-r*.1f,4,ochre);
}
static void source_story_panel(App*a,const char *title,const char *text,unsigned page,unsigned count,const char *chapter){
    char lines[20][256]={{0}},label[160],upper[160];
    unsigned n=story_paragraph(tanuki_localize(text?text:"",a->ptbr),chapter?66:62,lines);
    const char *t=tanuki_localize(title?title:"",a->ptbr);
    snprintf(upper,sizeof upper,"%s",t);
    for(char*p=upper;*p;p++)if((unsigned char)*p<128)*p=(char)toupper((unsigned char)*p);
    if(chapter){
        rect(a,0,0,1280,64,RGBA(.035f,.055f,.075f,.90f));
        rect(a,0,704,1280,16,RGBA(.035f,.055f,.075f,.90f));
        story_moon(a,48,31,19);
        story_fit(a,80,16,795,31,upper,cream,false);
        snprintf(label,sizeof label,"CHAPTER %s  /  %u OF %u",chapter,page,count);
        story_fit(a,900,24,340,17,label,gold,false);
        folio(a,110,450,1060,229,cream,16);book_rule(a,150,470,980);
        float spacing=fminf(27.f,126.f/fmaxf(1,n)),size=fminf(22.f,spacing);
        for(unsigned i=0;i<n;i++)story_center(a,150,489+i*spacing,980,size,lines[i],brush_ink,false);
        book_rule(a,150,626,980);center_text(a,150,641,980,17,"ENTER continue     ESC skip",brush_ink);
    }else{
        rect(a,0,0,1280,720,RGBA(.02f,.06f,.08f,.84f));
        folio(a,140,102,1000,516,cream,18);story_moon(a,640,151,26);
        story_center(a,165,187,950,36,upper,brush_ink,false);book_rule(a,260,237,760);
        float spacing=n>9?24.f:30.f;
        spacing=fminf(spacing,270.f/fmaxf(1,n));float size=fminf(n>9?22.5f:25.f,spacing);
        for(unsigned i=0;i<n;i++)story_center(a,260,270+i*spacing,760,size,lines[i],brush_ink,false);
        book_rule(a,260,552,760);snprintf(label,sizeof label,"PAGE %u / %u",page,count);
        center_text(a,260,567,760,19,label,brush_ink);center_text(a,260,590,760,16,"ENTER continue     ESC skip",brush_ink);
    }
}
static void story_page(App *a,const PilgrimageStage *stage){
    const Pilgrimage *run=&a->game.pilgrimage;const char *chapter=pilgrimage_story_chapter(run);
    source_story_panel(a,stage->title,pilgrimage_dialogue(run),run->page,pilgrimage_dialogue_count(run),chapter);
}
static void syntax_line(App *a, float x, float y, const char *line, bool printed) {
    Color base = RGB(.78f, .91f, .79f), keyword = RGB(.98f, .76f, .39f),
          number = RGB(.58f, .84f, 1), type = RGB(.77f, .60f, .94f), punct = RGB(.91f, .86f, .68f);
    if (printed) {
        base = RGB(.22f, .22f, .40f);
        keyword = RGB(.18f, .41f, .34f);
        number = RGB(.55f, .32f, .15f);
        type = RGB(.48f, .25f, .32f);
        punct = RGB(.55f, .23f, .32f);
    }
    float size = printed ? 11.2f : 17.f;
    static const char *words[] = {
        "seal", "rewrite", "draft", "commit", "word",    "use",   "echo", "when", "repeat",
        "let",  "emit",    "lay",   "travel", "conjure", "shove", "calm", "warp", "thread",
        "inscribe","becomes","rises","falls","remember","change","send","restore","shelter","ask","say","foresee","affirm","invoke","otherwise","end","bind","where","ordered","ascending","descending","spread","summon","walk","push",
        "form", "flow",    "hold",  "bind",   "dye",     "slide", "cut",  "close"};
    const char *p = line;
    unsigned column = 0;
    while (*p) {
        const char *start = p;
        Color c = base;
        if (isalpha((unsigned char)*p) || *p == '_') {
            while (isalnum((unsigned char)*p) || *p == '_' || *p == '-')
                p++;
            size_t n = (size_t)(p - start);
            for (unsigned k = 0; k < sizeof words / sizeof *words; k++)
                if (strlen(words[k]) == n && !strncmp(words[k], start, n))
                    c = keyword;
            if ((p[0] == '.') || (*start >= 'A' && *start <= 'Z'))
                c = type;
        } else if (isdigit((unsigned char)*p)) {
            while (isdigit((unsigned char)*p) || *p == '.')
                p++;
            c = number;
        } else {
            if (*p != ' ')
                c = punct;
            p++;
        }
        size_t n = (size_t)(p - start);
        char piece[100];
        if (n >= sizeof piece)
            n = sizeof piece - 1;
        memcpy(piece, start, n);
        piece[n] = 0;
        ui_text_mono(&a->renderer, sx(a, x + column * size * .75f), sy(a, y), sy(a, size), piece,
                     c);
        column += (unsigned)(p - start);
    }
}
static Color glyph_color(GlyphKind kind) {
    switch(kind) {
    case GLYPH_VERB:return RGB(.56f,.18f,.19f);
    case GLYPH_FORM:return RGB(.51f,.22f,.24f);
    case GLYPH_NOUN:return RGB(.19f,.43f,.32f);
    case GLYPH_NUMBER:return RGB(.34f,.32f,.63f);
    default:return brush_ink;
    }
}
static void workbench_code_line(App *a,float x,float y,const char *line) {
    const char *p=line;unsigned col=0;
    while(*p) {
        const char *start=p;
        if(isalpha((unsigned char)*p)||*p=='_')
            while(isalnum((unsigned char)*p)||*p=='_'||*p=='-')++p;
        else if(isdigit((unsigned char)*p)||(*p=='-'&&isdigit((unsigned char)p[1]))) {
            ++p;while(isdigit((unsigned char)*p)||*p=='.')++p;
        } else ++p;
        char word[128];size_t n=(size_t)(p-start);if(n>=sizeof word)n=sizeof word-1;
        memcpy(word,start,n);word[n]=0;
        const GlyphEntry *entry=editor_glyph(a->editor_school,word);
        Color c=entry?glyph_color(entry->kind):isdigit((unsigned char)*start)?glyph_color(GLYPH_NUMBER):brush_ink;
        if(strchr("{}();",*start))c=RGB(.62f,.32f,.20f);
        ui_text_storybook(&a->renderer,sx(a,x+col*WB_CODE_CELL),sy(a,y),sy(a,16),word,c,false);
        col+=(unsigned)n;
    }
}
static void code_panel(App *a,float x,float y,int width,int max_lines) {
    const char *src=a->source;size_t length=strlen(src),caret=a->caret<length?a->caret:length;
    unsigned cr,cc;editor_visual_coords(src,caret,width,&cr,&cc);
    unsigned top=cr>=(unsigned)max_lines?cr-max_lines+1:0;
    size_t error_at=0;unsigned er=0,ec=0;
    bool error=*src&&!a->editor_check_valid&&a->editor_check_error.line>0;
    if(error) {
        int line=1;while(src[error_at]&&line<a->editor_check_error.line)if(src[error_at++]=='\n')++line;
        int col=1;while(src[error_at]&&src[error_at]!='\n'&&col<a->editor_check_error.column){++col;++error_at;}
        editor_visual_coords(src,error_at,width,&er,&ec);
    }
    if(!length) {
        const char *const scribe[]={"An empty page. Inscribe a name,","then write one magical clause per line.","radiance of nearest-lantern becomes 1"};
        const char *const loom[]={"Choose warp to anchor a volume;","write commands without parentheses.","Click a glyph or type into the page."};
        for(int k=0;k<3;++k)story_text(a,x,y+4+k*WB_CODE_ROW,15,(a->editor_school==LOOM?loom:scribe)[k],brush_ink,false);
    }
    for(unsigned row=top;row<top+(unsigned)max_lines;++row) {
        size_t start,n;if(!editor_visual_line(src,row,width,&start,&n))break;
        char line[128];memcpy(line,src+start,n);line[n]=0;
        float yy=y+(row-top)*WB_CODE_ROW;
        if(a->select_all&&n)rect(a,x,yy,n*WB_CODE_CELL,17,RGBA(.78f,.56f,.26f,.28f));
        else if(row==cr&&n) {
            size_t from=cc<n?cc:n,to=from;
            while(from&&isalnum((unsigned char)line[from-1]))--from;
            while(to<n&&isalnum((unsigned char)line[to]))++to;
            if(to>from)rect(a,x+from*WB_CODE_CELL-1,yy-1,(to-from)*WB_CODE_CELL+2,17,RGBA(.78f,.56f,.26f,.22f));
        }
        workbench_code_line(a,x,yy,line);
        if(error&&er==row)rect(a,x+ec*WB_CODE_CELL,yy+16,WB_CODE_CELL*1.3f,2,vermilion);
        if(start+n>=length)break;
    }
    if(!a->palette_focus&&a->frame%60<40&&cr>=top&&cr<top+(unsigned)max_lines)
        rect(a,x+cc*WB_CODE_CELL-2,y+(cr-top)*WB_CODE_ROW-1,2,17,brush_ink);
}
typedef struct {
    float x, y, r;
} Bough;
static const Bough tree_branches[3][11] = {{{640, 475, 22},
                                            {590, 451, 19},
                                            {543, 430, 15},
                                            {470, 422, 13},
                                            {410, 417, 10},
                                            {382, 371, 8},
                                            {340, 345, 7},
                                            {310, 326, 5.5f},
                                            {270, 276, 4.5f},
                                            {222, 220, 3},
                                            {181, 175, 1.1f}},
                                           {{640, 475, 22},
                                            {636, 433, 18},
                                            {640, 382, 14},
                                            {629, 338, 11},
                                            {640, 272, 8},
                                            {652, 216, 5.5f},
                                            {640, 165, 3},
                                            {623, 126, 1.1f}},
                                           {{640, 475, 22},
                                            {692, 451, 18},
                                            {741, 428, 15},
                                            {800, 422, 13},
                                            {870, 417, 10},
                                            {894, 377, 8},
                                            {938, 345, 7},
                                            {970, 326, 5.5f},
                                            {1006, 275, 4.5f},
                                            {1058, 220, 3},
                                            {1100, 174, 1.1f}}};
static const Bough tree_roots[][4] = {
    {{640, 507, 28}, {596, 519, 14}, {550, 535, 6}, {501, 541, 1}},
    {{640, 507, 27}, {680, 524, 14}, {734, 537, 7}, {786, 541, 1.4f}},
    {{628, 510, 19}, {610, 536, 8}, {587, 547, 1.4f}},
    {{650, 513, 16}, {667, 538, 8}, {704, 548, 1.1f}},
    {{638, 520, 14}, {638, 548, 6}, {622, 556, .8f}}};
static const Bough tree_twigs[][3] = {{{543, 430, 5}, {508, 379, 3}, {489, 328, 1}},
                                      {{382, 371, 4}, {333, 387, 2.5f}, {274, 370, .8f}},
                                      {{270, 276, 3}, {299, 227, 2}, {340, 196, .8f}},
                                      {{181, 175, 2}, {153, 154, .8f}, {153, 154, .8f}},
                                      {{629, 338, 5}, {583, 307, 3}, {538, 248, 1}},
                                      {{652, 216, 3.5f}, {707, 199, 2}, {746, 161, .7f}},
                                      {{741, 428, 5}, {773, 376, 3}, {793, 328, .8f}},
                                      {{894, 377, 4}, {950, 385, 2.5f}, {1008, 366, .8f}},
                                      {{1006, 275, 3}, {979, 231, 2}, {941, 193, .8f}},
                                      {{1100, 174, 2}, {1131, 151, .8f}, {1131, 151, .8f}}};
static const char *const tree_specializations[2][3] = {
    {"Storm Scribe", "Ward Binder", "Moon Weaver"},
    {"Field Architect", "Kinetic Weaver", "Thread Alchemist"}};
static const char *const tree_descriptions[2][3][3] = {
    {{"+1 bounded damage; 4% shorter combat cast.", "+2 damage, bounded; 8% shorter combat cast.",
      "+3 damage, bounded; 12% shorter combat cast."},
     {"Stronger paid healing and longer ward contact.", "Ward duration cap rises by 0.4 seconds.",
      "Ward duration cap rises by 0.6 seconds, +3 paid healing before cap."},
     {"Paid glyphs consume 15% less ink.", "Paid glyphs consume 22% less ink.",
      "Paid glyphs consume 30% less ink."}},
    {{"A newly woven field lasts 10% longer.", "A newly woven field lasts 20% longer.",
      "A newly woven field lasts 30% longer."},
     {"Moving fields gain 7% speed within the source limit.",
      "Moving fields gain 13% speed within the source limit.",
      "Moving fields gain 20% speed within the source limit."},
     {"Field spells consume 10% less ink.", "Field spells consume 15% less ink.",
      "Field spells consume 20% less ink."}}};
static void tree_leaf(App *a, float x, float y, float w, float h, float turn, Color c) {
    float p[32][2], co = cosf(turn), si = sinf(turn);
    for (int i = 0; i < 32; ++i) {
        float u = (i <= 16 ? i : 32 - i) / 16.f;
        float xx = w * (u - .5f), yy = .5f * h * powf(fmaxf(0, sinf(LEAF_PI * u)), .78f) *
                                       (i <= 16 ? -1 : 1) * (1 + .035f * sinf(7 * LEAF_PI * u));
        p[i][0] = x + co * xx - si * yy;
        p[i][1] = y + si * xx + co * yy;
    }
    book_poly(a, p, 32, c);
}
static float tree_curve(float a, float b, float c, float d, float u) {
    return .5f * (2 * b + (c - a) * u + (2 * a - 5 * b + 4 * c - d) * u * u +
                  (-a + 3 * b - 3 * c + d) * u * u * u);
}
static void tree_stroke_segment(App *a, Bough p, Bough q, Color bark, Color grain) {
    float dx = q.x - p.x, dy = q.y - p.y, l = hypotf(dx, dy);
    if (l < .01f)
        return;
    float ux = -dy / l, uy = dx / l;
    const float fill[][2] = {{p.x + ux * p.r, p.y + uy * p.r},
                             {q.x + ux * q.r, q.y + uy * q.r},
                             {q.x - ux * q.r, q.y - uy * q.r},
                             {p.x - ux * p.r, p.y - uy * p.r}};
    book_poly(a, fill, 4, bark);
    if (q.r > 1.4f)
        rounded(a, q.x - q.r, q.y - q.r, 2 * q.r, 2 * q.r, q.r, bark);
    if (grain.a > 0 && p.r > 3) {
        const float highlight[][2] = {{p.x + ux * p.r * .35f, p.y + uy * p.r * .35f},
                                      {q.x + ux * q.r * .35f, q.y + uy * q.r * .35f},
                                      {q.x + ux * q.r * .62f, q.y + uy * q.r * .62f},
                                      {p.x + ux * p.r * .62f, p.y + uy * p.r * .62f}};
        book_poly(a, highlight, 4, grain);
    }
}
static void tree_stroke(App *a, const Bough *b, int n, Color bark, Color grain) {
    Bough p = b[0];
    for (int k = 0; k < n - 1; ++k) {
        Bough x = b[k > 0 ? k - 1 : 0], y = b[k], z = b[k + 1], w = b[k + 2 < n ? k + 2 : k + 1];
        for (int j = 1; j <= 4; ++j) {
            float u = j * .25f;
            Bough q = {tree_curve(x.x, y.x, z.x, w.x, u), tree_curve(x.y, y.y, z.y, w.y, u),
                       fmaxf(.45f, tree_curve(x.r, y.r, z.r, w.r, u))};
            tree_stroke_segment(a, p, q, bark, grain);
            p = q;
        }
    }
}
static void tree_branch_icon(App *a, School school, int branch, float x, float y, Color c) {
    if (school == MANDALA && branch == 0) {
        const float shape[][2] = {{x - 6, y - 8}, {x + 5, y - 8}, {x, y - 1},    {x + 7, y - 1},
                                  {x - 4, y + 9}, {x, y + 1},     {x - 8, y + 1}};
        book_poly(a, shape, 7, c);
    } else if (school == MANDALA && branch == 1) {
        const float shape[][2] = {
            {x - 7, y - 7}, {x + 7, y - 7}, {x + 6, y + 3}, {x, y + 9}, {x - 6, y + 3}};
        book_poly(a, shape, 5, c);
    } else if (school == MANDALA) {
        rounded(a, x - 8, y - 8, 16, 16, 8, c);
        rounded(a, x - 3, y - 9, 14, 14, 7, RGB(.93f, .79f, .54f));
    } else if (branch == 0) {
        for (int k = -1; k <= 1; ++k) {
            rect(a, x + k * 5, y - 7, 1.2f, 14, c);
            rect(a, x - 7, y + k * 5, 14, 1.2f, c);
        }
    } else if (branch == 1) {
        const float shape[][2] = {{x - 8, y - 3}, {x, y - 3}, {x, y - 7},    {x + 9, y},
                                  {x, y + 7},     {x, y + 3}, {x - 8, y + 3}};
        book_poly(a, shape, 7, c);
    } else {
        rounded(a, x - 7, y - 8, 14, 16, 3, c);
        rect(a, x - 8, y - 5, 16, 2, RGB(.93f, .79f, .54f));
        rect(a, x - 8, y + 3, 16, 2, RGB(.93f, .79f, .54f));
    }
}
static void draw_skill_tree(App *a) {
    Game *g = &a->game;
    Hero *h = &g->hero;
    School school = a->pattern_index == LOOM ? LOOM : MANDALA;
    bool loom = school == LOOM;
    const Color accent = loom ? RGB(.38f, .23f, .58f) : RGB(.34f, .42f, .24f);
    const Color bark = loom ? RGB(.32f, .20f, .35f) : RGB(.44f, .26f, .13f);
    const Color grain = loom ? RGB(.57f, .36f, .55f) : RGB(.67f, .43f, .23f);
    const Color sap = loom ? RGB(.81f, .58f, .98f) : RGB(.90f, .77f, .31f);
    const Color none = {0};
    const char *const school_name = loom ? "Margin Weavers" : "Covenant Scribes";
    const int need[] = {0, 4, 10};
    char line[130];
    rect(a, 0, 0, 1280, 720, RGBA(.06f, .035f, .08f, .91f));
    folio(a, 72, 30, 1136, 666, RGB(.97f, .88f, .70f), 12);
    rect(a, 84, 42, 1112, 3, RGB(.78f, .51f, .22f));
    story_center(a,360,50,560,26,"THE DISCIPLINE TREES",brush_ink,false);
    story_center(a,360,80,560,22,school_name,accent,false);
    snprintf(line, sizeof line, "%d %s  |  %s %d", magic_skill_points(g, school),
             tanuki_localize("school points", a->ptbr), tanuki_localize("glyph rank", a->ptbr),
             g->mode == STORY ? h->rank : 5);
    story_center(a,360,107,560,15,line,brush_ink,false);
    book_button(a, 100, 72, 260, 36, "TAB", "Covenant Scribes", !loom);
    book_button(a, 920, 72, 260, 36, "TAB", "Margin Weavers", loom);
    tree_leaf(a, 640, 536, 534, 39, 0, RGBA(.65f, .46f, .29f, .17f));
    for (int k = 0; k < 5; ++k)
        tree_stroke(a, tree_roots[k], k < 2 ? 4 : 3, bark, grain);
    const Bough trunk[] = {{640, 535, 34}, {635, 498, 30}, {640, 456, 24}, {638, 408, 19}};
    tree_stroke(a, trunk, 4, bark, grain);
    for (int k = 0; k < 3; ++k)
        tree_stroke(a, tree_branches[k], k == 1 ? 8 : 11, bark, grain);
    const Color leaves[2][3] = {
        {RGBA(.45f, .62f, .30f, .38f), RGBA(.68f, .73f, .35f, .42f), RGBA(.85f, .62f, .29f, .33f)},
        {RGBA(.73f, .52f, .83f, .38f), RGBA(.53f, .36f, .69f, .28f), RGBA(.88f, .62f, .76f, .42f)}};
    for (int k = 0; k < 10; ++k) {
        tree_stroke(a, tree_twigs[k], 3, bark, none);
        Bough p = tree_twigs[k][2];
        for (int j = 0; j < 5; ++j) {
            float ang = k * 1.8f + j * 1.24f;
            tree_leaf(a, p.x + (9 + 4 * (j % 3)) * cosf(ang), p.y + 13 * sinf(ang),
                      29 + 4 * ((k + j) % 3), 12, ang, leaves[school][(k + j) % 3]);
        }
    }
    for (int k = 0; k < 3; ++k) {
        int rank = h->skill_tier[school][k];
        if (rank > 0) {
            int n = k == 1 ? (int[]){3, 5, 7}[rank - 1] : (int[]){5, 8, 11}[rank - 1];
            Bough track[11];
            for (int j = 0; j < n; ++j) {
                track[j] = tree_branches[k][j];
                track[j].r = 2.2f;
            }
            tree_stroke(a, track, n, sap, none);
        }
        float x = 350 + 290 * k;
        rounded(a, x - 122, 466, 244, 32, 5, RGB(.93f, .79f, .54f));
        tree_branch_icon(a, school, k, x - 107, 482, accent);
        story_center(a,x-112,475,224,16,tree_specializations[school][k],accent,false);
        if (h->specialization[school] == k + 1)
            book_diamond(a, x + 109, 482, 4, gold);
        for (int tier = 0; tier < 3; ++tier) {
            float xx = tree_centers[k][tier][0], yy = tree_centers[k][tier][1];
            SkillState state = magic_skill_state(g, school, k + 1, tier + 1);
            Color surround = state == SKILL_LEARNED     ? accent
                             : state == SKILL_AVAILABLE ? RGB(.60f, .31f, .13f)
                                                        : RGB(.53f, .46f, .40f);
            Color fill = state == SKILL_LEARNED
                             ? (loom ? RGB(.76f, .61f, .89f) : RGB(.79f, .85f, .55f))
                         : state == SKILL_AVAILABLE ? RGB(.98f, .82f, .47f)
                                                    : RGB(.90f, .84f, .69f);
            float glow = .52f + .14f * sinf(g->time * 4);
            if (a->selection == 3 * k + tier)
                tree_leaf(a, xx, yy, 230, 88, 0, RGBA(.97f, .67f, .24f, glow));
            tree_leaf(a, xx, yy + 2, 220, 78, 0, bark);
            tree_leaf(a, xx, yy, 218, 76, 0, surround);
            tree_leaf(a, xx, yy, 212, 71, 0, fill);
            for (int side = -1; side <= 1; side += 2) {
                const float vein[][2] = {{xx + side * 99, yy},
                                         {xx + side * 73, yy - 8},
                                         {xx + side * 84, yy},
                                         {xx + side * 73, yy + 8}};
                book_poly(a, vein, 4, RGBA(.64f, .50f, .31f, .37f));
            }
            story_center(a,xx-100,yy-20,200,16,magic_skill_name(school,k+1,tier+1),brush_ink,false);
            story_center(a,xx-100,yy-1,200,13,tree_state_name(state),brush_ink,false);
            snprintf(line, sizeof line, "%s %d / %s %d", tanuki_localize("rank", a->ptbr), tier + 3,
                     tanuki_localize("practice", a->ptbr), need[tier]);
            story_center(a,xx-100,yy+14,200,11,g->mode==STORY?line:"test freely",brush_ink,false);
            if (state == SKILL_LEARNED)
                for (int j = 0; j < 4; ++j) {
                    float ang = (float[]){.4f, 2, 3.6f, 5.1f}[j];
                    book_diamond(a, xx + 101 * cosf(ang), yy + 31 * sinf(ang), 2.8f,
                                 RGBA(1, .82f, .36f, glow));
                }
        }
    }
    rounded(a, 527, 520, 226, 31, 4, RGB(.94f, .78f, .49f));
    center_text(a, 527, 526, 226, 19, loom ? "LOOM OF THE MARGIN" : "THE COVENANT", brush_ink);
    book_rule(a, 100, 559, 1080);
    int selected = (int)clampf(a->selection, 0, 8), branch = selected / 3, tier = selected % 3;
    SkillState state = magic_skill_state(g, school, branch + 1, tier + 1);
    txt(a, 100, 566, 23, magic_skill_name(school, branch + 1, tier + 1), accent);
    txt(a, 100, 591, 18, tree_descriptions[school][branch][tier], brush_ink);
    snprintf(line, sizeof line, "%u %s / %d %s | %s", h->skill_practice[school][branch],
             tanuki_localize("practice", a->ptbr), need[tier], tanuki_localize("required", a->ptbr),
             tanuki_localize(tree_state_name(state), a->ptbr));
    txt(a, 100, 613, 16, line, brush_ink);
    txt(a, 100, 649, 15, *a->status ? a->status : "Grow your tree; learned leaves are permanent.",
        brush_ink);
    book_button(a, 660, 642, 178, 42, "A", "Attune branch", false);
    book_button(a, 850, 642, 166, 42, "ENTER", "Learn", state == SKILL_AVAILABLE);
    book_button(a, 1030, 642, 150, 42, "ESC", "Back", false);
}
static const Color atlas_paper = {.93f, .85f, .69f, 1}, atlas_ink = {.24f, .17f, .22f, 1},
                   atlas_sea = {.37f, .62f, .69f, 1}, atlas_gold = {1, .78f, .32f, 1};
typedef struct {
    float x, y, h, seen;
    Color c;
} AtlasSample;
typedef struct {
    float x, y, w, h, range;
    Vec3 origin;
    bool full;
} AtlasView;
static Color atlas_mix(Color a, Color b, float u) {
    return RGBA(lerpf(a.r, b.r, u), lerpf(a.g, b.g, u), lerpf(a.b, b.b, u), lerpf(a.a, b.a, u));
}
static float atlas_seen(const Game *g, float x, float z) {
    if (g->mode == SANDBOX)
        return 1;
    float cell = TERRAIN_SIZE / DEED_CHART_SIZE;
    float fx = (x + TERRAIN_SIZE * .5f) / cell - .5f, fz = (z + TERRAIN_SIZE * .5f) / cell - .5f;
    int col = (int)floorf(fx), row = (int)floorf(fz);
    float c[4] = {0};
    for (int k = 0; k < 4; ++k) {
        int i = col + (k & 1), j = row + (k >> 1);
        if (i >= 0 && j >= 0 && i < DEED_CHART_SIZE && j < DEED_CHART_SIZE) {
            int bit = j * DEED_CHART_SIZE + i;
            c[k] = (g->deeds.chart[bit / 64] >> (bit % 64)) & 1u;
        }
    }
    return smoothstep(0, 1,
                      lerpf(lerpf(c[0], c[1], fx - col), lerpf(c[2], c[3], fx - col), fz - row));
}
static Vec3 atlas_point(AtlasView v, Vec3 p) {
    return V3(v.x + v.w * (.5f + .5f * (p.x - v.origin.x) / v.range),
              v.y + v.h * (.5f - .5f * (p.z - v.origin.z) / v.range), 0);
}
static AtlasSample atlas_sample(const App *a, AtlasView v, float px, float py) {
    const Game *g = &a->game;
    float x = v.origin.x + ((px - v.x) / v.w - .5f) * 2 * v.range;
    float z = v.origin.z + (.5f - (py - v.y) / v.h) * 2 * v.range;
    float ref[5];
    if(reference_terrain_atlas(&a->terrain,x,z,ref)){
        float h=ref[0],u=ref[1],uv_y=ref[2],seen=atlas_seen(g,x,z);
        float shade=clampf(.022f*h+.14f*ref[3]-.10f*ref[4],-.16f,.42f);
        Color base=atlas_mix(atlas_mix(RGB(.59f,.72f,.44f),RGB(.84f,.66f,.41f),u),
                             atlas_mix(RGB(.49f,.68f,.52f),RGB(.79f,.86f,.89f),u),uv_y);
        if(region_at(V3(x,h,z))==REGION_ORCHARD)base=atlas_mix(base,RGB(.75f,.55f,.63f),.25f);
        Color land=shade<0?atlas_mix(base,atlas_paper,-shade):atlas_mix(base,RGB(.29f,.38f,.29f),shade);
        Color water=atlas_mix(atlas_sea,RGB(.19f,.38f,.54f),clampf(.13f*(WATER_LEVEL-h),0,.6f));
        Color pigment=atlas_mix(water,land,smoothstep(WATER_LEVEL-.45f,WATER_LEVEL+.70f,h));
        return (AtlasSample){px,py,h,seen,atlas_mix(atlas_paper,pigment,.60f+.40f*seen)};
    }
    float h = terrain_height(&a->terrain, x, z);
    Biome b = terrain_biome(x, z, h);
    static const Color ground[] = {
        {.59f, .72f, .44f, 1}, {.70f, .58f, .58f, 1}, {.84f, .66f, .41f, 1}, {.79f, .86f, .89f, 1},
        {.49f, .68f, .52f, 1}, {.63f, .59f, .49f, 1}, {.54f, .70f, .53f, 1}, {.68f, .58f, .58f, 1},
        {.72f, .73f, .66f, 1}, {.37f, .62f, .69f, 1}};
    float slope = terrain_height(&a->terrain, x - 2, z + 2) - h;
    float tone = clampf(.022f * h + .065f * slope, -.16f, .42f);
    Color land = tone < 0 ? atlas_mix(ground[b], atlas_paper, -tone)
                          : atlas_mix(ground[b], RGB(.29f, .38f, .29f), tone);
    Color water =
        atlas_mix(atlas_sea, RGB(.19f, .38f, .54f), clampf(.13f * (WATER_LEVEL - h), 0, .6f));
    Color pigment = atlas_mix(water, land, smoothstep(WATER_LEVEL - .45f, WATER_LEVEL + .70f, h));
    float seen = atlas_seen(g, x, z);
    return (AtlasSample){px, py, h, seen, atlas_mix(atlas_paper, pigment, .60f + .40f * seen)};
}
/* Emit through Leaf's normal triangle path, then apply the three pigment
   samples to the appended vertices. No square-pixel texture is involved. */
static void atlas_triangle(App *a, AtlasSample p, AtlasSample q, AtlasSample r) {
    Renderer *renderer = &a->renderer;
    size_t start = renderer->ui_count;
    ui_solid_triangle(renderer, sx(a, p.x), sy(a, p.y), sx(a, q.x), sy(a, q.y), sx(a, r.x),
                      sy(a, r.y), p.c);
    if (renderer->ui_count == start + 3) {
        renderer->ui[start + 1].color = q.c;
        renderer->ui[start + 2].color = r.c;
    }
}
static void atlas_contours(App *a, AtlasSample p, AtlasSample q, AtlasSample r, bool full) {
    float seen = fminf(p.seen, fminf(q.seen, r.seen));
    if (!full && seen < .5f)
        return;
    float gap = full ? 15 : 3, lo = fminf(p.h, fminf(q.h, r.h)), hi = fmaxf(p.h, fmaxf(q.h, r.h));
    AtlasSample s[] = {p, q, r};
    for (float level = fmaxf(0, ceilf(lo / gap) * gap); level < hi; level += gap) {
        float x[2], y[2];
        int n = 0;
        for (int k = 0; k < 3 && n < 2; ++k) {
            AtlasSample t = s[k], u = s[(k + 1) % 3];
            if ((t.h < level) == (u.h < level))
                continue;
            float f = (level - t.h) / (u.h - t.h);
            x[n] = lerpf(t.x, u.x, f);
            y[n++] = lerpf(t.y, u.y, f);
        }
        if (n == 2)
            book_line(a, x[0], y[0], x[1], y[1], .65f,
                      RGBA(.28f, .33f, .24f, full ? .13f + .19f * seen : .36f));
    }
}
static void atlas_terrain(App *a, AtlasView v) {
    if (v.full) {
        enum { N = 88 };
        AtlasSample grid[(N + 1) * (N + 1)];
        for (int j = 0; j <= N; ++j)
            for (int i = 0; i <= N; ++i)
                grid[j * (N + 1) + i] = atlas_sample(a, v, v.x + v.w * i / N, v.y + v.h * j / N);
        for (int pass = 0; pass < 2; ++pass)
            for (int j = 0; j < N; ++j)
                for (int i = 0; i < N; ++i) {
                    AtlasSample *p = &grid[j * (N + 1) + i];
                    if (pass == 0) {
                        atlas_triangle(a, p[0], p[1], p[N + 1]);
                        atlas_triangle(a, p[1], p[N + 2], p[N + 1]);
                    } else {
                        atlas_contours(a, p[0], p[1], p[N + 1], true);
                        atlas_contours(a, p[1], p[N + 2], p[N + 1], true);
                    }
                }
    } else {
        enum { RINGS = 12, SIDES = 72 };
        AtlasSample ring[RINGS][SIDES];
        float cx = v.x + v.w * .5f, cy = v.y + v.h * .5f;
        AtlasSample center = atlas_sample(a, v, cx, cy);
        for (int j = 0; j < RINGS; ++j)
            for (int i = 0; i < SIDES; ++i) {
                float arc = LEAF_TAU * i / SIDES, r = (j + 1.f) / RINGS;
                ring[j][i] = atlas_sample(a, v, cx + v.w * .5f * r * cosf(arc),
                                          cy + v.h * .5f * r * sinf(arc));
            }
        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < SIDES; ++i) {
                int next = (i + 1) % SIDES;
                if (pass == 0)
                    atlas_triangle(a, center, ring[0][i], ring[0][next]);
                else
                    atlas_contours(a, center, ring[0][i], ring[0][next], false);
                for (int j = 1; j < RINGS; ++j) {
                    AtlasSample p = ring[j - 1][i], q = ring[j][i], r = ring[j][next],
                                s = ring[j - 1][next];
                    if (pass == 0) {
                        atlas_triangle(a, p, q, r);
                        atlas_triangle(a, p, r, s);
                    } else {
                        atlas_contours(a, p, q, r, false);
                        atlas_contours(a, p, r, s, false);
                    }
                }
            }
    }
}
static bool atlas_inside(AtlasView v, Vec3 p, float inset) {
    if (v.full)
        return p.x >= v.x + inset && p.x <= v.x + v.w - inset && p.y >= v.y + inset &&
               p.y <= v.y + v.h - inset;
    return hypotf(p.x - v.x - v.w * .5f, p.y - v.y - v.h * .5f) < v.w * .5f - inset;
}
static void atlas_edge(App *a, AtlasView v, Vec3 p, Vec3 q, float w, Color c) {
    p = atlas_point(v, p);
    q = atlas_point(v, q);
    if (!v.full) {
        float cx = v.x + v.w * .5f, cy = v.y + v.h * .5f, r = v.w * .5f - 4;
        float dx = q.x - p.x, dy = q.y - p.y, px = p.x - cx, py = p.y - cy;
        float aa = dx * dx + dy * dy, bb = px * dx + py * dy, cc = px * px + py * py - r * r;
        float disc = bb * bb - aa * cc;
        if (aa < .0001f || disc < 0)
            return;
        float lo = fmaxf(0, (-bb - sqrtf(disc)) / aa), hi = fminf(1, (-bb + sqrtf(disc)) / aa);
        if (lo >= hi)
            return;
        q = V3(p.x + dx * hi, p.y + dy * hi, 0);
        p.x += dx * lo;
        p.y += dy * lo;
    } else if (!atlas_inside(v, p, 0) || !atlas_inside(v, q, 0))
        return;
    book_line(a, p.x, p.y, q.x, q.y, w, c);
}
static void atlas_pin(App *a, Vec3 p, char kind, Color c, float r) {
    if (kind == 't') {
        rect(a, p.x - r, p.y - r * .35f, r * 2, r * 1.35f, atlas_ink);
        rect(a, p.x - r + 1, p.y - r * .32f, r * 2 - 2, r * 1.32f - 1, c);
        const float roof[][2] = {
            {p.x - r - 1, p.y - r * .3f}, {p.x, p.y - r * 1.3f}, {p.x + r + 1, p.y - r * .3f}};
        book_poly(a, roof, 3, atlas_ink);
    } else if (kind == 's') {
        rounded(a, p.x - r, p.y - r, r * 2, r * 2, 1, atlas_ink);
        rounded(a, p.x - r + 1, p.y - r + 1, r * 2 - 2, r * 2 - 2, 1, c);
    } else {
        book_diamond(a, p.x, p.y, r + 1, atlas_ink);
        book_diamond(a, p.x, p.y, r, c);
    }
}
static bool atlas_discovered(const Game *g, Vec3 p) {
    return g->mode == SANDBOX || deeds_chart_seen(g, p.x, p.z);
}
static void map(App *a, float x, float y, float w, float h, bool full) {
    Game *g = &a->game;
    Vec3 player = g->hero.body.pos;
    const float range =
        full ? TERRAIN_SIZE * .5f : (float[]){36, 60, 96}[a->settings.minimap_range];
    AtlasView v = {x, y, w, h, range, full ? V3(0, 0, 0) : player, full};
    bool cached=a->atlas.valid&&a->atlas.full==full&&a->atlas.x==x&&a->atlas.y==y&&
        a->atlas.w==w&&a->atlas.h==h&&a->atlas.range==range&&a->atlas.width==a->renderer.width&&
        a->atlas.height==a->renderer.height&&a->atlas.seed==a->terrain.seed&&
        a->atlas.land_revision==a->terrain.land_revision&&a->atlas.road_revision==a->terrain.road_revision&&
        a->atlas.sandbox==(g->mode==SANDBOX)&&!memcmp(a->atlas.chart,g->deeds.chart,sizeof a->atlas.chart)&&
        (full||xzdist(player,a->atlas.anchor)<=fminf(4.f,.1f*range));
    if(cached)v.origin=a->atlas.anchor;
    float cx = x + w * .5f, cy = y + h * .5f, r = w * .5f;
    if (full) {
        rect(a, x - 4, y - 4, w + 8, h + 8, atlas_paper);
    } else {
        rounded(a, x - 2, y - 1, w + 8, h + 8, r + 4, RGBA(.25f, .13f, .21f, .45f));
        rounded(a, x - 4, y - 4, w + 8, h + 8, r + 4, atlas_ink);
        rounded(a, x - 2, y - 2, w + 4, h + 4, r + 2, atlas_gold);
        rounded(a, x, y, w, h, r, atlas_paper);
    }
    if(!full)renderer_ui_checkpoint(&a->renderer,3);
    if(cached&&renderer_ui_append(&a->renderer,a->atlas.vertices,a->atlas.count))a->atlas.hits++;
    else{
        size_t start=a->renderer.ui_count;
        atlas_terrain(a,v);
        size_t count=a->renderer.ui_count-start;
        if(count&&!a->renderer.ui_failed){
            if(count>a->atlas.capacity){
                UiVertex *buf=realloc(a->atlas.vertices,count*sizeof *buf);
                if(buf){a->atlas.vertices=buf;a->atlas.capacity=count;}
            }
            if(a->atlas.capacity>=count){
                memcpy(a->atlas.vertices,a->renderer.ui+start,count*sizeof(UiVertex));
                a->atlas.count=count;a->atlas.anchor=v.origin;
                a->atlas.x=x;a->atlas.y=y;a->atlas.w=w;a->atlas.h=h;a->atlas.range=range;
                a->atlas.full=full;a->atlas.sandbox=g->mode==SANDBOX;
                a->atlas.width=a->renderer.width;a->atlas.height=a->renderer.height;
                a->atlas.seed=a->terrain.seed;a->atlas.land_revision=a->terrain.land_revision;
                a->atlas.road_revision=a->terrain.road_revision;
                memcpy(a->atlas.chart,g->deeds.chart,sizeof a->atlas.chart);
                a->atlas.valid=true;a->atlas.rebuilds++;
            }else a->atlas.valid=false;
        }else a->atlas.valid=false;
    }
    if (g->mode == STORY || g->mode == SANDBOX) {
        if(full&&g->conquest.enabled){
            const float cell=60.f;
            for(int ix=-13;ix<=13;ix++)for(int iz=-10;iz<=10;iz++){
                Vec3 q=V3(ix*cell,0,iz*cell);
                int owner=conquest_owner(g,q);
                if(!owner)continue;
                Vec3 p=atlas_point(v,q);
                if(!atlas_inside(v,p,4))continue;
                Color tint=conquest_color(owner);tint.a=.22f;
                float rw=w*cell/(2*range),rh=h*cell/(2*range);
                rect(a,p.x-rw*.5f,p.y-rh*.5f,rw+.2f,rh+.2f,tint);
            }
        }
        for(int t=0;t<TOWN_COUNT;++t)
            if(!g->towns[t].destroyed && atlas_discovered(g,town_defs[t].pos)) {
                const CivicRoadPlan *plan=&g->civic_roads[t];
                for(int j=0;j<plan->count;j++){
                    const CivicRoad *r=&plan->built[j];
                    atlas_edge(a,v,V3(r->ax,0,r->az),V3(r->bx,0,r->bz),full?1:2,
                        r->stage==1?RGBA(.68f,.53f,.31f,.8f):RGBA(.52f,.38f,.20f,.8f));
                }
            }
        for (int i = 0; i < g->building_count; ++i) {
            Building *b = &g->buildings[i];
            Vec3 p = atlas_point(v, b->pos);
            if (!b->built || b->hp <= 0 || !atlas_discovered(g, b->pos))
                continue;
            if (!full && atlas_inside(v, p, 8)) {
                float bw = fmaxf(2, b->width * w / (2 * range)),
                      bh = fmaxf(2, b->length * h / (2 * range));
                rect(a, p.x - bw / 2, p.y - bh / 2, bw, bh,
                     b->role == SHOP ? atlas_gold : RGBA(.53f, .36f, .29f, .9f));
            }
        }
        for (int k = 0; k < 2; ++k)
            if (railway_available(g, k)) {
                const ArcPath *rail = &a->railway.routes[k].rail;
                int stride = full ? 8 : 3;
                for (int j = 0; j < rail->count - 1; j += stride) {
                    Vec3 p = rail->points[j],
                         q = rail->points[j + stride < rail->count ? j + stride : rail->count - 1];
                    if (!atlas_discovered(g, p))
                        continue;
                    atlas_edge(a, v, p, q, full ? 2 : 3.2f, RGB(.19f, .23f, .25f));
                    atlas_edge(a, v, p, q, 1.0f, RGB(.75f, .72f, .62f));
                }
            }
        for(int k=0;k<MAX_CARAVANS;k++)if(g->caravans[k].active&&atlas_discovered(g,g->caravans[k].pos)){
            Vec3 p=atlas_point(v,g->caravans[k].pos);
            if(atlas_inside(v,p,8))atlas_pin(a,p,'s',g->journeys[k].event?red:atlas_gold,3);
        }
        for(int k=0;k<RESOURCE_PATCH_COUNT;k++)if(g->resources[k].initialized&&atlas_discovered(g,g->resources[k].pos)){
            Vec3 p=atlas_point(v,g->resources[k].pos);
            if(atlas_inside(v,p,8))atlas_pin(a,p,'s',k%2?RGB(.48f,.54f,.60f):RGB(.32f,.62f,.35f),3);
        }
        for(int k=0;k<MAX_REFUGEE_GROUPS;k++)if(g->refugees[k].active&&atlas_discovered(g,g->refugees[k].pos)){
            Vec3 p=atlas_point(v,g->refugees[k].pos);
            if(atlas_inside(v,p,8))atlas_pin(a,p,'s',RGB(.63f,.44f,.74f),4);
        }
        if(g->conquest.enabled){
            for(int i=0;i<CONQUEST_SITES;i++){
                Vec3 q=conquest_position(g,i),p=atlas_point(v,q);
                if(!atlas_inside(v,p,9)||(!full&&!atlas_discovered(g,q)))continue;
                const FortressState *f=&g->conquest.sites[i];
                Color tint=conquest_color(f->owner);
                atlas_pin(a,p,'s',f->challenger?red:tint,full?5:4);
                if(full){
                    char label[128];snprintf(label,sizeof label,"%s: %s",conquest_name(i),conquest_faction(f->owner));
                    txt(a,p.x+7,p.y-12,11,label,tint);
                }
            }
        }
        for (int k = 0; k < TOWN_COUNT; ++k) {
            Vec3 p = atlas_point(v, town_defs[k].pos);
            if (atlas_inside(v, p, 10)) {
                atlas_pin(a, p, 't',
                          g->towns[k].destroyed ? red
                          : town_defs[k].human  ? RGB(.84f, .47f, .28f)
                                                : RGB(.32f, .70f, .54f),
                          4);
                if (full)
                    txt(a, p.x + 6, p.y + 3, 11, town_defs[k].name, atlas_ink);
            }
        }
        for (int k = 0; k < SHRINE_COUNT; ++k) {
            Vec3 q = V3(shrine_defs[k].x, 0, shrine_defs[k].z), p = atlas_point(v, q);
            if (atlas_inside(v, p, 9) && ((g->shrine_solved & (1u << k)) || atlas_discovered(g, q)))
                atlas_pin(a, p, 's',
                          (g->shrine_solved & (1u << k)) ? atlas_gold : RGB(.58f, .43f, .71f), 4);
        }
        for (int k = 0; k < INK_RING_COUNT; ++k) {
            Vec3 q = V3(ink_rings[k].x, 0, ink_rings[k].z), p = atlas_point(v, q);
            if (atlas_inside(v, p, 9) && atlas_discovered(g, q))
                atlas_pin(a, p, 's',
                          g->ring_cleared & (1u << k) ? atlas_gold : RGB(.65f, .29f, .38f), 3);
        }
        for (int k = 0; k < 3; ++k) {
            Vec3 p = atlas_point(v, cave_defs[k].pos);
            if (atlas_inside(v, p, 8) && atlas_discovered(g, cave_defs[k].pos))
                atlas_pin(a, p, 's', RGB(.47f, .39f, .43f), 3);
            p = atlas_point(v, ruin_defs[k].pos);
            if (atlas_inside(v, p, 8) && atlas_discovered(g, ruin_defs[k].pos))
                atlas_pin(a, p, 's', RGB(.58f, .43f, .71f), 3);
        }
        for (int k = 0; k < 4; ++k) {
            Vec3 p = atlas_point(v, harbour_defs[k].pos);
            if (atlas_inside(v, p, 8) && (full || atlas_discovered(g, harbour_defs[k].pos)))
                atlas_pin(a, p, 's', atlas_sea, 3.6f);
        }
    }
    if(g->mode==STORY||g->mode==SANDBOX)for(int k=0;k<TRAVEL_CACHE_COUNT;k++){
        if(!(g->hero.travel_known&(1u<<k))||(g->hero.travel_found&(1u<<k)))continue;
        Vec3 p=atlas_point(v,V3(magic_travel_caches[k].x,0,magic_travel_caches[k].z));
        if(atlas_inside(v,p,7))atlas_pin(a,p,'d',atlas_gold,full?5:4);
    }
    if(!full)renderer_ui_checkpoint(&a->renderer,4);
    if (!full)
        for (int k = 0; k < g->creature_count; ++k) {
            const Creature *c = &g->creatures[k];
            Vec3 p = atlas_point(v, c->body.pos);
            if (c->alive && atlas_inside(v, p, 10) && atlas_discovered(g, c->body.pos))
                atlas_pin(a, p, 'd', c->hostile ? RGB(.78f, .25f, .33f) : RGB(.32f, .70f, .54f),
                          2.9f);
        }
    if (g->pilgrimage.enabled && !g->pilgrimage.finished && (!g->terrain->reference_grid||journal_current_objective(g)>=0)) {
        Vec3 p = atlas_point(v, pilgrimage_target(g, &g->pilgrimage));
        float d = hypotf(p.x - cx, p.y - cy);
        if (!full && d > r - 11) {
            p.x = cx + (p.x - cx) * (r - 11) / d;
            p.y = cy + (p.y - cy) * (r - 11) / d;
        }
        if (atlas_inside(v, p, 4))
            atlas_pin(a, p, 'd', atlas_gold, 5.5f);
    }
    if (!full)
        for (int i = 0; i < 16; ++i) {
            float t = LEAF_TAU * i / 16, dx = sinf(t), dy = -cosf(t), r0 = r - (i % 4 ? 4 : 8);
            book_line(a, cx + dx * r0, cy + dy * r0, cx + dx * (r - 1), cy + dy * (r - 1),
                      i % 4 ? .8f : 1.6f, atlas_ink);
            if (i % 4 == 0) {
                const char *card[] = {"N", "E", "S", "W"};
                Vec3 p = V3(cx + dx * (r - 9), cy + dy * (r - 9), 0);
                rounded(a, p.x - 6, p.y - 6, 12, 12, 6, atlas_paper);
                txt(a, p.x - 4, p.y - 8, 13, card[i / 4], atlas_ink);
            }
        }
    Vec3 p = atlas_point(v, player);
    if (atlas_inside(v, p, 6))
        for (int i = 0; i < 2; ++i) {
            float d = i ? 7 : 9, dx = sinf(g->hero.yaw), dy = -cosf(g->hero.yaw);
            const float tri[][2] = {
                {p.x + d * dx, p.y + d * dy},
                {p.x - d * .65f * dx + d * .58f * dy, p.y - d * .65f * dy - d * .58f * dx},
                {p.x - d * .65f * dx - d * .58f * dy, p.y - d * .65f * dy + d * .58f * dx}};
            book_poly(a, tri, 3, i ? atlas_paper : atlas_ink);
        }
    if (full) {
        const RegionId continents[] = {REGION_SABLE, REGION_CROWN, REGION_JADE};
        for (unsigned i = 0; i < sizeof continents / sizeof *continents; ++i) {
            const ValleyRegion *region = &valley_regions[continents[i]];
            Vec3 p = atlas_point(v, V3(region->x, 0, region->z));
            txt(a, p.x - 27, p.y + 20, 13, region->name, atlas_ink);
        }
        txt(a, x + 9, y + 6, 20, "N", atlas_ink);
        const float arrow[][2] = {{x + 16, y + 29}, {x + 12, y + 42}, {x + 20, y + 42}};
        book_poly(a, arrow, 3, atlas_ink);
    }
}
static void segments(App *a, float x, float y, float w, float h, int count, float fraction,
                     Color color) {
    if(count<1)count=1;if(count>16)count=16;
    float cell = (w - 2 * (count - 1)) / count;
    for (int i = 0; i < count; i++) {
        float fill = clampf(fraction * count - i, 0, 1);
        rounded(a, x + i * (cell + 2), y, cell, h, 1.5f, RGB(.43f, .31f, .34f));
        if (fill > 0)
            rounded(a, x + i * (cell + 2), y, cell * fill, h, 1.5f, color);
    }
}
/* UI layout uses measured visible glyph widths, so translated copy retains its
   own line breaks. UTF-8 grapheme bytes are never cut in the middle. */
static int hud_lines(App *a,const char *message,float size,float width,
                     char (*out)[160],int limit) {
    const char *p=tanuki_localize(message?message:"",a->ptbr);
    int lines=0;
    while(*p&&lines<limit) {
        while(*p==' ') ++p;
        const char *q=p,*space=NULL,*safe=p;
        while(*q&&*q!='\n') {
            const char *prev=q;
            if(*q==' ') space=q;
            ++q;
            while(((unsigned char)*q&0xc0u)==0x80u) ++q;
            size_t bytes=(size_t)(q-p);
            if(bytes>=160) break;
            memcpy(out[lines],p,bytes);out[lines][bytes]=0;
            float w=ui_text_width(&a->renderer,sy(a,size),out[lines]);
            if(w>sx(a,width)&&prev>p) {
                if(space&&space>p) safe=space;
                break;
            }
            safe=q;
        }
        if(safe==p&&*p!='\n') safe=q>p?q:p+1;
        size_t n=(size_t)(safe-p);
        if(n>159) n=159;
        memcpy(out[lines],p,n);out[lines][n]=0;
        p=safe;
        if(*p=='\n') ++p;
        ++lines;
    }
    return lines;
}
static Color source_rep_color(int score){return score<0?RGB(.61f,.20f,.17f):score>=25?RGB(.16f,.38f,.24f):RGB(.43f,.28f,.10f);}
static const char *source_rep_name(int score){return score<0?"Wary":score<10?"Stranger":score<25?"Known":score<50?"Trusted":"Honored";}
static void source_law_alert(App *a){
    Game *g=&a->game;unsigned id=g->source_last_weaving_town;
    if(!g->terrain->reference_grid||g->mode!=STORY||!id||id>TOWN_COUNT||g->source_last_weaving_until<=g->time)return;
    folio(a,365,177,550,53,RGB(.96f,.75f,.70f),8);
    story_center(a,378,184,524,18,"FORBIDDEN MAGIC WITNESSED",red,true);
    char line[120];snprintf(line,sizeof line,"%s | Trust -%d | Suspicion %u",town_defs[id-1].name,abs((int)g->source_last_weaving_loss),g->source_last_weaving_heat);
    story_center(a,378,205,524,16,line,brush_ink,false);
}
static void source_reputation_journal(App*a){
    Game*g=&a->game;char b[144];int human=0,animal=0,nh=0,na=0;
    static const char *const traditions[TOWN_COUNT]={"Lantern Guild","Caravan Compact","Hearth Oath","Reed Covenant","Granary Assembly","Forge League"};
    for(int i=0;i<TOWN_COUNT;i++){if(town_defs[i].human){human+=g->towns[i].trust;nh++;}else{animal+=g->towns[i].trust;na++;}}
    story_text(a,176,120,24,"RELATIONS OF THE FRONTIER",vermilion,true);
    snprintf(b,sizeof b,"HUMAN %+d      ANIMAL %+d",(int)nearbyintf((float)human/fmaxf(1,nh)),(int)nearbyintf((float)animal/fmaxf(1,na)));
    txt(a,176,146,22,b,brush_ink);
    txt(a,176,174,17,"Covenant editing is lawful; witnessed Margin weaving is forbidden.",brush_ink);
    for(int i=0;i<TOWN_COUNT;i++){
        const Town*v=&g->towns[i];float y=197+i*57;int score=v->trust,heat=community_source_suspicion(g,i);
        Color col=source_rep_color(score);rounded(a,174,y,902,54,6,RGB(.91f,.81f,.68f));
        snprintf(b,sizeof b,"%s / %s",town_defs[i].name,traditions[i]);story_fit(a,188,y+4,512,18,b,brush_ink,false);
        snprintf(b,sizeof b,"%s %+d",source_rep_name(score),score);story_fit(a,718,y+4,195,18,b,col,false);
        snprintf(b,sizeof b,"Accord %+d",v->accord);story_fit(a,925,y+6,140,14,b,brush_ink,false);
        rect(a,188,y+25,350,8,brush_ink);rect(a,363,y+25,2,8,cream);
        float span=1.75f*clampf(abs(score),0,100);rect(a,score<0?363-span:363,y+25,fmaxf(1,span),8,col);
        if(v->destroyed||score<0||heat>=25)snprintf(b,sizeof b,"TRADE CLOSED");
        else snprintf(b,sizeof b,"TRADE OPEN | %d%% OFF",market_discount(g,i));
        story_fit(a,556,y+22,350,15,b,col,false);
        snprintf(b,sizeof b,"Forbidden-magic suspicion %d/100 | Incidents: %u",heat,g->source_weaving_incidents[i]);
        story_fit(a,188,y+37,812,14,b,brush_ink,false);
    }
    txt(a,176,566,16,"Known 10 | Trusted 25 (20% off) | Honored 50 (35% off)",brush_ink);
    txt(a,176,588,15,"Favors and time reduce suspicion. RESIDENTS tracks personal trust.",brush_ink);
}
static void hud_toast(App *a,bool writing) {
    const Game *g=&a->game;
    float t=g->notice_time,fade=game_notice_alpha(g),duration=g->notice_duration>0?g->notice_duration:5;
    if(fade<=0||!*g->notice) return;
    char lines[3][160];
    const float size=18;
    int n=hud_lines(a,g->notice,size,617,lines,3);
    float maxw=0;
    for(int k=0;k<n;++k)
        maxw=fmaxf(maxw,ui_text_width(&a->renderer,sy(a,size),lines[k])/fmaxf(.01f,sx(a,1)));
    float w=fmaxf(100,32+maxw),h=18+20*n,x=640-w*.5f,y=(writing?401:548)-h+10*(1-smoothstep(0,.18f,duration-t));
    if(trial_active(g)&&!writing){
        float wide=0;
        for(int k=0;k<n;k++){
            if(!strncmp(lines[k],"Wave ",5))for(char *c=lines[k];*c;c++)*c=(char)toupper((unsigned char)*c);
            wide=fmaxf(wide,story_width(tanuki_localize(lines[k],a->ptbr),16));
        }
        w=fmaxf(w,wide+28);x=640-w*.5f;
        size_t first=a->renderer.ui_count;
        folio(a,x,y+16,w,h,cream,5);
        for(int k=0;k<n;++k){
            story_center(a,x+8,y+23+20*k,w-16,16,lines[k],brush_ink,false);
        }
        for(size_t i=first;i<a->renderer.ui_count;i++)a->renderer.ui[i].color.a*=fade;
        return;
    }
    rounded(a,x+2,y+3,w,h,6,RGBA(.08f,.04f,.09f,.5f*fade));
    rounded(a,x,y,w,h,6,RGBA(.14f,.085f,.15f,.95f*fade));
    rect(a,x,y+4,3,h-8,RGBA(.91f,.65f,.29f,fade));
    for(int k=0;k<n;++k) txt(a,x+15,y+8+20*k,size,lines[k],RGBA(.99f,.87f,.62f,fade));
}
typedef struct {const char *p;int n;} CoachToken;
static CoachToken coach_token(const char **source) {
    const char *p=*source;
    while(isspace((unsigned char)*p)) ++p;
    const char *q=p;
    if(isalnum((unsigned char)*q)||*q=='-')
        while(isalnum((unsigned char)*q)||*q=='-'||*q=='_') ++q;
    else if(*q) {
        if(q[1]=='='&&strchr("+-!=<>",q[0])) q+=2;
        else ++q;
    }
    *source=q;
    return (CoachToken){p,(int)(q-p)};
}
static bool coach_tokens_equal(CoachToken a,CoachToken b) {
    return a.n==b.n&&(!a.n||!memcmp(a.p,b.p,(size_t)a.n));
}
static void hud_coach_panel(App *a,bool writing) {
    const Training *t=&a->training;
    const TrainingStep *step=training_step(t);
    const TrainingLesson *lesson=training_lesson_view(t);
    if(!lesson)return;
    float x=376,y=a->mobile&&!writing?120:14,w=516;
    unsigned position=t->finished?lesson->count:(unsigned)t->index+1;
    char line[128];
    if(t->custom)snprintf(line,sizeof line,"MOD LESSON  %s",mod_text(a,lesson->title));
    else snprintf(line,sizeof line,"%s %d  %s",tanuki_localize("LESSON",a->ptbr),t->lesson+1,tanuki_localize(lesson->title,a->ptbr));
    char body[3][160];
    const char *message=step?mod_text(a,step->text):"Lesson complete! Enter next / Esc pause.";
    int body_count=hud_lines(a,message,19,w-28,body,3);
    CoachToken example[112];int starts[112],rows[112],count=0,matches=0,last_row=0,offset=0;
    bool different=false;
    if(step&&step->recipe) {
        const char *recipe=step->recipe,*typed=a->source;
        while(count<(int)(sizeof example/sizeof *example)) {
            CoachToken p=coach_token(&recipe);
            if(!p.n) break;
            CoachToken q=coach_token(&typed);
            if(!different&&coach_tokens_equal(q,p)) ++matches;
            else different=true;
            if(offset+p.n>52&&offset>0) {++last_row;offset=0;}
            starts[count]=offset;rows[count]=last_row;example[count++]=p;
            offset+=p.n+1;
        }
        if(matches==count&&coach_token(&typed).n) different=true;
        else if(matches==count) different=false;
    }
    float h=42+20*body_count+(step&&step->keys?33:0)+(count?20*(last_row+1)+24:0);
    rounded(a,x+3,y+5,w,h,8,RGBA(.09f,.05f,.08f,.5f));
    rounded(a,x,y,w,h,8,RGBA(.12f,.07f,.15f,.94f));
    rect(a,x+7,y,w-14,3,RGB(.94f,.68f,.31f));
    txt(a,x+14,y+8,20,line,paper);
    snprintf(line,sizeof line,"%u/%u",position,lesson->count);
    txt(a,x+w-70,y+11,17,line,gold);
    float py=y+34;
    for(int k=0;k<body_count;++k) txt(a,x+14,py+k*20,19,body[k],paper);
    py+=body_count*20+5;
    if(step&&step->keys) {
        const char *keys=tanuki_localize(step->keys,a->ptbr);
        float span=ui_text_width(&a->renderer,sy(a,15),keys)/fmaxf(.01f,sx(a,1))+18;
        rounded(a,x+14,py,span,24,3,RGBA(.95f,.89f,.79f,.18f));
        rect(a,x+14,py+22,span,2,gold);
        txt(a,x+23,py+4,15,keys,paper);
        py+=33;
    }
    if(count) {
        for(int k=0;k<count;++k) {
            char token[48];
            int n=example[k].n<47?example[k].n:47;
            memcpy(token,example[k].p,(size_t)n);token[n]=0;
            float px=x+14+starts[k]*8.6f,yy=py+rows[k]*20;
            if(k==matches) rounded(a,px-2,yy-1,n*8.6f+4,17,3,RGBA(.99f,.80f,.43f,.35f));
            Color color=k<matches?RGB(.64f,.88f,.68f):k==matches?RGB(1,.85f,.51f):RGB(.72f,.63f,.67f);
            ui_text_mono(&a->renderer,sx(a,px),sy(a,yy),sy(a,11.5f),token,color);
        }
        py+=20*(last_row+1);
        const char *tip=!writing?"Open the workbench with F1.":
                        matches==count&&!different?"The spell is whole.":
                        "Type the highlighted glyph, or press F1 to copy the example.";
        txt(a,x+14,py+1,15,tip,gold);
    }
    rect(a,x+4,y+h-4,w-8,4,RGBA(.91f,.80f,.66f,.28f));
    rect(a,x+4,y+h-4,(w-8)*(t->finished?1.f:(float)t->index/lesson->count),4,gold);
}
static void hud_context_panel(App *a,bool compact,bool allow) {
    if(!allow) return;
    Game *g=&a->game;
    Creature *c=game_nearest_foe(g,16);
    float y=compact?(a->settings.hud_detail==1?151:103):142;
    const char *title=NULL,*hint=NULL;float progress=0;
    if(g->mode!=TRAINING&&c&&(c->gape>0||c->attack>0||c->attack<0||c->recover>0)) {
        if(c->gape>0) {
            title="SEAL NOW";hint="Use Closing Seal while its mouth is open.";progress=1;
        } else if(c->attack>0) {
            title="INCOMING ATTACK";
            switch(c->attack_kind) {
            case ATTACK_FAN: hint="Move out of the projectile fan.";break;
            case ATTACK_RAIN: hint="Leave the three marked pillar circles.";break;
            case ATTACK_ANNULUS: hint="Leave the marked ring before it strikes.";break;
            case ATTACK_NOVA: hint="Leave the marked circle before it strikes.";break;
            case ATTACK_CHARGE: hint="Dodge across its path.";break;
            case ATTACK_LEAP: hint="Leave the landing circle before impact.";break;
            default: hint="Move clear or time your dodge.";break;
            }
            progress=1-clampf(c->attack/fmaxf(.01f,c->attack_duration),0,1);
        } else if(c->attack<0){
            title="STRIKING";hint="Keep clear until the attack ends.";progress=1+c->attack/fmaxf(.001f,rival_species(c->species)?rival_move((AttackKind)c->attack_kind).strike:beast_source_move(c->species).strike);
        } else {
            title="RECOVERING";hint="Strike before the enemy recovers.";progress=1;
        }
    } else if(conquest_near(g,5.2f)>=0){
        title="FORTRESS COUNCIL";hint="Interact to view the territorial claim.";
    } else if(g->pilgrimage.enabled&&!g->pilgrimage.finished) {
        title="CHO'S GUIDE   H / J";hint=journal_context_tip(g);
    } else if(g->mode==STORY) {
        float range=32;
        for(int k=0;k<SHRINE_COUNT;++k) if(!(g->shrine_solved&(1u<<k))) {
            float d=xzdist(g->hero.body.pos,V3(shrine_defs[k].x,0,shrine_defs[k].z));
            if(d<range) {
                range=d;title=shrine_defs[k].title;
                hint=(g->shrine_solved&shrine_defs[k].prerequisite)==shrine_defs[k].prerequisite?
                     "Stuck? H asks Cho.":"Restore another shrine first";
            }
        }
    }
    if(title&&hint) {
        char line[2][160];
        int n=hud_lines(a,hint,16,270,line,2);
        bool local_shrine=compact&&!c&&!g->pilgrimage.enabled;
        const float h=local_shrine?42:34+n*18+(c&&c->attack>0?8:0);
        folio(a,16,y,local_shrine?252:294,h,cream,7);
        txt(a,27,y+5,18,title,brush_ink);
        for(int k=0;k<n;++k) txt(a,27,y+(local_shrine?22:28)+18*k,local_shrine?14:16,line[k],brush_ink);
        if(c&&c->attack>0) {
            rounded(a,27,y+h-9,270,4,2,RGB(.56f,.38f,.36f));
            rounded(a,27,y+h-9,270*progress,4,2,RGB(.85f,.37f,.27f));
        }
    }
}
static void hud_controls_screen(App *a) {
    static const struct {
        const char *title;
        const char *entry[6][2];
    } groups[]={
        {"WALKING",{{"W A S D","Move"},{"SHIFT","Run"},{"SPACE","Jump"},{"ARROWS","Turn the camera"},
                    {"E","Talk / gather"},{"RIGHT MOUSE","Aim camera"}}},
        {"FIGHTING",{{"F / LEFT CLICK","Bite or claw combo"},{"G / U","Coil pulse / belly drum"},
                     {"CTRL","Dodge"},{"X","Eat a rice ball"},{"Z","Tip a pot of ink"},{"Q / RIGHT CLICK","Cast prepared spell"}}},
        {"WRITING A SPELL",{{"K / F1","Grimoire / workbench"},{"TAB","Switch school"},{"ARROWS","Move the cursor"},
                              {"CTRL+Z / Y","Undo, redo"},{"CTRL+T","Test on a copy"},{"CTRL+Q","Cast"}}},
        {"WHILE IT RUNS",{{"BACKSPACE","Rewind the world"},{"ESC","Close the workbench"},
                          {"CTRL+HOME / END","Go to start / end"},{"F1","Fill the practice example"},
                          {"F11 / F12","Skip training step / lesson"},{NULL,NULL}}},
        {"KEPT SPELLS",{{"CTRL+S / K","Inscribe / open archive"},{"CTRL+C / V","Copy / paste spell"},
                         {"1-5","Cast a kept spell"},{"F1-F5","Load into the workbench"},
                         {"SHIFT+F1-F5","Write into a slot"},{"SHIFT+1-6","Pick a recipe"}}},
        {"THE VALLEY",{{"J / I / F8","Journal / bag / civics"},{"M / ENTER","Map / travel"},
                        {"P","Photo mode"},{"H","Ask Cho for a shrine hint"},{"ESC","Pause"},
                        {"F3 / F6 / F7","Creative debug / flight / tools"}}}
    };
    rect(a,0,0,1280,720,RGBA(.02f,.01f,.06f,.9f));
    rounded(a,140,60,1000,600,7,RGBA(.10f,.066f,.14f,.94f));
    rect(a,140,60,1000,3,RGB(.90f,.65f,.29f));
    center_text(a,140,72,1000,44,"CONTROLS",paper);
    center_text(a,140,118,1000,20,"Every key the game uses. ESC pauses at any time.",paper);
    for(int j=0;j<6;++j) {
        float x=180+500*(j%2),y=153+152*(j/2);
        txt(a,x,y,21,groups[j].title,gold);
        book_line(a,x,y+25,x+426,y+25,1,RGBA(.86f,.65f,.36f,.44f));
        for(int k=0;k<6;++k) if(groups[j].entry[k][0]) {
            const char *key=groups[j].entry[k][0],*action=groups[j].entry[k][1];
            if(source_world_controls(a)){
                if(j==0&&k==4)key="ENTER";
                if(j==1&&k==1)key="V / U";
                if(j==1&&k==2)key="C / CTRL";
                if(j==1&&k==3)key="Q / X";
                if(j==1&&k==5)key="1-5 / CTRL+Q";
                if(j==2&&k==0)key="K / E";
                if(j==5&&k==1){key="M / B";action="Map / range";}
                if(j==5&&k==3){key="H / F9";action="Ask Cho / controls";}
            }
            txt(a,x,y+31+k*17,15,key,paper);
            txt(a,x+166,y+31+k*17,15,action,RGB(.78f,.72f,.76f));
        }
    }
    book_button(a,506,618,268,37,"ENTER / ESC","Back",false);
}
static void programmer_card(App *a,float x,float y,float w,float h,const char *heading) {
    painted_sheet(a,x,y,w,h,RGB(.95f,.89f,.73f),8,SKIN_INKWORK,false);
    story_fit(a,x+13,y+9,w-45,heading[0]=='I'?24:17,heading,brush_ink,heading[0]=='I');
    book_rule(a,x+13,y+33,w-26);
    Color stem=RGBA(.33f,.42f,.25f,.62f);
    book_line(a,x+w-23,y+25,x+w-10,y+6,1,stem);
    for(int k=0;k<3;k++) {
        float px=x+w-22+4*k,py=y+23-6*k;
        book_diamond(a,px-3,py-3,3,stem);
        book_diamond(a,px+4,py+1,3,stem);
    }
}
static void programmer_row(App *a,float x,float y,float w,const char *key,const char *value) {
    story_fit(a,x,y,w*.48f,13,key,brush_ink,false);
    float width=fminf(w*.52f,story_width(value,13));
    story_fit(a,x+w-width,y,width,13,value,brush_ink,false);
}
/* Source arena-hud.lisp: combat cards deliberately keep fixed atlas text
   metrics, so the title is not handwriting and status labels are stable. */
static const Color arena_hp={.79f,.26f,.34f,1},arena_ink={.28f,.55f,.83f,1},
    arena_ready={.20f,.55f,.35f,1},arena_warn={.85f,.32f,.23f,1},
    arena_dim={.33f,.23f,.27f,1},arena_gold={.52f,.24f,.14f,1};
static void arena_text(App *a,float x,float y,float scale,const char *label,Color c){
    story_text(a,x,y,scale*8,label,c,false);
}
static void arena_center(App *a,float x,float y,float w,float scale,const char *label,Color c){
    story_center(a,x,y,w,scale*8,label,c,false);
}
static void arena_card(App *a,float x,float y,float w,float h,Color fill,float r){
    /* Source legacy-skin blends paper wash, not flat opaque red panels. */
    painted_sheet(a,x,y,w,h,paint_mix(RGB(.98f,.84f,.65f),paint_mix(cream,fill,.61f),.18f),r,SKIN_COMBAT,false);
}
static void arena_upper(char *out,size_t cap,const char *in,unsigned limit){
    unsigned i=0;while(in[i]&&i+1<cap&&i<limit){out[i]=(char)toupper((unsigned char)in[i]);i++;}out[i]=0;
}
static void arena_dots(App *a,float x,float y,unsigned count,unsigned current,unsigned cleared){
    for(unsigned k=0;k<count;k++){
        book_diamond(a,x+k*19,y,6,brush_ink);
        book_diamond(a,x+k*19,y,4.2f,k+1<=cleared?arena_ready:k+1==current?RGB(.82f,.51f,.21f):cream);
    }
}
static Color arena_glyph_color(TrialHue hue){
    static const Color colors[]={{.48f,.76f,1,1},{1,.49f,.13f,1},{.65f,1,.65f,1},{.87f,.65f,1,1},
        {.83f,1,1,1},{1,.73f,.28f,1},{.24f,.93f,.98f,1}};
    return colors[(unsigned)hue<sizeof colors/sizeof *colors?hue:TRIAL_HUE_MOON];
}
static void arena_shape(App *a,float x,float y,const float (*p)[2],unsigned n){
    for(unsigned k=1;k+1<n;k++)
        ui_solid_triangle(&a->renderer,sx(a,x+p[0][0]),sy(a,y+p[0][1]),
            sx(a,x+p[k][0]),sy(a,y+p[k][1]),sx(a,x+p[k+1][0]),sy(a,y+p[k+1][1]),cream);
}
static void arena_spell_glyph(App *a,float x,float y,TrialHue hue,bool ready){
    Color color=ready?arena_glyph_color(hue):RGB(.48f,.45f,.46f);
    skin_dot(a,x,y,15,brush_ink);skin_dot(a,x,y,12,color);
    static const float bolt[][2]={{0,-9},{-6,1},{-1,1},{-3,9},{7,-2},{1,-2}};
    static const float flame[][2]={{0,-9},{6,-2},{6,4},{2,8},{-4,7},{-7,2},{-4,-3},{-2,0}};
    static const float drop[][2]={{0,-9},{6,0},{6,4},{2,8},{-4,7},{-6,2}};
    static const float leaf[][2]={{-6,5},{-7,0},{-3,-5},{8,-7},{5,2},{1,6}};
    static const float stem[][2]={{-8,8},{-7,6},{3,-3},{4,-2}};
    static const float shield[][2]={{-7,-6},{0,-8},{7,-6},{6,2},{0,8},{-6,2}};
    switch(hue){
    case TRIAL_HUE_STORM:arena_shape(a,x,y,bolt,6);break;
    case TRIAL_HUE_FIRE:arena_shape(a,x,y,flame,8);skin_dot(a,x,y+3,2.8f,color);break;
    case TRIAL_HUE_TIDE:arena_shape(a,x,y,drop,6);skin_dot(a,x-2,y+2,2,color);break;
    case TRIAL_HUE_FROST:
        for(int k=0;k<6;k++){float angle=k*LEAF_TAU/6;float arm[][2]={{2*cosf(angle),2*sinf(angle)},{9*cosf(angle),9*sinf(angle)},{2*cosf(angle+.7f),2*sinf(angle+.7f)}};arena_shape(a,x,y,arm,3);}break;
    case TRIAL_HUE_LEAF:arena_shape(a,x,y,leaf,6);arena_shape(a,x,y,stem,4);break;
    case TRIAL_HUE_GOLD:arena_shape(a,x,y,shield,6);skin_dot(a,x,y-1,2.5f,color);break;
    default:skin_dot(a,x-1,y,7,cream);skin_dot(a,x+3,y-2,6,color);break;
    }
}
static bool arena_project(const App *a,Vec3 p,float *x,float *y){
    const float *v=a->renderer.vp.m;
    float w=v[3]*p.x+v[7]*p.y+v[11]*p.z+v[15];if(w<=.02f)return false;
    float xx=(v[0]*p.x+v[4]*p.y+v[8]*p.z+v[12])/w,yy=(v[1]*p.x+v[5]*p.y+v[9]*p.z+v[13])/w;
    *x=(xx+1)*640;*y=(1-yy)*360;return fabsf(xx)<1.08f&&fabsf(yy)<1.08f;
}
static unsigned arena_foes(App *a,bool compact){
    Game *g=&a->game;unsigned shown=0;
    for(int k=0;k<g->creature_count;k++){
        const Creature *c=&g->creatures[k];
        if(!c->alive||!c->hostile||c->species==REDACTOR||c->species==KAKKO_BODY)continue;
        float d=xzdist(c->body.pos,g->hero.body.pos);
        bool wet=elemental_wet(g,c),ice=elemental_frozen(g,c);
        if(d>=24||(compact&&d>=10&&!wet&&!ice&&!c->shield&&!c->gape&&c->hp>=c->max_hp))continue;
        Vec3 p=c->body.pos;p.y=terrain_height(g->terrain,p.x,p.z)+beast_visual_height(c->species);
        float x,y;if(!arena_project(a,p,&x,&y))continue;
        if(c->gape>0){arena_center(a,x-44,y-6,88,2,"SEAL! (5)",RGB(1,.9f,.4f));shown++;continue;}
        float w=c->species==OPEN_PARENTHESIS?64:44;
        rect(a,x-w/2-2,y-2,w+4,9,c->shield?RGBA(1,.85f,.4f,.95f):RGBA(0,0,0,.7f));
        rect(a,x-w/2,y,w,5,RGB(.15f,.05f,.12f));
        rect(a,x-w/2,y,w*clampf(c->hp/fmaxf(1,c->max_hp),0,1),5,RGB(.85f,.30f,.55f));
        if(ice||wet){
            const ElementalMemory *m=&g->elemental[k];
            float remain=m->initialized&&m->seed==c->seed?fmaxf(0,(ice?m->frozen_until:m->wet_until)-g->time):c->element_time;
            char text[24];if(ice)snprintf(text,sizeof text,"ICE %.1f",remain);else snprintf(text,sizeof text,"WET %d",(int)ceilf(remain));
            float tw=story_width(text,9.6f);rounded(a,x-tw/2-4,y-19,tw+8,15,4,RGBA(.08f,.18f,.24f,.85f));
            arena_text(a,x-tw/2,y-17,1.2f,text,ice?RGB(.83f,1,1):RGB(.24f,.93f,.98f));
        }
        shown++;
    }
    return shown;
}
static const Creature *arena_target(const Game *g){
    if(trial_is_duel(g))return g->creature_count?&g->creatures[0]:NULL;
    const Creature *best=NULL;float distance=1e9f;
    for(int i=0;i<g->creature_count;i++){const Creature *c=&g->creatures[i];if(!c->alive||!c->hostile||c->species==KAKKO_BODY)continue;
        if(c->species==REDACTOR)return c;float d=xzdist(c->body.pos,g->hero.body.pos);if(d<distance){best=c;distance=d;}}
    return best;
}
static void arena_danger(App *a){
    Game *g=&a->game;const Creature *threat=NULL,*gaping=NULL,*guard=NULL,*recovery=NULL;
    float progress=-1,near_gape=13,near_guard=13,near_recover=13;
    for(int i=0;i<g->creature_count;i++){const Creature *c=&g->creatures[i];if(!c->alive||!c->hostile)continue;
        float d=xzdist(c->body.pos,g->hero.body.pos);if(d>=13)continue;
        if(c->attack>0){float p=1-clampf(c->attack/fmaxf(.01f,c->attack_duration),0,1);if(p>progress){progress=p;threat=c;}}
        if(c->gape>0&&d<near_gape){near_gape=d;gaping=c;}
        if(c->shield&&d<near_guard){near_guard=d;guard=c;}
        if((c->rooting>0||c->recover>0)&&d<near_recover){near_recover=d;recovery=c;}
    }
    const char *title=NULL,*hint=NULL;
    if(threat){title="INCOMING ATTACK";
        switch(threat->attack_kind){
        case ATTACK_FAN:case ATTACK_CHARGE:hint="Roll sideways  CTRL";break;
        case ATTACK_RAIN:hint="Leave the marked pillars";break;
        case ATTACK_NOVA:case ATTACK_ANNULUS:case ATTACK_LEAP:hint="Leave the marked circle";break;
        default:hint="Dodge the wind-up  CTRL";break;}}
    else if(gaping){title="MOUTH OPEN";hint="Finish with SEAL";}
    else if(guard){title="SHIELD UP";hint="Drum G or cast STRIKE";}
    else if(recovery){title="OPENING";hint="Strike while it recovers";}
    if(!title)return;
    arena_card(a,954,128,310,threat?61:46,ochre,8);
    arena_text(a,966,134,1.6f,title,threat?arena_warn:arena_ready);
    story_fit(a,966,155,285,11.2f,hint,brush_ink,false);
    if(threat){rounded(a,969,177,279,5,2,arena_dim);rounded(a,969,177,279*progress,5,2,arena_warn);}
}
static void arena_hud(App *a){
    Game *g=&a->game;Hero *h=&g->hero;TrialRun *r=&g->trial;bool duel=trial_is_duel(g);
    char line[160];float max=fmaxf(1,r->health_limit),hp=fmaxf(0,h->hp);
    arena_foes(a,false);
    arena_card(a,16,14,310,104,cream,10);stamp(a,45,42,20,h->species==SERPENT);
    arena_text(a,73,20,2.1f,h->species==SERPENT?"SERPENT":"POKO",brush_ink);
    if(h->ward_until>g->time)snprintf(line,sizeof line,"WARD %ds",(int)ceilf(h->ward_until-g->time));
    else if(h->mirror_until>g->time)snprintf(line,sizeof line,"MIRROR %ds",(int)ceilf(h->mirror_until-g->time));
    else snprintf(line,sizeof line,"%s",hp<=20?"CRITICAL HEALTH":"PLAYER");
    arena_text(a,73,40,1.35f,line,hp<=20?arena_warn:arena_gold);
    arena_text(a,20,64,1.45f,"HP",arena_dim);arena_text(a,20,88,1.45f,"INK",arena_dim);
    snprintf(line,sizeof line,fabsf(hp/10-roundf(hp/10))>.05f?"%.1f / %.0f":"%.0f / %.0f",hp/10,max/10);
    arena_text(a,224,63,1.6f,line,brush_ink);snprintf(line,sizeof line,"%.1f / %.0f",h->ink,h->max_ink);
    arena_text(a,224,87,1.6f,line,brush_ink);
    segments(a,61,68,151,9,(int)(max/10),hp/max,arena_hp);
    segments(a,61,92,151,9,(int)h->max_ink,h->ink/fmaxf(1,h->max_ink),arena_ink);
    arena_card(a,344,14,592,104,ochre,12);
    if(duel){
        arena_center(a,344,21,592,2.4f,"MOON DOJO",brush_ink);
        snprintf(line,sizeof line,"ROUND %d  /  BEST OF THREE",g->wave);arena_center(a,344,49,592,1.6f,line,arena_gold);
        arena_text(a,369,79,1.7f,"YOU",brush_ink);arena_text(a,807,79,1.7f,"RIVAL",brush_ink);
        snprintf(line,sizeof line,"%u  -  %u",r->round_wins,r->round_losses);arena_center(a,344,75,592,2.25f,line,brush_ink);
        arena_dots(a,429,88,2,0,r->round_wins);arena_dots(a,891,88,2,0,r->round_losses);
    }else{
        arena_upper(line,sizeof line,r->kind==TRIAL_SIEGE?"Waves: Ink Siege":trial_name(r->kind),48);
        arena_center(a,344,21,592,2.35f,line,brush_ink);
        unsigned total=trial_total(r->kind),living=0;
        for(int k=0;k<g->creature_count;k++)living+=g->creatures[k].alive&&g->creatures[k].hostile;
        snprintf(line,sizeof line,total?"WAVE %d/%u":"WAVE %d",g->wave,total);arena_text(a,360,49,1.65f,line,arena_gold);
        if(r->phase==TRIAL_READY)snprintf(line,sizeof line,"GET READY");else if(r->phase==TRIAL_REST)snprintf(line,sizeof line,"WAVE CLEARED");else snprintf(line,sizeof line,"%u REMAINING",living);
        arena_center(a,344,49,592,1.65f,line,brush_ink);
        snprintf(line,sizeof line,"%d PTS",r->score);arena_text(a,792,49,1.65f,line,arena_gold);
        float left=trial_time_left(g);
        if(left>=0)snprintf(line,sizeof line,"%d S LEFT",(int)ceilf(left));
        else snprintf(line,sizeof line,"TIME %dm %02ds",(int)r->elapsed/60,(int)r->elapsed%60);
        arena_center(a,344,76,592,2.05f,line,left>=0&&left<15?arena_warn:brush_ink);
        if(total)arena_dots(a,365,88,total,(unsigned)g->wave,r->cleared);
        if(left>=0){rounded(a,786,86,132,8,3,arena_dim);rounded(a,786,86,132*clampf(left/90,0,1),8,3,left<15?arena_warn:arena_ready);}
    }
    const Creature *c=arena_target(g);
    if(c||duel){
        arena_card(a,954,14,310,104,petal,10);
        arena_text(a,969,20,1.35f,duel?"RIVAL":c->species==REDACTOR?"BOSS":"NEAREST ENEMY",arena_gold);
        arena_upper(line,sizeof line,c?(beast_spec(c->species)?beast_spec(c->species)->name:"Wild hunter"):trial_name(r->kind),23);
        arena_text(a,969,39,1.9f,line,brush_ink);
        const char *state=!c?"WAITING":!c->alive?"FALLEN":c->gape>0?"SEAL NOW":c->attack>0?"WIND-UP":
            c->shield?"SHIELDED":elemental_frozen(g,c)?"FROZEN":c->rooting>0?"STUNNED":
            elemental_wet(g,c)?"SOAKED":elemental_burning(g,c)?"BURNING":elemental_marked(g,c)?"MARKED":c->recover>0?"RECOVERING":"ACTIVE";
        arena_text(a,969,63,1.45f,state,(!strcmp(state,"WIND-UP")||!strcmp(state,"SHIELDED"))?arena_warn:arena_gold);
        if(c){float units=c->species>=IMP&&c->species<=AMPERSAND?4:1;
            snprintf(line,sizeof line,"%.0f / %.0f",fmaxf(0,c->hp)/units,c->max_hp/units);}
        else snprintf(line,sizeof line,"--");
        arena_text(a,1159,63,1.45f,line,brush_ink);
        rounded(a,969,91,279,10,3,arena_dim);if(c)rounded(a,969,91,279*clampf(c->hp/fmaxf(1,c->max_hp),0,1),10,3,arena_hp);
    }
    hud_toast(a,false);
    if(a->settings.hud_detail!=2)arena_danger(a);
    if(a->settings.meter){snprintf(line,sizeof line,"%.0f FPS",a->fps);arena_text(a,1080,194,1.4f,line,cream);}
    if(a->settings.hud_detail==2)return;
    if(!duel){
        arena_card(a,16,609,198,66,cream,8);
        snprintf(line,sizeof line,"X  Rice  x%d",h->rice);arena_text(a,26,618,1.5f,line,h->rice&&hp<max?brush_ink:arena_dim);
        snprintf(line,sizeof line,"Z  Ink   x%d",h->pots);arena_text(a,26,645,1.5f,line,h->pots&&h->ink<h->max_ink?brush_ink:arena_dim);rect(a,26,639,178,1.4f,arena_dim);
    }
    for(int k=0;k<5;k++){
        float x=232+k*165;School school;const char *src=hud_slot_source(a,k,&school);
        TrialSpellInfo info={0};bool stock=trial_stock_info(g,school,src,&info),has=src&&*src;
        const char *state=!has?"UNWRITTEN":!trial_can_act(g)?"WAIT":a->cast_pending||a->cast_recovery>0?"RECOVER":stock&&h->ink<info.ink?"LOW INK":stock&&!trial_spell_target(g,info.target)?"NO TARGET":stock?"READY":"CUSTOM";
        unsigned fields=0;for(int i=0;i<MAX_FIELDS;i++)fields+=g->fields[i].active;
        if(stock&&school==LOOM&&fields>=MAX_FIELDS&&!strcmp(state,"READY"))state="LIMIT";
        bool ready=!strcmp(state,"READY")||!strcmp(state,"CUSTOM");
        TrialHue hue=stock?info.hue:TRIAL_HUE_MOON;
        Color wash=!ready?cream:hue==TRIAL_HUE_FIRE?petal:hue==TRIAL_HUE_LEAF?moss:hue==TRIAL_HUE_STORM||hue==TRIAL_HUE_TIDE||hue==TRIAL_HUE_FROST?frost:ochre;
        arena_card(a,x,609,157,66,wash,8);arena_spell_glyph(a,x+22,630,hue,ready);
        char label[32]="Empty";if(has){if(stock)snprintf(label,sizeof label,"%s",info.name);
            else if(school==LOOM)snprintf(label,sizeof label,"Weave");
            else if(sscanf(src,"inscribe %31s",label)!=1&&sscanf(src,"seal %31s",label)!=1)snprintf(label,sizeof label,"Mandala");}
        snprintf(line,sizeof line,"%d",k+1);arena_text(a,x+9,654,1.45f,line,arena_gold);
        story_fit(a,x+42,617,108,12.8f,label,brush_ink,false);
        if(stock)snprintf(line,sizeof line,"%d ink / %.8s",info.ink,info.role);else snprintf(line,sizeof line,"%s",has?"Program":"Unwritten");
        story_fit(a,x+42,635,108,10,line,arena_dim,false);
        arena_text(a,x+42,655,1.3f,state,ready?arena_ready:!strcmp(state,"LOW INK")?arena_warn:arena_dim);
    }
    arena_card(a,1061,609,203,66,cream,8);
    arena_text(a,1074,618,1.55f,"E Draw | K Book",brush_ink);rect(a,1074,639,176,1.4f,arena_dim);
    arena_text(a,1074,645,1.55f,"Esc  Pause",brush_ink);
    arena_card(a,232,682,817,23,cream,5);
    arena_center(a,232,686,817,1.4f,"WASD Move  |  F Claws  |  Ctrl Dodge  |  G Drum  |  1-5 Cast",arena_dim);
}
/* Mobile controls share their hit targets with Leaf-mobile/touch.c. No desktop
   keyboard bar, small touch regions, or per-frame texture uploads. */
static TouchTarget mobile_target(App *a,TouchAction action){
    return touch_target(action,a->renderer.width,a->renderer.height);
}
static void mobile_stroke(App *a,float x,float y,float dx,float dy,float w,Color c){
    float len=hypotf(dx,dy),k=touch_aspect(a->renderer.width,a->renderer.height);
    if(len<.01f)return;
    float px=-dy*w*.5f/len,py=dx*w*.5f/len;
    float ax=x+px*k,ay=y+py,bx=x-px*k,by=y-py,cx=x+(dx+px)*k,cy=y+dy+py,ex=x+(dx-px)*k,ey=y+dy-py;
    ui_solid_triangle(&a->renderer,sx(a,ax),sy(a,ay),sx(a,bx),sy(a,by),sx(a,cx),sy(a,cy),c);
    ui_solid_triangle(&a->renderer,sx(a,bx),sy(a,by),sx(a,cx),sy(a,cy),sx(a,ex),sy(a,ey),c);
}
static void mobile_icon(App *a,TouchAction action,float x,float y){
    float k=touch_aspect(a->renderer.width,a->renderer.height);Color c=cream;
#define ST(X,Y,DX,DY) mobile_stroke(a,x+(X)*k,y+(Y),DX,DY,2.8f,c)
#define CHIP(X,Y,W,H,R) rounded(a,x+(X)*k,y+(Y),W*k,H,R,c)
    switch(action){
    case TOUCH_ATTACK: for(int i=-1;i<=1;i++){ST(i*7-5,9,10,-18);}break;
    case TOUCH_CAST: ST(-12,0,24,0);ST(0,-12,0,24);ST(-7,-7,14,14);ST(7,-7,-14,14);break;
    case TOUCH_DODGE: for(int i=0;i<2;i++){ST(-12+i*10,-8,8,8);ST(-4+i*10,0,-8,8);}break;
    case TOUCH_JUMP: ST(0,10,0,-22);ST(-9,-3,9,-9);ST(0,-12,9,9);break;
    case TOUCH_DRUM: CHIP(-12,-8,24,7,3);ST(-10,-2,2,11);ST(10,-2,-2,11);CHIP(-8,8,16,4,2);break;
    case TOUCH_INTERACT: for(int i=-1;i<=1;i++)CHIP(i*9-2.5f,-2.5f,5,5,2.5f);break;
    case TOUCH_INVENTORY: CHIP(-11,-7,22,18,3);ST(-5,-8,0,-5);ST(-5,-13,10,0);ST(5,-13,0,5);break;
    case TOUCH_JOURNAL: ST(-10,-10,20,0);ST(-10,-10,0,22);ST(-10,12,20,0);ST(10,-10,0,22);ST(-5,-4,10,0);ST(-5,2,10,0);break;
    case TOUCH_BOOK: ST(0,-7,0,19);ST(-12,-12,12,5);ST(0,-7,12,-5);ST(-12,-12,0,19);ST(12,-12,0,19);ST(-12,7,12,5);ST(0,12,12,-5);break;
    case TOUCH_DRAW: ST(-9,10,19,-19);ST(5,-10,5,5);ST(-10,10,8,0);break;
    case TOUCH_PAUSE: CHIP(-8,-10,5,20,2);CHIP(3,-10,5,20,2);break;
    case TOUCH_RICE: case TOUCH_INK: ST(-10,0,20,0);ST(0,-10,0,20);break;
    default: story_center(a,x-15*k,y-12,30*k,23,"?",c,true);break;
    }
#undef CHIP
#undef ST
}
static void mobile_control(App *a,TouchAction action,const char *icon,const char *label,Color accent,bool enabled){
    TouchTarget t=mobile_target(a,action);
    bool held=(a->mobile_input.touch_buttons&(1u<<action))!=0;
    float r=t.round?t.h*.5f:13;
    rounded(a,t.x,t.y+3,t.w,t.h,r,RGBA(.06f,.035f,.09f,.45f));
    rounded(a,t.x,t.y,t.w,t.h,r,held?cream:RGBA(accent.r,accent.g,accent.b,enabled?.90f:.48f));
    float pad=held?5:3,k=touch_aspect(a->renderer.width,a->renderer.height);
    rounded(a,t.x+pad*k,t.y+pad,t.w-2*pad*k,t.h-2*pad,r-pad,
            held?RGBA(.35f,.23f,.30f,.88f):RGBA(.10f,.08f,.17f,enabled?.80f:.55f));
    if(icon&&*icon){
        if(action>=TOUCH_SLOT1&&action<=TOUCH_SLOT5)story_center(a,t.x+4*k,t.y+t.h*.13f,t.w-8*k,22,icon,cream,true);
        else mobile_icon(a,action,t.x+t.w*.5f,t.y+t.h*.33f);
    }
    story_center(a,t.x+4*k,t.y+t.h*(icon&&*icon?.61f:.36f),t.w-8*k,t.round?16:14,label,enabled?cream:RGBA(.96f,.86f,.71f,.60f),false);
}
static void mobile_hud(App *a){
    Game *g=&a->game;Hero *h=&g->hero;char b[128];
    float k=touch_aspect(a->renderer.width,a->renderer.height);
    const Color hp=RGB(.92f,.31f,.39f),inkc=RGB(.36f,.68f,.94f),edge=RGB(.85f,.73f,.54f);
    rounded(a,16,14,276,86,16,RGBA(.13f,.08f,.17f,.80f));
    stamp(a,40,40,18,h->species==SERPENT);
    snprintf(b,sizeof b,"%s  R%d",h->species==SERPENT?"Serpent":"Poko",h->rank);
    story_fit(a,68,24,210,18,b,cream,true);
    int health,cap;hud_health(g,&health,&cap);
    float maxhp=trial_active(g)?fmaxf(1,g->trial.health_limit):100;
    rounded(a,68,49,153,11,5,RGBA(.99f,.8f,.8f,.20f));
    rounded(a,68,49,153*clampf(h->hp/maxhp,0,1),11,5,hp);
    if(trial_active(g))snprintf(b,sizeof b,"%.0f/%.0f",h->hp,maxhp);
    else snprintf(b,sizeof b,"%d/%d",health,cap);
    story_fit(a,228,47,56,13,b,cream,false);
    rounded(a,68,73,153,9,4,RGBA(.70f,.85f,1,.20f));
    rounded(a,68,73,153*clampf(h->ink/fmaxf(1,h->max_ink),0,1),9,4,inkc);
    snprintf(b,sizeof b,"%.0f/%.0f",h->ink,h->max_ink);
    story_fit(a,228,68,56,13,b,cream,false);
    if(journal_current_objective(g)>=0){
        char objective[160];journal_objective_label(g,objective,sizeof objective);
        rounded(a,307,14,666,44,10,RGBA(.13f,.08f,.17f,.78f));
        story_center(a,316,18,648,16,objective,cream,true);
        story_center(a,316,38,648,12,journal_context_tip(g),cream,false);
    }
    TouchTarget mt=mobile_target(a,TOUCH_MAP);
    rounded(a,mt.x,mt.y,mt.w,mt.h,14,RGBA(.13f,.08f,.17f,.78f));
    story_center(a,mt.x+8,mt.y+6,mt.w-16,15,valley_regions[g->exploration.current].name,cream,true);
    int day,hour,min;hud_life_clock(g->time,&day,&hour,&min);
    snprintf(b,sizeof b,"%s D%d  %02d:%02d",season_name(season_at(g->time)),day,hour,min);
    story_center(a,mt.x+8,mt.y+27,mt.w-16,12,b,cream,false);
    if(a->settings.minimap)map(a,mt.x+mt.w*.5f-65*k,mt.y+44,130*k,130,false);
    story_center(a,mt.x+6,mt.y+174,mt.w-12,13,"World map",cream,false);
    mobile_control(a,TOUCH_INVENTORY,"[]","Satchel",edge,true);
    mobile_control(a,TOUCH_JOURNAL,"=","Journal",edge,true);
    mobile_control(a,TOUCH_BOOK,"<>","Grimoire",edge,true);
    mobile_control(a,TOUCH_DRAW,"+","Draw",edge,true);
    mobile_control(a,TOUCH_HINT,"?","Guide",edge,true);
    mobile_control(a,TOUCH_PAUSE,"II","Pause",edge,true);
    snprintf(b,sizeof b,"Rice %d",h->rice);
    mobile_control(a,TOUCH_RICE,"+",b,RGB(.50f,.78f,.49f),true);
    snprintf(b,sizeof b,"Ink %d",h->pots);
    mobile_control(a,TOUCH_INK,"+",b,inkc,true);
    float jx=a->mobile_input.touch_stick?a->mobile_input.touch_origin_x:155*k;
    float jy=a->mobile_input.touch_stick?a->mobile_input.touch_origin_y:552;
    bool running=a->mobile_input.down[KEY_SHIFT];
    rounded(a,jx-72*k,jy-72,144*k,144,72,RGBA(.10f,.07f,.15f,.48f));
    rounded(a,jx-69*k,jy-69,138*k,138,69,running?RGBA(.95f,.75f,.37f,.72f):RGBA(.98f,.89f,.75f,.44f));
    rounded(a,jx-65*k,jy-65,130*k,130,65,RGBA(.12f,.08f,.17f,.61f));
    float nx=jx+a->mobile_input.touch_x*46*k,ny=jy-a->mobile_input.touch_y*46;
    rounded(a,nx-25*k,ny-25,50*k,50,25,RGBA(.99f,.89f,.70f,.91f));
    rounded(a,nx-17*k,ny-17,34*k,34,17,RGBA(.44f,.29f,.34f,.75f));
    story_center(a,jx-70*k,jy+81,140*k,14,running?"Sprint":"Move",cream,false);
    const char *interact=conquest_near(g,5.2f)>=0?"Fortress council":room_door_hint(g);
    if(!interact)interact=game_room_stairs_hint(g);
    BuildingKind role;if(!interact&&room_service_at(g,&role))interact=room_service_hint(role);
    if(!interact)interact=dungeon_prompt(g);
    if(!interact&&gear_near_forage(g)>=0)interact="Gather";
    if(!interact)interact=resources_hint(g);
    if(!interact&&named_folk_near(g)>=0)interact="Talk";
    mobile_control(a,TOUCH_INTERACT,"...",g->mode==TRAINING&&a->training.finished?"Next":"Interact",edge,true);
    if(interact)story_center(a,854,362,330,16,interact,cream,false);
    mobile_control(a,TOUCH_ATTACK,"///",trial_finished(g)?"Retry":"Claw",RGB(.90f,.51f,.46f),true);
    mobile_control(a,TOUCH_CAST,"*","Cast",inkc,!a->cast_pending&&a->cast_recovery<=0);
    mobile_control(a,TOUCH_DODGE,">>","Dodge",edge,true);
    mobile_control(a,TOUCH_JUMP,"^","Jump",edge,true);
    mobile_control(a,TOUCH_DRUM,"o","Drum",RGB(.92f,.65f,.33f),true);
    if(trial_active(g))arena_foes(a,true);
    for(int n=0;n<5;n++){
        TouchAction action=(TouchAction)(TOUCH_SLOT1+n);
        School school;const char *src=hud_slot_source(a,n,&school);
        bool has=src&&*src;char label[32];hud_spell_label(g,n,label);
        snprintf(b,sizeof b,"%d",n+1);
        mobile_control(a,action,b,has?label:"Empty",school==LOOM?petal:frost,has&&!a->cast_pending&&a->cast_recovery<=0);
    }
    if(a->debug||a->settings.hud_detail==1){
        snprintf(b,sizeof b,"%.0f FPS  SIM %.0f  BUILD %.0f  GPU %.0f  SWAP %.0f",a->fps,a->frame_sim_ms,a->frame_build_ms,a->renderer.gpu_time_ms,a->frame_swap_ms);
        rounded(a,308,86,652,28,8,RGBA(.08f,.06f,.14f,.77f));
        story_center(a,312,91,644,14,b,cream,false);
    }
    if(g->mode==TRAINING)hud_coach_panel(a,false);
    hud_toast(a,false);
}
static void hud(App *a) {
    if(a->mobile){mobile_hud(a);return;}
    Game *g = &a->game;
    Hero *h = &g->hero;
    char b[160];
    float max_hp=trial_active(g)?fmaxf(1,g->trial.health_limit):100;
    int layout = hud_layout(a), detail = a->settings.hud_detail;
    if(trial_active(g)&&layout==2&&!a->debug){arena_hud(a);return;}
    if(trial_active(g))arena_foes(a,layout==1);
    bool compact = layout == 1, full = detail == 1;
    Color hp_color=RGB(.59f,.19f,.25f),ink_color=RGB(.28f,.50f,.77f);
    Color wash=g->exploration.current==REGION_STEPPE?ochre:g->exploration.current==REGION_TUNDRA?frost:g->exploration.current==REGION_FEN?moss:petal;
    SkinMaterial skin=compact?SKIN_CHARM:layout==3?SKIN_INKWORK:SKIN_COMBAT;
    Color card=paint_mix(compact||layout==3?RGB(.93f,.91f,.74f):RGB(.98f,.84f,.65f),paint_mix(cream,wash,.28f),compact||layout==3?.32f:.18f);
    painted_sheet(a,16,14,compact?(full?322:252):310,compact?(full?129:78):104,card,10,skin,false);
    stamp(a, 42, 43, 20, h->species == SERPENT);
    snprintf(b, sizeof b, compact ? "%s R%d" : "%s", h->species == TANUKI ? (compact?"Poko":"POKO") : (compact?"Serpent":"SERPENT"),
             h->rank);
    story_text(a,70,20,compact?16:19,b,brush_ink,false);
    if (compact) {
        if(hud_living_world(g,a->classic_visual_reference)||g->mode==SANDBOX||a->classic_visual_reference){int hp,cap;hud_health(g,&hp,&cap);snprintf(b,sizeof b,"%d/%d",hp,cap);}
        else snprintf(b, sizeof b, "%.0f/%.0f", h->hp,max_hp);
        story_fit(a,183,24,76,14,b,brush_ink,false);
        rounded(a,92,43,158,9,4.5f,brush_ink);
        rounded(a,92,43,158*clampf(h->hp/max_hp,0,1),9,4.5f,hp_color);
        rounded(a,92,65,103,8,4,brush_ink);
        rounded(a,92,65,103*clampf(h->ink/fmaxf(1,h->max_ink),0,1),8,4,ink_color);
        skin_dot(a,74.2f,46,3.5f,hp_color);skin_dot(a,79.8f,46,3.5f,hp_color);
        ui_solid_triangle(&a->renderer,sx(a,70.9f),sy(a,46),sx(a,83.1f),sy(a,46),sx(a,77),sy(a,54.6f),hp_color);
        skin_dot(a,77,71,4.3f,ink_color);
        ui_solid_triangle(&a->renderer,sx(a,77),sy(a,61.6f),sx(a,81.3f),sy(a,70),sx(a,72.7f),sy(a,70),ink_color);
        snprintf(b, sizeof b, g->mode == SANDBOX && g->creative.infinite_ink ? "INF" : "%.0f/%.0f",
                 floorf(h->ink), h->max_ink);
        story_fit(a,202,61,54,13,b,brush_ink,false);
        if (full) {
            snprintf(b,sizeof b,"%d mon   Praise %u",h->coins,g->deeds.praise);
            story_text(a,27,91,13,b,brush_ink,false);
            snprintf(b,sizeof b,"Fragments %d   Seed %08u",landmarks_lore_count(g),g->seed);
            story_fit(a,27,111,295,13,b,brush_ink,false);
        }
    } else {
        const char *subtitle=h->ward_until>g->time?"WARD":h->mirror_until>g->time?"MIRROR":h->hp<=20?"CRITICAL HEALTH":"PLAYER";
        story_text(a,73,43,13,subtitle,h->hp<=20?red:brush_ink,false);
        story_text(a,20,64,13,"HP",brush_ink,false);
        story_text(a,20,88,13,"INK",brush_ink,false);
        bool dojo=trial_active(g);
        segments(a, 61, 68, 151, 9, dojo?(int)(max_hp/10):12, h->hp / max_hp, hp_color);
        segments(a, 61, 92, 151, 9, dojo?(int)h->max_ink:12, h->ink / fmaxf(1, h->max_ink), ink_color);
        snprintf(b, sizeof b, dojo?"%.1f / %.0f":"%.0f / %.0f", dojo?fmaxf(0,h->hp)/10:h->hp,dojo?max_hp/10:max_hp);
        txt(a, 224, 63, 17, b, brush_ink);
        snprintf(b, sizeof b,
                 g->mode == SANDBOX && g->creative.infinite_ink ? "INF" : dojo?"%.1f / %.0f":"%.0f / %.0f", h->ink,
                 h->max_ink);
        txt(a, 224, 87, 15, b, brush_ink);
    }
    renderer_ui_checkpoint(&a->renderer,2);
    if(compact) {
        bool map_on=a->settings.minimap;
        painted_sheet(a,COMPACT_MAP_X,COMPACT_MAP_Y,COMPACT_MAP_W,map_on?COMPACT_MAP_H:53,card,9,skin,false);
        story_fit(a,1048,22,170,15,valley_regions[g->exploration.current].name,brush_ink,false);
        if(hud_living_world(g,a->classic_visual_reference)||g->mode==SANDBOX){
            int day,hour,min;hud_life_clock(g->time,&day,&hour,&min);
            snprintf(b,sizeof b,"%s D%d | %02d:%02d",tanuki_localize(season_name(season_at(g->time)),a->ptbr),day,hour,min);
        }else snprintf(b,sizeof b,"%s D%d | %s",tanuki_localize(season_name(season_at(g->time)),a->ptbr),season_day(g->time),tanuki_localize(moon_name(g->time),a->ptbr));
        story_fit(a,1048,40,175,12,b,brush_ink,false);
        if(map_on) {
            map(a,1080,55,140,140,false);
            snprintf(b,sizeof b,"B  %dm",(int[]){36,60,96}[a->settings.minimap_range]);
            txt(a,1048,204,14,b,brush_ink);
            txt(a,1130,204,14,"M Map",brush_ink);
            Vec3 target;
            if(hud_has_goal(g,&target))snprintf(b,sizeof b,"Goal %.0fm",xzdist(h->body.pos,target));
            else snprintf(b,sizeof b,"No goal");
            story_fit(a,1180,204,72,12,b,brush_ink,false);
        }
        int town=g->mode==STORY||g->mode==SANDBOX?game_nearest_town(h->body.pos,30):-1;
        if(town>=0) {
            float yy=map_on?230:75;
            folio(a,1036,yy,228,40,cream,7);
            txt(a,1048,yy+4,16,town_defs[town].name,brush_ink);
            snprintf(b,sizeof b,"%s  %+d",tanuki_localize("Trust",a->ptbr),g->towns[town].trust);
            txt(a,1048,yy+21,15,b,g->towns[town].trust<0?red:teal);
        }
        book_button(a,1225,21,35,30,"II","",false);
    }
    renderer_ui_checkpoint(&a->renderer,5);
    const char *room_hint=room_door_hint(g);
    if(!room_hint)room_hint=game_room_stairs_hint(g);
    BuildingKind room_role;
    if(!room_hint&&room_service_at(g,&room_role))room_hint=room_service_hint(room_role);
    const char *interaction=room_hint?(strncmp(room_hint,"E ",2)==0?room_hint+2:room_hint):dungeon_prompt(g);
    if (!interaction && witness_bell_near(g, &g->pilgrimage))
        interaction = "Listen to the bell";
    if(!interaction)interaction=resources_hint(g);
    if(!interaction)interaction=refugee_hint(g,refugee_near(g,4.2f));
    if(!interaction)interaction=caravan_hint(g,caravan_near(g,4.2f));
    if(!interaction&&chronicle_near(g,3.6f)>=0)interaction="Read town history";
    if (!interaction && named_folk_near(g) >= 0)
        interaction = "Talk to traveler";
    if (interaction) {
        folio(a, 455, 550, 370, 42, cream, 8);
        snprintf(b,sizeof b,"%s / %s",source_world_controls(a)?"Enter":"E",interaction);
        center_text(a, 455, 557, 370, 21, b, brush_ink);
    }
    hud_toast(a,false);
    if(layout!=3&&!a->debug) hud_context_panel(a,compact,detail!=2);
    if (trial_is_duel(g)) {
        folio(a,344,14,592,104,RGB(.98f,.85f,.68f),12);
        story_center(a,344,20,592,28,"MOON DOJO",brush_ink,true);
        snprintf(b,sizeof b,"ROUND %d  /  BEST OF THREE",g->wave);
        center_text(a,344,49,592,19,b,brush_ink);
        story_text(a,369,79,17,"YOU",brush_ink,false);story_text(a,807,79,17,"RIVAL",brush_ink,false);
        snprintf(b,sizeof b,"%u  -  %u",g->trial.round_wins,g->trial.round_losses);
        center_text(a,344,75,592,25,b,brush_ink);
        for(int k=0;k<2;k++){
            book_diamond(a,430+19*k,88,7,brush_ink);book_diamond(a,430+19*k,88,4.5f,k<g->trial.round_wins?moss:cream);
            book_diamond(a,891+19*k,88,7,brush_ink);book_diamond(a,891+19*k,88,4.5f,k<g->trial.round_losses?vermilion:cream);
        }
    } else if (trial_active(g)) {
        folio(a,344,14,592,104,RGB(.98f,.85f,.68f),12);
        story_center(a,344,20,592,27,trial_name(g->trial.kind),brush_ink,true);
        unsigned total=trial_total(g->trial.kind),living=0;
        for(int k=0;k<g->creature_count;k++)living+=g->creatures[k].alive&&g->creatures[k].hostile;
        snprintf(b,sizeof b,total?"WAVE %d/%u":"WAVE %d",g->wave,total);
        story_text(a,360,49,17,b,brush_ink,false);
        if(g->trial.phase==TRIAL_READY)snprintf(b,sizeof b,"GET READY");
        else if(g->trial.phase==TRIAL_REST)snprintf(b,sizeof b,"WAVE CLEARED");
        else snprintf(b,sizeof b,"%u REMAINING",living);
        center_text(a,344,49,592,19,b,brush_ink);
        snprintf(b,sizeof b,"%d PTS",g->trial.score);story_fit(a,792,49,126,17,b,brush_ink,false);
        float left=trial_time_left(g);
        if(left>=0)snprintf(b,sizeof b,"%d S LEFT",(int)ceilf(left));
        else snprintf(b,sizeof b,"TIME %d:%02d",(int)g->trial.elapsed/60,(int)g->trial.elapsed%60);
        center_text(a,344,76,592,23,b,left>=0&&left<15?red:brush_ink);
        for(unsigned k=0;k<total;k++){
            book_diamond(a,365+19*k,88,6,brush_ink);book_diamond(a,365+19*k,88,4.2f,k<g->trial.cleared?moss:k+1==(unsigned)g->wave?ochre:cream);
        }
        if(left>=0){rounded(a,786,86,132,8,3,brush_ink);rounded(a,786,86,132*clampf(left/90,0,1),8,3,left<15?red:moss);}
    } else if (g->pilgrimage.enabled) {
        folio(a,430,16,420,42,cream,8);
        book_diamond(a,451,35,5,gold);
        journal_objective_label(g,b,sizeof b);
        story_fit(a,466,25,370,18,b,brush_ink,false);
        if(detail==2&&!g->pilgrimage.finished) {
            folio(a,430,60,420,28,cream,6);
            center_text(a,438,65,404,15,journal_context_tip(g),brush_ink);
        }
    } else if (g->mode == TRAINING) {
        hud_coach_panel(a,false);
    } else if(g->mode==SANDBOX||!compact) {
        float height=layout==3?56:104;
        painted_sheet(a,344,14,592,height,card,10,skin,false);
        story_center(a,344,20,592,19,g->mode==SANDBOX?"CREATIVE SANDBOX":valley_regions[g->exploration.current].name,brush_ink,false);
        story_center(a,344,49,592,13,g->mode==SANDBOX?"F3 Debug | F6 Flight | F7 Tools":"Explore the living world",brush_ink,false);
        if(layout!=3) {
            snprintf(b,sizeof b,"%s D%d | %s",season_name(season_at(g->time)),season_day(g->time),moon_name(g->time));
            story_center(a,344,79,592,13,b,brush_ink,false);
        }
    }
    Creature *c = game_nearest_foe(g, 30);
    if(trial_is_duel(g)&&g->creature_count)c=&g->creatures[0];
    if (trial_is_duel(g)&&!c&&!compact){
        folio(a,954,14,310,104,RGB(.98f,.85f,.68f),10);
        story_text(a,969,20,16,"RIVAL",brush_ink,false);
        story_text(a,969,40,22,trial_name(g->trial.kind),brush_ink,false);
        story_text(a,969,65,14,"WAITING",brush_ink,false);
    }
    if (c && !compact) {
        folio(a, 954, 14, 310, 104, trial_is_duel(g)?RGB(.98f,.85f,.68f):petal, 10);
        txt(a, 969, 20, 16, trial_is_duel(g)?"RIVAL":c->species == REDACTOR ? "BOSS" : "NEAREST ENEMY", brush_ink);
        txt(a, 969, 40, 22, beast_spec(c->species) ? beast_spec(c->species)->name : "Wild hunter",
            brush_ink);
        const char *state = !c->alive?"FALLEN":c->rooting>0?"STUNNED":c->gape > 0      ? "SEAL NOW"
                            : c->shield      ? "SHIELDED"
                            : c->attack > 0  ? "WIND-UP"
                            : c->attack<0 ? "STRIKING"
                            : c->signature>0 ? "MARKED"
                            : c->recover > 0 ? "RECOVERING"
                                             : "ACTIVE";
        txt(a, 969, 65, 15, state, brush_ink);
        snprintf(b, sizeof b, "%.0f/%.0f", fmaxf(0,c->hp)/(trial_active(g)&&c->species>=IMP&&c->species<=AMPERSAND?4:1), c->max_hp/(trial_active(g)&&c->species>=IMP&&c->species<=AMPERSAND?4:1));
        txt(a, 1150, 65, 15, b, brush_ink);
        rounded(a, 969, 91, 279, 10, 3, brush_ink);
        rounded(a, 969, 91, 279 * clampf(c->hp / fmaxf(1, c->max_hp), 0, 1), 10, 3, hp_color);
    }
    renderer_ui_checkpoint(&a->renderer,6);
    if (layout == 3 || a->debug) {
        const int draft_len=(int)strlen(a->source);
        programmer_card(a,16,130,310,draft_len?201:172,"INKWORK");
        snprintf(b,sizeof b,"VM: %s / %s",a->editor_school==LOOM?"loom":"asl",a->cast_pending?"casting":"explore");
        story_fit(a,29,165,284,13,b,vermilion,false);
        book_rule(a,29,187,284);
        snprintf(b,sizeof b,"%.1f",h->ink);programmer_row(a,29,196,284,"Ink",b);
        snprintf(b,sizeof b,"%.2fs",g->time);programmer_row(a,29,215,284,"Clock",b);
        snprintf(b,sizeof b,"%d",h->rank);programmer_row(a,29,234,284,"Rank",b);
        snprintf(b,sizeof b,"%.2fs",a->cast_recovery);programmer_row(a,29,253,284,"Recovery",b);
        const char *cursor=a->source;int tokens=0;
        while(coach_token(&cursor).n) ++tokens;
        snprintf(b,sizeof b,"Editor tokens: %d",tokens);story_text(a,29,275,13,b,brush_ink,false);
        if(draft_len) {
            char line[32];snprintf(line,sizeof line,"%.29s",a->source);syntax_line(a,29,294,line,true);
        }
        float yy=c&&!compact?144:130;
        programmer_card(a,966,yy,298,172,"FIELD READINGS");
        snprintf(b,sizeof b,"%.1f / %.1f / %.1f",h->body.pos.x,h->body.pos.y,h->body.pos.z);
        programmer_row(a,980,yy+43,270,"XYZ",b);
        snprintf(b,sizeof b,"%d / %d",g->creature_count,g->object_count);
        programmer_row(a,980,yy+63,270,"Entities/bodies",b);
        snprintf(b,sizeof b,"%.0f hPa",g->pressure);programmer_row(a,980,yy+83,270,"Pressure",b);
        snprintf(b,sizeof b,"%.0f%%",g->humidity*100);programmer_row(a,980,yy+103,270,"Humidity",b);
        snprintf(b,sizeof b,"%.0fC / %.1f",g->temperature,g->wind);programmer_row(a,980,yy+123,270,"Temp/wind",b);
        snprintf(b,sizeof b,"%d / %d",a->renderer.draws,a->renderer.triangles);programmer_row(a,980,yy+143,270,"Draws/tris",b);
    } else if (a->settings.meter) {
        if(a->mobile){
            snprintf(b,sizeof b,"%.0f FPS | SIM %.0f | BUILD %.0f | SUB %.0f | GPU %.0f | SWAP %.0f | RES %u%% | C",
                a->fps,a->frame_sim_ms,a->frame_build_ms,a->frame_submit_ms,a->renderer.gpu_time_ms,a->frame_swap_ms,(unsigned)(100.f*(a->renderer.mobile_scaled?(float)a->renderer.mobile_width/a->renderer.width:1.f)+.5f));
            rounded(a,220,4,780,24,3,RGBA(.10f,.08f,.14f,.82f));txt(a,229,6,15,b,cream);
            snprintf(b,sizeof b,"TRI %dK | DRAW %d | STREAM %.1f MB | LOD -%zuK | SHADOW %s | CH %u/%u T%u +%u",
                a->renderer.triangles/1000,a->renderer.draws,a->renderer.scene_upload_bytes/1000000.f,
                a->renderer.lod_triangles_saved/1000,a->renderer.shadow_triangles?"UPDATE":"CACHE",a->active_flora_chunks,a->loaded_flora_chunks,a->active_terrain_chunks,a->chunk_uploads+a->terrain_uploads);
            rounded(a,220,29,780,23,3,RGBA(.10f,.08f,.14f,.82f));txt(a,229,31,14,b,cream);
            snprintf(b,sizeof b,"GPU: %.29s | WORLD %uK/%uK | CULL %u | P%u %s THERM %d",a->renderer.gpu_name,a->renderer.scenery_triangles/1000,a->renderer.scenery_budget/1000,a->renderer.scenery_culled,a->renderer.mobile_pressure,a->renderer.mobile_fast_active?"ECO":(a->renderer.mobile_shader_probe_done?"FULL":"AUTO"),a->renderer.thermal_status);rounded(a,220,53,780,19,3,RGBA(.10f,.08f,.14f,.75f));txt(a,229,54,12,b,cream);
            snprintf(b,sizeof b,"GPU PASS ms | SH %.0f | SOLID %.0f | FX %.0f | UI %.0f | TH %.2f",a->renderer.gpu_phase_ms[0],a->renderer.gpu_phase_ms[1],a->renderer.gpu_phase_ms[2],a->renderer.gpu_phase_ms[3],a->renderer.thermal_headroom);rounded(a,220,73,780,19,3,RGBA(.10f,.08f,.14f,.75f));txt(a,229,74,12,b,cream);
        }else{snprintf(b,sizeof b,"%.0f FPS",a->fps);txt(a,1100,70,14,b,cream);}
    }
    renderer_ui_checkpoint(&a->renderer,7);
    if (detail == 2)
        return;
    if (!compact&&!trial_is_duel(g)) {
        painted_sheet(a,16,609,198,66,card,8,skin,false);
        snprintf(b, sizeof b, "X Rice  x%d", h->rice);
        story_text(a,28,618,15,trial_is_duel(g)?"F Claw / Ctrl Dodge":b,brush_ink,false);
        rect(a, 28, 639, 174, 1, brush_ink);
        snprintf(b, sizeof b, "Z Ink    x%d", h->pots);
        story_text(a,28,645,15,trial_is_duel(g)?"F1 Draw / K Book":b,brush_ink,false);
    } else if (compact&&(h->hp<99.9f||trial_active(g))) {
        folio(a,16,590,285,32,cream,6);
        txt(a,25,597,16,"F Claw   Ctrl Dodge   G Drum",brush_ink);
    }
    if(layout==3&&!compact) {
        folio(a,232,582,175,25,cream,4);
        txt(a,240,586,15,"PREPARED GLYPHS",brush_ink);
    }
    const Color washes[] = {petal, frost, moss, ochre, petal};
    for(int k=0;k<5&&hud_show_slots(a,layout);k++) {
        float xx=compact?16+k*160:232+k*165,w=compact?154:157;
        School school;
        const char *src = hud_slot_source(a, k, &school);
        bool has = src && *src;
        char label[32];hud_spell_label(g,k,label);
        snprintf(b,sizeof b,"%d",k+1);
        if(compact) {
            book_button(a,xx,630,w,33,b,label,has&&!a->cast_pending&&a->cast_recovery<=0);
            continue;
        }
        if(layout==3) {
            painted_sheet(a,xx,609,w,66,card,6,skin,false);
            txt(a,xx+7,614,16,b,brush_ink);
            snprintf(b,sizeof b,"%s  %zu B",has?(school==LOOM?"LOOM":"ASL"):"EMPTY",has?strlen(src):0);
            txt(a,xx+29,614,14,b,brush_ink);
            book_rule(a,xx+7,632,w-14);
            if(has) {char line[24];snprintf(line,sizeof line,"%.20s",src);syntax_line(a,xx+7,635,line,true);}
            txt(a,xx+7,660,11,has?(a->cast_pending||a->cast_recovery>0?"WAIT":"READY"):"UNWRITTEN",brush_ink);
            continue;
        }
        painted_sheet(a,xx,609,w,66,has?paint_mix(card,washes[k],.22f):card,8,skin,false);
        rounded(a,xx+7,616,29,29,14.5f,brush_ink);
        TrialSpellInfo info={0};
        bool stock=trial_stock_info(g,school,src,&info);
        Color glyph=stock?(Color[]){frost,RGB(.92f,.43f,.19f),moss,RGB(.60f,.49f,.90f),RGB(.48f,.67f,.83f),ochre,RGB(.24f,.93f,.98f)}[info.hue]:(school==LOOM?plum:ochre);
        rounded(a,xx+10,619,23,23,11.5f,has?glyph:cream);
        skin_dot(a,xx+20,630,8,cream);skin_dot(a,xx+23,627,7,glyph);
        story_text(a,xx+7,651,12,b,brush_ink,false);
        if(layout==3&&has) wrap(a,xx+7,647,13,19,src,brush_ink,1);
        else {
            story_fit(a,xx+42,615,w-49,15,stock?info.name:has?label:"Empty",brush_ink,false);
            if(stock){
                snprintf(b,sizeof b,"%d ink / %s",info.ink,info.role);
                story_fit(a,xx+42,632,w-48,12,b,brush_ink,false);
                bool target=trial_spell_target(g,info.target);
                unsigned fields=0;for(int j=0;j<MAX_FIELDS;j++)fields+=g->fields[j].active;
                const char *state=!trial_can_act(g)||a->cast_pending||a->cast_recovery>0?"WAIT":school==LOOM&&fields>=MAX_FIELDS?"LIMIT":h->ink<info.ink?"LOW INK":!target?"NO TARGET":"READY";
                story_fit(a,xx+29,651,w-35,12,state,!strcmp(state,"READY")?teal:brush_ink,false);
            }else{
                story_text(a,xx+42,632,12,has?(school==LOOM?"Loom":"Mandala"):"Program",brush_ink,false);
                story_fit(a,xx+29,651,w-35,12,has?(a->cast_pending||a->cast_recovery>0?"WAIT":"READY"):"UNWRITTEN",brush_ink,false);
            }
        }
    }
    if(compact) {
        folio(a,16,671,574,33,cream,6);
        folio(a,610,671,216,33,cream,6);
        folio(a,836,671,128,33,cream,6);
        folio(a,974,671,145,33,cream,6);
        for(int k=0;k<9;++k) {
            const HudLink *link=&hud_links[k]; const char *label=link->label;
            if(k==5||k==6) {
                snprintf(b,sizeof b,"%s %d",tanuki_localize(label,a->ptbr),k==5?h->rice:h->pots);
                label=b;
            }
            if((k!=0&&k<5)||k==6) rect(a,link->x-2,677,1,20,RGBA(.43f,.30f,.22f,.4f));
            const char *key=hud_link_key(a,k);float kw=story_width(key,13);
            story_text(a,link->x+6,681,13,key,vermilion,false);
            story_fit(a,link->x+9+kw,681,link->w-15-kw,13,label,brush_ink,false);
        }
        return;
    }
    painted_sheet(a,1061,609,203,66,card,8,skin,false);
    story_text(a,1074,618,15,trial_active(g)?"E Draw | K Book":"K Grimoire",brush_ink,false);
    rect(a,1074,639,176,1,brush_ink);
    story_text(a,1074,645,15,"Esc Pause",brush_ink,false);
    folio(a,232,682,817,23,lacquer,5);
    center_text(a,232,685,817,14,trial_active(g)?"WASD Move | F Claws | Ctrl Dodge | G Drum | 1-5 Cast":"WASD Move  |  F Claws  |  Ctrl Dodge  |  G Drum  |  Q Cast",brush_ink);
}
/* Original Lisp hud-draw: illustrated three-column workbench, a searchable
   glyph palette, live compiler check and a transactional trial result. */
static void workbench_text_lines(App *a,float x,float y,float width,float size,
                                 const char *text,Color color,int max_rows) {
    const char *message=tanuki_localize(text,a->ptbr);
    unsigned columns=(unsigned)fmaxf(1,width/(size*.75f));
    for(int row=0;row<max_rows;++row) {
        size_t start,n;if(!editor_visual_line(message,(unsigned)row,columns,&start,&n))break;
        char line[160];if(n>=sizeof line)n=sizeof line-1;
        while(n&&(((unsigned char)message[start+n]&0xc0u)==0x80u))--n;
        memcpy(line,message+start,n);line[n]=0;
        story_fit(a,x,y+row*15,width,size,line,color,false);
    }
}
static void workbench_slot_name(const Hero *h,int slot,char *out,size_t cap) {
    const char *src=h->spell_slots[slot];School school=(School)h->spell_slot_school[slot];
    if(!*src){snprintf(out,cap,"empty");return;}
    for(int k=0;k<SPELL_PAGE_COUNT;++k)if(h->spell_page_names[k][0]&&!strcmp(h->spell_pages[k],src)){
        snprintf(out,cap,"%s",h->spell_page_names[k]);return;
    }
    if(school==LOOM) {
        for(int k=0;k<6;++k)if(!strcmp(spell_recipe(LOOM,k),src)){snprintf(out,cap,"%s",loom_recipe_names[k]);return;}
        snprintf(out,cap,"Loom weave");
    } else if((sscanf(src,"inscribe %31s",out)!=1&&sscanf(src,"seal %31s",out)!=1)||!strcmp(out,"{"))snprintf(out,cap,"Mandala");
}
static void draw_workbench(App *a) {
    Game *g=&a->game;Hero *h=&g->hero;bool loom=a->editor_school==LOOM;
    Color page=RGB(.94f,.88f,.73f),warm=RGB(.97f,.89f,.73f),green=RGB(.19f,.43f,.32f);
    char b[160];workbench_check(a);WorkbenchView v=workbench_view(a);
    /* Keep the same vital card visible while writing, as in the reference. */
    painted_sheet(a,16,14,252,78,page,10,SKIN_CHARM,false);stamp(a,42,43,20,h->species==SERPENT);
    story_text(a,70,20,16,h->species==SERPENT?"Serpent":"Poko",brush_ink,false);
    float max_hp=trial_active(g)?fmaxf(1,g->trial.health_limit):100;
    snprintf(b,sizeof b,"%.0f/%.0f",h->hp,max_hp);story_fit(a,183,24,76,14,b,brush_ink,false);
    Color hp=RGB(.59f,.19f,.25f),inkc=RGB(.28f,.50f,.77f);
    rounded(a,92,43,158,9,4.5f,brush_ink);rounded(a,92,43,158*clampf(h->hp/max_hp,0,1),9,4.5f,hp);
    rounded(a,92,65,103,8,4,brush_ink);rounded(a,92,65,103*clampf(h->ink/fmaxf(1,h->max_ink),0,1),8,4,inkc);
    skin_dot(a,74.2f,46,3.5f,hp);skin_dot(a,79.8f,46,3.5f,hp);
    ui_solid_triangle(&a->renderer,sx(a,70.9f),sy(a,46),sx(a,83.1f),sy(a,46),sx(a,77),sy(a,54.6f),hp);
    skin_dot(a,77,71,4.3f,inkc);ui_solid_triangle(&a->renderer,sx(a,77),sy(a,61.6f),sx(a,81.3f),sy(a,70),sx(a,72.7f),sy(a,70),inkc);
    snprintf(b,sizeof b,g->mode==SANDBOX&&g->creative.infinite_ink?"INF":"%.0f/%.0f",h->ink,h->max_ink);story_fit(a,202,61,54,13,b,brush_ink,false);
    if(g->mode==TRAINING)hud_coach_panel(a,true);
    else if(trial_active(g)||hud_layout(a)!=1) {
        painted_sheet(a,413,130,454,42,page,7,SKIN_CHARM,false);
        story_center(a,413,134,454,16,loom?"MARGIN LOOM":"GLYPHCRAFT",brush_ink,false);
        story_center(a,413,153,454,12,trial_active(g)?"Enemies remain active. ESC to cancel.":"ESC returns to play.",brush_ink,false);
    } else {
        story_center(a,320,16,640,24,loom?"MARGIN LOOM":"Glyphcraft",cream,true);
        int dist=0,radius=0,height=0;
        if(loom&&sscanf(a->source,"warp %d %d %d",&dist,&radius,&height)==3) {
            snprintf(b,sizeof b,"WARP  %dx%d  /  %d paces ahead",2*radius,height,dist);
        } else snprintf(b,sizeof b,"%s",loom?"ANCHOR / WEAVE / BIND":"NAME a page / WRITE a clause / LET the world answer");
        story_center(a,340,47,600,13,b,cream,false);
    }
    hud_toast(a,true);
    for(int k=0;k<5;++k) {
        float x=8+254*k;char name[40];workbench_slot_name(h,k,name,sizeof name);
        painted_sheet(a,x,415,250,22,page,5,SKIN_CHARM,false);
        if(h->spell_slots[k][0])rect(a,x+3,418,3,15,ochre);
        snprintf(b,sizeof b,"F%d",k+1);story_text(a,x+10,421,12,b,vermilion,false);
        story_fit(a,x+39,421,200,12,name,brush_ink,false);
    }
    painted_sheet(a,8,440,1264,277,page,12,SKIN_CHARM,false);
    painted_sheet(a,14,444,322,235,warm,8,SKIN_CHARM,false);
    painted_sheet(a,342,444,552,235,warm,8,SKIN_CHARM,false);
    painted_sheet(a,902,444,364,235,warm,8,SKIN_CHARM,false);
    for(int k=0;k<PALETTE_COUNT;++k) {
        float x=WB_TAB_X+k*WB_TAB_W;
        if(k==(int)a->palette_tab)rounded(a,x,WB_TAB_Y,WB_TAB_W-3,17,2,RGB(.96f,.75f,.41f));
        else rounded(a,x,WB_TAB_Y,WB_TAB_W-3,17,2,RGBA(.69f,.46f,.25f,.16f));
        story_fit(a,x+3,WB_TAB_Y+4,WB_TAB_W-9,10,wb_tabs[k],brush_ink,false);
    }
    rounded(a,WB_SEARCH_X,WB_SEARCH_Y,WB_SEARCH_W,22,3,RGB(.94f,.78f,.55f));
    rect(a,WB_SEARCH_X,WB_SEARCH_Y+20,WB_SEARCH_W,2,a->palette_focus?vermilion:ochre);
    story_text(a,28,477,16,">",vermilion,false);
    story_fit(a,48,477,270,16,*a->palette_query?a->palette_query:"type to search",a->palette_query[0]?brush_ink:RGB(.57f,.51f,.45f),false);
    if(a->palette_focus&&a->frame%60<40)rect(a,48+fminf(264,story_width(a->palette_query,16)),476,2,15,brush_ink);
    for(int row=0;row<WB_PALETTE_ROWS&&v.start+row<v.count;++row) {
        int k=v.start+row;float y=WB_PALETTE_Y+row*WB_PALETTE_ROW;
        if(k==v.selected)rounded(a,WB_PALETTE_X,y,WB_PALETTE_W,18,2,RGB(.94f,.77f,.53f));
        story_fit(a,24,y+3,248,16,v.items[k].name,glyph_color(v.items[k].kind),false);
        story_fit(a,280,y+6,45,10,editor_glyph_kind(v.items[k].kind),brush_ink,false);
    }
    if(!v.count)story_text(a,24,507,14,a->palette_tab==PALETTE_MINE?"No saved pages":"Nothing matches",brush_ink,false);
    if(v.count>WB_PALETTE_ROWS) {
        snprintf(b,sizeof b,"%d/%d",v.selected+1,v.count);
        story_text(a,24,654,11,b,brush_ink,false);
    }
    story_text(a,WB_CODE_X,449,15,loom?"THREAD SCRIPT":"THE CLAUSE",vermilion,false);
    snprintf(b,sizeof b,"%u tokens",editor_token_count(a->source));story_text(a,WB_CODE_X+158,451,12,b,brush_ink,false);
    code_panel(a,WB_CODE_X,WB_CODE_Y,EDIT_COLS,EDIT_LINES);
    if(v.count) {
        const GlyphEntry *e=v.items+v.selected;
        story_fit(a,910,449,228,16,e->name,glyph_color(e->kind),false);
        story_fit(a,1130,454,125,11,editor_glyph_kind(e->kind),brush_ink,false);
        workbench_text_lines(a,910,469,345,13,e->hint,brush_ink,2);
    }
    story_text(a,910,506,11,"CHECK",vermilion,false);
    if(!*a->source)story_text(a,910,519,13,"The page is empty.",green,false);
    else if(a->editor_check_valid)story_fit(a,910,519,345,13,"Syntax accepted by the compiler.",green,false);
    else {
        snprintf(b,sizeof b,"Line %d:%d: %.110s",a->editor_check_error.line,a->editor_check_error.column,a->editor_check_error.message);
        workbench_text_lines(a,910,519,345,13,b,vermilion,3);
    }
    story_text(a,910,566,11,"TRIAL  CTRL+T",vermilion,false);
    bool tested=a->editor_trial_ran&&a->editor_trial_school==a->editor_school&&!strcmp(a->editor_trial_source,a->source);
    if(tested)workbench_text_lines(a,910,579,345,13,a->editor_trial_result,strncmp(a->editor_trial_result,"Valid",5)?vermilion:green,3);
    else workbench_text_lines(a,910,579,345,13,"Casts the page on a copy of the world and says what would happen. No ink is spent.",brush_ink,3);
    book_rule(a,910,618,345);
    book_button(a,905,623,112,23,"","Patterns",false);book_button(a,1019,623,109,23,"","Disciplines",false);book_button(a,1130,623,130,23,"","Clear page",false);
    book_button(a,905,648,112,23,"Tab",loom?"Mandala":"Loom",false);book_button(a,1019,648,109,23,"","Skill trees",false);book_button(a,1130,648,130,23,"","Mod spells",false);
    for(unsigned k=0;k<sizeof wb_actions/sizeof *wb_actions;++k) {
        float x=wb_actions[k].x,w=wb_actions[k].w;bool selected=wb_actions[k].action==WB_CAST;
        painted_sheet(a,x,680,w,34,selected?paint_mix(warm,ochre,.55f):page,6,SKIN_CHARM,selected);
        float kw=story_width(wb_actions[k].key,13);
        story_fit(a,x+8,689,kw,13,wb_actions[k].key,vermilion,false);
        story_fit(a,x+12+kw,689,w-20-kw,13,wb_actions[k].label,brush_ink,false);
    }
}
static Color spell_light_pigment(Element element, float energy) {
    Color c;
    switch (element) {
    case FIRE:
        c = RGB(1.f, .53f, .21f);
        break;
    case WATER:
        c = RGB(.25f, .62f, 1.f);
        break;
    case COLD:
    case ICE:
        c = RGB(.52f, .82f, 1.f);
        break;
    case CONDUCTIVE:
    case CHARGE:
        c = RGB(.78f, .57f, 1.f);
        break;
    case STEAM:
        c = RGB(.76f, .81f, .90f);
        break;
    default:
        c = RGB(.81f, .66f, .40f);
        break;
    }
    return RGBA(c.r * energy, c.g * energy, c.b * energy, 0);
}

static void collect_scene_lights(App *a, Vec3 focus) {
    Game *g = &a->game;
    Renderer *r = &a->renderer;
    renderer_clear_lights(r, focus, a->low_end ? 0 : a->settings.graphics);
    if(a->screen==INTRO_CINEMATIC){IntroFrame f;intro_frame(g,a->intro_time,&f);IntroLight l[MAX_OBJECTS];size_t n=intro_lights(g,&f,l,MAX_OBJECTS);for(size_t i=0;i<n;i++)renderer_add_light(r,l[i].position,l[i].radius,l[i].color);return;}
    int room_floor;const Building *indoor=game_room_at(g,g->hero.body.pos,&room_floor);
    if(indoor){
        RoomPlan plan=room_plan(indoor);
        float y=room_floor==1?plan.upper_floor+plan.upper_height-.57f:plan.deck+plan.level-.57f;
        renderer_add_light(r,room_world(indoor,V3(0,y,0)),6.5f,RGBA(.86f,.57f,.30f,0));
    }
    if (a->screen == MODEL_WORKSHOP) {
        if(a->workshop.light==0) {
            float size=fmaxf(1.f,a->workshop.high.y);
            renderer_add_light(r,V3(-1.6f*size,1.2f*size,1.8f*size),6*size,RGBA(1,.88f,.70f,0));
            renderer_add_light(r,V3(1.6f*size,size,-1.8f*size),6*size,RGBA(.6f,.75f,1,0));
        }
        return;
    }
    if (a->screen == CHARACTER_SELECT) {
        renderer_add_light(r, vadd(focus, V3(-1.6f, 2.1f, 1.7f)), 5.8f, RGBA(1, .78f, .48f, 0));
        renderer_add_light(r, vadd(focus, V3(2.0f, 1.8f, -1.0f)), 5.f, RGBA(.39f, .56f, .85f, 0));
        return;
    }
    if (!trial_active(g)) {
        /* view.lisp/game-lights: warm pools along authored walks. Use the
           same roots as opening_scenery, with sources inside each flame. */
        static const float lamps[][2]={
            {6.5f,1.6f},{-4,8},{4.8f,7.6f},{-7.5f,2},{9,-2},
            {11.5f,18.5f},{18.5f,21},{20.5f,32.5f},{24,38.5f}};
        for(unsigned i=0;i<sizeof lamps/sizeof *lamps;i++){
            Vec3 p=V3(lamps[i][0],0,lamps[i][1]);
            if(xzdist(g->hero.body.pos,p)>=28.f)continue;
            p.y=terrain_height(g->terrain,p.x,p.z)+1.7f;
            float intensity=1.f;
            if(g->seed&&i>=1&&i<=4&&g->object_count>=4&&g->objects[i-1].kind==OBJECT_LANTERN)
                intensity=clampf(g->objects[i-1].radiance/.65f,0,1.5f);
            if(p.y>.9f&&intensity>.001f)renderer_add_light(r,p,8.5f,RGBA(.82f*intensity,.51f*intensity,.28f*intensity,0));
        }
        for(int k=0;k<landmarks_lore_total(g);k++){
            Vec3 p;
            if(landmark_fragment_light(g,k,&p)&&xzdist(focus,p)<32.f)
                renderer_add_light(r,p,5.f,RGBA(1,.9f,.5f,0));
        }
        uint32_t candidates[MAX_BUILDINGS];
        RectXZ point = {focus.x, focus.z, focus.x, focus.z};
        size_t n = game_building_candidates(g, point, candidates, MAX_BUILDINGS);
        for (size_t i = 0; i < n; i++) {
            Building *b = &g->buildings[candidates[i]];
            Vec3 local = rotate_y(vsub(focus, b->pos), -b->yaw);
            if (b->built && b->hp > 0 && fabsf(local.x) < b->width * .5f &&
                fabsf(local.z) < b->length * .5f && local.y < 2 * b->height) {
                float floor = local.y > b->height * .51f ? b->height * .51f : 0.f;
                renderer_add_light(r, vadd(b->pos, V3(0, floor + 1.65f, 0)), 6.f,
                                   RGBA(.95f, .78f, .56f, 0));
            }
        }
    }
    for (unsigned i = 0; i < MAX_OBJECTS; i++) {
        const WorldObject *o = &g->objects[i];
        if (!o->active || xzdist(o->body.pos, focus) > 26.f)
            continue;
        if (o->kind == OBJECT_LANTERN && o->radiance > 0.f && (!g->seed||i>=4||trial_active(g)))
            renderer_add_light(r,vadd(o->body.pos,V3(0,1.70f,0)),12.f,
                               RGBA(o->radiance,.70f*o->radiance,.35f*o->radiance,0));
        else if (o->kind == OBJECT_EMBER)
            renderer_add_light(r, vadd(o->body.pos, V3(0, .21f, 0)), 4.3f,
                               RGBA(1.0f, .48f, .21f, .17f));
    }
    for (int i = 0; i < g->creature_count; i++) {
        const Creature *c = &g->creatures[i];
        if (!c->alive || xzdist(c->body.pos, focus) > 23.f)
            continue;
        if (c->species == WISP || c->species == LANTERN_MOTH)
            renderer_add_light(r, vadd(c->body.pos, V3(0, 1.05f, 0)), 6.f,
                               c->hostile ? RGBA(.59f, .35f, 1.f, .10f)
                                          : RGBA(1.f, .83f, .48f, .08f));
        else if (c->hostile && (c->species == IMP || c->species == REDACTOR))
            renderer_add_light(r, vadd(c->body.pos, V3(0, 1.0f, 0)), 4.5f,
                               RGBA(.65f, .35f, 1.0f, 0));
    }
    if (a->settings.reduced_flashes)
        return;
    for (unsigned i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *s = &g->shots[i];
        if (s->active && s->element != NONE && xzdist(s->pos, focus) < 20.f)
            renderer_add_light(r, s->pos, 4.6f, spell_light_pigment(s->element, .78f));
    }
    for (unsigned i = 0; i < MAX_FIELDS; i++) {
        const Field *f = &g->fields[i];
        if (f->active && f->element != NONE && xzdist(f->pos, focus) < 22.f)
            renderer_add_light(r, vadd(f->pos, V3(0, f->height * .35f, 0)),
                               fminf(7.5f, 2.7f + f->radius),
                               spell_light_pigment(f->element, f->source == ARCANE ? .85f : .54f));
    }

}

static void collect_pigment_zones(App *a,Vec3 focus) {
    const Pilgrimage *run=&a->game.pilgrimage;
    unsigned count=pilgrimage_pigment_count(run);
    float now=a->game.time;
    bool fresh=now>=a->pigment_clock && count==a->pigment_progress+1u;
    if (count!=a->pigment_progress || now<a->pigment_clock)
        a->pigment_stamp=fresh?now:now-2.5f;
    a->pigment_progress=count;
    a->pigment_clock=now;
    /* The source living sandbox begins restored; the optional pilgrimage
       alone recovers pigments. Creative mode changes zones, not the actor/UI. */
    bool blighted=((a->game.mode==STORY&&(a->classic_visual_reference||(run->enabled&&!run->accord&&!run->witness)))||
                  (a->game.mode==SANDBOX&&!a->game.creative.colour)) &&
                  a->screen!=CHARACTER_SELECT && a->screen!=MODEL_WORKSHOP &&
                  a->screen!=TITLE && a->screen!=EXTRAS;
    if(!a->mobile&&trial_active(&a->game)){
        /* The reference dojo has no restored zones. Its ceremonial floor
           and luminous marks have explicit color retention, while the
           surrounding valley remains ink-washed. */
        renderer_clear_pigment(&a->renderer,true,focus);return;
    }
    renderer_clear_pigment(&a->renderer,blighted,focus);
    if(!blighted||a->game.mode==SANDBOX) return;
    for(int i=0;i<a->game.object_count;i++){
        const WorldObject *o=&a->game.objects[i];
        if(o->active&&o->growth>=1&&(o->kind==OBJECT_WITHERED||o->kind==OBJECT_SPROUT))
            renderer_add_pigment(&a->renderer,o->body.pos.x,o->body.pos.z,o->kind==OBJECT_WITHERED?7.f:5.f);
    }
    for(int i=0;i<SHRINE_COUNT;i++)if(a->game.shrine_solved&(1u<<i))
        renderer_add_pigment(&a->renderer,shrine_defs[i].x,shrine_defs[i].z,shrine_defs[i].reach);
    for(int i=0;i<INK_RING_COUNT;i++)if(a->game.ring_cleared&(1u<<i))
        renderer_add_pigment(&a->renderer,ink_rings[i].x,ink_rings[i].z,ink_rings[i].radius+16);
    for(unsigned i=0;i<count;i++) {
        PilgrimagePigment zone;
        if(pilgrimage_pigment_at(run,i,&zone)) {
            float grow=i+1u==count?smoothstep(0,2.5f,now-a->pigment_stamp):1.f;
            renderer_add_pigment(&a->renderer,zone.x,zone.z,zone.radius*grow);
        }
    }
}

static double render_clock_ms(void){
    struct timespec t;
#ifdef __ANDROID__
    clock_gettime(CLOCK_MONOTONIC,&t);
#else
    timespec_get(&t,TIME_UTC);
#endif
    return 1000.0*t.tv_sec+1e-6*t.tv_nsec;
}
void app_render(App *a, int width, int height) {
    if(a->mods){spell_mod_library_context(&a->mods->spell_extensions,mod_active_mask(a->mods));mod_combat_activate(&a->mods->combat_ext,mod_active_mask(a->mods));}
    double build_begin=render_clock_ms();
    a->frame++;
    bool economy=a->mobile&&a->low_end&&a->screen!=PHOTO&&a->screen!=WARDROBE&&a->screen!=MODEL_WORKSHOP&&a->screen!=CHARACTER_SELECT&&!getenv("LEAF_FULL_UNITS");
    leaf_unit_mesh_economy(economy);game_sculpt_economy(economy);hero_models_economy(economy);
    Game *g = &a->game;
    Hero *h = &g->hero;
    if(!a->camera.ready||xzdist(a->camera.last_position,h->body.pos)>10||
       fabsf(a->camera.last_position.y-h->body.pos.y)>6)
        camera_reset_game(&a->camera,g);
    TanukiCamera view=camera_orbit(&a->camera,g,a->settings.shake?
        fmaxf(a->camera_shake,g->combat.shake*(a->settings.reduced_flashes?.30f:1.f)):0);
    Vec3 focus=view.target, eye=view.eye, aim=view.target;
    float lens=view.fov;
    int indoor_floor;
    const Building *room = game_room_at(g, h->body.pos, &indoor_floor);
    if (room) {
        RoomPlan plan = room_plan(room);
        Vec3 p = room_local(room, h->body.pos);
        /* Keep the chase camera in usable room space rather than collapsing
           onto Poko at a wall. Sweep around the current heading first. */
        static const float sweep[] = {0,     .44f,   -.44f, .87f,   -.87f,
                                      1.31f, -1.31f, 1.75f, -1.75f, 3.14f};
        bool found = false;
        for (float radius = 3.40f; radius >= 1.5f && !found; radius -= .45f)
            for (unsigned i = 0; i < sizeof sweep / sizeof sweep[0]; ++i) {
                Vec3 local =
                    vadd(p, rotate_y(V3(0, 2.32f, -radius), a->camera.yaw - room->yaw + sweep[i]));
                if (room_contains(plan, indoor_floor == 1, local, -.26f)&&
                    !room_furniture_occludes(room,indoor_floor,local,vadd(p,V3(0,.73f,0)))) {
                    eye = room_world(room, local);
                    found = true;
                    break;
                }
            }
        if (!found)
            eye = room_world(room, V3(0, p.y + 2.65f, 0));
        aim = vadd(h->body.pos, V3(0, .73f, 0));
        focus = aim;
    }
    if((a->screen==GRIMOIRE||a->screen==PLAY)&&!room&&!trial_active(g)) {
        bool casting=a->cast_pending||a->cast_motion>0;
        School visual=a->cast_pending?a->queued_school:casting?a->cast_visual_school:a->editor_school;
        const char *page=a->cast_pending?a->queued_source:casting?a->training_cast_source:a->source;
        if((a->screen==GRIMOIRE||casting)&&visual==LOOM) {
            Field field;float completion;
            if(model_loom_preview(&field,page,h->body.pos,h->yaw,g->terrain,&completion)) {
                aim=vadd(field.pos,V3(0,.5f*field.height,0));focus=aim;
            }
        }
    }
    if (a->screen == WARDROBE) {
        float yaw = h->yaw + a->frame * .012f;
        focus=vadd(h->body.pos,V3(0,.86f,0));
        eye = vadd(focus, rotate_y(V3(0, .36f, 4.55f), yaw));
        /* The panel occupies the left 44%; shift both camera and target to
           its side, keeping the actual 3D avatar centered in the open stage. */
        Vec3 right=vunit(vcross(vsub(focus,eye),V3(0,1,0)));
        Vec3 offset=vmul(right,-1.18f);
        eye=vadd(eye,offset);aim=vadd(focus,offset);
        lens=.70f;
    }
    Vec3 other;
    float other_height;
    bool social_frame=dialogue_subject(a,&other,&other_height);
    if(social_frame) {
        Vec3 hero_mark=h->body.pos;
        if(a->screen!=PILGRIMAGE_DIALOGUE||xzdist(h->body.pos,other)>1.40f)
            hero_mark=dialogue_player_mark(g,other,other_height);
        TanukiCamera talk=camera_social(g,hero_mark,other,other_height);
        focus=talk.target;
        eye=talk.eye;
        aim=talk.target;
        lens=talk.fov;
    }
    if (title_scene(a)) {
        Vec3 p = visual_hero_position(a);
        focus = vadd(p, V3(0, 2.5f, 0));
        float yaw = -.40f + .11f * sinf(a->frame * .003f), pitch = .30f;
        eye = vadd(focus, V3(11 * cosf(pitch) * sinf(yaw), 11 * sinf(pitch),
                             11 * cosf(pitch) * cosf(yaw)));
        aim = focus;
    }
    if (a->screen == PHOTO) {
        TanukiCamera shot=photo_camera(&a->photo,&a->camera,&a->terrain);
        eye=shot.eye;aim=focus=shot.target;lens=shot.fov;
    }
    if (a->screen == MODEL_WORKSHOP) {
        WorkshopView *w = &a->workshop;
        mesh_clear(&a->dynamic);
        if(w->group==6)
            workshop_sculpt_subject(&a->dynamic,a->workshop_model);
        else if(w->group==5)
            workshop_unit_subject(&a->dynamic,a->workshop_model);
        else if(w->group==4)
            workshop_forge_subject(&a->dynamic,a->workshop_model);
        else if (w->group == 3)
            workshop_resident_subject(&a->dynamic,a->workshop_model,w->pose,w->clock);
        else if (w->group == 2)
            workshop_atelier_subject(&a->dynamic, a->workshop_model == 0);
        else if (w->group == 1 && a->mods->model_count)
            workshop_mod_subject(&a->dynamic, &a->mods->models[a->workshop_model]);
        else {
            const uint8_t bare[3] = {0, 0, 0}, traveler[3] = {1, 1, 1};
            const uint8_t *outfit = w->outfit == 1 ? bare : w->outfit == 2 ? traveler : h->outfit;
            workshop_subject(&a->dynamic, (Species)a->workshop_model, w->pose, w->clock, outfit);
        }
        workshop_surface(&a->dynamic, w->surface);
        workshop_measure(w, &a->dynamic, a->workshop_model + w->group * 1000);
        workshop_camera(w, &eye, &aim);
        focus = vmul(vadd(w->low, w->high), .5f);
        bool rock=w->group==5&&a->workshop_model==19;
        if((rock||(w->group==4&&a->workshop_model>=8))&&w->surface==0){
            int key=rock?1000:a->workshop_model+1;
            if(a->forge_gpu_key!=key){
                const LeafIndexedMesh *model=NULL;const LeafMaterialMaps *maps=NULL;
                if((rock?workshop_rock_asset(&model,&maps):workshop_forge_asset(a->workshop_model,&model,&maps))&&
                   gpu_indexed_upload(&a->forge_gpu,model)&&
                   gpu_material_upload(&a->forge_material,maps->albedo,maps->normal,maps->orm,
                       maps->width,maps->height,rock?1.8f:a->workshop_model==8?1.f:2.f,.82f)){
                    a->forge_gpu_key=key;a->forge_material.triplanar=rock;
                }
                else a->forge_gpu_key=0;
            }
            if(a->forge_gpu_key==key)mesh_clear(&a->dynamic);
        }
        workshop_stage(&a->dynamic, w);
    }
    if (a->screen == CHARACTER_SELECT) {
        focus = V3(-.65f, 1.10f, 0);
        eye = V3(-.65f, 2.30f, 7);
        aim = focus;
    }
    /* Social cameras already check sight lines to both characters. */
    if (!social_frame && !room && !title_scene(a) && a->screen != CHARACTER_SELECT &&
        a->screen != MODEL_WORKSHOP && a->screen != INTRO_CINEMATIC) {
        TanukiCamera clipped={eye,aim,lens};
        if(a->screen==PLAY&&!trial_active(g)&&!a->cast_pending&&a->cast_motion<=.15f){
            SceneryOccluders dynamic={0};
            resources_camera_occluders(g,h->body.pos,&dynamic);
            for(int i=0;i<3&&dynamic.count<SCENERY_OCCLUDER_LIMIT;i++){
                if(xzdist(h->body.pos,rail_stations[i].pos)>22||
                   (!railway_available(g,i)&&!railway_available(g,i-1)))continue;
                Vec3 p=rail_stations[i].pos;
                if(g->terrain->reference_grid){
                    p.z+=3.25f;p.y=terrain_height(g->terrain,p.x,p.z);
                    dynamic.boxes[dynamic.count++]=(SceneryOccluder){.min=vadd(p,V3(-6.1f,2.31f,-1.78f)),.max=vadd(p,V3(6.1f,2.45f,.28f))};
                }else{
                    p.y=railway_station_height(&a->railway,i);
                    dynamic.boxes[dynamic.count++]=(SceneryOccluder){.min=vadd(p,V3(-6.5f,2.76f,.82f)),.max=vadd(p,V3(6.5f,3.65f,5.28f))};
                }
            }
            camera_clear_exploration(&a->camera,g,&a->flora_occluders,&dynamic,&clipped);
        }else{
            camera_clear_boom(g,&clipped);
            if(a->screen==PLAY||a->screen==GRIMOIRE)camera_clear_scenery(&a->flora_occluders,&clipped);
            a->camera.obstruction_distance=0;a->camera.shoulder=0;
        }
        eye=clipped.eye;aim=clipped.target;lens=clipped.fov;
    }
    if(room||social_frame||a->screen!=PLAY)a->camera.shoulder=0;
    if (trial_active(g) && (a->screen == PLAY || a->screen == GRIMOIRE))
        eye = trial_camera(eye);
    if (a->screen == PLAY)
        dungeon_camera(g, focus, &eye, &aim);
    float floor = terrain_height(&a->terrain, eye.x, eye.z);
    if (a->screen != MODEL_WORKSHOP && a->screen != CHARACTER_SELECT)
        eye.y = fmaxf(eye.y, floor + 1.f);
    IntroFrame intro = {0};
    if (a->screen == INTRO_CINEMATIC) {
        intro_frame(g, a->intro_time, &intro);
        eye = intro.eye;
        aim = intro.target;
        focus = intro.target;
    }
    ValleySky sky =
        valley_sky(focus, g->time, a->settings.weather, g->mode == STORY || g->mode == SANDBOX);
    sky.weather = creative_weather(g, sky.weather);
    if(a->screen==PHOTO&&a->photo.sky){
        sky=valley_sky(focus,g->time,false,g->mode==STORY||g->mode==SANDBOX);
        sky.weather=photo_weather(&a->photo,sky.weather);
        if(sky.weather.kind==WEATHER_MIST)sky.density*=2.5f;
        if(sky.weather.kind==WEATHER_RAIN||sky.weather.kind==WEATHER_SNOW){sky.density*=1.5f;sky.light*=.8f;}
    }
    if (a->screen == INTRO_CINEMATIC) {
        sky.fog = intro.fog;
        sky.light = intro.light;
        sky.density = intro.atmosphere.density;
    }
    float day = sky.light;
    Color fog = sky.fog;
    if (a->screen == TITLE || a->screen == EXTRAS ||
        ((a->screen == OPTIONS || a->screen == GRAPHICS || a->screen == AUDIO_OPTIONS) &&
         a->options_back == TITLE)) {
        day = .60f;
        fog = RGB(.40f, .34f, .46f);
    }
    a->renderer.low_end=a->low_end;
    renderer_mobile_direct(&a->renderer,a->mobile);
    a->renderer.mobile_graphics_profile=(unsigned)a->settings.graphics;
    a->renderer.display_allowed=a->screen!=PHOTO;
    if(a->mobile){
        a->renderer.low_aa=true;
        /* One final composite only. Preserve soft fine ink contours. */
        a->renderer.aa_strength=a->settings.graphics==0?.36f:.65f;
    }
    a->renderer.low_shadow=!a->cheap_shadows&&!(a->mobile&&a->low_end&&a->renderer.mobile_pressure>=3);
    a->renderer.sun_direction=V3(-.4f,.7f,-.5f);
    a->renderer.fog_density = sky.density / .0075f;
    float clouds=sky.weather.kind==WEATHER_RAIN||sky.weather.kind==WEATHER_SNOW?
        .38f+.62f*sky.weather.strength:
        sky.weather.kind==WEATHER_MIST?.22f+.36f*sky.weather.strength:.10f;
    a->renderer.cloud_amount=a->screen==MODEL_WORKSHOP?.20f:clouds;
    season_weights(g->time,a->renderer.season_weights);
    float saturation = a->screen == TITLE || a->screen == EXTRAS ? .68f : 1.f;
    /* Creative color is a terrain restoration state, as in the source. */
    a->renderer.saturation = saturation;
    a->renderer.bloom_strength = a->settings.reduced_flashes ? 0.f : (.10f);
    a->renderer.fov = a->screen == INTRO_CINEMATIC    ? intro.fov
                      : a->screen == CHARACTER_SELECT ? .75f
                      : room && !social_frame         ? 1.06f
                                                      : lens;
    if (a->screen == CHARACTER_SELECT) {
        fog = RGB(.36f, .28f, .26f);
        day = .8f;
        a->renderer.fog_density = 0.0f;
        a->renderer.saturation = 1.f;
    }
    if (a->screen == MODEL_WORKSHOP) {
        const Color studio[] = {RGB(.50f, .50f, .55f), RGB(.72f, .82f, .92f), RGB(.70f, .45f, .40f),
                                RGB(.14f, .11f, .22f)};
        fog = a->workshop.gallery ? RGB(.55f,.38f,.68f) : studio[a->workshop.light];
        day = (float[]){.8f, 1.f, .55f, .34f}[a->workshop.light];
        a->renderer.fov = .62f;
        a->renderer.fog_density = .025f;
        a->renderer.saturation = 1.f;
    }
    a->renderer.moonlight = 1.f - smoothstep(.58f, .95f, day);
    if (a->screen == TITLE || a->screen == EXTRAS)
        a->renderer.moonlight = .90f;
    if (a->screen == CHARACTER_SELECT)
        a->renderer.moonlight = 0.f;
    const bool menu_grade=a->screen==TITLE || a->screen==EXTRAS;
    /* The archived Lisp footage applies its illustrated display grade on
       the economical profile as well. Keep bloom disabled; use the bounded 512 shadow map. */
    a->renderer.low_illustration_grade=true;
    a->renderer.grade=(LeafColorGrade){
        .exposure=g->pilgrimage.finished?1.04f:.84f,
        .contrast=1.17f,.saturation=g->hero.hp<=0?.30f:1.18f,
        .vignette=menu_grade?.60f:.16f,.grain=.004f,
        .shadow_tint=RGBA(.91f,.92f,1.05f,.28f),
        .highlight_tint=RGBA(1.04f,1.01f,.94f,.20f)
    };
    if(a->screen==INTRO_CINEMATIC){a->renderer.grade.exposure=intro.exposure;a->renderer.grade.saturation=intro.saturation;a->renderer.grade.vignette=intro.vignette;a->renderer.grade.grain=intro.grain;if(!a->settings.reduced_flashes)a->renderer.bloom_strength=intro.bloom;}
    a->renderer.photo_tint=RGB(1,1,1);
    a->renderer.photo_radial=a->renderer.photo_aberration=0;
    a->renderer.photo_focus[0]=a->renderer.photo_focus[1]=.5f;
    a->renderer.photo_shock[0]=a->renderer.photo_shock[1]=.5f;a->renderer.photo_shock[2]=a->renderer.photo_shock[3]=0;
    a->renderer.moon_time=g->terrain->reference_grid&&a->recovering_spell?.7f:0.f;
    Color flash_hue=RGB(1,1,1);float source_flash=a->settings.reduced_flashes?0.f:clampf(source_vfx_flash(g,&flash_hue),0.f,1.f);
    a->renderer.source_flash=0;
    if(g->terrain->reference_grid&&!a->settings.reduced_flashes&&a->screen!=INTRO_CINEMATIC){
        float hurt=clampf(1-(g->time-a->source_hurt_at)/.5f,0,1);
        int hearts=0,maximum=0;hud_health(g,&hearts,&maximum);
        float low=a->screen==PLAY&&hearts<=2?.25f*(1+sinf(5*g->time)):0;
        float red_grade=hurt+low;a->renderer.grade.vignette+=.5f*red_grade;
        a->renderer.photo_aberration=.012f*hurt;
        a->renderer.photo_tint=RGB(1,1-.5f*red_grade,1-.5f*red_grade);
    }
    if(g->terrain->reference_grid&&!a->settings.reduced_flashes&&a->screen!=INTRO_CINEMATIC){
        float bolt=weather_flash(sky.weather,g->time);
        a->renderer.grade.exposure+=.45f*source_flash+.5f*bolt;
        a->renderer.source_flash=clampf(.3f*source_flash+bolt,0,1);
        a->renderer.photo_tint=color_mix(a->renderer.photo_tint,flash_hue,.4f*source_flash);
    }
    if(a->screen==PHOTO){
        PhotoLook look=photo_look(a->photo.filter);
        if(look.exposure>0)a->renderer.grade.exposure=look.exposure;
        if(look.saturation>=0)a->renderer.grade.saturation=look.saturation;
        if(look.vignette>=0)a->renderer.grade.vignette=look.vignette;
        if(look.grain>=0)a->renderer.grade.grain=look.grain;
        if(look.bloom>=0&&!a->settings.reduced_flashes)a->renderer.bloom_strength=look.bloom;
        a->renderer.photo_tint=look.tint;
        a->renderer.photo_radial=look.radial;
        a->renderer.photo_aberration=look.aberration;
        a->renderer.fov=a->photo.fov;
    }
    if(a->screen==MODEL_WORKSHOP) {
        a->renderer.grade.exposure=1.f;
        a->renderer.grade.contrast=1.f;
        a->renderer.grade.saturation=1.f;
        a->renderer.grade.vignette=.15f;
    }
    a->renderer.shadow_extent=(a->screen==MODEL_WORKSHOP||a->screen==CHARACTER_SELECT)?9.f:0.f;
    collect_pigment_zones(a,focus);
    if(a->renderer.blighted){
        float recovery=0;
        for(int i=0;i<a->renderer.zone_count;i++){
            float *z=a->renderer.pigment_zones[i];float d=hypotf(focus.x-z[0],focus.z-z[1]);
            recovery=fmaxf(recovery,1-smoothstep(z[2]-10,z[2]+6,d));
        }
        fog=RGBA(lerpf(.59f,fog.r,recovery),lerpf(.53f,fog.g,recovery),lerpf(.63f,fog.b,recovery),1);
    }
    /* One source atmosphere on every platform. Graphics profiles alter
       workload, never switch to the unrelated legacy lighting equation. */
    {
        Vec3 place=trial_active(g)?vadd(V3(96,0,140),h->body.pos):h->body.pos;
        LeafAtmosphere atmosphere=valley_atmosphere(place,g->time,a->classic_visual_reference?(Weather){WEATHER_CLEAR,0}:sky.weather,g->mode==SANDBOX||(g->mode==STORY&&!a->classic_visual_reference&&!g->pilgrimage.enabled&&!g->pilgrimage.accord&&!g->pilgrimage.witness));
        if(a->screen==MODEL_WORKSHOP){
            atmosphere=leaf_atmosphere_default();
            if(!a->workshop.gallery){
                const Vec3 sun[]={V3(-.45f,.8f,.55f),V3(.35f,.85f,.3f),V3(-.85f,.22f,.45f),V3(-.4f,.7f,-.5f)};
                const Color lamp[]={RGB(1.1f,1.05f,.98f),RGB(1.35f,1.25f,1.05f),RGB(1.6f,.85f,.5f),RGB(.75f,.8f,1.1f)};
                const Color amb[]={RGB(.34f,.35f,.42f),RGB(.50f,.56f,.68f),RGB(.34f,.28f,.42f),RGB(.25f,.27f,.40f)};
                int k=a->workshop.light;atmosphere.sun_dir=vunit(sun[k]);atmosphere.sun=lamp[k];atmosphere.ambient=amb[k];
                atmosphere.fog=fog;atmosphere.horizon=fog;
            }
            atmosphere.density=.004f;
        }else if(a->screen==INTRO_CINEMATIC){atmosphere=intro.atmosphere;
        }else if(a->screen==CHARACTER_SELECT){
            atmosphere.sun_dir=V3(-.4f,.7f,-.5f);atmosphere.sun=RGB(day,day*.86f,day*.72f);
            atmosphere.fog=fog;atmosphere.horizon=fog;atmosphere.density=sky.density;
        }else if(a->renderer.blighted&&g->pilgrimage.enabled&&!trial_active(g)){
            float recovery=0;
            for(int i=0;i<a->renderer.zone_count;i++){
                float *z=a->renderer.pigment_zones[i];float d=hypotf(h->body.pos.x-z[0],h->body.pos.z-z[1]);
                recovery=fmaxf(recovery,1-smoothstep(z[2]-10,z[2]+6,d));
            }
            atmosphere.sun=leaf_atmosphere_wash(atmosphere.sun,recovery);
            atmosphere.ambient=leaf_atmosphere_wash(atmosphere.ambient,recovery);
            atmosphere.fog=leaf_atmosphere_wash(atmosphere.fog,recovery);
            atmosphere.horizon=leaf_atmosphere_wash(atmosphere.horizon,recovery);
            atmosphere.zenith=leaf_atmosphere_wash(atmosphere.zenith,recovery);
        }
        /* Low tier reduces lighting and samples, not the source weather. */
        renderer_set_atmosphere(&a->renderer,&atmosphere);
    }
    collect_scene_lights(a, focus);
    renderer_begin(&a->renderer, width, height, eye, aim, fog, a->screen==INTRO_CINEMATIC?intro.time:g->time, day);
    if(g->terrain->reference_grid&&!a->settings.reduced_flashes&&a->screen!=INTRO_CINEMATIC&&!a->renderer.mobile_direct){
        SourcePostFields post=source_post_fields(g->source_vfx,SOURCE_VFX_CAPACITY,g->time,a->renderer.vp);
        a->renderer.photo_radial=fmaxf(a->renderer.photo_radial,post.radial);
        a->renderer.photo_aberration=fmaxf(a->renderer.photo_aberration,post.aberration);
        memcpy(a->renderer.photo_focus,post.focus,sizeof post.focus);
        memcpy(a->renderer.photo_shock,post.shock,sizeof post.shock);
    }


    if (a->screen == CHARACTER_SELECT)
        draw_character_room(a);
    else if (a->screen == MODEL_WORKSHOP) {
        renderer_dynamic(&a->renderer, &a->dynamic, false);
        if(a->workshop.surface==0&&((a->workshop.group==4&&a->workshop_model>=8&&
            a->forge_gpu_key==a->workshop_model+1)||(a->workshop.group==5&&a->workshop_model==19&&a->forge_gpu_key==1000)))
            renderer_indexed(&a->renderer,&a->forge_gpu,&a->forge_material);
    }
    else
        draw_world(a, eye, aim, focus);
    if (a->screen != CHARACTER_SELECT && a->screen != MODEL_WORKSHOP && (a->settings.weather||(a->screen==PHOTO&&a->photo.sky)) &&
        (!trial_active(g)||a->screen==PHOTO)) {
        mesh_clear(&a->scratch);
        Vec3 direction=vunit(vsub(aim,eye)), right=vunit(vcross(direction,V3(0,1,0)));
        Vec3 up=vunit(vcross(right,direction));
        climate_particles(&a->scratch, focus, right, sky.weather, g->time, a->low_end);
        climate_ambient_motes(&a->scratch,g,focus,right,up,a->low_end);
        renderer_effects(&a->renderer, &a->scratch);
    }
    double submit_begin=render_clock_ms();
    a->frame_build_ms=(float)(submit_begin-build_begin);
    renderer_ui_begin(&a->renderer);
    double hud_begin=render_clock_ms();
    a->frame_submit_ms=(float)(hud_begin-submit_begin);
    if(a->capture_clean){renderer_ui_end(&a->renderer);return;}
    if(a->screen==PHOTO&&photo_clean(&a->photo)){
        float flash=photo_flash(&a->photo);
        if(!a->photo_capture&&flash>0&&!a->settings.reduced_flashes)rect(a,0,0,1280,720,RGBA(1,1,1,flash));
        renderer_ui_end(&a->renderer);return;
    }
    char buf[160];
    if (a->screen == TITLE || a->screen == EXTRAS)
        rect(a, 0, 0, 1280, 720, RGBA(.20f, .12f, .26f, .18f));
    else if (a->screen == OPTIONS || a->screen == GRAPHICS || a->screen == AUDIO_OPTIONS ||
             a->screen == CONTROLS || a->screen == PAUSE)
        rect(a, 0, 0, 1280, 720, RGBA(.12f, .07f, .19f, .60f));
    if (a->screen == INTRO_CINEMATIC) {
        rect(a,0,0,1280,intro.bars,RGB(.015f,.015f,.025f));
        rect(a,0,720-intro.bars,1280,intro.bars,RGB(.015f,.015f,.025f));
        if(intro.location)center_text(a,0,62,1280,23,intro.location,paper);
        if(intro.subtitle){rect(a,175,606,930,48,RGBA(.035f,.025f,.06f,.70f));story_fit(a,192,620,896,23,intro.subtitle,paper,false);}
        if(intro.title_alpha>.01f){
            Color tint=RGBA(.98f,.89f,.69f,intro.title_alpha);
            story_center(a,0,99,1280,64,"TANUKI",tint,true);
            story_center(a,0,164,1280,30,"and the Quoted Moon",tint,true);
            story_center(a,0,205,1280,19,"THE LANTERN ACCORD",tint,false);
        }
        if(intro.bars>12)txt(a,1022,694,16,"ENTER next / ESC skip",paper);
        rect(a,0,0,1280,720,RGBA(0,0,0,intro.fade));
    } else if (a->screen == PLAY) {
        /* Actual damage events, projected through the same scene camera.
           Fade and drift use the frozen simulation clock. */
        for(int i=0;i<COMBAT_IMPACT_LIMIT;i++){
            const CombatImpact *e=&g->combat.impacts[i];
            bool label=e->kind==COMBAT_LABEL_BLOCK||e->kind==COMBAT_LABEL_WARD||e->kind==COMBAT_LABEL_MIRROR;
            float p=(g->time-e->born)/(label?.9f:e->kind==COMBAT_LABEL_BURN?.7f:.65f);
            if(!e->kind||p<0||p>=1||(!label&&e->damage<.5f))continue;
            Vec3 q=vadd(e->position,V3(0,.45f+1.15f*(1-(1-p)*(1-p)),0));
            const float *v=a->renderer.vp.m;
            float w=v[3]*q.x+v[7]*q.y+v[11]*q.z+v[15];if(w<=.1f)continue;
            float x=(v[0]*q.x+v[4]*q.y+v[8]*q.z+v[12])/w;
            float y=(v[1]*q.x+v[5]*q.y+v[9]*q.z+v[13])/w;
            if(fabsf(x)>.92f||fabsf(y)>.83f)continue;
            char number[20];if(label)snprintf(number,sizeof number,"%s",e->kind==COMBAT_LABEL_BLOCK?"BLOCKED":e->kind==COMBAT_LABEL_WARD?"WARDED":"REFLECTED");
            else snprintf(number,sizeof number,"%.0f",e->damage);
            float alpha=clampf(2.5f*(1-p),0,1),px=(x+1)*640-8*strlen(number),py=(1-y)*360;
            txt(a,px+1.4f,py+1.4f,19,number,RGBA(.18f,.10f,.22f,alpha*.85f));
            txt(a,px,py,19,number,e->kind==COMBAT_LABEL_BURN?RGBA(1,.49f,.13f,alpha):e->kind==COMBAT_LABEL_MIRROR?RGBA(.88f,1,1,alpha):RGBA(1,.87f,.57f,alpha));
        }
        renderer_ui_checkpoint(&a->renderer,1);hud(a);renderer_ui_checkpoint(&a->renderer,8);
        if(trial_is_duel(g)&&!trial_finished(g)){
            TrialRun *d=&g->trial;
            float age=2.4f-d->remaining;
            const char *banner=NULL;float size=74;Color tint=gold;
            if(d->phase==TRIAL_READY){
                if(age<.9f){snprintf(buf,sizeof buf,"ROUND %d",g->wave);banner=buf;size=54;}
                else {banner=age<1.4f?"3":age<1.9f?"2":"1";}
            }else if(d->phase==TRIAL_FIGHT&&g->duel_stats.fight_age<.8f){banner="FIGHT!";tint.a=1-smoothstep(.4f,.8f,g->duel_stats.fight_age);}
            else if(d->phase==TRIAL_KO){banner="K.O.";tint=g->duel_stats.round_won?gold:petal;
                story_center(a,200,340,880,28,g->duel_stats.round_won?"YOU TAKE THE ROUND":"ROUND TO THE RIVAL",cream,true);}
            if(banner){story_center(a,200,242,880,size,banner,tint,true);}
        }
        if(trial_active(g)&&!trial_is_duel(g)&&!trial_finished(g)){
            TrialRun *d=&g->trial;
            if(d->phase==TRIAL_READY||d->phase==TRIAL_REST){
                folio(a,364,266,552,152,cream,15);
                if(d->phase==TRIAL_READY){
                    snprintf(buf,sizeof buf,"WAVE %d",g->wave);
                    story_center(a,364,283,552,32,buf,brush_ink,true);
                    snprintf(buf,sizeof buf,"%d",(int)ceilf(d->remaining));
                    story_center(a,364,331,552,50,buf,brush_ink,true);
                }else{
                    story_center(a,364,282,552,32,"WAVE CLEARED",brush_ink,true);
                    story_center(a,364,332,552,22,d->kind==TRIAL_SIEGE&&d->cleared%3==0?"+3 hearts / +5 Ink / Supplies":"+3 hearts / +5 Ink",brush_ink,false);
                    snprintf(buf,sizeof buf,"Next wave in %d",(int)ceilf(d->remaining));
                    story_center(a,364,375,552,18,buf,brush_ink,false);
                }
            }else if(g->duel_stats.fight_age<.65f){
                story_center(a,344,245,592,57,"FIGHT!",gold,true);
            }
        }
        if (trial_finished(g)) {
            if(trial_is_duel(g)){
                painted_sheet(a,350,245,580,285,cream,15,SKIN_CHARM,false);
                story_center(a,350,258,580,30,"MATCH OVER",brush_ink,true);
                snprintf(buf,sizeof buf,g->trial.phase==TRIAL_WON?"You beat %s.":"%s wins the match.",trial_name(g->trial.kind));
                story_center(a,350,303,580,24,buf,brush_ink,false);
                snprintf(buf,sizeof buf,"Rounds %u - %u  |  Time %.1fs",g->trial.round_wins,g->trial.round_losses,g->trial.elapsed);
                story_center(a,350,345,580,20,buf,brush_ink,false);
                snprintf(buf,sizeof buf,"Hearts lost %.1f  |  Spells cast %u",g->duel_stats.taken/10,g->duel_stats.casts);
                story_center(a,350,375,580,20,buf,brush_ink,false);
                story_center(a,350,420,580,20,g->trial.phase==TRIAL_WON?(g->trial.flawless?"Flawless: not a single heart lost.":"The Moon Dojo applauds."):"Every round is a lesson.",teal,false);
                story_center(a,350,475,580,18,a->mobile?"Tap Retry or Pause":"Enter / R Rematch    Esc Menu",brush_ink,false);
            }else{
            painted_sheet(a,350,220,580,300,cream,15,SKIN_CHARM,false);
            story_center(a,350,236,580,32,"ARENA RESULTS",brush_ink,true);
            snprintf(buf,sizeof buf,"%s: %s",trial_name(g->trial.kind),trial_phase_name(g->trial.phase));
            story_center(a,350,284,580,24,buf,brush_ink,false);
            snprintf(buf,sizeof buf,"%s medal / %u waves",trial_medal_name(g->trial.medal),g->trial.cleared);
            story_center(a,350,326,580,21,buf,brush_ink,false);
            snprintf(buf,sizeof buf,"%d POINTS",g->trial.score);story_center(a,350,361,580,28,buf,teal,true);
            snprintf(buf,sizeof buf,"Time %d:%02d / %s",(int)g->trial.elapsed/60,(int)g->trial.elapsed%60,trial_difficulty_name(g->trial.difficulty));
            story_center(a,350,404,580,19,buf,brush_ink,false);
            TrialScorebook records={0};trial_scorebook_load(&records,"tanuki-trials.dat");
            unsigned best=records.data[g->trial.kind][g->trial.difficulty].best_score;
            snprintf(buf,sizeof buf,"Personal best: %u points",best>(unsigned)g->trial.score?best:(unsigned)g->trial.score);
            story_center(a,350,438,580,18,buf,brush_ink,false);
            story_center(a,350,481,580,17,a->mobile?"Tap Retry or Pause":"Enter / R Rematch   Esc Menu",brush_ink,false);
            }
        }
    } else if (a->screen == TITLE) {
        title_page(a);
        const char *rows[] = {"Continue", "New Game", "Load Game", "Training",
                              "Extras",   "Settings", "Quit"};
        const char *hints[] = {"Return to your last world.",
                               "Begin a new history.",
                               "Choose a saved adventure.",
                               "The Training Grove and Moon Dojo.",
                               "Arena, Sandbox and optional stories.",
                               "Difficulty, display, help and every key.",
                               "Leave the valley."};
        for (int k = 0; k < 7; k++)
            menu_row(a, 70, 242 + k * 48, 470, 48, rows[k], k >= 2 && k <= 5 ? ">" : NULL,
                     k == a->selection);
        wrap(a, 70, 607, 19, 41, hints[a->selection % 7], brush_ink, 2);
        txt(a, 70, 690, 17, a->mobile?"Tap an option":"CLICK / ENTER select", brush_ink);
        if (a->status[0])
            wrap(a, 70, 650, 16, 45, a->status, brush_ink, 1);
    } else if (a->screen == EXTRAS || a->screen == TRAINING_MENU || a->screen == TRIAL_SELECT) {
        if (a->screen == EXTRAS) {
            title_page(a);
            script_text(a, 70, 220, 32, "Extras", brush_ink);
            const char *names[] = {"Arena Trials",
                                   "Waves",
                                   "Creative Sandbox",
                                   "Workshop",
                                   "Mods",
                                   "Cinematic",
                                   "The Colors of the Covenant",
                                   "Lantern Accord",
                                   "The Bell That Remembers",
                                   "Back"};
            for (int k = 0; k < 10; k++)
                menu_row(a, 70, 260 + k * 35, 470, 35, names[k], k == 0 || k == 4 ? ">" : NULL,
                         k == a->selection);
            txt(a, 70, 690, 17, a->mobile?"Tap an option":"CLICK / ENTER select    ESC back", brush_ink);
        } else if (a->screen == TRAINING_MENU) {
            panel(a, 170, 60, 940, 600);
            txt(a, 450, 110, 43, "Training", teal);
            const char *names[] = {"Training Grove", "Moon Dojo", "Back"};
            for (int k = 0; k < 3; k++)
                button(a, 450, 240 + k * 78, 380, 73, names[k], k == a->selection);
            txt(a, 400, 520, 20, "Practice movement, claws, spells and rival duels.", ink);
        } else {
            panel(a, 170, 60, 940, 600);
            txt(a,235,95,42,"Moon Arena",teal);
            TrialScorebook records={0};trial_scorebook_load(&records,"tanuki-trials.dat");
            story_text(a,705,124,18,trial_difficulty_name(a->settings.difficulty),brush_ink,false);
            for (int k = 0; k < 4; k++) {
                button(a, 230, 175 + k * 88, 820, 83, trial_name((TrialKind)k), k == a->selection);
                story_fit(a,250,223+k*88,560,17,trial_description((TrialKind)k),brush_ink,false);
                TrialRecord record=records.data[k][a->settings.difficulty];
                if(record.runs)snprintf(buf,sizeof buf,"%s / %u pts",trial_medal_name(record.medal),record.best_score);
                else snprintf(buf,sizeof buf,"New");
                story_fit(a,825,223+k*88,195,17,buf,brush_ink,false);
            }
            button(a, 230, 527, 820, 83, "Back", a->selection == 4);
        }
    } else if(a->screen==MOD_LESSON_SELECT){
        panel(a,220,35,840,650);txt(a,300,54,34,"ModC Lessons",teal);
        unsigned total=mod_lesson_count(&a->mods->lessons,mod_active_mask(a->mods)),offset=(unsigned)a->mod_lesson_page*8;
        unsigned rows=total>offset?total-offset:0;if(rows>8)rows=8;
        for(unsigned k=0;k<rows;k++){const ModLesson*l=mod_lesson_at(&a->mods->lessons,mod_active_mask(a->mods),offset+k);if(!l)continue;
            snprintf(buf,sizeof buf,"%s %s",mod_text(a,l->title),mod_lesson_completed(&g->mod_lessons,l->id)?"[Done]":"");
            button(a,305,140+k*54,670,49,buf,a->selection==(int)k);}
        if(!rows)txt(a,310,160,24,"No active mod lessons.",ink);
        button(a,305,610,150,42,"Previous",false);button(a,465,610,150,42,"Next",false);button(a,822,610,150,42,"Back",false);
    } else if (a->screen == LESSON_SELECT) {
        panel(a, 220, 35, 840, 650);
        txt(a, 300, 54, 38, "Training Grove", teal);
        if(mod_lesson_count(&a->mods->lessons,mod_active_mask(a->mods)))button(a,789,53,235,44,"Tab / Mod lessons",false);
        button(a, 305, 115, 670, 41, "Play all lessons", a->selection == 0);
        for (int k = 0; k < TRAINING_LESSON_COUNT; k++) {
            snprintf(buf, sizeof buf, "%s  %s", training_lessons[k].title,
                     (a->training.lesson_done & (1u << k)) ? "Done" : "");
            button(a, 305, 161 + k * 46, 670, 41, buf, a->selection == k + 1);
        }
        button(a, 305, 621, 670, 41, "Back", a->selection == TRAINING_LESSON_COUNT + 1);
    } else if (a->screen == RIVAL_SELECT) {
        panel(a, 200, 55, 880, 630);
        txt(a, 260, 85, 40, "Moon Dojo / Rival duels", teal);
        TrialScorebook scores = {0};
        trial_scorebook_load(&scores, "tanuki-trials.dat");
        for (int k = 0; k < 4; k++) {
            TrialKind kind = (TrialKind)(TRIAL_GAMA + k);
            snprintf(buf, sizeof buf, "%s %s", trial_name(kind),
                     trial_rival_unlocked(&scores, kind) ? "" : "(locked)");
            button(a, 260, 170 + k * 90, 760, 83, buf, a->selection == k);
            TrialRecord record=trial_duel_record(&scores,kind);
            if(!record.runs)snprintf(buf,sizeof buf,"%s  |  Not faced yet.",trial_description(kind));
            else if(record.wins)snprintf(buf,sizeof buf,"Won %u, lost %u.  Fastest win %.1fs%s",record.wins,record.runs-record.wins,record.best_time,record.flawless?" / Flawless.":"");
            else snprintf(buf,sizeof buf,"Won 0, lost %u.",record.runs);
            story_fit(a,280,220+k*90,710,16,buf,ink,false);
        }
        button(a, 260, 530, 760, 83, "Back", a->selection == 4);
    } else if (a->screen == TRIAL_LOADOUT) {
        panel(a, 260, 60, 760, 590);
        txt(a,355,90,40,"Choose your magic",teal);
        for (int k=0;k<5;k++){
            button(a,355,165+k*67,570,62,trial_preset_name(k),a->selection==k);
            story_fit(a,375,205+k*67,530,15,trial_preset_description(k),brush_ink,false);
        }
        button(a, 355, 500, 570, 62, "Back", a->selection == 5);
    } else if (a->screen == SAVE_SLOTS || a->screen == LOAD_SLOTS) {
        panel(a, 235, 65, 810, 600);
        txt(a, 320, 92, 40, a->screen == SAVE_SLOTS ? "Save Game" : "Load Game", teal);
        for (int k = 0; k < 4; k++) {
            if (k == 0)
                snprintf(buf, sizeof buf, "Autosave  /  %s",
                         slot_exists(a, k) ? "World available" : "Empty");
            else
                snprintf(buf, sizeof buf, "Slot %d  /  %s", k,
                         slot_exists(a, k) ? "World available" : "Empty");
            button(a, 330, 170 + k * 82, 620, 77, buf, a->selection == k);
        }
        button(a, 330, 498, 620, 77, "Back", a->selection == 4);
        txt(a, 330, 605, 19, a->status, ink);
    } else if (a->screen == SEED_SELECT) {
        panel(a, 380, 145, 520, 450);
        txt(a, 440, 171, 32, "World Generator", teal);
        txt(a, 428, 215, 18, "A shareable eight-digit seed", ink);
        button(a, 520, 245, 240, 43, a->seed_text, true);
        button(a, 520, 300, 240, 45, "Random seed", false);
        button(a, 520, 355, 240, 45, "Generate world", true);
        if (a->mobile) {
            for (int k = 0; k < 10; k++) {
                snprintf(buf, sizeof buf, "%d", k);
                button(a, 425 + (k % 5) * 88, 432 + (k / 5) * 45, 80, 40, buf, false);
            }
            button(a, 520, 532, 240, 40, "Backspace", false);
        } else
            txt(a, 424, 438, 16, "Type seed / Enter to continue / Esc back", ink);
    } else if (a->screen == CHARACTER_SELECT) {
        folio(a, 0, 0, 484, 720, lacquer, 12);
        folio(a, 18, 31, 446, 144, plum, 11);
        txt(a, 48, 54, 24, "THE HALL OF TRAVELERS", cream);
        script_text(a, 48, 99, 37, "CHOOSE YOUR HERO", cream);
        txt(a,48,185,21,"Two paths through the same world.",brush_ink);
        if(a->mode==STORY){const char *names[]={"Gentle","Normal","Fierce"};for(int k=0;k<3;k++)button(a,48+134*k,216,130,38,names[k],a->launch_difficulty==k);}
        menu_row(a, 48, 260, 400, 61, "Tanuki / Poko", NULL, a->selection == 0);
        menu_row(a, 48, 321, 400, 61, "Serpent / Handborn", NULL, a->selection == 1);
        menu_row(a, 48, 382, 400, 61, "Begin journey", ">", false);
        menu_row(a, 48, 443, 400, 48, "Back", NULL, false);
        wrap(a, 48, 510, 22, 33,
             a->selection == 0 ? "A clever wanderer who walks between worlds."
                               : "A Handborn serpent with a long, flexible tail.",
             brush_ink, 4);
        txt(a, 48, 674, 18, "ENTER select / ESC back", brush_ink);
        script_text(a, 740, 602, 32, "TANUKI", cream);
        script_text(a, 1015, 602, 32, "SERPENT", cream);
    } else if (a->screen == GRIMOIRE) {
        draw_workbench(a);
    } else if (a->screen == PATTERNS || a->screen == SPELL_ARCHIVE || a->screen == SPELL_NAME ||
               a->screen == COMPENDIUM) {
        const char *const tabs[] = {"Archive", "Inscribe", "Patterns", "Disciplines"};
        int tab = a->screen == SPELL_ARCHIVE ? 0
                  : a->screen == SPELL_NAME  ? 1
                  : a->screen == PATTERNS    ? 2
                                             : 3;
        book_panel(a);
        book_sigil(a, MANDALA, 135, 86, 20, 3);
        story_fit(a,170,62,438,24,"MOONWRIGHT'S GRIMOIRE",brush_ink,true);
        story_fit(a,170,98,450,13,"Craft, test and keep your own glyph sentences.",brush_ink,false);
        story_text(a,830,67,16,a->editor_school==LOOM?"Margin Weavers":"Covenant Scribes",vermilion,false);
        int used = 0;
        for (int index = 0; index < SPELL_PAGE_COUNT; ++index)
            used += h->spell_page_names[index][0] != 0;
        snprintf(buf, sizeof buf, "%s | %d/%d %s", tanuki_localize(magic_rank_name(g), a->ptbr),
                 used, SPELL_PAGE_COUNT, tanuki_localize("pages", a->ptbr));
        story_text(a,830,95,14,buf,brush_ink,false);
        for (int k = 0; k < 4; ++k)
            book_ribbon(a, k, tabs[k], k == tab);
        book_rule(a, 126, 173, 502);
        book_rule(a, 690, 173, 444);
        School school;
        const char *source = book_source(a, &school);
        const char *title = "", *detail = "";
        static const char *const disciplines[] = {"Covenant Scribes", "Margin Weavers",
                                                  "Kinetics",         "Architectures",
                                                  "Elemental study",  "Skill trees"};
        static const char *const discipline_notes[] = {
            "Read and rewrite existing world clauses. Lawful glyphs act on subjects, properties "
            "and physical limits.",
            "Weave invisible threads into a volume with the portable loom. Field composition is "
            "forbidden by the Covenant.",
            "Study impulse, gravity, momentum and the movement of bodies.",
            "Learn bindings, ward structure and control of matter.",
            "Study flame, mist, lightning and the elements a field can carry.",
            "Each school keeps its own skills and practice. Switch freely, keep all learned "
            "spells."};
        if (tab == 1) {
            txt(a, 136, 190, 28, "Name your current page", ink);
            rounded(a, 136, 233, 484, 48, 5, RGBA(.88f, .76f, .57f, .85f));
            snprintf(buf, sizeof buf, "%s_", a->page_name);
            txt(a, 150, 243, 26, buf, ink);
            txt(a, 136, 296, 18, "Type a name, press Enter to inscribe.", ink);
            txt(a, 136, 348, 18, "CURRENT GLYPH SENTENCE", red);
            wrap(a, 136, 380, 17, 52,
                 *source ? source : "Empty page. Open a pattern or draw your own magic.", ink, 9);
            title = "Current glyph sentence";
        } else {
            int rows = tab == 0 ? 8 : 6;
            bool empty_archive=tab==0&&used==0;
            if(empty_archive) rows=1;
            for (int j = 0; j < rows; ++j) {
                float y = 184 + j * 44;
                int idx = tab == 3 ? j : a->archive_page * rows + j;
                if(tab==2&&idx>=spell_catalogue_count())break;
                School entry_school = MANDALA;
                SpellPattern entry = {0};
                if (tab == 2)
                    entry = spell_catalogue(idx, &entry_school);
                const char *label =
                    tab == 0   ? (h->spell_page_names[idx][0] ? h->spell_page_names[idx] : empty_archive?"No archived spells":"Empty")
                    : tab == 2 ? entry.name
                               : disciplines[j];
                if (tab == 0)
                    entry_school = h->spell_page_school[idx];
                if (idx == a->selection)
                    rounded(a, 124, y, 503, 39, 4, RGBA(.89f, .69f, .43f, .54f));
                book_diamond(a, 141, y + 20, idx == a->selection ? 6 : 3, RGB(.55f, .22f, .20f));
                story_fit(a,157,y+9,345,16,label,brush_ink,false);
                if (tab != 3&&!empty_archive) {
                    const char *tag = entry_school == LOOM ? "Loom" : "Mandala";
                    txt(a, 514, y + 13, 16, tag, RGB(.43f, .30f, .24f));
                }
                book_rule(a, 152, y + 39, 474);
            }
            if ((tab == 0&&!empty_archive) || tab == 2)
                book_button(a, 122, 564, 235, 35, "",
                            a->archive_page >= (tab==2?(spell_catalogue_count()-1)/6:(SPELL_PAGE_COUNT-1)/8) ? "First leaves" : "Next leaves", false);
            if(tab==2){
                book_button(a,370,564,104,35,"","Prev",false);
                snprintf(buf,sizeof buf,"%d/%d",a->archive_page+1,(spell_catalogue_count()+5)/6);
                story_text(a,486,573,16,buf,brush_ink,false);
            }
            if (tab == 0)
                title = h->spell_page_names[a->selection][0] ? h->spell_page_names[a->selection]
                                                             : "No archived spells";
            if (tab == 2) {
                SpellPattern p = spell_catalogue(a->selection, &school);
                title = p.name;
                detail = p.description;
            }
            if (tab == 3) {
                title = disciplines[a->selection];
                detail = discipline_notes[a->selection];
            }
        }
        story_fit(a,690,190,440,20,title,brush_ink,false);
        book_rule(a, 690, 222, 443);
        if (tab == 3) {
            wrap(a, 690, 238, 20, 43, detail, ink, 5);
            bool is_loom = a->selection == 1 || (a->selection > 1 && a->editor_school == LOOM);
            book_sigil(a, is_loom ? LOOM : MANDALA, 1089, 432, 40, 10);
            txt(a, 690, 400, 18, "Switch freely, keep all learned spells.", ink);
            txt(a, 690, 437, 17, "TAB switches schools during play.", ink);
            book_button(a, 688, 502, 446, 36, "T", "Open skill trees", false);
            book_button(a, 688, 549, 446, 42, "ENTER",
                        a->selection < 2 ? "Switch main discipline" : "Open skill trees", true);
        } else {
            txt(a, 690, 231, 15, "GLYPH SENTENCE", RGB(.56f, .33f, .18f));
            int leaves = book_leaf_count(source),
                at = a->compendium_page < leaves ? a->compendium_page : leaves - 1;
            char line[46];
            for (int k = 0; k < at * BOOK_NAME_LINES && *source; ++k)
                book_preview_line(&source, line);
            const char *page = source;
            for (int k = 0; k < BOOK_NAME_LINES && *source; ++k) {
                book_preview_line(&source, line);
                syntax_line(a, 690, 252 + 17 * k, line, true);
            }
            book_sigil(a, school, 1089, 282, 36, (unsigned)strlen(page));
            snprintf(buf, sizeof buf, "%s %d / %d", tanuki_localize("Leaf", a->ptbr), at + 1,
                     leaves);
            if(*page) txt(a,690,325,17,buf,ink);
            else story_fit(a,690,350,440,14,"Inscribe a page or load a pattern to start.",brush_ink,false);
            if (leaves > 1) {
                book_button(a, 1017, 320, 54, 25, "<", "", false);
                book_button(a, 1080, 320, 54, 25, ">", "", false);
            }
            if (*a->status)
                wrap(a, 690, 352, 17, 56, a->status, ink, 2);
            else if (*detail)
                wrap(a, 690, 352, 17, 57, detail, ink, 2);
            book_button(a, 688, 414, 218, 34, "Ctrl+C", "Copy spell", false);
            book_button(a, 916, 414, 218, 34, "Ctrl+V", "Paste spell", false);
            if (tab == 0 && h->spell_pages[a->selection][0])
                for (int k = 0; k < 5; ++k) {
                    snprintf(buf, sizeof buf, "F%d", k + 1);
                    book_button(a, 691 + 88 * k, 455, 80, 35, buf, "Bind",
                                h->spell_slots[k][0] != 0);
                }
            book_button(a, 688, 502, 446, 36, "T", "Test on a copy of the world", false);
            book_button(a, 688, 549, 446, 42, "ENTER",
                        tab == 1   ? "Inscribe page"
                        : tab == 2 ? (school == LOOM ? "Open in loom" : "Open in mandala")
                                   : "Edit archived spell",
                        true);
        }
        txt(a, 122, 611, 17,
            tab == 3 ? "Main disciplines switch freely; specializations retain rank and practice."
                     : "Copy a spell code to share; paste a code to review it in the spell editor.",
            ink);
        book_rule(a, 122, 629, 1020);
        txt(a, 122, 643, 15,
            "TAB switch   UP/DOWN select   LEFT/RIGHT leaf   F1-F5 bind   DEL remove", ink);
        book_button(a, 1000, 633, 134, 34, "ESC", "Back", false);
    } else if (a->screen == SKILLS) {
        draw_skill_tree(a);
    } else if (a->screen == PAUSE) {
        panel(a,360,70,560,585);
        story_center(a,360,93,560,36,"PAUSED",vermilion,true);
        bool living = g->mode == STORY && !a->side;
        const char *rows[] = {"Resume",
                              "Grimoire",
                              "Inventory",
                              "Civilizations",
                              "Options",
                              living ? "Save world" : "Return to adventure",
                              living ? "Training" : "Leave mode",
                              "Extras",
                              "Title menu"};
        for (int k = 0; k < (living ? 9 : 7); k++)
            menu_row(a,400,140+k*39,480,39,rows[k],NULL,k==a->selection);
        snprintf(buf, sizeof buf, "Seed %08u", g->seed);
        story_text(a,400,590,15,buf,brush_ink,false);
        story_text(a,400,621,16,"CLICK / ENTER select   ESC resume",brush_ink,false);
    } else if (a->screen == CONTROLS) {
        hud_controls_screen(a);
    } else if (a->screen == OPTIONS || a->screen == GRAPHICS || a->screen == AUDIO_OPTIONS) {
        panel(a, 360, 45, 560, 626);
        Settings *t = &a->settings;
        story_center(a,360,62,560,34,"THE MOON WAITS",vermilion,true);
        story_text(a, 400, 108, 26,
                    a->screen == OPTIONS         ? "Settings"
                    : a->screen == GRAPHICS      ? "Graphics"
                    : a->screen == AUDIO_OPTIONS ? "Audio"
                                                 : "Controls",
                    vermilion,true);
#define OPT(...) tanuki_localize((__VA_ARGS__), a->ptbr)
        const char *on = OPT(t->minimap ? "On" : "Off");
        char items[11][90] = {{0}};
        int count = 5;
        if (a->screen == OPTIONS) {
            count = 11;
            snprintf(items[0], 90, OPT("Difficulty: %s"),
                     OPT((const char *[]){"Gentle", "Normal", "Fierce"}[a->options_back==PAUSE&&g->mode==STORY?game_adventure_difficulty(g):a->options_back==PAUSE&&trial_active(g)?g->trial.difficulty:t->difficulty]));
            snprintf(items[1], 90, OPT("Screen shake: %s"), OPT(t->shake ? "On" : "Off"));
            snprintf(items[2], 90, OPT("Dialogue speed: %s"),
                     OPT((const char *[]){"Slow", "Normal", "Fast", "Instant"}[t->dialogue_speed]));
            snprintf(items[3], 90, OPT("Mini-map: %s"), on);
            snprintf(items[4], 90, OPT("Language: %s"),
                     OPT(t->language ? "Português (Brasil)" : "English"));
            snprintf(
                items[5], 90, OPT("HUD layout: %s"),
                OPT((const char *[]){"Automatic", "Exploration", "Combat", "Programmer"}[t->hud]));
            snprintf(items[6], 90, "Graphics");
            snprintf(items[7], 90, "Audio");
            snprintf(items[8], 90, OPT("HUD detail: %s"),
                     OPT((const char *[]){"Compact", "Full", "Minimal"}[t->hud_detail]));
            snprintf(items[9], 90, "Controls");
            snprintf(items[10], 90, "Back");
        } else if (a->screen == GRAPHICS) {
            snprintf(items[0], 90, OPT("Graphics quality: %s"),
                     OPT((const char *[]){"Low-end", "Performance", "Balanced",
                                          "Quality"}[t->graphics]));
            snprintf(items[1], 90, OPT("Frame-rate meter: %s"), OPT(t->meter ? "On" : "Off"));
            snprintf(items[2], 90, OPT("Weather: %s"), OPT(t->weather ? "On" : "Off"));
            snprintf(items[3], 90, OPT("Reduced flashes: %s"),
                     OPT(t->reduced_flashes ? "On" : "Off"));
            snprintf(items[4], 90, "Back");
        } else if (a->screen == AUDIO_OPTIONS) {
            snprintf(items[0], 90, OPT("Master volume: %d%%"), t->master);
            snprintf(items[1], 90, OPT("Music: %d%%"), t->music);
            snprintf(items[2], 90, OPT("Ambience: %d%%"), t->ambience);
            snprintf(items[3], 90, OPT("Sound effects: %d%%"), t->effects);
            snprintf(items[4], 90, "Back");
        }
        for (int k = 0; k < count; k++) {
            char *value = strstr(items[k], ": ");
            if (value) {
                *value = 0;
                value += 2;
            }
            menu_row(a, 400, option_row_y(a->screen, k), 480, a->screen == OPTIONS ? 34 : 41,
                     items[k], value?value:((a->screen==OPTIONS&&(k==6||k==7||k==9))?">":NULL), k == a->selection);
        }
        if (a->screen == OPTIONS) {
            story_text(a,400,151,13,"GAME",brush_ink,false);
            story_text(a,400,option_row_y(OPTIONS,3)-19,13,"DISPLAY",brush_ink,false);
            story_text(a,400,option_row_y(OPTIONS,8)-19,13,"HELP",brush_ink,false);
        }
        story_text(a,400,612,15,"The valley as the Scribe wrote it.",brush_ink,false);
        story_text(a,400,642,16,"CLICK / ENTER select   ESC back",brush_ink,false);
#undef OPT
    } else if (a->screen == CREATIVE_TOOLS) {
        panel(a, 255, 25, 770, 668);
        txt(a, 320, 50, 38, "Creative Sandbox", teal);
        char labels[12][80];
        snprintf(labels[0], 80, "Infinite Ink: %s", g->creative.infinite_ink ? "On" : "Off");
        snprintf(labels[1], 80, "Invulnerability: %s", g->creative.invulnerable ? "On" : "Off");
        snprintf(labels[2], 80, "Pause creature AI: %s", g->creative.ai_paused ? "On" : "Off");
        snprintf(labels[3], 80, "Climate: %s", creative_climate_name(g));
        snprintf(labels[4], 80, "Colour: %s", g->creative.colour ? "Restored" : "Blank");
        snprintf(labels[5], 80, "Flight: %s", g->creative_flight ? "On" : "Off");
        snprintf(labels[6], 80, "Spawn creatures / bodies (%u/40)", g->creative.spawn_count);
        snprintf(labels[7], 80, "Clear placed objects");
        snprintf(labels[8], 80, "Reset spells and physical effects");
        snprintf(labels[9], 80, "Demolish nearest building");
        snprintf(labels[10], 80, "Advance civilization one turn");
        snprintf(labels[11], 80, "Back");
        for (int k = 0; k < 12; k++)
            button(a, 320, 100 + k * 47, 640, 42, labels[k], k == a->selection);
    } else if (a->screen == CREATIVE_SPAWN) {
        panel(a, 280, 35, 720, 650);
        txt(a, 350, 62, 35, a->creative_spawn_group ? "Place physical bodies" : "Spawn creatures",
            teal);
        txt(a, 350, 108, 18, "Tab switches catalogue", ink);
        const char *actors[] = {"Imp",   "Lantern Moth", "Redactor", "Great Asterisk",
                                "Shell", "Wisp",         "Wolf",     "Deer",
                                "Fox",   "Hawk",         "Back"};
        const char *objects[] = {"Lantern", "Sprout", "Stone", "Log", "Water", "Ember", "Crate", "Barrel", "Pot", "Back"};
        for (int k = 0; k < (a->creative_spawn_group ? 10 : 11); k++)
            button(a, 350, 135 + k * 49, 580, 44, a->creative_spawn_group ? objects[k] : actors[k],
                   k == a->selection);
    } else if (a->screen == PHOTO) {
        panel(a,16,596,1248,108);
        snprintf(buf,sizeof buf,"PHOTO MODE     Filter: %s     Sky: %s     Pose: %s     Lens: %d deg",
            photo_filter_name(a->photo.filter),photo_sky_name(a->photo.sky),a->photo.cast_pose?"cast":"stand",(int)lroundf(a->photo.fov*180/LEAF_PI));
        txt(a,28,604,20,buf,gold);
        txt(a,28,634,17,"ARROWS orbit   W S zoom   R F aim up/down   Z X lens   SHIFT fine",ink);
        txt(a,28,658,17,"TAB filter   T sky   V pose   H hide this panel   ENTER or SPACE take the picture",ink);
        snprintf(buf,sizeof buf,"ESC or P put the camera away     Photographs taken: %u",a->photo.count);
        txt(a,28,682,17,buf,ink);
    } else if (a->screen == MODEL_WORKSHOP) {
        WorkshopView *w = &a->workshop;
        folio(a, 0, 0, 560, 720, lacquer, 13);
        script_text(a, 50, 32, 55, "WORKSHOP", brush_ink);
        rect(a, 50, 94, 460, 2, brush_ink);
        txt(a, 50, 116, 16, "SUBJECT", brush_ink);
        const char *subject = w->group == 6 ? workshop_sculpt_name(a->workshop_model) : w->group == 5 ? workshop_unit_name(a->workshop_model) : w->group == 4 ? workshop_forge_name(a->workshop_model) : w->group == 3 ? workshop_resident_name(a->workshop_model) : w->group == 2 ? (a->workshop_model == 0 ? "Stone lantern / lit" : "Stone lantern / unlit") : w->group == 1 && a->mods->model_count
                                  ? a->mods->models[a->workshop_model].id
                                  : workshop_species_name((Species)a->workshop_model);
        const char *labels[] = {"Group", "Subject", "Surface", "Pose", "Outfit",
                                "Light", "Measure", "Turn",    "Back"};
        const char *outfits[] = {"Current", "Plain", "Traveler"};
        const char *values[] = {w->group==6 ? "Game sculpts" : w->group==5 ? "Unit library" : w->group==4 ? "Model Forge" : w->group==3 ? "Residents" : w->group == 2 ? "Atelier" : w->group == 1 ? "Mods" : "Native",
                                subject,
                                workshop_surface_name(w->surface),
                                workshop_pose_name(w->pose),
                                outfits[w->outfit],
                                workshop_light_name(w->light),
                                workshop_overlay_name(w->overlay),
                                w->spin ? "Turning" : "Still",
                                NULL};
        for (int k = 0; k < 9; k++)
            menu_row(a, 50, 145 + k * 45, 460, 45, labels[k], values[k], a->selection == k);
        const char *hints[] = {"Browse creatures, residents, Atelier, Model Forge, unit library and mods.",
                               "Each subject is drawn on a plain stage.",
                               "Compare the generated mesh with any Leaf surface recipe.",
                               "Compare locomotion and combat poses.",
                               "Try outfits without changing your saved equipment.",
                               "Compare studio, daylight, dusk and moonlight.",
                               "Measure the actual emitted mesh.",
                               "Hold the subject still or orbit.",
                               "Return to Extras."};
        wrap(a, 50, 592, 20, 40, hints[a->selection % 9], brush_ink, 3);
        txt(a, 50, 686, 16, "UP/DOWN choose   LEFT/RIGHT change   ESC back", brush_ink);
        if (w->overlay) {
            folio(a, 930, 24, 326, w->overlay == 3 ? 245 : 150, cream, 10);
            txt(a, 946, 36, w->group>=4?18:23, subject, brush_ink);
            snprintf(buf, sizeof buf, "%zu triangles", w->triangles);
            txt(a, 946, 73, 20, buf, brush_ink);
            snprintf(buf, sizeof buf, "%zu welded vertices", w->topology.welded_vertices);
            txt(a, 946, 101, 17, buf, brush_ink);
            Vec3 size = vsub(w->high, w->low);
            snprintf(buf, sizeof buf, "%.2f x %.2f x %.2f", size.x, size.y, size.z);
            txt(a, 946, 128, 18, buf, brush_ink);
            if (w->overlay == 3) {
                txt(a, 946, 159, 17, w->topology.watertight ? "WATERTIGHT" : "OPEN / NONMANIFOLD",
                    brush_ink);
                snprintf(buf, sizeof buf, "Boundary %zu | nonmanifold %zu",
                         w->topology.boundary_edges, w->topology.nonmanifold_edges);
                txt(a, 946, 189, 16, buf, brush_ink);
                snprintf(buf, sizeof buf, "Components %zu | Euler %lld", w->topology.components,
                         (long long)w->topology.euler);
                txt(a, 946, 215, 16, buf, brush_ink);
            }
        }
    } else if (a->screen == MAP) {
        rect(a, 0, 0, 1280, 720, RGBA(.08f, .03f, .10f, .78f));
        folio(a, 111, 48, 1059, 627, cream, 12);
        txt(a, 143, 62, 35, "The Kindred Atlas", brush_ink);
        snprintf(buf, sizeof buf, "%.0f%% %s", 100 * deeds_chart_fraction(g),
                 tanuki_localize("charted", a->ptbr));
        txt(a, 149, 107, 16, buf, brush_ink);
        folio(a, 128, 124, 502, 484, cream, 9);
        folio(a, 646, 124, 508, 484, cream, 9);
        map(a, ATLAS_X, ATLAS_Y, ATLAS_SPAN, ATLAS_SPAN, true);
        txt(a, 664, 138, 27, "WAYSTONES", brush_ink);
        txt(a, 664, 165, 16, "Discover villages and restore shrines to travel.", brush_ink);
        Waystone stones[1 + SHRINE_COUNT + TOWN_COUNT];
        int count = atlas_waystones(g, stones), start = atlas_row_start(a->selection, count);
        for (int k = start; k < count && k < start + ATLAS_ROWS; ++k) {
            float y = 193 + (k - start) * 33;
            if (k == a->selection)
                rounded(a, 657, y, 484, 29, 6, RGB(.89f, .69f, .43f));
            book_diamond(a, 670, y + 15, 4, k == a->selection ? atlas_gold : RGB(.59f, .43f, .33f));
            txt(a, 685, y + 3, 20, stones[k].name, brush_ink);
            book_rule(a, 670, y + 29, 460);
        }
        book_button(a, 657, 540, 484, 34, "ENTER", "Travel to selected waystone", true);
        txt(a, 664, 580, 14, "Square: ruin | Gold: quest | Teal: treasure | Red: foe", brush_ink);
        if (g->mode == SANDBOX)
            txt(a, 147, 626, 17, "Click the atlas to travel in Creative.", brush_ink);
        else if (g->notice_time > 0)
            wrap(a, 146, 625, 17, 83, g->notice, brush_ink, 2);
        book_button(a, 997, 624, 156, 41, "ESC", "Close", false);
    } else if (a->screen == LEDGER) {
        folio(a,80,35,1120,650,cream,12);
        txt(a,110,54,32,"Living Civilizations",brush_ink);
        if(a->ledger_research){
            txt(a,112,110,23,"Workshops and research",brush_ink);
            for(int k=0;k<TOWN_COUNT;k++){txt(a,112,156+k*68,20,town_defs[k].name,brush_ink);
                community_research_status(g,k,buf,sizeof buf);wrap(a,112,185+k*68,18,99,buf,brush_ink,1);}
        }else{
            txt(a,116,112,17,"Settlement",brush_ink);txt(a,342,112,17,"People",brush_ink);txt(a,425,112,17,"Food",brush_ink);txt(a,521,112,17,"Tools",brush_ink);
            for(int i=0;i<TOWN_COUNT;i++){
                Town *v=&g->towns[i];float y=146+i*56;
                if(i==a->ledger_town)rounded(a,105,y,506,50,5,RGBA(.89f,.69f,.43f,.54f));
                txt(a,116,y+5,19,town_defs[i].name,brush_ink);txt(a,116,y+29,12,economy_status(g,i),v->hunger>=CIVIC_FAMINE||v->destroyed?red:teal);
                snprintf(buf,sizeof buf,"%d",v->population);txt(a,348,y+11,20,buf,brush_ink);
                snprintf(buf,sizeof buf,"%d",v->food);txt(a,434,y+11,20,buf,brush_ink);
                snprintf(buf,sizeof buf,"%d",v->tools);txt(a,530,y+11,20,buf,brush_ink);book_rule(a,116,y+51,478);
            }
            int t=(int)clampf(a->ledger_town,0,TOWN_COUNT-1);const Town *v=&g->towns[t];const TownEconomy *e=&g->economy[t];
            folio(a,630,100,545,480,cream,8);
            story_fit(a,650,120,504,25,town_defs[t].name,brush_ink,true);
            story_fit(a,650,155,504,15,town_defs[t].sector,brush_ink,false);book_rule(a,650,183,500);
            snprintf(buf,sizeof buf,"Harvest %d   /   Fed %d of %d",e->produced,e->fed,e->need);txt(a,651,195,19,buf,brush_ink);
            snprintf(buf,sizeof buf,"Deficit %d   /   Hunger %d",e->deficit,v->hunger);txt(a,651,226,19,buf,v->hunger?red:teal);
            snprintf(buf,sizeof buf,"Food received %d   |   sent %d",e->received_food,e->sent_food);txt(a,651,258,18,buf,brush_ink);
            snprintf(buf,sizeof buf,"In transit: %d food   %d tools",economy_incoming(g,t,false),economy_incoming(g,t,true));txt(a,651,287,18,buf,brush_ink);
            snprintf(buf,sizeof buf,"Tools produced %d   used %d",e->made_tools,e->used_tools);txt(a,651,316,18,buf,brush_ink);
            snprintf(buf,sizeof buf,"Lost shipments: %u food, %u tools",e->lost_food,e->lost_tools);txt(a,651,345,18,buf,brush_ink);
            char suppliers[128];economy_suppliers(g,t,suppliers,sizeof suppliers);snprintf(buf,sizeof buf,"Food supply: %s",suppliers);story_fit(a,651,374,504,16,buf,brush_ink,false);
            snprintf(buf,sizeof buf,"Displaced %u   Sheltered %u   Waiting %u",e->displaced,e->resettled,e->refugees);story_fit(a,651,414,504,17,buf,brush_ink,false);
            snprintf(buf,sizeof buf,"Travelers out %d  /  Incoming %d  /  Lost %u",refugee_in_transit(g,t,false),refugee_in_transit(g,t,true),e->deaths);txt(a,651,443,17,buf,brush_ink);
            snprintf(buf,sizeof buf,"Army %d   Weapons %d   Armor %d",v->army,v->weapons,v->armor);txt(a,651,476,18,buf,brush_ink);
            snprintf(buf,sizeof buf,"Trust %+d   Suspicion %d   %s",v->trust,g->terrain->reference_grid?community_source_suspicion(g,t):v->suspicion,city_tier(v->population));story_fit(a,651,512,504,17,buf,brush_ink,false);
            const TownResearch *stocks=&g->polity.research[t];
            snprintf(buf,sizeof buf,"Warehouse timber %u  /  Stone %u",stocks->wood,stocks->stone);txt(a,112,507,15,buf,brush_ink);
            snprintf(buf,sizeof buf,"Grove %u/%u  /  Quarry %u/%u",g->resources[2*t].stock,g->resources[2*t].capacity,g->resources[2*t+1].stock,g->resources[2*t+1].capacity);txt(a,112,526,15,buf,brush_ink);
            snprintf(buf,sizeof buf,"Wildlife: %u births / %u migrations",g->ecology.births,g->ecology.migrations);txt(a,112,546,15,buf,brush_ink);
        }
        book_button(a,740,630,230,50,"TAB",a->ledger_research?"Census":"Research",false);
        book_button(a,1015,630,165,50,"ESC","Close",true);
    } else if (a->screen == RAIL_MENU) {
        folio(a,235,90,810,545,cream,14);
        story_text(a,275,112,30,"Road of Brass",brush_ink,true);
        story_text(a,275,153,17,rail_stations[a->rail_from].name,teal,false);
        book_rule(a,275,183,725);
        for(int k=0,row=0;k<3;k++){
            if(g->terrain->reference_grid&&k==a->rail_from)continue;
            const char *block=railway_ticket_block(g,a->rail_from,k);
            float y=220+row*80;
            painted_sheet(a,300,y,680,60,RGB(.89f,.78f,.63f),7,SKIN_WOVEN,!block);
            snprintf(buf,sizeof buf,"%d. %s",++row,rail_stations[k].name);story_text(a,316,y+8,20,buf,brush_ink,false);
            story_text(a,316,y+34,14,block?block:"Board connection",block?vermilion:teal,false);
            story_text(a,860,y+15,17,g->mode==SANDBOX?"Free":"5 mon",brush_ink,false);
        }
        int line=a->rail_from==2?1:a->rail_from;RailTrainPose train=railway_train_pose(&a->railway.routes[line],g->time+line*28,0);
        snprintf(buf,sizeof buf,"Line %d  /  %s",line+1,train.stopped?"At a platform":"In service");
        story_text(a,300,482,17,buf,brush_ink,false);
        story_text(a,300,515,14,g->terrain->reference_grid?"Travel by human-engineered rail; no spellcasting.":"Human-engineered railway. Trust and open borders required.",brush_ink,false);
        book_button(a,900,565,100,50,"ESC","Close",false);
    } else if(a->screen==STORY_CARD){
        const OpeningStoryCard *card=&opening_story_cards[a->story_card_kind];const char *page=opening_card_page(a);
        unsigned pages=0;while(pages<5&&card->pages[pages])pages++;
        source_story_panel(a,card->title,page,a->story_card_page+1,pages,a->story_card_kind==2?"I":NULL);
    } else if(a->screen==CAMPAIGN_COMPLETE){
        panel(a,235,120,810,480);
        const char *title=g->pilgrimage.witness?"The Bell That Remembers":g->pilgrimage.accord?"The Lantern Accord":"A World of Color";
        story_center(a,260,151,760,38,title,teal,true);
        snprintf(buf,sizeof buf,"%u/%u completed. The valley remains open.",pilgrimage_route_length(&g->pilgrimage),pilgrimage_route_length(&g->pilgrimage));
        center_text(a,290,230,700,23,buf,ink);
        button(a,350,355,580,70,"Keep Exploring",a->selection==0);
        button(a,350,430,580,70,"Return to Title",a->selection==1);
    } else if (a->screen == WITNESS_CHOICE) {
        panel(a, 235, 120, 810, 480);
        txt(a, 290, 155, 38, "The Bell That Remembers", teal);
        wrap(a, 290, 222, 24, 63, "What shall become of the memories held within the bell?", ink,
             3);
        button(a, 350, 350, 580, 70, "Keep their names", a->selection == 0);
        story_text(a,350,326,17,"Preserve the two scribes' covenant. +3 praise and 18 mon.",brush_ink,false);
        button(a, 350, 425, 580, 70, "Grant the witness rest", a->selection == 1);
        story_text(a,350,507,17,"The record remains in your journal. +1 maximum ink and 18 mon.",brush_ink,false);
    } else if (a->screen == MOD_SHOP) {
        rect(a, 0, 0, 1280, 720, RGBA(.02f, .05f, .07f, .48f));
        folio(a, 160, 86, 960, 550, lacquer, 16);
        stamp(a, 205, 129, 23, false);
        script_text(a, 244, 102, 38, "Merchant's Teapot", brush_ink);
        snprintf(buf, sizeof buf, "%d mon", h->coins);
        txt(a, 845, 120, 24, buf, brush_ink);
        rect(a, 184, 166, 912, 1, brush_ink);
        txt(a, 200, 181, 17, "STOCK", brush_ink);
        txt(a, 759, 181, 17, "ITEM DETAILS", brush_ink);
        if(a->source_shop_active){
            snprintf(buf,sizeof buf,"%d mon / %u praise",h->coins,g->deeds.praise);txt(a,790,145,18,buf,brush_ink);
            for(int k=0;k<SOURCE_SHOP_COUNT;k++){
                const SourceShopOffer *o=source_shop_offer(k);
                const char *block=source_shop_blocker(g,k);
                snprintf(buf,sizeof buf,"%d %s  |  %s",source_shop_price(g,k),o->praise?"praise":"mon",block?"Locked":"Available");
                menu_row(a,184,211+k*58,542,58,o->name,buf,k==a->selection);
            }
            const SourceShopOffer *o=source_shop_offer(a->selection);
            folio(a,750,211,344,283,cream,10);
            if(o){script_text(a,766,230,26,o->name,brush_ink);book_rule(a,766,264,312);
                wrap(a,766,280,21,29,o->description,brush_ink,6);
                const char *block=source_shop_blocker(g,a->selection);
                snprintf(buf,sizeof buf,"Purchased: %u / %u",g->source_shop_bought[a->selection],o->limit);
                txt(a,766,420,19,buf,brush_ink);wrap(a,766,450,16,33,block?block:"Ready to purchase",brush_ink,2);
                button(a,750,509,344,40,"ENTER / Buy selected",block==NULL);}
            wrap(a,184,555,17,48,g->notice,brush_ink,1);
            button(a,930,587,165,40,"ESC Leave",false);
        }else{
        int count = mod_shop_count(a);
        for (int k = 0; k < count; k++) {
            const ModOffer *o =
                mod_find_offer(a->mods, g, 3.5f, a->mod_shop_page * MOD_SHOP_ROWS + k);
            int stock = mod_offer_remaining(g, o);
            snprintf(buf, sizeof buf, stock ? "%d mon / %d left" : "Sold out", o->price, stock);
            menu_row(a, 184, 211 + k * 58, 542, 58, o->label, buf, k == a->selection);
        }
        folio(a, 750, 211, 344, 283, cream, 10);
        if (count && a->selection < count) {
            const ModOffer *o =
                mod_find_offer(a->mods, g, 3.5f, a->mod_shop_page * MOD_SHOP_ROWS + a->selection);
            script_text(a, 766, 230, 31, o->label, brush_ink);
            rect(a, 766, 264, 312, 1, brush_ink);
            wrap(a, 766, 280, 21, 29, o->description, brush_ink, 6);
            snprintf(buf, sizeof buf, "Price: %d mon", o->price);
            txt(a, 766, 450, 19, buf, brush_ink);
            button(a, 750, 509, 344, 40, "ENTER / Buy selected", true);
        }
        wrap(a, 750, 555, 17, 34, g->notice, brush_ink, 1);
        button(a, 184, 584, 140, 42, "Previous", false);
        button(a, 335, 584, 140, 42, "Next", false);
        button(a, 930, 587, 165, 40, "ESC Leave", false);
        }
    } else if(a->screen==MOD_STORY){
        ModStoryView v;if(mod_story_view(&a->mods->stories,mod_active_mask(a->mods),g,&g->mod_story,&v)){
            if(!v.conversation&&!v.nchoices)source_story_panel(a,mod_text(a,v.title),mod_text(a,v.text),v.page,v.count,NULL);
            else{rect(a,0,0,1280,720,RGBA(.02f,.06f,.08f,.74f));folio(a,170,75,940,610,cream,17);
            story_fit(a,235,101,810,35,mod_text(a,v.title),brush_ink,true);
            story_fit(a,235,148,810,23,mod_text(a,v.speaker),teal,false);book_rule(a,235,184,810);
            dialogue_wrap(a,255,207,22,67,mod_text(a,v.text),brush_ink,8);
            if(a->dialogue_reveal>=dialogue_length(a,mod_text(a,v.text))){
                for(unsigned k=0;k<v.nchoices;k++)button(a,265,430+k*43,750,40,mod_text(a,v.choice[k]),a->selection==(int)k);
                if(!v.nchoices)button(a,815,610,200,44,"Enter / Continue",true);
            }else button(a,815,610,200,44,"Enter / Reveal",true);
            snprintf(buf,sizeof buf,"Page %u / %u",v.page,v.count);txt(a,245,625,17,buf,ink);
            button(a,490,610,185,44,"Esc / Cancel",false);}
        }
    } else if (a->screen == PILGRIMAGE_DIALOGUE || a->screen == MOD_DIALOGUE ||
               a->screen == FOLK_DIALOGUE) {
        const PilgrimageStage *stage = pilgrimage_dialogue_stage(&g->pilgrimage);
        if(a->screen==PILGRIMAGE_DIALOGUE && stage && pilgrimage_dialogue_is_story(&g->pilgrimage)) {
            story_page(a,stage);
        } else {
        folio(a,110,458,1060,227,RGB(.96f,.84f,.72f),15);
        const char *speaker = a->screen == FOLK_DIALOGUE  ? (a->source_talk.count?a->source_talk.lines[a->folk_line].speaker:named_folk[a->folk_dialogue].name)
                              : a->screen == MOD_DIALOGUE ? mod_text(a,a->mod_dialogue->name)
                              : pilgrimage_dialogue_speaker(&g->pilgrimage);
        petal_seal(a,149,492,21);
        story_text(a,188,471,25,speaker,brush_ink,true);
        txt(a, 188, 500, 15, "Conversation", brush_ink);
        if (a->screen == PILGRIMAGE_DIALOGUE) {
            snprintf(buf, sizeof buf, "%u / %u", (unsigned)g->pilgrimage.page,pilgrimage_dialogue_count(&g->pilgrimage));
            txt(a, 1063, 482, 18, buf, brush_ink);
        }else if(a->screen==FOLK_DIALOGUE&&a->source_talk.count){snprintf(buf,sizeof buf,"%d / %u",a->folk_line+1,a->source_talk.count);txt(a,1063,482,18,buf,brush_ink);}
        book_rule(a,132,516,1016);
        const char *line = a->screen == FOLK_DIALOGUE
                               ? (a->source_talk.count?a->source_talk.lines[a->folk_line].text:named_folk[a->folk_dialogue].lines[a->folk_line])
                           : a->screen == MOD_DIALOGUE ? mod_text(a,a->mod_dialogue->text)
                                                       : pilgrimage_dialogue(&g->pilgrimage);
        dialogue_wrap(a,143,536,20,72,line,brush_ink,5);
        if (a->screen == MOD_DIALOGUE && mod_find_offer(a->mods, g, 3.5f, 0))
            button(a, 835, 645, 160, 36, "Tab / Goods", false);
        button(a, 1010, 645, 135, 36,
               a->dialogue_reveal < dialogue_length(a, line) ? "Enter Reveal" : "Enter Next",
               false);
        }
    } else if(a->screen==FORTRESS_MENU){
        int id=a->visiting_fortress;const FortressState *f=&g->conquest.sites[id];
        panel(a,220,55,840,610);
        txt(a,264,79,34,conquest_name(id),teal);
        snprintf(buf,sizeof buf,"%s  |  Holder: %s",conquest_phase(g,id),conquest_faction(f->owner));
        txt(a,264,127,21,buf,ink);
        snprintf(buf,sizeof buf,"Challenger: %s   |   Your pledge: %s",conquest_faction(f->challenger),conquest_faction(g->conquest.pledge));
        txt(a,264,157,18,buf,ink);
        snprintf(buf,sizeof buf,"Ward %u/100  |  Claim %u/100  |  Unrest %u/100",f->ward,f->claim,f->unrest);
        txt(a,264,187,19,buf,ink);
        rounded(a,264,217,352,12,5,brush_ink);rounded(a,264,217,352*f->ward/100.f,12,5,conquest_color(f->owner));
        rounded(a,652,217,352,12,5,brush_ink);rounded(a,652,217,352*f->claim/100.f,12,5,conquest_color(f->challenger));
        snprintf(buf,sizeof buf,"Standing %u  |  Turn %u  |  Claims %u  |  Ward cooldown %u",f->support,g->conquest.turn,g->conquest.captures,f->cooldown);
        txt(a,264,244,16,buf,ink);
        const char *labels[]={"Pledge to the keeper","Join or declare a rival challenge","Channel glyph into claim (1 Ink)",
            "Renew the keeper's ward (1 Ink)","Negotiate an accord (5 mon)","Remain independent","Return to the valley"};
        for(int k=0;k<7;k++)button(a,350,279+k*45,580,40,labels[k],a->selection==k);
        wrap(a,264,600,17,80,g->notice,ink,2);
    } else if (a->screen == FRONT_MENU) {
        panel(a, 235, 70, 810, 580);
        txt(a, 290, 95, 38, community_front_name(a->visiting_front), teal);
        txt(a, 290, 150, 25, community_front_phase(g, a->visiting_front), ink);
        int animal, human;
        community_front_towns(a->visiting_front, &animal, &human);
        snprintf(buf, sizeof buf, "%s / %s  |  Your purse: %d mon", town_defs[animal].name,
                 town_defs[human].name, h->coins);
        txt(a, 290, 205, 22, buf, ink);
        const char *labels[] = {"Aid animal forces (8 mon)", "Aid human forces (8 mon)",
                                "Negotiate a truce (5 mon)", "Leave"};
        for (int k = 0; k < 4; k++)
            button(a, 350, 285 + k * 65, 580, 60, labels[k], a->selection == k);
        wrap(a, 290, 580, 18, 70, g->notice, ink, 2);
    } else if (a->screen == ARTIFACT_MENU) {
        panel(a, 235, 70, 810, 580);
        txt(a, 290, 95, 38, "Artifact Workshop", teal);
        txt(a, 290, 155, 25, town_defs[a->visiting_town].name, ink);
        txt(a, 290, 213, 21,
            community_artifact_powered(g, a->visiting_town)
                ? "Prewritten seals power the human workshop."
                : "Workshop inactive or without sealed Ink.",
            ink);
        const char *labels[] = {"Operate imported artifact", "Craft equipment", "Leave"};
        for (int k = 0; k < 3; k++)
            button(a, 350, 330 + k * 70, 580, 65, labels[k], a->selection == k);
        txt(a, 290, 585, 20, g->notice, ink);
    } else if (a->screen == DIALOGUE) {
        Creature *c = &g->creatures[a->talking_to];
        bool source_social=g->terrain->reference_grid&&!a->training_talk&&a->resident_intro_count;
        bool social=source_social?(a->resident_social_phase==1||a->resident_social_phase==2):
            (!a->training_talk && a->dialogue_reveal >= dialogue_length(a, a->dialogue));
        if(social&&source_social){
            folio(a,110,389,1060,302,RGB(.96f,.84f,.72f),16);petal_seal(a,149,421,21);
            story_text(a,188,401,24,resident_name(c),brush_ink,true);
            snprintf(buf,sizeof buf,"%s / %s",resident_job(c),resident_temperament(c));txt(a,188,431,16,buf,brush_ink);
            snprintf(buf,sizeof buf,"%s %+d",resident_rank(c),c->relation);txt(a,885,406,21,buf,c->relation<0?red:teal);
            rounded(a,885,431,242,7,2,brush_ink);rounded(a,885,431,242*clampf((c->relation+50)/150.f,0,1),7,2,teal);book_rule(a,132,453,1016);
            bool stance=a->resident_social_phase==2;
            const char *hub[]={a->resident_shop_open?"Trade / finish":"Say goodbye","Get to know them",
                (c->merit&4)?"Favor completed":c->favor?(resident_source_favor_ready(g,c)?"Complete favor":"Review favor"):"Ask how to help",
                "Give a thoughtful gift","Discuss the two peoples"};
            const char *hub_detail[]={"Return to the village.",c->last_chat_day==(int)(g->time/120.f)?"Talked today.":"Listen to their story.",
                (c->merit&4)?"They remember your help.":resident_source_favor_label(c,false),
                resident_source_favor_label(c,true),c->social_stance?"Your choice is remembered.":"Take a position on the old conflict."};
            const char *opts[]={"Back","We can heal the road together","Your village should stand apart","Forget the past"};
            const char *details[]={"No position chosen.","Local +3 / other village +2","Local +5 / other village -6","Local -4 / friendship -8"};
            if(stance)txt(a,145,460,16,"The old conflict still shapes both peoples' lives.",brush_ink);
            for(int k=0;k<(stance?4:5);k++){
                float y=(stance?500:470)+36*k;
                painted_sheet(a,140,y,1000,32,RGB(.93f,.79f,.67f),6,SKIN_PAPER,k==a->selection);
                snprintf(buf,sizeof buf,"%d",k+1);story_text(a,154,y+8,16,buf,brush_ink,false);
                story_fit(a,187,y+6,545,19,stance?opts[k]:hub[k],brush_ink,false);
                story_fit(a,752,y+8,375,15,stance?details[k]:hub_detail[k],brush_ink,false);
            }
            center_text(a,140,665,1000,15,"UP / DOWN select    ENTER choose    1-5 shortcuts    ESC leave",brush_ink);
        } else if (social) {
            folio(a,110,389,1060,302,RGB(.96f,.84f,.72f),16);
            petal_seal(a,149,421,21);
            story_text(a,188,401,24,resident_name(c),brush_ink,true);
            snprintf(buf, sizeof buf, "%s / %s / %s", life_can_work(g,c)?resident_job(c):"Child", resident_temperament(c),
                     c->handborn ? "Handborn" : "Firstborn");
            txt(a, 188, 431, 16, buf, brush_ink);
            snprintf(buf, sizeof buf, "%s  %+d", resident_rank(c), c->relation);
            txt(a, 885, 406, 21, buf, brush_ink);
            rounded(a, 885, 431, 242, 7, 2, brush_ink);
            rounded(a, 885, 431, 242 * clampf((c->relation + 50) / 150.f, 0, 1), 7, 2, teal);
            book_rule(a,132,453,1016);
            dialogue_wrap(a,145,458,17,100,a->dialogue,brush_ink,1);
            const char *actions[] = {"1 Talk",          "2 Gift",           "3 Request favor",
                                     "4 Fulfill favor", "5 Bridge divides", "6 Take sides",
                                     "7 Dismiss"};
            for(int k=0;k<7;k++){
                float x=140+(k%2)*510,y=485+(k/2)*39;
                painted_sheet(a,x,y,490,36,RGB(.93f,.79f,.67f),6,SKIN_PAPER,k==a->selection);
                story_text(a,x+14,y+10,16,actions[k],brush_ink,false);
            }
            txt(a, 140, 664, 16, "UP/DOWN choose    ENTER select    ESC leave", brush_ink);
        } else {
            folio(a,110,458,1060,227,RGB(.96f,.84f,.72f),15);
            petal_seal(a,149,492,21);
            story_text(a,188,471,25,a->training_talk?"Bunbuku":resident_name(c),brush_ink,true);
            snprintf(buf, sizeof buf, "%s / %s", a->training_talk ? "Teacher" : resident_job(c),
                     resident_temperament(c));
            story_text(a,188,495,13,buf,brush_ink,false);
            if(!a->training_talk){snprintf(buf,sizeof buf,"%s %+d",resident_rank(c),c->relation);story_text(a,900,465,14,buf,vermilion,false);}
            book_rule(a,132,516,1016);
            dialogue_wrap(a,143,536,20,84,a->dialogue,brush_ink,4);
            story_text(a,720,655,14,"ENTER reveal or continue",brush_ink,false);
        }
        button(a, 1010, 650, 135, 36, "ESC Leave", false);
    } else if (a->screen == MARKET) {
        /* Woven market folio, same layout and trade semantics as the Lisp original. */
        const Color cloth=RGB(.89f,.80f,.65f), inner=RGB(.89f,.78f,.63f);
        const Color muted=RGB(.33f,.23f,.27f), trade_gold=RGB(.52f,.24f,.14f);
        int town=a->visiting_town;
        bool buy=a->market_buy;
        rect(a,0,0,1280,720,RGBA(.16f,.09f,.20f,.51f));
        painted_sheet(a,94,48,1092,626,cloth,16,SKIN_WOVEN,false);
        snprintf(buf,sizeof buf,"%s Market",town_defs[town].name);
        story_text(a,124,68,26,buf,brush_ink,true);
        story_text(a,124,105,13,market_profile_name(town),muted,false);
        snprintf(buf,sizeof buf,"Your purse: %d mon",h->coins);
        story_text(a,700,70,16,buf,trade_gold,false);
        int trust=g->towns[town].trust;
        const char *standing=trust>=50?"Honored":trust>=25?"Trusted":trust>=10?"Familiar":trust<0?"Distrusted":"Stranger";
        snprintf(buf,sizeof buf,"%s (%+d)   %d%% discount",tanuki_localize(standing,a->ptbr),trust,market_discount(g,town));
        story_text(a,700,99,13,buf,muted,false);
        book_rule(a,122,137,1030);
        for(int k=0;k<2;k++){
            int x=122+258*k;bool selected=(k==0)==buy;
            painted_sheet(a,x,156,248,38,inner,6,SKIN_WOVEN,selected);
            story_text(a,x+13,167,16,k?"SELL MATERIALS":"BUY GOODS",brush_ink,false);
        }
        snprintf(buf,sizeof buf,"%s local renewal %ds",tanuki_localize(season_name(season_at(g->time)),a->ptbr),market_restock_seconds(g));
        story_text(a,702,166,13,buf,muted,false);
        const char *headings[]={"GOODS","STOCK","BAG","MON"};
        const int columns[]={138,420,492,570};
        for(int k=0;k<4;k++)story_text(a,columns[k],205,12,headings[k],muted,false);
        int count=market_row_count(town,buy);
        const Color item_colors[]={ochre,RGB(.42f,.60f,.91f),ochre,RGB(.62f,.60f,.48f),RGB(.33f,.78f,.88f),RGB(.94f,.70f,.29f),RGB(.46f,.73f,.30f),cream,RGB(.58f,.35f,.66f),RGB(.50f,.59f,.66f)};
        for(int k=0;k<count;k++){
            TradeItem item=market_row_item(town,buy,k);float y=226+k*48;
            painted_sheet(a,124,y,520,43,inner,6,SKIN_WOVEN,k==a->selection);
            book_diamond(a,142,y+20,7,item_colors[item]);
            story_fit(a,158,y+7,250,16,market_item_name(item),brush_ink,false);
            story_text(a,158,y+25,11,market_role_name(town,item),muted,false);
            snprintf(buf,sizeof buf,"%d",market_stock(g,town,item));story_text(a,433,y+12,15,buf,muted,false);
            snprintf(buf,sizeof buf,"%d",market_held(g,item));story_text(a,505,y+12,15,buf,brush_ink,false);
            snprintf(buf,sizeof buf,"%d",market_price(g,town,item,buy));story_text(a,580,y+12,16,buf,trade_gold,false);
        }
        painted_sheet(a,680,209,473,388,inner,10,SKIN_WOVEN,false);
        if(count&&a->selection<count){
            TradeItem item=market_row_item(town,buy,a->selection);
            story_text(a,704,227,22,market_item_name(item),brush_ink,false);
            story_text(a,704,263,14,market_role_name(town,item),trade_gold,false);
            book_rule(a,702,290,425);
            snprintf(buf,sizeof buf,"Buy %d mon",market_price(g,town,item,true));story_text(a,704,309,16,buf,brush_ink,false);
            int sell=market_price(g,town,item,false);
            if(sell)snprintf(buf,sizeof buf,"Sell %d mon",sell);else snprintf(buf,sizeof buf,"Not purchased from travelers");
            story_text(a,704,337,16,buf,brush_ink,false);
            wrap(a,704,376,17,46,market_supply(g,town,item),brush_ink,2);
            snprintf(buf,sizeof buf,"On the road: %d units",market_incoming(g,town,item));
            story_text(a,704,424,14,buf,trade_gold,false);
            snprintf(buf,sizeof buf,"Merchant purse: %d mon",market_purse(g,town));story_text(a,704,450,14,buf,trade_gold,false);
            const char *blocked=market_block(g,town,item,buy);
            if(!blocked)snprintf(buf,sizeof buf,"%s one for %d mon.",buy?"Purchase":"Sell",market_price(g,town,item,buy));
            wrap(a,704,482,17,45,blocked?blocked:buf,blocked?vermilion:brush_ink,2);
            painted_sheet(a,710,551,418,40,inner,7,SKIN_WOVEN,!blocked);
            story_text(a,720,563,15,"ENTER",trade_gold,false);story_text(a,785,563,15,buy?"Buy one":"Sell one",brush_ink,false);
        }
        story_fit(a,124,605,1005,15,g->notice_time>0?g->notice:"Local supply and demand change prices. Carry exports to another village.",brush_ink,false);
        book_rule(a,122,629,1030);
        story_text(a,124,643,13,"TAB buy/sell    ARROWS browse    CLICK select    ENTER trade",muted,false);
        painted_sheet(a,1000,633,132,34,inner,6,SKIN_WOVEN,false);
        story_text(a,1011,643,14,"ESC Leave",brush_ink,false);
    } else if (a->screen == FAITH) {
        panel(a, 230, 100, 820, 570);
        txt(a, 300, 130, 38, faith_name(a->visiting_town), teal);
        txt(a, 300, 190, 26, faith_tradition(a->visiting_town), ink);
        txt(a, 300, 270, 22, "An offering costs 3 mon and brings a local blessing.", ink);
        snprintf(buf, sizeof buf, "Devotion: %d", g->towns[a->visiting_town].devotion);
        txt(a, 300, 325, 24, buf, ink);
        wrap(a, 300, 405, 20, 55, g->notice, ink, 3);
        button(a, 300, 435, 360, 48,
               h->patron_faith == a->visiting_town + 1 ? "Chosen patron" : "Follow this faith",
               true);
        button(a, 690, 435, 270, 48, "No patron", false);
        button(a, 300, 535, 360, 55, "Make offering", true);
        button(a, 780, 535, 200, 55, "Close", false);
    } else if (a->screen == INVENTORY || a->screen == CRAFT || a->screen == OUTFIT) {
        rect(a, 0, 0, 1280, 720, RGBA(.08f, .05f, .11f, .60f));
        painted_sheet(a,94,48,1092,626,RGB(.89f,.80f,.63f),16,SKIN_WOVEN,false);
        story_text(a,122,65,28,"SCRIBE'S SATCHEL",vermilion,true);
        snprintf(buf, sizeof buf, "Rank %d  |  %d XP  |  %d mon", gear_rank(h), h->gear_xp,
                 h->coins);
        txt(a, 650, 70, 21, buf, brush_ink);
        const char *tabs[]={"Supplies","Loadout","Crafting","Materials"};
        int active=a->screen==CRAFT?2:a->screen==OUTFIT?1:a->inventory_tab==3?3:0;
        for(int k=0;k<4;++k) {
            float x=127+254*k;
            painted_sheet(a,x,119,244,38,k==active?paint_mix(cream,ochre,.35f):lacquer,7,SKIN_WOVEN,k==active);
            story_fit(a,x+12,128,220,16,tabs[k],brush_ink,false);
        }
        painted_sheet(a,112,166,548,428,paint_mix(cream,lacquer,.45f),8,SKIN_WOVEN,false);
        painted_sheet(a,675,166,493,428,paint_mix(cream,lacquer,.45f),8,SKIN_WOVEN,false);
        button(a, 1000, 634, 133, 34, "ESC Back", false);
        txt(a, 122, 643, 16, "TAB switch    ARROWS browse    CLICK select    ENTER use", brush_ink);
        if(a->screen==INVENTORY&&a->inventory_tab!=3) {
            const char *names[]={"Rice balls","Ink pots","Brush","Charm","Wrap","Gathering"};
            const char *defaults[]={"Ordinary brush","No charm","Bare fur"};
            const char *equipped[3];
            for(int k=0;k<3;++k) equipped[k]=h->equipped[k]?gear_recipes[h->equipped[k]-1].name:defaults[k];
            for(int k=0;k<6;++k) {
                float y=179+40*k;const char *value;
                if(k<2) {snprintf(buf,sizeof buf,"x%d",k?h->pots:h->rice);value=buf;}
                else value=k<5?equipped[k-2]:">";
                if(k==a->selection) painted_sheet(a,126,y,516,35,paint_mix(cream,ochre,.35f),7,SKIN_WOVEN,true);
                else book_rule(a,140,y+35,486);
                book_diamond(a,142,y+17,5,ochre);
                story_fit(a,159,y+9,250,16,names[k],brush_ink,false);
                float vw=fminf(190,story_width(value,13));
                story_fit(a,626-vw,y+10,vw,13,value,brush_ink,false);
            }
            int sel=a->selection<0||a->selection>5?0:a->selection;
            story_text(a,699,184,20,names[sel],brush_ink,false);
            book_rule(a,697,217,444);
            story_text(a,699,231,13,"FIELD NOTES",vermilion,false);
            const char *notes[]={"Recover health. X also uses a rice ball while exploring.","Restore ink. Z also uses an ink pot while exploring.","The brush carries your glyphs.","Charms improve your magic and protection.","Wraps protect and support the wanderer.","Gather resources from biomes, shops and creatures."};
            wrap(a,699,255,19,43,notes[sel],brush_ink,4);
            book_rule(a,697,408,444);story_text(a,699,420,13,"ACTIVE LOADOUT",vermilion,false);
            for(int k=0;k<3;++k) {story_text(a,699,444+20*k,13,names[k+2],brush_ink,false);story_fit(a,810,444+20*k,310,13,equipped[k],brush_ink,false);}
            GearStats stats=gear_stats(h);
            snprintf(buf,sizeof buf,"Spell +%.0f   Claw +%.0f   Guard +%.0f",stats.spell,stats.claw,stats.guard);
            story_fit(a,699,512,431,13,buf,brush_ink,false);
            book_button(a,700,549,425,38,"ENTER",sel<2?"Use supply":sel<5?"Open loadout":"Open materials",true);
        } else if(a->screen==INVENTORY) {
            for(int k=0;k<MATERIAL_COUNT;++k) {
                snprintf(buf,sizeof buf,"%d / 99",h->materials[k]);
                menu_row(a,132,179+k*40,500,40,material_names[k],buf,false);
            }
            story_text(a,699,184,20,"Field materials",brush_ink,false);
            book_rule(a,697,217,444);
            wrap(a,699,240,20,43,"Gather materials in different biomes and trade with villagers. Crafted gear improves spells and claws.",brush_ink,5);
        } else if (a->screen == CRAFT) {
            for (int k = 0; k < RECIPE_COUNT; k++)
                menu_row(a, 132, 179 + k * 29, 500, 29, gear_recipes[k].name,
                         k < RICE_BALL && h->owned_gear & (1u << k) ? "Owned" : NULL,
                         k == a->selection);
            const Recipe *r = &gear_recipes[a->selection];
            txt(a, 699, 184, 30, r->name, brush_ink);
            rect(a, 697, 217, 444, 1, brush_ink);
            wrap(a, 699, 240, 21, 45, r->description, brush_ink, 3);
            snprintf(buf, sizeof buf, "Rank %d / %d mon", r->rank, r->price);
            txt(a, 699, 310, 20, buf, brush_ink);
            int line = 0;
            for (int k = 0; k < MATERIAL_COUNT; k++)
                if (r->materials[k]) {
                    snprintf(buf, sizeof buf, "%s: %d / %d", material_names[k], h->materials[k],
                             r->materials[k]);
                    txt(a, 699, 346 + line++ * 23, 18, buf, brush_ink);
                }
            button(a,700,549,425,38,g->terrain->reference_grid&&g->mode==STORY?"ENTER / Craft selected":"ENTER / Craft and equip",true);
        } else {
            int count=loadout_count(g),pitch=count==12?29:36;
            for(int k=0;k<count;k++){
                int id=loadout_item(g,k),slot=id<0?-id-1:gear_recipes[id].slot;
                bool equipped=h->equipped[slot]==(id<0?0:id+1);
                menu_row(a,132,179+k*pitch,500,pitch,id<0?source_loadout_names[slot]:gear_recipes[id].name,
                     equipped?"Equipped":id<0||(h->owned_gear&(1u<<id))?"Owned":"Locked",k==a->selection);
            }
            GearStats stats = gear_stats(h);
            txt(a, 699, 184, 28, "Active loadout", brush_ink);
            snprintf(buf, sizeof buf, "Spell +%.0f | Claws +%.0f | Guard +%.0f", stats.spell,
                     stats.claw, stats.guard);
            txt(a, 699, 215, 18, buf, brush_ink);
            const char *slots[]={"Headwear","Neckwear","At the hip"};
            for(int k=0;k<3;k++){
                story_text(a,700,270+k*52,15,slots[k],vermilion,false);
                story_text(a,700,292+k*52,18,hero_outfit_name(k,h->outfit[k]),brush_ink,false);
            }
            book_button(a,700,549,425,38,"RIGHT","Open wardrobe",true);
        }
        wrap(a, 122, 607, 17, 100, g->notice, brush_ink, 1);
    } else if(a->screen==WARDROBE) {
        Color cloth=RGB(.89f,.80f,.65f);
        painted_sheet(a,0,0,560,720,cloth,9,SKIN_WOVEN,false);
        story_text(a,50,60,43,"WARDROBE",vermilion,true);
        book_rule(a,50,112,440);
        const char *slots[]={"Headwear","Neckwear","At the hip","Back"};
        for(int k=0;k<4;k++){
            float y=144+k*50;
            if(k==a->selection)painted_sheet(a,38,y,466,32,RGB(.91f,.80f,.64f),7,SKIN_WOVEN,true);
            else book_rule(a,60,y+29,430);
            story_text(a,57,y+7,18,slots[k],brush_ink,false);
            if(k<3){
                const char *value=hero_outfit_name(k,h->outfit[k]);
                snprintf(buf,sizeof buf,k==a->selection?"< %s >":"%s",value);
                float w=fminf(260,story_width(buf,16));
                story_text(a,489-w,y+9,16,buf,brush_ink,false);
            }
        }
        const char *descriptions[]={"The leaf every tanuki wears; it glows when a spell is cast. Other headwear is earned through deeds.","Scarves and bells are rewards from the deeds ledger. Try on everything you have earned.","A gourd, paper lantern or travelling light accompanies the wanderer.","Return to your equipment and supplies."};
        wrap(a,50,365,21,42,descriptions[a->selection%4],brush_ink,5);
        if(a->selection<3){
            story_text(a,50,490,14,"STILL TO EARN",vermilion,false);
            int row=0;
            for(int k=0;k<hero_outfit_count(a->selection);k++)
                if(!deeds_outfit_unlocked(g,a->selection,k))story_text(a,56,517+row++*22,16,hero_outfit_name(a->selection,k),brush_ink,false);
            if(!row) story_text(a,56,517,16,"All earned.",brush_ink,false);
        }
        story_text(a,50,676,14,"UP / DOWN choose   LEFT / RIGHT try on   ESC back",brush_ink,false);
    } else if (a->screen == MOD_SPELLS) {
        panel(a, 75, 38, 1130, 650);
        txt(a, 120, 63, 34, "Imported ModC spells", teal);
        int n = 0;
        for (int k = 0; k < a->mods->count; k++) {
            ModMetadata *m = &a->mods->mods[k];
            if (!m->enabled)
                continue;
            for (int j = 0; j < m->spell_count && n < 10; j++, n++) {
                ModSpell *s = &a->mods->spells[m->spell_first + j];
                snprintf(buf, sizeof buf, "%s / %s", s->id, s->school == LOOM ? "Loom" : "Mandala");
                button(a, 150, 150 + n * 46, 950, 40, buf, false);
            }
        }
        button(a, 1030, 630, 190, 50, "Back", true);
    } else if (a->screen == MOD_LORE) {
        panel(a, 95, 75, 1090, 570);
        if (a->mod_lore) {
            txt(a, 135, 110, 37, mod_text(a,a->mod_lore->name), teal);
            wrap(a, 135, 180, 25, 68, mod_text(a,a->mod_lore->text), ink, 10);
        }
        button(a, 985, 565, 160, 50, "Close", true);
    } else if (a->screen == ACHIEVEMENTS) {
        panel(a, 60, 45, 1160, 635);
        txt(a, 90, 65, 36, "Deeds of the Ledger", teal);
        int num=deeds_count(g);float width=num>20?370:555;
        for(int k=0;k<num;k++){
            float xx=95+(k/10)*width,yy=125+(k%10)*47;
            const DeedDef *def=deeds_definition(g,k);
            snprintf(buf,sizeof buf,"%s  %s",deeds_earned(g,(DeedId)k)?"*":"-",def->title);
            story_fit(a,xx,yy,width-12,20,buf,deeds_earned(g,(DeedId)k)?teal:ink,false);
            story_fit(a,xx+8,yy+22,width-20,14,def->description,ink,false);
        }
        button(a, 1030, 620, 160, 48, "Back", true);
    } else if (a->screen == LORE_VIEW) {
        panel(a, 65, 40, 1150, 650);
        LorePage page = landmarks_lore_page(g,a->lore_selection);
        txt(a, 105, 65, 32, "Fragments of the Moon Scribe", teal);
        txt(a, 105, 140, 40, page.title, ink);
        wrap(a, 105, 225, 27, 70, page.text, ink, 11);
        snprintf(buf, sizeof buf, "%d / %d fragments discovered", landmarks_lore_count(g),
                 landmarks_lore_total(g));
        txt(a, 105, 590, 22, buf, teal);
        txt(a, 105, 630, 19, "Left / Right turn page    Esc close", ink);
        button(a, 1020, 625, 170, 55, "Close", true);
    } else if (a->screen == JOURNAL) {
        book_panel(a);
        story_text(a,126,56,12,"POKO'S FIELD JOURNAL",brush_ink,false);
        for (int k=0;k<JOURNAL_TAB_COUNT;k++) {
            float tab_width=1032.f/JOURNAL_TAB_COUNT,x=122+tab_width*k;
            story_fit(a,x+5,80,tab_width-9,17,journal_tab_name(k),k==a->journal_tab?vermilion:brush_ink,false);
            if(k==a->journal_tab) rect(a,x+4,98,tab_width-12,1.5f,vermilion);
        }
        book_rule(a,126,111,1010);
        int count=a->journal_tab==JOURNAL_HISTORY?journal_history_count(g,a->history_filter):journal_count(g,a->mods,a->journal_tab);
        if(a->journal_tab==JOURNAL_REPUTATION&&g->terrain->reference_grid)source_reputation_journal(a);
        else if (count > 0) {
            int chosen = (int)clampf(a->selection, 0, count - 1),
                start = (int)clampf(chosen - 6, 0, count > 13 ? count - 13 : 0);
            for (int k = 0; k < 13 && k + start < count; k++) {
                JournalEntry item;
                if (a->journal_tab==JOURNAL_HISTORY?journal_history_entry(g,a->history_filter,k+start,&item):journal_entry(g,a->mods,a->journal_tab,k+start,&item))
                    menu_row(a, 136, 148 + 34 * k, 490, 33, item.title, item.complete ? "*" : NULL,
                             k + start == chosen);
            }
            JournalEntry item;
            if (a->journal_tab==JOURNAL_HISTORY?journal_history_entry(g,a->history_filter,chosen,&item):journal_entry(g,a->mods,a->journal_tab,chosen,&item)) {
                txt(a, 680, 146, 18, journal_tab_name(a->journal_tab), brush_ink);
                float label_size = 36;
                float label_width =
                    ui_handwriting_width(&a->renderer, sy(a, label_size), item.title);
                if (label_width > sx(a, 452))
                    label_size *= sx(a, 452) / label_width;
                story_fit(a,680,172,452,20,item.title,brush_ink,false);
                rect(a, 680, 216, 452, 1, brush_ink);
                if (a->journal_tab == JOURNAL_MAP) {
                    map(a, 746, 228, 300, 300, true);
                    button(a, 680, 548, 440, 42, "Open Kindred Atlas", true);
                } else
                    wrap(a, 680, 236, 22, 40, item.detail, brush_ink, 10);
                if(a->journal_tab==JOURNAL_MAGIC&&chosen>=12&&chosen<=14)
                    book_button(a,680,548,440,42,"CAST",item.title,item.complete);
                if (a->journal_tab == JOURNAL_DEEDS) {
                    snprintf(buf, sizeof buf, "Casts %u | foes %u | praise %u", g->deeds.casts,
                             g->deeds.foes, g->deeds.praise);
                    txt(a, 680, 540, 17, buf, brush_ink);
                }
            }
        } else
            txt(a, 145, 153, 22, "Nothing recorded yet.", brush_ink);
        if(a->journal_tab==JOURNAL_HISTORY){
            snprintf(buf,sizeof buf,"Filter: %s",chronicle_filter_name(a->history_filter));
            book_button(a,680,553,440,42,"F",buf,false);
        }
        txt(a, 126, 643, 16, "LEFT / RIGHT tabs    UP / DOWN browse    J / ESC close", brush_ink);
        button(a, 1000, 634, 133, 34, "ESC Back", false);
    } else if (a->screen == MODS) {
        rect(a, 0, 0, 1280, 720, RGBA(.02f, .01f, .06f, .85f));
        painted_sheet(a,88,42,1104,636,lacquer,13,SKIN_LACQUER,false);
        story_center(a,88,62,1104,35,"MODS",vermilion,true);
        story_center(a,88,109,1104,17,"Installed mods and creator credits",brush_ink,false);
        painted_sheet(a,116,142,460,446,lacquer,9,SKIN_LACQUER,false);
        painted_sheet(a,598,142,566,446,lacquer,9,SKIN_LACQUER,false);
        int n = a->mods->count, start = (int)clampf(a->selection - 4, 0, n > 9 ? n - 9 : 0);
        for (int k = 0; k < 9 && start + k < n; k++) {
            const ModMetadata *m = &a->mods->mods[start + k];
            painted_sheet(a,127,153+k*47,437,43,lacquer,6,SKIN_LACQUER,a->selection==start+k);
            story_fit(a,141,158+k*47,410,18,m->id,m->enabled?RGB(.19f,.40f,.26f):brush_ink,false);
            snprintf(buf, sizeof buf, "v%s | %s", m->version,
                     m->author[0] ? m->author : "Not declared");
            story_text(a,141,180+k*47,12,buf,brush_ink,false);
        }
        if (n) {
            const ModMetadata *m = &a->mods->mods[a->selection];
            story_fit(a,620,154,520,22,m->id,vermilion,true);
            snprintf(buf, sizeof buf, "v%s | API %d | %s", m->version, m->api,
                     m->enabled ? "ENABLED" : "DISABLED");
            txt(a, 620, 188, 19, buf, brush_ink);
            const char *keys[]={"Author","Contributors","License","Project URL"};
            const char *values[]={m->author,m->contributors,m->license,m->url};
            for(int k=0;k<4;k++){
                snprintf(buf,sizeof buf,"%s: %s",keys[k],values[k][0]?values[k]:"Not declared");
                story_fit(a,620,213+k*19,520,15,buf,brush_ink,false);
            }
            wrap(a,620,295,18,52,m->description,brush_ink,5);
            snprintf(buf,sizeof buf,"%d models / %d spells / %d quests",m->model_count,m->spell_count,m->quest_count);
            story_text(a,620,478,15,buf,brush_ink,false);
            button(a, 620, 541, 310, 40, m->enabled ? "ENTER / Disable" : "ENTER / Enable", true);
        } else
            txt(a, 620, 165, 22, "No mods installed", brush_ink);
        snprintf(buf, sizeof buf, "%d / %d", n ? a->selection + 1 : 0, n);
        txt(a, 130, 600, 19, buf, brush_ink);
        txt(a, 130, 637, 18, "UP/DOWN browse   LEFT/RIGHT page   ENTER toggle", brush_ink);
        button(a, 1010, 625, 180, 50, "ESC Back", false);
    }
    if(a->screen==PLAY||a->screen==GRIMOIRE)source_law_alert(a);
    if(a->mobile&&a->screen!=PLAY&&a->screen!=TITLE){
        TouchTarget t=touch_back_target();
        rounded(a,t.x,t.y+3,t.w,t.h,15,RGBA(.06f,.035f,.09f,.52f));
        rounded(a,t.x,t.y,t.w,t.h,15,RGBA(.16f,.10f,.20f,.94f));
        story_center(a,t.x+5,t.y+18,t.w-10,18,"< Back",cream,true);
    }
    if(a->recovering_spell){
        rect(a,0,0,1280,720,RGBA(.08f,.04f,.13f,.78f));
        rounded(a,180,152,920,428,20,RGBA(.98f,.9f,.72f,.99f));
        story_center(a,205,184,870,30,"INK BLOT / RESTART",vermilion,true);
        wrap(a,215,240,21,72,a->spell_recovery.message,brush_ink,5);
        snprintf(buf,sizeof buf,"Staged Ink: %.1f   |   Recovery %u / 32",a->spell_recovery.pending_ink,a->spell_recovery.attempts);
        story_center(a,205,330,870,18,buf,brush_ink,false);
        if(a->spell_recovery.expression){
            button(a,462,375,80,42,"-1",false);button(a,738,375,80,42,"+1",false);
            snprintf(buf,sizeof buf,"Value %.0f",a->recovery_number);story_center(a,545,385,190,20,buf,brush_ink,false);
        }
        button(a,215,432,200,55,"R / Retry",true);
        button(a,432,432,200,55,"S / Skip",false);
        if(a->spell_recovery.expression){button(a,649,432,200,55,"U / Substitute",false);button(a,866,432,200,55,"B / Self",false);}
        button(a,510,500,260,55,"ESC / Dismiss spell",false);
    }
    renderer_ui_end(&a->renderer);
    a->frame_hud_ms=(float)(render_clock_ms()-hud_begin);
}
