;;;; The renderer package. It uses :leaf for the data it renders and :cffi for the GPU.
(defpackage :leaf-gl
  (:use :cl :leaf)
  (:export #:open-window #:open-headless #:close-context #:context-swap #:context-poll
           #:context-should-close-p #:context-size #:gl-context
           #:clipboard-text #:set-clipboard-text
           #:make-gl-renderer #:draw-frame #:renderer-resize #:renderer-final-fbo #:renderer-stats
           #:read-framebuffer-rgb #:write-png #:render-frame-to-png
           #:run-windowed #:with-gl-float-traps-masked #:with-headless-renderer))
