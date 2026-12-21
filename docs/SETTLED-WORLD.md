# Settled world — architectural scale, road construction and terrain relief

## Architecture
- Seeded footprints are now 1.48 times wider, 1.55 times deeper (about 2.29 times the floor area), not a uniform scale applied to furniture. Ground-floor ceiling heights are 3–3.6 local meters, upper-floor heights 2.65–2.85. Doors, furniture, wall collision and room support all use the same plan.
- Village local-to-world coordinates are expanded 50%, with the inverse transform used by residents. The plot, road, market, military and farm layouts use the same coordinate conversion; settlement grading has a larger footprint.
- Homes have a cooking hearth, sleeping area, seating, shelves, storage, a rug and partition screens where the plan permits. Shops have differentiated furniture and service counters. Wider facade bays retain windows and beams. No prefabricated house assets are imported.
- Upstairs still uses the previous interactable stair transition rather than free stair climbing. Building geometry is not an architectural CAD simulation.

## Road and ground
- Road beds are real terrain-conforming meshes with crowned tops and sloping shoulders; a spatial index supplies the matching surface elevation to player movement. Village roads retain construction/growth tags. Terrain beneath a future road is pregraded.
- The road material library supplies procedural earth, cobble/stone and boardwalk pigment, with small curb blocks and gravel at the main roadside. Opening paths are physical dirt-track surfaces as well.
- Terrain shading uses distance-faded local normal gradients, soil/grit variation, biome colors and existing restoration. Actual small grass and stone meshes occupy yards and verges, excluding road beds, railway and planned buildings. Low-end foliage culling remains active.
- Roads and terrain remain procedural and renderer-independent. Fine ground texture relief is shaded, not collision geometry; large-scale terrain retains the triangle-plane sampler.

## Verification
Run the civilization tests, especially the new house-size/lot spacing and raised-road support tests, and the native bin/settled-world-playthrough.lisp recording.

The world presentation also uses a lower exposure, stronger contrast and slightly richer pigments, with restrained bloom. Stairs are placed off the central circulation lane so shoppers can approach a counter without walking into a stair mesh.

Update: founding worlds now use the completed-road construction plan in
GROWING-ROADS.md. The pregraded road network described above is legacy-only.
