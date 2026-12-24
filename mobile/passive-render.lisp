;;;; R19 retained passive props. Their geometry is immutable in a visible
;;;; set; only the mathematically time-dependent instance fields are updated.
(in-package :tanuki)
(defvar *r19-resource-cache* nil)
(defvar *r19-witness-cache* nil)
(defun r19-passive-cache (cache key make-batches)
  (if (and cache (equal key (first cache))) cache
      (list key (funcall make-batches))))

(defun r19-rotate-y-packed (data delta)
  (declare (type (simple-array single-float (*)) data) (type single-float delta))
  (let ((c (cos delta)) (s (sin delta)))
    (declare (type single-float c s))
    (loop for off fixnum from 0 below (length data) by 24
          do (loop for col fixnum from off below (+ off 12) by 4
                   for x single-float = (aref data col)
                   for z single-float = (aref data (+ col 2))
                   do (setf (aref data col) (+ (* c x) (* s z))
                            (aref data (+ col 2)) (+ (* (- s) x) (* c z))))))
  data)

(defun gear-resource-batches (g)
  (unless (side-trip-p g)
    (let* ((p (player-pos (game-player g))) (w (game-world g))
           (terrain (game-terrain g)) (time (game-time g))
           (nodes (loop for n in +gear-resources+
                        when (and (< (xz-distance p (v3 (third n) 0 (fourth n))) 70f0)
                                  (gear-node-ready-p w n)) collect n))
           (key (list terrain (game-meshes g) (game-surfaces g) nodes))
           (cache (r19-passive-cache *r19-resource-cache* key
                     (lambda ()
                       (model-parts->batches :forage-nodes (game-meshes g)
                         (loop for n in nodes append
                               (gear-node-model (mat4-translation (terrain-point terrain (third n) (fourth n)))
                                                0f0 (second n) (gear-color (second n))))
                         :outline 1.3f0 :surfaces (game-surfaces g))))))
      (setf *r19-resource-cache* cache)
      (let ((delta (* .12f0 (sin (* time 2f0)))) (lift (* .09f0 (sin (* time 3f0)))))
        (loop for b in (second cache)
              collect (cond
                        ((eq (batch-material b) :glow)
                         (let ((d (copy-seq (batch-data b))))
                           (loop for i from 13 below (length d) by 24 do (incf (aref d i) lift))
                           (batch-with b :data d)))
                        ((eq (mesh-data-key (batch-mesh b)) :leaf)
                         (batch-with b :data (r19-rotate-y-packed (copy-seq (batch-data b)) delta)))
                        (t b)))))))

(defun witness-batches (g)
  (unless (or (side-trip-p g) (pilgrimage-p (game-world g)))
    (let* ((p (player-pos (game-player g))) (terrain (game-terrain g)) (time (game-time g))
           (ids (loop for id in '(:bell :first :second :altar)
                      when (< (xz-distance p (witness-position id)) 70f0) collect id))
           (key (list terrain (game-meshes g) (game-surfaces g) ids))
           (cache (r19-passive-cache *r19-witness-cache* key
                   (lambda ()
                     (model-parts->batches :witness-sites (game-meshes g)
                       (loop for id in ids for q = (witness-position id)
                             append (let ((root (mat4-translation (terrain-point terrain (v3-x q) (v3-z q)))))
                                      (if (eq id :altar) (bell-court-model root 0f0)
                                          (witness-marker root 0f0 (if (eq id :bell) :bell :record)))))
                       :outline 1.8f0 :surfaces (game-surfaces g))))))
      (setf *r19-witness-cache* cache)
      (let ((pulse (sin time)))
        (loop for b in (second cache)
              collect (if (eq (batch-material b) :glow)
                          (let ((d (copy-seq (batch-data b))))
                            (loop for i from 20 below (length d) by 24
                                  for base = (aref d i)
                                  do (setf (aref d i) (+ base (* (if (< base .46f0) .22f0 .25f0) pulse))))
                            (batch-with b :data d))
                          b))))))
