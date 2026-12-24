#include "../Leaf/topology.h"
/* Build with Leaf/{audio,math,model,geometry,animation}.c and
   Tanuki/hero_models.c. No window, external assets, or audio device required. */
#include "../Leaf/audio.h"
#include "../Tanuki/hero_models.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FRAMES 4096
static float buf[2 * FRAMES];
static double energy(const float *samples) {
    double e = 0;
    for (int i = 0; i < FRAMES * 2; ++i) {
        assert(isfinite(samples[i]));
        assert(fabsf(samples[i]) <= 1);
        e += samples[i] * samples[i];
    }
    return e;
}
static void audio_tests(void) {
    LeafAudio *a = calloc(1, sizeof *a);
    assert(a);
    leaf_audio_scene(a, LEAF_REGION_MEADOW, LEAF_MUSIC_WORLD, LEAF_AMBIENCE_AUTO, 1, 1, 1, 1);
    assert(a->score.bpm == 84);
    assert(a->score.count > 90 && a->score.count < LEAF_SCORE_NOTES);
    assert(!strcmp(leaf_audio_theme_name(0, LEAF_MUSIC_WORLD), "Mothlight Meadow"));
    leaf_audio_render(a, buf, FRAMES, 44100);
    assert(energy(buf) > .05);
    double cursor = a->sample;
    leaf_audio_scene(a, LEAF_REGION_ORCHARD, LEAF_MUSIC_WORLD, LEAF_AMBIENCE_AUTO, 1, 1, 1, 1);
    assert(a->fading_sample == cursor && a->crossfade == 0);
    assert(a->score.bpm == 90 && a->sample == 0);
    leaf_audio_render(a, buf, FRAMES, 44100);
    assert(energy(buf) > .05 && a->crossfade > 0 && a->crossfade < 1);
    leaf_audio_scene(a, LEAF_REGION_ORCHARD, LEAF_MUSIC_WORLD, LEAF_AMBIENCE_AUTO, 1, 1, 1, 1);
    assert(a->sample == FRAMES && a->crossfade > 0);
    leaf_audio_scene(a, LEAF_REGION_ORCHARD, LEAF_MUSIC_BATTLE, LEAF_AMBIENCE_RAIN, 0, 1, 1, 1);
    leaf_audio_cue(a, LEAF_CUE_FIRE, 1, 0);
    leaf_audio_render(a, buf, FRAMES, 44100);
    assert(energy(buf) == 0);
    memset(a, 0, sizeof *a);
    leaf_audio_cue(a, LEAF_CUE_HEAL, 1, 1);
    leaf_audio_render(a, buf, FRAMES, 44100);
    assert(energy(buf) > .1);
    for (int i = 0; i < FRAMES; ++i)
        assert(buf[2 * i] == 0);
    leaf_audio_scene(a, LEAF_REGION_MEADOW, LEAF_MUSIC_INTRO, LEAF_AMBIENCE_QUIET, 1, 1, 0, 0);
    assert(a->score.one_shot && a->score.length == 33);
    assert(a->score.notes[0].pitch == 50 && fabsf(a->score.notes[0].duration - 4.6f) < .001);
    free(a);
}
static void check_mesh(const Mesh *m) {
    assert(m->count > 1000 && !m->failed);
    for (size_t i = 0; i < m->count; ++i) {
        Vec3 p = m->v[i].position;
        assert(isfinite(p.x) && isfinite(p.y) && isfinite(p.z));
        assert(vlen(p) < 3);
    }
}
static void source_tail_tests(void){
    /* Pose keys and bounds sampled from the untouched source bake.
       Native sampling is deliberately smaller, not a baked Lisp asset. */
    const struct {float phase,wag,curl;int index;} keys[]={
        {0.0f,0.0f,0.0f,3},
        {0.8f,0.0f,0.0f,3},
        {1.6f,0.0f,0.0f,3},
        {2.4f,0.0f,0.0f,3},
        {3.2f,0.0f,0.0f,3},
        {4.8f,0.0f,0.0f,3},
        {0.0f,0.0f,0.4f,3},
        {0.8f,0.0f,0.4f,3},
        {1.6f,0.0f,0.4f,3},
        {2.4f,0.0f,0.4f,3},
        {3.2f,0.0f,0.4f,3},
        {4.8f,0.0f,0.4f,3},
        {0.0f,0.0f,0.85f,4},
        {0.8f,0.0f,0.85f,4},
        {1.6f,0.0f,0.85f,4},
        {2.4f,0.0f,0.85f,4},
        {3.2f,0.0f,0.85f,4},
        {4.8f,0.0f,0.85f,4},
        {0.0f,0.2f,0.0f,3},
        {0.8f,0.2f,0.0f,3},
        {1.6f,0.2f,0.0f,3},
        {2.4f,0.2f,0.0f,4},
        {3.2f,0.2f,0.0f,3},
        {4.8f,0.2f,0.0f,3},
        {0.0f,0.2f,0.4f,3},
        {0.8f,0.2f,0.4f,3},
        {1.6f,0.2f,0.4f,4},
        {2.4f,0.2f,0.4f,4},
        {3.2f,0.2f,0.4f,4},
        {4.8f,0.2f,0.4f,3},
        {0.0f,0.2f,0.85f,4},
        {0.8f,0.2f,0.85f,4},
        {1.6f,0.2f,0.85f,4},
        {2.4f,0.2f,0.85f,5},
        {3.2f,0.2f,0.85f,4},
        {4.8f,0.2f,0.85f,3},
        {0.0f,0.65f,0.0f,2},
        {0.8f,0.65f,0.0f,3},
        {1.6f,0.65f,0.0f,4},
        {2.4f,0.65f,0.0f,5},
        {3.2f,0.65f,0.0f,4},
        {4.8f,0.65f,0.0f,2},
        {0.0f,0.65f,0.4f,2},
        {0.8f,0.65f,0.4f,3},
        {1.6f,0.65f,0.4f,5},
        {2.4f,0.65f,0.4f,5},
        {3.2f,0.65f,0.4f,5},
        {4.8f,0.65f,0.4f,2},
        {0.0f,0.65f,0.85f,3},
        {0.8f,0.65f,0.85f,4},
        {1.6f,0.65f,0.85f,5},
        {2.4f,0.65f,0.85f,6},
        {3.2f,0.65f,0.85f,5},
        {4.8f,0.65f,0.85f,2},
        {0.0f,1.0f,0.0f,1},
        {0.8f,1.0f,0.0f,3},
        {1.6f,1.0f,0.0f,5},
        {2.4f,1.0f,0.0f,6},
        {3.2f,1.0f,0.0f,5},
        {4.8f,1.0f,0.0f,1},
        {0.0f,1.0f,0.4f,1},
        {0.8f,1.0f,0.4f,3},
        {1.6f,1.0f,0.4f,6},
        {2.4f,1.0f,0.4f,6},
        {3.2f,1.0f,0.4f,5},
        {4.8f,1.0f,0.4f,1},
        {0.0f,1.0f,0.85f,2},
        {0.8f,1.0f,0.85f,4},
        {1.6f,1.0f,0.85f,6},
        {2.4f,1.0f,0.85f,6},
        {3.2f,1.0f,0.85f,6},
        {4.8f,1.0f,0.85f,2},
    };
    for(unsigned i=0;i<sizeof keys/sizeof keys[0];i++)
        assert(poko_tail_pose_index(keys[i].phase,keys[i].wag,keys[i].curl)==keys[i].index);
    const float ref[7][6]={
        {-0.15971544f,0.23807347f,-0.12831253f,0.23127852f,-0.74792033f,0.09655618f},
        {-0.16185772f,0.18692751f,-0.12843280f,0.21823500f,-0.76987463f,0.09671605f},
        {-0.16550419f,0.17525803f,-0.12862259f,0.20901069f,-0.79316854f,0.09687592f},
        {-0.17180422f,0.17180528f,-0.12902392f,0.20142286f,-0.81655700f,0.09703579f},
        {-0.17520090f,0.16570784f,-0.12861700f,0.20898223f,-0.79220504f,0.09687269f},
        {-0.18681294f,0.16185904f,-0.12842390f,0.21844758f,-0.76927330f,0.09670960f},
        {-0.23851270f,0.15971622f,-0.12829919f,0.23164397f,-0.74722280f,0.09654651f},
    };float worst=0;
    const Mesh *rest=poko_tail_pose_mesh(3);
    assert(rest&&rest->count);
    for(int j=0;j<7;j++){
        const Mesh *m=poko_tail_pose_mesh(j);
        assert(m&&m->count==rest->count);
        float bounds[6]={INFINITY,-INFINITY,INFINITY,-INFINITY,INFINITY,-INFINITY};
        bool differs=false;
        for(size_t i=0;i<m->count;i++){
            Vec3 p=m->v[i].position;
            float v[]={p.x,p.y,p.z};
            for(int k=0;k<3;k++){bounds[k*2]=fminf(bounds[k*2],v[k]);bounds[k*2+1]=fmaxf(bounds[k*2+1],v[k]);}
            differs|=vlen(vsub(p,rest->v[i].position))>.005f;
            assert(fabsf(vlen(m->v[i].normal)-1)<.01f);
        }
        assert(j==3||differs);
        MeshTopology topo;assert(mesh_topology(m,.00001f,&topo));
        assert(topo.watertight&&topo.signed_volume>0);
        for(int k=0;k<6;k++){float delta=fabsf(ref[j][k]-bounds[k]);worst=fmaxf(worst,delta);assert(delta<.005f);}
    }
    printf("Source tail keys: %zu, seven watertight baked poses, max bound error %.6fm\n",sizeof keys/sizeof keys[0],worst);
}
static void wardrobe_tests(void) {
    assert(hero_models_init());
    source_tail_tests();
    Mesh mesh = {0};
    ModelRoot root = {V3(0, 0, 0), 0, 1};
    uint8_t outfit[3] = {0};
    model_poko_outfit(&mesh, root, .6f, .4f, 0, 0, 0, false, outfit);
    size_t default_count = mesh.count;
    check_mesh(&mesh);
    /* Portrait pose: all four paws visibly contact the same ground plane.
       Talking is artwork on one skull, not a new mouth or eye object. */
    Mesh portrait={0}, talking={0};
    model_poko(&portrait,root,.60f,0,0,0,0,false);
    model_poko(&talking,root,.60f,0,0,0,0,true);
    assert(portrait.count==talking.count);
    bool contact[4]={false}, expression_changed=false;
    for(size_t i=0;i<portrait.count;i++) {
        Vertex a=portrait.v[i], b=talking.v[i];
        assert(vlen(vsub(a.position,b.position))<.00001f);
        assert(vlen(vsub(a.normal,b.normal))<.00001f);
        if(a.position.y<.012f&&fabsf(a.position.x)>.12f) {
            int side=a.position.x>0;
            if(a.position.z>.28f) contact[side]=true;
            if(a.position.z<-.03f) contact[2+side]=true;
        }
        if(fabsf(a.color.r-b.color.r)>.08f) expression_changed=true;
    }
    for(int k=0;k<4;k++) assert(contact[k]);
    assert(expression_changed);
    Mesh seated={0},hurt={0};
    model_poko_animated(&seated,root,.60f,0,0,0,0,false,outfit,1,0);
    model_poko_animated(&hurt,root,.60f,0,0,0,0,false,outfit,0,.8f);
    assert(seated.count==portrait.count&&hurt.count==portrait.count);
    check_mesh(&seated);check_mesh(&hurt);
    float moved=0;
    for(size_t v=0;v<seated.count;v++) moved=fmaxf(moved,vlen(vsub(seated.v[v].position,portrait.v[v].position)));
    assert(moved>.15f);
    mesh_free(&seated);mesh_free(&hurt);
    mesh_free(&portrait);mesh_free(&talking);
    for (int slot = 0; slot < 3; slot++) {
        for (int value = 1; value < hero_outfit_count(slot); value++) {
            assert(strlen(hero_outfit_name(slot, value)) > 0);
            outfit[slot] = (uint8_t)value;
            mesh_clear(&mesh);
            model_poko_outfit(&mesh, root, .6f, .4f, 0, 0, 0, false, outfit);
            assert(mesh.count != default_count);
            check_mesh(&mesh);
        }
        outfit[slot] = 0;
    }
    uint8_t serpent[] = {3, 1, 1};
    mesh_clear(&mesh);
    model_serpent_hero_outfit(&mesh, root, .6f, .4f, 0, 0, 0, false, serpent);
    check_mesh(&mesh);
    /* Check both procedural rigs through extreme combined preview poses. */
    for (int race = 0; race <= 1; ++race) {
        for (int pose = 0; pose < 6; ++pose) {
            mesh_clear(&mesh);
            float gait = pose == 1 || pose == 5;
            float cast = pose == 2 || pose == 5;
            float strike = pose == 3 || pose == 5;
            float roll = pose == 4;
            void (*emit)(Mesh *, ModelRoot, float, float, float, float, float, bool) =
                race ? model_serpent_hero : model_poko;
            emit(&mesh, root, .63f + pose*.21f, gait, cast, strike, roll, pose == 3);
            check_mesh(&mesh);
            for (size_t i = 0; i < mesh.count; ++i)
                assert(mesh.v[i].position.y > -.04f);
        }
    }
    Vec3 traveler = V3(8,1,-3);
    ModelRoot companion = cho_orbit(traveler,0,false);
    assert(fabsf(companion.origin.x-9.3f)<.001f && companion.scale==2.4f);
    assert(cho_orbit(traveler,2,true).origin.y>4);
    ModelRoot arena_cho=cho_arena_orbit(traveler,0,false);
    assert(fabsf(arena_cho.origin.x-6.7f)<.001f&&arena_cho.scale==2.4f);
    Mesh cho_opaque={0},cho_glow={0};
    model_cho_source(&cho_opaque,&cho_glow,(ModelRoot){V3(0,0,0),arena_cho.yaw,2.4f},2.704f,.2f);
    check_mesh(&cho_opaque);check_mesh(&cho_glow);
    assert(cho_glow.v[0].surface[0]==6);
    mesh_free(&cho_opaque);mesh_free(&cho_glow);
    mesh_clear(&mesh);
    model_cho(&mesh,(ModelRoot){V3(0,0,0),0,2.4f},.47f,1.4f);
    check_mesh(&mesh);
    size_t joined_count=mesh.count;
    mesh_clear(&mesh);
    model_cho_body(&mesh,(ModelRoot){V3(0,0,0),0,2.4f},.47f,1.4f);
    size_t body_count=mesh.count;
    for (size_t i=0;i<body_count;i++) assert(mesh.v[i].color.a==1);
    mesh_clear(&mesh);
    model_cho_wings(&mesh,(ModelRoot){V3(0,0,0),0,2.4f},.47f,1.4f);
    check_mesh(&mesh);
    bool feather=false,solid_silk=false,painted_spot=false,left=false,right=false;
    for (size_t i=0;i<mesh.count;i++) {
        const Vertex v=mesh.v[i];
        feather|=v.color.a<.25f;solid_silk|=v.color.a>.85f;
        painted_spot|=v.color.b>v.color.r;
        left|=v.position.x<-.1f;right|=v.position.x>.1f;
    }
    assert(feather&&solid_silk&&painted_spot&&left&&right);
    assert(body_count+mesh.count==joined_count);
    /* Real moth wings and tranquil wisp use distinct generated glow geometry. */
    Mesh body={0},glow={0},perched={0};
    model_source_moth(&body,&glow,root,.11f,0);
    model_source_moth(&body,&perched,root,.11f,1);
    assert(glow.count>1000&&glow.count==perched.count);
    bool wing_changed=false;for(size_t i=0;i<glow.count;i++){
        wing_changed|=vlen(vsub(glow.v[i].position,perched.v[i].position))>.01f;
        assert(perched.v[i].surface[0]>glow.v[i].surface[0]);
    }
    assert(wing_changed);
    mesh_clear(&glow);mesh_clear(&perched);
    model_source_wisp(&glow,root,.5f,0,false,0);
    model_source_wisp(&perched,root,.5f,1,false,0);
    assert(glow.count==perched.count&&glow.count>1000);
    assert(glow.v[0].color.b>perched.v[0].color.b&&perched.v[0].surface[0]>glow.v[0].surface[0]);
    mesh_free(&body);mesh_free(&glow);mesh_free(&perched);
    mesh_clear(&mesh);
    model_bunbuku(&mesh,root,1.31f,1,.2f);
    check_mesh(&mesh);
    bool gleaming=false,matte=false;
    for (size_t i=0;i<mesh.count;i++) {
        gleaming|=mesh.v[i].surface[2]>150;
        matte|=mesh.v[i].surface[0]>210&&mesh.v[i].surface[2]==0;
    }
    assert(gleaming&&matte);
    mesh_clear(&mesh);
    model_ume(&mesh,(ModelRoot){V3(0,0,0),0,.85f},.8f,1);
    check_mesh(&mesh);
    for (int i=FOLK_GAMA; i<=FOLK_FUKURO; ++i) {
        mesh_clear(&mesh);
        model_margin_folk(&mesh,root,(MarginFolk)i,1.17f);
        check_mesh(&mesh);
    }
    mesh_free(&mesh);
    hero_models_destroy();
}
int main(void) {
    audio_tests();
    wardrobe_tests();
    puts("R9 audio and outfit regression tests passed.");
    return 0;
}
