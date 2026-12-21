#include "../Tanuki/workshop.h"
#include "../Tanuki/hero_models.h"
#include "../Tanuki/journal.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static void test_world_paw_anchors(void) {
    Terrain *t=calloc(1,sizeof *t);
    assert(t);
    /* Analytic .30 slope on the actual native triangle heightfield. */
    for(int z=0;z<TERRAIN_STRIDE;z++)
        for(int x=0;x<TERRAIN_STRIDE;x++) t->height[z*TERRAIN_STRIDE+x]=.30f*(x*CELL_SIZE-1800);
    PokoContacts rig={0};
    ModelRoot root={V3(-85,0,-46),.25f,1.35f};
    int planted=0,swinging=0;
    Mesh m={0};
    for(int i=0;i<110;i++) {
        PokoContacts previous=rig;
        Vec3 v=rotate_y(V3(0,0,3.5f),root.yaw);
        root.origin=vadd(root.origin,vmul(v,.016f));
        root.origin.y=terrain_height(t,root.origin.x,root.origin.z);
        poko_contacts_step(&rig,t,root,v,true,true,.016f);
        for(int j=0;j<4;j++) {
            PawContact p=rig.feet[j];
            assert(isfinite(p.point.y)&&p.point.y>=terrain_height(t,p.point.x,p.point.z)+.065f*root.scale-.0002f);
            if(previous.ready&&previous.feet[j].stance&&p.stance&&
                   vlen(vsub(previous.feet[j].point,p.point))<.0001f) planted++;
            if(!p.stance) swinging++;
        }
        if(i%11==0) {
            mesh_clear(&m);
            model_poko_motion(&m,root,i*.016f,.7f,0,0,0,false,NULL,0,0,(HeroMotion){.contacts=&rig});
            for(size_t v=0;v<m.count;v++) {
                Vec3 p=m.v[v].position;
                assert(p.y>=terrain_height(t,p.x,p.z)-.012f);
            }
        }
    }
    assert(planted>5&&swinging>10);
    /* A teleport discards anchor history, and an airborne body is free. */
    root.origin.x+=10;root.origin.y=terrain_height(t,root.origin.x,root.origin.z);
    poko_contacts_step(&rig,t,root,V3(0,0,0),true,false,.016f);
    for(int j=0;j<4;j++) assert(xzdist(root.origin,rig.feet[j].point)<1);
    poko_contacts_step(&rig,t,root,V3(0,4,0),false,false,.016f);
    assert(!rig.grounded);
    printf("Poko: %d persistent stance contacts, %d swing contacts, all slope samples clear.\n",planted,swinging);
    mesh_free(&m);free(t);
}
int main(void) {
    assert(hero_models_init());
    test_world_paw_anchors();
    WorkshopView w;
    workshop_reset(&w);
    Mesh m = {0};
    uint8_t outfit[3] = {1, 1, 1};
    workshop_subject(&m, TANUKI, 0, 0, outfit);
    assert(m.count > 0 && workshop_measure(&w, &m, TANUKI) && w.triangles == m.count / 3);
    assert(WORKSHOP_POSE_COUNT==15);
    Vec3 idle_top=w.high, idle_bottom=w.low;
    for(int pose=7;pose<WORKSHOP_POSE_COUNT;pose++) {
        mesh_clear(&m);
        workshop_subject(&m,TANUKI,pose,.5f,NULL);
        assert(m.count>0 && workshop_measure(&w,&m,TANUKI));
        for(size_t j=0;j<m.count;j++) {
            Vertex v=m.v[j];
            assert(isfinite(v.position.x)&&isfinite(v.position.y)&&isfinite(v.position.z));
            assert(isfinite(v.normal.x)&&isfinite(v.normal.y)&&isfinite(v.normal.z));
        }
        if(pose==10) assert(w.high.y>idle_top.y+.2f);
        if(pose==9) assert(w.high.y<idle_top.y);
    }
    mesh_clear(&m);
    workshop_subject(&m,TANUKI,4,0,NULL);
    assert(workshop_measure(&w,&m,TANUKI) && w.low.y >= -.001f);
    assert(idle_bottom.y<.2f);
    Vec3 eye, aim;
    workshop_camera(&w, &eye, &aim);
    assert(vlen(vsub(eye, aim)) > 1);
    w.pose = 3;
    mesh_clear(&m);
    workshop_subject(&m, SERPENT, 3, 1, outfit);
    assert(workshop_measure(&w, &m, SERPENT) && w.high.y > w.low.y);
    size_t n = m.count;
    w.overlay = 2;
    workshop_stage(&m, &w);
    assert(m.count > n);
    ModModel model = {
        .count = 1,
        .parts = {
            {.shape = MOD_BOX, .at = {0, 1, 0}, .size = {1, 1, 1}, .color = {.8f, .7f, .6f, 1}}}};
    mesh_clear(&m);
    workshop_mod_subject(&m, &model);
    assert(m.count == 36 && workshop_measure(&w, &m, 1000) && w.topology.watertight);
    workshop_surface(&m, 2);
    assert(fabsf(m.v[0].color.r - .8f) < .01f && m.v[0].surface[3]>0);
    assert(workshop_surface_count()>24);
    assert(workshop_resident_count()==10);
    for(int j=0;j<workshop_resident_count();j++) {
        mesh_clear(&m);
        workshop_resident_subject(&m,j,0,.5f);
        assert(m.count>0&&workshop_measure(&w,&m,3000+j));
        assert(w.high.y>w.low.y && strlen(workshop_resident_name(j))>3);
    }
    mesh_free(&m);
    hero_models_destroy();
    Terrain *t = malloc(sizeof *t);
    Game *g = malloc(sizeof *g);
    assert(t && g);
    game_init(g, t, 12345, TANUKI, STORY);
    ModRegistry *mods = calloc(1, sizeof *mods);
    assert(mods);
    JournalEntry e;
    assert(journal_count(g, mods, JOURNAL_LORE) == 0 &&
           !journal_entry(g, mods, JOURNAL_LORE, 0, &e));
    g->lore_found = 1;
    assert(journal_count(g, mods, JOURNAL_LORE) == 1 &&
           journal_entry(g, mods, JOURNAL_LORE, 0, &e) && e.complete);
    g->heritage_seen=1u<<1;
    assert(journal_count(g,mods,JOURNAL_LORE)==2);
    assert(journal_entry(g,mods,JOURNAL_LORE,1,&e)&&!e.complete&&strstr(e.detail,"connected market"));
    g->heritage_renewed=1u<<1;
    assert(journal_entry(g,mods,JOURNAL_LORE,1,&e)&&e.complete);
    g->heritage_seen=g->heritage_renewed=0;
    for (int tab = 0; tab < JOURNAL_TAB_COUNT; tab++) {
        int count = journal_count(g, mods, tab);
        for (int i = 0; i < count; i++) {
            assert(journal_entry(g, mods, tab, i, &e));
            assert(e.title[0] && e.detail[0]);
        }
        assert(!journal_entry(g, mods, tab, count, &e));
    }
    free(mods);
    free(g);
    free(t);
    puts("Workshop measures actual generated meshes; field journal tabs read native world data.");
    return 0;
}
