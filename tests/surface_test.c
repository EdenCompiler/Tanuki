#include "../Leaf/surface.h"
#include "../Leaf/deform.h"
#include "../Leaf/topology.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    assert(leaf_surface_count() == 25 && !leaf_surface_at(25));
    const LeafSurface *gold = leaf_surface_preset("gold"), *wood = leaf_surface_preset("wood");
    assert(gold && gold->metalness == 1 && fabsf(gold->roughness - .28f) < .001f);
    assert(leaf_surface_preset("fur")->roughness == 1);
    assert(gold->specular==1 && gold->reflection==.5f);
    assert(leaf_surface_preset("fur")->fuzz==.4f);
    assert(leaf_surface_preset("paper")->translucency==.9f);
    assert(!leaf_surface_preset("made-up"));
    float first = leaf_surface_pattern(wood, V3(0, 0, 0), V3(0, 1, 0));
    bool varied = false;
    for (int i = 0; i < 64; i++) {
        Vec3 p = V3(i * .072f, 0, i * .038f);
        float x = leaf_surface_pattern(wood, p, V3(0, 1, 0));
        assert(isfinite(x) && x >= 0 && x <= 1 && x == leaf_surface_pattern(wood, p, V3(0, 1, 0)));
        varied |= fabsf(x - first) > .05f;
    }
    assert(varied);
    Mesh mesh = {0}, copy = {0};
    mesh_flat(&mesh, V3(0, 0, 0), V3(1, 0, 0), V3(0, 1, 0), RGBA(.8f, .6f, .4f, .5f));
    mesh_flat(&mesh, V3(0, 0, 1), V3(1, 0, 1), V3(0, 1, 1), RGBA(.8f, .6f, .4f, .5f));
    mesh_surface_range(&mesh, 3, gold, false);
    assert(mesh.v[0].surface[0] == 0 && mesh.v[3].surface[1] == 255 && mesh.v[3].surface[3] == 255);
    assert(mesh.v[3].color.r == .8f && mesh.v[3].color.a == .5f);
    assert(mesh.v[3].optics[0]==255 && mesh.v[3].optics[1]==128);
    assert(mesh.v[0].optics[0]==0);
    mesh_surface_range(&mesh, 3, wood, true);
    assert(mesh.v[3].color.a == .5f && mesh.v[3].surface[1] == 0);
    mesh_append_pose(
        &copy, &mesh,
        (Transform){.translation = V3(2, 1, 0), .rotation = {0, 0, 0, 1}, .scale = V3(1, 1, 1)},
        RGB(1, 1, 1));
    assert(copy.count == mesh.count && !memcmp(copy.v[3].surface, mesh.v[3].surface, 4));
    assert(!memcmp(copy.v[3].optics,mesh.v[3].optics,4));
    mesh_free(&copy);
    mesh_free(&mesh);
    Mesh chamfer={0};
    mesh_beveled_box(&chamfer,V3(0,0,0),V3(1,2,3),.12f,0,RGB(.8f,.6f,.4f));
    assert(chamfer.count==44*3);
    Bounds bounds;assert(mesh_bounds(&chamfer,&bounds));
    assert(bounds.min.x==-1&&bounds.max.x==1&&bounds.min.y==-2&&bounds.max.y==2&&bounds.min.z==-3&&bounds.max.z==3);
    MeshTopology topology;assert(mesh_topology(&chamfer,1e-4f,&topology)&&topology.watertight);
    assert(topology.signed_volume>0);
    mesh_free(&chamfer);
    puts("Leaf surface presets, deterministic triplanar paint, material ranges and instancing "
         "passed.");
}
