;;;; illustration.lisp — portable code-painted textures and silhouettes.
;;;; These generators are pure, periodic, seeded, and bake once per material.
(in-package :leaf)

(export-api field-brush-wash field-wood-planks field-roof-shingles
            field-plaster-pigment tex-illustrated geo-profile-roof geo-pavilion-roof)

(defun field-brush-wash (&key (seed 0) (coarse 5) (fine 18))
  "Layer elongated strokes over broad pigment pools. Tileable in both axes."
  (let ((base (field-fbm coarse :octaves 3 :seed seed))
        (stroke (field-fbm fine :octaves 2 :seed (+ seed 41)))
        (grain (field-noise 64 :seed (+ seed 79))))
    (lambda (u v)
      (unit (+ (* .62f0 (funcall base u v))
               (* .30f0 (funcall stroke (* 2f0 u) v))
               (* .08f0 (funcall grain u v)))))))

(defun field-wood-planks (&key (boards 5) (seed 0))
  "Wavering grain, varying warm boards, dark soft joins, not a plain stripe."
  (let ((grain (field-brush-wash :seed seed :coarse 6 :fine 18))
        (warp (field-noise 5 :seed (+ seed 7))))
    (lambda (u v)
      (let* ((x (* boards u)) (board (floor x)) (f (fraction x))
             (join (smoothstep3 .012f0 .069f0 (min f (- 1f0 f))))
             (wave (+ f (* .15f0 (- (funcall warp u v) .5f0))))
             (fiber (+ .5f0 (* .5f0 (sin (* +tau+ 5f0 wave)))))
             (shade (+ .64f0 (* .29f0 (unit-float (hash2 (mod board boards) seed))))))
        (unit (* join shade (+ .64f0 (* .23f0 (funcall grain u v)) (* .13f0 fiber))))))))

(defun field-roof-shingles (&key (columns 5) (rows 8) (seed 0))
  "Rounded, overlapping tile courses. Edges vary per tile but wrap exactly."
  (unless (and (plusp columns) (plusp rows) (evenp rows)) (error "Use positive columns and an even row count."))
  (let ((grain (field-brush-wash :seed (+ seed 13))))
    (lambda (u v)
      (let* ((row (floor (* rows v))) (fy (fraction (* rows v)))
             (x (+ (* columns u) (if (oddp row) .5f0 0f0)))
             (col (floor x)) (fx (fraction x))
             (edge (+ .025f0 (* .16f0 (expt (* 2f0 (- fx .5f0)) 2))))
             (mask (* (smoothstep3 edge (+ edge .045f0) fy)
                      (smoothstep3 .012f0 .07f0 (min fx (- 1f0 fx)))))
             (tone (+ .68f0 (* .28f0 (unit-float (hash2 (+ seed (mod row rows)) (mod col columns)))))))
        (unit (* mask tone (+ .88f0 (* .12f0 (funcall grain u v)))))))))

(defun field-plaster-pigment (&key (seed 0))
  "Broad brush marks with restrained aggregate flecks and limewash clouds."
  (let ((wash (field-brush-wash :seed seed :coarse 4))
        (fleck (field-cells 34 :seed (+ seed 3))))
    (lambda (u v) (unit (+ (* .84f0 (funcall wash u v))
                           (* .16f0 (smoothstep3 .18f0 .44f0 (funcall fleck u v))))))))

(defun tex-illustrated (field &key (shadow (rgb .42 .34 .38)) (middle (rgb .81 .71 .61)) (light (rgb 1f0 .97f0 .86f0)))
  "Three deliberately art-directed pigment stops in a baked map."
  (tex-ramp field (list (list 0f0 shadow) (list .48f0 middle) (list 1f0 light))))

(defun geo-profile-roof (width depth height style &key (key :profile-roof))
  "Closed roof prism with a custom cross-section. Extruded across the
   full depth; the front and rear gables are geometry, never overlapping planes."
  (unless (and (plusp width) (plusp depth) (plusp height)) (error "Positive roof dimensions required."))
  (let* ((profile (ecase style
                    (:gable '((-.5 0) (.5 0) (0 1)))
                    (:gambrel '((-.5 0) (.5 0) (.32 .67) (0 1) (-.32 .67)))
                    (:swept '((-.5 0) (.5 0) (.50 .14) (.37 .13) (.22 .41) (0 1) (-.22 .41) (-.37 .13) (-.50 .14)))
                    (:barrel '((-.5 0) (.5 0) (.47 .39) (.35 .73) (.18 .93) (0 1) (-.18 .93) (-.35 .73) (-.47 .39)))
                    (:shed '((-.5 0) (.5 0) (.5 .35) (-.5 1)))
                    (:monitor '((-.5 0) (.5 0) (.5 .25) (.22 .35) (.22 .82) (0 1) (-.22 .82) (-.22 .35) (-.5 .25)))))
         (shape (mapcar (lambda (p) (list (* width (first p)) (* height (second p)))) profile)))
    (mesh-rekey (geo-extrude shape depth :crease (deg 22f0)) key)))

(defun geo-pavilion-roof (style &key (segments 48) (key :pavilion-roof))
  "Unit radius, unit-height closed curved eave or bell roof. Scale to
   elliptical floor plans; hard eave seams and smoothly connected roof skin."
  (lathe-mesh key
    (ecase style
      (:bell '((0 0) (1 0 :sharp) (1 .08 :sharp) (.92 .19) (.75 .42) (.45 .75) (.20 .92) (0 1)))
      (:lotus '((0 0) (1 0 :sharp) (1 .16) (.91 .09) (.72 .24) (.46 .48) (.25 .76) (0 1)))
      (:cap '((0 0) (1 0 :sharp) (1 .16) (.94 .38) (.81 .61) (.55 .83) (.28 .96) (0 1))))
    :segments segments))
