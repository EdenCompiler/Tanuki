;;;; Differential road replay with real source-created city buildings,
;;;; destruction and a changing crew. Native tests hold every worker dormant.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
(defun c-road (p out)
  (if p
      (destructuring-bind (key stage ax az bx bz half kind) p
        (format out "{~,8Ff,~,8Ff,~,8Ff,~,8Ff,~,8Ff,~D,~D,~D}" ax az bx bz half
                (if (eq (first key) :city-link) (third key) 0) stage
                (if (member (first key) '(:city-link :village-link)) 1
                    (if (eq kind :plaza) 2 (if (eq (first key) :village-approach) 3 0)))))
      (format out "{0}")))
(let* ((*world-generation-cell-step* 10f0) (*terrain-sampling-step* 10f0)
       (game (living-world-start (new-game :cells 360 :intro nil) :normal))
       (w (game-world game)) (*city-terrain* (game-terrain game))
       (id (first (first +frontier-villages+))) (lots nil)
       (path (second (uiop:command-line-arguments))))
  (with-open-file (out path :direction :output :if-exists :supersede)
    (format out "/* Source-generated road replay with real dynamic buildings and destruction. */~%static const DynamicLot dynamic_lots[]={~%")
    (loop for spec in '((:residential :home 10001) (:agriculture :farm 10002) (:civic :hall 10003))
          for n from 1
          do (destructuring-bind (district role seed) spec
               (destructuring-bind (p yaw anchor) (city-lot w id district role seed)
                 (let ((eid (world-next-id w)))
                   (setf w (city-finish w id (list :role role :district district :seed seed
                                  :position (list (v3-x p) (v3-z p)) :yaw yaw
                                  :anchor (list (v3-x anchor) (v3-z anchor)))))
                   (push eid lots)
                   (format out "{~D,~D,~A,~,8Ff,~,8Ff,~,8Ff,~,8Ff,~,8Ff},~%" eid seed (symbol-name role)
                           (v3-x p) (v3-z p) yaw (v3-x anchor) (v3-z anchor))))))
    (format out "};~%static const DynamicRoadRow dynamic_rows[]={~%")
    (setf w (civic-update w id (lambda (s)
      (setf (getf s :population) 24 (getf s :wood) 250 (getf s :stone) 250 (getf s :tools) 150
            (getf s :status) :stable) s)))
    (loop for n from 1 to 120 do
      (setf w (world-with w :clock (* 20f0 n)) w (civic-update w id (lambda (s) (setf (getf s :growth-age) n) s)))
      (when (= n 9)
        (let ((e (find id (world-of-kind w :village-well) :key (lambda (e) (entity-prop e :village)))))
          (setf w (world-put w (entity-with-prop e :civic-destroyed t)))))
      (when (= n 20)
        (let ((e (world-entity w (second lots))))
          (setf w (world-put w (entity-with-prop e :civic-destroyed t)))))
      (when (= n 24)
        (let ((crew (road-builder w id)))
          (setf w (world-set-flag w (list :city-project id) (list :builder (entity-id crew))))))
      (when (= n 31) (setf w (world-set-flag w (list :city-project id) nil)))
      (setf w (civic-road-work-step w))
      (let* ((s (civic-state w id)) (p (world-flag w (list :road-project id)))
             (b (when p (world-entity w (getf p :builder))))
             (roads (remove-if-not (lambda (r) (eq (second (first r)) id)) (civic-road-plan w))))
        (format out "{~{~D~^,~},"
                (append (loop for key in '(:wood :stone :tools :straw) collect (getf s key 0))
                        (list (if p 1 0) (getf p :work 0) (getf p :required 0)
                              (if b (getf (resident-of (entity-prop b :npc)) :seed) 0)
                              (if (and (<= 24 n 30) (getf (world-flag w (list :city-project id)) :builder))
                                  (getf (resident-of (entity-prop (world-entity w (getf (world-flag w (list :city-project id)) :builder)) :npc)) :seed) 0)
                              (length roads) (count 1 roads :key #'second) (count 2 roads :key #'second) (count 3 roads :key #'second))))
        (c-road (when p (let ((r (copy-list (getf p :segment)))) (setf (second r) (getf p :stage)) r)) out)
        (format out ",") (c-road (first roads) out) (format out "},~%")))
    (format out "};~%")))
(uiop:quit 0)
