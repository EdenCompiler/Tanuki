#include "../Leaf/deform.h"
#include "../Leaf/topology.h"

#include "../Leaf/texture.h"
#include "../Leaf/spatial.h"
#include <stdlib.h>
#include <stdio.h>

#define CHECK(X)                                                                                   \
    do {                                                                                           \
        if (!(X)) {                                                                                \
            fprintf(stderr, "Leaf R9: %s:%d: %s\n", __FILE__, __LINE__, #X);                       \
            abort();                                                                               \
        }                                                                                          \
    } while (0)

static bool near(float x, float y) {
    return fabsf(x - y) < 1.e-4f;
}

static Color brush(Vec3 p, Vec3 n, float u, float v, void *user) {
    (void)p;
    (void)n;
    (void)u;
    (void)v;
    (void)user;
    return RGBA(0, 0, 1, .5f);
}

static float lotus_relief(float x, float y, void *data) {
    (void)data;
    const Vec3 ray[] = {{0, 0, 0}, {.3f, .2f, 0}, {.2f, .45f, 0}};
    return relief_stamp(x, y, 0, 0, .25f, .3f) + relief_stroke(x, y, ray, 3, .10f, -.08f);
}

static void test_spatial(void) {
    SpatialEntry entries[401];
    for (unsigned j = 0; j < 20; ++j)
        for (unsigned i = 0; i < 20; ++i) {
            unsigned k = j * 20 + i;
            float x = 10 * (float)i - 100, z = 10 * (float)j - 100;
            entries[k] = (SpatialEntry){{x, z, x + 6, z + 6}, k, (k & 1) ? 1u : 2u};
        }
    entries[400] = (SpatialEntry){{-1000, -1000, 1000, 1000}, 400, 3};
    SpatialGrid grid = {0};
    SpatialScratch scratch = {0};
    uint32_t quick[401], slow[401];
    SpatialResult qr, sr;
    CHECK(spatial_grid_build(&grid, entries, 401, 8));
    CHECK(grid.spill_count == 1 && grid.count == 401);
    CHECK(spatial_grid_circle_query(&grid, -98, -98, 1, 2, &scratch, quick, 401, &qr));
    CHECK(qr.matched == 2 && quick[0] == 0 && quick[1] == 400 && qr.examined < 10);
    CHECK(spatial_grid_sweep_query(&grid, V3(-100, 0, -100), V3(-70, 0, -100), 0, 3, &scratch,
                                   quick, 401, &qr));
    CHECK(qr.matched == 5 && quick[0] == 0 && quick[3] == 3 && quick[4] == 400);
    CHECK(spatial_grid_query(&grid, (RectXZ){-94, -94, -94, -94}, 2, &scratch, quick, 1, &qr));
    CHECK(qr.matched == 2 && quick[0] == 0); /* closed boundary and capacity */
    CHECK(spatial_grid_query(&grid, (RectXZ){-10.e6f, -10.e6f, 10.e6f, 10.e6f}, 1, &scratch, quick,
                             401, &qr));
    CHECK(qr.matched == 201 && qr.examined == 401); /* large-query fallback */
    uint32_t seed = 849324u;
    for (int i = 0; i < 100; ++i) {
        float x = 240 * leaf_rng(&seed) - 120, z = 240 * leaf_rng(&seed) - 120;
        RectXZ r = {x, z, x + 50 * leaf_rng(&seed), z + 50 * leaf_rng(&seed)};
        uint32_t mask = 1u + (unsigned)i % 3;
        CHECK(spatial_grid_query(&grid, r, mask, &scratch, quick, 401, &qr));
        CHECK(spatial_grid_query(&grid, r, mask, NULL, slow, 401, &sr));
        CHECK(qr.matched == sr.matched);
        for (size_t j = 0; j < qr.matched; ++j)
            CHECK(quick[j] == slow[j]);
    }
    /* Copying the embedded fixed snapshot must not retain source pointers. */
    SpatialFixed fixed = {0};
    CHECK(!spatial_fixed_query(&fixed, (RectXZ){0, 0, 1, 1}, 2, quick, 401, &qr));
    CHECK(spatial_fixed_build(&fixed, entries, 201, 8));
    SpatialFixed copied = fixed;
    CHECK(spatial_fixed_build(&fixed, NULL, 0, 8));
    CHECK(spatial_fixed_query(&copied, (RectXZ){-100, -100, -100, -100}, 2, quick, 401, &qr));
    CHECK(qr.matched == 1 && quick[0] == 0 && qr.examined < 10);
    CHECK(spatial_distance_to_rect(3, 4, (RectXZ){-1, -1, 0, 0}) == 5);
    CHECK(near(screen_relative_size(2, 10, LEAF_PI / 2), .1f));
    Vec3 eye=V3(0,0,0),forward=V3(0,0,1),right=V3(1,0,0),up=V3(0,1,0);
    CHECK(screen_sphere_visible(eye,forward,right,up,1,.6f,V3(0,0,8),1));
    CHECK(!screen_sphere_visible(eye,forward,right,up,1,.6f,V3(15,0,8),1));
    CHECK(!screen_sphere_visible(eye,forward,right,up,1,.6f,V3(0,0,-8),1));
    CHECK(screen_sphere_visible(eye,forward,right,up,1,.6f,V3(9,0,8),1));
    CHECK(!screen_sphere_visible(eye,forward,right,up,1,.6f,V3(0,10,8),1));
    float lod[] = {.15f, .05f, 0};
    CHECK(screen_select_lod(.145f, lod, 3, 0, .1f) == 0);
    CHECK(screen_select_lod(.13f, lod, 3, 0, .1f) == 1);
    CHECK(screen_select_lod(.155f, lod, 3, 1, .1f) == 1);
    CHECK(screen_select_lod(.17f, lod, 3, 1, .1f) == 0);
    spatial_grid_free(&grid);
    spatial_scratch_free(&scratch);
}

void test_r9_leaf(void) {
    test_spatial();
    Mesh box = {0}, out = {0}, copy = {0};
    MeshTopology t;
    mesh_box(&box, V3(0, 0, 0), V3(1, 1, 1), 0, RGB(1, 0, 0));
    CHECK(mesh_topology(&box, 1.e-4f, &t));
    CHECK(t.watertight && t.welded_vertices == 8 && t.edges == 18 && t.euler == 2);
    CHECK(t.components == 1 && near((float)t.signed_volume, 8));
    CHECK(mesh_loop_subdivide(&out, &box, 1.e-4f, LEAF_PI / 3, 2));
    CHECK(out.count == 36 * 16 && mesh_topology(&out, 1.e-4f, &t) && t.watertight);
    CHECK(mesh_crease_normals(&out, &box, 1.e-4f, LEAF_PI / 4));
    CHECK(vdot(out.v[0].normal, box.v[0].normal) > .999f);
    CHECK(mesh_crease_normals(&out, &box, 1.e-4f, LEAF_PI * .6f));
    CHECK(vdot(out.v[0].normal, box.v[0].normal) < .9f);

    mesh_triangle(&box, box.v[0], box.v[1], box.v[2]);
    mesh_triangle(&box, box.v[0], box.v[0], box.v[2]);
    CHECK(mesh_topology(&box, 1.e-4f, &t) && t.duplicate_triangles == 1 &&
          t.degenerate_triangles == 1 && !t.watertight);
    CHECK(mesh_clean(&box, &box, 1.e-4f, true) && box.count == 36);
    CHECK(mesh_paint_layer(&box, brush, NULL));
    CHECK(near(box.v[0].color.r, .5f) && near(box.v[0].color.b, .5f));

    LathePoint profile[] = {{1, 0}, {1, 2}};
    CHECK(mesh_lathe(&out, profile, 2, 20, true, NULL, NULL));
    CHECK(mesh_topology(&out, 1.e-4f, &t) && t.watertight && t.signed_volume > 6);
    CHECK(mesh_transform(&copy, &out,
                         transform_matrix((Transform){V3(0, 0, 0), V3(-1, 1, 1), {0, 0, 0, 1}})));
    CHECK(mesh_topology(&copy, 1.e-4f, &t) && t.watertight && t.signed_volume > 6);
    CHECK(mesh_deform(&out, &out, deform_twist, &(Twist){LEAF_PI / 3}));
    CHECK(mesh_topology(&out, 1.e-4f, &t) && t.watertight);

    MeshLattice cage = {0};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k)
                cage.offsets[i][j][k] = V3(1, 0, 0);
    CHECK(mesh_lattice(&copy, &box, &cage));
    CHECK(near(copy.v[0].position.x - box.v[0].position.x, 1));
    MorphTarget target = {0};
    CHECK(morph_target_make(&target, &box, &copy));
    CHECK(mesh_apply_morphs(&out, &box, &(MorphWeight){&target, .25f}, 1));
    CHECK(near(out.v[0].position.x - box.v[0].position.x, .25f));
    CHECK(near(out.v[0].color.b, box.v[0].color.b));
    morph_target_free(&target);

    SkinBinding skin = {0};
    SkinBone bones[] = {{V3(0, 0, 0), V3(0, 1, 0)}, {V3(0, 1, 0), V3(0, 2, 0)}};
    CHECK(mesh_bind_skin(&skin, &box, bones, 2, 4, 2, .05f));
    CHECK(near(skin.vertices[0].weights[0] + skin.vertices[0].weights[1], 1));
    Mat4 moves[] = {mat_identity(), mat_identity()};
    moves[0].m[12] = moves[1].m[12] = 2;
    CHECK(mesh_pose_skin(&out, &skin, moves, 2));
    CHECK(near(out.v[0].position.x - box.v[0].position.x, 2));
    CHECK(near(vdot(out.v[0].normal, box.v[0].normal), 1));
    skin_binding_free(&skin);

    CHECK(mesh_relief_panel(&out, 3, 2, .2f, 16, 12, lotus_relief, brush, NULL));
    CHECK(mesh_topology(&out, 1.e-4f, &t) && t.watertight && t.signed_volume > 1);
    CHECK(mesh_relief_medallion(&out, 1, .2f, 32, 6, lotus_relief, NULL, NULL));
    CHECK(mesh_topology(&out, 1.e-4f, &t) && t.watertight && t.euler == 2);

    TextureField constant = {.op = TEX_CONSTANT, .x = .8f};
    TextureField stripes = {.op = TEX_STRIPES, .x = 3, .softness = .4f, .variation = .04f};
    TextureField mult = {.op = TEX_MUL, .a = &stripes, .b = &constant};
    CHECK(near(leaf_texture_field(&mult, .1f, .2f), .8f));
    CHECK(near(leaf_tile_noise(.2f, .3f, 9, 32), leaf_tile_noise(1.2f, -.7f, 9, 32)));
    CHECK(near(leaf_tile_fbm(.2f, .3f, 4, 4, 32), leaf_tile_fbm(-.8f, 1.3f, 4, 4, 32)));
    CHECK(near(leaf_tile_cells(.2f, .3f, 9, 32), leaf_tile_cells(1.2f, -.7f, 9, 32)));
    uint8_t bytes[64];
    CHECK(leaf_texture_normal_map(&constant, 3, bytes, 4, 4));
    CHECK(bytes[0] == 128 && bytes[1] == 128 && bytes[2] == 255 && bytes[3] == 255);
    CHECK(leaf_texture_orm_map(NULL, &constant, NULL, bytes, 4, 4));
    CHECK(bytes[0] == 255 && bytes[1] == 204 && bytes[2] == 0 && bytes[3] == 255);
    TextureStop tones[] = {{0, RGB(0, 0, 0)}, {1, RGB(1, 0, 0)}};
    CHECK(leaf_texture_color_map(&constant, tones, 2, bytes, 4, 4) && bytes[0] == 204);
    FILE *file = tmpfile();
    CHECK(file && mesh_write_obj(&out, file) && ftell(file) > 100);
    fclose(file);
    mesh_free(&box);
    mesh_free(&out);
    mesh_free(&copy);
}

#ifdef R9_LEAF_STANDALONE
int main(void) {
    test_r9_leaf();
    puts("Leaf topology, deformation, relief, texture and spatial parity tests passed.");
    return 0;
}
#endif
