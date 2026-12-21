#include "../Tanuki/bestiary.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(value) do { if (!(value)) { \
    fprintf(stderr,"bestiary rig fixture line %d: %s\n",__LINE__,#value); exit(1); \
} } while (0)

static void inspect(Mesh *m, float *floor, float *roof, float *width, float *depth) {
    CHECK(!m->failed && m->count>500 && m->count%3==0);
    Vec3 min=V3(100,100,100), max=V3(-100,-100,-100);
    for (size_t i=0;i<m->count;++i) {
        Vertex *v=&m->v[i];
        CHECK(isfinite(v->position.x) && isfinite(v->position.y) && isfinite(v->position.z));
        CHECK(isfinite(v->normal.x) && isfinite(v->normal.y) && isfinite(v->normal.z));
        min=V3(fminf(min.x,v->position.x),fminf(min.y,v->position.y),fminf(min.z,v->position.z));
        max=V3(fmaxf(max.x,v->position.x),fmaxf(max.y,v->position.y),fmaxf(max.z,v->position.z));
    }
    *floor=min.y; *roof=max.y; *width=max.x-min.x; *depth=max.z-min.z;
}

int main(void) {
    Mesh mesh={0};
    const ModelRoot root={V3(0,0,0),0,1};
    for (Species s=LANTERN_MOTH;s<=REDACTOR;++s) {
        Creature c={.species=s,.hp=100,.max_hp=100,.alive=true};
        beast_model(&mesh,&c,root,.77f,0);
        float low,high,width,depth;
        inspect(&mesh,&low,&high,&width,&depth);
        CHECK(low > -.27f && high < 8.5f);
        CHECK(width>.8f && depth>.7f);
        if (s==LANTERN_MOTH) CHECK(width>2 && low>0); /* wide airborne wings */
        if (s==RED_SENTINEL) CHECK(depth>width*1.45f); /* quadruped, not the Warden body */
        if (s==ASTRONOMER) CHECK(width>1.9f); /* revolving astrolabe outline */
        if (s==REDACTOR) {
            CHECK(high>4.6f && width>2.5f);
            size_t idle=mesh.count;
            mesh_clear(&mesh);
            c.combat_stage=2;
            c.attack_kind=ATTACK_SLAM;
            c.attack_duration=1;
            c.recover=.37f;
            beast_model(&mesh,&c,root,1.1f,0);
            float low2,high2,width2,depth2;
            inspect(&mesh,&low2,&high2,&width2,&depth2);
            CHECK(mesh.count>idle); /* torn pages appear in the later mask phases */
            CHECK(fabsf(high-high2)>.25f); /* the staff and upper body follow slam */
        }
        mesh_clear(&mesh);
    }
    /* Starter foes use their authored silhouette, animated body, and
       selective emissive eyes rather than full-material glowing shells. */
    for(Species s=IMP;s<=DASH;s++) {
        Creature c={.species=s,.alive=true,.shield=true,.hp=100,.max_hp=100};
        beast_model(&mesh,&c,root,.77f,0);
        float low,high,w,d;inspect(&mesh,&low,&high,&w,&d);
        CHECK(low>-.15f && high<3.5f);
        size_t golden=0,teal=0,retained=0,purple=0;
        for(size_t n=0;n<mesh.count;n++) {
            Vertex *v=&mesh.v[n];
            golden+=v->surface[2]>80;
            retained+=v->art[0]>=178;purple+=fabsf(v->color.r-.20f)<.001f&&fabsf(v->color.g-.10f)<.001f&&fabsf(v->color.b-.30f)<.001f;
            teal+=fabsf(v->color.r-.12f)<.001f&&fabsf(v->color.g-.30f)<.001f&&fabsf(v->color.b-.38f)<.001f;
        }
        CHECK(golden>20&&golden<mesh.count/2);CHECK(retained==mesh.count);
        if(s==IMP||s==DASH)CHECK(purple>500);
        if(s==SHELL)CHECK(teal>100);
        Vec3 old=mesh.v[0].position;
        mesh_clear(&mesh);
        c.attack=.2f;c.attack_duration=1;
        beast_model(&mesh,&c,root,.77f,0);
        CHECK(vlen(vsub(old,mesh.v[0].position))>.01f);
        mesh_clear(&mesh);
    }
    /* Three fully articulated low-profile imps now fit the existing
       170k outline budget. Source additive facial parts stay separate. */
    Creature imp={.species=IMP,.alive=true,.hp=40,.max_hp=40};
    FoePose emergence=FoePose_rest();emergence.clock=2.704f;emergence.emerge=.497f;
    Mesh glows={0};beast_model_render_pose(&mesh,&imp,root,emergence,true);
    size_t built=mesh.count;
    beast_imp_glow_extract(&mesh,0,&glows);
    CHECK(mesh.count+glows.count==built&&mesh.count*3<170000&&glows.count>500);
    CHECK(built<55000);
    for(size_t i=0;i<mesh.count;i++)CHECK(mesh.v[i].art[2]!=250);
    bool eye=false,mouth=false;
    for(size_t i=0;i<glows.count;i++){eye|=glows.v[i].surface[0]>=114&&glows.v[i].surface[0]<=116;mouth|=glows.v[i].surface[0]==51;}
    CHECK(eye&&mouth);
    printf("Compact ink imp: %zu opaque vertices + %zu additive, three creatures within existing ink budget.\n",mesh.count,glows.count);
    mesh_free(&glows);mesh_clear(&mesh);
    /* Punctuation foes: source-colored connected anatomy, independent
       summon poses, world-anchored head and a visibly hinged jaw. */
    const Species marks[]={COMMA,TILDE,DAGGER,AMPERSAND,GREAT_ASTERISK};
    for(int k=0;k<5;k++){
        Creature c={.species=marks[k],.alive=true,.hp=20,.max_hp=20};
        FoePose p=FoePose_rest();p.clock=1;p.emerge=1;p.guard=1;
        beast_model_pose(&mesh,&c,root,p,true);
        float low,high,w,d;inspect(&mesh,&low,&high,&w,&d);
        size_t retain=0,emit=0;for(size_t j=0;j<mesh.count;j++){retain+=mesh.v[j].art[0]>=150;emit+=mesh.v[j].surface[2]>70;}
        CHECK(retain==mesh.count&&emit>20);
        Vec3 sample[32];size_t indices[32];for(int j=0;j<32;j++){indices[j]=mesh.count*j/32;sample[j]=mesh.v[indices[j]].position;}
        mesh_clear(&mesh);p.crouch=.8f;p.lunge=.5f;beast_model_pose(&mesh,&c,root,p,true);
        float change=0;for(int j=0;j<32;j++)if(indices[j]<mesh.count)change=fmaxf(change,vlen(vsub(mesh.v[indices[j]].position,sample[j])));
        CHECK(change>.01f);
        mesh_clear(&mesh);
    }
    Creature head={.species=OPEN_PARENTHESIS,.alive=true,.hp=28,.max_hp=28,.boss_anchored=true,.boss_anchor=V3(-6,0,0)};
    FoePose p=FoePose_rest();p.clock=1;p.emerge=1;
    beast_model_pose(&mesh,&head,root,p,true);
    float low,high,w,d;inspect(&mesh,&low,&high,&w,&d);CHECK(w>6&&high>3);
    bool anchored=false;for(size_t j=0;j<mesh.count;j++)anchored|=vlen(vsub(mesh.v[j].position,V3(-6,1.2f,0)))<1.2f;
    CHECK(anchored);Vec3 sample=mesh.v[0].position;mesh_clear(&mesh);
    p.gape=1;p.lunge=.9f;beast_model_pose(&mesh,&head,root,p,true);
    CHECK(vlen(vsub(mesh.v[0].position,sample))>1.f);
    anchored=false;for(size_t j=0;j<mesh.count;j++)anchored|=vlen(vsub(mesh.v[j].position,V3(-6,1.2f,0)))<1.2f;
    CHECK(anchored);mesh_clear(&mesh);
    Creature body={.species=KAKKO_BODY,.alive=true,.hp=1,.max_hp=1};
    beast_model_pose(&mesh,&body,root,FoePose_rest(),true);inspect(&mesh,&low,&high,&w,&d);CHECK(w>12&&high>3);
    mesh_free(&mesh);
    beast_models_destroy();
    puts("Eight authored beast silhouettes, four source ink rigs, retained pigments, seven punctuation rigs and anchored jaw poses verified.");
    return 0;
}
