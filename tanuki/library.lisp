;;;; library.lisp — the words the tanuki keeps.
;;;;
;;;; A word taught to the moon with DEFWORD lasts as long as one cast. The library makes it last longer: a word written into it
;;;; stays in a world flag (so it is saved with the game, like the spellbook), appears in the palette under MINE, and is known to
;;;; every spell cast afterwards without being defined again. An entry is (name tokens): the tokens of its (defword ...) ring,
;;;; kept as they were written so that a word can be called back onto the page and changed.

(in-package :tanuki)

(defparameter +library-limit+ 30 "How many words the library holds.")

(defun library (world) (world-flag world :library '()))

(defun library-word-name (tokens)
  "If TOKENS are one (defword name (parameters) body ...) ring, the name it gives; otherwise NIL."
  (let ((form (spell-form tokens)) (nodes (token-nodes tokens)))
    (and (consp form) (null (cdr nodes)) (eq (first form) :defword) (>= (length form) 4)
         (param-name-p (second form)) (listp (third form)) (every #'param-name-p (third form))
         (second form))))

(defun library-put (world tokens)
  "WORLD with the word that TOKENS define written into the library (a word of the same name is replaced); WORLD as it was
when TOKENS define no word or the library is full."
  (let ((name (library-word-name tokens)) (entries (library world)))
    (cond ((null name) world)
          ((find name entries :key #'first)
           (world-set-flag world :library (mapcar (lambda (e) (if (eq (first e) name) (list name (copy-list tokens)) e)) entries)))
          ((>= (length entries) +library-limit+) world)
          (t (world-set-flag world :library (append entries (list (list name (copy-list tokens)))))))))

(defun library-remove (world name)
  (world-set-flag world :library (remove name (library world) :key #'first)))

(defun library-env (entries)
  "PURE: the VM environment that already holds the words of ENTRIES."
  (fold (lambda (env entry)
          (let ((form (spell-form (second entry))))
            (destructuring-bind (name params &rest body) (rest form)
              (pmap-put env (list :word name) (list params (body-form body))))))
        (pmap-empty) entries))

(defun library-arities (entries)
  "(name . number-of-parameters) for each word of ENTRIES."
  (loop for entry in entries collect (cons (first entry) (length (third (spell-form (second entry)))))))

(defun library-palette (entries)
  "ENTRIES as palette entries (name :mine doc)."
  (loop for entry in entries
        for params = (third (spell-form (second entry)))
        collect (list (first entry) :mine
                      (format nil "Your word. Write it as a ring: (~(~A~)~{ ~(~A~)~}) with ~D thing~:P in it." (first entry) params (length params)))))
