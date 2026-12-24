;;;; model.lisp — LAYER 3 DSL: animated models made of parts.
;;;;
;;;; A model is a set of primitive parts, each positioned relative to a parent. The macro
;;;; compiles the description into an ordinary function that, given a root matrix and the
;;;; animation inputs, returns the list of placed meshes. Positions, rotations and colours
;;;; are *expressions*, so animation is just arithmetic on the parameters:
;;;;
;;;;   (define-model critter-pose (time speed)
;;;;     (part body :mesh :sphere :at (0 0.6 0) :scale (0.5 0.4 0.7) :color (rgb 0.6 0.4 0.3))
;;;;     (part head :parent body :mesh :sphere :at (0 0.2 0.6)
;;;;                :rot ((* 0.1 (sin time)) 0 0) :scale (0.3 0.3 0.3)))
;;;;
;;;; (critter-pose root-matrix time speed) => list of MODEL-PART.
;;;; Children inherit the parent's position and rotation but not its scale.
;;;;
;;;; A model may begin with (:let ((name expr) ...)): named values computed once from the
;;;; parameters and visible to every part. Big characters use it to unpack a pose record:
;;;;
;;;;   (define-model critter (time pose)
;;;;     (:let ((bob (pose-bob pose)) (swing (pose-swing pose))))
;;;;     (part body :at (0 (+ 0.6 bob) 0) ...))
;;;;
;;;; A model may also name a default surface for its lit parts with (:surface :fur): every part that does not name its own :surface wears it
;;;; (parts drawn as :glow or :ribbon light are left alone).
;;;;
;;;; A part with :when NIL is never drawn but still defines a node, so it works as an
;;;; invisible joint that children can hang from.
;;;;
;;;; LIMBS. A creature's legs and tail are easier to draw as "a limb from this joint to that one" than as a
;;;; blob placed halfway. (limb name :from joint :to joint :radius r :radius-end r2) draws a rounded limb whose two
;;;; end balls are centred on the two named parts' positions, whatever the animation does to them. It is r thick at the
;;;; :from joint and r2 (default r) at the :to joint; the mesh that fits the two radii and the length is chosen
;;;; for you (LIMB-PLACEMENT, LIMB-MESH-KEY). Limbs that meet at a joint overlap in a ball there, so a chain bends smoothly.
;;;;
;;;;   (part hip :at (0 1 0) :when nil)
;;;;   (part knee :parent hip :at (0 -0.4 0) :rot ((* 0.5 (sin time)) 0 0) :when nil)
;;;;   (part foot :parent knee :at (0 -0.4 0) :when nil)
;;;;   (limb thigh :from hip :to knee :radius 0.09 :radius-end 0.06 :color ...)
;;;;   (limb shin  :from knee :to foot :radius 0.06 :radius-end 0.045 :color ...)
;;;;
;;;; MIRRORS. Creatures are symmetrical, so a part can write its other half in the same breath:
;;;;
;;;;   (part ear-l :at (0.17 0.2 -0.03) :rot (0 0 (- (+ 0.35 el))) :mirror (ear-r (el . er)) ...)
;;;;
;;;; defines EAR-R too: x negated in :at, the y and z turns reversed in :rot, and the names in the pair list
;;;; (here EL standing in for ER) swapped wherever they appear. A mirrored part's :parent, and a mirrored
;;;; limb's :from and :to, follow to the other half automatically if that part was mirrored too.
;;;; The mesh itself is not flipped, so mirrored parts should use meshes that are symmetrical across x
;;;; (spheres, eggs, capsules...). For a mesh that is not, use MESH-MIRROR to make its twin and name it in :mesh.

(in-package :leaf)

(export-api define-model model-part model-part-p make-model-part model-part-mesh
            model-part-material model-part-inst model-parts->batches limb-placement rig-limb-placement)

(define-record model-part (:export t)
  "One placed primitive: which unit mesh, which material (and which named surface, see surface.lisp), and where/how it is drawn."
  (mesh :sphere) (material :toon) (surface nil) (inst nil))

(eval-when (:compile-toplevel :load-toplevel :execute)
  (defun spec-kind (spec) (string-upcase (symbol-name (first spec))))

  (defun mirrored-expression (e)
    "E with its sign flipped, tidily."
    (cond ((eql e 0) 0) ((eql e 0.0) 0.0) ((numberp e) (- e))
          ((and (consp e) (eq (first e) '-) (null (cddr e))) (second e))
          (t (list '- e))))

  (defun mirrored-spec (spec twins)
    "The spec for the other half of SPEC (which has a :mirror option), given TWINS, an alist of original -> twin names
for the parts mirrored so far."
    (destructuring-bind (tag name &rest options) spec
      (declare (ignore name))
      (destructuring-bind (twin-name &rest renames) (getf options :mirror)
        (let* ((options (loop for (k v) on options by #'cddr unless (eq k :mirror) append (list k v)))
               (follow (lambda (form) (sublis renames (sublis twins form))))
               (options (loop for (k v) on options by #'cddr
                              append (list k (cond ((member k '(:parent :from :to)) (funcall follow v))
                                                   ((and (eq k :at) (string= (spec-kind spec) "PART"))
                                                    (let ((v (funcall follow v)))
                                                      (list (mirrored-expression (first v)) (second v) (third v))))
                                                   ((and (eq k :rot) (string= (spec-kind spec) "PART"))
                                                    (let ((v (funcall follow v)))
                                                      (list (first v) (mirrored-expression (second v)) (mirrored-expression (third v)))))
                                                   (t (funcall follow v)))))))
          (list* tag twin-name options)))))

  (defun each-spec-p (spec) (and (consp spec) (symbolp (first spec)) (string= (symbol-name (first spec)) "EACH")))

  (defun indexed-spec (spec var i renames)
    "SPEC for repetition I of an EACH: the symbol VAR becomes the number I and every name in RENAMES gets \"-I\" added."
    (sublis (cons (cons var i) (mapcar (lambda (name) (cons name (intern (format nil "~A-~D" name i)))) renames)) spec))

  (defun expand-each (specs)
    "SPECS with every (each (i count) spec...) replaced by COUNT copies of its specs: I is the number of the copy wherever it appears
in an expression, and each part's name (and any twin it is mirrored to) is suffixed -0, -1, ... so the copies stay distinct. A spec
inside that names another spec of the same EACH as its :parent (or limb end) follows to the same copy."
    (mapcan (lambda (spec)
              (if (each-spec-p spec)
                  (destructuring-bind ((var count) &rest body) (rest spec)
                    (let ((renames (loop for s in body append (list* (second s) (let ((m (getf (cddr s) :mirror))) (and m (list (first m))))))))
                      (loop for i below count append (mapcar (lambda (s) (indexed-spec s var i renames)) body))))
                  (list spec)))
            specs))

  (defun expand-mirrors (specs)
    "SPECS with every :mirror option replaced by a second spec immediately after the first."
    (let ((twins '()) (out '()))
      (dolist (spec specs (nreverse out))
        (if (and (not (eq (first spec) :let)) (getf (cddr spec) :mirror))
            (let ((twin (mirrored-spec spec twins)))
              (push (cons (second spec) (second twin)) twins)
              (push (list* (first spec) (second spec) (loop for (k v) on (cddr spec) by #'cddr unless (eq k :mirror) append (list k v))) out)
              (push twin out))
            (push spec out)))))

  (defun node-symbol (name) (intern (format nil "~A-NODE" name)))
  (defun draw-symbol (name) (intern (format nil "~A-DRAW" name)))
  (defun limb-symbol (name) (intern (format nil "~A-LIMB" name))))

(defun limb-placement (from to radius &optional (radius-end radius) (profile :round))
  "PURE. Where to draw a limb from the world point FROM to the world point TO (V3s), RADIUS thick at FROM and
RADIUS-END at TO: (values matrix mesh-key). FROM and TO are the centres of the two rounded ends, so limbs that share a joint
overlap in a ball there and a chain of them bends without a pinch. The capsule, bone (narrowing to 0.62) or spike
(narrowing to 0.30) mesh is chosen to suit the two radii and the length; a limb that is fatter at TO is drawn the other way round."
  (let* ((flip (< radius radius-end)) (a (if flip to from)) (b (if flip from to))
         (hi (max radius radius-end 1f-4)) (lo (max 1f-4 (min radius radius-end)))
         (family (limb-family-for (/ lo hi))) (f (cdr (assoc family +limb-families+)))
         (r (/ (+ hi lo) (+ 1f0 f)))                          ; base radius that gives the nearest fit at both ends
         (d (v3- b a)) (length (max 1f-4 (v3-len d))) (y (v3* d (/ 1f0 length)))
         (reference (if (> (abs (v3-z y)) 0.9f0) (v3 1 0 0) (v3 0 0 1)))
         (x (v3-norm (v3-cross reference y))) (z (v3-cross x y))
         (m (make-array 16 :element-type 'single-float :initial-element 0f0)))
    (multiple-value-bind (key aspect) (limb-mesh-key family (+ 1f0 f (/ length r)) profile)
      (let* ((span (- aspect 1f0 f)) (s (if (< span 0.05f0) r (/ length span)))   ; world height of one mesh radius along the limb
             (o (v3- a (v3* y s))))                                                ; the mesh's foot is one radius below its first ball
        (setf (aref m 0) (* r (v3-x x)) (aref m 1) (* r (v3-y x)) (aref m 2) (* r (v3-z x))
              (aref m 4) (* s (v3-x y)) (aref m 5) (* s (v3-y y)) (aref m 6) (* s (v3-z y))
              (aref m 8) (* r (v3-x z)) (aref m 9) (* r (v3-y z)) (aref m 10) (* r (v3-z z))
              (aref m 12) (v3-x o) (aref m 13) (v3-y o) (aref m 14) (v3-z o) (aref m 15) 1f0)
        (values m key)))))

(defun rig-limb-placement (root inverse-root from to radius radius-end &optional (profile :muscle))
  "Solve in the rig's coordinates, then apply the complete world transform.
   Nonuniform scale, juvenile scale, mirror and rotation now affect limb widths
   and lengths exactly like the other model parts. No per-frame mesh creation."
  (multiple-value-bind (matrix key)
      (limb-placement (mat4-transform-point inverse-root from)
                      (mat4-transform-point inverse-root to) radius radius-end profile)
    (values (mat4-mul root matrix) key)))

(defmacro define-model (name (&rest params) &body parts)
  (let ((previous '()) (bindings '()) (results '()) (lets '()) (default-surface nil) (has-limbs nil))
    (dolist (spec (expand-mirrors (expand-each parts)))
      (cond
        ((eq (first spec) :let) (setf lets (append lets (second spec))))
        ((eq (first spec) :surface) (setf default-surface (second spec)))
        ((string= (spec-kind spec) "LIMB")
         (destructuring-bind (tag pname &key from to (radius 0.05) (radius-end nil) (profile :round) (color '(v4 1 1 1 1)) (emissive 0.0)
                                            (corruptible 1.0) (sway 0.0) (material :toon) (surface nil) (when t))
             spec
           (declare (ignore tag))
           (setf has-limbs t)
           (dolist (end (list from to))
             (assert (member end previous) () "define-model: limb ~S needs ~S to be defined before it" pname end))
           (let ((limb (limb-symbol pname)) (draw (draw-symbol pname)))
             (setf bindings (append bindings
                                    `((,limb (multiple-value-list (rig-limb-placement root model-root-inverse (mat4-position ,(node-symbol from))
                                                                                   (mat4-position ,(node-symbol to)) ,radius ,(or radius-end radius) ,profile)))
                                      (,draw (first ,limb)))))
             (push `(when ,when
                      (make-model-part :mesh (second ,limb) :material ,material :surface ,(or surface (and (eq material :toon) default-surface))
                                       :inst (make-draw-inst :matrix ,draw :color ,color
                                                             :params (v4 ,emissive ,corruptible ,sway 0))))
                   results))))
        (t
         (destructuring-bind (tag pname &key parent (mesh :sphere) (at '(0 0 0)) (rot '(0 0 0))
                                             (scale '(1 1 1)) (color '(v4 1 1 1 1)) (emissive 0.0)
                                             (corruptible 1.0) (sway 0.0) (material :toon) (surface nil) (when t))
             spec
           (assert (string= (symbol-name tag) "PART") () "define-model: expected (part name ...) or (limb name ...), got ~S" spec)
           (when parent (assert (member parent previous) () "define-model: parent ~S must be defined before ~S" parent pname))
           (let ((node (node-symbol pname))
                 (parent-node (if parent (node-symbol parent) 'root)))
             (push pname previous)
             (destructuring-bind (rx ry rz) rot
               (setf bindings
                     (append bindings
                             `((,node ,(if (every (lambda (v) (and (numberp v) (zerop v))) rot)
                                           `(mat4-translate-after ,parent-node (v3 ,@at))
                                           `(mat4-euler-node ,parent-node (v3 ,@at)
                                                            (float ,rx 1f0) (float ,ry 1f0) (float ,rz 1f0))))))))
             ;; Hidden joints still exist for children, but never allocate an
             ;; unused scaled matrix. Rendered parts compose scale directly.
             (push `(when ,when
                      (make-model-part :mesh ,mesh :material ,material :surface ,(or surface (and (eq material :toon) default-surface))
                                       :inst (make-draw-inst :matrix (mat4-scale-after ,node (v3 ,@scale)) :color ,color
                                                             :params (v4 ,emissive ,corruptible ,sway 0))))
                   results))))))
    `(defun ,name (root ,@params)
       (declare (type mat4 root) (ignorable ,@params))
       (let* (,@(when has-limbs '((model-root-inverse (mat4-inverse root)))) ,@lets ,@bindings)
         (declare (ignorable ,@(mapcar #'first lets) ,@(mapcar #'first bindings)))
         (remove nil (list ,@(reverse results)))))))

(defun pack-model-parts (parts)
  "Pack directly from model parts without an intermediate draw-instance list."
  (let ((data (make-array (* +instance-floats+ (length parts)) :element-type 'single-float))
        (off 0))
    (declare (type fixnum off))
    (dolist (part parts data)
      (let ((inst (model-part-inst part)))
        (replace data (draw-inst-matrix inst) :start1 off)
        (write-v4! data (+ off 16) (draw-inst-color inst))
        (write-v4! data (+ off 20) (draw-inst-params inst))
        (incf off +instance-floats+)))))

(defstruct (model-pack-group (:constructor %make-model-pack-group (mesh material surface)))
  mesh material surface
  (count 0 :type fixnum)
  (cursor 0 :type fixnum)
  (data nil))

(declaim (inline pack-model-instance!))
(defun pack-model-instance! (data offset inst)
  "Same 24-float ABI as PACK-INSTANCES. The output is owned by this frame;
   cached immutable model parts and prior renderer buffers are never mutated."
  (declare (type (simple-array single-float (*)) data) (type fixnum offset))
  (let ((matrix (draw-inst-matrix inst)))
    (declare (type mat4 matrix))
    (dotimes (lane 16)
      (setf (aref data (+ offset lane)) (aref matrix lane)))
    (write-v4! data (+ offset 16) (draw-inst-color inst))
    (write-v4! data (+ offset 20) (draw-inst-params inst))))

(defun packed-model-group-match-p (group material surface)
  (and (equal material (model-pack-group-material group))
       (equal surface (model-pack-group-surface group))))

(defmacro do-model-groups ((part groups) &body body)
  "Walk input groups in original order without appending/copying their lists.
   The public single-group adapter still accepts any sequence."
  (let ((group (gensym "GROUP")))
    `(dolist (,group ,groups)
       (if (listp ,group)
           (dolist (,part ,group) ,@body)
           (loop for ,part across ,group do (progn ,@body))))))

(export-api model-part-groups->batches)
(defun model-part-groups->batches (key-prefix meshes part-groups &key (outline 0.03f0) surfaces)
  "Native-style rigid instance packing. Count matching mesh/material/surface
   runs, then fill precisely-sized contiguous transform/color arrays. No
   composite key or consed member list per part; stable first-seen group and
   intra-group ordering match MODEL-PARTS->BATCHES' original contract."
  (let* ((total (loop for parts in part-groups sum (length parts)))
         (assignment (make-array total))
         (buckets (make-hash-table :test #'equal))
         (order nil) (previous nil) (index 0))
    (declare (type fixnum total index))
    (when (zerop total) (return-from model-part-groups->batches nil))
    ;; Mesh key is normally a symbol, with only a handful of surfaces per
    ;; mesh. Lookup one bucket instead of constructing a 3-cell EQUAL key on
    ;; every part. The common adjacent-same-tuple path avoids hashing entirely.
    (do-model-groups (part part-groups)
      (let* ((mesh (model-part-mesh part))
             (material (model-part-material part))
             (surface (model-part-surface part))
             (group
               (if (and previous (equal mesh (model-pack-group-mesh previous))
                        (packed-model-group-match-p previous material surface))
                   previous
                   (or (loop for candidate in (gethash mesh buckets)
                             when (packed-model-group-match-p candidate material surface)
                               return candidate)
                       (let ((new (%make-model-pack-group mesh material surface)))
                         (push new (gethash mesh buckets))
                         (push new order)
                         new)))))
        (incf (model-pack-group-count group))
        (setf (aref assignment index) group previous group)
        (incf index)))
    (dolist (group order)
      (setf (model-pack-group-data group)
            (make-array (* +instance-floats+ (model-pack-group-count group))
                        :element-type 'single-float)))
    (setf index 0)
    (do-model-groups (part part-groups)
      (let* ((group (aref assignment index))
             (offset (model-pack-group-cursor group)))
        (pack-model-instance! (model-pack-group-data group) offset (model-part-inst part))
        (incf (model-pack-group-cursor group) +instance-floats+)
        (incf index)))
    (loop for group in (nreverse order)
          for mesh-key = (model-pack-group-mesh group)
          for material = (model-pack-group-material group)
          for surface-name = (model-pack-group-surface group)
          collect (make-batch :key (list key-prefix mesh-key material surface-name)
                     :mesh (or (pmap-get meshes mesh-key)
                               (and (keywordp mesh-key)
                                    (pmap-get meshes (intern (string-upcase (symbol-name mesh-key)) :keyword)))
                               (pmap-get meshes :sphere))
                     :material material :surface (and surface-name surfaces (pmap-get surfaces surface-name))
                     :outline (if (eq material :toon) outline 0f0)
                     :data (model-pack-group-data group)
                     :count (model-pack-group-count group)))))

(defun model-parts->batches (key-prefix meshes parts &key (outline 0.03f0) surfaces)
  "Group a single model sequence into stable, packed instanced draws."
  (model-part-groups->batches key-prefix meshes (list parts) :outline outline :surfaces surfaces))
