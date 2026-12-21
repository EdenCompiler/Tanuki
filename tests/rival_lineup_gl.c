#include "../Tanuki/rivals.h"
#include "../Tanuki/bestiary.h"
#include <string.h>
#include "../Tanuki/hero_models.h"
#include "../Tanuki/sculpts.h"
#include "../Leaf-gl/renderer.h"
#include "../Leaf-gl/sdl_compat.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
int main(int argc,char **argv){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window *window=SDL_CreateWindow("Native rival lineup",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(window);
    SDL_GLContext gl=SDL_GL_CreateContext(window);assert(gl);
    Renderer r;assert(renderer_init_effect(&r,SDL_GL_GetProcAddress,leaf_default_effect_source(),NULL));
    Game *g=calloc(1,sizeof(*g));Terrain *t=calloc(1,sizeof(*t));assert(g&&t);g->terrain=t;
    Mesh floor={0},models={0},glow={0};
    for(int i=0;i<96;i++){
        float a=LEAF_TAU*i/96,b=LEAF_TAU*(i+1)/96;
        mesh_flat(&floor,V3(0,-.01f,0),V3(40*cosf(b),-.01f,40*sinf(b)),V3(40*cosf(a),-.01f,40*sinf(a)),RGB(.62f,.58f,.55f));
    }
    GpuMesh ground={0};assert(gpu_mesh_upload(&ground,&floor));
    bool ink=argc>2&&!strcmp(argv[2],"ink");
    bool margin=argc>2&&!strcmp(argv[2],"margin"),kakko=argc>2&&!strcmp(argv[2],"kakko");
    const Species marks[]={COMMA,TILDE,DAGGER,AMPERSAND,GREAT_ASTERISK};
    const char *mark_names[]={"Comma","Tilde","Dagger","Ampersand","Great Asterisk"};
    const char *kakko_names[]={"Yamata-no-Kakko","Open Parenthesis"};
    int count=margin?5:kakko?2:4;float gap=kakko?10.f:2.95f;
    float distance=margin?16.5f:kakko?24.f:13.5f,pitch=kakko?.32f:.25f;
    const char *ink_names[]={"Ink Imp","Shellback","Spitter","Dash"};
    const char *names[]={"Gama","Kon","Fukuro","Daruma"};
    r.fov=.62f;r.grade=(LeafColorGrade){.exposure=1,.contrast=1,.saturation=1,.vignette=.15f};r.bloom_strength=.55f;r.moonlight=0;
    LeafAtmosphere original=leaf_atmosphere_default();original.density=.004f;renderer_set_atmosphere(&r,&original);
    /* Source lineup uses no pigment zones: partially corruptible folk retain 70%. */
    renderer_clear_pigment(&r,!(ink||margin||kakko),V3(0,0,0));
    Vec3 eye=V3(0,distance*sinf(pitch),distance*cosf(pitch)),focus=V3(0,kakko?2.f:1.f,0);
    renderer_begin(&r,1280,720,eye,focus,RGB(.35f,.20f,.45f),1,.72f);
    for(int i=0;i<count;i++){
        Creature c={.species=margin?marks[i]:kakko?(i?OPEN_PARENTHESIS:KAKKO_BODY):ink?IMP+i:RIVAL_GAMA+i,.alive=true,.hp=100,.max_hp=100,.shield=true,.body={.pos=V3(gap*(i-(count-1)*.5f),0,0)}};
        FoePose p=FoePose_rest();p.clock=1;p.emerge=1;
        if(ink||margin||kakko){p.guard=1;beast_model_pose(&models,&c,(ModelRoot){c.body.pos,.55f,1},p,false);}
        else {rival_model_pose(&models,&c,(ModelRoot){c.body.pos,.55f,1},p,false);
        rival_tell_mesh(&glow,g,&c,p);}
    }
    renderer_terrain(&r,&ground);renderer_character_ink(&r,&models,false);renderer_effects(&r,&glow);
    renderer_ui_begin(&r);
    for(int i=0;i<count;i++){
        const char *label=margin?mark_names[i]:kakko?kakko_names[i]:ink?ink_names[i]:names[i];
        float x=gap*(i-(count-1)*.5f),y=-.15f;const float *v=r.vp.m;
        float w=v[3]*x+v[7]*y+v[15],sx=(1+(v[0]*x+v[4]*y+v[12])/w)*640,sy=(1-(v[1]*x+v[5]*y+v[13])/w)*360;
        ui_text_storybook(&r,sx-ui_text_width(&r,21,label)*.5f,sy,21,label,RGB(.99f,.95f,.82f),false);
    }
    renderer_ui_end(&r);
    assert(!models.failed&&models.count>10000&&renderer_capture(&r,argc>1?argv[1]:"build/rival-lineup.png"));
    printf("Native lineup: %zu vertices, %d triangles.\n",models.count,r.triangles);
    gpu_mesh_free(&ground);mesh_free(&floor);mesh_free(&models);mesh_free(&glow);hero_models_destroy();beast_models_destroy();game_sculpt_destroy();
    renderer_destroy(&r);free(t);free(g);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(window);SDL_Quit();
}
