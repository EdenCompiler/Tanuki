# Leaf 0.4 — rigs, clips and blend shapes

An original Common Lisp implementation inspired by Three.js's separation of
[bone hierarchies](https://threejs.org/docs/pages/Bone.html), [animation clips and actions](https://threejs.org/manual/pages/animation-system.html),
and [relative morph attributes](https://threejs.org/docs/pages/BufferGeometry.html).
No JavaScript or Three.js dependency. Rendering stays in Leaf-GL; the CPU engine owns
the rigs, animation channels and deformation. Leaf 0.3 graphics are retained.

## Skeletal animation
A skeleton is an ordered hierarchy of named joints. Every joint has a local
translation, normalised quaternion rotation and positive scale. World-space
transforms, inverse bind matrices and equipment attachment sockets are derived
from the same hierarchy. Parent-before-child and duplicate names are validated.

```lisp
(let* ((rig (leaf:make-skeleton
             (list (list :root nil (leaf:make-joint-pose))
                   (list :arm :root
                         (leaf:make-joint-pose :translation (leaf:v3 0 1 0))))))
       (track (leaf:make-motion-track
               (list (list 0f0 (leaf:quat-identity))
                     (list 1f0 (leaf:quat-axis-angle (leaf:v3 0 0 1) .7f0)))
               :kind :rotation))
       (clip (leaf:make-animation-clip rig
               (list (list :arm :rotation track))))
       (pose (leaf:sample-animation-clip clip .65f0)))
  (leaf:skeleton-socket-matrix rig pose :arm
     :offset (leaf:mat4-translation (leaf:v3 0 .42 0))))
```

- `skeleton-world-matrices`: reusable forward kinematics.
- `skeleton-skin-matrices`: current world transform × inverse bind.
- `skeleton-bind-mesh`: automatic distance-based weights from joint-local bone
  segment ends. Uses the existing four-influence skinning module.
- `make-animation-clip`: compiled joint index/channel mapping. Missing channels
  keep the bind pose; clip loop time is shared by all channels.
- `blend-skeleton-poses` / `crossfade-animation`: local-space TRS blending,
  shortest-arc quaternion interpolation, optional per-joint weight mask.
  Animation clocks are owned by the game instead of mutable renderer actions.
- `bake-skin-clip`: generate stable indexed meshes at exact sample times.
  Loop clips omit the duplicated endpoint. Nonloop clips include it.

## Morph modelling and animation
`make-mesh-morph-target` computes relative vertex position and normal differences
against the same base mesh, rejecting incompatible indexed topology.
`mesh-apply-morphs` blends any collection of target/weight pairs, normalises
normals, retains color/UV data and never mutates the base.

```lisp
(let* ((base (leaf:make-sphere-mesh :head))
       (smile (leaf:mesh-deform base
                 (lambda (x y z) (values x (+ y (* .05 (abs x))) z))))
       (target (leaf:make-mesh-morph-target :smile base smile)))
  (leaf:mesh-apply-morphs base (list (list target .6f0)) :key :smile-60))
```

CPU skin/morph are suited to modelling, baking and small runtime meshes.
For crowds and low-end systems use pre-baked poses and shared mesh keys, as the
game does. This release does not introduce GPU skinning, a full glTF importer,
or automatic bone creation from an arbitrary mesh.

## Used in Tanuki
- Poko's bushy tail is one sculpted mesh with seven pre-baked relative morph
  states based on a three-joint skin; the root pose, delayed tip motion and curl
  interact. Low-end uses the same pose bank baked at lower geometry resolution.
- Birds use nine shared skeletal clip wing poses (including the old five named
  poses). Their continuous wing surface bends, instead of rigid parts sliding.
- Modelling API now exposes rig, clip, joint-pose and morph constructors.

## Verification
`sbcl --script bin/test-engine.lisp` CPU regression.
`sbcl --script bin/pose-check.lisp` real OpenGL native deformation/socket check.
Tanuki: `sbcl --script bin/pose-playthrough.lisp fast` tests gameplay inputs,
or provide a raw RGB path to capture 1280×720 gameplay at 30 Hz.
