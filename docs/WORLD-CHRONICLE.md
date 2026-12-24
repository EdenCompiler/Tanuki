# Persistent world history (0.49)

The C port now has the original Lisp world-history model of dated structured
records rather than only the small recent-message ring. Events have a serial,
simulation day, category, town and when known the actual person or subject.

* A bounded recent archive of 240 ordinary reports and a separate 192-slot
  landmark archive preserve significant records without recent-event churn.
  48 legend slots retain unique named people. Limits are explicit: once
  a permanent archive is full, new events use the ordinary recent ring.
* Founding records use the real starting residents. Town growth thresholds,
  hunger/disaster transitions, births, settlers, casualties and departures
  reflect the actual civic and life simulation. Older saves receive an
  honest first-surviving census rather than fabricated founding names.
* Research events identify the actual worker who completed an invention.
  Rebuilding a destroyed prototype is distinguished from the first invention.
  Founder, inventor and player-trust legends are idempotent; the ledger
  remembers named legendary figures after death.
* A town can build a cultural stone memorial after reaching 36 inhabitants.
  A clear dry site near the hall is selected, away from buildings, roads and
  physical objects. The monument has a solid collision and integrity, can
  be destroyed by real spell impact/fields and leaves a broken base. Its
  destruction changes local trust but does not erase the archived events.
* The illustrated field journal adds History, with world, legend and six
  town filters, a town overview and dated browsable records. Interacting
  with a standing memorial opens its town archive. The journal remains
  available even after a memorial is destroyed.

Save v16 adds the archive and monuments with the previous save prefixes
still readable. The native fixture runs 220 ordinary economy turns,
checks inventions and named legends, overflows the recent ring, checks
chronological ordering, destroys a memorial, and verifies saved records.
The `history-archive` and `history-destroy` gameplay routes use the actual
settlement economy, player input and journal rather than demonstration-only
geometry.
