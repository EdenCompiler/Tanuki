(define-mod good-minimal (:requires (core))
  (add-noun :answer "Forty-two." (lambda (ctx) 42))
  (add-word :double 1 "(DOUBLE n) twice n." (word-lambda (ctx n) (reply (* 2 n)))))
