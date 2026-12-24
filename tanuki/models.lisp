;;;; models.lisp — every creature and object, written in Leaf's model DSL.
;;;;
;;;; (define-model name (params...) (part ...) ...) compiles to an ordinary function
;;;; (name root-matrix params...) -> list of placed parts. Positions, rotations and colours are
;;;; expressions of the parameters, so animation is just arithmetic. Children inherit the
;;;; parent's placement but not its scale. Colours are authored in sRGB.

(in-package :tanuki)

;;; Palette (sRGB). A tanuki is a raccoon dog: warm grey-brown back, near-black legs and eye
;;; mask, pale cheeks and muzzle, a big pale belly, a bushy tail with a dark tip.
(defparameter +fur+      (rgb 0.52 0.40 0.30))
(defparameter +fur-dark+ (rgb 0.15 0.11 0.11))
(defparameter +fur-leg+  (rgb 0.12 0.095 0.095))
(defparameter +saddle+   (rgb 0.20 0.145 0.115))
(defparameter +cheek+    (rgb 0.80 0.73 0.63))
(defparameter +muzzle+   (rgb 0.93 0.88 0.80))
(defparameter +cream+    (rgb 0.92 0.84 0.70))
(defparameter +gold+     (rgb 1.00 0.78 0.35))
(defparameter +parchment+ (rgb 0.95 0.88 0.70))
(defparameter +vermilion+ (rgb 0.80 0.20 0.15))
(defparameter +gourd+    (rgb 0.86 0.62 0.24))
(defparameter +leaf-green+ (rgb 0.35 0.78 0.38))

;;; The tanuki. Besides TIME it takes a TPOSE (animation.lisp) and an OUTFIT (wardrobe.lisp), the plist of what is worn. The body is built on two
;;; invisible joints, HIPS (hind legs, tail, gourd) and TORSO (chest, belly, head, forelegs), so
;;; rearing up pivots the front over planted hind paws. Legs and tail are chains of joints with a LIMB
;;; drawn between each pair: thigh, shin and a sculpted paw. The continuous tail pivots and bends with the pose. Because a limb is placed from the positions of its two joints, however the pose swings
;;; them the leg stays one connected, rounded shape. Each pair of legs and ears is written once and
;;; mirrored with :mirror (leaf/model.lisp explains how the names are swapped).
(define-model tanuki-articulated-model (time pose outfit legs)
  (:let ((hat (getf outfit :head :leaf)) (neck (getf outfit :neck :none)) (hip-item (getf outfit :hip :gourd))
         (hat-lift (if (eq (getf outfit :head :leaf) :kasa) 0.21 0.0))
         (gear-brush (getf outfit :gear-brush :starter-brush))
         (gear-charm (getf outfit :gear-charm :no-charm))
         (gear-wrap (getf outfit :gear-wrap :no-wrap))
         (portable-loom (getf outfit :portable-loom nil))
         (brush-color (case gear-brush (:reed-brush (rgb .43 .78 .39)) (:ember-quill (rgb .95 .33 .16)) (:storm-brush (rgb .48 .82 1.0)) (:witness-brush (rgb .84 .67 .29)) (:fieldwright-brush (rgb .22 .78 .69)) (:ash-script-brush (rgb .95 .47 .18)) (:ward-scribe-brush (rgb .62 .75 .38)) (:lunar-compass-brush (rgb .71 .75 1f0)) (t (rgb .5 .32 .21))))
         (charm-color (case gear-charm (:jade-charm (rgb .3 .85 .5)) (:moon-bell (rgb 1 .80 .3)) (:glass-talisman (rgb .48 .85 1.0)) (:ember-braid (rgb .98 .42 .22)) (:wardkeeper-seal (rgb .82 .73 .37)) (:refuge-loom-charm (rgb .38 .81 .62)) (:archive-clasp (rgb .69 .48 .83)) (:moonstone-pendant (rgb .77 .86 1f0)) (t (rgb .65 .6 .52))))
         (wrap-color (case gear-wrap (:wanderer-sash (rgb .78 .24 .30)) (:warden-wrap (rgb .26 .62 .44)) (:inkweaver-mantle (rgb .43 .34 .83)) (:echo-duelist-wrap (rgb .63 .24 .48)) (:duelist-robe (rgb .74 .23 .19)) (:warded-robe (rgb .24 .44 .35)) (:archivist-robe (rgb .31 .32 .72)) (t (rgb .4 .35 .3))))
         (bob (tpose-bob pose)) (lunge (tpose-lunge pose)) (pitch (tpose-pitch pose)) (roll (tpose-roll pose))
         (twist (tpose-twist pose)) (sq (tpose-squash pose)) (inv (/ 1.0 (sqrt (tpose-squash pose))))
         (spin (tpose-spin pose)) (curl (tpose-curl pose)) (bl (tpose-belly pose))
         (blink (tpose-blink pose)) (mouth (tpose-mouth pose))
         (tt (tpose-tail-t pose)) (wag (tpose-tail-wag pose)) (tp (tpose-tail-pitch pose)) (tc (* 0.85 (tpose-tail-curl pose)))
         (hd-p (tpose-head-pitch pose)) (hd-y (tpose-head-yaw pose)) (hd-r (tpose-head-roll pose))
         (eb (tpose-ear-back pose)) (el (tpose-ear-l pose)) (er (tpose-ear-r pose))
         (fl (* 1.4 (tpose-flash pose))) (glow (tpose-glow pose))
         (hip-fl (tpose-hip-fl pose)) (hip-fr (tpose-hip-fr pose)) (hip-bl (tpose-hip-bl pose)) (hip-br (tpose-hip-br pose))
         (knee-fl (tpose-knee-fl pose)) (knee-fr (tpose-knee-fr pose)) (knee-bl (tpose-knee-bl pose)) (knee-br (tpose-knee-br pose))
         (in-l (tpose-paw-in-l pose)) (in-r (tpose-paw-in-r pose))))
  ;; joints
  (part hips  :at (0 (+ 0.52 bob) lunge) :rot ((+ (* 0.35 pitch) spin) twist (* 0.5 roll)) :when nil)
  (part torso :parent hips :at (0 0.07 0.24) :rot ((* 0.65 pitch) 0 (* 0.5 roll)) :when nil)
  (part head  :parent torso :at (0 0.195 0.337) :rot (hd-p hd-y hd-r) :when nil)

  ;; A single uninterrupted body. Its tilt follows the chest while the hip end remains near the hind legs.
  (part body-j :parent hips :at (0 0.035 0.10) :rot ((* 0.47 pitch) 0 (* 0.30 roll)) :when nil)
  (part body :surface :tanuki-coat :parent body-j :mesh :tanuki-body
        :at (0 -0.015 (+ 0.035 (* 0.018 bl))) :scale ((* 0.363 inv) (* 0.392 sq (+ 0.79 (* 0.21 bl))) (* 0.525 inv))
        :color (rgb 1 1 1) :corruptible 0.25 :emissive fl)

  ;; the spell scroll on its back, with vermilion roller ends
  (part scroll-j :parent torso :at (0.265 (+ 0.29 (* 0.01 sq)) -0.08) :rot (0 0.18 1.36) :when nil)
  (part scroll :surface :paper :parent scroll-j :mesh :cylinder :scale (0.056 0.54 0.056) :color +parchment+ :corruptible 0.3)
  (part scroll-l :surface :vermilion :parent scroll-j :mesh :sphere :at (0 0 0) :scale (0.068 0.029 0.068) :color +vermilion+ :corruptible 0.3)
  (part scroll-r :surface :vermilion :parent scroll-j :mesh :sphere :at (0 0.54 0) :scale (0.068 0.029 0.068) :color +vermilion+ :corruptible 0.3)

  ;; Small bands travel with the scroll, never floating off the roller.
  (part scroll-band-a :surface :silk :parent scroll-j :mesh :torus
        :at (0 0.116 0) :scale (0.051 0.032 0.051) :color (rgb 0.43 0.24 0.15))
  (part scroll-band-b :surface :silk :parent scroll-j :mesh :torus
        :at (0 0.424 0) :scale (0.051 0.032 0.051) :color (rgb 0.43 0.24 0.15))

  ;; The forbidden school's palm-sized frame travels strapped on the
  ;; tanuki's opposite flank, attached to the articulated torso rather
  ;; than its world position. The casting close-up shows this same design.
  (part loom-j :parent torso :at (-.375 .17 -.14) :rot (0 -1.57 .16) :when nil)
  (part loom-left :parent loom-j :mesh :box :at (-.18 0 0) :scale (.018 .126 .027) :surface :timber :color (rgb .53 .29 .14) :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-right :parent loom-j :mesh :box :at (.18 0 0) :scale (.018 .126 .027) :surface :timber :color (rgb .53 .29 .14) :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-roller-top :parent loom-j :mesh :cylinder :at (-.19 .112 0) :rot (0 0 -1.5708) :scale (.025 .38 .025) :surface :timber :color (rgb .69 .40 .22) :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-roller-bottom :parent loom-j :mesh :cylinder :at (-.19 -.112 0) :rot (0 0 -1.5708) :scale (.025 .38 .025) :surface :timber :color (rgb .69 .40 .22) :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-warp-a :parent loom-j :mesh :box :at (-.13 0 .021) :scale (.005 .106 .004) :color +parchment+ :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-warp-b :parent loom-j :mesh :box :at (-.065 0 .021) :scale (.005 .106 .004) :color +parchment+ :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-warp-c :parent loom-j :mesh :box :at (0 0 .021) :scale (.005 .106 .004) :color +parchment+ :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-warp-d :parent loom-j :mesh :box :at (.065 0 .021) :scale (.005 .106 .004) :color +parchment+ :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-warp-e :parent loom-j :mesh :box :at (.13 0 .021) :scale (.005 .106 .004) :color +parchment+ :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-cloth :parent loom-j :mesh :box :at (0 -.065 .027) :scale (.166 .047 .009) :surface :cloth :color (rgb .44 .27 .60) :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-shuttle :parent loom-j :mesh :sphere :at (0 .025 .032) :scale (.073 .018 .016) :surface :timber :color (rgb .72 .45 .24) :corruptible 0.0 :emissive .08 :when portable-loom)
  (part loom-strap :parent loom-j :mesh :box :at (0 .087 -.028) :scale (.21 .027 .008) :surface :silk :color (rgb .42 .16 .17) :corruptible 0.0 :emissive .08 :when portable-loom)

  ;; the sake gourd every Shigaraki tanuki carries, swinging at the hip
  (part gourd-j :parent hips :at (0.33 0.10 -0.08) :rot (0 0 (tpose-gourd pose)) :when nil)
  (part gourd-lo :surface :glaze :parent gourd-j :mesh :egg :at (0 -0.13 0) :scale (0.092 0.102 0.092) :color +gourd+ :corruptible 0.3 :when (eq hip-item :gourd))
  (part gourd-up :surface :glaze :parent gourd-j :mesh :egg :at (0 -0.015 0) :scale (0.058 0.066 0.058) :color +gourd+ :corruptible 0.3 :when (eq hip-item :gourd))
  (part cork :surface :timber     :parent gourd-j :mesh :frustum :at (0 0.045 0) :scale (0.030 0.040 0.030) :color (rgb 0.45 0.30 0.20) :corruptible 0.3 :when (eq hip-item :gourd))
  ;; or a paper lantern on a cord, glowing from inside
  (part lantern-cord :surface :silk :parent gourd-j :mesh :capsule-6.5 :at (0.07 -0.025 0) :scale (0.005 0.03 0.005) :color (rgb 0.6 0.1 0.08) :corruptible 0.3 :when (eq hip-item :lantern))
  (part lantern-cap :surface :timber :parent gourd-j :mesh :frustum :at (0.07 -0.055 0) :scale (0.042 0.016 0.042) :color (rgb 0.16 0.1 0.07) :corruptible 0.3 :when (eq hip-item :lantern))
  (part lantern-body :surface :paper :parent gourd-j :mesh :egg :at (0.07 -0.14 0) :scale (0.075 0.095 0.075) :color (rgb 1.0 0.82 0.5) :emissive 0.9 :corruptible 0.2 :when (eq hip-item :lantern))
  (part lantern-flame :parent gourd-j :mesh :sphere :at (0.07 -0.14 0) :scale (0.03 0.04 0.03) :color (rgb 1.0 0.75 0.35) :emissive (+ 2.0 (* 0.4 (sin (* 9.0 time)))) :corruptible 0.0 :material :glow :when (eq hip-item :lantern))
  (part lantern-foot :surface :timber :parent gourd-j :mesh :frustum :at (0.07 -0.23 0) :scale (0.034 0.013 0.034) :color (rgb 0.16 0.1 0.07) :corruptible 0.3 :when (eq hip-item :lantern))

  ;; Earned equipment has a separate functional loadout, worn visibly
  ;; alongside cosmetic hats/scarves and the existing spell scroll.
  (part brush-j :parent torso :at (-.29 .24 -.04) :rot (0.12 -.18 -1.20) :when nil)
  (part gear-brush-shaft :parent brush-j :mesh :cylinder :scale (.029 .46 .029) :surface :timber :color brush-color :when (not (eq gear-brush :starter-brush)))
  (part gear-brush-band :parent brush-j :mesh :cylinder :at (0 .28 0) :scale (.040 .08 .040) :surface :gold :color +gold+ :when (not (eq gear-brush :starter-brush)))
  (part gear-brush-tip :parent brush-j :mesh :drop :at (0 .47 0) :scale (.070 .16 .055) :color brush-color :emissive .48 :when (not (eq gear-brush :starter-brush)))
  (part gear-brush-lens :parent brush-j :mesh :torus :at (0 .40 0) :rot (0 0 .45)
        :scale (.083 .019 .083) :surface :gold :color +gold+ :when (member gear-brush '(:witness-brush :fieldwright-brush :lunar-compass-brush)))
  (part gear-brush-knot :parent brush-j :mesh :torus :at (0 .14 0) :scale (.049 .026 .049)
        :surface :cloth :color brush-color :when (member gear-brush '(:ash-script-brush :ward-scribe-brush)))
  (part gear-charm-cord :parent torso :mesh :capsule-6.5 :at (-.11 -.01 .37) :scale (.012 .085 .012) :color +vermilion+ :when (not (eq gear-charm :no-charm)))
  (part gear-charm-jewel :parent torso :mesh :egg :at (-.11 -.10 .39) :scale (.07 .08 .036) :color charm-color :surface :gold :emissive .32 :when (not (eq gear-charm :no-charm)))
  (part gear-charm-seal :parent torso :mesh :torus :at (-.11 -.10 .43) :rot (1.5708 0 0)
        :scale (.085 .018 .085) :surface :gold :color +gold+
        :when (member gear-charm '(:archive-clasp :refuge-loom-charm :wardkeeper-seal :moonstone-pendant)))
  ;; Short traveling robes are draped along the quadruped's back and follow
  ;; the body joint, not the ground or camera. The old waist pouch is retained.
  (part gear-robe :parent body-j :mesh :npc-cape :at (0 .04 .43) :rot (1.5708 0 0)
        :scale (1.34 1.65 1.0) :surface :cloth :color wrap-color
        :when (member gear-wrap '(:echo-duelist-wrap :duelist-robe :warded-robe :archivist-robe)))
  (part gear-wrap-pouch :parent hips :mesh :egg :at (-.30 .02 -.14) :scale (.12 .13 .17) :surface :cloth :color wrap-color :when (not (eq gear-wrap :no-wrap)))
  (part gear-wrap-fastener :parent hips :mesh :sphere :at (-.40 .05 -.12) :scale (.04 .035 .04) :surface :gold :color +gold+ :when (not (eq gear-wrap :no-wrap)))

  ;; Every facial detail is drawn onto the same warped skull, including blink and talking.
  (part head-shell :surface :tanuki-coat :parent head :mesh (tanuki-face-key blink mouth)
        :color (rgb 1 1 1) :corruptible 0.25 :emissive fl)
  (part ear-l :surface :tanuki-coat :parent head :mesh :tanuki-ear
        :at (0.188 0.199 -0.035) :rot ((- (* 0.7 eb)) 0 (- (+ 0.35 (* 0.5 el))))
        :scale (0.089 0.103 0.085) :color (rgb 1 1 1)
        :corruptible 0.25 :emissive fl :mirror (ear-r (el . er)))

  ;; the magic leaf every tanuki wears: a real leaf shape with a glowing blade over it, and a stem
  (part leaf-j  :parent head :at (0 (+ 0.255 hat-lift (tpose-leaf-lift pose)) -0.02) :rot ((tpose-leaf-tilt pose) (+ 0.5 (tpose-leaf-spin pose)) 0.18) :when nil)
  (part leaf :surface :leaf    :parent leaf-j :mesh :leaf :at (0 0 0.0) :scale ((* 0.21 (tpose-leaf-size pose)) 0.20 (* 0.27 (tpose-leaf-size pose))) :color +leaf-green+ :corruptible 0.0 :emissive 0.2)
  (part leaf-glow :parent leaf-j :mesh :leaf :at (0 0.012 0.0) :scale ((* 0.20 (tpose-leaf-size pose)) 0.20 (* 0.25 (tpose-leaf-size pose))) :color (rgb 0.55 1.0 0.55) :emissive (+ 0.3 (* 2.2 glow)) :corruptible 0.0 :material :glow)
  (part leaf-stem :surface :leaf :parent leaf-j :mesh :capsule-6.5 :at ((* -0.19 (tpose-leaf-size pose)) 0.0 0.0) :rot (0 0 1.5708) :scale (0.011 (* 0.0165 (tpose-leaf-size pose)) 0.011) :color (rgb 0.25 0.55 0.28) :corruptible 0.0)

;; things to wear on the head: a straw hat, a headband with the red sun, a fox mask pushed up at the side
  (part kasa :surface :straw :parent head :mesh :kasa :at (0 0.19 -0.02) :rot (-0.08 0 0) :scale (0.36 0.36 0.36) :color (rgb 1 1 1) :corruptible 0.3 :when (eq hat :kasa))
  (part band :surface :cloth :parent head :mesh :torus :at (0 0.105 0.01) :rot (-0.12 0 0) :scale (0.275 0.15 0.255) :color (rgb 0.96 0.95 0.9) :corruptible 0.3 :when (eq hat :band))
  (part band-sun :surface :vermilion :parent head :mesh :sphere :at (0 0.125 0.262) :scale (0.040 0.040 0.012) :color +vermilion+ :corruptible 0.3 :when (eq hat :band))
  (part band-knot :surface :cloth :parent head :mesh :egg :at (0 0.10 -0.245) :scale (0.04 0.04 0.035) :color (rgb 0.96 0.95 0.9) :corruptible 0.3 :when (eq hat :band))
  (part band-tail-l :surface :cloth :parent head :mesh :capsule-6.5 :at (0.035 0.07 -0.285) :rot ((+ 0.5 (* 0.2 (sin (* 3.0 time)))) 0.0 0.2) :scale (0.012 0.06 0.007) :color (rgb 0.96 0.95 0.9) :corruptible 0.3 :when (eq hat :band) :mirror (band-tail-r))
  (part mask :surface :glaze :parent head :mesh :fox-mask :at (-0.255 0.16 0.07) :rot (0.15 -1.35 0.25) :scale (0.27 0.27 0.27) :color (rgb 1 1 1) :corruptible 0.3 :when (eq hat :mask))

  ;; and round the neck: a scarf with two tails that flutter, or a bell on a cord
  (part collar :surface :cloth :parent head :mesh :scarf :at (0 -0.33 -0.015) :rot (-0.22 0 0) :scale (0.285 0.42 0.255) :color +vermilion+ :corruptible 0.3 :when (eq neck :scarf))
  (part sc-1 :parent head :at (0.16 -0.21 -0.17) :rot (0.0 0.0 0.0) :when nil)
  (part sc-2 :parent sc-1 :at (0.03 0.02 -0.15) :rot ((+ (* .30 (sin (- (* 3.0 time) .8))) (* -.30 pitch)) (+ (* .45 (sin (- (* 2.3 time) .4))) (* -.40 twist)) 0.0) :when nil)
  (part sc-3 :parent sc-2 :at (0.03 0.01 -0.16) :rot ((+ (* .40 (sin (- (* 3.0 time) 1.7))) (* -.40 pitch)) (+ (* .55 (sin (- (* 2.3 time) 1.3))) (* -.50 twist)) 0.0) :when nil)
  (limb scarf-tail-1 :surface :cloth :from sc-1 :to sc-2 :radius 0.046 :radius-end 0.05 :color +vermilion+ :corruptible 0.3 :when (eq neck :scarf))
  (limb scarf-tail-2 :surface :cloth :from sc-2 :to sc-3 :radius 0.05 :radius-end 0.03 :color +vermilion+ :corruptible 0.3 :when (eq neck :scarf))
  (part cord :surface :silk :parent head :mesh :cord :at (0 -0.285 0.0) :rot (-0.25 0 0) :scale (0.27 0.45 0.235) :color (rgb 0.65 0.08 0.07) :corruptible 0.3 :when (eq neck :bell))
  (part bell :surface :gold :parent head :mesh :sphere :at (0 -0.285 0.17) :scale (0.052 0.052 0.052) :color (rgb 1.0 0.8 0.3) :emissive 0.15 :corruptible 0.2 :when (eq neck :bell))
  (part bell-slit :surface :iron :parent head :mesh :capsule-6.5 :at (0 -0.307 0.218) :rot (1.5708 0 0) :scale (0.005 0.016 0.005) :color (rgb 0.1 0.07 0.04) :corruptible 0.2 :when (eq neck :bell))

  ;; A single sculpted tail; the root swings, pitches and curls with the pose.
  (part tj1 :parent hips :at (0 0.10 -0.31)
        :rot ((* 0.82 tp) (+ (* wag (sin tt)) (* 1.0 tc) (tpose-tail-yaw-offset pose)) 0) :when nil)
  (part tail :parent tj1 :surface :tanuki-coat :mesh (tanuki-tail-key tt wag tc)
        :scale (1.0 (+ 1.0 (* 0.15 tc)) (- 1.0 (* 0.18 tc)))
        :color (rgb 1 1 1) :corruptible 0.25 :emissive fl)

  ;; Generated fixed-length articulated limbs. Each ankle target is the same
  ;; point consumed by the IK and the paw silhouette.
  (each (i 4)
    (part leg-hip :at ((v3-x (solved-leg-hip (aref legs i))) (v3-y (solved-leg-hip (aref legs i))) (v3-z (solved-leg-hip (aref legs i)))) :when nil)
    (part leg-knee :at ((v3-x (solved-leg-knee (aref legs i))) (v3-y (solved-leg-knee (aref legs i))) (v3-z (solved-leg-knee (aref legs i)))) :when nil)
    (part leg-ankle :at ((v3-x (solved-leg-ankle (aref legs i))) (v3-y (solved-leg-ankle (aref legs i))) (v3-z (solved-leg-ankle (aref legs i))))
          :rot ((solved-leg-pitch (aref legs i)) (solved-leg-yaw (aref legs i)) (solved-leg-roll (aref legs i))) :when nil)
    (limb thigh :profile :muscle :surface :tanuki-limb :from leg-hip :to leg-knee :radius (if (< i 2) .083 .090) :radius-end (if (< i 2) .068 .072)
          :color (rgb .14 .085 .065) :corruptible .25 :emissive fl)
    (limb shin :profile :muscle :surface :tanuki-limb :from leg-knee :to leg-ankle :radius (if (< i 2) .068 .072) :radius-end .052
          :color (rgb .14 .085 .065) :corruptible .25 :emissive fl)
    (part paw :surface :tanuki-coat :parent leg-ankle :mesh :tanuki-paw :at (0 -.010 .040)
          :rot (1.5708 0 0) :scale (.076 .086 .055) :color (rgb 1 1 1) :corruptible .25 :emissive fl)))

(defun tanuki-model (root time pose outfit &optional feet)
  "Backwards compatible pose-only API; pass contact targets for live gameplay."
  (tanuki-articulated-model root time pose outfit (tanuki-leg-solutions root pose feet)))

;;; LIT: 0 or 1 (smoothly eased by the caller). A stone lantern: a flared foot, a post, a collar, the lamp box,
;;; a four-sided flat-shaded roof and a jewel on top.
(define-model lantern-model (time lit)
  (:surface :stone)
  (part foot   :mesh :frustum :at (0 0 0) :scale (0.62 0.26 0.62) :color (rgb 0.55 0.53 0.62))
  (part post   :mesh :cylinder :at (0 0.25 0) :scale (0.18 1.05 0.18) :color (rgb 0.6 0.58 0.68))
  (part collar :mesh :torus :at (0 0.95 0) :scale (0.20 0.20 0.20) :color (rgb 0.5 0.48 0.58))
  (part cup    :mesh :frustum :at (0 1.26 0) :rot (3.1416 0 0) :scale (0.40 0.14 0.40) :color (rgb 0.5 0.48 0.58))
  (part lamp   :mesh :box :at (0 1.55 0) :scale (0.34 0.34 0.34) :color (rgb 0.35 0.33 0.42) :when (< lit 0.5))
  (part flame  :mesh :drop :at (0 1.42 0) :scale ((+ 0.11 (* 0.09 lit)) (+ 0.12 (* 0.10 lit)) (+ 0.11 (* 0.09 lit))) :color (rgb 1.0 0.72 0.3)
               :emissive (* lit (+ 2.4 (* 0.5 (sin (* time 9.0))))) :corruptible 0.0 :material :glow :when (> lit 0.01))
  (part roof   :mesh :lantern-roof :at (0 1.80 0) :scale (0.78 0.46 0.78) :color (rgb 0.4 0.3 0.4))
  (part jewel  :mesh :drop :at (0 2.22 0) :scale (0.07 0.08 0.07) :color (rgb 0.62 0.55 0.74)))

(define-model stone-model (time)
  (:surface :stone)
  (part rock  :mesh :boulder-b :at (0 0.50 0) :scale (0.85 0.80 0.8) :rot (0 0.4 0) :color (rgb 0.55 0.54 0.66))
  (part moss  :mesh :dome :at (0 0.98 0.1) :scale (0.55 0.26 0.50) :color (rgb 0.4 0.62 0.4))
  (part tuft-a :mesh :tuft :at (0.35 0.97 0.15) :rot (0 0.5 0) :scale (0.30 0.38 0.30) :color (rgb 0.42 0.66 0.38) :sway 0.6)
  (part tuft-b :mesh :tuft :at (-0.30 0.95 -0.10) :rot (0 2.0 0) :scale (0.26 0.32 0.26) :color (rgb 0.46 0.68 0.40) :sway 0.6)
  (part rune  :mesh :sphere :at (0 0.7 0.78) :scale (0.2 0.2 0.04) :color +gold+ :emissive (+ 0.8 (* 0.3 (sin (* time 2.0)))) :corruptible 0.0 :material :glow))

(define-model plinth-model (time)
  (:surface :marble)
  (part slab :mesh :cylinder :at (0 0 0) :scale (1.1 0.12 1.1) :color (rgb 0.78 0.74 0.66) :corruptible 0.5)
  (part ring :mesh :ring :at (0 0.14 0) :scale (1.0 1.0 1.0) :color +gold+ :emissive (+ 0.6 (* 0.3 (sin (* time 2.5)))) :corruptible 0.0 :material :ribbon))

;;; BLOOM: 0 (asleep) .. 1 (open). The stem is two limbs bending toward the flower, the leaves and petals are almonds.
(define-model sprout-model (time bloom)
  (:surface :leaf)
  (:let ((top (+ 0.50 (* 0.9 bloom))) (lean (* 0.07 bloom))))
  (part s0 :at (0 0 0) :when nil)
  (part s1 :at (0 (* 0.5 top) (* 0.4 lean)) :when nil)
  (part s2 :at (0 top lean) :when nil)
  (limb stem-low :profile :muscle  :from s0 :to s1 :radius 0.065 :radius-end 0.052 :color (rgb 0.35 0.6 0.35) :sway 0.1)
  (limb stem-high :profile :muscle :from s1 :to s2 :radius 0.052 :radius-end 0.045 :color (rgb 0.35 0.6 0.35) :sway 0.3)
  (part leaf-a :mesh :leaf :at (0.15 (* 0.30 top) 0) :rot (0 0 0.45) :scale (0.14 0.05 0.10) :color (rgb 0.38 0.66 0.38) :sway 0.3)
  (part leaf-b :mesh :leaf :at (-0.15 (* 0.42 top) 0) :rot (0 3.1416 -0.45) :scale (0.14 0.05 0.10) :color (rgb 0.38 0.66 0.38) :sway 0.3)
  (part bud   :mesh :drop :at (0 (+ top 0.02) lean) :scale ((+ 0.075 (* 0.06 bloom)) (+ 0.075 (* 0.06 bloom)) (+ 0.075 (* 0.06 bloom)))
              :color (rgb 0.5 0.55 0.5) :sway 0.3 :corruptible (- 1.0 bloom))
  (part petal-a :mesh :leaf :at (0.18 (+ top 0.06) lean) :rot (0 3.1416 (* 0.6 bloom)) :scale (0.16 0.05 0.11)
                :color (hex-color #xF2A0C0) :emissive (* 0.8 bloom) :sway 0.3 :corruptible 0.0 :when (> bloom 0.02))
  (part petal-b :mesh :leaf :at (-0.18 (+ top 0.06) lean) :rot (0 0 (* -0.6 bloom)) :scale (0.16 0.05 0.11)
                :color (hex-color #xF2A0C0) :emissive (* 0.8 bloom) :sway 0.3 :corruptible 0.0 :when (> bloom 0.02))
  (part petal-c :mesh :leaf :at (0 (+ top 0.06) (+ lean 0.18)) :rot (0 -1.5708 0) :scale (0.16 0.05 0.11)
                :color (hex-color #xF8C8A0) :emissive (* 0.8 bloom) :sway 0.3 :corruptible 0.0 :when (> bloom 0.02))
  (part petal-d :mesh :leaf :at (0 (+ top 0.06) (- lean 0.18)) :rot (0 1.5708 0) :scale (0.16 0.05 0.11)
                :color (hex-color #xF8C8A0) :emissive (* 0.8 bloom) :sway 0.3 :corruptible 0.0 :when (> bloom 0.02)))

;;; CALM: 0 (restless, dark and jittery) .. 1 (calm, soft gold). A will-o'-the-wisp: a drop of light with a trailing point.
(define-model wisp-model (time calm)
  (:let ((x (* (- 1.0 calm) 0.25 (sin (* time 13.0)))) (y (+ 1.3 (* 0.25 (sin (* time 1.7))) (* (- 1.0 calm) 0.1 (sin (* time 17.0)))))))
  (part core :mesh :drop :at (x (- y 0.12) 0) :scale (0.24 0.24 0.24) :color (v4 (+ 0.45 (* 0.55 calm)) (+ 0.4 (* 0.4 calm)) (+ 0.9 (* -0.5 calm)) 1.0)
             :emissive (+ 1.2 (* 1.5 calm)) :corruptible 0.0 :material :glow)
  (part halo :mesh :sphere :at (x y 0) :scale (0.56 0.56 0.56) :color (v4 (+ 0.4 (* 0.6 calm)) (+ 0.3 (* 0.5 calm)) 0.8 0.5)
             :emissive 0.5 :corruptible 0.0 :material :glow))

(define-model pool-model (time)
  (part outer :mesh :ring :at (0 0.08 0) :scale (4.8 1 4.8) :color (rgb 0.7 0.85 1.0)
              :emissive (+ 0.9 (* 0.4 (sin (* time 1.5)))) :corruptible 0.0 :material :ribbon)
  (part inner :mesh :ring :at (0 0.10 0) :scale (3.3 1 3.3) :rot (0 (* time 0.4) 0) :color (rgb 0.9 0.8 1.0)
              :emissive 1.1 :corruptible 0.0 :material :ribbon)
  (part moon-a :mesh :sphere :at ((* 4.05 (cos (* time 0.7))) 0.5 (* 4.05 (sin (* time 0.7)))) :scale (0.2 0.2 0.2)
               :color (rgb 1.0 0.97 0.85) :emissive 3.0 :corruptible 0.0 :material :glow)
  (part moon-b :mesh :sphere :at ((* 4.05 (cos (+ 3.14 (* time 0.7)))) 0.5 (* 4.05 (sin (+ 3.14 (* time 0.7))))) :scale (0.2 0.2 0.2)
               :color (rgb 1.0 0.97 0.85) :emissive 3.0 :corruptible 0.0 :material :glow))

(defun eased (entity prop since)
  "0 until ENTITY's PROP is set, then easing up to 1 over a second."
  (if (entity-prop entity prop) (smoothstep 0.0 1.0 since) 0.0))

(defparameter +visuals-mod+
  (define-mod visuals (:author "Dev" :version "1.0" :requires (core) :doc "How the base entities look.")
    (add-model :lantern (lambda (e root time since) (lantern-model root time (eased e :lit since))))
    (add-model :stone   (lambda (e root time since) (declare (ignore e since)) (stone-model root time)))
    (add-model :plinth  (lambda (e root time since) (declare (ignore e since)) (plinth-model root time)))
    (add-model :sprout  (lambda (e root time since) (sprout-model root time (eased e :bloom since))))
    (add-model :wisp    (lambda (e root time since) (wisp-model root time (eased e :calm since))))
    (add-model :pool    (lambda (e root time since) (declare (ignore e since)) (pool-model root time)))))
