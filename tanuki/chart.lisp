;;;; chart.lisp — the map of the world, as pure functions.
;;;;
;;;; The world is cut into a grid of CHART CELLS. Three things hang off it:
;;;;   * the TILES: one number per cell, a class (water, shore, grass, hill, high) plus 5 times the biome
;;;;     (meadow, sand, marsh, frost), computed once from the terrain;
;;;;   * the FOG: which cells the tanuki has charted, a single integer used as a bit-set and kept in a
;;;;     world flag, so it is saved, rewound and compared like any other fact;
;;;;   * the WAYSTONES: the places the tanuki may travel to (the stone circle and every restored shrine).
;;;; The mini-map in the HUD and the map in the journal are just drawings of these.

(in-package :tanuki)

(defparameter +start-point+ '(0.0 8.0) "Where the tanuki wakes: the stone circle at the heart of the Hollow.")

(defparameter +chart-cells+ 80 "The world is a grid of this many cells on a side (twelve paces each).")
(defparameter +chart-reveal+ 2 "How many cells around the tanuki are charted as it walks.")
(defparameter +chart-reach+ 445.0 "Past this distance from the circle the mountains rise: those cells do not count as 'charted'.")

;;; --- Cells ---------------------------------------------------------------------------------------------------------

(defun chart-cell-size (&optional (size *terrain-size*)) (/ size +chart-cells+))

(defun chart-cell (x z &optional (size *terrain-size*))
  "(values column row) of the cell holding (X, Z), clamped to the grid."
  (let ((cs (chart-cell-size size)) (top (1- +chart-cells+)))
    (values (max 0 (min top (floor (+ x (/ size 2)) cs)))
            (max 0 (min top (floor (+ z (/ size 2)) cs))))))

(defun chart-index (col row) (+ (* row +chart-cells+) col))

(defun chart-center (col row &optional (size *terrain-size*))
  "(values x z) of the middle of a cell."
  (let ((cs (chart-cell-size size)))
    (values (- (* (+ col 0.5) cs) (/ size 2)) (- (* (+ row 0.5) cs) (/ size 2)))))

;;; --- Tiles ---------------------------------------------------------------------------------------------------------

(defun tile-class (height)
  "0 water, 1 shore, 2 grass, 3 hill, 4 high ground."
  (cond ((< height *water-level*) 0) ((< height 0.4) 1) ((< height 4.0) 2) ((< height 8.0) 3) (t 4)))

(defun ground-biome (u v)
  "0 meadow, 1 sand, 2 marsh, 3 frost: the corner of the ground palette that (U, V) is nearest."
  (+ (if (>= u 0.5) 1 0) (if (>= v 0.5) 2 0)))

(defun build-chart (terrain)
  "PURE: a simple-vector of tiles (class + 5 * biome), one per cell, row after row."
  (let ((regions (terrain-regions terrain)))
    (coerce (loop for row below +chart-cells+
                  append (loop for col below +chart-cells+
                               collect (multiple-value-bind (x z) (chart-center col row (terrain-size terrain))
                                         (multiple-value-bind (u v) (ground-at regions x z)
                                           (+ (tile-class (terrain-height terrain x z)) (* 5 (ground-biome u v)))))))
            'simple-vector)))

(defun tile-color (tile)
  "The colour of a map tile: its class's colour, washed toward the biome's."
  (multiple-value-bind (biome class) (floor tile 5)
    (let ((base (ecase class
                  (0 (v4 0.14 0.26 0.44 1.0)) (1 (v4 0.60 0.56 0.38 1.0)) (2 (v4 0.24 0.44 0.28 1.0))
                  (3 (v4 0.34 0.48 0.30 1.0)) (4 (v4 0.46 0.42 0.38 1.0))))
          (wash (case biome (1 (v4 0.86 0.72 0.42 1.0)) (2 (v4 0.14 0.36 0.32 1.0)) (3 (v4 0.88 0.93 0.99 1.0)))))
      (if (or (null wash) (and (zerop class) (/= biome 3)))
          base
          (v4 (lerpf (v4-x base) (v4-x wash) 0.7) (lerpf (v4-y base) (v4-y wash) 0.7) (lerpf (v4-z base) (v4-z wash) 0.7) 1.0)))))

;;; --- Fog -----------------------------------------------------------------------------------------------------------

(defun disc-indices (col row radius)
  "Chart indices of the cells within RADIUS cells of (COL, ROW), kept inside the grid."
  (loop for r from (max 0 (- row radius)) to (min (1- +chart-cells+) (+ row radius))
        append (loop for c from (max 0 (- col radius)) to (min (1- +chart-cells+) (+ col radius))
                     when (<= (+ (expt (- c col) 2) (expt (- r row) 2)) (* radius radius)) collect (chart-index c r))))

(defun mask-of (indices) (fold (lambda (mask i) (logior mask (ash 1 i))) 0 indices))

(defun reveal-around (world x z)
  "PURE: the cells near (X, Z) become charted. The last cell is a flag too, so standing still costs nothing."
  (multiple-value-bind (col row) (chart-cell x z)
    (let ((cell (chart-index col row)))
      (if (eql cell (world-flag world :fog-cell))
          world
          (world-set-flag (world-set-flag world :fog-cell cell)
                          :fog (logior (world-flag world :fog 0) (mask-of (disc-indices col row +chart-reveal+))))))))

(defun charted-p (world col row) (logbitp (chart-index col row) (world-flag world :fog 0)))

(defparameter +reach-mask+
  (mask-of (loop for row below +chart-cells+
                 append (loop for col below +chart-cells+
                              when (multiple-value-bind (x z) (chart-center col row) (< (sqrt (+ (* x x) (* z z))) +chart-reach+))
                                collect (chart-index col row))))
  "The cells that count towards how much of the valley is charted.")

(defun charted-fraction (world)
  "0..1: the share of the valley floor the tanuki has seen."
  (/ (float (logcount (logand (world-flag world :fog 0) +reach-mask+)) 1.0) (logcount +reach-mask+)))

;;; --- Waystones and pins ----------------------------------------------------------------------------------------

(defun waystones (registry solved &optional world)
  "(id title x z) for every restored shrine or visited frontier village."
  (append (list (list :circle "The Stone Circle" (first +start-point+) (second +start-point+)))
          (loop for s in (registry-all-shrines registry) when (member (shrine-id s) solved)
                collect (list (shrine-id s) (shrine-title s) (v3-x (shrine-pos s)) (v3-z (shrine-pos s))))
          (when world (loop for (id name x z theme) in +frontier-villages+
                            when (or (world-flag world (list :settlement id)) (demo-waystone-p world id)) collect (list id name x z)))))

(defun chart-pins (registry world solved)
  "(kind x z) marks for the map: :circle, :shrine / :shrine-done, :ring / :ring-done and :folk. Unrestored shrines
and ink rings appear once their cell has been charted."
  (flet ((seen (x z) (multiple-value-bind (c r) (chart-cell x z) (charted-p world c r))))
    (append (list (list :circle (first +start-point+) (second +start-point+)))
            (travel-pins world)
            (loop for (id name x z) in +ocean-harbours+ collect (list :village x z))
            (loop for (id name x z y) in +world-caves+ when (seen x z) collect (list :shrine x z))
            (loop for s in (registry-all-shrines registry)
                  for x = (v3-x (shrine-pos s)) for z = (v3-z (shrine-pos s))
                  when (or (member (shrine-id s) solved) (seen x z))
                    collect (list (if (member (shrine-id s) solved) :shrine-done :shrine) x z))
            (loop for e in (registry-encounters registry)
                  for x = (v3-x (encounter-pos e)) for z = (v3-z (encounter-pos e))
                  when (and (seen x z) (or (not (demo-arena-id-p (encounter-id e))) (demo-p world)))
                    collect (list (if (world-flag world (list :cleared (encounter-id e))) :ring-done :ring) x z))
            (loop for (id name x z theme) in +frontier-villages+
                  collect (list (if (world-flag world (list :settlement id)) :village :village-new) x z))
            (loop for n in (registry-npcs registry)
                  for x = (v3-x (npc-pos n)) for z = (v3-z (npc-pos n))
                  when (seen x z) collect (list :folk x z)))))
