# R44 — The Stone Circle

The opening is a deliberately authored arrival district within the same fixed campaign geography. It no longer begins in a crowded intersection of incidental props and competing encounter scenery.

## Layout

- An open, dry stone arrival plaza with a slate-inlaid circular crest: the character wakes on an immediately recognizable landmark.
- A visible open-front teahouse, with an improved overhanging roof, posts, raised deck, warm paper lamp and a real seating/table arrangement. Bunbuku remains in reach immediately outside it.
- A separate modest storehouse with a foundation, plaster walls, roof, door, windows, and physical exterior collision; Ume has a small tended garden to the west.
- Six intentional paths connect the plaza, tea pavilion, Lantern Court, Stone Garden, Bell Court and southern route. Wayposts, landmark gates, and paired lamps establish the routes instead of random decorative clutter.
- Fewer scattered trees and mushrooms in the first district, reduced pillar clutter at the first two shrines and Bell Court, moved optional witness bell and loose physics props away from the initial route. Every retained post has matching collision.
- The first quest now names Bunbuku clearly and suppresses unrelated travel/shrine prompts until the player has met him.
- The original lavender ink blight and gradual physical color restoration remain. The campaign still starts with no restored zones. Canonical quest locations are unchanged.

## Verification

The actual opening fixture tested a dry initial floor and zero collider displacement along the first three primary walking paths. A physical player walk from the spawn to Bunbuku followed by Confirm through the real game step triggered the correct dialogue. Nearby shrine routes remain accessible. The legacy optional witness bell is no longer in the arrival walkway.

Headless Mesa desktop (640×360, Low-end), same starting view:
- R43: 144,890 submitted scene triangles.
- R44: 125,871 submitted scene triangles (13.1% reduction).
- Opening blight, restored pigment, the remote district and continental atlas rendered successfully.

The Creative Sandbox row has also been removed from Extras. Eight title/pause and release-policy menu combinations passed, including actual mobile touch selection and Portuguese labels. Existing legacy saved sandbox data and internal implementation are retained for compatibility. No new normal menu route opens it.

Actual phone FPS remains unverified; the Android build rebakes the changed packed world, not just Lisp configuration.
