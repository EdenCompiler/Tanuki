# LeafScore 1.0 — a reusable Common Lisp composition compiler

LeafScore is part of Leaf's modular engine, not the game renderer. It accepts
a literal Lisp score, compiles validated music data into timed polyphonic
events, renders expressive stereo instruments into floating-point tracks,
mixes named buses, and exports an arrangement suitable for further mastering
or use in games. It is dependency-free apart from Leaf's own toolkit; no
audio device, graphics driver or samples are needed to render.

This is professional-oriented composition and DSP tooling. The included
instruments are procedural acoustic-inspired synthesis, **not a recorded
concert orchestra or VST host**. Import your own licensed PCM samples when a
realistic recorded instrument is desired. MIDI and individual WAV stems let
the score move into a commercial DAW without rebuilding the arrangement.

## Quick start

From the source directory:

```lisp
(require :asdf)
(load "load.lisp")
(asdf:load-system :leaf-audio)

(leaf-audio:defscore *my-piece*
  :title "A lantern" :bpm 76 :meter (4 4) :sample-rate 48000 :tail 2.5
  :master (:compressor (-17 1.8 .02 .25) :reverb .08)
  (:tempo 8 82)
  (:bus :room :reverb .23 :room .77 :highpass 55)
  (:phrase :motif
    (:note 0 :d5 1.7 .65 :articulation :legato)
    (:note 2 :f5 .9 .72)
    (:note 3 :e5 .9 .60))
  (:track :piano :instrument :felt-piano :bus :room :pan -.25
    (:arp 0 (:d3 :minor9) .5 8 .65 .55 :order :updown)
    (:chord 4 (:bb3 :major7) 3.9 .47 :strum .04))
  (:track :violin :instrument :solo-violin :bus :room :pan .3 :humanize-ms 6
    (:clip :motif :at 0 :length 4 :repeat 2)
    (:automate :expression (0 .65) (4 1.1) (8 .4))))

(let* ((plan (leaf-audio:compile-score *my-piece*))
       (mix (leaf-audio:render-score plan :normalize t :stems t)))
  (leaf-audio:write-wav "master.wav" mix) ; 48kHz stereo PCM24
  (leaf-audio:write-midi "arrangement.mid" plan)
  (leaf-audio:write-stems "stems/" mix))
```

The full authored example **Lanterns Beyond Winter** is in
`examples/lanterns-beyond-winter.score.lisp`: eight instruments, four tempo
changes, a recurring melodic theme, counterpoint, voiced harmony, expressive
humanization and a gradual orchestral arc. It renders about 54 seconds.

```sh
sbcl --script bin/leafscore-compose.lisp examples/lanterns-beyond-winter.score.lisp output/ --stems
```

The example exports a true 48kHz stereo 24-bit WAV master, eight individual
track stems and standard Type-1 MIDI with separate instrument tracks, tempo,
meter and automation CCs. WAV stems are pre-bus but after track faders, so
a DAW can recreate or change the bus mix. The provided MP3 demonstration is
a listening copy of the actual compiler output.

## Grammar and time

Beat values are quarter-note units; rational or floating-point beats are
supported. Velocities are normalized 0–1. Unqualified or keyword DSL tags
are accepted. The compiler handles pitch names (:C4 = MIDI 60, :F#3,
:Bb5), fractional MIDI pitches, polyphonic chords, arpeggios and reusable
phrases. Chord qualities include major/minor, diminished, augmented, sus2/4,
major/minor/ dominant seventh, half-diminished seventh, major/minor ninth,
added ninth, sixth and power chords.

- `(score :title ... :bpm ... :meter (n d) :sample-rate ... :tail ...
  :seed ... :master (bus-options...) declarations...)`
- `(tempo beat bpm)` inserts a tempo change. Timing integrates the
  piecewise tempo map, rather than multiplying by a fixed rate.
- `(phrase name note/chord/arp/clip ...)` defines reusable data.
- `(track name :instrument id :bus name :gain-db db :pan -1..1
  :humanize-ms 0..50 :swing 0..0.49 statements...)`
- `(note beat pitch duration velocity :articulation :legato :pan 0.2)`
- `(chord beat (root quality) duration velocity :strum beat-delay)`
  or explicit pitches, e.g. (:d4 :f4 :a4 :e5).
- `(arp beat chord step count duration velocity :order :updown)`
  (also :up and :down).
- `(clip name :at beat :length phrase-beats :repeat n :stretch factor
  :transpose semitones :velocity scale)`. Nested phrases have bounded depth.
- `(automate :gain-db (beat db) ...)`, `:pan`, or `:expression`:
  linear curves interpolated into the track fader.
- `(bus name :gain-db db :lowpass Hz :highpass Hz
  :compressor (threshold-db ratio attack-sec release-sec)
  :delay (seconds feedback wet) :reverb wet :room feedback)`.

Articulations normal, legato, staccato, tenuto, accent and marcato affect
gate time/dynamics. Seeded humanization is repeatable. Pan automation offsets
the track pan; gain automation offsets its static fader; expression multiplies
level. MIDI exports articulation gates, tempo, chords, static pan/volume and
automation CCs. Fractional pitches are rounded to regular MIDI pitches;
audio retains fractional pitch. Micro-timing humanization is baked in audio.

## Instruments and patch design

Fifteen built-in patches include grand/felt piano, concert harp, violin,
cello, small strings, flute, oboe, horn, celesta, marimba, timpani, brushes,
upright bass and warm pad. They use different resonant partial banks and
decay rates with velocity-dependent spectral response, ADSR, vibrato,
inharmonic hammer modes, air/bow noise, and band-limited harmonics. No
square-wave "bitmusic" preset is required.

```lisp
(instrument :glass-harp :kind :pluck
  :attack .006 :decay .8 :sustain .17 :release .63
  :brightness .81 :vibrato .03
  :partials ((1 .72 1.4) (2 .32 2.8) (3 .13 3.6) (4.03 .07 5.8)))
```

Kinds include :hammer, :pluck, :bow, :breath, :reed, :brass, :bell,
:mallet, :drum, :noise, :pad, :additive, :fm and :sample. Partials are
(frequency ratio, relative amplitude, decay rate). Custom patches can be used
for both music and short sound effects. Sample patches import user-supplied
mono/stereo PCM16 or PCM24 WAV:

```lisp
(instrument :real-cello :kind :sample :sample "licensed-cello.wav"
  :root :c3 :attack .02 :release .4 :loop-start 12000 :loop-end 48000)
```

Loop positions are source sample-frame indices; use seamless source loops.
PCM sample playback interpolates the source and applies the same envelope.

## Mixer and runtime

- Compiled score IR and named instrument/track/bus structures.
- Stereo float rendering at 8–96kHz (48kHz default), sample-timed events,
  deterministic synthesis table, velocity-dependent timbres.
- Track faders, dynamics, pan and expression automation; stereo buses with
  high/low-pass filtering, linked stereo compression, ping-pong delay,
  damped Schroeder reverb and a master peak ceiling. Optional normalization
  increases gain to that ceiling, capped at +12dB. This is a sample-peak
  ceiling, not a true-peak or LUFS mastering meter.
- WAV16/24 with deterministic dither, Type-1 MIDI and track stems.
- Limits on sample rate, duration (five minutes), tracks, phrase expansion,
  event count and working memory prevent runaway scores.
- Game integration: all ten biome, title, wilds, battle and arena themes
  now compile through LeafScore into 44.1kHz **stereo** PCM. OpenAL uploads
  stereo buffers at their native sample rate. The previous 22.05kHz mono
  cinematic and foley remain compatible. Background synthesis and crossfade
  decks keep soundtrack compilation out of rendering.

## Module layout

`leaf-audio.asd` is the reusable engine system; `leaf-audio/package.lisp`
is the public API. `score.lisp` validates and compiles score data,
`instruments.lisp` implements synthesis and PCM import, `mixer.lisp`
renders/mixes, and `export.lisp` writes WAV, stems and MIDI. No renderer
dependency. `leaf-audio/tests/compiler-tests.lisp` verifies deterministic
rendering, pitch/chords, tempo, clips, errors, stereo, WAV import/export and
MIDI. Run `asdf:test-system :leaf-audio` after loading `load.lisp`.

The game uses `tanuki/soundtrack.lisp` to build score forms for every theme,
`tanuki/native-audio.lisp` for the device playback boundary, and
`tanuki/audio-mix.lisp` for synchronized offline gameplay capture.
