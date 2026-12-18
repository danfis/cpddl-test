;; Synthetic task for the useful atoms of the lifted FF heuristic: the
;; marking of a location is a conditional effect of move, and switch is a
;; zero-cost action with an empty precondition, so its effect (on) is
;; derived already from the static facts.
(define (domain useful-atoms)
  (:requirements :strips :typing :conditional-effects :action-costs)
  (:types loc)
  (:predicates (at ?l - loc) (conn ?a - loc ?b - loc) (visited ?l - loc)
               (marked ?l - loc) (on))
  (:functions (total-cost) - number)

  (:action move
    :parameters (?a - loc ?b - loc)
    :precondition (and (at ?a) (conn ?a ?b))
    :effect (and (not (at ?a)) (at ?b) (visited ?b)
                 (when (on) (marked ?b))
                 (increase (total-cost) 1))
  )

  (:action switch
    :parameters ()
    :precondition (and)
    :effect (and (on) (increase (total-cost) 0))
  )
)
