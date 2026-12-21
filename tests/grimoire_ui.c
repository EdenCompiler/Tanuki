/* SDL/GL integration: exercise the real input/update/render path. */
#include "../Leaf-gl/sdl_compat.h"
#include "../Tanuki/app.h"
#include "../Tanuki/patterns.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int width = 1280, height = 720;
static void press(App *a, int key, bool control) {
    Input in = {0};
    in.pressed[key] = true;
    in.down[KEY_CTRL] = control;
    app_update(a,&in,1.f/60);
}
static void click(App *a,int x,int y) {
    Input in={.mx=x,.my=y,.click=true};
    app_update(a,&in,1.f/60);
}
static void draw(App *a,const char *filename) {
    app_render(a,width,height);
    if (filename)
        assert(renderer_capture(&a->renderer,filename));
}
int main(int argc,char **argv) {
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window *win=SDL_CreateWindow("Grimoire UI test",0,0,width,height,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(win);
    SDL_GLContext gl=SDL_GL_CreateContext(win);
    assert(gl);
    App *a=calloc(1,sizeof *a);
    assert(a&&app_init(a,SDL_GL_GetProcAddress,"/tmp/tanuki-grimoire-ui-save",false));
    app_start(a,SANDBOX,TANUKI,12345678);
    a->low_end=true;
    press(a,KEY_F1,false);
    assert(a->screen==GRIMOIRE);
    draw(a,argc>1?argv[1]:NULL);
    /* Clear, search the real catalogue, write a glyph, undo, restore. */
    click(a,1190,635);assert(!a->source[0]);
    click(a,100,482);Input query={0};snprintf(query.text,sizeof query.text,"inscribe");
    app_update(a,&query,1.f/60);assert(a->palette_focus&&!strcmp(a->palette_query,"inscribe"));
    press(a,KEY_ENTER,false);assert(!strcmp(a->source,"inscribe "));
    click(a,690,695);assert(!a->source[0]);
    click(a,845,695);assert(!strcmp(a->source,"inscribe "));
    app_editor_paste(a,MANDALA,"inscribe Lantern\nradiance of nearest-lantern becomes 1");
    draw(a,NULL);assert(a->editor_check_valid);
    float ink=a->game.hero.ink;click(a,70,696);assert(a->editor_trial_ran&&a->game.hero.ink==ink);
    click(a,300,457);assert(a->palette_tab==PALETTE_RECIPES);
    click(a,100,506);assert(!strcmp(a->source,spell_recipe(MANDALA,0)));
    press(a,KEY_TAB,false);assert(a->editor_school==LOOM);
    app_editor_paste(a,LOOM,"warp 2 2 2 thread ");
    click(a,28,457);click(a,80,512);assert(strstr(a->source,"wind"));
    press(a,KEY_TAB,false);assert(a->editor_school==MANDALA);
    click(a,966,635);
    assert(a->screen==PATTERNS);
    click(a,135,580);
    assert(a->selection==6);
    School school;
    assert(!strncmp(app_spell_clipboard_source(a,&school),"warp",4)&&school==LOOM);
    click(a,135,580);assert(a->selection==12);
    draw(a,NULL);Spell spell;SpellError error;
    assert(spell_compile(MANDALA,app_spell_clipboard_source(a,&school),&spell,&error)&&school==MANDALA);
    press(a,KEY_DOWN,false);assert(a->selection==13);
    draw(a,NULL);assert(spell_compile(LOOM,app_spell_clipboard_source(a,&school),&spell,&error)&&school==LOOM);
    click(a,135,580);assert(a->selection==18);
    /* Walk the expanded catalogue from the live UI and wrap safely. */
    int total=spell_catalogue_count();
    for(int k=24;k<total;k+=6){click(a,135,580);assert(a->selection==k);draw(a,NULL);}
    click(a,135,580);assert(a->selection==0);
    click(a,420,580);assert(a->selection==((total-1)/6)*6);
    click(a,135,580);assert(a->selection==0);
    click(a,135,580);assert(a->selection==6);
    press(a,KEY_T,false);
    assert(a->status[0]);
    press(a,KEY_ENTER,false);
    assert(a->screen==GRIMOIRE&&a->editor_school==LOOM);
    press(a,KEY_S,true);
    assert(a->screen==SPELL_NAME);
    const char *page="Wind Test";
    Input name={0};
    snprintf(name.text,sizeof name.text,"%s",page);
    app_update(a,&name,1.f/60);
    press(a,KEY_ENTER,false);
    assert(a->screen==SPELL_ARCHIVE);
    assert(!strcmp(a->game.hero.spell_page_names[0],page));
    assert(a->game.hero.spell_page_school[0]==LOOM);
    press(a,KEY_F2,false);
    assert(!strcmp(a->game.hero.spell_slots[1],a->game.hero.spell_pages[0]));
    draw(a,argc>2?argv[2]:NULL);
    click(a,720,429);
    assert(a->spell_clipboard_request==1 &&
           !strcmp(app_spell_clipboard_source(a,&school),a->game.hero.spell_pages[0]));
    a->spell_clipboard_request=0;
    click(a,940,429);
    assert(a->spell_clipboard_request==2);
    a->spell_clipboard_request=0;
    press(a,KEY_DELETE,false);
    assert(!strcmp(a->game.hero.spell_page_names[0],page));
    press(a,KEY_DELETE,false);
    assert(!a->game.hero.spell_page_names[0][0]&&a->game.hero.spell_slots[1][0]);
    click(a,930,139);
    assert(a->screen==COMPENDIUM);
    draw(a,argc>3?argv[3]:NULL);
    press(a,KEY_ENTER,false);
    assert(a->screen==GRIMOIRE&&a->editor_school==MANDALA);
    /* New illustrated navigation has the same live hit regions as drawing. */
    press(a,KEY_ESC,false);
    press(a,KEY_I,false);
    assert(a->screen==INVENTORY);
    draw(a,NULL);
    click(a,700,138);
    assert(a->screen==CRAFT);
    press(a,KEY_TAB,false);
    assert(a->screen==INVENTORY&&a->inventory_tab==3);
    click(a,450,138);
    assert(a->screen==OUTFIT);
    click(a,1070,650);
    assert(a->screen==PLAY);
    press(a,KEY_K,false);assert(a->screen==SPELL_ARCHIVE);
    press(a,KEY_ESC,false);assert(a->screen==PLAY);
    a->screen=TITLE;
    draw(a,NULL);
    click(a,100,500);
    assert(a->screen==OPTIONS);
    draw(a,NULL);
    press(a,KEY_ESC,false);
    assert(a->screen==TITLE);
    click(a,100,454);
    assert(a->screen==EXTRAS);
    draw(a,NULL);
    app_destroy(a);
    free(a);
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
    puts("Native grimoire UI: real render, workbench, Loom catalogue, preview, archive binding, guarded deletion, and discipline switch.");
    return 0;
}
