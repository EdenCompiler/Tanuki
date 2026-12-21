(in-package :leaf-tests)

(deftest spatial-grid-closed-negative-overlaps-layers-and-spill
  (let* ((grid (make-spatial-grid
                (list (make-spatial-entry :min-x -9 :min-z -9 :max-x -1 :max-z -1 :payload :negative :layer 1)
                      (make-spatial-entry :min-x -3 :min-z -3 :max-x 9 :max-z 9 :payload :overlap :layer 2)
                      (make-spatial-entry :min-x -10000 :min-z -10000 :max-x 10000 :max-z 10000 :payload :large :layer 1)
                      (make-spatial-entry :min-x 50 :min-z 50 :max-x 51 :max-z 51 :payload :far :layer 4)) :cell-size 4)))
    (check= 4 (spatial-grid-count grid))
    (check (equal '(:negative :overlap :large) (spatial-grid-query grid -4 -4 -1 -1)))
    (check (equal '(:negative :large) (spatial-grid-query grid -4 -4 -1 -1 :mask 1)))
    (check (equal '(:overlap) (spatial-grid-query grid 9 9 9 9 :mask 2)))
    (check (equal '(:negative :overlap :large :far) (spatial-grid-query grid -20000 -20000 20000 20000)))
    (check-error (spatial-grid-query grid 5 0 -5 0))
    (check-error (make-spatial-grid (list (make-spatial-entry :min-x 1 :min-z 0 :max-x 0 :max-z 0))))))

(deftest spatial-index-reduces-candidates-and-keeps-order
  (let* ((entries (loop for z below 100 append
                         (loop for x below 100 for id = (+ x (* 100 z))
                               collect (make-spatial-entry :min-x (* 5 x) :min-z (* 5 z)
                                     :max-x (+ (* 5 x) 1) :max-z (+ (* 5 z) 1) :payload id))))
         (grid (make-spatial-grid entries :cell-size 8)))
    (multiple-value-bind (actual tested) (spatial-grid-query grid 249 249 261 261)
      (let ((brute (loop for e in entries when (and (<= (spatial-entry-min-x e) 261)
                                                    (>= (spatial-entry-max-x e) 249)
                                                    (<= (spatial-entry-min-z e) 261)
                                                    (>= (spatial-entry-max-z e) 249))
                         collect (spatial-entry-payload e))))
        (check (equal actual brute))
        (check (< tested 100))
        (check (<= (length actual) tested))))))

(defun brute-resolve-circles (x z radius packed)
  (loop for i from 0 below (length packed) by 3
        do (let* ((dx (- x (aref packed i))) (dz (- z (aref packed (+ i 1))))
                  (r (+ radius (aref packed (+ i 2)))) (d2 (+ (* dx dx) (* dz dz))))
             (when (< d2 (* r r))
               (if (> d2 1f-10)
                   (let ((k (/ r (sqrt d2))))
                     (setf x (+ (aref packed i) (* dx k)) z (+ (aref packed (+ i 1)) (* dz k))))
                   (setf x (+ (aref packed i) r) z (aref packed (+ i 1)))))))
  (values x z))

(deftest broadphase-preserves-sequential-push-and-swept-contact
  (let* ((near '((0 0 1) (2 0 1) (4 0 1) (6 0 1) (0 5 .5)))
         (small (pack-circles near))
         (large (pack-circles (append near (loop for i below 500 collect (list (+ 100 i) 100 .5))))))
    (dolist (p '((0 0) (1 0) (3 0) (5 0) (-2 -2)))
      (multiple-value-bind (x z) (resolve-circles (float (first p) 1f0) (float (second p) 1f0) .5 large)
        (multiple-value-bind (a b) (brute-resolve-circles (float (first p) 1f0) (float (second p) 1f0) .5 large)
          (check-approx a x) (check-approx b z))))
    (dolist (p '((-4 0 14 0) (-5 -2 11 5) (-5 5 11 0) (0 0 2 4)))
      (destructuring-bind (x z dx dz) p
        (multiple-value-bind (a b hit) (sweep-disc-slide x z dx dz .5 small)
          (multiple-value-bind (c d hit2) (sweep-disc-slide x z dx dz .5 large)
            (check-approx a c) (check-approx b d) (check (eq hit hit2))))))
    (check (< (length (segment-circle-candidates large (v3 -4 0 0) (v3 6 0 0) .5)) 8))))

(deftest screen-relative-lod-hysteresis
  (let ((levels '((.25 . :high) (.08 . :medium) (0 . :low))))
    (check= :high (select-screen-lod .35 levels))
    (check= :medium (select-screen-lod .20 levels))
    (check= :high (select-screen-lod .24 levels :previous 0))
    (check= :medium (select-screen-lod .26 levels :previous 1))
    (check= :low (select-screen-lod .02 levels))
    (check (> (screen-relative-size 2 10 .6) (screen-relative-size 2 10 1.1)))
    (check (> (screen-relative-size 2 5 .8) (screen-relative-size 2 10 .8)))))
