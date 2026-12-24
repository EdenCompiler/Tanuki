# Resident life (0.46)

The native life module ports the original Lisp life-simulation concepts into
persistent resident-specific state. The existing civic population ledger
remains authoritative; its bounded resident roster is the animated, local
representation, not an assertion that every abstract citizen is simulated
at full resolution.

* Each resident receives a unique lifecycle identifier, birth day, elder
  threshold, needs, savings, work destination, household and door state.
  Later arrivals use fresh identity seeds. Some population additions are
  children with identified adult parents, smaller silhouettes and no work
  schedule; they mature after six simulation days. Adults can become elders
  and eventually retire from the civic population. Departures and deaths
  are recorded separately; the census tracks births, settlers and elders.
* The same food economy influences hunger. Fatigue falls at home and grows
  while active; exhausted inhabitants rest and hungry inhabitants seek social
  time. Adult work generates modest savings and individual work sites.
* Residents approach their actual home/work entrances, request the existing
  physical hinged door, enter through the opened leaf, and stand on the
  same raised room floor as the player. They request the door when leaving,
  and automatically opened doors close only when the threshold is clear.
  Manual player doors are not automatically closed. Navigation outside the
  immediate transition still uses the existing resident routing, not a new
  global navigation mesh.
* Save v13 retains lifecycle identities and occupant state. Older supported
  saves initialize missing resident records from their saved inhabitants.

The resident life fixture tests actual door opening, entry, floor alignment,
automatic closure and exit, parent identity, maturation, hunger and save/load.
Live scenarios `resident-home` and `resident-child` use the regular gameplay
loop; the latter fast-forwards the ordinary economy to a child birth.
