;; SPDX-License-Identifier: GPL-3.0-only
;; Load this file first, then call (qp-demo #f) or (qp-demo #t) at the REPL.
(load "platform.scm")
(define (qp-stripe fb ms x y width height)
  (rect! fb x y width height (rgb 17 27 43))
  (rect! fb (+ x (quotient (* (- width 8) ms) 10000)) y 8 height
         (rgb 80 215 184)))
(define (qp-demo color?)
  (display "f12  space  (tick 500)  (trim 0 3000)  undo  escape  quit")
  (newline)
  (qp-run! (qp-terminal 60 18 color?) (qp-new "stripe" 10000 240 135) qp-stripe))
