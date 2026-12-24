#include "../Tanuki/mod_material_render.h"
#include "../Leaf-gl/sdl_compat.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef void (*ReadPixels)(int,int,int,int,unsigned,unsigned,void*);
typedef unsigned (*GetError)(void);
enum {W=360,H=240};
static void pixels(Renderer *r,ReadPixels read,GetError err,Mesh *m,Mesh *second,ModMaterialRegistry *reg,bool mobile,double *redx,double *greenx,unsigned *blues){
    r->low_end=mobile;r->bloom_strength=0;
    renderer_mobile_direct(r,mobile);
    renderer_begin(r,W,H,V3(0,1.2f,4.8f),V3(0,1.2f,0),RGB(.08f,.10f,.14f),1,.8f);
    assert(mod_material_submit(reg,1,r,m,"demo.red"));
    renderer_dynamic(r,second,false);
    assert(mod_material_submit(reg,1,r,m+1,"demo.glow"));
    renderer_ui_begin(r);renderer_ui_end(r);
    unsigned char data[W*H*4];read(0,0,W,H,0x1908,0x1401,data);
    double count=0,sum=0,gcount=0,gsum=0;*blues=0;
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        unsigned char *p=data+(y*W+x)*4;
        if(p[0]>p[1]+45&&p[0]>p[2]+45){count++;sum+=x;}
        if(p[1]>p[0]+40&&p[1]>p[2]+40){gcount++;gsum+=x;}
        if(p[2]>p[0]+65&&p[2]>p[1]+50)(*blues)++;
    }
    assert(count>100&&gcount>100&&*blues>40);*redx=sum/count;*greenx=gsum/gcount;
    unsigned error=err();if(error)fprintf(stderr,"GL error 0x%x\n",error);
    assert(!error);
}
int main(void){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window *w=SDL_CreateWindow("Mod material",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w);
    SDL_GLContext gl=SDL_GL_CreateContext(w);assert(gl);
    ReadPixels read;void *proc=SDL_GL_GetProcAddress("glReadPixels");memcpy(&read,&proc,sizeof read);assert(read);
    GetError err;proc=SDL_GL_GetProcAddress("glGetError");memcpy(&err,&proc,sizeof err);assert(err);
    ModMaterialRegistry *reg=calloc(1,sizeof *reg);assert(reg);reg->count=2;
    ModMaterial *red=&reg->items[0],*glow=&reg->items[1];
    *red=(ModMaterial){.surface={.roughness=.85f},.alpha=1,.weight=0,.repeat=1,.normal_strength=.3f,.size=32,.occlusion=1,.count=1,.pigment=0,.height=0,.roughness_field=-1,.metalness_field=-1,.occlusion_field=-1};
    strcpy(red->id,"demo.red");strcpy(red->shader,"surface { rgb=vec3(1,.02,.02); roughness=1; metalness=0; }");
    strcpy(red->vertex,"vertex { offset=vec3(.5,0,0); }");
    red->fields[0]=(ModMaterialField){.op=TEX_FBM,.a=-1,.b=-1,.c=-1,.period=4,.octaves=3,.seed=44};
    red->stops[0]=(TextureStop){0,RGB(.2f,.2f,.2f)};red->stops[1]=(TextureStop){1,RGB(1,1,1)};red->stop_count=2;
    *glow=(ModMaterial){.surface={.roughness=.5f},.alpha=.8f,.blend=MOD_MATERIAL_GLOW,.pigment=-1,.height=-1,.roughness_field=-1,.metalness_field=-1,.occlusion_field=-1};
    strcpy(glow->id,"demo.glow");strcpy(glow->effect,"effect { rgb=vec3(.02,.05,1); alpha=opacity; }");
    Mesh red_glow[2]={{0}},green={0};
    mesh_box(&red_glow[0],V3(-.8f,1.2f,0),V3(.35f,.35f,.35f),0,RGB(.4f,.8f,.3f));
    mesh_box(&green,V3(.8f,1.2f,0),V3(.35f,.35f,.35f),0,RGB(.03f,.9f,.03f));
    mesh_box(&red_glow[1],V3(0,2.1f,0),V3(.22f,.22f,.22f),0,RGB(.9f,.03f,.03f));
    LeafMaterialMaps maps={0};assert(mod_material_bake(red,&maps));assert(maps.width==32&&maps.albedo&&maps.normal&&maps.orm);
    unsigned variations=0;for(unsigned i=4;i<32*32*4;i+=4)variations+=maps.albedo[i]!=maps.albedo[0];assert(variations>100);
    leaf_material_free(&maps);
    for(int mobile=0;mobile<2;mobile++){
        Renderer r;assert(renderer_init_pipeline_profile(&r,SDL_GL_GetProcAddress,(LeafShaderSources){0},NULL,mobile));
        double r0,r1,g0,g1;unsigned blues;red->weight=0;
        pixels(&r,read,err,red_glow,&green,reg,mobile,&r0,&g0,&blues);
        red->weight=1;
        pixels(&r,read,err,red_glow,&green,reg,mobile,&r1,&g1,&blues);
        printf("Mod material %s: custom red shifted %.1f pixels; stock green shifted %.1f; %u blue effect pixels.\n",mobile?"mobile":"desktop",r1-r0,g1-g0,blues);
        assert(r1-r0>8&&g1-g0<2&&g1-g0>-2);
        assert(r.custom_pipelines[0].program&&r.custom_textures[0].material.maps[0]);
        renderer_destroy(&r);
    }
    mesh_free(&red_glow[0]);mesh_free(&red_glow[1]);mesh_free(&green);free(reg);
    SDL_GL_DeleteContext(gl);SDL_DestroyWindow(w);SDL_Quit();
}
