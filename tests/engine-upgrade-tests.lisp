(in-package :leaf-tests)
(deftest continuous-sweep-does-not-tunnel-and-slides
  (let ((c (pack-circles '((0 0 1)))))
    (multiple-value-bind (x z hit) (sweep-disc-slide -5f0 0f0 11f0 0f0 .5f0 c)
      (check hit) (check (< x -1.49)) (check-approx 0 z))
    (multiple-value-bind (x z hit) (sweep-disc-slide -3f0 -1f0 6f0 2f0 .5f0 c)
      (check hit) (check (>= (+ (* x x) (* z z)) 2.24)))
    (multiple-value-bind (x z) (resolve-circles 0f0 0f0 .5f0 c)
      (check-approx 1.5 (sqrt (+ (* x x) (* z z)))))))

(deftest slab-rays-parallel-and-inside
  (let ((lo (v3 -1 -1 -1)) (hi (v3 1 1 1)))
    (multiple-value-bind (a b) (ray-aabb-hit (v3 -5 0 0) (v3 1 0 0) lo hi)
      (check-approx 4 a) (check-approx 6 b))
    (check (null (ray-aabb-hit (v3 -5 2 0) (v3 1 0 0) lo hi)))
    (check-approx 0 (ray-aabb-hit (v3 0 0 0) (v3 0 1 0) lo hi))))

(deftest arc-length-equalizes-uneven-procedural-path
  (multiple-value-bind (path length) (arc-length-sampler (lambda (u) (values (* u u 10) 0f0 0f0)) :samples 256)
    (check-approx 10 length .01)
    (check-approx 5 (funcall path .5f0) .01)
    (check-approx 10 (funcall path 1f0) .001))
  (let ((mesh (geo-flex-sweep (lambda (u) (values 0f0 (* u u 4) 0f0))
                             (lambda (u a) (declare (ignore u)) (values (* .15 (cos a)) (* .15 (sin a))))
                             :steps 16 :segments 8 :arc-length t)))
    (check (null (mesh-problems mesh)))))

(deftest animation-channel-real-endpoints-rotation-and-loop
  (let ((track (make-motion-track '((0 0) (1 10) (2 0)) :looping t)))
    (check-approx 5 (sample-motion-track track .5))
    (check-approx 5 (sample-motion-track track 2.5)))
  (let ((track (make-motion-track (list (list 0 (v3 0 0 0)) (list 2 (v3 4 2 0))) :kind :vector)))
    (check-approx 2 (v3-x (sample-motion-track track 1)))
    (check-approx 4 (v3-x (sample-motion-track track 10))))
  (let* ((q (quat-axis-angle (v3 0 1 0) 1.0))
         (track (make-motion-track (list (list 0 (quat-identity)) (list 1 q)) :kind :rotation)))
    (check-approx 1.0 (quat-dot q (sample-motion-track track 1)))))

(deftest clock-rejects-backward-wall-time
  (let ((c (make-clock)))
    (multiple-value-bind (next steps) (clock-advance c -1d0)
      (check= 0 steps) (check-approx 0 (clock-accumulator next)))))

(deftest mod-cycles-and-vector-symbol-violations-are-detected
  (let ((cycle (list :a))) (setf (cdr cycle) cycle)
    (check-error (mod-form-violations cycle (list (find-package :leaf-tests)))))
  (check (member 'cl:delete-file (mod-form-violations (vector 'cl:delete-file) (list (find-package :leaf-tests)))))
  (check-error (sort-by-dependencies '((:x) (:x)) #'first #'rest)))

(deftest glsl-include-cycle-is-diagnostic
  (let ((a (gensym)) (b (gensym)))
    (setf (get a 'leaf::glsl-chunk) (list (list 'leaf::include b))
          (get b 'leaf::glsl-chunk) (list (list 'leaf::include a)))
    (check-error (glsl-program-source (list (list 'leaf::include a))))))

(deftest generated-field-antialias-filter-softens-boundary
  (let ((f (field-antialias (lambda (u v) (declare (ignore v)) (if (< u .5) 0f0 1f0)) .02f0)))
    (check-approx .5 (funcall f .5f0 .5f0))
    (check-approx 0 (funcall f .2f0 .5f0))))

(deftest precise-annular-gears-and-fluted-architecture
  (let* ((gear (geo-toothed-wheel :teeth 20 :radius 1.4 :bore .30 :thickness .24))
         (column (geo-fluted-column :radius .5 :height 2.5 :flutes 8 :segments 64))
         (masonry (geo-masonry-panel :width 2.0 :height 1.0 :brick-width .43 :brick-height .23)))
    (dolist (m (list gear column masonry))
      (check (null (mesh-problems m)))
      (check (> (mesh-triangle-count m) 200)))
    (check (getf (mesh-topology gear) :watertight))
    (check (getf (mesh-topology column) :watertight))
    ;; No vertex can enter the genuine hole in the gear.
    (check (loop for i below (mesh-vertex-count gear) for p = (vertex-position gear i)
                 always (>= (sqrt (+ (expt (v3-x p) 2) (expt (v3-y p) 2))) .299)))
    (check (< (v3-y (mesh-bounds masonry)) 0))))

(deftest anatomy-lofts-and-scaled-limbs-are-valid
  (let* ((mesh (geo-anatomy-loft '((-1 .07 .1 0 0) (-.4 .6 .4 0 0)
                                     (.4 .9 .6 0 .1) (1 .08 .1 0 .1))))
         (root (mat4-mul (mat4-translation (v3 3 2 5)) (mat4-scaling (v3 2 .5 1.5))))
         (a (v3 0 0 0)) (b (v3 0 .5 0)) (catalogue (unit-mesh-catalogue)))
    (check (null (mesh-problems mesh)))
    (check (getf (mesh-topology mesh) :watertight))
    (multiple-value-bind (matrix key)
        (rig-limb-placement root (mat4-inverse root) (mat4-transform-point root a)
                           (mat4-transform-point root b) .1 .1)
      (check (pmap-has catalogue key))
      (check (search "MUSCLE" (symbol-name key)))
      (check (< (v3-len (v3- (mat4-transform-point matrix (v3 0 1 0))
                             (mat4-transform-point root a))) .001)))))
