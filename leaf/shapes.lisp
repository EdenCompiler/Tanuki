;;;; shapes.lisp — LAYER 3: the catalogue of unit shapes.
;;;;
;;;; Models name their meshes with a keyword (`:mesh :egg`); the game hands the renderer a catalogue, a
;;;; pmap from keyword to MESH-DATA, built once at start-up. mesh.lisp makes the plain solids; sculpt.lisp
;;;; makes anything else. This file spends that toolkit on the shapes creatures are actually made from.
;;;;
;;;; Every shape is built to a UNIT SIZE so a part's :scale is its size in the world:
;;;;
;;;;   :sphere :cone :cylinder :box :disc :ring :quad       the solids from mesh.lisp
;;;;   :egg        radius ~1, height 2, plump at the bottom, round at the top (muzzles, paws, bodies, seeds)
;;;;   :drop       a ball at the bottom running up to a point at y = 2 (flames, tear drops, spirit lights)
;;;;   :dome       the top half of a sphere on a flat base (caps, hills, shields)
;;;;   :frustum    a cone with its tip cut off: radius 1 at y = 0, 0.5 at y = 1 (bases, cups, cork)
;;;;   :pyramid    four-sided, half-extent 1 at y = 0, point at y = 1, flat-shaded
;;;;   :torus      a ring with a round section: radius 1, tube radius 0.3, lying flat
;;;;   :horn :claw tapering curved tubes, 1 high, bending toward +Z (horns, claws, thorns)
;;;;   :ear        a rounded triangle, plump, facing +Z (ears, fins, shields)
;;;;   :leaf       an almond lying flat, pointing along X: x -1..1, z -0.46..0.46, y -0.1..0.1
;;;;   :blade      a pointed blade standing in the XY plane, y 0..1 (grass, feathers, swords)
;;;;   :bean       a curved sausage, 2.8 long, bending toward +Z (tails, slugs, bananas)
;;;;   :rock       a lumpy boulder, radius about 1 (rocks, round tree crowns, ore)
;;;;   :tuft       a clump of three bent grass blades, 0.9 high and 0.8 across (grass, reeds)
;;;;   :capsule-*  radius 1 at the bottom, a round cap at each end, y from 0 to the number in the name
;;;;   :bone-*     the same, narrowing to 0.62 at the top: a tapering limb
;;;;   :spike-*    the same, narrowing to 0.30 at the top: a thorn, a tusk, a tail tip
;;;;
;;;; The capsules come in a few lengths because a capsule scaled to be longer would stretch its round ends too.
;;;; LIMB-MESH-KEY picks the length that fits and the model DSL's `limb` form does the rest (see model.lisp).

(in-package :leaf)

(export-api make-capsule-mesh make-egg-mesh make-drop-mesh make-dome-mesh make-frustum-mesh make-pyramid-mesh
            make-torus-mesh make-horn-mesh make-ear-mesh make-leaf-mesh make-blade-mesh make-bean-mesh make-rock-mesh make-tuft-mesh
            limb-mesh-key limb-family-for make-muscle-mesh +limb-aspects+ +limb-families+ unit-mesh-catalogue)

;;; --- Profiles for the lathe -------------------------------------------------------------------------------

(defun arc-profile (cx cy radius from to steps)
  "Lathe profile entries (r y nr ny) along a circular arc of RADIUS around (CX CY), from angle FROM to angle TO (radians,
0 = straight out, pi/2 = straight up), with the exact sphere normals."
  (loop for i from 0 to steps
        collect (let ((a (lerpf from to (/ (float i 1f0) steps))))
                  (list (+ cx (* radius (cos a))) (+ cy (* radius (sin a))) (cos a) (sin a)))))

;;; --- Capsules: the limb meshes ----------------------------------------------------------------------------

(defun make-capsule-mesh (key aspect &key (end-radius 1f0) (segments 20))
  "A capsule along +Y from y = 0 to y = ASPECT, radius 1 at the bottom and END-RADIUS at the top, both ends round and
the sides tangent to both (so a narrowing capsule is the skin around two balls, like a bone). ASPECT must be at least
1 + END-RADIUS."
  (let* ((d (- aspect end-radius 1f0)) (phi (asin (/ (- 1f0 end-radius) (max d 1f-3)))))
    (lathe-mesh key (append (arc-profile 0f0 1f0 1f0 (- (/ +pi+ 2)) phi 6)
                            (arc-profile 0f0 (- aspect end-radius) end-radius phi (/ +pi+ 2) 6))
                :segments segments)))

(defun make-muscle-mesh (key aspect &key (end-radius 1f0) (segments 20))
  "Anatomical shaft: joint caps are unchanged, but shoulder/calf forms swell
   smoothly towards the proximal third then narrow to tendons at the ends."
  (let* ((d (- aspect end-radius 1f0))
         (phi (asin (/ (- 1f0 end-radius) (max d 1f-3))))
         (low (arc-profile 0f0 1f0 1f0 (- (/ +pi+ 2)) phi 6))
         (high (arc-profile 0f0 (- aspect end-radius) end-radius phi (/ +pi+ 2) 6))
         (base (lathe-mesh :muscle-base
                     (append low
                       (loop for i from 1 below 12 for u = (/ i 12f0)
                             collect (list (lerpf (first (car (last low))) (first (first high)) u)
                                           (lerpf (second (car (last low))) (second (first high)) u)))
                       high) :segments segments))
         (mesh (mesh-deform base
                  (lambda (x y z)
                    (let* ((u (clampf (/ (- y 1f0) (max d .01f0)) 0f0 1f0))
                           (envelope (* (sin (* +pi+ u)) (sin (* +pi+ u))))
                           (width (+ 1f0 (* envelope (- .24f0 (* .19f0 u)))))
                           (depth (+ 1f0 (* envelope (- .13f0 (* .08f0 u))))))
                      (values (* x width) y (* z depth)))) :key key)))
    mesh))
(defparameter +limb-aspects+ '(2.3 2.7 3.2 3.8 4.5 5.4 6.5 7.8 9.4 11.3 13.6 16.4)
  "The lengths (in base radii) that capsule meshes are made in. Neighbours are about 18% apart, so stretching one to fit
costs a few percent in the roundness of its ends.")

(defparameter +limb-families+ '((:capsule . 1.0) (:bone . 0.62) (:spike . 0.30))
  "The limb meshes: each family is a capsule whose far end is that fraction of the near end's radius.")

(defun limb-key-vector (family)
  (map 'vector (lambda (a) (intern (format nil "~A-~,1F" (symbol-name family) a) :keyword)) +limb-aspects+))

(define-load-time-global +limb-keys+ (mapcar (lambda (f) (cons (car f) (limb-key-vector (car f)))) +limb-families+))

(defparameter +muscle-limb-keys+
  (mapcar (lambda (f) (cons (car f) (map 'vector (lambda (a)
       (intern (format nil "MUSCLE-~A-~,1F" (symbol-name (car f)) a) :keyword)) +limb-aspects+))) +limb-families+))

(defun limb-family-for (ratio)
  "PURE. The family (a keyword) whose end ratio is nearest to RATIO, the thin end's radius over the thick end's (0..1)."
  (car (reduce (lambda (best f) (if (< (abs (log (/ ratio (cdr f)))) (abs (log (/ ratio (cdr best))))) f best))
               +limb-families+)))

(defun limb-mesh-key (family aspect &optional (profile :round))
  "PURE. For FAMILY (:capsule :bone :spike) and a wanted length-to-radius ratio ASPECT: (values catalogue-key mesh-aspect),
the mesh whose own aspect is nearest."
  (let ((best (position (reduce (lambda (best a) (if (< (abs (log (/ aspect a))) (abs (log (/ aspect best)))) a best))
                                +limb-aspects+)
                        +limb-aspects+)))
    (values (if (eq profile :muscle) (aref (cdr (assoc family +muscle-limb-keys+)) best)
                (aref (cdr (assoc family +limb-keys+)) best)) (nth best +limb-aspects+))))

;;; --- Lathe shapes -----------------------------------------------------------------------------------------

(defun make-egg-mesh (&optional (key :egg) (segments 22) (rings 18))
  "Height 2 (y -1..1), plumper below the middle than above."
  (lathe-mesh key (loop for k from 0 to rings
                        collect (let* ((a (* +pi+ (/ (float k 1f0) rings))) (y (- (cos a))))
                                  (list (* (sin a) (- 1f0 (* 0.17f0 y))) y)))
              :segments segments))

(defun make-drop-mesh (&optional (key :drop) (segments 18))
  "A ball of radius 1 around the origin with a point rising to y = 2."
  (lathe-mesh key (append (arc-profile 0f0 0f0 1f0 (- (/ +pi+ 2)) 0f0 8)
                          (loop for k from 1 to 12
                                collect (let ((y (* 2f0 (/ (float k 1f0) 12))))
                                          (list (if (= k 12) 0f0 (expt (cos (* +pi+ 0.25f0 y)) 1.6f0)) y))))
              :segments segments))

(defun make-dome-mesh (&optional (key :dome) (segments 22))
  "The upper half of the unit sphere, with a flat base facing down."
  (lathe-mesh key (append '((0 0 0 -1) (1 0 0 -1)) (arc-profile 0f0 0f0 1f0 0f0 (/ +pi+ 2) 8)) :segments segments))

(defun make-frustum-mesh (&optional (key :frustum) (segments 18))
  "Radius 1 at y = 0, radius 0.5 at y = 1, closed at both ends."
  (let ((nr 0.894f0) (ny 0.447f0))                 ; the side leans in by 0.5 over 1: normal (1, 0.5) normalised
    (lathe-mesh key `((0 0 0 -1) (1 0 0 -1) (1 0 ,nr ,ny) (0.5 1 ,nr ,ny) (0.5 1 0 1) (0 1 0 1)) :segments segments)))

(defun make-pyramid-mesh (&optional (key :pyramid))
  (mesh-transform (mesh-flat-normals (lathe-mesh key '((0 0) (1.4142135 0 :sharp) (0 1)) :segments 4))
                  (mat4-rotation-y (/ +pi+ 4)) :key key))

;;; --- Torus ----------------------------------------------------------------------------------------------

(defun make-torus-mesh (&optional (key :torus) (tube 0.3f0) (segments 36) (sides 14))
  "Major radius 1 around the Y axis, round section of radius TUBE."
  (parametric-mesh key
                   (lambda (u v) (let ((a (* +tau+ u)) (b (* +tau+ v)))
                                   (values (* (+ 1f0 (* tube (cos b))) (cos a)) (* tube (sin b)) (* (+ 1f0 (* tube (cos b))) (sin a)))))
                   segments sides))

;;; --- Tubes: horns, claws ------------------------------------------------------------------------------------

(defun make-horn-mesh (&optional (key :horn) (height 1f0) (bend 0.34f0) (base 0.17f0))
  "A tapering tube rising along +Y to a point, curving toward +Z by BEND over its height. BASE is its radius at the root."
  (tube-mesh key (lambda (u) (values 0f0 (* height u) (* bend u u)))
             (lambda (u) (* base (expt (max 0f0 (- 1f0 u)) 0.8f0)))
             :segments 12 :steps 14))

;;; --- Pillows: flat outlines made plump ----------------------------------------------------------------------

(defun make-ear-mesh (&optional (key :ear))
  "A rounded triangle in the XY plane (x -1..1, y -0.9..1.1) bulging 0.5 to the front (+Z) and the back."
  (pillow-mesh key '((-1 -0.9) (1 -0.9) (0.62 0.25) (0 1.1) (-0.62 0.25)) :thickness 0.5f0 :centre '(0 -0.1)))

(defun make-leaf-mesh (&optional (key :leaf))
  "An almond lying flat: it points along X (-1..1), is 0.92 wide in Z and 0.2 thick in Y."
  (mesh-transform (pillow-mesh key '((-1 0) (-0.45 -0.42) (0.35 -0.4) (1 0) (0.35 0.4) (-0.45 0.42)) :thickness 0.1f0 :centre '(0 0))
                  (mat4-rotation-x (- (/ +pi+ 2))) :key key))

(defun make-blade-mesh (&optional (key :blade) (segments 20) (rings 6))
  "A pointed blade in the XY plane, y 0..1, 1 wide at the foot, bulging 0.07 to either side. SEGMENTS and RINGS set how
finely it is cut (a grass tuft uses a coarse one)."
  (pillow-mesh key '((-0.5 0) (0.5 0) (0.4 0.55) (0 1) (-0.4 0.55)) :thickness 0.07f0 :centre '(0 0.4) :segments segments :rings rings))

(defun make-tuft-mesh (&optional (key :tuft))
  "Three coarse blades turned 0, 120 and 240 degrees around the Y axis, each a different height and each bent over
toward its own side by BEND-DEFORMER: a clump of grass that reads the same from every side."
  (merge-meshes key (loop for (yaw height lean) in '((0.0 1.0 0.55) (2.1 0.72 0.8) (4.2 0.86 0.35))
                          collect (mesh-transform (mesh-deform (make-blade-mesh :tuft-blade 8 3) (bend-deformer lean 1f0) :key :tuft-bent)
                                                  (mat4-mul (mat4-rotation-y yaw) (mat4-scaling (v3 0.8 height 1.4)))
                                                  :key :tuft-part))))

;;; --- A deformed sphere ----------------------------------------------------------------------------------------

(defun make-bean-mesh (&optional (key :bean))
  "A sausage 2.8 long and 1.4 across, bent into a gentle curve toward +Z: the sphere, stretched, then run through BEND-DEFORMER."
  (mesh-deform (mesh-transform (make-sphere-mesh :bean-source 22 16) (mat4-scaling (v3 0.7 1.4 0.7)))
               (bend-deformer 1.1f0 2.8f0) :key key))

;;; --- A lumpy sphere --------------------------------------------------------------------------------------------

(defun make-rock-mesh (&optional (key :rock))
  "A boulder of radius about 1: the sphere pushed in and out along its normals by a smooth wobble (MESH-DISPLACE)."
  (mesh-displace (make-sphere-mesh :rock-source 26 18)
                 (lambda (x y z) (+ (* 0.6 (sin (+ (* 3.3 x) (* 1.7 y) 0.4))) (* 0.4 (sin (+ (* 4.1 z) (* 2.3 x) (* 1.3 y) 1.0)))))
                 0.16f0 :key key))

;;; --- The catalogue --------------------------------------------------------------------------------------------

(defun unit-mesh-catalogue ()
  "A pmap from keyword to every standard mesh: the solids, the shapes above, and the two families of limbs."
  (pmap-from-alist
   (mapcar (lambda (m) (cons (mesh-data-key m) m))
           (with-baked-mesh-group :unit-meshes
             (append (list (make-sphere-mesh) (make-cone-mesh) (make-cylinder-mesh) (make-box-mesh)
                         (make-disc-mesh) (make-ring-mesh) (make-quad-mesh)
                         (make-egg-mesh) (make-drop-mesh) (make-dome-mesh) (make-frustum-mesh) (make-pyramid-mesh)
                         (make-torus-mesh) (make-horn-mesh) (make-horn-mesh :claw 1f0 0.55f0 0.22f0)
                         (make-ear-mesh) (make-leaf-mesh) (make-blade-mesh) (make-bean-mesh) (make-rock-mesh) (make-tuft-mesh))
                   (loop for (family . ratio) in +limb-families+
                         append (loop for aspect in +limb-aspects+ for key across (cdr (assoc family +limb-keys+))
                                      append (list (make-capsule-mesh key aspect :end-radius ratio)
                                                   (make-muscle-mesh (limb-mesh-key family aspect :muscle) aspect :end-radius ratio)))))))))
