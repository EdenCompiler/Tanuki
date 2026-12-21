;;;; png.lisp — read the framebuffer back and write a PNG, with no external libraries.
;;;; The PNG uses "stored" (uncompressed) deflate blocks: big files, tiny code, always valid.

(in-package :leaf-gl)

(declaim (type (simple-array (unsigned-byte 32) (256)) *crc-table*))
(defparameter *crc-table*
  (let ((table (make-array 256 :element-type '(unsigned-byte 32))))
    (dotimes (n 256 table)
      (let ((c n))
        (dotimes (k 8) (setf c (if (logbitp 0 c) (logxor #xEDB88320 (ash c -1)) (ash c -1))))
        (setf (aref table n) c)))))

(defun crc32 (bytes &optional (crc 0))
  (declare (type (simple-array (unsigned-byte 8) (*)) bytes) (type (unsigned-byte 32) crc) (optimize speed))
  (let ((c (logxor crc #xFFFFFFFF)))
    (declare (type (unsigned-byte 32) c))
    (loop for b across bytes
          do (setf c (logxor (aref *crc-table* (logand (logxor c b) #xFF)) (ash c -8))))
    (logxor c #xFFFFFFFF)))

(defun adler32 (bytes)
  (declare (type (simple-array (unsigned-byte 8) (*)) bytes) (optimize speed))
  (let ((a 1) (b 0))
    (declare (type (unsigned-byte 32) a b))
    (loop for byte across bytes
          do (setf a (mod (+ a byte) 65521) b (mod (+ b a) 65521)))
    (logior (ash b 16) a)))

(defun u32-bytes (n) (list (ldb (byte 8 24) n) (ldb (byte 8 16) n) (ldb (byte 8 8) n) (ldb (byte 8 0) n)))

(defun write-chunk (stream type data)
  (let ((type-bytes (map '(simple-array (unsigned-byte 8) (*)) #'char-code type)))
    (write-sequence (u32-bytes (length data)) stream)
    (write-sequence type-bytes stream)
    (write-sequence data stream)
    (write-sequence (u32-bytes (crc32 data (crc32 type-bytes))) stream)))

(defun zlib-stored (raw)
  (declare (type (simple-array (unsigned-byte 8) (*)) raw))
  (let ((out (make-array (+ 6 (length raw) (* 5 (1+ (floor (length raw) 65535)))) :element-type '(unsigned-byte 8) :fill-pointer 0)))
    (vector-push #x78 out) (vector-push #x01 out)
    (loop for start from 0 below (max 1 (length raw)) by 65535
          for end = (min (length raw) (+ start 65535))
          do (vector-push (if (>= end (length raw)) 1 0) out)
             (let ((n (- end start)))
               (vector-push (ldb (byte 8 0) n) out) (vector-push (ldb (byte 8 8) n) out)
               (vector-push (ldb (byte 8 0) (lognot n)) out) (vector-push (ldb (byte 8 8) (lognot n)) out))
             (loop for i from start below end do (vector-push (aref raw i) out)))
    (dolist (b (u32-bytes (adler32 raw))) (vector-push b out))
    (coerce out '(simple-array (unsigned-byte 8) (*)))))

(defun write-png (path rgb width height)
  "RGB: (unsigned-byte 8) array of WIDTH*HEIGHT*3, first row at the TOP."
  (let ((raw (make-array (* height (1+ (* width 3))) :element-type '(unsigned-byte 8) :initial-element 0)))
    (dotimes (y height)
      (replace raw rgb :start1 (+ (* y (1+ (* width 3))) 1) :start2 (* y width 3) :end2 (* (1+ y) width 3)))
    (with-open-file (s path :direction :output :if-exists :supersede :element-type '(unsigned-byte 8))
      (write-sequence '(137 80 78 71 13 10 26 10) s)
      (write-chunk s "IHDR" (coerce (append (u32-bytes width) (u32-bytes height) '(8 2 0 0 0)) '(simple-array (unsigned-byte 8) (*))))
      (write-chunk s "IDAT" (zlib-stored raw))
      (write-chunk s "IEND" (make-array 0 :element-type '(unsigned-byte 8))))
    path))

(defun read-framebuffer-rgb (framebuffer width height)
  "Read framebuffer into top-down RGB. GLES guarantees RGBA/UNSIGNED_BYTE readback."
  (gl-bind-framebuffer +read-framebuffer+ framebuffer)
  (gl-pixel-store-i +pack-alignment+ 1)
  (let* ((channels (if *gles* 4 3))
         (raw (make-array (* width height channels) :element-type '(unsigned-byte 8)))
         (flipped (make-array (* width height 3) :element-type '(unsigned-byte 8))))
    (cffi:with-pointer-to-vector-data (p raw)
      (gl-read-pixels 0 0 width height (if *gles* +rgba+ +rgb+) +unsigned-byte+ p))
    (dotimes (y height flipped)
      (if *gles*
          (dotimes (x width)
            (let ((src (* channels (+ x (* (- height y 1) width))))
                  (dst (* 3 (+ x (* y width)))))
              (dotimes (c 3) (setf (aref flipped (+ dst c)) (aref raw (+ src c))))))
          (replace flipped raw :start1 (* y width 3) :start2 (* (- height 1 y) width 3)
                               :end2 (* (- height y) width 3))))))
