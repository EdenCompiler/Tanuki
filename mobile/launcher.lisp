(in-package :cl-user)
;; The platform entrypoint is emitted from Lisp using the NDK's documented
;; ABI layout, checked by the build against the actual NDK header.
(defparameter *android-launcher-assembly*
".text
.p2align 2
.global android_main
.type android_main,%function
android_main:
  stp x29,x30,[sp,#-400]!
  mov x29,sp
  stp x19,x20,[sp,#16]
  stp x21,x22,[sp,#32]
  stp x23,x24,[sp,#48]
  mov x19,x0
  ldr x20,[x19,#APP_ACTIVITY]
  ldr x21,[x20,#ACTIVITY_DATA]
  cbz x21,fail
  mov x0,x21
  bl chdir
  cbnz w0,fail
  adrp x0,home
  add x0,x0,:lo12:home
  mov x1,x21
  mov w2,#1
  bl setenv
  adrp x0,locale_name
  add x0,x0,:lo12:locale_name
  adrp x1,locale_value
  add x1,x1,:lo12:locale_value
  mov w2,#1
  bl setenv
  add x0,sp,#112
  mov x1,#256
  adrp x2,dirfmt
  add x2,x2,:lo12:dirfmt
  mov x3,x21
  bl snprintf
  adrp x0,ecldir
  add x0,x0,:lo12:ecldir
  add x1,sp,#112
  mov w2,#1
  bl setenv
  adrp x0,tmpdir
  add x0,x0,:lo12:tmpdir
  mov x1,x21
  mov w2,#1
  bl setenv
  add x0,sp,#64
  mov x1,#32
  adrp x2,ptrfmt
  add x2,x2,:lo12:ptrfmt
  mov x3,x19
  bl snprintf
  adrp x0,ptrenv
  add x0,x0,:lo12:ptrenv
  add x1,sp,#64
  mov w2,#1
  bl setenv
wait_window:
  ldr w0,[x19,#APP_DESTROY]
  cbnz w0,end
  ldr x0,[x19,#APP_WINDOW]
  cbnz x0,window_ready
  mov x0,x19
  mov w1,#100
  bl leaf_pump_once
  b wait_window
window_ready:
  // A previous early process death leaves a one-byte stage marker. Display
  // that stage on the next launch, before entering the Lisp runtime.
  adrp x0,boot_stage
  add x0,x0,:lo12:boot_stage
  mov w1,#0
  bl open
  cmp w0,#0
  b.lt clean_boot
  mov w23,w0
  add x1,sp,#320
  mov x2,#1
  bl read
  mov x24,x0
  mov w0,w23
  bl close
  adrp x0,boot_stage
  add x0,x0,:lo12:boot_stage
  bl unlink
  cmp x24,#1
  b.ne clean_boot
  ldrb w1,[sp,#320]
  sub w1,w1,#48
  cmp w1,#8
  b.hi clean_boot
  add w1,w1,#10
  mov x0,x19
  bl leaf_show_card
  b fail_loop
clean_boot:
  mov w0,#48
  bl leaf_checkpoint
  mov x0,x19
  mov w1,#0
  bl leaf_show_card
  adrp x21,help_name
  add x21,x21,:lo12:help_name
extract:
  ldr x20,[x19,#APP_ACTIVITY]
  ldr x0,[x20,#ACTIVITY_ASSETS]
  cbz x0,fail
  mov x1,x21
  mov w2,#3
  bl AAssetManager_open
  cbz x0,fail
  mov x22,x0
  bl AAsset_getBuffer
  cbz x0,fail
  mov x23,x0
  mov x0,x22
  bl AAsset_getLength64
  mov x24,x0
  mov x0,x21
  adrp x1,write_mode
  add x1,x1,:lo12:write_mode
  bl fopen
  cbz x0,fail
  mov x20,x0
  mov x0,x23
  mov x1,#1
  mov x2,x24
  mov x3,x20
  bl fwrite
  cmp x0,x24
  b.ne fail
  mov x0,x20
  bl fclose
  mov x0,x22
  bl AAsset_close
  adrp x0,payload
  add x0,x0,:lo12:payload
  cmp x21,x0
  b.eq boot
  adrp x0,help_name
  add x0,x0,:lo12:help_name
  cmp x21,x0
  b.ne next_startup
  adrp x21,cache_name
  add x21,x21,:lo12:cache_name
  b extract
next_startup:
  adrp x0,cache_name
  add x0,x0,:lo12:cache_name
  cmp x21,x0
  b.ne startup_asset
  adrp x21,bundle_name
  add x21,x21,:lo12:bundle_name
  b extract
startup_asset:
  adrp x21,payload
  add x21,x21,:lo12:payload
  b extract
boot:
  mov w0,#49
  bl leaf_checkpoint
  mov x0,x19
  mov w1,#1
  bl leaf_show_card
  adrp x0,program_name
  add x0,x0,:lo12:program_name
  str x0,[sp,#96]
  str xzr,[sp,#104]
  mov w0,#1
  add x1,sp,#96
  bl cl_boot
  cbz w0,fail
  // ECL's static ASDF module compiles functions during initialization.
  // Install bytecode compiler first; otherwise ECL tries to REQUIRE CMP.
  adrp x0,bytecodes_form
  add x0,x0,:lo12:bytecodes_form
  mov x1,#-1
  bl ecl_make_constant_base_string
  mov x1,x0
  mov w0,#1
  bl si_string_to_object
  bl cl_eval
  mov w0,#50
  bl leaf_checkpoint
  mov x0,#0
  adrp x1,:got:init_lib_ASDF
  ldr x1,[x1,:got_lo12:init_lib_ASDF]
  bl ecl_init_module
  mov w0,#51
  bl leaf_checkpoint
  mov x0,x19
  mov w1,#2
  bl leaf_show_card
  adrp x0,error_file
  add x0,x0,:lo12:error_file
  bl unlink
  adrp x0,load_form
  add x0,x0,:lo12:load_form
  mov x1,#-1
  bl ecl_make_constant_base_string
  mov x1,x0
  mov w0,#1
  bl si_string_to_object
  bl cl_eval
  adrp x0,error_file
  add x0,x0,:lo12:error_file
  mov w1,#0
  bl access
  cbz w0,lisp_failure
  bl cl_shutdown
  b end
lisp_failure:
  mov x0,x19
  mov w1,#5
  bl leaf_show_card
  b fail_loop
fail:
  mov w0,#6
  adrp x1,tag
  add x1,x1,:lo12:tag
  adrp x2,failure
  add x2,x2,:lo12:failure
  bl __android_log_write
  mov x0,x19
  mov w1,#4
  bl leaf_show_card
fail_loop:
  ldr w0,[x19,#APP_DESTROY]
  cbnz w0,end
  mov x0,x19
  mov w1,#100
  bl leaf_pump_once
  b fail_loop
end:
  ldp x23,x24,[sp,#48]
  ldp x21,x22,[sp,#32]
  ldp x19,x20,[sp,#16]
  ldp x29,x30,[sp],#400
  ret
.size android_main,.-android_main

// Process one native glue event on the thread that owns the Looper.
.type leaf_pump_once,%function
leaf_pump_once:
  stp x29,x30,[sp,#-32]!
  mov x29,sp
  str xzr,[sp,#16]
  mov w0,w1
  mov x1,#0
  mov x2,#0
  add x3,sp,#16
  bl ALooper_pollOnce
  tbnz w0,#31,pump_end
  ldr x1,[sp,#16]
  cbz x1,pump_end
  ldr x0,[x1,#POLL_APP]
  ldr x3,[x1,#POLL_PROCESS]
  cbz x3,pump_end
  blr x3
pump_end:
  ldp x29,x30,[sp],#32
  ret
.size leaf_pump_once,.-leaf_pump_once

// Paint a code-generated card using the native window's CPU buffer.
// No GL context or Java class is needed to show an error during bootstrap.
.global leaf_show_card
.type leaf_show_card,%function
leaf_show_card:
  // CPU locking connects the window as a CPU producer. Do not do that in
  // a successful boot: EGL must be the first producer of the same surface.
  cmp w1,#4
  b.eq error_card
  cmp w1,#5
  b.eq error_card
  cmp w1,#10
  b.hs error_card
  ret
error_card:
  stp x29,x30,[sp,#-112]!
  mov x29,sp
  stp x19,x20,[sp,#16]
  stp x21,x22,[sp,#32]
  stp x23,x24,[sp,#48]
  ldr x19,[x0,#APP_WINDOW]
  cbz x19,card_done
  cmp w1,#18
  b.hi card_done
  adrp x20,card_table
  add x20,x20,:lo12:card_table
  // each card data record is exactly 512*288*4 bytes
  mov x21,#0x90000
  umaddl x20,w1,w21,x20
  mov x0,x19
  mov w1,#512
  mov w2,#288
  mov w3,#1
  bl ANativeWindow_setBuffersGeometry
  cbnz w0,card_done
  mov x0,x19
  add x1,sp,#64
  mov x2,#0
  bl ANativeWindow_lock
  cbnz w0,card_done
  ldr w21,[sp,#64+BUFFER_WIDTH]
  ldr w22,[sp,#64+BUFFER_HEIGHT]
  ldr w23,[sp,#64+BUFFER_STRIDE]
  ldr x24,[sp,#64+BUFFER_BITS]
  cmp w21,#512
  b.ne card_unlock
  cmp w22,#288
  b.ne card_unlock
  cmp w23,#512
  b.lt card_unlock
  lsl w23,w23,#2
card_row:
  mov x0,x24
  mov x1,x20
  mov x2,#2048
  bl memcpy
  add x20,x20,#2048
  add x24,x24,w23,uxtw
  subs w22,w22,#1
  b.ne card_row
card_unlock:
  mov x0,x19
  bl ANativeWindow_unlockAndPost
card_done:
  ldp x23,x24,[sp,#48]
  ldp x21,x22,[sp,#32]
  ldp x19,x20,[sp,#16]
  ldp x29,x30,[sp],#112
  ret
.size leaf_show_card,.-leaf_show_card

// Write a checkpoint without requiring Lisp or signal-handler allocation.
.type leaf_checkpoint,%function
leaf_checkpoint:
  stp x29,x30,[sp,#-32]!
  mov x29,sp
  strb w0,[sp,#16]
  adrp x0,boot_stage
  add x0,x0,:lo12:boot_stage
  mov w1,#0x241
  mov w2,#384
  bl open
  cmp w0,#0
  b.lt checkpoint_done
  str w0,[sp,#20]
  add x1,sp,#16
  mov x2,#1
  bl write
  ldr w0,[sp,#20]
  bl close
checkpoint_done:
  ldp x29,x30,[sp],#32
  ret
.size leaf_checkpoint,.-leaf_checkpoint

// NativeActivity's default Android pthread stack is small. Keep the same
// glue thread/Looper but request an eight-MiB stack for the embedded Lisp VM.
.global __wrap_pthread_create
.type __wrap_pthread_create,%function
__wrap_pthread_create:
  stp x29,x30,[sp,#-48]!
  mov x29,sp
  stp x0,x1,[sp,#16]
  stp x2,x3,[sp,#32]
  cbz x1,wrapped_create
  mov x0,x1
  mov x1,#0x800000
  bl pthread_attr_setstacksize
wrapped_create:
  ldp x0,x1,[sp,#16]
  ldp x2,x3,[sp,#32]
  bl __real_pthread_create
  ldp x29,x30,[sp],#48
  ret
.size __wrap_pthread_create,.-__wrap_pthread_create

.section .rodata
boot_stage: .asciz \"leaf-boot-stage.txt\"
home: .asciz \"HOME\"
ecldir: .asciz \"ECLDIR\"
tmpdir: .asciz \"TMPDIR\"
dirfmt: .asciz \"%s/\"
locale_name: .asciz \"LANG\"
locale_value: .asciz \"C.UTF-8\"
ptrenv: .asciz \"LEAF_APP_POINTER\"
ptrfmt: .asciz \"%llu\"
help_name: .asciz \"help.doc\"
cache_name: .asciz \"sculpts.bin\"
bundle_name: .asciz \"compiled.bundle\"
payload: .asciz \"startup.lisp\"
write_mode: .asciz \"wb\"
program_name: .asciz \"leaf\"
tag: .asciz \"Leaf\"
failure: .asciz \"Lisp NativeActivity bootstrap failed\"
error_file: .asciz \"leaf-error.txt\"
bytecodes_form: .asciz \"(ext:install-bytecodes-compiler)\"
load_form: .asciz \"(handler-case (load \\\"startup.lisp\\\" :external-format :utf-8) (error (e) (with-open-file (s \\\"leaf-error.txt\\\" :direction :output :if-exists :supersede) (princ e s))))\"
.p2align 4
card_table:
")
(defparameter *abi-fields*
  '(("APP_ACTIVITY" "android_app" "activity")
    ("APP_WINDOW" "android_app" "window")
    ("APP_DESTROY" "android_app" "destroyRequested")
    ("ACTIVITY_DATA" "ANativeActivity" "internalDataPath")
    ("ACTIVITY_ASSETS" "ANativeActivity" "assetManager")
    ("POLL_APP" "android_poll_source" "app")
    ("POLL_PROCESS" "android_poll_source" "process")
    ("BUFFER_WIDTH" "ANativeWindow_Buffer" "width")
    ("BUFFER_HEIGHT" "ANativeWindow_Buffer" "height")
    ("BUFFER_STRIDE" "ANativeWindow_Buffer" "stride")
    ("BUFFER_BITS" "ANativeWindow_Buffer" "bits")))
(defun layout-offset (layout struct field)
  (let ((current nil))
    (dolist (line (uiop:split-string layout :separator '(#\Newline)))
      (let* ((bar (position #\| line))
             (parts (and bar (subseq line (1+ bar))))
             (name (and parts (string-trim '(#\Space #\Tab) parts))))
        (when (and parts (>= (length parts) 7) (string= " struct " parts :end2 8))
          (setf current (subseq name 7)))
        (when (and (equal current struct) parts
                   (>= (length parts) 3) (string= "   " parts :end2 3)
                   (not (char= #\Space (char parts 3)))
                   (>= (length name) (1+ (length field)))
                   (string= field name :start2 (- (length name) (length field)))
                   (char= #\Space (char name (- (length name) (length field) 1))))
          (return-from layout-offset (parse-integer (subseq line 0 bar) :junk-allowed t)))))
    (error "Cannot find NDK ABI field ~A.~A" struct field)))
(defun write-android-launcher (file layout card-dir)
  (with-open-file (s file :direction :output :if-exists :supersede)
    (dolist (field *abi-fields*)
      (destructuring-bind (symbol struct member) field
        (format s ".equ ~A, ~D~%" symbol (layout-offset layout struct member))))
    (write-string *android-launcher-assembly* s)
    (dotimes (i 19) (format s ".incbin ~S~%" (namestring (merge-pathnames (format nil "card-~D.rgba" i) card-dir))))))
