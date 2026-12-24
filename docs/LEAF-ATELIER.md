# Leaf Atelier: authored models in C

`Leaf/atelier.h` is a typed native alternative to the reference
`leaf/model.lisp` declarations. It does not run C or Lisp at runtime. Use
ordinary C expressions or loops to construct a pose before asking Leaf to
place or bake it.

1. Generate local meshes with the existing Leaf primitives, sculpt helpers,
   or `atelier_loft`. A loft uses ordered elliptical rings; vary radius and
   center to make a lathe, bent vessel, or anatomy profile.
2. Register meshes, materials, and named models in an initialized `Atelier`.
   The registry borrows model declarations, names and source meshes. Keep
   them alive until baking or visiting is finished.
3. Define parts with local positions, quaternion rotations and scales.
   Invisible joints still carry transforms. A child inherits its parent's
   position and rotation, **not** its scale, as in the Lisp model DSL.
   Nested model instances inherit the instance transform including scale.
4. Use `atelier_visit` for validated placements and surface data, or
   `atelier_bake` to produce one ordinary, renderer-ready Leaf mesh.
   Transforming a nested mesh uses inverse-transpose normals, including for
   a model nested inside a non-uniformly scaled instance.

```c
Atelier registry = {0};            /* Your mesh and registry live through the bake. */
AtelierSurface clay = atelier_surface(ATELIER_MATTE);
clay.pigment = RGB(.62f, .38f, .25f);
atelier_mesh(&registry, "shell", &source_mesh);
atelier_material(&registry, "clay", clay);

AtelierPart parts[] = {
    {ATELIER_PART("anchor", ATELIER_JOINT, NULL, ATELIER_IDENTITY)},
    {ATELIER_PART("bowl", ATELIER_MESH, "anchor", ATELIER_IDENTITY), .asset="shell"}
};
const AtelierModel bowl = {"bowl", "clay", parts, 2};
atelier_model(&registry, &bowl);

Mesh baked = {0};
char error[128];
if (atelier_bake(&baked, &registry, "bowl", ATELIER_IDENTITY, error)) {
    /* Draw or export baked. */
}
mesh_free(&baked);
```

Limb declarations connect two earlier named joint positions. Symmetric parts
can be copied with `atelier_mirror_x`, which mirrors the local joint and
rotation, not mesh geometry; supply a separately mirrored mesh when needed.
Model instances can refer to models registered later, but recursion, invalid
names or references, over-large graphs and invalid transforms are rejected
before visiting any placements. A failed bake doesn't modify its destination.

The surface vocabulary stores authoring parameters such as roughness,
metalness, specular, rim and translucency. The native bake carries roughness,
metalness, emission and smooth/toon mode plus specular, reflection, fuzz
and translucency in eight normalized bytes per vertex. Object-space pigment
is baked into vertex color; normal/high profiles evaluate the original
optical terms with bounded illumination. Rim, bump and texture maps still
remain available to visitors but are not a pixel-identical Lisp BRDF. No paths, arbitrary file imports or script execution
are part of the model graph.

**Example:** `atelier_lantern` assembles the reference shrine lantern from
a lofted stone foot and cup, a pillar and collar, a nested four-post chamber,
a roof and a gilded jewel. The Workshop's Atelier section previews the lit
and unlit builds. This preset is also a compact reference for a standalone
native application.
