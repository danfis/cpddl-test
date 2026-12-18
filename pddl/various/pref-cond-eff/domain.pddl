;; Synthetic task for preferred operators of the lifted search: the only
;; useful effect of move is the conditional (marked ?b), so move is
;; preferred only in the states where (on) holds.
(define (domain pref-cond-eff)
  (:requirements :strips :typing :conditional-effects)
  (:types loc)
  (:predicates (at ?l - loc) (conn ?a - loc ?b - loc) (marked ?l - loc)
               (on))

  (:action move
    :parameters (?a - loc ?b - loc)
    :precondition (and (at ?a) (conn ?a ?b))
    :effect (and (not (at ?a)) (at ?b)
                 (when (on) (marked ?b)))
  )

  (:action switch
    :parameters ()
    :precondition (and)
    :effect (on)
  )
)
