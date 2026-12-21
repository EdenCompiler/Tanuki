# Moon Chorus — procedural sound and music

Updated by [LeafScore](LEAFSCORE-AUDIO-COMPILER.md): all non-cinematic themes now compile through the standalone score DSL to 44.1kHz stereo, rather than the earlier game-local additive loops. Ambience and short event effects retain the 22.05kHz procedural foley path.

The game now has ten original biome themes, a title theme, wilderness
variation, battle and arena themes, plus the earlier cinematic score.

| Region | Original theme | Character |
|---|---|---|
| The Hollow | Mothlight Meadow | Gentle flute, major harmonies and plucks |
| Comma Marsh | Reeds Between Words | Dorian reed melody and rippling pads |
| Ellipsis Dunes | Footprints in Amber | Minor plucks with hand percussion |
| Footnote Peaks | Bells Above the Clouds | Spacious pentatonic bells |
| Quotation Wood | The Speaking Trees | Wooden mallets and answering flute |
| Asterisk Barrens | Unwritten Stars | Low, searching minor bells |
| Moonpetal Orchard | Petals of Home | Bright pentatonic plucks |
| Amber Steppe | Caravan of the Dawn | Brisk reed and hand percussion |
| Whitepine Tundra | Hearth Beneath Snow | Slow major bells and warm sustained chords |
| Lotus Fen | Water Remembers | Five-note flute and watery mallets |

Each track has its own tempo, scale, chord progression, melodic motif,
instrumentation and percussion. Eight-bar stereo loops range from about 19 to 31 seconds. The compiler renders the orchestration and folds the tail to the beat-exact loop boundary.

Environmental loops use synthesized filtered noise, wind swells, bird-like
chirps, water plops, snow wind and sandy gusts. Exploration music crossfades
when the biome changes; a nearby encounter selects a battle theme, and arena
trials have their own faster motif. Dialogue and menus reduce the music and
ambient levels. The opening retains its original seekable score.

## Spell and movement sounds

Two dozen distinct original foley cues include casting chimes, water splashes,
ice growth and shattering, thunder, fire, healing, wind, wards, strikes,
impact, drums, jumps, rolls, hurt, landing, rewards, footsteps in grass,
water, stone, sand and snow, UI and subtle dialogue ticks. They are emitted
by real game state transitions and new visual effects, not a timer unrelated
to gameplay. Rewind does not re-trigger old effects. Nearby effects are
panned and attenuated by distance relative to Poko's camera. Large bursts
are deduplicated and capped.

## Options and native playback

**Settings -> Audio** has independent Master, Music, Ambience and Sound
Effects volume controls in ten-percent steps. Zero mutes a bus, and zero
Master immediately mutes the listener. Settings persist between runs.

The optional OpenAL backend uses CFFI, one device/context, two music decks,
two ambience decks and fourteen pooled short-effect sources. The PCM worker
thread prepares the procedural samples without blocking frame rendering;
OpenAL buffers are uploaded from pinned specialized arrays. Missing library
or device results in a playable silent game. On Linux install libopenal1
if you want sound; Windows uses OpenAL32.dll when available.

## Source and testing

- `tanuki/soundtrack.lisp`: original composition recipes and additive
  oscillator/filtered-noise synthesis, signed 16-bit PCM at 22050 Hz.
- `tanuki/soundscape.lisp`: biome/battle selection and actual event cues.
- `tanuki/native-audio.lisp`: optional native playback.
- `tanuki/audio-mix.lisp`: offline stereo reference mixer for capturing the
  same cue stream; sample count is locked to the 60 Hz simulation.
- `tests/audio-tests.lisp`: deterministic synth, region selection, effects,
  mixing and persistence regressions.
- `bin/chorus-native-check.lisp`: verifies actual OpenAL buffers, sources,
  looping, panning, transitions and cinematic seeking. For headless systems,
  use `ALSOFT_DRIVERS=null sbcl --script bin/chorus-native-check.lisp`.
- `bin/chorus-export.lisp`: export full generated music, ambience and FX WAVs
  with `sbcl --script bin/chorus-export.lisp soundtrack/`. Add `--medley`
  for a 60-second preview of the ten biome themes.
- `bin/chorus-capture.lisp`: real gameplay across five biomes and an elemental
  encounter, recording the exact PCM cues in a synchronized 30fps video.

No third-party samples, licensed recordings or downloaded sound assets
are needed. Music and sound effects are generated entirely by the game code.
