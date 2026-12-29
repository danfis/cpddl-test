; The robot can hold (red) only at the left, and (blue) only at the right. So,
; both facts can never be true at the same time, and the action both can never
; be used. However, this is found only if mutex pairs from h^2 are used.
(define (domain disamb)
(:requirements :strips :typing)
(:types place)
(:constants left middle right - place)
(:predicates (at ?p - place) (connected ?p ?q - place)
    (red) (blue) (done-red) (done-blue) (done-both))

(:action move
    :parameters (?p ?q - place)
    :precondition (and (at ?p) (connected ?p ?q))
    :effect (and (not (at ?p)) (at ?q) (not (red)) (not (blue))))

(:action take-red
    :parameters ()
    :precondition (at left)
    :effect (red))

(:action take-blue
    :parameters ()
    :precondition (at right)
    :effect (blue))

(:action use-red
    :parameters ()
    :precondition (red)
    :effect (done-red))

(:action use-blue
    :parameters ()
    :precondition (blue)
    :effect (done-blue))

(:action both
    :parameters ()
    :precondition (and (red) (blue))
    :effect (and (done-red) (done-blue) (done-both)))
)
