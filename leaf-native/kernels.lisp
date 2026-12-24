(in-package :leaf-native)
;; Trusted typed numeric kernels. The LLVM optimizer vectorizes across elements.
(define-kernel distance-xz (xs zs) (px pz)
  (sqrt (+ (* (- xs px) (- xs px)) (* (- zs pz) (- zs pz)))))
(define-kernel blend (a b) (weight) (+ a (* (- b a) weight)))
(define-kernel integrate (pos vel) (dt) (+ pos (* vel dt)))
(define-kernel scale-add (a b) (weight) (+ a (* b weight)))

;; Strided model vertex data: position3, normal3, UV2, colour4.
;; Emit six ordered lane results; all remaining lanes are copied by caller.
;; Normal fallback is defined for zero length, with a safe denominator.
(macrolet ((affine-kernel ()
             (let* ((xyz (loop for i below 3 collect `(lane src 12 ,i)))
                    (normal (loop for i from 3 below 6 collect `(lane src 12 ,i)))
                    (pos (loop for i below 3 collect
                           `(+ (+ (+ (* ,(first xyz) (coeff matrix ,i))
                                     (* ,(second xyz) (coeff matrix ,(+ i 4))))
                                  (* ,(third xyz) (coeff matrix ,(+ i 8))))
                               (coeff matrix ,(+ i 12)))))
                    (nr (loop for i below 3 collect
                          `(+ (+ (* ,(first normal) (coeff inverse ,(* i 4)))
                                 (* ,(second normal) (coeff inverse ,(+ 1 (* i 4)))))
                              (* ,(third normal) (coeff inverse ,(+ 2 (* i 4)))))))
                    (len `(sqrt (+ (+ (* ,(first nr) ,(first nr)) (* ,(second nr) ,(second nr)))
                                  (* ,(third nr) ,(third nr)))))
                    (den `(select-lt ,len 1f-9 1f0 ,len)))
               `(define-record-kernel affine-mesh (src matrix inverse) () 12
                    ,(append (loop for v in pos for i from 0 collect (list i v))
                             (loop for v in nr for i from 3
                                   collect (list i `(select-lt ,len 1f-9
                                                      ,(if (= i 4) 1f0 0f0)
                                                      (/ ,v ,den)))))))))
  (affine-kernel))
(macrolet ((morph-kernel ()
             `(define-record-kernel morph-accumulate (delta) (weight) 12
                 ,(loop for i below 6 collect
                     (list i `(+ (lane out 12 ,i) (* weight (lane delta 6 ,i)))))
                 :in-place t)))
  (morph-kernel))
