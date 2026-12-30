/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

/*
 * Tests of the operator-potential heuristic (pddl/heur_op_pot.h and
 * pddlHeurOpPot() in pddl/heur.h).
 *
 * The tests on the tasks compare the operator potentials with those of
 * pddlSymbolicPotHeurInit() for the same configuration, and print whether
 * the heuristic is provably state-dependent. The TEST_ONCE tests use a
 * hand-built task and the goal-count potential function, which needs no
 * LP solver.
 */

#include "pddl/heur.h"
#include "pddl/symbolic_pot_heur.h"
#include "pddl/alloc.h"
#include "test.h"
#include "context.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/** Asserts that A and B hold the same values */
static void assertOpPotEq(const pddl_heur_op_pot_t *a,
                          const pddl_heur_op_pot_t *b)
{
    assert(a->is_admissible == b->is_admissible);
    assert(a->is_state_dependent == b->is_state_dependent);
    assert(a->init_h == b->init_h);
    assert(a->op_size == b->op_size);
    for (int op_id = 0; op_id < a->op_size; ++op_id)
        assert(a->op_pot[op_id] == b->op_pot[op_id]);
}

/**
 * Builds the operator-potential heuristic from CFG and asserts its values
 * against pddlHeurOpPotInit() and pddlSymbolicPotHeurInit() with the same
 * configuration, and the accessors against an ordinary heuristic (hFF).
 * Prints whether the heuristic is provably state-dependent.
 */
static void checkOpPot(const pddl_hpot_config_t *cfg)
{
    pddl_symbolic_pot_heur_t symb;
    int symb_ret = pddlSymbolicPotHeurInit(&symb, cfg->fdr, cfg->mg_strips,
                                           cfg->mutex, cfg, pddl_false,
                                           &C.err);

    pddl_heur_t *h = pddlHeurOpPot(cfg, &C.err);
    if (symb_ret != 0){
        // Both refuse the potential function, e.g., for its too low h-value
        // of the initial state
        assert(h == NULL);
        printf("refused\n");
        return;
    }
    assert(h != NULL);

    pddl_heur_op_pot_t op_pot;
    assert(pddlHeurIsOpPot(h));
    int ret = pddlHeurGetOpPot(h, &op_pot, &C.err);
    assert(ret == 0);
    assert(op_pot.op_size == cfg->fdr->op.op_size);
    assert(op_pot.op_pot != NULL || op_pot.op_size == 0);
    assert(pddlHeurIsAdmissible(h) == op_pot.is_admissible);

    // The same values as computed by the symbolic search
    assert(symb.op_size == op_pot.op_size);
    assert(op_pot.is_admissible == symb.is_admissible);
    if (symb.is_unsolvable){
        assert(op_pot.init_h == PDDL_COST_DEAD_END);
        assert(op_pot.is_state_dependent);
        for (int op_id = 0; op_id < op_pot.op_size; ++op_id)
            assert(op_pot.op_pot[op_id] == 0);
    }else{
        assert(symb.pot_size == 1);
        assert(op_pot.init_h == pddlCostVecGetCost(&symb.init_h_value, 0));
        for (int op_id = 0; op_id < op_pot.op_size; ++op_id){
            int q = pddlCostVecGetCost(&symb.op_pot[op_id], 0);
            assert(op_pot.op_pot[op_id] == q);
        }
    }
    pddlSymbolicPotHeurFree(&symb);

    // The same values as computed by pddlHeurOpPotInit() directly
    pddl_heur_op_pot_t op_pot2;
    ret = pddlHeurOpPotInit(&op_pot2, cfg, &C.err);
    assert(ret == 0);
    assertOpPotEq(&op_pot, &op_pot2);
    pddlHeurOpPotFree(&op_pot2);

    // An ordinary heuristic
    pddl_heur_t *hff = pddlHeurHFF(cfg->fdr, NULL, &C.err);
    assert(hff != NULL);
    assert(!pddlHeurIsOpPot(hff));
    pddl_heur_op_pot_t op_pot3;
    ret = pddlHeurGetOpPot(hff, &op_pot3, &C.err);
    assert(ret == -1);
    pddlErrClear(&C.err);
    pddlHeurDel(hff);

    printf("is_state_dependent: %d\n", (int)op_pot.is_state_dependent);
    pddlHeurDel(h);
}

/*
 * The goal-count potential function without disambiguation (no LP solver
 * needed): the same values as pddlSymbolicPotHeurInit() and
 * pddlHeurOpPotInit(), and the accessors.
 */
TEST(heur_op_pot_gc, fdr)
{
    if (C.fdr.has_cond_eff)
        return;
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_GOAL_COUNT_TYPE;
    opt.state.type = PDDL_HPOT_STATE_NONE;
    pddl_hpot_config_t cfg = PDDL_HPOT_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.disambiguation = pddl_false;
    cfg.op_pot = PDDL_HPOT_OP_POT_INT;
    cfg.opt = &opt;
    cfg.opt_size = 1;
    checkOpPot(&cfg);
}

static pddl_mg_strips_t mg_strips;
static pddl_mutex_pairs_t mutex;

/*
 * The potential function maximizing the h-value of the initial state,
 * with disambiguation: the same values as pddlSymbolicPotHeurInit() and
 * pddlHeurOpPotInit(), and the accessors.
 */
TEST_COND(heur_op_pot, fdr, LP)
{
    if (C.fdr.has_cond_eff)
        return;
    pddlMGStripsInitFDR(&mg_strips, &C.fdr);
    pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
    pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);
    pddlH2FwMutex(&mg_strips.strips, &mutex, &C.err);
    pddlStripsDisambiguatePres(&mg_strips.strips, &mutex, &mg_strips.mg,
                               NULL, NULL, &C.err);
    pddlStripsRemoveUselessDelEffs(&mg_strips.strips, &mutex, NULL, &C.err);

    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_STATE_TYPE;
    opt.state.type = PDDL_HPOT_STATE_INIT;
    pddl_hpot_config_t cfg = PDDL_HPOT_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.mg_strips = &mg_strips;
    cfg.mutex = &mutex;
    cfg.disambiguation = pddl_true;
    cfg.op_pot = PDDL_HPOT_OP_POT_INT;
    cfg.opt = &opt;
    cfg.opt_size = 1;
    checkOpPot(&cfg);
}

TEST_TEAR_DOWN(heur_op_pot)
{
    if (C.fdr.has_cond_eff)
        return;
    pddlMutexPairsFree(&mutex);
    pddlMGStripsFree(&mg_strips);
}


/** Terminator of (var, val) lists */
#define END -1

/** Sets the (var, val) pairs from the END-terminated list VV in PS */
static void setPartState(pddl_fdr_part_state_t *ps, const int *vv)
{
    for (int i = 0; vv[i] != END; i += 2)
        pddlFDRPartStateSet(ps, vv[i], vv[i + 1]);
}

/** Adds an operator to FDR; PRE and EFF are END-terminated lists of
 *  (var, val) pairs. */
static void addOp(pddl_fdr_t *fdr,
                  const char *name,
                  int cost,
                  const int *pre,
                  const int *eff)
{
    pddl_fdr_op_t *op = pddlFDROpNewEmpty();
    op->name = PDDL_STRDUP(name);
    op->cost = cost;
    setPartState(&op->pre, pre);
    setPartState(&op->eff, eff);
    pddlFDROpsAddSteal(&fdr->op, op);
}

/*
 * The tiny task of tests/src/search_backend.c: x in {0, 1, 2}, y in
 * {0, 1}, the initial state (0, 0), the goal (2, 1), and the operators
 * x01 (ID 0, cost 1), x12 (ID 1, cost 1, requires x = 1), and y01 (ID 2,
 * cost 2).
 */
static void tinyTaskInit(pddl_fdr_t *fdr)
{
    memset(fdr, 0, sizeof(*fdr));
    pddlFDRVarsAdd(&fdr->var, 3);
    pddlFDRVarsAdd(&fdr->var, 2);
    fdr->init = PDDL_ZALLOC_ARR(int, 2);
    pddlFDROpsInit(&fdr->op);
    addOp(fdr, "x01", 1, (int[]){ 0, 0, END }, (int[]){ 0, 1, END });
    addOp(fdr, "x12", 1, (int[]){ 0, 1, END }, (int[]){ 0, 2, END });
    addOp(fdr, "y01", 2, (int[]){ 1, 0, END }, (int[]){ 1, 1, END });
    pddlFDRPartStateInit(&fdr->goal);
    setPartState(&fdr->goal, (int[]){ 0, 2, 1, 1, END });
}

/** Sets CFG to the goal-count potential function without disambiguation
 *  for FDR; OPT is the storage of its single optimization criterion */
static void goalCountConfig(pddl_hpot_config_t *cfg,
                            pddl_hpot_config_opt_t *opt,
                            const pddl_fdr_t *fdr)
{
    pddl_hpot_config_opt_t opt_init = PDDL_HPOT_CONFIG_OPT_INIT;
    *opt = opt_init;
    opt->type = PDDL_HPOT_OPT_GOAL_COUNT_TYPE;
    opt->state.type = PDDL_HPOT_STATE_NONE;
    pddl_hpot_config_t cfg_init = PDDL_HPOT_CONFIG_INIT;
    *cfg = cfg_init;
    cfg->fdr = fdr;
    cfg->disambiguation = pddl_false;
    cfg->op_pot = PDDL_HPOT_OP_POT_INT;
    cfg->opt = opt;
    cfg->opt_size = 1;
}

/*
 * Goal-count operator potentials of the tiny task, worked out by hand:
 * the fact potentials are 1 for the non-goal values of x and y and 0 for
 * the goal values, so init_h = 2, and x01, x12, y01 get 0, -1, -1. Every
 * operator has a precondition on the variable it changes, so the h-values
 * are state-dependent. An operator changing a variable without a
 * precondition on it keeps this only if all values of the variable have
 * zero potentials: it does for a variable z outside the goal, and it does
 * not for y. Configurations without exactly one optimization criterion are
 * refused.
 */
TEST_ONCE(heur_op_pot_tiny)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr);
    pddl_hpot_config_opt_t opt;
    pddl_hpot_config_t cfg;
    goalCountConfig(&cfg, &opt, &fdr);

    pddl_heur_op_pot_t op_pot;
    int ret = pddlHeurOpPotInit(&op_pot, &cfg, &C.err);
    assert(ret == 0);
    assert(!op_pot.is_admissible);
    assert(op_pot.is_state_dependent);
    assert(op_pot.init_h == 2);
    assert(op_pot.op_size == 3);
    assert(op_pot.op_pot[0] == 0);
    assert(op_pot.op_pot[1] == -1);
    assert(op_pot.op_pot[2] == -1);

    // The heuristic wraps the same values
    pddl_heur_t *h = pddlHeurOpPot(&cfg, &C.err);
    assert(h != NULL);
    assert(pddlHeurIsOpPot(h));
    assert(!pddlHeurIsAdmissible(h));
    pddl_heur_op_pot_t op_pot2;
    ret = pddlHeurGetOpPot(h, &op_pot2, &C.err);
    assert(ret == 0);
    assertOpPotEq(&op_pot, &op_pot2);
    pddlHeurDel(h);
    pddlHeurOpPotFree(&op_pot);

    // Not exactly one optimization criterion
    pddl_hpot_config_opt_t opts[2] = { opt, opt };
    cfg.opt = opts;
    cfg.opt_size = 2;
    ret = pddlHeurOpPotInit(&op_pot, &cfg, &C.err);
    assert(ret == -1);
    assert(op_pot.op_pot == NULL);
    pddlHeurOpPotFree(&op_pot);
    pddlErrClear(&C.err);
    assert(pddlHeurOpPot(&cfg, &C.err) == NULL);
    pddlErrClear(&C.err);

    cfg.opt_size = 0;
    ret = pddlHeurOpPotInit(&op_pot, &cfg, &C.err);
    assert(ret == -1);
    pddlErrClear(&C.err);
    assert(pddlHeurOpPot(&cfg, &C.err) == NULL);
    pddlErrClear(&C.err);

    pddlFDRFree(&fdr);

    // A new variable z in {0, 1} outside the goal, so both values of z have
    // zero potentials, and z := 1 without a precondition on z
    tinyTaskInit(&fdr);
    pddlFDRVarsAdd(&fdr.var, 2);
    fdr.init = PDDL_REALLOC_ARR(fdr.init, int, 3);
    fdr.init[2] = 0;
    addOp(&fdr, "z*1", 1, (int[]){ END }, (int[]){ 2, 1, END });
    goalCountConfig(&cfg, &opt, &fdr);
    ret = pddlHeurOpPotInit(&op_pot, &cfg, &C.err);
    assert(ret == 0);
    assert(op_pot.op_size == 4);
    assert(op_pot.op_pot[3] == 0);
    assert(op_pot.is_state_dependent);
    pddlHeurOpPotFree(&op_pot);

    // y := 1 without a precondition on y: the potentials of y=0 and y=1
    // are 1 and 0, so the change of the h-value depends on the state
    addOp(&fdr, "y*1", 1, (int[]){ END }, (int[]){ 1, 1, END });
    goalCountConfig(&cfg, &opt, &fdr);
    ret = pddlHeurOpPotInit(&op_pot, &cfg, &C.err);
    assert(ret == 0);
    assert(op_pot.op_size == 5);
    assert(op_pot.op_pot[4] == -1);
    assert(!op_pot.is_state_dependent);
    pddlHeurOpPotFree(&op_pot);

    pddlFDRFree(&fdr);
}

/*
 * pddlHeurEstimate() panics on an operator-potential heuristic.
 */
TEST_PANIC_ONCE(heur_op_pot_estimate)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr);
    pddl_hpot_config_opt_t opt;
    pddl_hpot_config_t cfg;
    goalCountConfig(&cfg, &opt, &fdr);
    pddl_heur_t *h = pddlHeurOpPot(&cfg, &err);
    // A failed assert() does not exit with the status of a panic
    assert(h != NULL);
    int hval = pddlHeurEstimate(h, PDDL_NO_STATE_ID, fdr.init);
    printf("%d\n", hval);
}
