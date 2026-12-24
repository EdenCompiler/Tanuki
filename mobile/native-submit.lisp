;;;; R19 native GLES dispatch packet.
;;;; This function is built by ECL's native compiler only; portable Lisp
;;;; falls back to ordinary draw-batch calls. No shaders or models change.
(in-package :leaf-gl)

(defun r33-native-submit (commands params count bind-vao draw-elements uniform-float location)
  (declare (type (simple-array (unsigned-byte 32) (*)) commands)
           (type (simple-array single-float (*)) params) (type fixnum count location))
  ;; The compiler emits one bounded native loop over pinned Lisp vectors.
  ;; The three function pointers originate from the current GLES library.
  ;; Each record is VAO, element count, instance count, index type. No pointer escapes.
  (ffi:c-inline (commands params count bind-vao draw-elements uniform-float location)
    (:object :object :int :pointer-void :pointer-void :pointer-void :int) :void
    "{
       const ecl_uint32_t *cmd=(#0)->vector.self.b32;
       const float *values=(#1)->vector.self.sf;
       void (*bind_vao)(unsigned int)=(void (*)(unsigned int))#3;
       void (*draw_elements)(unsigned int,int,unsigned int,const void*,int) =
           (void (*)(unsigned int,int,unsigned int,const void*,int))#4;
       void (*uniform_float)(int,float)=(void (*)(int,float))#5;
       float prior=0.0f;
       for(int i=0;i<#2;i++){
         if(#6>=0 && (i==0 || prior!=values[i])) {
           prior=values[i]; uniform_float(#6,prior);
         }
         const ecl_uint32_t *record=cmd+4*i;
         bind_vao((unsigned int)record[0]);
         draw_elements(0x0004,(int)record[1],record[3],0,(int)record[2]);
       }
     }"
    :one-liner nil))
