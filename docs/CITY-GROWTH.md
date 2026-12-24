# Demand-led district expansion (0.45)

The C implementation follows the original Lisp city-growth and household
modules. A small settlement retains its founding institutions and agricultural
lots; the remaining reserved building slots are placed organically when the
simulation approves a new district project rather than appearing as a fixed
set of prebuilt houses.

* Housing pressure takes priority; residential, market, industrial, supply,
  agricultural and civic districts have population-dependent demand.
* The lot search considers street endpoints and existing infrastructure.
  Candidate footprints must be dry, flat, clear of other buildings, and clear
  of railway corridors; the front door has a dry link to its anchor.
* The project pays local wood, stone and tools in advance. A resident not
  assigned to the road crew is assigned a construction destination. Stakes,
  lumber and foundation blocks show the unfinished work; the finished
  building uses the existing culture-specific model and interior system.
* Completion updates the shared spatial collision index. New city roads
  extend from stored anchors to the real entrances in discrete sections.
* Stable resident-home assignments retain up to four residents per home;
  destroyed or invalid residences are reassigned. Night schedules lead to
  the assigned home's entrance. This is household placement, not yet a
  full birth/genealogy or indoor sleeping simulation.
* The civilization ledger reports settlement tier and completed district lots.
  Save v12 persists project, lot, household and serial state.

The engine remains bounded by its existing 144 building slots (24 per
settlement, including founding buildings); ten slots per settlement are
reserved for organic expansion. This preserves the existing save prefix.
There is no claim of an unlimited city simulation.

Tests: `make test`, including city-growth and existing civilization research
regressions. The two native gameplay scenarios advance the actual economy and
then play normally: `city-build` captures a project finishing in live town
simulation; `city-growth` approaches a completed district shop.
