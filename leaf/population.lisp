;;;; population.lisp — small deterministic building blocks for generated agents.
;;;; Pure data: no random global state, game entities or renderer.
(in-package :leaf)
(export-api seeded-choice seeded-range seeded-traits schedule-phase orthogonal-route)

(defun seeded-range (seed salt low high)
  "Independent random field; adding a new field never changes existing fields."
  (+ (float low 1f0) (* (- (float high 1f0) (float low 1f0)) (unit-float (hash2 seed salt)))))
(defun seeded-choice (seed salt values)
  "Pick a list/vector element with a reproducible seed and independent salt."
  (unless (plusp (length values)) (error "Empty population choice."))
  (elt values (min (1- (length values)) (floor (seeded-range seed salt 0 (length values))))))
(defun seeded-traits (seed specs)
  "SPECS is (key salt min max) per field; return a serializable plist."
  (loop for (key salt low high) in specs append (list key (seeded-range seed salt low high))))
(defun schedule-phase (schedule clock cycle &optional (offset 0f0))
  "Schedule entries (start-fraction activity), sorted ascending, first zero.
   Return active activity and normalized cycle position. Deterministic at any clock."
  (unless (and (consp schedule) (= (caar schedule) 0) (> cycle 0)) (error "Bad schedule."))
  (let ((phase (/ (mod (+ clock offset) cycle) cycle)) (activity (second (first schedule))))
    (dolist (entry schedule) (when (<= (first entry) phase) (setf activity (second entry))))
    (values activity phase)))

(defun nearest-coordinate (x coordinates)
  (reduce (lambda (a b) (if (< (abs (- x a)) (abs (- x b))) a b)) coordinates))
(defun orthogonal-route (start goal lanes crosses)
  "Shortest rectilinear route on a complete orthogonal street graph.
   START and GOAL are (x z). Lanes run along Z, crosses along X. Non-street
   endpoints approach the nearest lane; adjacent duplicates are removed.
   Does not perform obstacle discovery; the game supplies its walkable graph."
  (unless (and lanes crosses (= (length start) 2) (= (length goal) 2))
    (error "Missing route endpoints or street coordinates."))
  (destructuring-bind (sx sz) start
    (destructuring-bind (gx gz) goal
      (let* ((sl (nearest-coordinate sx lanes)) (gl (nearest-coordinate gx lanes))
             (row (reduce (lambda (a b)
                            (if (<= (+ (abs (- a sz)) (abs (- a gz)))
                                    (+ (abs (- b sz)) (abs (- b gz)))) a b)) crosses))
             (points (if (= sl gl)
                         (list (list sl sz) (list gl gz) goal)
                         (list (list sl sz) (list sl row) (list gl row) (list gl gz) goal)))
             (out nil) (last start))
        (dolist (p points (nreverse out))
          (unless (and (< (abs (- (first last) (first p))) 0.03)
                       (< (abs (- (second last) (second p))) 0.03))
            (push p out) (setf last p)))))))
