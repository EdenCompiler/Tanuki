;;;; Leaf Audio: independent offline composition and DSP toolkit, no audio or
;;;; graphics driver required. The resulting stereo PCM can feed any backend.
(asdf:defsystem :leaf-audio
  :description "LeafScore: data-oriented music composition compiler and stereo renderer"
  :version "1.1.0" :license "MIT" :depends-on (:leaf) :serial t
  :pathname "leaf-audio/"
  :components ((:file "package") (:file "score") (:file "instruments")
               (:file "mixer") (:file "export"))
  :in-order-to ((test-op (test-op :leaf-audio/tests))))

(asdf:defsystem :leaf-audio/tests
  :depends-on (:leaf-audio :leaf)
  :pathname "leaf-audio/tests/"
  :components ((:file "compiler-tests"))
  :perform (test-op (o c) (uiop:symbol-call :leaf-audio-tests :run)))
