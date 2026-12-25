/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

/*
 * Tests of the plan extraction from symbolic state spaces
 * (pddl/symbolic_plan.h) on small hand-built state spaces, i.e., without
 * running the symbolic search.
 *
 * All tests are TEST_ONCE (not per task).
 * Run with:  cd tests && make && ./test -T _ -s symbolic_plan_
 */

#include "pddl/symbolic_plan.h"
#include "pddl/symbolic_state.h"
#include "pddl/symbolic_trans.h"
#include "pddl/symbolic_constr.h"
#include "pddl/symbolic_vars.h"
#include "test.h"
#include "context.h"
#include <assert.h>
#include <string.h>

/** Values of the only variable of the task. They are also IDs of the
 *  corresponding facts. */
enum {
    VAL_INIT = 0,
    VAL_C,
    VAL_D,
    VAL_A,
    VAL_B,
    VAL_GOAL,
    VAL_SIZE
};

/** IDs of operators, named by the values they connect */
enum {
    OP_INIT_C = 0,
    OP_INIT_D,
    OP_C_A,
    OP_D_B,
    OP_A_GOAL,
    OP_B_GOAL
};

/** The task and everything needed for building its symbolic state spaces */
struct symb {
    pddl_fdr_t fdr;
    pddl_mg_strips_t mg_strips;
    pddl_mutex_pairs_t mutex;
    pddl_symbolic_vars_t vars;
    pddl_bdd_manager_t *mgr;
    pddl_symbolic_constr_t constr;
    pddl_symbolic_trans_sets_t fw_trans;
    pddl_symbolic_trans_sets_t bw_trans;
    pddl_symbolic_states_t fw;
    pddl_symbolic_states_t bw;
};
typedef struct symb symb_t;

/** Adds the operator changing the value of the variable FROM -> TO */
static void addOp(pddl_fdr_t *fdr, int id, const char *name, int cost,
                  int from, int to)
{
    assert(fdr->op.op_size == id);
    pddl_fdr_op_t *op = pddlFDROpNewEmpty();
    op->name = PDDL_STRDUP(name);
    op->cost = cost;
    pddlFDRPartStateSet(&op->pre, 0, from);
    pddlFDRPartStateSet(&op->eff, 0, to);
    pddlFDROpsAddSteal(&fdr->op, op);
}

/** Creates the task
 *
 *            1       1       10
 *         +----> C ----> A -----+
 *    INIT |                     +--> GOAL
 *         +----> D ----> B -----+
 *            1       1       1
 *
 *  and empty forward and backward state spaces. */
static void symbInit(symb_t *s)
{
    memset(s, 0, sizeof(*s));
    pddlFDRVarsAdd(&s->fdr.var, VAL_SIZE);
    s->fdr.init = PDDL_ZALLOC_ARR(int, 1);
    s->fdr.init[0] = VAL_INIT;
    pddlFDRPartStateInit(&s->fdr.goal);
    pddlFDRPartStateSet(&s->fdr.goal, 0, VAL_GOAL);
    pddlFDROpsInit(&s->fdr.op);
    addOp(&s->fdr, OP_INIT_C, "init-c", 1, VAL_INIT, VAL_C);
    addOp(&s->fdr, OP_INIT_D, "init-d", 1, VAL_INIT, VAL_D);
    addOp(&s->fdr, OP_C_A, "c-a", 1, VAL_C, VAL_A);
    addOp(&s->fdr, OP_D_B, "d-b", 1, VAL_D, VAL_B);
    addOp(&s->fdr, OP_A_GOAL, "a-goal", 10, VAL_A, VAL_GOAL);
    addOp(&s->fdr, OP_B_GOAL, "b-goal", 1, VAL_B, VAL_GOAL);

    pddlMGStripsInitFDR(&s->mg_strips, &s->fdr);
    const pddl_strips_t *strips = &s->mg_strips.strips;
    assert(strips->fact.fact_size == VAL_SIZE);
    pddlMutexPairsInitStrips(&s->mutex, strips);
    pddlMutexPairsAddMGroups(&s->mutex, &s->mg_strips.mg);

    pddlSymbolicVarsInit(&s->vars, VAL_SIZE, &s->mg_strips.mg);
    s->mgr = pddlBDDManagerNew(s->vars.bdd_var_size, 1000);
    assert(s->mgr != NULL);
    pddlSymbolicVarsInitBDD(s->mgr, &s->vars);
    pddlSymbolicConstrInit(&s->constr, &s->vars, &s->mutex, &s->mutex,
                           &s->mutex, &s->mg_strips.mg, -1, -1., &C.err);

    pddlSymbolicTransSetsInit(&s->fw_trans, &s->vars, &s->constr, strips,
                              pddl_true, pddl_true, -1, -1., NULL,
                              pddl_false, &C.err);
    pddlSymbolicTransSetsInit(&s->bw_trans, &s->vars, &s->constr, strips,
                              pddl_false, pddl_true, -1, -1., NULL,
                              pddl_false, &C.err);

    pddl_symbolic_constr_apply_t apply = { 0 };
    pddlSymbolicStatesInit(&s->fw, s->mgr, &s->fw_trans, &apply, 1, -1,
                           PDDL_SYMBOLIC_SEARCH_ORDER_OPEN_HALL_G,
                           pddl_false, &C.err);
    pddlSymbolicStatesInit(&s->bw, s->mgr, &s->bw_trans, &apply, 1, -1,
                           PDDL_SYMBOLIC_SEARCH_ORDER_OPEN_HALL_G,
                           pddl_false, &C.err);
}

static void symbFree(symb_t *s)
{
    pddlSymbolicStatesFree(&s->bw);
    pddlSymbolicStatesFree(&s->fw);
    pddlSymbolicTransSetsFree(&s->bw_trans);
    pddlSymbolicTransSetsFree(&s->fw_trans);
    pddlSymbolicConstrFree(&s->constr);
    pddlSymbolicVarsFree(&s->vars);
    pddlBDDManagerDel(s->mgr);
    pddlMutexPairsFree(&s->mutex);
    pddlMGStripsFree(&s->mg_strips);
    pddlFDRFree(&s->fdr);
}

/** Returns BDD of the set of states {VAL1, VAL2}; VAL2 may be -1 */
static pddl_bdd_t *createBDD(symb_t *s, int val1, int val2)
{
    pddl_bdd_t *bdd = pddlSymbolicVarsFactPreBDD(&s->vars, val1);
    if (val2 >= 0){
        pddl_bdd_t *bdd2 = pddlSymbolicVarsFactPreBDD(&s->vars, val2);
        pddlBDDOrUpdate(s->mgr, &bdd, bdd2);
        pddlBDDDel(s->mgr, bdd2);
    }
    return bdd;
}

/** Adds the state {VAL1, VAL2} (VAL2 may be -1) without any parent and
 *  returns its ID. */
static int addState(symb_t *s, pddl_symbolic_states_t *states,
                    int val1, int val2)
{
    pddl_bdd_t *bdd = createBDD(s, val1, val2);
    int id = pddlSymbolicStatesAddBDD(states, bdd)->id;
    pddlBDDDel(s->mgr, bdd);
    return id;
}

/** Adds the state reached from the state PARENT_ID by the transitions with
 *  the cost COST and returns its ID. Asserts that the state is
 *  {VAL1, VAL2} (VAL2 may be -1). */
static int addSuccState(symb_t *s, pddl_symbolic_states_t *states,
                        int parent_id, int cost, int val1, int val2)
{
    int trans_id = 0;
    while (trans_id < states->tr->trans_size
            && states->tr->trans[trans_id].cost.cost != cost){
        ++trans_id;
    }
    assert(trans_id < states->tr->trans_size);

    pddl_symbolic_state_t *parent = pddlSymbolicStatesGet(states, parent_id);
    pddl_cost_t g_value = parent->g_value;
    pddlCostSum(&g_value, &states->tr->trans[trans_id].cost);
    pddl_bdd_t *img = states->tr->image(states->tr->trans + trans_id,
                                        pddlSymbolicStateBDDRaw(parent), NULL);
    pddl_bdd_t *exp = createBDD(s, val1, val2);
    assert(pddlBDDEq(img, exp));
    pddlBDDDel(s->mgr, exp);

    pddl_symbolic_state_t *state = pddlSymbolicStatesAddBDD(states, img);
    pddlBDDDel(s->mgr, img);
    state->parent_id = parent_id;
    state->trans_id = trans_id;
    state->g_value = g_value;
    return state->id;
}

/*
 * pddlSymbolicPlanExtractCheapestFwBw() finds the cheapest plan even if it
 * first finds a more expensive one that goes through different states of the
 * cut between the forward and backward search.
 *
 * The forward search reaches {A, B}, the backward search meets it in the
 * state merged from {A} (cost 10) and {B} (cost 1). {A} is explored first,
 * and restricting the forward path to the states connected to A must not
 * affect the plan through B found afterwards.
 */
TEST_ONCE(symbolic_plan_cheapest_fwbw_disjoint_cut)
{
#ifndef PDDL_CUDD
    // Without CUDD, there are only stubs that always panic
    return;
#endif /* PDDL_CUDD */

    symb_t s;
    symbInit(&s);

    int fw_init = addState(&s, &s.fw, VAL_INIT, -1);
    int fw_mid = addSuccState(&s, &s.fw, fw_init, 1, VAL_C, VAL_D);
    int fw_meet = addSuccState(&s, &s.fw, fw_mid, 1, VAL_A, VAL_B);

    int bw_init = addState(&s, &s.bw, VAL_GOAL, -1);
    int bw_a = addSuccState(&s, &s.bw, bw_init, 10, VAL_A, -1);
    int bw_b = addSuccState(&s, &s.bw, bw_init, 1, VAL_B, -1);
    // Merged states are explored in the order of their IDs
    assert(bw_a < bw_b);
    int bw_meet = addState(&s, &s.bw, VAL_A, VAL_B);
    pddl_symbolic_state_t *merged = pddlSymbolicStatesGet(&s.bw, bw_meet);
    merged->parent_id = -2;
    pddlISetAdd(&merged->merge_ids, bw_a);
    pddlISetAdd(&merged->merge_ids, bw_b);
    merged->g_value = pddlSymbolicStatesGet(&s.bw, bw_b)->g_value;
    merged->is_g_value_inaccurate = pddl_true;

    PDDL_IVEC(plan);
    pddl_cost_t cost;
    int ret = pddlSymbolicPlanExtractCheapestFwBw(
                    &plan, &cost, &s.fdr, &s.fw, &s.bw,
                    pddlSymbolicStatesGet(&s.fw, fw_meet),
                    pddlSymbolicStatesGet(&s.bw, bw_meet));
    assert(ret == 0);
    assert(cost.cost == 3);
    assert(cost.zero_cost == 0);
    assert(pddlIVecSize(&plan) == 3);
    assert(pddlIVecGet(&plan, 0) == OP_INIT_D);
    assert(pddlIVecGet(&plan, 1) == OP_D_B);
    assert(pddlIVecGet(&plan, 2) == OP_B_GOAL);
    pddlIVecFree(&plan);

    symbFree(&s);
}
