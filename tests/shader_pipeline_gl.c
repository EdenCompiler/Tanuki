/* Hardware/API-level validation: a user-authored surface is actually red,
   and a user-authored displacement moves only explicitly weighted vertices. */
#include "../Leaf-gl/renderer.h"
#include "../Leaf-gl/sdl_compat.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef void (*ReadPixels)(int,int,int,int,unsigned,unsigned,void*);
typedef unsigned (*GetError)(void);
enum {W=320,H=240};
static double centroid(Renderer *r,Mesh *m,ReadPixels read,float weight,bool low){
    mesh_vertex_weight(m,0,weight);r->low_end=low;r->bloom_strength=0;
    renderer_begin(r,W,H,V3(0,1.2f,4),V3(0,1.2f,0),RGB(.14f,.18f,.25f),1,.8f);
    renderer_dynamic(r,m,false);renderer_ui_begin(r);renderer_ui_end(r);
    unsigned char pixels[W*H*4];read(0,0,W,H,0x1908,0x1401,pixels);
    double count=0,sum=0;
    for(int y=0;y<H;y++)for(int x=0;x<W;x++){
        unsigned char *p=pixels+(y*W+x)*4;
        if(p[0]>p[1]+45&&p[0]>p[2]+45){count++;sum+=x;}
    }
    assert(count>200);return sum/count;
}
int main(void){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window *w=SDL_CreateWindow("Leaf pipeline test",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(w);SDL_GLContext gl=SDL_GL_CreateContext(w);assert(gl);
    LeafShader diag;Renderer r;LeafShaderSources sources={
        .effect="effect { rgb=vec3(red,green,blue); }",
        .surface="surface { rgb=vec3(1,0.03,0.02); roughness=1; metalness=0; }",
        .vertex="vertex { offset=vec3(.35,0,0); }"};
    assert(renderer_init_pipeline(&r,SDL_GL_GetProcAddress,sources,&diag));
    ReadPixels read;void *proc=SDL_GL_GetProcAddress("glReadPixels");memcpy(&read,&proc,sizeof read);assert(read);
    GetError error;proc=SDL_GL_GetProcAddress("glGetError");memcpy(&error,&proc,sizeof error);assert(error);
    Mesh mesh={0};mesh_box(&mesh,V3(0,1.2f,0),V3(.44f,.44f,.44f),0,RGB(.15f,.83f,.11f));
    for(int quality=0;quality<2;quality++){
        double before=centroid(&r,&mesh,read,0,!quality),after=centroid(&r,&mesh,read,1,!quality);
        assert(after-before>8);
        assert(error()==0);
        printf("Pipeline profile %d: material red, weighted vertex moved %.1f pixels.\n",quality,after-before);
    }
    mesh_free(&mesh);renderer_destroy(&r);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(w);SDL_Quit();
    return 0;
}
