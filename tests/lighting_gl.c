#include "../Leaf-gl/renderer.h"
#include "../Leaf-gl/sdl_compat.h"
#include "../Leaf/particles.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef void (*ReadPixels)(int,int,int,int,unsigned,unsigned,void *);
int main(void){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window *window=SDL_CreateWindow("Source illumination oracle",0,0,320,240,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(window);
    SDL_GLContext gl=SDL_GL_CreateContext(window);assert(gl);
    Renderer r;assert(renderer_init(&r,SDL_GL_GetProcAddress));
    LeafAtmosphere a=leaf_atmosphere_default();a.density=0;a.stars=0;
    renderer_set_atmosphere(&r,&a);
    r.grade=(LeafColorGrade){.exposure=1,.contrast=1,.saturation=1};
    r.low_end=true;r.low_shadow=false;r.low_aa=true;r.low_illustration_grade=true;r.aa_strength=.7f;r.bloom_strength=0;
    Mesh plane={0};Color pigment=RGB(.34f,.46f,.22f);
    Vertex v[4]={{V3(-2,-2,0),a.sun_dir,pigment},{V3(2,-2,0),a.sun_dir,pigment},{V3(2,2,0),a.sun_dir,pigment},{V3(-2,2,0),a.sun_dir,pigment}};
    mesh_triangle(&plane,v[0],v[1],v[2]);mesh_triangle(&plane,v[0],v[2],v[3]);mesh_storybook_pigment(&plane,0,1);
    renderer_begin(&r,320,240,V3(0,0,5),V3(0,0,0),a.fog,0,1);
    assert(r.linear_scene_active);
    renderer_dynamic(&r,&plane,false);renderer_ui_begin(&r);ui_rect(&r,0,0,40,40,RGB(1,0,0));renderer_ui_end(&r);
    ReadPixels read;void *proc=SDL_GL_GetProcAddress("glReadPixels");assert(proc);memcpy(&read,&proc,sizeof read);
    unsigned char pix[4];read(160,120,1,1,0x1908,0x1401,pix);
    Color expected=leaf_display_aces(leaf_illustration_light(pigment,a.sun_dir,&a,1),1);
    printf("Source linear GPU RGB: %u %u %u; CPU ACES: %.1f %.1f %.1f\n",pix[0],pix[1],pix[2],expected.r*255,expected.g*255,expected.b*255);
    assert(fabsf(pix[0]-expected.r*255)<9&&fabsf(pix[1]-expected.g*255)<9&&fabsf(pix[2]-expected.b*255)<9);
    read(20,220,1,1,0x1908,0x1401,pix);assert(pix[0]>249&&pix[1]<5&&pix[2]<5);
    /* Source gold is not painted yellow plastic. A pure-metal swatch
       suppresses the diffuse lobe while retaining a reflected highlight. */
    Color brass=RGB(.86f,.63f,.27f);unsigned char matte[4],metal[4];
    for(int i=0;i<2;i++){
        mesh_clear(&plane);
        for(int j=0;j<4;j++){v[j].color=brass;v[j].normal=V3(0,0,1);
            memset(v[j].surface,0,4);memset(v[j].optics,0,4);
            v[j].surface[0]=71;v[j].surface[1]=i?255:0;v[j].surface[3]=255;
            v[j].optics[0]=255;v[j].optics[1]=128;}
        mesh_triangle(&plane,v[0],v[1],v[2]);mesh_triangle(&plane,v[0],v[2],v[3]);
        mesh_retain_color(&plane,0,1);
        renderer_begin(&r,320,240,V3(0,0,5),V3(0,0,0),a.fog,0,1);
        renderer_dynamic(&r,&plane,false);renderer_ui_begin(&r);renderer_ui_end(&r);
        read(160,120,1,1,0x1908,0x1401,i?metal:matte);
    }
    printf("Source metallic lobe: matte %u/%u/%u, gold %u/%u/%u\n",matte[0],matte[1],matte[2],metal[0],metal[1],metal[2]);
    assert(matte[0]>metal[0]+20&&metal[0]>metal[2]+10);
    for(int j=0;j<4;j++){v[j].normal=a.sun_dir;memset(v[j].surface,0,4);memset(v[j].optics,0,4);}
    /* Draw the real material pass in a completely desaturated scene.
       Source fire retains pigment, rather than additive white or grey. */
    mesh_clear(&plane);r.saturation=0;
    for(int i=0;i<4;i++){v[i].color=RGBA(1,.29f,.055f,.9f);v[i].surface[0]=191;v[i].surface[1]=32;v[i].surface[2]=13;v[i].optics[0]=(uint8_t)((i==1||i==2)?255:0);v[i].optics[1]=(uint8_t)(i>=2?255:0);}
    mesh_triangle(&plane,v[0],v[1],v[2]);mesh_triangle(&plane,v[0],v[2],v[3]);
    renderer_begin(&r,320,240,V3(0,0,5),V3(0,0,0),a.fog,1,1);
    renderer_spell_volume(&r,&plane);renderer_ui_begin(&r);renderer_ui_end(&r);
    read(160,120,1,1,0x1908,0x1401,pix);
    printf("Source volume fire under zero saturation: %u %u %u\n",pix[0],pix[1],pix[2]);
    assert(pix[0]>pix[1]+20&&pix[0]>pix[2]+30);
    mesh_clear(&plane);
    for(int i=0;i<4;i++){v[i].color=RGBA(.10f,.46f,.84f,.95f);v[i].surface[0]=64;}
    mesh_triangle(&plane,v[0],v[1],v[2]);mesh_triangle(&plane,v[0],v[2],v[3]);
    renderer_begin(&r,320,240,V3(0,0,5),V3(0,0,0),a.fog,1,1);
    renderer_spell_volume(&r,&plane);renderer_ui_begin(&r);renderer_ui_end(&r);
    read(160,120,1,1,0x1908,0x1401,pix);
    printf("Source volume water under zero saturation: %u %u %u\n",pix[0],pix[1],pix[2]);
    assert(pix[2]>pix[0]+25&&pix[1]>pix[0]+15);
    /* The dedicated vortex pass is non-additive and stays saturated. */
    mesh_clear(&plane);
    for(int i=0;i<4;i++){v[i].color=RGB(1,.29f,.055f);v[i].surface[0]=255;v[i].surface[1]=32;v[i].surface[2]=35;v[i].surface[3]=170;}
    mesh_triangle(&plane,v[0],v[1],v[2]);mesh_triangle(&plane,v[0],v[2],v[3]);
    renderer_begin(&r,320,240,V3(0,0,5),V3(0,0,0),a.fog,1,1);
    renderer_vortex(&r,&plane);renderer_ui_begin(&r);renderer_ui_end(&r);
    read(160,120,1,1,0x1908,0x1401,pix);
    printf("Source vortex fire under zero saturation: %u %u %u\n",pix[0],pix[1],pix[2]);
    assert(pix[0]>pix[2]+7&&pix[0]>pix[1]+5);
    /* Source floor inlay is additive: the darker stone under a ring
       stays darker, rather than being overwritten by opaque yellow. */
    mesh_clear(&plane);Mesh floor={0};
    for(int i=0;i<4;i++){v[i].color=i==0||i==3?RGB(.17f,.17f,.17f):RGB(.4f,.4f,.4f);v[i].surface[0]=0;}
    mesh_triangle(&floor,v[0],v[1],v[2]);mesh_triangle(&floor,v[0],v[2],v[3]);
    mesh_storybook_pigment(&floor,0,1);
    for(int i=0;i<4;i++){v[i].position.z=.05f;v[i].color=RGB(1,.49f,.13f);v[i].surface[0]=24;}
    mesh_triangle(&plane,v[0],v[1],v[2]);mesh_triangle(&plane,v[0],v[2],v[3]);
    renderer_begin(&r,320,240,V3(0,0,5),V3(0,0,0),a.fog,1,1);
    renderer_dynamic(&r,&floor,false);renderer_flat_glow(&r,&plane);renderer_ui_begin(&r);renderer_ui_end(&r);
    unsigned char left[4],right[4];read(115,120,1,1,0x1908,0x1401,left);read(205,120,1,1,0x1908,0x1401,right);
    printf("Source additive stone inlay: dark %u/%u/%u, light %u/%u/%u\n",left[0],left[1],left[2],right[0],right[1],right[2]);
    assert(right[0]>left[0]&&right[2]>left[2]&&left[0]>left[2]);
    /* The punctuation is the original font-atlas coverage, not an opaque
       square. Test real GPU alpha texture sampling and additive light. */
    mesh_clear(&floor);mesh_clear(&plane);
    for(int i=0;i<4;i++){v[i].position.z=0;v[i].color=RGB(.10f,.10f,.10f);v[i].surface[0]=0;v[i].surface[1]=0;}
    mesh_triangle(&floor,v[0],v[1],v[2]);mesh_triangle(&floor,v[0],v[2],v[3]);mesh_storybook_pigment(&floor,0,1);
    LeafParticlePass pass={V3(1,0,0),V3(0,1,0),2,false};
    LeafParticleSample glyph={.position=V3(0,0,.05f),.color=RGBA(1,.8f,.2f,1),.size=1,.glyph=7};
    leaf_particle_atlas(&plane,&pass,LEAF_GLYPH,&glyph);
    glyph.position=V3(1.5f,0,.05f);glyph.size=.35f;leaf_particle_atlas(&plane,&pass,LEAF_STAR,&glyph);
    unsigned char before[80*80*4],after[80*80*4];
    renderer_begin(&r,320,240,V3(0,0,5),V3(0,0,0),a.fog,1,1);
    renderer_dynamic(&r,&floor,false);renderer_ui_begin(&r);renderer_ui_end(&r);
    read(120,80,80,80,0x1908,0x1401,before);
    renderer_begin(&r,320,240,V3(0,0,5),V3(0,0,0),a.fog,1,1);
    renderer_dynamic(&r,&floor,false);renderer_atlas_particles(&r,&plane);renderer_ui_begin(&r);renderer_ui_end(&r);
    read(120,80,80,80,0x1908,0x1401,after);
    unsigned lit=0,blank=0;
    for(int j=0;j<80*80;j++){lit+=after[4*j]>before[4*j]+20;blank+=abs((int)after[4*j]-before[4*j])<3;}
    printf("Source font particle: %u luminous pixels and %u transparent pixels.\n",lit,blank);
    assert(lit>80&&blank>2000);
    /* Full desktop source composite: test the actual near/far render
       targets and spatial shock, not merely a scalar CPU color. */
    r.low_end=false;r.bloom_strength=.3f;r.aa_strength=0;r.saturation=1;
    r.grade=(LeafColorGrade){.exposure=1,.contrast=1,.saturation=1};
    mesh_clear(&plane);
    for(int i=0;i<4;i++){v[i].color=i==0||i==3?RGB(.15f,.2f,.7f):RGB(.8f,.23f,.09f);v[i].surface[0]=0;v[i].surface[1]=0;}
    mesh_triangle(&plane,v[0],v[1],v[2]);mesh_triangle(&plane,v[0],v[2],v[3]);mesh_storybook_pigment(&plane,0,1);
    unsigned char reference[80*80*4],warped[80*80*4];
    for(int k=0;k<2;k++){
        r.photo_focus[0]=r.photo_focus[1]=.5f;r.photo_shock[0]=.4f;r.photo_shock[1]=.5f;r.photo_shock[2]=.15f;r.photo_shock[3]=k?.045f:0;
        r.photo_radial=k?.03f:0;r.photo_aberration=k?.02f:0;
        renderer_begin(&r,319,240,V3(0,0,5),V3(0,0,0),a.fog,2,1);
        renderer_dynamic(&r,&plane,false);renderer_ui_begin(&r);renderer_ui_end(&r);
        assert(r.bloom_source_exact&&r.bloom_fbo[0]&&r.bloom_fbo[1]&&r.bloom_fbo[2]&&r.bloom_fbo[3]);
        read(120,80,80,80,0x1908,0x1401,k?warped:reference);
    }
    unsigned changed=0;for(int i=0;i<80*80;i++)if(abs((int)warped[i*4]-(int)reference[i*4])>3)changed++;
    printf("Source composite: four original bloom targets, HDR=%d, %u pixels displaced/aberrated.\n",r.post_hdr,changed);
    assert(changed>20);
    mesh_free(&floor);
    renderer_set_atmosphere(&r,NULL);assert(!r.source_atmosphere);
    renderer_destroy(&r);mesh_free(&plane);SDL_GL_DeleteContext(gl);SDL_DestroyWindow(window);SDL_Quit();
    puts("PASS: source-linear RGBA8 resolve agrees with CPU and leaves UI ungraded.");
}
