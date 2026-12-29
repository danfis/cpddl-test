; Unsolvable task, because (red) and (blue) cannot be both true
(define (problem disamb-p02)
(:domain disamb)
(:init (at left) (connected left middle) (connected middle left)
    (connected middle right) (connected right middle))
(:goal (and (red) (blue)))
)
