(define-mod evil () (add-word :boom 0 "x" (word-lambda (ctx) (sb-ext:run-program "/bin/true" nil))))
