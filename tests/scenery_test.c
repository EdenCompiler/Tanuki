#include "../Tanuki/room_doors.h"
#include "../Tanuki/models.h"
#include "../Leaf/architecture.h"
#include "../Tanuki/room_plan.h"
#include "../Tanuki/village_plan.h"
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdlib.h>

static void check_mesh(const Mesh *m) {
    assert(!m->failed && m->count > 54 && m->count % 3 == 0);
    for (size_t i = 0; i < m->count; ++i) {
        const Vec3 p = m->v[i].position, n = m->v[i].normal;
        assert(isfinite(p.x) && isfinite(p.y) && isfinite(p.z));
        assert(isfinite(n.x) && isfinite(n.y) && isfinite(n.z));
    }
}

static unsigned matches(const Mesh *m, Color color) {
    unsigned n=0;
    for (size_t i=0;i<m->count;++i) {
        Color c=m->v[i].color;
        n+=fabsf(c.r-color.r)<.001f && fabsf(c.g-color.g)<.001f && fabsf(c.b-color.b)<.001f;
    }
    return n;
}
static void check_architecture(Mesh *m) {
    const ModelRoot origin={V3(0,0,0),0,1};
    for (int roof=0;roof<2;++roof) {
        mesh_profile_roof(m,origin,4,5,2,roof ? ROOF_PYRAMID : ROOF_HIP,RGB(.35f,.45f,.4f));
        check_mesh(m);
        bool corners[4]={0}, ridge=false;
        for(size_t i=0;i<m->count;++i) {
            const Vec3 p=m->v[i].position;
            if (fabsf(fabsf(p.x)-4)<.001f && fabsf(fabsf(p.z)-5)<.001f && fabsf(p.y)<.001f)
                corners[(p.x>0)+2*(p.z>0)]=true;
            if (fabsf(p.x)<.001f && fabsf(p.y-2)<.001f && fabsf(fabsf(p.z)-2.15f)<.001f)
                ridge=true;
        }
        assert(corners[0]&&corners[1]&&corners[2]&&corners[3]);
        assert(ridge==!roof);
        mesh_clear(m);
    }
    Building b={.width=7,.length=8,.height=4,.town=0,.role=SHOP,.hp=20,.seed=42,.built=true};
    model_building(m,&b,false);
    assert(matches(m,RGB(.30f,.65f,.43f))>100); /* striped canopy and trade sign */
    assert(!matches(m,RGB(.76f,.45f,.39f)));   /* no furniture shown from the street */
    mesh_clear(m);
    model_building(m,&b,true);
    assert(matches(m,RGB(.76f,.45f,.39f))>300); /* rug, dressed displays and jars */
    mesh_clear(m);
    b.role=HOME;
    model_building(m,&b,true);
    assert(matches(m,RGB(.87f,.77f,.59f))>=72); /* both wide-home partitions */
    mesh_clear(m);
    /* Original cultural window rule and industrial factory silhouettes.
       Both towns use the same traversable room plan, different exterior art. */
    b.role=HALL;
    model_building(m,&b,false);
    assert(matches(m,RGB(.93f,.79f,.43f))>200); /* paper windows in fitted polygon */
    assert(matches(m,RGB(.57f,.72f,.67f))==0); /* not human glass */
    mesh_clear(m);
    b.town=1;
    RoomPlan industrial_plan=room_plan(&b);
    model_building(m,&b,false);
    assert(matches(m,RGB(.57f,.72f,.67f))>100);
    assert(matches(m,RGB(.93f,.79f,.43f))==0);
    bool left=false,right=false;
    float roof=industrial_plan.upper_floor+industrial_plan.upper_height+1.23f*1.65f;
    for(size_t i=0;i<m->count;i++) {
        Vec3 p=m->v[i].position;
        if(p.y>roof+.60f && p.z<0) {
            if(p.x<0)left=true; else right=true;
        }
    }
    assert(left&&right); /* separate chimneys rise above actual upper roof */
    mesh_clear(m);
}
static void check_reference_spell_meshes(Mesh *m) {
    model_mandala_source(m,(ModelRoot){V3(0,0,0),0,1},.5f,1,
                         "seal Orbit { when (true) { emit fire 1 14; } }",26);
    check_mesh(m);
    float tallest=0;
    for (size_t i=0;i<m->count;++i) tallest=fmaxf(tallest,m->v[i].position.y);
    assert(tallest>5.45f && tallest<5.70f);
    mesh_clear(m);
    model_loom_closeup(m,V3(0,2,-4),V3(0,2,0),1,.5f,false,true,"",0);
    check_mesh(m);
    size_t unthreaded=m->count;
    mesh_clear(m);
    model_loom_closeup(m,V3(0,2,-4),V3(0,2,0),1,.5f,true,true,
                       "warp 2 1 1 thread wind form disc flow orbit 1 bind",12);
    assert(m->count>unthreaded+1000);
    mesh_clear(m);
    Field f={.active=true,.atmospheric=true,.flow=ORBIT,.shape=DISC,.radius=4,.height=5,.life=4};
    model_field_quality(m,&f,1,false);
    check_mesh(m);
    size_t funnel=m->count;
    assert(funnel>=2*48*22*6);
    tallest=0;
    for(size_t i=0;i<m->count;++i) tallest=fmaxf(tallest,m->v[i].position.y);
    assert(tallest>6.7f&&tallest<7.0f);
    mesh_clear(m);
    model_field_quality(m,&f,1,true);
    check_mesh(m);
    assert(m->count<funnel/2);
    mesh_clear(m);
    f.atmospheric=false;
    model_weave_lattice(m,&f,NULL,1,false,1,V3(0,1,0));
    check_mesh(m);
    assert(m->count>1200);
    mesh_clear(m);
}

static void check_room_walk(Mesh *mesh) {
    Game *g=calloc(1,sizeof *g);
    Terrain *t=calloc(1,sizeof *t);
    assert(g&&t);
    game_init(g,t,12345678,TANUKI,STORY);
    Building *b=&g->buildings[0];
    assert(b->built && b->role==HALL);
    RoomPlan plan=room_plan(b);
    assert(plan.upper && plan.round && (plan.sides==6 || plan.sides==8));
    Vec3 q=room_stair(plan);
    q.y=plan.deck;
    g->hero.body.pos=room_world(b,q);
    assert(game_room_stairs_hint(g)&&game_room_stairs(g));
    int floor;
    assert(game_room_at(g,g->hero.body.pos,&floor)==b && floor==1);
    for(int i=0;i<20;++i) game_step(g,(MoveInput){0},.04f);
    assert(fabsf(g->hero.body.pos.y-b->pos.y-plan.upper_floor)<.001f);
    Body edge=g->hero.body;
    Vec3 q_edge=V3(0,plan.upper_floor,room_front(plan,true)+.12f);
    edge.pos=room_world(b,q_edge);
    game_room_resolve(g,&edge,g->hero.body.pos);
    assert(xzdist(edge.pos,g->hero.body.pos)<.001f);
    assert(game_room_stairs(g));
    assert(game_room_at(g,g->hero.body.pos,&floor)==b && floor==0);
    Vec3 door=V3(0,plan.deck,room_front(plan,false));
    g->room_doors[0]=(RoomDoorState){.seed=b->seed,.angle=1.50f,.side=1,.initialized=true,.target_open=true};
    Body body=g->hero.body;
    body.pos=room_world(b,vsub(door,V3(0,0,.3f)));
    game_room_resolve(g,&body,room_world(b,vadd(door,V3(0,0,.3f))));
    assert(room_local(b,body.pos).z<door.z);
    model_building_view(mesh,b,1);
    check_mesh(mesh);
    for(size_t i=0;i<mesh->count;++i)
        assert(mesh->v[i].position.y>=b->pos.y+plan.upper_floor-.19f);
    mesh_clear(mesh);
    free(g);
    free(t);
}
static float spell_pigment_delta(const Mesh *m) {
    float value=0;
    for(size_t i=0;i<m->count;++i) value+=(m->v[i].color.r-m->v[i].color.b)*m->v[i].color.a;
    return value;
}
static void check_spell_materials(Mesh *m) {
    Field f={.active=true,.atmospheric=true,.flow=ORBIT,.shape=DISC,.radius=4,.height=5,.life=4};
    const Vec3 eye=V3(0,3,-11);
    model_field_view(m,&f,1,eye,true);
    check_mesh(m);
    float natural=spell_pigment_delta(m);
    mesh_clear(m);
    f.source=ARCANE;
    model_field_view(m,&f,1,eye,true);
    check_mesh(m);
    assert(spell_pigment_delta(m)<natural);
    mesh_clear(m);
    f.element=FIRE;
    model_field_view(m,&f,1,eye,true);
    check_mesh(m);
    float fiery=spell_pigment_delta(m);
    assert(fiery>natural);
    mesh_clear(m);
    f.element=WATER;
    model_field_view(m,&f,1,eye,true);
    check_mesh(m);
    assert(spell_pigment_delta(m)<fiery);
    mesh_clear(m);
    Game *g=calloc(1,sizeof *g);
    assert(g);
    g->time=1;
    for(int e=FIRE;e<=ICE;++e) {
        g->doses[0]=(Dose){V3(0,0,0),(Element)e,3.5f,1.3f};
        model_spell_residue(m,g,V3(0,0,0),10,true);
        check_mesh(m);
        assert(g->doses[0].life==3.5f);
        mesh_clear(m);
    }
    free(g);
}

#include "../Tanuki/scenery_layout.h"
#include "fixtures/scenery_reference_v98.h"
#include "fixtures/terrain_reference_v96.h"
#include "fixtures/terrain_paint_v97.h"
static void canonical_terrain_test(void){
    Terrain *t=calloc(1,sizeof *t);assert(t&&terrain_generate(t,0));
    float error=0;double sum=0;
    size_t count=sizeof terrain_reference_samples/sizeof terrain_reference_samples[0];
    for(size_t i=0;i<count;i++){
        float actual=terrain_visual_height(t,terrain_reference_samples[i].x,terrain_reference_samples[i].z);
        float d=fabsf(actual-terrain_reference_samples[i].y);error=fmaxf(error,d);sum+=d;
    }
    assert(error<.001f);
    FloraLayout *flora=calloc(1,sizeof *flora);assert(flora);
    flora_reference_generate(flora,t);
    size_t expected=sizeof ref_flora/sizeof *ref_flora;
    assert(flora->count==expected);float xy_error=0,y_error=0;int solid=0;
    for(size_t k=0;k<expected;k++){
        FloraPlacement p=flora->plants[k];
        assert(p.area==ref_flora[k].area&&p.kind==ref_flora[k].kind&&p.key==ref_flora[k].key);
        xy_error=fmaxf(xy_error,fmaxf(fabsf(p.position.x-ref_flora[k].x),fabsf(p.position.z-ref_flora[k].z)));
        y_error=fmaxf(y_error,fabsf(p.position.y-ref_flora[k].y));
        if(p.radius>0){solid++;assert(flora_reference_blocks(t,p.position,.1f));}
    }
    assert(xy_error<.0002f&&y_error<.001f);
    printf("Original flora: %zu exact ordered anchors (%d solid), max horizontal %.7f m, vertical %.7f m.\n",expected,solid,xy_error,y_error);
    free(flora);
    for(size_t k=0;k<sizeof ref_opening_grove/sizeof *ref_opening_grove;k++){
        float x=ref_opening_grove[k][0],z=ref_opening_grove[k][1];
        assert(opening_prop_blocks(t,V3(x,terrain_height(t,x,z),z),.1f));
    }


    float paint_error=0;
    for(size_t k=0;k<sizeof source_paint/sizeof *source_paint;k++){
        float masks[4];terrain_reference_paint(source_paint[k].x,source_paint[k].z,masks);
        for(int i=0;i<4;i++)paint_error=fmaxf(paint_error,fabsf(masks[i]-source_paint[k].masks[i]));
    }
    printf("Canonical terrain paint: %zu source samples, max channel error %.7f\n",sizeof source_paint/sizeof *source_paint,paint_error);
    assert(paint_error<.0001f);
    assert(fabsf(opening_road_rise(8,13)-.12f)<.0001f);
    assert(opening_road_rise(0,0)==0&&opening_road_rise(8,18)==0);
    assert(fabsf(terrain_height(t,8,13)-terrain_visual_height(t,8,13)-.12f)<.0001f);
    Mesh road={0};model_opening_road(&road,t,V3(0,0,8),90);
    assert(road.count>1000);for(size_t k=0;k<road.count;k++)assert(isfinite(road.v[k].position.y));
    mesh_free(&road);

    Mesh m={0};terrain_tile_detail(t,&m,188,170,1,true);assert(m.count==24);
    for(size_t k=0;k<m.count;k+=3){
        Vec3 a=m.v[k].position,b=m.v[k+1].position,c=m.v[k+2].position;
        Vec3 p=vadd(vmul(a,.21f),vadd(vmul(b,.36f),vmul(c,.43f)));
        assert(fabsf(p.y-terrain_visual_height(t,p.x,p.z))<.001f);
    }
    mesh_free(&m);
    assert(terrain_height(t,-112,96)<WATER_LEVEL&&terrain_height(t,-103,87)<WATER_LEVEL);
    assert(fabsf(terrain_height(t,-85,-65)-3)<.001f);
    float stock=terrain_visual_height(t,441.12f,291.2f);
    assert(terrain_generate(t,12345678)&&fabsf(stock-terrain_visual_height(t,441.12f,291.2f))>.01f);
    printf("Canonical terrain: %zu original samples, mean error %.6f m, maximum %.6f m; fine mesh contact and distinct seeded variant passed.\n",count,sum/count,error);
    free(t);
}
int main(void) {
    canonical_terrain_test();
    Mesh m = {0};
    check_architecture(&m);
    check_room_walk(&m);
    check_reference_spell_meshes(&m);
    check_spell_materials(&m);
    Species kinds[] = {HARE, SONGBIRD, HAWK, FOX, OTTER, WOLF, DEER};
    for (int i = 0; i < 7; ++i)
        for (int step = 0; step < 2; ++step) {
            model_character(&m, kinds[i], (ModelRoot){V3(8, 2, -14), .37f, .85f}, 1.91f, step, 0,
                            false, false);
            check_mesh(&m);
            mesh_clear(&m);
        }
    for (int i = 0; i < TOWN_COUNT; ++i)
        for (int role = 0; role <= STOREHOUSE; ++role) {
            const Building b = {.pos = V3(7, 1, 7),
                                .width = 7,
                                .length = 8,
                                .height = 4,
                                .yaw = .2f,
                                .town = i,
                                .role = role,
                                .hp = 18,
                                .max_hp = 18,
                                .seed = 12345678,
                                .built = true};
            model_building(&m, &b, false);
            check_mesh(&m);
            mesh_clear(&m);
            model_building(&m, &b, true);
            check_mesh(&m);
            mesh_clear(&m);
        }
    for (int element = FIRE; element <= STEAM; ++element) {
        Projectile shot = {
            .pos = V3(0, 1, 0), .vel = V3(0, 0, 7), .power = 3, .element = element, .active = true};
        model_projectile(&m, &shot, .54f);
        check_mesh(&m);
        mesh_clear(&m);
    }
    model_loom(&m, (ModelRoot){V3(0, .4f, 0), 1, 1}, 1.2f, .73f);
    check_mesh(&m);
    mesh_clear(&m);
    for (int shape = DISC; shape <= BEAM; ++shape) {
        Field f = {.pos = V3(0, 0, 0),
                   .radius = 3,
                   .height = 3,
                   .power = 2,
                   .source = ARCANE,
                   .flow = ORBIT,
                   .shape = shape,
                   .element = FIRE,
                   .active = true};
        model_field(&m, &f, 2.1f);
        check_mesh(&m);
        mesh_clear(&m);
    }
    float path = 0, court = 0;
    opening_pigments(8, 13, &path, &court);
    assert(path == 1);
    opening_pigments(600, 600, &path, &court);
    assert(path == 0 && court == 0);
    opening_pigments(1.5f, 3.5f, &path, &court);
    assert(court == 1);
    /* The Lisp variants use distinct procedural outlines, not scaled copies
       of a sphere. Check exact crown height, tier/drop silhouettes and actual
       painted terrain vertices against the collision surface. */
    for(int detail=8;detail<=14;detail+=6) {
        ModelRoot root={V3(0,0,0),.72f,1};
        const Biome flora[]={ORCHARD,SNOW,JADE,FEN,STEPPE,CRAGS};
        for(unsigned j=0;j<sizeof flora/sizeof *flora;j++) {
            model_tree(&m,root,flora[j],1234u,detail);
            check_mesh(&m);
            float highest=-100,lowest=100,left=100,right=-100;
            size_t bark=0,foliage=0,animated=0;
            for(size_t i=0;i<m.count;i++) {
                Vec3 p=m.v[i].position,n=m.v[i].normal;
                highest=fmaxf(highest,p.y);lowest=fminf(lowest,p.y);
                left=fminf(left,p.x);right=fmaxf(right,p.x);
                assert(fabsf(vlen(n)-1.f)<.002f);
                bark+=m.v[i].art[2]>0;foliage+=m.v[i].art[3]>0;
                animated+=m.v[i].art[3]>0 && m.v[i].art[1]>0;
                assert(!(m.v[i].art[2] && m.v[i].art[3]));
            }
            assert(lowest<=0 && highest>1.f);
            if(flora[j]==ORCHARD || flora[j]==SNOW || flora[j]==JADE)
                assert(bark>0 && foliage>0 && animated==foliage);
            if (flora[j]==ORCHARD) assert(highest>4.5f && highest<5.2f && right-left>3.1f);
            if (flora[j]==SNOW) assert(highest>7.43f && highest<7.47f);
            if (flora[j]==JADE) assert(highest>4.8f && right-left>2.4f);
            mesh_clear(&m);
        }
    }
    model_opening_lantern(&m,(ModelRoot){V3(0,0,0),.4f,1});
    check_mesh(&m);
    float top=0,glowY=0;size_t glowing=0;
    for(size_t i=0;i<m.count;i++) {
        top=fmaxf(top,m.v[i].position.y);
        if(m.v[i].art[0]==255){glowY+=m.v[i].position.y;glowing++;}
    }
    assert(top>2.37f && top<2.39f && glowing>0);
    assert(glowY/glowing>1.38f && glowY/glowing<1.70f);
    size_t lit_count=m.count;
    for(size_t i=0;i<m.count;i++)assert(m.v[i].art[2]==188);
    mesh_clear(&m);
    model_stone_lantern(&m,(ModelRoot){V3(0,0,0),0,1},0,0);
    check_mesh(&m);assert(m.count>0&&lit_count>m.count);
    for(size_t i=0;i<m.count;i++)assert(m.v[i].art[0]==0&&m.v[i].art[2]==188);
    mesh_clear(&m);
    Terrain *terrain=calloc(1,sizeof *terrain);
    assert(terrain && terrain_generate(terrain,12345678u));
    model_opening_shadows(&m,terrain,V3(0,0,8),43,12345678u);
    assert(m.count>500 && m.count<24000);
    size_t feather=0,core=0;
    for(size_t i=0;i<m.count;i++){
        Vec3 p=m.v[i].position;
        assert(fabsf(p.y-terrain_height(terrain,p.x,p.z)-.045f)<.002f);
        feather+=m.v[i].color.a<.001f;core+=m.v[i].color.a>.25f;
    }
    assert(feather>0&&core>0);mesh_clear(&m);
    Color marsh=terrain_color(FEN,-150,-40,1.2f);
    Color dune=terrain_color(STEPPE,155,45,1.2f);
    Color frost=terrain_color(SNOW,-20,160,1.2f);
    assert(marsh.g>marsh.r && dune.r>dune.g && frost.b>frost.r);
    Color under=terrain_color(FEN,-150,-40,-1.4f);
    assert(under.r>marsh.r); /* data-driven wetted shore pigment */
    assert(terrain_height(terrain,1160,-555)<WATER_LEVEL);
    assert(fabsf(terrain_height(terrain,875,-530)-2)<.01f);
    VillageStreet main=village_street(0,0);
    assert(fabsf(xzdist(main.a,main.b)-166.5f)<.01f && main.maturity==1);
    assert(village_street(0,8).maturity==3);
    Game *frontier=calloc(1,sizeof *frontier);
    assert(frontier);
    game_init(frontier,terrain,12345678,TANUKI,STORY);
    Building *hall=&frontier->buildings[0],*shop=&frontier->buildings[3];
    assert(hall->role==HALL && xzdist(hall->pos,village_world(0,45,0))<.01f);
    assert(village_segment_distance(shop->pos,main.a,main.b)>main.width+4.f);
    assert(shop->width>8 && fabsf(shop->yaw)>.3f);
    model_building(&m,hall,false);
    size_t plaster=0,shingle=0;
    for(size_t i=0;i<m.count;i++){
        plaster+=m.v[i].art[2]==24*LEAF_PAINT_PLASTER;
        shingle+=m.v[i].art[2]==24*LEAF_PAINT_SHINGLE;
    }
    assert(plaster>100&&shingle>100);mesh_clear(&m);
    free(frontier);
    terrain_tile(terrain,&m,180,180,1);
    assert(m.count==150);
    bool pigment=false,packed_path=false,packed_court=false;
    for(size_t i=0;i<m.count;i++) {
        Vertex v=m.v[i];
        assert(fabsf(v.position.y-terrain_height(terrain,v.position.x,v.position.z))<.002f);
        assert(v.surface[0]==255);
        packed_path|=v.optics[2]>150;packed_court|=v.optics[3]>150;
        if (v.position.x==2 && v.position.z==4) {
            Color bare=terrain_color(MEADOW,v.position.x,v.position.z,v.position.y);
            pigment=(v.color.r-v.color.g)>(bare.r-bare.g)+.045f;
        }
    }
    assert(pigment&&packed_path&&packed_court);
    mesh_clear(&m);
    /* Original motion-tests visible resident tile: a resident is rendered
       beyond the camera's 35m fine radius, and pins the support tile. */
    Vec3 camera=V3(40,0,-100),resident=V3(82,0,-95);
    assert(xzdist(camera,resident)>35 && xzdist(camera,resident)<43.5f);
    assert(!terrain_tile_wants_fine(188,170,1,camera,NULL,0));
    assert(terrain_tile_wants_fine(188,170,1,camera,&resident,1));
    terrain_tile_detail(terrain,&m,188,170,1,false);
    assert(m.count==6);
    mesh_clear(&m);
    terrain_tile_detail(terrain,&m,188,170,1,true);
    assert(m.count==24);
    /* Check actual triangle plane at vertices and at interior barycentric
       points, not just node samples. LOD does not alter collision relief. */
    for(size_t k=0;k<m.count;k+=3) {
        Vec3 a=m.v[k].position,b=m.v[k+1].position,c=m.v[k+2].position;
        Vec3 q=vadd(vmul(a,.3f),vadd(vmul(b,.4f),vmul(c,.3f)));
        assert(fabsf(q.y-terrain_height(terrain,q.x,q.z))<.002f);
        assert(fabsf(a.y-terrain_height(terrain,a.x,a.z))<.002f);
    }
    mesh_clear(&m);
    /* The reference's two real ponds and the intervening dry court. */
    assert(terrain_height(terrain,-112,96)<WATER_LEVEL);
    assert(terrain_height(terrain,-103,87)<WATER_LEVEL);
    assert(terrain_height(terrain,-111,109)>WATER_LEVEL+.5f);
    terrain_tile(terrain,&m,168,189,1);
    for(size_t i=0;i<m.count;i++) {
        Vec3 p=m.v[i].position;
        assert(fabsf(p.y-terrain_height(terrain,p.x,p.z))<.002f);
    }
    mesh_clear(&m);
    SceneryOccluders scenery={0};
    model_terrain_detail_occluders(&m,terrain,V3(-110,0,112),43,12345678u,&scenery);
    assert(scenery.count>20 && scenery.count<SCENERY_OCCLUDER_LIMIT);
    for(size_t i=0;i<scenery.count;i++) {
        SceneryOccluder box=scenery.boxes[i];
        assert(box.min.x<box.max.x && box.min.y<box.max.y && box.min.z<box.max.z);
    }
    check_mesh(&m);
    assert(m.count>30000 && m.count<1000000);
    free(terrain);
    mesh_free(&m);
    puts(
        "Native asset checks: 14 wildlife poses, 84 role/culture meshes, spells, sculpted flora, and collision-aligned opening pigments "
        "passed.");
}
