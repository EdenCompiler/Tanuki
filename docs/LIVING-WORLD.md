# Native PC living world

Game ownership: `Tanuki/community.c` contains resident interactions, market,
faith, the three border fronts and artifact workshops. `world.c` owns the
economy clock and event hooks, while `polity_state.h` defines the persistent,
pointer-free front and chronicle records. Native saves use version 5; older
experimental saves are rejected instead of importing an incompatible C layout.

## Simulation order

An economic turn lasts 20 world seconds. Existing caravans arrive before
town production and consumption. Local stores, construction, and hunger then
feed the border simulation; military upkeep and new artifact shipments follow.
New general cargo respects the latest border phase. Destroyed halls close
settlements and their workshops. Skirmishes cost actual troops and food, while
withdrawals and ceasefires reopen trade.

Animal workshops fit lawful prewritten seals into housings. Human workshops
build unenchanted housings and consume imported seals to power tools. Humans
operate artifacts; they do not compile or cast magic. Both partners reserve and
deduct stock before exchanging it, the cargo arrives one economy turn later,
and a closed recipient cannot receive it. Supplies halt on a skirmishing route.
The stats track different events: manufacturing, operation, imports and exports.

The world responds even if the player is absent. Border simulation is aggregate,
with individual guards marchable to active camps; it does not make every
casualty a physical duel. Players may remain neutral, supply a side, or buy
an armistice with 5 mon and at least +10 trust in both villages.

## Civic invention

Residents research their local trade rather than receiving inventions on a
timer. The first technique needs 17 residents and a workshop; the second uses
a storehouse at 29 residents. The town pays wood, stone and tools, needs
enough food, and advances during three working shifts. A named craftworker is
credited and a physical prototype appears near the research site. For example,
Blossom grafting raises Petalbrook food production by 24%, the Goldgrain mill
raises grain output, and Whitepine's tool lathe grants two tools per turn.
Sunreed's textile shuttle expands shipment capacity on its outbound routes.
The storage research raises food capacity from 200 to 260. Destroying either
the site or the prototype suspends its bonus. An intact site can pay to
rebuild a destroyed prototype, preserving the original inventor and count.

The simulation records first crossings of the three census thresholds.
The current Native archive remains bounded; it is not the Lisp archive's
full historical index.

## Residents

Ordinary conversation and gifts affect the individual, with daily limits and
one-time bond milestones. Favors only reward completion once. Gate workers ask
you to clear a new local raid; market and garden workers ask for supplies.
Completed favors spread through a resident's neighbor and coworker rather than
the whole village. Taking a position on historical prejudice is a separate,
remembered conversation with possible consequences in both settlements.
Personal witness memory complements the separate public penalty for illegal
weaving.

## Fixture

`make build/test-polity_test && ./build/test-polity_test` covers one-turn
artifact trade, warehouse closure, skirmish losses, embargo, aid, truces and
save/reload, and social cooldowns, choices, witnesses and raid favors.
