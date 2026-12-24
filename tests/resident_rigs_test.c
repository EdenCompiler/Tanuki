#include "../Tanuki/models.h"
#include "../Tanuki/community.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)) {fprintf(stderr,"resident rig line %d: %s\n",__LINE__,#x);exit(1);} } while(0)
static Vec3 extent(const Mesh *m) {
    Vec3 lo=V3(100,100,100),hi=V3(-100,-100,-100);
    CHECK(m->count>500&&!m->failed);
    for(size_t k=0;k<m->count;++k) {
        Vec3 p=m->v[k].position;
        CHECK(isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z));
        lo=V3(fminf(lo.x,p.x),fminf(lo.y,p.y),fminf(lo.z,p.z));
        hi=V3(fmaxf(hi.x,p.x),fmaxf(hi.y,p.y),fmaxf(hi.z,p.z));
    }
    CHECK(lo.y>-.39f);
    return vsub(hi,lo);
}

int main(void) {
    const ModelRoot root={V3(0,0,0),0,1};
    Mesh m={0};
    Creature human={.species=HUMAN,.sapient=true,.town=1,.job=JOB_HALL,.seed=37};
    CHECK(model_resident(&m,&human,root,.81f,0,false));
    Vec3 h=extent(&m);
    CHECK(h.y>1.90f && h.y>h.x);
    mesh_clear(&m);
    human.seed=194; human.town=2; human.phase=1.2f;
    CHECK(model_resident(&m,&human,root,.81f,.7f,true));
    CHECK(fabsf(extent(&m).x-h.x)>.04f);
    mesh_clear(&m);
    Creature c={.species=FOX,.sapient=true,.town=0,.job=JOB_GARDEN,.seed=64};
    CHECK(model_resident(&m,&c,root,.44f,.7f,false));
    Vec3 quad=extent(&m);
    CHECK(quad.z>quad.y);
    mesh_clear(&m);
    c.handborn=true;
    CHECK(model_resident(&m,&c,root,.44f,.7f,true));
    Vec3 biped=extent(&m);
    CHECK(biped.y>quad.y*.1f+1.42f && biped.y>biped.z);
    mesh_clear(&m);
    c.species=SERPENT;c.handborn=false;c.phase=2;
    CHECK(model_resident(&m,&c,root,1.1f,.74f,true));
    Vec3 snake=extent(&m);
    CHECK(snake.y<.7f&&snake.z>2.0f);
    mesh_clear(&m);
    c.species=DEER;c.sapient=false;c.habitat=1;c.age=30;
    CHECK(!model_resident(&m,&c,root,1.1f,.74f,true));
    CHECK(model_wildlife(&m,&c,root,1.1f,.74f));
    float young=extent(&m).y;
    mesh_clear(&m);
    c.age=340;
    CHECK(model_wildlife(&m,&c,root,1.1f,.74f));
    CHECK(extent(&m).y>young*1.58f);
    mesh_clear(&m);
    /* Wildlife poses have planted feet, non-flat normals and distinct
       silhouettes; all species retain their baseline ground plane. */
    const Species quadrupeds[]={DEER,FOX,WOLF,OTTER,HARE};
    for(size_t i=0;i<sizeof quadrupeds/sizeof *quadrupeds;i++) {
        for(int moving=0;moving<=1;moving++) {
            model_character(&m,quadrupeds[i],root,.63f,(float)moving,0,false,false);
            Vec3 bound=extent(&m);
            float miny=100.f;
            for(size_t k=0;k<m.count;k++) {
                const Vertex v=m.v[k];
                miny=fminf(miny,v.position.y);
                CHECK(isfinite(v.normal.x)&&isfinite(v.normal.y)&&isfinite(v.normal.z));
            }
            CHECK(miny>-.085f);
            if(!moving) CHECK(miny<.05f);
            CHECK(bound.z>.75f&&bound.x>.24f);
            if(quadrupeds[i]==DEER) CHECK(bound.y>1.9f);
            if(quadrupeds[i]==OTTER) CHECK(bound.z>bound.y*1.8f);
            mesh_clear(&m);
        }
    }
    /* Verify the authored resident changes on actual emitted geometry:
       wardrobe jobs should vary the same creature, and the rounded Handborn
       rigs must stay upright with finite normals and ground contacts. */
    c=(Creature){.species=FOX,.sapient=true,.town=0,.job=JOB_GARDEN,.seed=123};
    CHECK(model_resident(&m,&c,root,.81f,0,false));
    size_t farmer_vertices=m.count;
    mesh_clear(&m);
    c.job=JOB_HALL;
    CHECK(model_resident(&m,&c,root,.81f,0,false));
    CHECK(farmer_vertices!=m.count);
    mesh_clear(&m);
    const Species hands[]={HUMAN,TANUKI,HARE,FOX};
    for(size_t i=0;i<sizeof hands/sizeof *hands;i++) {
        c=(Creature){.species=hands[i],.sapient=true,.handborn=true,.town=1,.job=JOB_WORKSHOP,.seed=52};
        CHECK(model_resident(&m,&c,root,.81f,0,false));
        float miny=100.f;
        for(size_t k=0;k<m.count;++k) {
            Vertex v=m.v[k];
            CHECK(isfinite(v.normal.x)&&isfinite(v.normal.y)&&isfinite(v.normal.z));
            miny=fminf(miny,v.position.y);
        }
        CHECK(miny>-.10f && miny<.10f);
        CHECK(extent(&m).y>1.5f);
        mesh_clear(&m);
    }
    /* Distance tiers are a sampling decision, never a different avatar.
       Near dialogue uses the full sculpt even on the low-end profile. */
    CHECK(resident_render_detail(5,1,true)==2);
    CHECK(resident_render_detail(12,1,true)==1);
    CHECK(resident_render_detail(35,1,false)==0);
    CHECK(resident_render_detail(20,2,false)==2);
    const Species lod_species[]={HUMAN,TANUKI,HARE,FOX};
    for(size_t i=0;i<sizeof lod_species/sizeof *lod_species;i++) {
        c=(Creature){.species=lod_species[i],.sapient=true,.handborn=true,.town=1,.job=JOB_WORKSHOP,.seed=52};
        CHECK(model_resident_quality(&m,&c,root,.81f,.3f,false,2));
        size_t full=m.count;Vec3 full_extent=extent(&m);mesh_clear(&m);
        CHECK(model_resident_quality(&m,&c,root,.81f,.3f,false,1));
        size_t middle=m.count;Vec3 middle_extent=extent(&m);mesh_clear(&m);
        CHECK(model_resident_quality(&m,&c,root,.81f,.3f,false,0));
        size_t far=m.count;Vec3 far_extent=extent(&m);mesh_clear(&m);
        CHECK(full>middle&&middle>far&&far<full*.6f);
        CHECK(vlen(vsub(full_extent,far_extent))<.25f);
        CHECK(vlen(vsub(full_extent,middle_extent))<.15f);
        CHECK(model_resident_quality(&m,&c,root,.81f,.3f,true,0));
        size_t talk=m.count;mesh_clear(&m);
        CHECK(model_resident_quality(&m,&c,root,.81f,.3f,true,2));
        CHECK(talk==m.count);mesh_clear(&m);
        printf("LOD species %d: full %zu, middle %zu, far %zu vertices\n",lod_species[i],full,middle,far);
    }
    mesh_free(&m);
    puts("Native human, two animal civilizations, Firstborn snake and wildlife ages verified.");
}
