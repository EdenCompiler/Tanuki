;;;; Actual source furniture and ruin part transforms; quantized to millimetres.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(defun q (x) (round (* x 1000)))
(defun emit-part (out key surface inst)
  (let ((m (draw-inst-matrix inst)) (c (draw-inst-color inst)) (p (draw-inst-params inst)))
    (format out "{~S,~S,{" (string-downcase (symbol-name key)) (string-downcase (symbol-name surface)))
    ;; Affine matrices have an invariant last row; omit it in the fixture.
    (dolist (j '(0 1 2 4 5 6 8 9 10 12 13 14)) (format out "~D," (q (aref m j))))
    (format out "},{~D,~D,~D,~D},~D},~%" (q (v4-x c)) (q (v4-y c)) (q (v4-z c)) (q (v4-w c)) (q (v4-x p)))))
(with-open-file (out (second (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
  (format out "/* R39 actual furniture, ruin-architecture model parts (1mm integer quantization). */~%static const PartFixture source_parts[]={~%")
  (let ((start 0) (furniture nil) (ruins nil))
    (loop for v in +frontier-villages+ for i from 0 do
      (loop for role in '(:home :cottage :shop :workshop :hall :storehouse) for r in '(0 0 1 3 4 6) for seed from 1000 do
        (let* ((seed (if (eq role :hall) (+ 80 (position (fifth v) '(:orchard :steppe :snow :fen))) (+ seed (* i 1000))))
               (spec (room-spec (first v) (fifth v) seed role)))
          (dotimes (floor (if (getf spec :upper) 2 1))
            (let ((parts (room-furniture-parts (mat4-identity) spec floor)))
              (push (list i r (if (eq role :cottage) 1 0) seed floor start (length parts)) furniture)
              (incf start (length parts))
              (dolist (p parts) (emit-part out (model-part-mesh p) (model-part-surface p) (model-part-inst p))))))))
    (loop for d in +ruins+ for id from 0 do
      (let ((parts (ruin-architecture d nil)))
        (push (list id start (length parts)) ruins)
        (incf start (length parts))
        (dolist (p parts)
          (destructuring-bind (mesh material outline instances surface) p
            (declare (ignore material outline))
            (dolist (inst instances) (emit-part out mesh surface inst))))))
    (format out "};~%static const RoomFixture source_rooms[]={~%")
    (dolist (r (nreverse furniture)) (format out "{~{~D~^,~}},~%" r))
    (format out "};~%static const RuinFixture source_ruins[]={~%")
    (dolist (r (nreverse ruins)) (format out "{~{~D~^,~}},~%" r))
    (format out "};~%")))
(when (third (uiop:command-line-arguments))
  (let* ((*world-generation-cell-step* 10f0) (*terrain-sampling-step* 10f0)
         (g (new-game :cells 360 :intro nil))
         (old (symbol-function 'group-pieces))
         (cases nil) (start 0))
    (unwind-protect
         (progn
           ;; Capture the exact runtime call's authored parts before its
           ;; renderer-specific grouping, without modifying the source world.
           (setf (symbol-function 'group-pieces) (lambda (pieces meshes surfaces)
                   (declare (ignore meshes surfaces)) pieces))
           (with-open-file (out (third (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
             (format out "/* Actual R39 ruin-dynamic-batches authoring instances. */~%static const PartFixture dynamic_parts[]={~%")
             (loop for d in +ruins+ for id from 0 do
               (loop for phase in '(:unseen :guards :key :boss-ready :boss :treasure :done) for phase-index from 0 do
                 (dotimes (secret 2)
                   (let* ((clock (+ (* phase-index 2.0) 0.37))
                          (world (world-set-flag (world-set-flag (game-world g)
                                  (list :ruin-phase (ruin-id d)) phase) (list :ruin-secret (ruin-id d)) (= secret 1)))
                          (pos (v3 (getf d :x) (getf d :floor) (getf d :z)))
                          (scene (game-with g :time clock :world world :player (player-with (game-player g) :pos pos)))
                          (parts (ruin-dynamic-batches scene)))
                     (push (list id phase-index secret clock start (length parts)) cases)
                     (incf start (length parts))
                     (dolist (p parts)
                       (destructuring-bind (mesh material outline instances surface) p
                         (declare (ignore material outline))
                         (dolist (inst instances) (emit-part out mesh surface inst))))))))
             (format out "};~%static const DynamicFixture source_dynamic[]={~%")
             (dolist (q (nreverse cases))
               (destructuring-bind (id phase secret clock first count) q
                 (format out "{~D,~D,~D,~,4Ff,~D,~D},~%" id phase secret clock first count)))
             (format out "};~%")))
      (setf (symbol-function 'group-pieces) old))))
(uiop:quit 0)
