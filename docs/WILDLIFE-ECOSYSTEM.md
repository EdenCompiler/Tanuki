# Wildlife ecosystem

The founding adventure and Creative Sandbox track real, saved animal entities.
Firstborn and Handborn citizens retain their own identity, families, dialogue and
civilization. A naturally shaped Firstborn fox and a wild fox share organic
model components; clothing, carried belongings, social behavior and an
interaction reveal the difference. Appearance alone is not a sapience test.
A hungry wolf can hunt a human or sapient animal as well as ordinary prey.
Citizens flee from attacks, suffer wounds, recover when safe, and may die;
deaths change the actual settlement population. Guards can deter and strike
predators, and the player can defend themselves with regular combat.

## Simulation
- Six wild species: hare, songbird, deer, fox, wolf and hawk.
- Ten potential habitat regions across the mainland and three continents.
  Centers and water access are resolved on the actual terrain. Animals feed at
  renewable forage patches and drink at real shoreline sites or small springs.
  Resource stock is finite, seasonally replenished and affected by weather.
- Hunger, thirst, health, age, sex and parent ID are persistent. Healthy adult
  pairs breed in suitable seasons after gestation, with local carrying-capacity
  checks. Young grow to adulthood; starvation, dehydration, predation, age and
  hunting cause permanent loss. Carnivores actively chase prey and feeding
  requires physical proximity.
- Low resources or winter conditions can initiate migration to a suitable
  habitat. Animals move to their destination, with ground collision and water
  boundaries; birds can cross water. The habitat census changes on arrival, not
  simply on selecting a destination. Ground animals use local obstacle
  avoidance, not a global navmesh; some migration routes may be obstructed.
- Nearby animals update at live gameplay rate, distant ones at staggered
  intervals. An economy turn in Creative also advances wildlife motion, needs,
  season and breeding. The game does not simulate while closed.
- Predation is abstract survival behavior, not a gore mechanic. Wild animals
  are mechanically distinct from sapient citizens even when their bodies look
  nearly identical.

## Playing
Press F8 > Wildlife ecosystem to see habitat populations, births, hunts,
migration counts and resource stocks. Select a habitat for species and young
counts and recent events. Approach a wild animal and press Enter to observe
its current behavior. Citizens continue to use normal conversation.

Implementation: tanuki/ecosystem.lisp, wildlife-models.lisp, frontier.lisp,
life-simulation.lisp, military.lisp, view.lisp, UI. All assets are procedural.
