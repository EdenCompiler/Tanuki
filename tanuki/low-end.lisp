;;;; Low-end rendering policy. Pure frame transforms: simulation, collisions,
;;;; terrain, spell timings and the model DSL itself never see this policy.
(in-package :tanuki)

(defvar *lite-stock-meshes* nil)
(defvar *lite-batch-cache* (make-hash-table :test #'eq :weakness :key))

(defun lite-stock-meshes ()
  "Build only when a low-end profile is first requested. Original sculptures
   remain available and are never mutated; face variants retain eye paint."
  (or *lite-stock-meshes*
      (let ((meshes (leaf::with-baked-mesh-group :low-end
      (let ((table (make-hash-table :test #'eq)))
        (dolist (m (tanuki-head-meshes 58 t))
          (setf (gethash (first (mesh-data-key m)) table) m))
        (flet ((put (key mesh) (setf (gethash key table) mesh)))
          (put :tanuki-body (tanuki-body-mesh 24 :lite-tanuki-body))
          (put :tanuki-ear (tanuki-ear-mesh 20 :lite-tanuki-ear))
          (put :tanuki-paw (tanuki-paw-mesh 17 :lite-tanuki-paw))
          (dolist (m (tanuki-tail-meshes 26 t)) (put (first (mesh-data-key m)) m))
          (put :sculptor-stone-base (sculptor-stone-base :lite-stone-base 1 1))
          (put :sculptor-moon-relief (sculptor-moon-relief :lite-moon-relief 48 20))
          (put :sculptor-vine-panel (sculptor-vine-panel :lite-vine-panel 16 54))
          (put :sculptor-lantern-cap (sculptor-lantern-cap :lite-lantern-cap 24 2))
          (put :sculptor-finial (sculptor-finial :lite-finial 16 3))
          (put :foundry-lotus (foundry-lotus-petals :lite-lotus 4 5))
          (put :foundry-lantern-cage (foundry-lantern-cage :lite-lantern-cage 1))
          (put :sphere (make-sphere-mesh :lite-sphere 12 9))
          (put :egg (make-egg-mesh :lite-egg 12 10))
          (put :drop (make-drop-mesh :lite-drop 10))
          (put :torus (make-torus-mesh :lite-torus .3 20 8))
          (put :dome (make-dome-mesh :lite-dome 8))
          (put :cylinder (make-cylinder-mesh :lite-cylinder 8))
          (maphash (lambda (key levels) (unless (gethash key table) (put key (second levels))))
                   *scenery-lod-meshes*)
          ;; Even near structures can use the same silhouette with fewer
          ;; sculpt vertices. Far tiles are already baked by flora.lisp.
          (dolist (spec '((:boulder-a .62 .46 .55 3) (:boulder-b .78 .34 .6 8) (:boulder-c .5 .6 .5 13)))
            (destructuring-bind (key hx hy hz seed) spec
              (put key (boulder-mesh (list key :lite) hx hy hz seed 12)))))
        table))))
        ;; Old mobile archives still contain the seven baked tail poses.
        ;; Resolve GPU source metadata once without regenerating sculptures.
        (register-tail-skins (loop for mesh being the hash-values of meshes collect mesh) t)
        (setf *lite-stock-meshes* meshes))))

(defun lite-tile-batch-p (b)
  (let ((key (batch-key b)))
    (and (consp key) (or (eq (first key) :tile)
                           (and (consp (first key)) (eq (first (first key)) :tile))))))
(defun lite-mesh (b registry)
  (let* ((key (mesh-data-key (batch-mesh b)))
         (override (registry-meshes registry)))
    (unless (and (keywordp key) (pmap-has override key))
      (and (keywordp key) (gethash key (lite-stock-meshes))))))
(defun lite-batch (b registry)
  "Do not substitute modified meshes. Cache only immutable batch variants;
   the packed transforms and every instance remain identical."
  (if (or (not (eq (batch-material b) :toon)) (pmap-has (registry-meshes registry) (mesh-data-key (batch-mesh b)))) b
      (let* ((mesh (lite-mesh b registry))
             (outline (if (lite-tile-batch-p b) 0.0f0 (batch-outline b))))
        (if (and (null mesh) (= outline (batch-outline b))) b
            (or (gethash b *lite-batch-cache*)
                (setf (gethash b *lite-batch-cache*)
                      (batch-with b :key (list (batch-key b) :lite)
                                  :mesh (or mesh (batch-mesh b)) :outline outline)))))))

(defun lighter-world-frame (frame g)
  (let* ((profile (settings-graphics (game-settings g)))
         (low (eq profile :low-end))
         (pos (player-pos (game-player g)))
         (a (frame-atmosphere frame))
         ;; Keep the fine, collision-authoritative tile around every visible
         ;; creature, not just the player. Otherwise a far NPC can sink into
         ;; a coarse triangle that bridges a valley beneath its feet.
         (actors (when (and (member profile '(:low-end :performance))
                            (some (lambda (b) (and (eq (batch-material b) :terrain) (not (r40-terrain-batch-p b)))) (frame-batches frame)))
                   (loop for e in (world-entity-list (game-world g))
                         when (and (or (entity-prop e :npc) (military-soldier-p e)
                                       (eq (entity-kind e) :border-camp)
                                       (registry-foe (game-registry g) (entity-kind e)))
                                   (< (xz-distance (entity-pos e) pos) (gameplay-draw-distance g e)))
                           collect (entity-pos e)))))
    (if (not (member profile '(:low-end :performance))) frame
        (frame-with frame
          :atmosphere (atmosphere-with a
                          :shadow-extent (min (atmosphere-shadow-extent a) (if low 20.0f0 29.0f0))
                          :fog-density (max (atmosphere-fog-density a) (if low (if (member :leaf-mobile-build *features*) .020f0 .011f0) .0065f0)))
          :batches (mapcar (lambda (b)
                             (cond ((and (eq (batch-material b) :terrain)
                                         (not (r40-terrain-batch-p b))
                                         (> (terrain-tile-dist b pos) (if low 35.0 115.0))
                                         (notany (lambda (actor) (< (terrain-tile-dist b actor) 4.0)) actors))
                                    (coarse-terrain-tile b))
                                   (low (lite-batch b (game-registry g)))
                                   (t b)))
                           (frame-batches frame))
          ;; Only decorative ambient particles are thinned. Damage markers,
          ;; boss telegraphs, spell labels and hit effects stay unfettered.
          :emitters (loop for e in (frame-emitters frame)
                          for decorative = (and (zerop (emitter-duration e)) (member (emitter-kind e) '(:firefly :leaf :rain :snow :petal)))
                          when (or (not decorative) (< (xz-distance pos (emitter-origin e)) (+ (emitter-radius e) (if low 45.0 80.0))))
                          collect (if decorative
                                      (emitter-with e :count (max 1 (ceiling (* (emitter-count e) (if low (if (member :leaf-mobile-build *features*) .15 .27) .65)))))
                                      e))))))

(defun gameplay-draw-distance (g e)
  ;; Keep actual hostiles and major landmarks visible; nearby interactive
  ;; entities never disappear. No object is removed from the world.
  (case (settings-graphics (game-settings g))
    (:low-end
     (if (member :leaf-mobile-build *features*)
         (cond ((entity-foe (game-registry g) e) 80f0)
               ((member (entity-kind e) '(:arena :frontier-house :village-hall :witness)) 100f0)
               (t 42f0))
         (if (or (entity-foe (game-registry g) e) (member (entity-kind e) '(:arena :frontier-house :village-hall :witness))) 120f0 85f0)))
    (:performance 135.0)
    (otherwise 165.0)))

(defvar *terrain-lite-cache* (make-hash-table :test #'eq :weakness :key))
(defun terrain-tile-dist (b pos)
  (let* ((v (mesh-data-vertices (batch-mesh b)))
         (end (- (length v) +vertex-floats+))
         (dx (max 0.0 (- (aref v 0) (v3-x pos)) (- (v3-x pos) (aref v end))))
         (dz (max 0.0 (- (aref v 2) (v3-z pos)) (- (v3-z pos) (aref v (+ end 2))))))
    (sqrt (+ (* dx dx) (* dz dz)))))

(defun coarse-terrain-tile (b &optional (step 4))
  "A coarse interior, exact high-resolution boundary. A fan for each
   coarse cell includes the full source edge when it touches the tile
   boundary, so a fine neighboring tile and this tile cannot crack."
  (or (gethash b *terrain-lite-cache*)
      (let* ((key (batch-key b)) (mesh (batch-mesh b)))
        (if (not (and (listp key) (eq (first key) :terrain-tile) (= (length key) 4))) b
            (destructuring-bind (tag cells x z) key
              (declare (ignore tag))
              (let* ((w (min 32 (- cells x))) (h (min 32 (- cells z))) (stride (1+ w))
                     (source (mesh-data-vertices mesh)))
                (if (or (< w step) (< h step) (not (zerop (mod w step))) (not (zerop (mod h step)))) b
                    (let ((remap (make-hash-table :test #'eql)) (vertices (make-array 0 :element-type 'single-float :adjustable t :fill-pointer 0))
                          (indices (make-array 0 :element-type '(unsigned-byte 32) :adjustable t :fill-pointer 0)))
                      (labels ((vertex (x z)
                                 (let ((old (+ x (* z stride))))
                                   (or (gethash old remap)
                                       (setf (gethash old remap)
                                             (prog1 (/ (length vertices) +vertex-floats+)
                                               (loop for i from (* old +vertex-floats+) below (* (1+ old) +vertex-floats+) do
                                                 (vector-push-extend (aref source i) vertices)))))))
                               (face (c a b)
                                 (vector-push-extend c indices) (vector-push-extend a indices) (vector-push-extend b indices)))
                        (loop for z0 from 0 below h by step do
                          (loop for x0 from 0 below w by step
                                for x1 = (+ x0 step) for z1 = (+ z0 step)
                                do (let ((center (vertex (+ x0 (floor step 2)) (+ z0 (floor step 2))))
                                         (ring (append
                                                 (loop for zz from z0 below z1 by (if (= x0 0) 1 step) collect (vertex x0 zz))
                                                 (loop for xx from x0 below x1 by (if (= z1 h) 1 step) collect (vertex xx z1))
                                                 (loop for zz downfrom z1 above z0 by (if (= x1 w) 1 step) collect (vertex x1 zz))
                                                 (loop for xx downfrom x1 above x0 by (if (= z0 0) 1 step) collect (vertex xx z0)))))
                                     (loop for (a next) on ring do (face center a (or next (first ring))))))))
                      (setf (gethash b *terrain-lite-cache*)
                            (batch-with b :key (list key :lite-terrain)
                              :mesh (make-mesh-data :key (list key :lite-terrain)
                                                    :vertices (coerce vertices '(simple-array single-float (*)))
                                                    :indices (coerce indices '(simple-array (unsigned-byte 32) (*)))))))))))))

)
