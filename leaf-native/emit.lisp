(load "leaf-native/compiler.lisp")
(load "leaf-native/kernels.lisp")
(load "leaf-native/pack-codegen.lisp")
(leaf-native:emit-module (or (second sb-ext:*posix-argv*) "dist/native/leaf-kernels.ll"))
