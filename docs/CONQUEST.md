# Territorial wards and fortress challenges (0.155)

This feature is an original C expansion, separate from R39's source-authored
border companies. It is automatically enabled in interactive Adventure and
Sandbox worlds, including migrated older saves. Training/arena modes and the
original replay fixtures do not start this independent system.

## Play

The six villages each have an outlying fortress, and the three marches have
wardforts. Each has a physical courtyard, fortified walls, four towers, a
color-coded banner and a council marker outside the southern entrance. Open
the map to see a sampled territorial-control overlay and named fortress pins.
Approach the glowing council marker and press Interact (Enter on desktop,
Interact on mobile). Pledge to the keeper or declare/join an eligible rival
challenge. During a ward contest, spend one Ink to channel an offensive
claim glyph or renew the keeper's ward. These contributions resolve on the
next civic turn, and repeated contributions are bounded.

A challenge can also be resolved peacefully: negotiate with both villages
when their trust is at least +10 and pay 5 mon. Remain independent at any
time. No change is made to the original citizen identity registry or their
species; the claimed ward changes administration, not ethnicity.

## State and simulation

Each persistent site owns a limited geographic domain. The controlling
faction is queried by weighted closest site, with unclaimed wilderness
outside the domains. The five-stage lifecycle is peace, challenge declared,
ward contest, claim ritual, and occupation. The ward seal must be unbound
before claim progress can accumulate. Failure or an accord ends a contest;
a successful claim immediately changes the region's controller and starts
a temporary unrest/recovery period. Once stable, controlled wards add
bounded commerce to their controlling settlement.

The separate deterministic campaign layer updates during civic turns
(20 seconds of simulation), regardless of where the player is. Influence
accrues from established villages. Eligible factions and adjacent wards
are evaluated independently of the source border phases, while source
armistices are respected. A faction has at most one active challenge, and
the AI proposes new challenges only when the concurrent campaign budget
allows. Defending and challenging influence are spent on a contest; depleted
influence, failed claim and village loss can terminate a contest. There are
no extra full-world AI actor allocations, and nearby fortress rendering
has a distance cutoff. The walls collide with the player; a sealed gateway
blocks entry during ward contests and opens when the ward is unbound.

The game records changes in the civic chronicle and stores the entire
campaign state in save v64. The v63 prefix migrates without losing its
original guard state and the live application initializes fresh wards.
The original border military continues independently.

## Validation

- Native conquest regression: challenge, sealing collision, open gateway,
  Ink expenditure and cooldown, player-aided capture, occupation/recovery,
  defense, accord, territorial ownership, distant simulation, model culling,
  save v64 round trip and v63 prefix migration.
- 360 deterministic autonomous turns: 11 captures and 26 surviving keeper
  challenges in the isolated balanced fixture.
- Offscreen SDL/GL test renders the actual fortress and council UI, opens
  it using the gameplay interaction, exercises challenge/neutral/return
  actions and repeats the shared input path in mobile mode.

This is a glyph-based territorial contest designed for Tanuki. It is not a
physical army siege sandbox: the independent contest uses abstract influence
and ward mechanics rather than individually simulated siege machinery.
