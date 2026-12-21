# Resident intelligence (0.47)

This is the resident counterpart of the original Lisp creature-intelligence
module. It is deterministic, local, identity-based and bounded; it does not
use an LLM or expose hidden global knowledge.

* Social or shared-household encounters within 3.2 metres reinforce up to
  five reciprocal contacts per person. Meetings respect actual room
  occupancy. Residents remember other residents by persistent lifecycle ID,
  not a recyclable entity-array slot.
* Familiar friends may approach one another during social time, stop close
  by, face one another and use the existing expressive social animation.
  Dialogue can refer to a familiar person. News of a completed favor
  preferentially reaches a learned contact, with the existing fallback
  for residents who have not formed connections.
* Real injuries create spatial danger memories and a brief direct alarm.
  Same-town, outdoor people within nine metres receive the warning and
  flee; a derived warning does not generate a second wave. Predation
  uses the same path and resident deaths enter the lifecycle ledger.
  Danger expires after 85–120 seconds rather than establishing a permanent
  omniscient hostile faction.
* An inexpensive local path planner queries the actual indexed building
  footprints, selects a clear exterior corner when a direct route is
  obstructed, and caches the waypoint. The real door/room transition
  remains authoritative for indoor movement. This is bounded local
  avoidance rather than a full global navigation mesh.
* Save v14 persists contact IDs, danger, panic and navigation state.
  Prior supported saves initialize empty minds. Reused resident slots
  cannot inherit stale friendship.

The new fixture tests reciprocal contacts, non-propagating local alarms,
expiry, a physical town-hall detour, and save/reused identity behavior.
Live gameplay scenarios `resident-social` and `resident-alarm` use
the normal resident AI and ordinary spell input to exercise the systems.
