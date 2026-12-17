;; SPDX-License-Identifier: GPL-3.0-only
;; Platform contract. A driver supplies next-event, present and close.
;; Timing is supplied by the driver as elapsed milliseconds, never by rendering.
(define (qp-driver name next present close . painter)
  (vector name next present close #f (if (null? painter) qp-paint! (car painter))))
(define (qp-close! d)
  (if (vector-ref d 4) #f
      (begin (vector-set! d 4 #t) ((vector-ref d 3)) #t)))

;; Map a stretched display or terminal grid back to the logical framebuffer.
;; Coordinates outside the display stay outside for captured drags.
(define (qp-coordinate n size extent)
  (if (< n 0) -1 (quotient (* n size) extent)))
(define (qp-pointer fb kind x y width height)
  (and (> width 0) (> height 0)
       (list kind (qp-coordinate x (fb-width fb) width)
                  (qp-coordinate y (fb-height fb) height))))

;; Return true when a repaint is needed. Drivers send key presses once.
(define (qp-dispatch! s e)
  (let ((w (qp-desk s)))
    (and (pair? e) (list? e)
      (case (car e)
        ((redraw) #t)
        ((tick) (and (= (length e) 2) (integer? (cadr e)) (>= (cadr e) 0)
                     (let ((before (qp-time s)))
                       (qp-tick! s (cadr e)) (not (= before (qp-time s))))))
        ((key) (and (= (length e) 2)
                    (case (cadr e)
                      ((f12 space) (qp-key! s (cadr e)) #t)
                      ((escape) (ws-cancel! w) #t)
                      ((undo) (qp-undo! s))
                      (else #f))))
        ((trim) (and (= (length e) 3) (qp-trim! s (cadr e) (caddr e))))
        ((down move up)
         (and (qp-editing? s) (= (length e) 3)
              (integer? (cadr e)) (integer? (caddr e))
              (begin
                ((case (car e) ((down) ws-down!) ((move) ws-move!) (else ws-up!))
                 w (cadr e) (caddr e))
                #t)))
        (else #f)))))

;; A host with its own event loop can call qp-step! directly.
(define (qp-step! d s frame e)
  (cond ((vector-ref d 4) #f)
        ((or (eof-object? e) (equal? e '(quit)))
         (ws-cancel! (qp-desk s)) (qp-close! d) #f)
        (else
         (if (qp-dispatch! s e)
             ((vector-ref d 2) ((vector-ref d 5) s frame)) #f)
         #t)))
(define (qp-run! d s frame)
  (let loop ((event '(redraw)))
    (if (qp-step! d s frame event)
        (loop ((vector-ref d 1)))
        s)))

;; Deterministic event stream. The framebuffer is borrowed until next paint.
(define (qp-script events present)
  (qp-driver 'script
    (lambda ()
      (if (null? events) '(quit)
          (let ((event (car events))) (set! events (cdr events)) event)))
    present (lambda () #t)))
