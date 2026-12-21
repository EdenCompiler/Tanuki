;;;; Exercise the *actual emitted AArch64 launcher* under qemu-user with
;;;; strict ABI mocks. This is not a device/GLES test: it detects corrupt
;;;; pointer offsets, asset order, loading-card buffer and runtime handoff.
(in-package :cl-user)
(defparameter *bootstrap-mock-assembly*
".text
.global _start
_start:
  adrp x0,test_app
  add x0,x0,:lo12:test_app
  bl android_main
  adrp x0,test_state
  add x0,x0,:lo12:test_state
  ldr w1,[x0]
  cmp w1,#4
  b.ne bad
  ldr w1,[x0,#4]
  cmp w1,#2
  b.ne bad
  ldr w1,[x0,#8]
  cmp w1,#0
  b.ne bad
  mov w0,#0
  b finish
bad:
  mov w0,#97
finish:
  mov x8,#93
  svc #0
.global chdir,setenv,snprintf,unlink
chdir:
setenv:
snprintf:
unlink:
  mov x0,#0
  ret
.global open,read,write,close,pthread_attr_setstacksize,__real_pthread_create
open:
  cbz w1,missing_marker
  mov w0,#8
  ret
missing_marker:
  mov w0,#-1
  ret
read:
  mov x0,#0
  ret
write:
  mov x0,x2
  ret
close:
  mov w0,#0
  ret
pthread_attr_setstacksize:
  mov w0,#0
  ret
__real_pthread_create:
  mov w0,#0
  ret
.global AAssetManager_open
AAssetManager_open:
  adrp x2,test_manager
  add x2,x2,:lo12:test_manager
  cmp x0,x2
  b.ne bad
  adrp x3,test_state
  add x3,x3,:lo12:test_state
  ldr w4,[x3]
  ldrb w5,[x1]
  cbnz w4,check_second
  cmp w5,#104
  b.ne bad
  b mark_asset
check_second:
  cmp w4,#1
  b.ne check_third
  cmp w5,#115
  b.ne bad
  ldrb w5,[x1,#1]
  cmp w5,#99
  b.ne bad
  b mark_asset
check_third:
  cmp w4,#2
  b.ne check_fourth
  cmp w5,#99
  b.ne bad
  b mark_asset
check_fourth:
  cmp w4,#3
  b.ne bad
  cmp w5,#115
  b.ne bad
  ldrb w5,[x1,#1]
  cmp w5,#116
  b.ne bad
mark_asset:
  add w4,w4,#1
  str w4,[x3]
  mov x0,#1
  ret
.global AAsset_getBuffer,AAsset_getLength64,AAsset_close
AAsset_getBuffer:
  adrp x0,test_content
  add x0,x0,:lo12:test_content
  ret
AAsset_getLength64:
  mov x0,#4
  ret
AAsset_close:
  ret
.global fopen,fwrite,fclose
fopen:
  mov x0,#1
  ret
fwrite:
  cmp x1,#1
  b.ne bad
  cmp x2,#4
  b.ne bad
  mov x0,x2
  ret
fclose:
  mov x0,#0
  ret
.global cl_boot,ecl_init_module,init_lib_ASDF,ecl_make_constant_base_string,si_string_to_object,cl_eval,cl_shutdown
cl_boot:
  cmp w0,#1
  b.ne bad
  mov w0,#1
  ret
ecl_init_module:
  cbnz x0,bad
  cbz x1,bad
  adrp x0,test_state
  add x0,x0,:lo12:test_state
  ldr w1,[x0,#4]
  cmp w1,#1
  b.ne bad
  ret
init_lib_ASDF:
  ret
ecl_make_constant_base_string:
  cbz x0,bad
  ret
si_string_to_object:
  mov x0,x1
  ret
cl_eval:
  cbz x0,bad
  ldrb w1,[x0]
  cmp w1,#40
  b.ne bad
  adrp x0,test_state
  add x0,x0,:lo12:test_state
  ldr w1,[x0,#4]
  add w1,w1,#1
  str w1,[x0,#4]
  ret
cl_shutdown:
  ret
.global access
access:
  mov x0,#-1
  ret
.global __android_log_write
__android_log_write:
  b bad
.global ALooper_pollOnce
ALooper_pollOnce:
  mov w0,#-3
  ret
.global ANativeWindow_setBuffersGeometry,ANativeWindow_lock,ANativeWindow_unlockAndPost
ANativeWindow_setBuffersGeometry:
  cmp w1,#512
  b.ne bad
  cmp w2,#288
  b.ne bad
  cmp w3,#1
  b.ne bad
  mov w0,#0
  ret
ANativeWindow_lock:
  mov w2,#512
  str w2,[x1]
  str w2,[x1,#8]
  mov w2,#288
  str w2,[x1,#4]
  adrp x2,test_pixels
  add x2,x2,:lo12:test_pixels
  str x2,[x1,#16]
  mov w0,#0
  ret
ANativeWindow_unlockAndPost:
  adrp x0,test_state
  add x0,x0,:lo12:test_state
  ldr w1,[x0,#8]
  add w1,w1,#1
  str w1,[x0,#8]
  mov w0,#0
  ret
.global memcpy
memcpy:
  cbz x2,copy_end
copy_loop:
  ldrb w3,[x1],#1
  strb w3,[x0],#1
  subs x2,x2,#1
  b.ne copy_loop
copy_end:
  ret
.data
.p2align 3
test_app:
  .quad 0,0,0,test_activity,0,0,0,0,0,test_window
  .quad 0,0,0
test_activity:
  .quad 0,0,0,0,test_dir,0,0,0,test_manager,0x12345678
test_manager: .quad 0
test_window: .quad 0
test_state: .word 0,0,0
test_dir: .asciz \"/test\"
test_content: .ascii \"game\"
.bss
.p2align 4
test_pixels: .skip 589824
")
(defun write-bootstrap-mock (file)
  (with-open-file (out file :direction :output :if-exists :supersede)
    (write-string *bootstrap-mock-assembly* out)))
