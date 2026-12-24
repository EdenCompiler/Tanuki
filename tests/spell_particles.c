#include "../Tanuki/models.h"
#include "../Leaf/particles.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void check_mesh(const Mesh *m) {
    assert(!m->failed && m->count > 54 && m->count % 3 == 0);
    for (size_t i = 0; i < m->count; ++i) {
        Vec3 p = m->v[i].position, n = m->v[i].normal;
        assert(isfinite(p.x) && isfinite(p.y) && isfinite(p.z));
        assert(isfinite(n.x) && isfinite(n.y) && isfinite(n.z));
    }
}

static void check_analytic_particles(Mesh *m) {
    LeafEmitter e={.kind=LEAF_DROPLET,.origin=V3(0,0,0),.start=3,
        .duration=.85f,.count=21,.radius=.85f,.size=.075f,.speed=2.f,.gravity=-6,
        .seed=14,.from=RGBA(.14f,.48f,.80f,.72f),.to=RGBA(.24f,.66f,1,0)};
    LeafParticleSample earlier={0},later={0},again={0};
    assert(!leaf_particle_sample(&e,2.99f,2,&earlier));
    assert(!leaf_particle_sample(&e,3.86f,2,&earlier));
    assert(!leaf_particle_sample(&e,3.3f,21,&earlier));
    assert(leaf_particle_sample(&e,3.3f,2,&earlier));
    assert(leaf_particle_sample(&e,3.6f,2,&later));
    assert(leaf_particle_sample(&e,3.3f,2,&again));
    assert(xzdist(later.position,e.origin)>xzdist(earlier.position,e.origin));
    assert(vlen(vsub(earlier.position,again.position))==0);
    assert(earlier.position.y>later.position.y);
    LeafParticlePass pass={V3(1,0,0),V3(0,1,0),8,false};
    leaf_emitter_paint(m,&pass,&e,3.3f);
    check_mesh(m);
    assert(pass.remaining==0 && m->count < 500);
    bool rim=false,core=false;
    for(size_t i=0;i<m->count;++i) {
        rim |= m->v[i].color.a==0;
        core |= m->v[i].color.a>.3f;
    }
    assert(rim&&core);
    mesh_clear(m);
    LeafParticleSample glyph={.position=V3(1,2,3),.color=RGB(1,.5f,.2f),.size=.28f,.glyph=7};
    pass=(LeafParticlePass){V3(1,0,0),V3(0,1,0),2,false};
    leaf_particle_atlas(m,&pass,LEAF_GLYPH,&glyph);
    leaf_particle_atlas(m,&pass,LEAF_STAR,&glyph);
    assert(m->count==12&&!pass.remaining&&m->v[0].surface[0]==6);
    assert(m->v[0].surface[1]==0&&m->v[6].surface[1]==255&&m->v[1].optics[0]==255);
    assert(fabsf(m->v[0].position.x-.72f)<.001f);
    mesh_clear(m);

    Game *g=calloc(1,sizeof *g);
    assert(g);
    g->time=4;
    g->fields[0]=(Field){.active=true,.atmospheric=true,.source=ARCANE,.element=FIRE,
                         .radius=4,.height=5,.life=4};
    g->doses[0]=(Dose){V3(1,0,1),WATER,3.65f,1.3f};
    model_spell_particles(m,g,V3(0,3,-9),V3(0,1,0),V3(0,0,0),"seal Heal { mend 5; }",
                          MANDALA,false,.55f,true,false);
    check_mesh(m);
    assert(g->time==4 && g->fields[0].life==4 && g->doses[0].life==3.65f);
    mesh_clear(m);
    free(g);
}

static float peak_y(const Mesh *m) {
    float highest=-100.f;
    for(size_t i=0;i<m->count;++i) highest=fmaxf(highest,m->v[i].position.y);
    return highest;
}
static void check_painted_residue(Mesh *m) {
    Game *g=calloc(1,sizeof *g);
    assert(g);
    g->time=3;
    g->doses[0]=(Dose){V3(0,0,0),WATER,3.6f,1};
    model_spell_residue(m,g,V3(0,0,0),20,true);
    check_mesh(m);
    float shallow=peak_y(m);
    mesh_clear(m);
    g->doses[0].radius=2;
    model_spell_residue(m,g,V3(0,0,0),20,true);
    check_mesh(m);
    assert(peak_y(m)>shallow*1.5f);
    mesh_clear(m);
    g->doses[0]=(Dose){V3(0,0,0),CHARGE,3.9f,1.3f};
    model_spell_residue(m,g,V3(0,0,0),20,true);
    check_mesh(m);
    assert(peak_y(m)>3);
    mesh_clear(m);
    g->doses[0].life=3;
    model_spell_residue(m,g,V3(0,0,0),20,true);
    check_mesh(m);
    assert(peak_y(m)<1);
    mesh_clear(m);
    g->doses[0]=(Dose){V3(0,0,0),COLD,3.5f,1.3f};
    model_spell_residue(m,g,V3(0,0,0),20,true);
    check_mesh(m);
    assert(peak_y(m)>.5f);
    mesh_clear(m);
    g->doses[0].element=STEAM;
    model_spell_residue(m,g,V3(0,0,0),20,true);
    check_mesh(m);
    bool transparent=false;
    for(size_t i=0;i<m->count;++i) transparent|=m->v[i].color.a<.05f;
    assert(transparent && peak_y(m)>.5f);
    mesh_clear(m);
    Field f={.active=true,.atmospheric=true,.source=ARCANE,.element=FIRE,.radius=5.7f,.height=5,.life=3};
    model_field_quality(m,&f,1,true);
    check_mesh(m);
    assert(peak_y(m)>7 && m->count<9000);
    mesh_clear(m);
    Mesh volume={0};model_atmospheric_view(m,&volume,&f,1,V3(0,4,-12),true);
    assert(m->count&&volume.count&&peak_y(m)>7);
    bool flame=false,wind=false;
    for(size_t j=0;j<volume.count;j++){flame|=volume.v[j].surface[0]==191;wind|=volume.v[j].surface[0]==0;}
    assert(flame&&wind);mesh_clear(&volume);
    Mesh clouds={0},glow={0};mesh_clear(m);
    VortexArt art=model_source_vortex(m,&clouds,&volume,&glow,&f,0,V3(1,0,0),V3(0,1,0),true,false);
    assert(!art.fade&&!clouds.count&&!m->count);
    art=model_source_vortex(m,&clouds,&volume,&glow,&f,.175f,V3(1,0,0),V3(0,1,0),false,false);
    assert(fabsf(art.fade-.5f)<.001f&&art.clouds==2&&clouds.count==2*48*22*6);
    assert(art.material_bits==12&&art.ribbons==2&&art.debris==34&&art.smoke>0);
    assert(clouds.v[0].surface[3]==170&&peak_y(&clouds)>7.8f);
    mesh_clear(m);mesh_clear(&clouds);mesh_clear(&glow);mesh_clear(&volume);
    f.element=WATER;
    art=model_source_vortex(m,&clouds,&volume,&glow,&f,1,V3(1,0,0),V3(0,1,0),false,false);
    assert(art.material_bits==8&&clouds.v[0].surface[3]==255&&volume.v[0].surface[0]==64);
    mesh_clear(m);mesh_clear(&clouds);mesh_clear(&glow);mesh_clear(&volume);
    f.element=NONE;f.source=NATURAL;f.radius=4.7f;
    art=model_source_vortex(m,&clouds,&volume,&glow,&f,1,V3(1,0,0),V3(0,1,0),true,false);
    assert(art.height==6.7f&&art.radius==4.7f&&art.debris==13&&art.ribbons==2&&clouds.v[0].surface[3]==0&&!glow.count);
    mesh_free(&clouds);mesh_free(&volume);mesh_free(&glow);

    mesh_clear(m);
    free(g);
}
int main(void) {
    Mesh m={0};
    check_analytic_particles(&m);
    check_painted_residue(&m);
    mesh_free(&m);
    puts("Spell particles: deterministic sampling, ballistic droplets, bounded feathered meshes.");
}
