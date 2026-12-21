/* Build on Linux from the project root:
   cc -std=c11 tests/render-smoke.c Leaf-gl/{renderer,png}.c Leaf/{model,math}.c \
      -l:libSDL2-2.0.so.0 -lm -o /tmp/leaf-render-test
   SDL_VIDEODRIVER=offscreen /tmp/leaf-render-test */
#include "../Leaf-gl/renderer.h"
#include "../Leaf-gl/sdl_compat.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

typedef void (*ReadPixel)(int, int, int, int, unsigned, unsigned, void *);
enum { WIDTH=480, HEIGHT=320, RGBA_FORMAT=0x1908, BYTE_TYPE=0x1401 };

static int pixel_energy(ReadPixel read, int x, int y) {
    unsigned char rgba[4];
    read(x,HEIGHT-1-y,1,1,RGBA_FORMAT,BYTE_TYPE,rgba);
    return rgba[0]+rgba[1]+rgba[2];
}
int main(void) {
    if (SDL_Init(SDL_INIT_VIDEO)<0) {
        fprintf(stderr,"SDL video: %s\n",SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_Window *win=SDL_CreateWindow("Leaf shadow test",0,0,WIDTH,HEIGHT,
                                     SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    SDL_GLContext context=win ? SDL_GL_CreateContext(win) : NULL;
    if (!context) {
        fprintf(stderr,"SDL GLES2: %s\n",SDL_GetError());
        return 1;
    }
    Renderer r;
    if (!renderer_init_effect(&r,SDL_GL_GetProcAddress,leaf_default_effect_source(),NULL) || !r.shadow_fbo) return 1;
    ReadPixel read;
    void *proc=SDL_GL_GetProcAddress("glReadPixels");
    if (!proc) return 1;
    memcpy(&read,&proc,sizeof read);
    const Vec3 points[]={{-12,0,-12},{-12,0,12},{12,0,12},
                         {-12,0,-12},{12,0,12},{12,0,-12}};
    Vertex ground[6];
    for (int i=0;i<6;i++)
        ground[i]=(Vertex){.position=points[i],.normal=V3(0,1,0),.color=RGB(.52f,.66f,.35f)};
    Mesh terrain={.v=ground,.count=6}, tower={0};
    GpuMesh gpu={0};
    mesh_box(&tower,V3(0,1.8f,0),V3(.9f,1.8f,.9f),0,RGB(.8f,.51f,.32f));
    if (!gpu_mesh_upload(&gpu,&terrain)) return 1;
    /* An actual depth-writing mover shadows the receiving floor. An
       unoccluded sample must remain unchanged on the low-end profile. */
    r.bloom_strength=0;
    int shadow[2], lit[2];
    for (int i=0;i<2;i++) {
        r.low_end=i!=0;
        renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.55f,.56f,.62f),0,1);
        renderer_terrain(&r,&gpu);
        renderer_dynamic(&r,&tower,false);
        renderer_ui_begin(&r);
        if (i==0 && !r.post_fbo) return 1;
        shadow[i]=pixel_energy(read,290,160);
        lit[i]=pixel_energy(read,120,210);
    }
    if (shadow[1]-shadow[0]<50 || abs(lit[1]-lit[0])>20) {
        fprintf(stderr,"Unexpected normal/low shadow %d/%d; lit %d/%d\n",
                shadow[0],shadow[1],lit[0],lit[1]);
        return 1;
    }
    r.low_end=true;r.low_shadow=true;
    renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.55f,.56f,.62f),0,1);
    renderer_terrain(&r,&gpu);
    renderer_dynamic(&r,&tower,false);
    renderer_ui_begin(&r);
    int economical=pixel_energy(read,290,160);
    if(r.immediate||r.shadow_resolution!=512||r.shadow_draws<2||r.shadow_triangles>180000||
       shadow[1]-economical<35) {
        fprintf(stderr,"Low shadow profile failed: resolution %d draws %d energy %d vs %d\n",
                r.shadow_resolution,r.shadow_draws,economical,shadow[1]);return 1;
    }
    r.low_shadow=false;
    /* Ground shadow decals do not use the magic shader or write depth. */
    Mesh decal={0};
    Color ink=RGBA(.10f,.08f,.16f,.65f);
    mesh_flat(&decal,V3(-11,.04f,-11),V3(-11,.04f,11),V3(11,.04f,11),ink);
    mesh_flat(&decal,V3(-11,.04f,-11),V3(11,.04f,11),V3(11,.04f,-11),ink);
    r.low_end=true;
    int energy[2];
    for(int i=0;i<2;i++){
        renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.55f,.56f,.62f),0,1);
        renderer_terrain(&r,&gpu);
        if(i)renderer_ground_shadow(&r,&decal);
        renderer_ui_begin(&r);energy[i]=pixel_energy(read,120,210);
    }
    mesh_free(&decal);
    if(energy[0]-energy[1]<30){fprintf(stderr,"Ground shadow failed: %d/%d\n",energy[0],energy[1]);return 1;}
    for (int i=0;i<2;i++) {
        r.low_end=i!=0;
        r.saturation=0.f;
        renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.55f,.56f,.62f),0,1);
        renderer_terrain(&r,&gpu);
        renderer_dynamic(&r,&tower,false);
        renderer_ui_begin(&r);
        ui_rect(&r,0,0,40,40,RGB(1,0,0));
        renderer_ui_end(&r);
        unsigned char rgb[4];
        const int samples[][2]={{290,160},{120,210},{20,72}};
        for (int j=0;j<3;j++) {
            read(samples[j][0],HEIGHT-1-samples[j][1],1,1,RGBA_FORMAT,BYTE_TYPE,rgb);
            if (abs((int)rgb[0]-rgb[1])>1 || abs((int)rgb[1]-rgb[2])>1) {
                fprintf(stderr,"Scene saturation failed on profile %d at sample %d\n",i,j);
                return 1;
            }
        }
        read(20,HEIGHT-21,1,1,RGBA_FORMAT,BYTE_TYPE,rgb);
        if (rgb[0]<250 || rgb[1]>5 || rgb[2]>5) {
            fprintf(stderr,"Scene grade changed UI colors on profile %d\n",i);
            return 1;
        }
    }
    /* Original seasonal terrain pigment channels: geometry and the seed
       stay fixed while the live climate palette changes. */
    GpuMesh painted_ground={0};
    for(int i=0;i<6;i++) {
        ground[i].surface[0]=255;
        ground[i].optics[0]=0;ground[i].optics[1]=0;
        ground[i].optics[2]=0;ground[i].optics[3]=0;
    }
    if(!gpu_mesh_upload(&painted_ground,&terrain))return 1;
    unsigned char seasons[2][4];
    for(int pass=0;pass<2;pass++) {
        r.low_end=false;r.saturation=1;
        memset(r.season_weights,0,sizeof r.season_weights);
        r.season_weights[pass?2:0]=1;
        renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.55f,.56f,.62f),0,1);
        renderer_terrain(&r,&painted_ground);renderer_ui_begin(&r);
        read(120,HEIGHT-211,1,1,RGBA_FORMAT,BYTE_TYPE,seasons[pass]);
    }
    gpu_mesh_free(&painted_ground);
    memset(r.season_weights,0,sizeof r.season_weights);
    if((int)seasons[1][0]-seasons[1][1]<(int)seasons[0][0]-seasons[0][1]+10){
        fprintf(stderr,"Autumn terrain pigment did not turn warmer: %u,%u / %u,%u\n",
                seasons[0][0],seasons[0][1],seasons[1][0],seasons[1][1]);return 1;
    }
    /* A warm lamp in front of the dark sky should spill outside its
       silhouette, without globally increasing exposure. */
    int rim[2], far[2];
    Mesh glow={0};
    Color yellow=RGB(1,.99f,.82f);
    mesh_flat(&glow,V3(-.2f,.8f,0),V3(.2f,.8f,0),V3(.2f,1.2f,0),yellow);
    mesh_flat(&glow,V3(-.2f,.8f,0),V3(.2f,1.2f,0),V3(-.2f,1.2f,0),yellow);
    for (int i=0;i<2;i++) {
        r.low_end=false;
        r.saturation=1;
        r.bloom_strength=i?1.f:0.f;
        renderer_begin(&r,WIDTH,HEIGHT,V3(0,1,7),V3(0,1,0),RGB(.13f,.15f,.25f),1,.4f);
        renderer_effects(&r,&glow);
        renderer_ui_begin(&r);
        if (!!r.bloom_fbo[1]!=(i!=0)) return 1;
        rim[i]=pixel_energy(read,WIDTH/2+11,HEIGHT/2);
        far[i]=pixel_energy(read,WIDTH/2+85,HEIGHT/2);
    }
    if (rim[1]-rim[0]<9 || abs(far[1]-far[0])>2) {
        fprintf(stderr,"Bloom leaked or did not soften lamp: near %d/%d, far %d/%d\n",
                rim[0],rim[1],far[0],far[1]);
        return 1;
    }
    r.bloom_strength=0;
    int moon[2], scale[2];
    for (int i=0;i<2;i++) {
        r.fov=i?.48f:0.f;
        renderer_begin(&r,WIDTH,HEIGHT,V3(0,1,7),V3(0,1,0),RGB(.13f,.15f,.25f),1,.4f);
        renderer_effects(&r,&glow);
        renderer_ui_begin(&r);
        scale[i]=pixel_energy(read,WIDTH/2+11,HEIGHT/2);
        r.fov=0;
        Vec3 aim=i ? V3(.53f,1.75f,-.39f) : V3(-.53f,1.75f,.39f);
        renderer_begin(&r,WIDTH,HEIGHT,V3(0,1,0),aim,RGB(.15f,.15f,.22f),0,.33f);
        renderer_ui_begin(&r);
        moon[i]=pixel_energy(read,WIDTH/2,HEIGHT/2);
    }
    if (scale[1]-scale[0]<50 || moon[0]-moon[1]<100) {
        fprintf(stderr,"Shot FOV or world-space moon failed: FOV %d/%d, moon %d/%d\n",
                scale[0],scale[1],moon[0],moon[1]);
        return 1;
    }
    /* Weather changes cloud coverage in the actual sky pass. Sample a
       grid away from the fixed moon; keep camera and time identical. */
    int sky_samples[30];int sky_delta=0;
    for(int pass=0;pass<2;pass++) {
        r.cloud_amount=pass?1.f:0.f;
        renderer_begin(&r,WIDTH,HEIGHT,V3(2,1,-9),V3(6,6,-14),RGB(.24f,.18f,.31f),12,.45f);
        renderer_ui_begin(&r);
        for(int i=0;i<30;i++) {
            int value=pixel_energy(read,36+(i%6)*71,30+(i/6)*48);
            if(pass)sky_delta+=abs(value-sky_samples[i]); else sky_samples[i]=value;
        }
    }
    r.cloud_amount=0;
    if(sky_delta<30) {
        fprintf(stderr,"Weather cloud deck did not change: %d\n",sky_delta);return 1;
    }
    /* Count intermediate edge pixels on an angled triangle. The center
       and sky remain unchanged; only the scene silhouettes are filtered. */
    mesh_clear(&glow);
    mesh_flat(&glow,V3(-1,.4f,0),V3(1,.4f,0),V3(-1,1.6f,0),yellow);
    int edge[2]={0};
    for (int i=0;i<2;i++) {
        r.aa_strength=i?1.f:0.f;
        renderer_begin(&r,WIDTH,HEIGHT,V3(0,1,7),V3(0,1,0),RGB(.13f,.15f,.25f),1,.45f);
        renderer_effects(&r,&glow);
        renderer_ui_begin(&r);
        for (int y=HEIGHT/2-20;y<HEIGHT/2+20;y++)
            for (int x=WIDTH/2-35;x<WIDTH/2+35;x++) {
                int e=pixel_energy(read,x,y);
                if (e>250 && e<565) edge[i]++;
            }
    }
    if (edge[1]<edge[0]+15) {
        fprintf(stderr,"Directional AA did not soften the silhouette: %d → %d\n",edge[0],edge[1]);
        return 1;
    }
    /* Low-end immediate scene can use the SAME edge filter without a
       shadow map, bloom, or color grade. UI must remain nearest-pixel clear. */
    r.low_end=true;r.aa_strength=1.f;r.bloom_strength=0;
    int low_edge[2]={0},flat[2]={0};
    for(int i=0;i<2;i++){
        r.low_aa=i!=0;
        renderer_begin(&r,WIDTH,HEIGHT,V3(0,1,7),V3(0,1,0),RGB(.13f,.15f,.25f),1,.45f);
        if(i&&(!r.low_aa_active||!r.immediate||!r.post_fbo))return 1;
        renderer_effects(&r,&glow);
        renderer_ui_begin(&r);
        flat[i]=pixel_energy(read,20,200);
        for(int y=HEIGHT/2-20;y<HEIGHT/2+20;y++)for(int x=WIDTH/2-35;x<WIDTH/2+35;x++){
            int e=pixel_energy(read,x,y);if(e>250&&e<565)low_edge[i]++;
        }
        ui_rect(&r,0,0,40,40,RGB(1,0,0));renderer_ui_end(&r);
        unsigned char rgb[4];read(20,HEIGHT-20,1,1,RGBA_FORMAT,BYTE_TYPE,rgb);
        if(rgb[0]<250||rgb[1]>5||rgb[2]>5)return 1;
    }
    if(low_edge[1]<low_edge[0]+8||abs(flat[1]-flat[0])>3){
        fprintf(stderr,"Economical AA did not preserve flat pigment / soften edge: %d/%d, flat %d/%d\n",low_edge[0],low_edge[1],flat[0],flat[1]);return 1;
    }
    r.low_aa=false;
    mesh_free(&glow);
    /* A lantern adds a warm pool to actual surface fragments, not a
       fullscreen overlay. Low-end retains the nearest two bounded lights. */
    r.saturation=1;
    r.bloom_strength=0;
    r.aa_strength=0;
    r.moonlight=.9f;
    for(int profile=0;profile<=1;profile++) {
        r.low_end=profile==0;
        int light_near[2],light_far[2];
        for(int lit=0;lit<2;lit++) {
            renderer_clear_lights(&r,V3(0,1,5),profile);
            if(lit) {
                renderer_add_light(&r,V3(30,2,30),2,RGBA(1,1,1,0));
                renderer_add_light(&r,V3(20,3,20),2,RGBA(1,1,1,0));
                renderer_add_light(&r,V3(-.72f,1.1f,5.86f),4.f,RGBA(1.45f,.88f,.38f,0));
                if(r.point_lights[0].position_radius[0]>-.7f) return 1;
                if(profile==0 && r.light_count!=2) return 1;
                if(renderer_add_light(&r,V3(0,1,5),-1,RGBA(1,1,1,0))) return 1;
            }
            renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.34f,.29f,.43f),0,.58f);
            renderer_terrain(&r,&gpu);
            renderer_ui_begin(&r);
            light_near[lit]=pixel_energy(read,120,210);
            light_far[lit]=pixel_energy(read,290,160);
        }
        if(light_near[1]-light_near[0]<40 || abs(light_far[1]-light_far[0])>2) {
            fprintf(stderr,"Local lantern failed profile %d: near %d/%d, far %d/%d\n",
                    profile,light_near[0],light_near[1],light_far[0],light_far[1]);
            return 1;
        }
    }
    /* One camera sees both restored and blighted soil on each profile.
       The entire view stays unchanged once the patch is moved away. */
    r.moonlight=0;
    for(int profile=0;profile<=1;profile++) {
        r.low_end=profile==0;
        r.grade=(LeafColorGrade){.84f,1.17f,1.18f,.16f,.004f,
                                 RGBA(.91f,.92f,1.05f,.28f),RGBA(1.04f,1.01f,.94f,.20f)};
        renderer_clear_lights(&r,V3(0,1,5),profile);
        renderer_clear_pigment(&r,true,V3(0,0,0));
        for(int i=0;i<LEAF_PIGMENT_ZONES;i++)
            renderer_add_pigment(&r,80.f+i*4,90.f,8.f);
        if (!renderer_add_pigment(&r,-.72f,5.86f,3.3f) ||
            r.pigment_zones[0][0]>-.7f || r.zone_count!=LEAF_PIGMENT_ZONES) return 1;
        renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.34f,.29f,.43f),0,.8f);
        renderer_terrain(&r,&gpu);
        renderer_ui_begin(&r);
        ui_rect(&r,0,0,30,30,RGB(1,0,0));
        renderer_ui_end(&r);
        unsigned char near[4], far_color[4], hud[4];
        read(120,HEIGHT-211,1,1,RGBA_FORMAT,BYTE_TYPE,near);
        read(290,HEIGHT-161,1,1,RGBA_FORMAT,BYTE_TYPE,far_color);
        read(15,HEIGHT-16,1,1,RGBA_FORMAT,BYTE_TYPE,hud);
        if(near[1]-near[0]<12 || abs((int)far_color[0]-far_color[1])>1 ||
            abs((int)far_color[1]-far_color[2])>1 || hud[0]<250 || hud[1]>5 || hud[2]>5) {
            fprintf(stderr,"Pigment/grade failed profile %d: near %d,%d,%d / far %d,%d,%d\n",
                    profile,near[0],near[1],near[2],far_color[0],far_color[1],far_color[2]);
            return 1;
        }
    }
    renderer_clear_pigment(&r,false,V3(0,0,0));
    renderer_clear_lights(&r,V3(0,0,0),0);
    r.low_end=true;
    int material[2];
    for(int i=0;i<2;i++) {
        if(i) for(size_t v=0;v<tower.count;v++) {
            tower.v[v].surface[0]=150; /* authored roughness */
            tower.v[v].surface[2]=185; /* emissive pigment */
        }
        renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.34f,.29f,.43f),0,.8f);
        renderer_dynamic(&r,&tower,false);
        renderer_ui_begin(&r);
        material[i]=pixel_energy(read,WIDTH/2,HEIGHT/2-45);
    }
    if(material[1]-material[0]<40) {
        fprintf(stderr,"Packed per-vertex emission not drawn: %d/%d\n",material[0],material[1]);
        return 1;
    }
    /* The original optics are actual GPU vertex attributes. Reflection on
       the same authored pigment increases the sampled sky-facing energy. */
    r.low_end=false;
    int optics[2];
    for(int i=0;i<2;i++) {
        for(size_t v=0;v<tower.count;v++) {
            memset(tower.v[v].surface,0,4);
            memset(tower.v[v].optics,0,4);
            tower.v[v].surface[0]=140;
            tower.v[v].optics[1]=i?255:0;
            tower.v[v].optics[2]=i?255:0;
            tower.v[v].optics[3]=i?255:0;
        }
        renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.34f,.29f,.43f),0,.8f);
        renderer_dynamic(&r,&tower,false);
        renderer_ui_begin(&r);
        optics[i]=pixel_energy(read,WIDTH/2,HEIGHT/2-45);
    }
    if(optics[1]-optics[0]<4) {
        fprintf(stderr,"Optical attributes not drawn: %d/%d\n",optics[0],optics[1]);
        return 1;
    }
    /* Paper grain is anchored to screen, not a per-frame random flash.
       Test the same static matte foreground and time-advanced world. */
    r.low_end=false;
    r.grade=(LeafColorGrade){.84f,1.17f,1.18f,.16f,.004f,
                             RGBA(.91f,.92f,1.05f,.28f),RGBA(1.04f,1.01f,.94f,.20f)};
    unsigned char paper[2][4];
    for(int i=0;i<2;i++) {
        renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.34f,.29f,.43f),i*3,.8f);
        renderer_terrain(&r,&gpu);
        renderer_dynamic(&r,&tower,false);
        renderer_ui_begin(&r);
        read(120,HEIGHT-211,1,1,RGBA_FORMAT,BYTE_TYPE,paper[i]);
        if(i==1 && getenv("LEAF_STYLE_CAPTURE"))
            renderer_capture(&r,getenv("LEAF_STYLE_CAPTURE"));
    }
    for(int i=0;i<3;i++) if(abs((int)paper[0][i]-paper[1][i])>1) {
        fprintf(stderr,"Static paper grain flickered at fixed matte sample\n");
        return 1;
    }
    /* Live water material: both tiers remain teal and animated, even when
       ground is substrate-free. Sample a grid to detect painted ring motion. */
    for (size_t v=0;v<terrain.count;v++) ground[v].color=RGBA(.18f,.47f,.53f,1.f);
    enum { PATCH=40 };
    unsigned char swatches[2][PATCH*PATCH*4];
    r.saturation=1;
    for(int profile=0;profile<2;profile++) {
        r.low_end=profile==0;
        for(int frame=0;frame<2;frame++) {
            renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.68f,.75f,.78f),frame*2.f,1);
            renderer_dynamic(&r,&terrain,true);
            renderer_ui_begin(&r);
            read(WIDTH/2-PATCH/2, HEIGHT/2-PATCH, PATCH,PATCH,RGBA_FORMAT,BYTE_TYPE,swatches[frame]);
        }
        int changes=0, teal=0;
        for (int i=0;i<PATCH*PATCH*4;i+=4) {
            if(swatches[0][i+1]>swatches[0][i]+15 && swatches[0][i+2]>swatches[0][i]+12) teal++;
            if(abs((int)swatches[0][i+1]-swatches[1][i+1])>2) changes++;
        }
        if(teal<PATCH*PATCH*3/4 || changes<PATCH*PATCH/20) {
            fprintf(stderr,"Water missing painted pigment or animation tier %d: teal=%d changes=%d\n",profile,teal,changes);
            return 1;
        }
    }
    /* Exercise the actual hardware indexed path with explicit UVs and three
       supplied GPU material maps. The same geometry must respond to the map,
       in both graphics profiles, without changing the untextured draw path. */
    Mesh sample={0};
    mesh_box(&sample,V3(0,1,0),V3(.9f,.9f,.9f),0,RGB(1,1,1));
    LeafIndexedMesh indexed={0};GpuIndexedMesh indexed_gpu={0};GpuMaterial red={0},blue={0},bright={0},dark={0},tilted={0};
    const uint8_t ar[]={230,35,25,255},ab[]={25,35,230,255},nm[]={128,128,255,255},orm[]={255,180,0,255};
    if(!indexed_from_mesh(&indexed,&sample,NULL,LEAF_UV_BOX,V3(0,1,0),V3(1.8,1.8,1.8))||
       !gpu_indexed_upload(&indexed_gpu,&indexed)||
       !gpu_material_upload(&red,ar,nm,orm,1,1,1,1)||
       !gpu_material_upload(&blue,ab,nm,orm,1,1,1,1))return 1;
    for(int mapping=0;mapping<2;mapping++)for(int profile=0;profile<2;profile++)for(int palette=0;palette<2;palette++){
        red.triplanar=blue.triplanar=mapping!=0;
        r.low_end=profile!=0;r.saturation=1;
        renderer_begin(&r,WIDTH,HEIGHT,V3(0,1.5f,4.5f),V3(0,1,0),RGB(.55f,.56f,.62f),0,1);
        renderer_indexed(&r,&indexed_gpu,palette?&blue:&red);
        renderer_ui_begin(&r);
        unsigned char color[4];read(WIDTH/2,HEIGHT/2,1,1,RGBA_FORMAT,BYTE_TYPE,color);
        if((palette==0&&(int)color[0]-color[2]<35)||(palette==1&&(int)color[2]-color[0]<35)){
            fprintf(stderr,"Indexed material palette failed %d/%d: %u %u %u\n",profile,palette,color[0],color[1],color[2]);return 1;
        }
    }
    const uint8_t white[]={255,255,255,255},occluded[]={55,180,0,255},slant[]={230,128,200,255};
    if(!gpu_material_upload(&bright,white,nm,orm,1,1,1,1)||
       !gpu_material_upload(&dark,white,nm,occluded,1,1,1,1)||
       !gpu_material_upload(&tilted,white,slant,orm,1,1,1,1))return 1;
    int energies[3];GpuMaterial *samples[]={&bright,&dark,&tilted};
    for(int mapping=0;mapping<2;mapping++){
    for(int i=0;i<3;i++){
        samples[i]->triplanar=mapping!=0;
        r.low_end=false;r.saturation=1;
        renderer_begin(&r,WIDTH,HEIGHT,V3(0,1.5f,4.5f),V3(0,1,0),RGB(.55f,.56f,.62f),0,1);
        renderer_indexed(&r,&indexed_gpu,samples[i]);renderer_ui_begin(&r);
        energies[i]=pixel_energy(read,WIDTH/2,HEIGHT/2);
    }
    if(energies[0]-energies[1]<100||abs(energies[0]-energies[2])<12){
        fprintf(stderr,"Indexed ORM/normal relief failed: %d %d %d\n",energies[0],energies[1],energies[2]);return 1;
    }
    }
    gpu_material_free(&bright);gpu_material_free(&dark);gpu_material_free(&tilted);
    gpu_material_free(&red);gpu_material_free(&blue);gpu_indexed_free(&indexed_gpu);
    indexed_free(&indexed);mesh_free(&sample);
    /* Dense procedural scenes must not silently switch off post-processing. */
    r.low_end=false;
    renderer_begin(&r,WIDTH,HEIGHT,V3(8,6,10),V3(0,0,0),RGB(.68f,.75f,.78f),0,1);
    Mesh dense={.count=330000};
    dense.v=calloc(dense.count,sizeof *dense.v);
    if(!dense.v) return 1;
    renderer_dynamic(&r,&dense,false);
    if(r.immediate || r.stream_count!=dense.count) {
        fprintf(stderr,"Deferred frame budget regressed: %zu/%zu\n",r.stream_count,dense.count);
        free(dense.v);return 1;
    }
    renderer_ui_begin(&r);
    free(dense.v);
    gpu_mesh_free(&gpu);
    mesh_free(&tower);
    renderer_destroy(&r);
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(win);
    SDL_Quit();
    puts("Leaf GLES2: dynamic shadow, low-end fallback, grayscale sky/world, independent HUD, local bloom, shot FOV, world-space moon, directional AA, local lanterns, per-fragment restoration, grading, packed optical materials, indexed GPU UV/triplanar material maps, weather cloud deck, animated water and dense frame budget passed");
    return 0;
}
