;; SPDX-License-Identifier: GPL-3.0-only
;; TinyScheme RGB framebuffer. Top left is (0,0). Colors are 0xRRGGBB.
;; A buffer is #(width height pixels), with contiguous row-major pixels.
(define (rgb r g b) (+ (* r 65536) (* g 256) b))
(define (fb-width fb) (vector-ref fb 0))
(define (fb-height fb) (vector-ref fb 1))
(define (fb-pixels fb) (vector-ref fb 2))

(define (make-buffer w h)
  (if (and (integer? w) (integer? h) (> w 0) (> h 0))
      (vector w h (make-vector (* w h) 0))
      #f))

(define (fb-index fb x y)
  (and (>= x 0) (< x (fb-width fb))
       (>= y 0) (< y (fb-height fb))
       (+ (* y (fb-width fb)) x)))

;; Integer coordinates only. Out-of-bounds access returns #f.
(define (pixel fb x y)
  (let ((i (fb-index fb x y)))
    (and i (vector-ref (fb-pixels fb) i))))

(define (pixel! fb x y color)
  (let ((i (fb-index fb x y)))
    (and i (begin (vector-set! (fb-pixels fb) i color) #t))))

;; Clip once per rectangle. Right and bottom edges are exclusive.
(define (rect! fb x y w h color)
  (let* ((stride (fb-width fb))
         (data (fb-pixels fb))
         (left (max 0 x))
         (right (min stride (+ x w)))
         (bottom (min (fb-height fb) (+ y h))))
    (let rows ((row (max 0 y)))
      (if (and (< row bottom) (< left right))
          (let ((base (* row stride)))
            (let span ((i (+ base left)) (end (+ base right)))
              (if (< i end)
                  (begin (vector-set! data i color)
                         (span (+ i 1) end))
                  (rows (+ row 1)))))
          fb))))

(define (clear! fb color)
  (rect! fb 0 0 (fb-width fb) (fb-height fb) color))

;; Portable P3 image output. No binary ports or graphics library needed.
(define (save-ppm fb path)
  (let ((out (open-output-file path))
        (data (fb-pixels fb)))
    (define (component n)
      (display (number->string n) out))
    (display "P3" out) (newline out)
    (component (fb-width fb)) (display " " out)
    (component (fb-height fb)) (newline out)
    (display "255" out) (newline out)
    (let loop ((i 0))
      (if (< i (vector-length data))
          (let ((c (vector-ref data i)))
            (component (quotient c 65536)) (display " " out)
            (component (modulo (quotient c 256) 256)) (display " " out)
            (component (modulo c 256)) (newline out)
            (loop (+ i 1)))
          (close-output-port out)))))
