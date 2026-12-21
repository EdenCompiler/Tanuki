# The Living Continents
The map is now 3.6 km across, up from 1.44 km (6.25× the square area).
The Kindred mainland preserves the original settlements, rail corridor,
shrines and ruins. Three distinct landmasses surround it: Jade Coast,
Sable Reach and Crownlands. Continental masks establish shorelines before
large-scale ridges and local noise establish relief. Connected channels are
carved below sea level, forming tidal rivers, estuaries and deep canyons;
the ocean is rendered with the animated water material across the entire
map, and the physics solver uses actual submerged terrain. Four ferry
landings offer normal players a way across the water. Outer regions can
also be visited in Creative through the Travel to biome menu.

Three caverns are physical, traversable rock vaults with distinct interiors,
wall colliders, two open ends, stalactites and collectible resources. They
are constructed above a recessed/level terrain floor rather than using
fully volumetric underground terrain. This keeps the terrain grid and
physical collision consistent. No claim of arbitrary underground digging.

The world generator evaluates each vertex once and calculates normals
from the stored grid. The triangle sampler still matches the rendered
surface. Gameplay draws terrain tiles within the usable camera range,
and lower-end profiles retain actor-safe terrain detail.

## Founding communities
Six settlements begin with 4–6 residents, two homes, a well and optional
farm. The remaining parcels are blueprints, invisible and non-solid until
actually constructed. Food, labor, wood, stone, tools and housing limit
growth. Every 20 world seconds, healthy adults collect resources, build
one structure when needed, and periodically increase population. More
people enable markets, halls, workshops, roads and eventually defenses.
The existing trade, famine, destruction, artifact and military systems
continue to operate. Refugees enter another supplied settlement of their
culture only if spare housing exists. Armies grow from real population
and equipment, war casualties reduce population, and the political
territory radius expands with population. The civilization ledger and
world atlas show live state. New Game and Creative both use founding
mode; practice/legacy worlds retain their original scripted setups.
The current simulation tracks aggregate populations above the 24 visible
NPC representatives per town. It is not a full WorldBox clone or a
simulation of every citizen's genealogy.

## Research references and decisions
- [Génevaux et al., Terrain Generation Using Procedural Models Based on Hydrology (SIGGRAPH 2013)](https://perso.liris.cnrs.fr/apeytavi/website/publication/hal-01339224/): start with connected drainage graphs and carve river patches into terrain.
- [Cordonnier et al., Large Scale Terrain Generation from Tectonic Uplift and Fluvial Erosion](https://perso.liris.cnrs.fr/apeytavi/website/publication/hal-01262376/): structure large-scale elevation/ridge patterns before evaluating local detail. Our procedural ridge field approximates uplift rather than numerically simulating tectonics.
- [Emilien et al., Procedural Generation of Villages on Arbitrary Terrains](https://perso.liris.cnrs.fr/apeytavi/website/publication/hal-00694525/): incremental housing and street growth driven by settlement needs.
- [Worldfall official website](https://worldfall3d.com/): the ground-level world should depict the same live towns, terrain and politics as the strategic map. The code and artwork here are original; no Worldfall or WorldBox assets were copied.
