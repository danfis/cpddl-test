#include "test.h"
#include "context.h"
#include <assert.h>
#include <pddl/fdr_state_sampler.h>

/** Number of states sampled by random walks, besides the initial state */
#define NUM_WALK_STATES 20
/** Seed of the random walks */
#define WALK_SEED 20261218u
/** Maximal length of a random walk over STRIPS states */
#define STRIPS_WALK_MAX_STEPS 30

/** Sampled FDR states, the first one is the initial state */
struct fdr_states {
    int **state;
    int size;
};
typedef struct fdr_states fdr_states_t;

/** Sampled STRIPS states, the first one is the initial state */
struct strips_states {
    pddl_iset_t *state;
    int size;
};
typedef struct strips_states strips_states_t;

/**
 * Samples the initial state of C.fdr and NUM_WALK_STATES states from
 * random walks with a fixed seed.
 */
static void fdrStatesInit(fdr_states_t *st)
{
    const pddl_fdr_t *fdr = &C.fdr;
    int var_size = fdr->var.var_size;
    st->size = NUM_WALK_STATES + 1;
    st->state = calloc(st->size, sizeof(int *));
    for (int i = 0; i < st->size; ++i)
        st->state[i] = calloc(var_size > 0 ? var_size : 1, sizeof(int));
    memcpy(st->state[0], fdr->init, sizeof(int) * var_size);

    // The length of the walks is derived from h^FF of the initial state
    pddl_hff_t hff;
    int ret = pddlHFFInitFDR(&hff, fdr, &C.err);
    assert(ret == 0);
    int hinit = pddlHFFFDR(&hff, fdr->init, &fdr->var, NULL, NULL);
    pddlHFFFree(&hff);
    int max_steps = 10;
    if (hinit != PDDL_COST_DEAD_END)
        max_steps = pddlFDRStateSamplerComputeMaxStepsFromHeurInit(fdr, hinit);

    pddl_fdr_state_sampler_t sampler;
    pddlFDRStateSamplerInitRandomWalk(&sampler, fdr, WALK_SEED, max_steps,
                                      &C.err);
    for (int i = 1; i < st->size; ++i)
        pddlFDRStateSamplerNext(&sampler, st->state[i]);
    pddlFDRStateSamplerFree(&sampler);
}

static void fdrStatesFree(fdr_states_t *st)
{
    for (int i = 0; i < st->size; ++i)
        free(st->state[i]);
    free(st->state);
}

/**
 * Samples the initial state of C.strips and NUM_WALK_STATES states from
 * random walks with a fixed seed. Every walk starts in the initial state
 * and has a random length of at most STRIPS_WALK_MAX_STEPS steps; it ends
 * early if no operator is applicable.
 */
static void stripsStatesInit(strips_states_t *st)
{
    const pddl_strips_t *strips = &C.strips;
    st->size = NUM_WALK_STATES + 1;
    st->state = calloc(st->size, sizeof(pddl_iset_t));
    for (int i = 0; i < st->size; ++i)
        pddlISetInit(st->state + i);
    pddlISetUnion(st->state + 0, &strips->init);

    pddl_rand_t rnd;
    pddlRandInit(&rnd, WALK_SEED);
    PDDL_IVEC(app_ops);
    PDDL_ISET(next);
    for (int i = 1; i < st->size; ++i){
        pddl_iset_t *state = st->state + i;
        pddlISetUnion(state, &strips->init);
        int num_steps = pddlRandInt(&rnd) % (STRIPS_WALK_MAX_STEPS + 1);
        for (int step = 0; step < num_steps; ++step){
            pddlIVecClear(&app_ops);
            for (int op_id = 0; op_id < strips->op.op_size; ++op_id){
                if (pddlISetIsSubset(&strips->op.op[op_id]->pre, state))
                    pddlIVecPush(&app_ops, op_id);
            }
            if (pddlIVecSize(&app_ops) == 0)
                break;
            int which = pddlRandInt(&rnd) % pddlIVecSize(&app_ops);
            const pddl_strips_op_t *op;
            op = strips->op.op[pddlIVecGet(&app_ops, which)];
            pddlISetClear(&next);
            pddlStripsOpApplyOnState(op, state, &next);
            pddlISetClear(state);
            pddlISetUnion(state, &next);
        }
    }
    pddlIVecFree(&app_ops);
    pddlISetFree(&next);
}

static void stripsStatesFree(strips_states_t *st)
{
    for (int i = 0; i < st->size; ++i)
        pddlISetFree(st->state + i);
    free(st->state);
}

/**
 * Returns true if PLAN is a relaxed plan of STRIPS from STATE, i.e., if
 * the operators are applicable in sequence when delete effects are
 * ignored and the goal is reached at the end.
 */
static pddl_bool_t isRelaxedPlanStrips(const pddl_strips_t *strips,
                                       const pddl_iset_t *state,
                                       const pddl_ivec_t *plan)
{
    PDDL_ISET(reached);
    pddlISetUnion(&reached, state);
    pddl_bool_t ok = pddl_true;
    PDDL_IVEC_FOR_EACH(plan, op_id){
        const pddl_strips_op_t *op = strips->op.op[op_id];
        if (!pddlISetIsSubset(&op->pre, &reached)){
            ok = pddl_false;
            break;
        }
        pddlISetUnion(&reached, &op->add_eff);
    }
    if (ok && !pddlISetIsSubset(&strips->goal, &reached))
        ok = pddl_false;
    pddlISetFree(&reached);
    return ok;
}

/** h^FF, h^max and h^add over either C.fdr or C.strips */
struct hff_test {
    /** True for C.fdr, false for C.strips */
    pddl_bool_t is_fdr;
    fdr_states_t fdr_states;
    strips_states_t strips_states;
    /** Number of states */
    int state_size;
    pddl_hff_t hff;
    pddl_hmax_t hmax;
    pddl_hadd_t hadd;
    /** h^FF values of the first evaluation of each state */
    int *h;
    /** Relaxed plans of the first evaluation of each state */
    pddl_ivec_t *plan;
    /** Sets of operators of the relaxed plans of the first evaluation */
    pddl_iset_t *plan_set;
};
typedef struct hff_test hff_test_t;

static void hffTestInit(hff_test_t *t, pddl_bool_t is_fdr)
{
    memset(t, 0, sizeof(*t));
    t->is_fdr = is_fdr;
    int ret;
    if (is_fdr){
        fdrStatesInit(&t->fdr_states);
        t->state_size = t->fdr_states.size;
        ret = pddlHFFInitFDR(&t->hff, &C.fdr, &C.err);
        assert(ret == 0);
        ret = pddlHMaxInit(&t->hmax, &C.fdr, &C.err);
        assert(ret == 0);
        ret = pddlHAddInit(&t->hadd, &C.fdr, &C.err);
        assert(ret == 0);
    }else{
        stripsStatesInit(&t->strips_states);
        t->state_size = t->strips_states.size;
        ret = pddlHFFInitStrips(&t->hff, &C.strips, &C.err);
        assert(ret == 0);
        ret = pddlHMaxInitStrips(&t->hmax, &C.strips, &C.err);
        assert(ret == 0);
        ret = pddlHAddInitStrips(&t->hadd, &C.strips, &C.err);
        assert(ret == 0);
    }
    t->h = calloc(t->state_size, sizeof(int));
    t->plan = calloc(t->state_size, sizeof(pddl_ivec_t));
    t->plan_set = calloc(t->state_size, sizeof(pddl_iset_t));
    for (int i = 0; i < t->state_size; ++i){
        pddlIVecInit(t->plan + i);
        pddlISetInit(t->plan_set + i);
    }
}

static void hffTestFree(hff_test_t *t)
{
    if (t->is_fdr){
        fdrStatesFree(&t->fdr_states);
    }else{
        stripsStatesFree(&t->strips_states);
    }
    pddlHFFFree(&t->hff);
    pddlHMaxFree(&t->hmax);
    pddlHAddFree(&t->hadd);
    for (int i = 0; i < t->state_size; ++i){
        pddlIVecFree(t->plan + i);
        pddlISetFree(t->plan_set + i);
    }
    free(t->h);
    free(t->plan);
    free(t->plan_set);
}

static int evalHFF(hff_test_t *t, int si, pddl_ivec_t *plan,
                   pddl_iset_t *plan_set)
{
    if (t->is_fdr){
        return pddlHFFFDR(&t->hff, t->fdr_states.state[si], &C.fdr.var,
                          plan, plan_set);
    }else{
        return pddlHFFStrips(&t->hff, t->strips_states.state + si,
                             plan, plan_set);
    }
}

static int evalHMax(hff_test_t *t, int si)
{
    if (t->is_fdr){
        return pddlHMax(&t->hmax, t->fdr_states.state[si], &C.fdr.var);
    }else{
        return pddlHMaxStrips(&t->hmax, t->strips_states.state + si);
    }
}

static int evalHAdd(hff_test_t *t, int si)
{
    if (t->is_fdr){
        return pddlHAdd(&t->hadd, t->fdr_states.state[si], &C.fdr.var);
    }else{
        return pddlHAddStrips(&t->hadd, t->strips_states.state + si);
    }
}

static pddl_bool_t isGoal(const hff_test_t *t, int si)
{
    if (t->is_fdr){
        return pddlFDRPartStateIsConsistentWithState(&C.fdr.goal,
                                                     t->fdr_states.state[si]);
    }else{
        return pddlISetIsSubset(&C.strips.goal, t->strips_states.state + si);
    }
}

static pddl_bool_t isRelaxedPlan(const hff_test_t *t, int si,
                                 const pddl_ivec_t *plan)
{
    if (t->is_fdr){
        return pddlFDRIsRelaxedPlan(&C.fdr, t->fdr_states.state[si], plan,
                                    &C.err);
    }else{
        return isRelaxedPlanStrips(&C.strips, t->strips_states.state + si,
                                   plan);
    }
}

static int opCost(const hff_test_t *t, int op_id)
{
    if (t->is_fdr)
        return C.fdr.op.op[op_id]->cost;
    return C.strips.op.op[op_id]->cost;
}

static int opSize(const hff_test_t *t)
{
    if (t->is_fdr)
        return C.fdr.op.op_size;
    return C.strips.op.op_size;
}

/** Fills PLAN and PLAN_SET with garbage */
static void fillGarbage(const hff_test_t *t,
                        pddl_ivec_t *plan,
                        pddl_iset_t *plan_set)
{
    pddlIVecClear(plan);
    pddlISetClear(plan_set);
    int op_size = opSize(t);
    for (int i = 0; i < 3 && i < op_size; ++i){
        pddlIVecPush(plan, op_size - 1 - i);
        pddlIVecPush(plan, op_size - 1 - i);
        pddlISetAdd(plan_set, i);
    }
    pddlIVecPush(plan, -1);
    pddlISetAdd(plan_set, op_size + 5);
}

/**
 * Checks h^FF on the state SI, and stores its h-value, relaxed plan and
 * plan set into T.
 */
static void checkState(hff_test_t *t, int si)
{
    PDDL_IVEC(plan);
    PDDL_ISET(plan_set);
    PDDL_IVEC(plan2);
    PDDL_ISET(plan_set2);

    int h = evalHFF(t, si, &plan, &plan_set);
    int hmax = evalHMax(t, si);
    int hadd = evalHAdd(t, si);

    // Dead end iff h^max is a dead end, and then the outputs are empty
    assert((h == PDDL_COST_DEAD_END) == (hmax == PDDL_COST_DEAD_END));
    assert((h == PDDL_COST_DEAD_END) == (hadd == PDDL_COST_DEAD_END));
    if (h == PDDL_COST_DEAD_END){
        assert(pddlIVecSize(&plan) == 0);
        assert(pddlISetSize(&plan_set) == 0);
    }else{
        assert(hmax <= h);
        assert(h <= hadd);
        assert(isRelaxedPlan(t, si, &plan));
    }

    // The goal holds => h == 0 and the plan is empty
    if (isGoal(t, si)){
        assert(h == 0);
        assert(pddlIVecSize(&plan) == 0);
        assert(pddlISetSize(&plan_set) == 0);
    }

    // h == sum of costs over plan; plan has no duplicates and plan_set
    // contains exactly the operators of plan
    PDDL_ISET(plan_ops);
    int cost = 0;
    PDDL_IVEC_FOR_EACH(&plan, op_id){
        assert(op_id >= 0 && op_id < opSize(t));
        assert(!pddlISetIn(op_id, &plan_ops));
        pddlISetAdd(&plan_ops, op_id);
        cost = pddlSumSat(cost, opCost(t, op_id));
    }
    assert(pddlISetEq(&plan_ops, &plan_set));
    pddlISetFree(&plan_ops);
    if (h != PDDL_COST_DEAD_END)
        assert(h == cost);

    // All combinations of NULL/non-NULL outputs give the same results
    int h2 = evalHFF(t, si, NULL, NULL);
    assert(h2 == h);
    h2 = evalHFF(t, si, &plan2, NULL);
    assert(h2 == h);
    assert(pddlIVecEq(&plan2, &plan));
    h2 = evalHFF(t, si, NULL, &plan_set2);
    assert(h2 == h);
    assert(pddlISetEq(&plan_set2, &plan_set));

    // The outputs are emptied first
    fillGarbage(t, &plan2, &plan_set2);
    h2 = evalHFF(t, si, &plan2, &plan_set2);
    assert(h2 == h);
    assert(pddlIVecEq(&plan2, &plan));
    assert(pddlISetEq(&plan_set2, &plan_set));

    fillGarbage(t, &plan2, &plan_set2);
    h2 = evalHFF(t, si, &plan2, NULL);
    assert(h2 == h);
    assert(pddlIVecEq(&plan2, &plan));

    fillGarbage(t, &plan2, &plan_set2);
    h2 = evalHFF(t, si, NULL, &plan_set2);
    assert(h2 == h);
    assert(pddlISetEq(&plan_set2, &plan_set));

    if (si == 0){
        fprintf(stdout, "heur-ff: %d\n", h);
        fprintf(stdout, "heur-max: %d\n", hmax);
        fprintf(stdout, "heur-add: %d\n", hadd);
    }

    t->h[si] = h;
    pddlIVecClear(t->plan + si);
    pddlIVecAppendVec(t->plan + si, &plan);
    pddlISetClear(t->plan_set + si);
    pddlISetUnion(t->plan_set + si, &plan_set);

    pddlIVecFree(&plan);
    pddlISetFree(&plan_set);
    pddlIVecFree(&plan2);
    pddlISetFree(&plan_set2);
}

/**
 * Checks all states, and then evaluates all of them once more and checks
 * that the results are identical to the first evaluation.
 */
static void runHFFTest(pddl_bool_t is_fdr)
{
    hff_test_t t;
    hffTestInit(&t, is_fdr);
    for (int si = 0; si < t.state_size; ++si)
        checkState(&t, si);

    PDDL_IVEC(plan);
    PDDL_ISET(plan_set);
    for (int si = t.state_size - 1; si >= 0; --si){
        int h = evalHFF(&t, si, &plan, &plan_set);
        assert(h == t.h[si]);
        assert(pddlIVecEq(&plan, t.plan + si));
        assert(pddlISetEq(&plan_set, t.plan_set + si));
    }
    pddlIVecFree(&plan);
    pddlISetFree(&plan_set);
    hffTestFree(&t);
}

/*
 * h^FF over STRIPS on the initial state and on random-walk states: the
 * relaxed plan is valid, consistent with the plan set and the h-value,
 * bounded by h^max and h^add, and independent of which outputs are
 * requested, of their previous content, and of previous calls.
 */
TEST(hff_strips, fdr)
{
    runHFFTest(pddl_false);
}

/*
 * The same as hff_strips, over FDR.
 */
TEST(hff_fdr, fdr)
{
    runHFFTest(pddl_true);
}

/** Heuristics that need no LP solver, for the test heur_pref_ops */
static pddl_heur_t *createHeur(int i, pddl_bool_t *is_hff)
{
    *is_hff = pddl_false;
    switch (i){
    case 0:
        return pddlHeurBlind();
    case 1:
        return pddlHeurDeadEnd();
    case 2:
        return pddlHeurHMax(&C.fdr, &C.err);
    case 3:
        return pddlHeurHAdd(&C.fdr, &C.err);
    case 4:
        *is_hff = pddl_true;
        return pddlHeurHFF(&C.fdr, &C.err);
    case 5:
        return pddlHeurLMCut(&C.fdr, &C.err);
    case 6:
        return pddlHeurGoalCount(&C.fdr, NULL, &C.err);
    }
    return NULL;
}

/*
 * pddlHeurEstimatePrefOps() on random-walk states: only h^FF provides
 * preferred operators; the value equals pddlHeurEstimate(); preferred
 * operators of h^FF are exactly the operators of its relaxed plan, and
 * they exist iff the state is neither a dead end nor a goal state; the
 * cache of h-values does not change them.
 */
TEST(heur_pref_ops, fdr)
{
    fdr_states_t st;
    fdrStatesInit(&st);

    pddl_hff_t hff;
    int ret = pddlHFFInitFDR(&hff, &C.fdr, &C.err);
    assert(ret == 0);

    PDDL_ISET(pref_ops);
    PDDL_ISET(pref_ops2);
    PDDL_ISET(plan_set);
    pddl_heur_t *heur;
    pddl_bool_t is_hff;
    for (int hi = 0; (heur = createHeur(hi, &is_hff)) != NULL; ++hi){
        assert(pddlHeurProvidesPrefOps(heur) == is_hff);
        for (int si = 0; si < st.size; ++si){
            const int *state = st.state[si];
            pddlISetAdd(&pref_ops, 0);
            pddlISetAdd(&pref_ops, C.fdr.op.op_size + 3);
            int h = pddlHeurEstimate(heur, PDDL_NO_STATE_ID, state);
            int h2 = pddlHeurEstimatePrefOps(heur, PDDL_NO_STATE_ID, state,
                                             &pref_ops);
            assert(h == h2);
            if (!is_hff){
                assert(pddlISetSize(&pref_ops) == 0);
                continue;
            }

            int hff_h = pddlHFFFDR(&hff, state, &C.fdr.var, NULL, &plan_set);
            assert(hff_h == h);
            assert(pddlISetEq(&pref_ops, &plan_set));
            pddl_bool_t is_goal;
            is_goal = pddlFDRPartStateIsConsistentWithState(&C.fdr.goal,
                                                            state);
            assert((pddlISetSize(&pref_ops) > 0)
                    == (h != PDDL_COST_DEAD_END && !is_goal));
        }
        pddlHeurDel(heur);
    }

    // Cache: the state ID si identifies the state st.state[si]
    heur = pddlHeurHFF(&C.fdr, &C.err);
    assert(heur != NULL);
    for (int si = 0; si < st.size; ++si){
        const int *state = st.state[si];
        int h = pddlHeurEstimate(heur, si, state);
        pddlISetAdd(&pref_ops, C.fdr.op.op_size + 3);
        int h2 = pddlHeurEstimatePrefOps(heur, si, state, &pref_ops);
        assert(h2 == h);
        int h3 = pddlHeurEstimatePrefOps(heur, PDDL_NO_STATE_ID, state,
                                         &pref_ops2);
        assert(h3 == h);
        assert(pddlISetEq(&pref_ops, &pref_ops2));
        // The h-value stays cached
        int h4 = pddlHeurEstimate(heur, si, state);
        assert(h4 == h);
    }
    pddlHeurDel(heur);

    pddlISetFree(&pref_ops);
    pddlISetFree(&pref_ops2);
    pddlISetFree(&plan_set);
    pddlHFFFree(&hff);
    fdrStatesFree(&st);
}
