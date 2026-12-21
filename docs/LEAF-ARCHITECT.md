# Leaf Architect

A renderer-independent Common Lisp procedural building toolkit. Foundry,
Sculptor and Organic remain included. Architect adds constrained shape
grammars, scoped placement, modular façade geometry, roof and stair generators.

## Professional workflow references

Research used primary official documentation and a production case study:
- [Unreal Engine PCG Shape Grammar](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-shape-grammar-with-pcg-in-unreal-engine):
  asset modules, repeat expressions and weighted alternatives inspire the
  bounded Lisp grammar and deterministic rules.
- [SideFX Labs Building Generator Utility](https://www.sidefx.com/docs/houdini/nodes/sop/labs--building_generator_utility-2.0.html):
  explicit dimensions, pattern variations and fit priorities inspire
  per-module minimum, nominal and maximum sizes.
- [SideFX / Embark: procedural buildings of THE FINALS](https://www.sidefx.com/community/making-the-procedural-buildings-of-the-finals-using-houdini/):
  shared blockout dimensions, independent feature generators, clean topology
  and collision derive from the same plan. Leaf applies these ideas with
  its own implementation, without requiring Unreal or Houdini.

## 1. Grammar and fitted bays

```lisp
(let ((modules (list
                (make-grammar-module :name :door :width 1.2
                    :min-width 1.2 :max-width 1.2)
                (make-grammar-module :name :window :width 1.0
                    :min-width 0.7 :max-width 2.0)
                (make-grammar-module :name :wall :width 1.0
                    :min-width 0.5 :max-width 2.0))))
  (grammar-layout '(:seq (:pick (3 :window) (1 :wall))
                         :door (:repeat 1 2 :window))
                  modules 4.0 12345))
```

Use a keyword token, sequence, weighted pick, bounded repeat, or optional
probability. The generator uses a local deterministic seed; it never
evaluates arbitrary code from grammar data. `grammar-expand` resolves a
rule to tokens and next seed. `grammar-fit` fits one token sequence into
a requested length with min/max constraints and returns contiguous
module spans. `grammar-layout` samples bounded alternatives until one
fits, or reports an impossible fit. Fixed nominal/min/max dimensions
protect door sizes and similar modules. Each span has name, start, width.

## 2. Spatial construction scope

`make-arch-scope` holds a root transform and full dimensions, rooted at
floor center. `scope-face` places a facade scope on the front, back,
left or right with its local +Z pointing outward. `scope-split` divides
a volume along X, Y or Z by relative positive weights. Scopes support
building grammar hierarchies and independent feature placements.

## 3. Actual opening geometry and modular inserts

```lisp
(forge :wall-with-window
  (wall-panel 4.0 3.0 0.20
    '((:arch 0.0 0.25 1.2 1.6))))
(forge :window-trim (opening-frame :arch 0.0 0.25 1.2 1.6 0.12 :border 0.07))
(forge :glazing (opening-insert :arch 0.0 0.25 1.2 1.6 0.05))
```

Opening kinds are :arch, :round (ellipse), and :rect. Panels are
closed solids containing real apertures, not a painted imitation.
Frames/inserts share the same outline and can be colored independently.
Openings must be fully inside the panel and disjoint; a door has a small
threshold rather than cutting the polygon boundary.

## 4. Roof and stair modelling

```lisp
(forge :hip (hip-roof 6.0 5.0 2.1 :ridge 0.65))
(forge :gable (hip-roof 6.0 5.0 2.1 :ridge 1.0))
(forge :pyramid (hip-roof 6.0 5.0 2.1 :ridge 0.0))
(forge :stairs (staircase 1.8 0.9 1.6 6))
```

Ridge length fraction changes the roof between pyramid, hipped and gabled.
All have closed bottoms and hard-edged planar faces. Staircase is a single
stepped solid extrusion (local +Z ascends), rather than stacked boxes.

## 5. Tanuki interpretation

The 96 existing house lots retain their streets and village populations,
but each has a stable unique seed with a culture-specific blockout, four
family variants, dimensional and material variations, modular facade
rules, structural features, and a role (home, workshop, storehouse).
House parts are compiled in local space once per recipe and cached;
instances use the same engine mesh catalogue and render batching.
Colliders derive conservatively from the blueprint's dimensions rather
than an unrelated fixed-size building. Atlas footprints reflect generated
width/depth and polygonal cottage shape.

| Settlement | Tradition | Construction and culture |
|---|---|---|
| Petalbrook | Lantern Guild | Hexagonal/octagonal timber cottages, lantern porches, double roof tiers, blossom sigils, orchard craft and moonrise hospitality |
| Sunreed | Caravan Compact | Adobe courtyards, flat parapet roofs, windtowers and striped shade awnings, water hospitality and caravan trade |
| Whitepine | Hearth Oath | Steep snow roofs, timber braces, chimneys and loft dormers, communal hearths and mountain woodworking |
| Lotus Landing | Reed Covenant | Raised houses, stilts, stair landings, reed hip/pyramid roofs, fishing decks and river-sharing customs |

Village identities are exposed in the journal, local standing HUD,
keeper and role-specific dialogue; different daily phase lengths govern
market/work/home routines. Existing animal/human distrust and reputation
logic, village counts and save system remain intact. On an old save,
start a new adventure for the regenerated house lot seeds. The houses
are detailed exterior assemblies; interiors are not yet traversable.

Core implementation: leaf/architect.lisp. Game data: tanuki/frontier-data.lisp.
Culture-specific generators and kit: tanuki/architecture.lisp.
