/*
 * Small random STRIPS tasks with all states enumerated.
 */

#ifndef TEST_RAND_TASK_H
#define TEST_RAND_TASK_H

#include <pddl/pddl.h>

/** Limits on the size of random tasks */
#define RAND_TASK_MAX_FACTS 9
#define RAND_TASK_MAX_STATES (1 << RAND_TASK_MAX_FACTS)
#define RAND_TASK_MAX_GROUPS 4
#define RAND_TASK_MAX_OPS 10

/** Kind of the random task */
enum rand_task_kind {
    /** Facts are partitioned into groups so that at most one fact from each
     *  group is true in any reachable state. */
    RAND_TASK_STRIPS,
    /** As RAND_TASK_STRIPS, but exactly one fact from each group is true in
     *  any reachable state, i.e., it is an FDR task with a variable for each
     *  group. */
    RAND_TASK_FDR
};
typedef enum rand_task_kind rand_task_kind_t;

/** Operator with sets of facts represented as bit masks. Deleted facts are
 *  deleted before the added facts are added. */
struct rand_task_op {
    int pre;
    int add;
    int del;
};
typedef struct rand_task_op rand_task_op_t;

/** Random task. States and sets of facts are represented as bit masks, and
 *  states are used as indexes to .reachable and .alive. */
struct rand_task {
    rand_task_kind_t kind;
    int fact_size;
    int group_size;
    int group[RAND_TASK_MAX_GROUPS];
    int op_size;
    rand_task_op_t op[RAND_TASK_MAX_OPS];
    int init;
    int goal;
    /** States reachable from the initial state */
    pddl_bool_t reachable[RAND_TASK_MAX_STATES];
    /** Reachable states from which the goal is reachable */
    pddl_bool_t alive[RAND_TASK_MAX_STATES];
    pddl_bool_t is_solvable;

    /** The same task, operators are named by their IDs */
    pddl_strips_t strips;
    /** Groups with exactly-one flags set according to .reachable and .alive */
    pddl_mgroups_t mgroup;
    /** True if the task is solvable and some of its mutex groups are
     *  exactly-one only in alive states */
    pddl_bool_t has_alive_only_mgroup;
};
typedef struct rand_task rand_task_t;

/** Generates a random task */
void randTaskInit(rand_task_t *t, rand_task_kind_t kind, pddl_rand_t *rnd);
void randTaskFree(rand_task_t *t);

/** Initializes FDR with the task T, which must be of the kind RAND_TASK_FDR.
 *  Facts (by global IDs) and operators have the same IDs as in T. */
void randTaskInitFDR(const rand_task_t *t, pddl_fdr_t *fdr);

pddl_bool_t randTaskOpIsApplicable(const rand_task_op_t *op, int state);
int randTaskOpApply(const rand_task_op_t *op, int state);

/** Converts between sets of facts and bit masks. Facts are added to SET. */
void randTaskMaskToISet(int mask, pddl_iset_t *set);
int randTaskISetToMask(const pddl_iset_t *set);

/** Selects a random subset of all pairs of facts and facts that are not in any
 *  state from STATES, which is either T->reachable or T->alive. Each of them is
 *  added to MUTEX or UNREACHABLE_FACT with the probability PROB. */
void randTaskSelectMutex(const rand_task_t *t,
                         const pddl_bool_t *states,
                         double prob,
                         pddl_rand_t *rnd,
                         pddl_mutex_pairs_t *mutex,
                         pddl_iset_t *unreachable_fact);

/** Asserts that no state from STATES, which is either T->reachable or T->alive,
 *  contains a pair from MUTEX or a fact from UNREACHABLE_FACT. */
void randTaskCheckMutex(const rand_task_t *t,
                        const pddl_bool_t *states,
                        const pddl_mutex_pairs_t *mutex,
                        const pddl_iset_t *unreachable_fact);

#endif /* TEST_RAND_TASK_H */
