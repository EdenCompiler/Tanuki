(asdf:defsystem :leaf-mobile
  :description "Leaf mobile input adapter and touch controls"
  :depends-on (:leaf)
  :serial t :pathname "leaf-mobile/"
  :components ((:file "touch")))
(asdf:defsystem :leaf-mobile/android
  :description "Android NativeActivity EGL lifecycle backend"
  :depends-on (:leaf-mobile :leaf-gl :cffi)
  :serial t :pathname "leaf-mobile/"
  :components ((:file "android")))
