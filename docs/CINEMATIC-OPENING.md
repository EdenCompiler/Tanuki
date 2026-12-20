# Cinematic opening — The Night the Lantern Vanished

Both **Play Story Demo** and **New Game** now begin with a 33-second, real-time
3D film. The old opening cards are no longer the default opening sequence.
ENTER skips to the next shot; ESC starts playing immediately. Both natural
completion and skipping land at the same location, orientation, first quest,
and camera. Later chapter cards and all seven Lantern Accord quests are
preserved.

## Storyboard
1. An aerial flyover of Moonpetal Orchard at golden hour.
2. Petalbrook's fox keeper and Sunreed's human courier meet at the shared
   ceremonial lantern.
3. Dusk darkens into violet as an animated ink wraith rises, reaches for the
   lantern and steals its light. The traders retreat.
4. The Lantern Court's three lights die in sequence.
5. A close, low camera shows Poko resting; Cho flies into view and wakes him.
6. Poko sits, looks at Cho and rises while she tells him to find Bunbuku.
7. Poko walks toward the stone circle while the title appears. The camera
   tracks him, letterbox bars withdraw, and control returns at the exact
   normal third-person camera position.

No separate external video is needed to play this sequence. Every shot is
computed from its timestamp, using the live scene geometry and the actual
character rigs. Cinematic props/actors exist in the frame description only,
so no NPC state, quest flags, combat arena or spell progress is polluted.

## Code
* `tanuki/cinematic.lisp`: data-driven shot intervals, camera interpolation,
  procedural ceremonial lantern and shadow, Poko poses, character blocking,
  native lighting, particles and subtitles. A pure state evaluator, independent
  of graphics and audio backends.
* `tanuki/game.lisp`, `view.lisp`: intro mode and transition into live gameplay.
* `tanuki/intro-score.lisp`: original deterministic synthesized music and sound
  effects (33 seconds, 22,050 Hz mono PCM; no recordings or samples).
* `tanuki/intro-audio.lisp`: optional OpenAL playback via CFFI in the native
  PLAY system. Audio starts/seeks/stops with the cinematic. If OpenAL or an
  output device is not present, the game remains playable and the intro is silent.
  Native Linux uses libopenal.so.1; Windows uses OpenAL32.dll.
* `bin/intro-capture.lisp`: render the actual 3D intro at full frame size,
  followed by real movement and the initial Bunbuku dialogue.

Launch normally with `sbcl --script run.lisp`. The program plays the intro
in real time at the display refresh rate. The separately delivered gameplay
video is a native capture with the exact procedural soundtrack.
