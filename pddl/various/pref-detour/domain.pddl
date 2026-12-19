;; Synthetic task for the searches with preferred operators: the first
;; successor of the initial state, (at l1), is a dead end, and the move to
;; it is not preferred by the lifted FF heuristic.
(define (domain pref-detour)
  (:requirements :strips :typing)
  (:types loc)
  (:predicates (at ?l - loc) (conn ?a - loc ?b - loc))

  (:action move
    :parameters (?a - loc ?b - loc)
    :precondition (and (at ?a) (conn ?a ?b))
    :effect (and (not (at ?a)) (at ?b))
  )
)
