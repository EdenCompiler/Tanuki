;;;; Export the shipped moon-garden example from the untouched Lisp SDK.
(require :asdf)
(pushnew (uiop:ensure-directory-pathname (first (uiop:command-line-arguments))) asdf:*central-registry* :test #'equal)
(handler-bind ((style-warning #'muffle-warning)) (asdf:load-system :tanuki))
(in-package :tanuki)
;; The shipped example nests PART declarations inside :LET; R39's macro
;; accepts :LET and PART as siblings and otherwise silently emits no parts.
;; Flatten that single wrapper to compare the original authored parameters.
(with-open-file (in (merge-pathnames "examples/mods/moon-garden/models.lisp" (uiop:ensure-directory-pathname (first (uiop:command-line-arguments)))))
  (let* ((form (read in)) (body (fourth form)))
    (assert (eq (first body) :let))
    (eval (append (subseq form 0 3) (list (subseq body 0 2)) (cddr body)))))
(with-open-file (out (second (uiop:command-line-arguments)) :direction :output :if-exists :supersede)
  (format out "/* Exported from original SDK moon-garden model, flattening its malformed :LET wrapper. */~%static const ModFixture reference[]={~%")
  (dotimes (i 9)
    (let* ((time (* .37f0 i)) (parts (garden-beacon-model (mat4-identity) time)))
      (format out "{~,8Ff,{~%" time)
      (dolist (p parts)
        (let* ((inst (model-part-inst p)) (c (draw-inst-color inst)))
          (format out "{~S,{~{~,8Ff,~}},{~{~,8Ff,~}},~,8Ff},~%" (string-downcase (symbol-name (model-part-mesh p))) (coerce (draw-inst-matrix inst) 'list) (list (v4-x c) (v4-y c) (v4-z c) (v4-w c)) (v4-x (draw-inst-params inst)))))
      (format out "}},~%")))
  (format out "};~%"))
