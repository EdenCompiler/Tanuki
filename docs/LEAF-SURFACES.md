# Native Leaf surfaces

The C port provides 25 named material presets and 14 local procedural patterns
(including none). Use `leaf_surface_preset("wood")` and
`mesh_surface_range(mesh, first_vertex, recipe, true)` to paint newly generated
geometry before instancing. Pass false to preserve authored albedo.
A four-byte per-vertex runtime packet carries roughness, metalness, emission
and smooth shading. All-zero packets preserve legacy material behavior.
The workshop exposes every preset, and the named native creature assets and
lanterns carry material assignments. Patterns bake in model space and move with
the asset; the renderer does not require external textures.
This is not yet the full original shader graph: original procedural reflection,
fuzz and normal-map sampling are not equivalent to the packed material path.
