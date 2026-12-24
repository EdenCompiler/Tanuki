;;;; Emit an Android AArch64 pthread embedding test for the real ECL runtime.
;;;; Link with the Android NDK and libecl plus libasdf.a; run on Android or
;;;; under qemu-aarch64 with an Android bionic sysroot. ECLDIR must contain
;;;; the APK-bundled help.doc and deliberately no compiler FASL.
(in-package :cl-user)
(defparameter *ecl-runtime-test-assembly*
".text
.global main
.type main,%function
main:
 stp x29,x30,[sp,#-32]!
 mov x29,sp
 add x0,sp,#16
 mov x1,#0
 adrp x2,run_lisp
 add x2,x2,:lo12:run_lisp
 mov x3,#0
 bl pthread_create
 cbnz w0,.done
 ldr x0,[sp,#16]
 mov x1,#0
 bl pthread_join
.done:
 ldp x29,x30,[sp],#32
 ret
.type run_lisp,%function
run_lisp:
 stp x29,x30,[sp,#-48]!
 mov x29,sp
 adrp x0,starting
 add x0,x0,:lo12:starting
 bl puts
 mov x0,#0
 bl fflush
 adrp x0,program_name
 add x0,x0,:lo12:program_name
 str x0,[sp,#16]
 str xzr,[sp,#24]
 mov w0,#1
 add x1,sp,#16
 bl cl_boot
 cbz w0,.fail
 adrp x0,started
 add x0,x0,:lo12:started
 bl puts
 mov x0,#0
 bl fflush
 adrp x0,bytecodes
 add x0,x0,:lo12:bytecodes
 mov x1,#-1
 bl ecl_make_constant_base_string
 mov x1,x0
 mov w0,#1
 bl si_string_to_object
 bl cl_eval
 mov x0,#0
 adrp x1,:got:init_lib_ASDF
 ldr x1,[x1,:got_lo12:init_lib_ASDF]
 bl ecl_init_module
 adrp x0,asdf_ready
 add x0,x0,:lo12:asdf_ready
 bl puts
 mov x0,#0
 bl fflush
 adrp x0,form
 add x0,x0,:lo12:form
 mov x1,#-1
 bl ecl_make_constant_base_string
 mov x1,x0
 mov w0,#1
 bl si_string_to_object
 bl cl_eval
 adrp x0,eval_ready
 add x0,x0,:lo12:eval_ready
 bl puts
 mov x0,#0
 bl fflush
 bl cl_shutdown
 mov x0,#0
 ldp x29,x30,[sp],#48
 ret
.fail:
 mov x0,#1
 bl exit
.section .rodata
program_name: .asciz \"leaf\"
starting: .asciz \"Starting cl_boot on pthread\"
started: .asciz \"cl_boot returned\"
asdf_ready: .asciz \"ASDF module initialized\"
eval_ready: .asciz \"Lisp evaluation returned\"
bytecodes: .asciz \"(ext:install-bytecodes-compiler)\"
form: .asciz \"(progn (format t \\\"~&ECL embedded ~A ASDF ~A~%\\\" (lisp-implementation-version) (asdf:asdf-version)) (finish-output))\"
")
(defun write-ecl-runtime-test (file)
 (with-open-file (out file :direction :output :if-exists :supersede)
   (write-string *ecl-runtime-test-assembly* out)))
