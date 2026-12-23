;;;; fp.lisp — LAYER 1: the function-oriented toolkit.
;;;;
;;;; The five principles of this code base live here as tools:
;;;;   * pure functions      -> everything below returns new values, never mutates
;;;;   * functions as values -> compose, partial, flip, const
;;;;   * higher-order        -> fold, iterate-n, pmap-fold ...
;;;;   * immutability        -> PMAP (persistent hash map) and DEFINE-RECORD
;;;;   * no hidden state     -> state is always an explicit argument/return value

(in-package :leaf)

(export-api compose pipe partial flip const fold iterate-n vector-with vector-update
            take-while sequence-group-by
            pmap pmap-p pmap-empty pmap-get pmap-has pmap-put pmap-remove pmap-count
            pmap-fold pmap-keys pmap-values pmap-to-alist pmap-from-alist pmap-merge
            pmap-map-values pmap-update
            define-record)

;;; --- Function plumbing ------------------------------------------------------------

(defun compose (&rest fns)
  "Right-to-left composition: (funcall (compose #'1+ #'abs) -3) => 4."
  (cond ((null fns) #'identity)
        ((null (cdr fns)) (car fns))
        (t (let ((f (car fns)) (g (apply #'compose (cdr fns))))
             (lambda (&rest args) (funcall f (apply g args)))))))

(defmacro pipe (value &rest steps)
  "Thread VALUE left-to-right through STEPS. A step is a function name or a form that
receives the running value as its first argument:
  (pipe 3 1+ (* 2) (- 10))  ==  (- (* (1+ 3) 2) 10)"
  (reduce (lambda (acc step)
            (if (consp step) `(,(car step) ,acc ,@(cdr step)) `(,step ,acc)))
          steps :initial-value value))

(defun partial (fn &rest bound)
  "Fix the leading arguments of FN: (funcall (partial #'+ 1) 2) => 3."
  (lambda (&rest more) (apply fn (append bound more))))

(defun flip (fn)
  "Swap the first two arguments of a binary function."
  (lambda (a b &rest more) (apply fn b a more)))

(defun const (value)
  "A function that ignores its arguments and returns VALUE."
  (lambda (&rest args) (declare (ignore args)) value))

(defun fold (fn initial sequence)
  "Left fold: (fold #'+ 0 '(1 2 3)) => 6. FN receives (accumulator item)."
  (let ((acc initial))
    (map nil (lambda (item) (setf acc (funcall fn acc item))) sequence)
    acc))

(defun iterate-n (n fn x)
  "Apply FN to X N times: (iterate-n 3 #'1+ 0) => 3."
  (loop repeat n do (setf x (funcall fn x)))
  x)

(defun take-while (pred list)
  (loop for x in list while (funcall pred x) collect x))

(defun sequence-group-by (key-fn sequence)
  "Stable first-seen grouping, O(n) expected rather than repeated alist walks."
  (let ((groups (make-hash-table :test #'equal)) (order nil))
    (map nil (lambda (item)
               (let* ((key (funcall key-fn item)) (group (gethash key groups)))
                 (unless group
                   (setf group (list key) (gethash key groups) group)
                   (push group order))
                 (push item (cdr group))))
         sequence)
    (loop for group in (nreverse order)
          do (setf (cdr group) (nreverse (cdr group)))
          collect group)))

;;; Vectors are mutable in Lisp; these return modified *copies* instead.
(defun vector-with (vector index value)
  (let ((copy (copy-seq vector))) (setf (aref copy index) value) copy))

(defun vector-update (vector index fn)
  (vector-with vector index (funcall fn (aref vector index))))

;;; --- PMAP: persistent (immutable) hash map ------------------------------------------
;;; A 16-way hash trie. Every "modification" copies only the path from the root to the
;;; changed leaf, so old versions stay valid and share almost all their memory.
;;; Keys are compared with EQUAL. Small, boring, correct.

(defstruct (pmap (:constructor %make-pmap (root count)) (:copier nil))
  (root nil) (count 0 :type fixnum))

(defstruct (pentry (:constructor make-pentry (hash bucket)) (:copier nil))
  (hash 0 :type fixnum) (bucket nil))      ; bucket: alist, only >1 item on full-hash collisions

(defmethod print-object ((m pmap) stream)
  (print-unreadable-object (m stream :type t) (format stream "~D entr~:@P" (pmap-count m))))

(defun pmap-empty () (%make-pmap nil 0))
(declaim (inline pmap-hash pmap-index))
(defun pmap-hash (key) (sxhash key))
(defun pmap-index (hash depth) (ldb (byte 4 (* 4 depth)) hash))

(defun pmap-get (map key &optional default)
  "Return (values value found-p)."
  (let ((hash (pmap-hash key)) (node (pmap-root map)))
    (loop for depth from 0
          do (when (null node) (return (values default nil)))
             (let ((slot (svref node (pmap-index hash depth))))
               (etypecase slot
                 (null (return (values default nil)))
                 (pentry (let ((cell (and (= (pentry-hash slot) hash)
                                          (assoc key (pentry-bucket slot) :test #'equal))))
                           (return (if cell (values (cdr cell) t) (values default nil)))))
                 (simple-vector (setf node slot)))))))

(defun pmap-has (map key) (nth-value 1 (pmap-get map key)))

(defun node-put (node hash depth key value)
  "Returns (values new-node added-p). Copy only a changed branch."
  (let* ((i (pmap-index hash depth)) (slot (svref node i)))
    (labels ((replace-slot (replacement added)
               (let ((copy (copy-seq node)))
                 (setf (svref copy i) replacement)
                 (values copy added))))
      (etypecase slot
        (null (replace-slot (make-pentry hash (list (cons key value))) t))
        (simple-vector
         (multiple-value-bind (child added) (node-put slot hash (1+ depth) key value)
           (if (eq child slot) (values node nil) (replace-slot child added))))
        (pentry
         (cond ((= (pentry-hash slot) hash)
                (let ((old (assoc key (pentry-bucket slot) :test #'equal)))
                  (if (and old (eq old (first (pentry-bucket slot))) (eq key (car old)) (eq value (cdr old)))
                      (values node nil)
                      (replace-slot
                       (make-pentry hash (cons (cons key value)
                                               (remove key (pentry-bucket slot) :key #'car :test #'equal)))
                       (null old)))))
               (t (let ((child (make-array 16 :initial-element nil)))
                    (setf (svref child (pmap-index (pentry-hash slot) (1+ depth))) slot)
                    (replace-slot (node-put child hash (1+ depth) key value) t)))))))))

(defun pmap-put (map key value)
  "A new map with KEY bound to VALUE. A true no-op retains MAP, unchanged."
  (multiple-value-bind (root added)
      (node-put (or (pmap-root map) (make-array 16 :initial-element nil))
                (pmap-hash key) 0 key value)
    (if (eq root (pmap-root map)) map
        (%make-pmap root (+ (pmap-count map) (if added 1 0))))))

(defun pmap-remove (map key)
  (if (not (pmap-has map key))
      map
      (let ((hash (pmap-hash key)))
        (labels ((rec (node depth)
                   (let* ((i (pmap-index hash depth)) (slot (svref node i)) (copy (copy-seq node)))
                     (etypecase slot
                       (simple-vector (setf (svref copy i) (rec slot (1+ depth))))
                       (pentry (let ((bucket (remove key (pentry-bucket slot) :key #'car :test #'equal)))
                                 (setf (svref copy i) (and bucket (make-pentry hash bucket))))))
                     copy)))
          (%make-pmap (rec (pmap-root map) 0) (1- (pmap-count map)))))))

(defun pmap-fold (fn initial map)
  "Fold FN over all entries; FN receives (accumulator key value). Order is unspecified."
  (let ((acc initial))
    (labels ((walk (node)
               (when node
                 (loop for slot across (the simple-vector node)
                       do (etypecase slot
                            (null nil)
                            (simple-vector (walk slot))
                            (pentry (loop for (k . v) in (pentry-bucket slot)
                                          do (setf acc (funcall fn acc k v)))))))))
      (walk (pmap-root map)))
    acc))

(defun pmap-to-alist (map) (pmap-fold (lambda (acc k v) (acons k v acc)) '() map))
(defun pmap-keys (map) (pmap-fold (lambda (acc k v) (declare (ignore v)) (cons k acc)) nil map))
(defun pmap-values (map) (pmap-fold (lambda (acc k v) (declare (ignore k)) (cons v acc)) nil map))
(defun pmap-from-alist (alist)
  (fold (lambda (m kv) (pmap-put m (car kv) (cdr kv))) (pmap-empty) alist))
(defun pmap-merge (a b)
  "All entries of A and B; B wins on conflicts."
  (pmap-fold (lambda (m k v) (pmap-put m k v)) a b))
(defun pmap-map-values (fn map)
  (pmap-fold (lambda (m k v) (pmap-put m k (funcall fn v))) (pmap-empty) map))
(defun pmap-update (map key fn &optional default)
  "A new map where KEY's value is (FN old-value-or-DEFAULT)."
  (pmap-put map key (funcall fn (pmap-get map key default))))

;;; --- DEFINE-RECORD: immutable structs with functional update --------------------------
;;;   (define-record player "docstring" (:export t)
;;;     (pos  (v3 0 0 0) :type v3)
;;;     (yaw  0.0        :type single-float))
;;; gives MAKE-PLAYER (keyword constructor), PLAYER-POS ..., PLAYER-P and
;;; PLAYER-WITH, which returns a *copy* with some fields replaced:
;;;   (player-with p :yaw 1.5)

(defmacro define-record (name &rest spec)
  (let* ((doc nil) (options nil)   ; a docstring and an (:export t) clause may come in either order
         (_ (loop while (or (stringp (first spec))
                            (and (consp (first spec)) (keywordp (car (first spec)))))
                  do (let ((item (pop spec))) (if (stringp item) (setf doc item) (setf options item)))))
         (slots (mapcar (lambda (s) (destructuring-bind (slot-name default &key (type t)) s
                                      (list slot-name default type)))
                        spec))
         (names (mapcar #'first slots))
         (make (intern (format nil "MAKE-~A" name)))
         (with (intern (format nil "~A-WITH" name)))
         (pred (intern (format nil "~A-P" name)))
         (accessors (mapcar (lambda (n) (intern (format nil "~A-~A" name n))) names)))
    (declare (ignore _))
    `(progn
       (defstruct (,name (:constructor ,make (&key ,@(mapcar (lambda (s) (list (first s) (second s))) slots)))
                         (:copier nil) (:predicate ,pred))
         ,@(when doc (list doc))
         ,@(mapcar (lambda (s) `(,(first s) ,(second s) :type ,(third s) :read-only t)) slots))
       (declaim (inline ,with))
       (defun ,with (record &key ,@(mapcar (lambda (n acc) `(,n (,acc record))) names accessors))
         ,(format nil "Copy of a ~A with the given fields replaced." name)
         (,make ,@(mapcan (lambda (n) (list (intern (symbol-name n) :keyword) n)) names)))
       ,@(when (getf options :export)
           `((eval-when (:compile-toplevel :load-toplevel :execute)
               (export '(,name ,make ,with ,pred ,@accessors)))))
       ',name)))
