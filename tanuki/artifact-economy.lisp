;;;; artifact-economy.lisp — cross-culture commerce in sealed enchantments.
;;;; Human workshops manufacture physical mechanisms. Animal Scribes produce
;;;; charges. Humans operate the finished imported charge, never a spell VM.
(in-package :tanuki)

;; paired trade corridors (mechanical parts flow the opposite direction)
(defparameter +artifact-routes+
  '((:petalbrook :sunreed) (:lotus-landing :whitepine) (:ironvale :goldgrain)))
(defun artifact-state (w id)
  (or (world-flag w (list :artifact-economy id))
      (if (eq (village-culture id) :human)
          (list :parts 6 :seals 2 :made 0 :used 0 :imported 0 :exported 0)
          (list :parts 4 :seals 5 :made 0 :used 0 :imported 0 :exported 0))))
(defun artifact-write (w id state)
  (world-set-flag w (list :artifact-economy id) state))
(defun artifact-update (w id fn)
  (artifact-write w id (funcall fn (copy-list (artifact-state w id)))))
(defun artifact-workbench-intact-p (w id)
  (some (lambda (e) (and (eq (entity-prop e :village) id) (not (civic-destroyed-p e)) (not (entity-prop e :civic-planned))))
        (world-of-kind w :artifact-workbench)))
(defun artifact-powered-p (w id)
  (and id (not (civic-closed-p w id)) (artifact-workbench-intact-p w id)
       (or (plusp (getf (artifact-state w id) :seals))
           (> (world-flag w (list :artifact-live-until id) -1f0) (world-clock w)))))
(defun artifact-operate (w id)
  "Humans trigger a prewritten, imported seal by means of an artifact.
   One charge is consumed; the powered workshop adds useful physical tools.
   No spell is constructed, compiled, or cast by the human operator."
  (if (or (not (eq (village-culture id) :human)) (civic-closed-p w id)
          (not (artifact-workbench-intact-p w id))
          (not (plusp (getf (artifact-state w id) :seals))))
      w
      (let ((w (artifact-update w id (lambda (s) (decf (getf s :seals))
                                                (incf (getf s :used)) s))))
        (world-set-flag (civic-update w id (lambda (s) (setf (getf s :tools) (min 60 (1+ (getf s :tools)))) s))
                        (list :artifact-live-until id) (+ (world-clock w) +civic-period+)))))
(defun artifact-economy-step (w)
  ;; Arrivals are delayed one economic turn. A ruined receiver loses its cargo.
  (dolist (shipment (world-flag w :artifact-cargo))
    (destructuring-bind (from to kind amount) shipment
      (declare (ignore from))
      (unless (civic-closed-p w to)
        (setf w (artifact-update w to (lambda (s) (incf (getf s kind) amount)
                                                        (incf (getf s :imported) amount) s))))))
  (dolist (v +frontier-villages+)
    (let* ((id (first v)) (human (eq (village-culture id) :human))
           (s (copy-list (artifact-state w id))) (c (civic-state w id)))
      (cond ((civic-closed-p w id)
             (setf (getf s :seals) 0 (getf s :parts) 0))
            ((>= (getf c :hunger) 12) nil)
            (human
             ;; Physical engineering does not require a spell or charge.
             (incf (getf s :parts) (min 3 (max 0 (- 40 (getf s :parts))))))
            (t
             ;; Scribes fit one imported housing with a lawful prewritten seal.
             ;; Even the Firstborn can draw the mandala using a mouth-held brush.
             (let ((n (min 2 (getf s :parts) (max 0 (- 40 (getf s :seals))))))
               (decf (getf s :parts) n)
               (incf (getf s :seals) n) (incf (getf s :made) n))))
      (setf w (artifact-write w id s))
      (when (and human (< (getf c :hunger) 12))
        (setf w (artifact-operate w id)))))
  (let ((cargo nil))
    ;; Both sides pay actual stock before dispatch; no phantom trade.
    (dolist (route +artifact-routes+)
      (destructuring-bind (animal human) route
        (unless (or (civic-closed-p w animal) (civic-closed-p w human) (border-blocks-trade-p w animal human))
          (let ((n (min 2 (max 0 (- (getf (artifact-state w animal) :seals) 1))
                          (max 0 (- (getf (artifact-state w human) :parts) 1)))))
            (when (plusp n)
              (setf w (artifact-update w animal (lambda (s) (decf (getf s :seals) n) (incf (getf s :exported) n) s))
                    w (artifact-update w human (lambda (s) (decf (getf s :parts) n) (incf (getf s :exported) n) s)))
              (push (list animal human :seals n) cargo)
              (push (list human animal :parts n) cargo))))))
    (world-set-flag w :artifact-cargo (nreverse cargo))))
