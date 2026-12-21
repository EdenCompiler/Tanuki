# Opening scene and camera parity (0.27)
The pinned Common Lisp source is authoritative for the camera and start:
`tanuki/chart.lisp` (+start-point+), `tanuki/game.lisp` (fresh-player,
start-rig), `tanuki/player.lisp` (rig-camera, rig-look, move-wish).
C's angle denotes forward direction, whereas the Lisp rig's yaw denotes the
outward boom direction; the equivalent C start angle is pi - 0.70.
A fresh open-world game starts on the actual circle at (0,8), with ground
height sampled for the player, focus (0,2.5,8), 11m boom, .38 pitch,
.85 rad lens. The cinematic handoff and first gameplay frame share this
rig. Training and arena retain their own spawn and camera. Loaded saves
keep their stored positions. The original body model is used at unit scale;
the same scale drives the four-paw contact solver. Mouse/arrow directions
and strafe now match projected screen right instead of the mirrored +X axis.

The west/south light vector (-.4,.7,-.5) is sourced from
`leaf/frame.lisp` and is used for the sky, surface lighting and full
shadow-map projection. The reusable Leaf renderer exposes its direction;
unset retains the old default. Low-end uses a separately batched, unlit
alpha-composited contact/cast approximation: every shadow ring vertex
samples collision terrain, with inner core and two feather edges. The
opening groves, lanterns and pavilion use authored roots and projected
heights. No extra shadow camera on the low profile; ordinary shadow
decal pigment is no longer sent through the magic-effect shader.
The introductory circle is peaceful: the roaming moth starts beyond the
garden on the path to the next region. Bunbuku and Ume retain their
pigments as in the original corruption rules; Cho's wings retain color
and a gentle additive halo.

The natural terrain and story systems remain native C. The original
camera placement is exact at rest; the landscape generator still differs,
so the comparison is not yet pixel-identical.
