#include "test.h"
#include "context.h"
#include <assert.h>
#include <math.h>

static void checkOpChangeState(const pddl_fdr_t *fdr,
                               const int *state,
                               const pddl_pot_solution_t *pot,
                               int depth)
{
    size_t state_size = sizeof(int) * fdr->var.var_size;
    double heur = pddlPotSolutionEvalFDRStateFlt(pot, &fdr->var, state);

    for (int opi = 0; opi < fdr->op.op_size; ++opi){
        const pddl_fdr_op_t *op = fdr->op.op[opi];
        if (pddlFDROpIsApplicable(op, state)){
            int *state2 = alloca(state_size);
            pddlFDROpApplyOnState(op, fdr->var.var_size, state, state2);
            double heur2;
            heur2 = pddlPotSolutionEvalFDRStateFlt(pot, &fdr->var, state2);
            double heur_op = heur + pot->op_pot[opi];
            assert((int)(heur - heur_op) <= op->cost);
            assert(heur_op <= (heur2 + 1E-4));

            if (depth > 0){
                checkOpChangeState(fdr, state2, pot, depth - 1);
            }
        }
    }

}

static void checkOpChange(const pddl_fdr_t *fdr, const pddl_pot_solution_t *pot)
{
    size_t state_size = sizeof(int) * fdr->var.var_size;
    int *state = alloca(state_size);
    memcpy(state, fdr->init, state_size);
    checkOpChangeState(fdr, state, pot, 2);
}

TEST_COND(pot, fdr, LP)
{
}

static int pot_value_init = -1;

TEST(pot_init, pot)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.fdr = &C.fdr;

    pddl_pot_t pot;
    pddlPotInit(&pot, &cfg);
    pddlPotSetObjFDRState(&pot, &C.fdr.var, C.fdr.init);

    pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;
    sol_cfg.op_pot = pddl_true;

    pddl_pot_solution_t sol;
    pddlPotSolutionInit(&sol);
    int ret = pddlPotSolve(&pot, &sol_cfg, &sol, &C.err);
    assert(ret == 0);
    assert(sol.found);
    assert(!sol.suboptimal);
    assert(!sol.timed_out);
    assert(!sol.error);
    checkOpChange(&C.fdr, &sol);

    int val = pddlPotSolutionEvalFDRState(&sol, &C.fdr.var, C.fdr.init);
    pot_value_init = val;
    if (C.optimal_cost >= 0)
        assert(val <= C.optimal_cost);
    fprintf(stdout, "Value: %d\n", val);
    pddlPotSolutionFree(&sol);
    pddlPotFree(&pot);
}

TEST(pot_all_states, pot_init)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.fdr = &C.fdr;

    pddl_pot_t pot;
    pddlPotInit(&pot, &cfg);
    pddlPotSetObjFDRAllSyntacticStates(&pot, &C.fdr.var);

    pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;
    sol_cfg.op_pot = pddl_true;

    pddl_pot_solution_t sol;
    pddlPotSolutionInit(&sol);
    int ret = pddlPotSolve(&pot, &sol_cfg, &sol, &C.err);
    assert(ret == 0);
    assert(sol.found);
    assert(!sol.suboptimal);
    assert(!sol.timed_out);
    assert(!sol.error);
    checkOpChange(&C.fdr, &sol);

    int val = pddlPotSolutionEvalFDRState(&sol, &C.fdr.var, C.fdr.init);
    assert(val <= pot_value_init);
    if (C.optimal_cost >= 0)
        assert(val <= C.optimal_cost);
    pddlPotSolutionFree(&sol);
    pddlPotFree(&pot);
}

static int pot_value_mg_strips_init = -1;
TEST(pot_mg_strips_init, pot_init)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, &C.fdr);

    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
    pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);
    pddlStripsPrintDebug(&mg_strips.strips, stdout);

    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.mg_strips = &mg_strips;
    cfg.mutex = &mutex;

    pddl_pot_t pot;
    pddlPotInit(&pot, &cfg);
    pddlPotSetObjStripsState(&pot, &mg_strips.strips.init);

    pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;

    pddl_pot_solution_t sol;
    pddlPotSolutionInit(&sol);
    pddlPotSolve(&pot, &sol_cfg, &sol, &C.err);
    assert(sol.found);
    assert(!sol.suboptimal);
    assert(!sol.timed_out);
    assert(!sol.error);
    int val = pddlPotSolutionEvalStripsState(&sol, &mg_strips.strips.init);
    assert(val >= pot_value_init);
    if (C.optimal_cost >= 0)
        assert(val <= C.optimal_cost);
    pot_value_mg_strips_init = val;
    fprintf(stdout, "Value: %d\n", val);
    pddlPotSolutionFree(&sol);
    pddlPotFree(&pot);
    pddlMutexPairsFree(&mutex);
    pddlMGStripsFree(&mg_strips);
}

TEST(pot_mg_strips_mutex_init, pot_mg_strips_init)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, &C.fdr);

    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
    pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);
    pddlH2FwMutex(&mg_strips.strips, &mutex, &C.err);

    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.mg_strips = &mg_strips;
    cfg.mutex = &mutex;

    pddl_pot_t pot;
    pddlPotInit(&pot, &cfg);
    pddlPotSetObjStripsState(&pot, &mg_strips.strips.init);

    pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;

    pddl_pot_solution_t sol;
    pddlPotSolutionInit(&sol);
    pddlPotSolve(&pot, &sol_cfg, &sol, &C.err);
    assert(sol.found);
    assert(!sol.suboptimal);
    assert(!sol.timed_out);
    assert(!sol.error);
    int val = pddlPotSolutionEvalStripsState(&sol, &mg_strips.strips.init);
    assert(val >= pot_value_init);
    assert(val >= pot_value_mg_strips_init);
    if (C.optimal_cost >= 0)
        assert(val <= C.optimal_cost);
    fprintf(stdout, "Value: %d\n", val);
    pddlPotSolutionFree(&sol);
    pddlPotFree(&pot);
    pddlMutexPairsFree(&mutex);
    pddlMGStripsFree(&mg_strips);
}

/** Absolute tolerance of floating-point comparisons of backward
 *  potentials */
#define BW_EPS 1E-4
/** Tolerance relative to the magnitude of the potentials, see bwTol() */
#define BW_REL_EPS 1E-8

/**
 * Returns the tolerance of comparisons of sums of potentials of SOL on
 * the states of FDR.
 *
 * The LP solver satisfies the constraints only up to a tolerance relative
 * to the magnitude of the potentials. The potentials of facts
 * unreachable from the initial state (e.g., in unsolvable tasks) reach
 * the upper bound of the LP variables (1E7), so the error of a sum of
 * var_size potentials can be far above BW_EPS.
 */
static double bwTol(const pddl_fdr_t *fdr, const pddl_pot_solution_t *sol)
{
    double maxabs = 0.;
    for (int i = 0; i < sol->pot_size; ++i)
        maxabs = fmax(maxabs, fabs(sol->pot[i]));
    for (int i = 0; sol->op_pot != NULL && i < sol->op_pot_size; ++i)
        maxabs = fmax(maxabs, fabs(sol->op_pot[i]));
    return BW_EPS + BW_REL_EPS * maxabs * (fdr->var.var_size + 1);
}

/** Returns true if every variable changed by an operator (or a
 *  conditional effect) is also set in its precondition */
static pddl_bool_t fdrIsNormalized(const pddl_fdr_t *fdr)
{
    for (int oi = 0; oi < fdr->op.op_size; ++oi){
        const pddl_fdr_op_t *op = fdr->op.op[oi];
        for (int i = 0; i < op->eff.fact_size; ++i){
            if (!pddlFDRPartStateIsSet(&op->pre, op->eff.fact[i].var))
                return pddl_false;
        }
        for (int cei = 0; cei < op->cond_eff_size; ++cei){
            const pddl_fdr_op_cond_eff_t *ce = op->cond_eff + cei;
            for (int i = 0; i < ce->eff.fact_size; ++i){
                if (!pddlFDRPartStateIsSet(&ce->pre, ce->eff.fact[i].var))
                    return pddl_false;
            }
        }
    }
    return pddl_true;
}

/** Checks backward consistency of SOL on all transitions reachable from
 *  STATE within DEPTH + 1 steps, up to the tolerance TOL */
static void checkBwOpChangeState(const pddl_fdr_t *fdr,
                                 const int *state,
                                 const pddl_pot_solution_t *sol,
                                 pddl_bool_t normalized,
                                 double tol,
                                 int depth)
{
    size_t state_size = sizeof(int) * fdr->var.var_size;
    double hs = pddlPotSolutionEvalFDRStateFlt(sol, &fdr->var, state);

    for (int opi = 0; opi < fdr->op.op_size; ++opi){
        const pddl_fdr_op_t *op = fdr->op.op[opi];
        if (!pddlFDROpIsApplicable(op, state))
            continue;

        int *state2 = alloca(state_size);
        pddlFDROpApplyOnState(op, fdr->var.var_size, state, state2);
        double ht = pddlPotSolutionEvalFDRStateFlt(sol, &fdr->var, state2);
        // h(o[s]) - h(s) <= cost(o)
        assert(ht - hs <= op->cost + tol);
        if (sol->op_pot != NULL){
            assert(sol->op_pot_size == fdr->op.op_size);
            double q = sol->op_pot[opi];
            // -Q(o) <= cost(o) and h(o[s]) + Q(o) <= h(s)
            assert(-q <= op->cost + tol);
            assert(ht + q <= hs + tol);
            // In normalized tasks, the operator-potential is exact
            if (normalized)
                assert(fabs(ht + q - hs) <= tol);
        }

        if (depth > 0)
            checkBwOpChangeState(fdr, state2, sol, normalized, tol,
                                 depth - 1);
    }
}

/** Checks that SOL lower-bounds the cost of the plan prefixes along the
 *  plan stored in C.plan_file_path (if any), up to the tolerance TOL */
static void checkBwPlan(const pddl_fdr_t *fdr,
                        const pddl_pot_solution_t *sol,
                        double tol)
{
    if (C.plan_file_path[0] == '\x0')
        return;

    pddl_plan_file_fdr_t plan;
    int ret = pddlPlanFileFDRInit(&plan, fdr, C.plan_file_path, &C.err);
    if (ret != 0){
        pddlErrClear(&C.err);
        return;
    }

    int g = 0;
    for (int i = 0; i < plan.state_size; ++i){
        double h = pddlPotSolutionEvalFDRStateFlt(sol, &fdr->var,
                                                  plan.state[i]);
        assert(h <= g + tol);
        if (i < pddlIVecSize(&plan.op))
            g += fdr->op.op[pddlIVecGet(&plan.op, i)]->cost;
    }
    pddlPlanFileFDRFree(&plan);
}

/** Runs all checks of a backward solution SOL of FDR */
static void checkBw(const pddl_fdr_t *fdr, const pddl_pot_solution_t *sol)
{
    assert(sol->found);
    assert(!sol->suboptimal);
    assert(!sol->timed_out);
    assert(!sol->error);
    assert(sol->is_backward);
    assert(sol->pot_size == fdr->var.global_id_size);

    double tol = bwTol(fdr, sol);

    // h(I) <= 0
    double hinit = pddlPotSolutionEvalFDRStateFlt(sol, &fdr->var, fdr->init);
    assert(hinit <= tol);

    size_t state_size = sizeof(int) * fdr->var.var_size;
    int *state = alloca(state_size);
    memcpy(state, fdr->init, state_size);
    checkBwOpChangeState(fdr, state, sol, fdrIsNormalized(fdr), tol, 2);

    checkBwPlan(fdr, sol, tol);
}

/** Solves POT with integer, real, and no operator-potentials, and checks
 *  every solution with checkBw() */
static void solveAndCheckBw(const pddl_pot_t *pot)
{
    for (int variant = 0; variant < 3; ++variant){
        pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;
        sol_cfg.op_pot = (variant < 2);
        sol_cfg.op_pot_real = (variant == 1);

        pddl_pot_solution_t sol;
        pddlPotSolutionInit(&sol);
        int ret = pddlPotSolve(pot, &sol_cfg, &sol, &C.err);
        assert(ret == 0);
        assert((sol.op_pot != NULL) == (variant < 2));
        checkBw(&C.fdr, &sol);
        pddlPotSolutionFree(&sol);
    }
}

/*
 * Backward potentials (from FDR, without disambiguation by mutexes other
 * than the FDR variables) maximizing the average over all syntactic
 * states: h(I) <= 0, backward consistency and exact operator-potentials
 * in normalized tasks, and admissibility along the reference plan. A
 * forward pot built from the same task gives forward solutions.
 */
TEST(pot_bw_all_states, pot_init)
{
    if (C.fdr.goal_is_unreachable || C.fdr.has_cond_eff)
        return;

    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.backward = pddl_true;

    pddl_pot_t pot;
    int ret = pddlPotInit(&pot, &cfg);
    assert(ret == 0);
    assert(pot.backward);
    assert(pot.c_init != NULL);
    assert(pot.c_goal.c_size == 0);
    assert(pddlIdxSetSize(&pot.maxpot.auxpot) == 0);
    pddlPotSetObjFDRAllSyntacticStates(&pot, &C.fdr.var);
    solveAndCheckBw(&pot);
    pddlPotFree(&pot);

    // A forward pot yields forward solutions
    cfg.backward = pddl_false;
    ret = pddlPotInit(&pot, &cfg);
    assert(ret == 0);
    assert(!pot.backward);
    assert(pot.c_init == NULL);
    assert(pddlIdxSetSize(&pot.minpot.auxpot) == 0);
    pddlPotSetObjFDRAllSyntacticStates(&pot, &C.fdr.var);
    pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;
    pddl_pot_solution_t sol;
    pddlPotSolutionInit(&sol);
    ret = pddlPotSolve(&pot, &sol_cfg, &sol, &C.err);
    assert(ret == 0);
    assert(sol.found);
    assert(!sol.is_backward);
    pddlPotSolutionFree(&sol);
    pddlPotFree(&pot);
}

/** Configurations of the backward pots of C.fdr under test */
enum bw_conf {
    /** Built from C.fdr (only the FDR variables as mutexes) */
    BW_CONF_FDR = 0,
    /** Built from MG-STRIPS with the mutexes from the mutex groups */
    BW_CONF_MG_STRIPS,
    /** Built from MG-STRIPS with the mutex groups and h^2 fw mutexes */
    BW_CONF_MG_STRIPS_H2,
    BW_CONF_SIZE,
};

/** A backward pot of C.fdr together with the input it references */
struct bw_pot {
    pddl_bool_t has_mg_strips;
    pddl_mg_strips_t mg_strips;
    pddl_mutex_pairs_t mutex;
    pddl_pot_t pot;
};

/** Builds the backward pot of C.fdr in the configuration CONF.
 *  Returns 0 on success, or -1 if pddlPotInit() proved the goal dead (BP
 *  is then already freed) */
static int bwPotInit(struct bw_pot *bp, enum bw_conf conf)
{
    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.backward = pddl_true;
    bp->has_mg_strips = (conf != BW_CONF_FDR);
    if (conf == BW_CONF_FDR){
        cfg.fdr = &C.fdr;

    }else{
        pddlMGStripsInitFDR(&bp->mg_strips, &C.fdr);
        pddlMutexPairsInitStrips(&bp->mutex, &bp->mg_strips.strips);
        pddlMutexPairsAddMGroups(&bp->mutex, &bp->mg_strips.mg);
        if (conf == BW_CONF_MG_STRIPS_H2){
            int ret = pddlH2FwMutex(&bp->mg_strips.strips, &bp->mutex,
                                    &C.err);
            assert(ret == 0);
        }
        cfg.mg_strips = &bp->mg_strips;
        cfg.mutex = &bp->mutex;
    }

    int ret = pddlPotInit(&bp->pot, &cfg);
    if (ret != 0){
        // Only the h^2 mutexes can prove the goal dead
        assert(conf == BW_CONF_MG_STRIPS_H2);
        if (bp->has_mg_strips){
            pddlMutexPairsFree(&bp->mutex);
            pddlMGStripsFree(&bp->mg_strips);
        }
        return -1;
    }
    assert(bp->pot.backward);
    assert(pddlIdxSetSize(&bp->pot.maxpot.auxpot) == 0);
    return 0;
}

static void bwPotFree(struct bw_pot *bp)
{
    pddlPotFree(&bp->pot);
    if (bp->has_mg_strips){
        pddlMutexPairsFree(&bp->mutex);
        pddlMGStripsFree(&bp->mg_strips);
    }
}

/** Solves the backward pot of C.fdr in the configuration CONF with the
 *  all-syntactic-states objective and integer operator-potentials.
 *  Returns 0 and fills SOL, or -1 if the goal was proved dead */
static int bwPotSolveConf(enum bw_conf conf, pddl_pot_solution_t *sol)
{
    struct bw_pot bp;
    if (bwPotInit(&bp, conf) != 0)
        return -1;
    pddlPotSetObjFDRAllSyntacticStates(&bp.pot, &C.fdr.var);
    pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;
    sol_cfg.op_pot = pddl_true;
    pddlPotSolutionInit(sol);
    int ret = pddlPotSolve(&bp.pot, &sol_cfg, sol, &C.err);
    assert(ret == 0);
    assert(sol->found);
    assert(sol->is_backward);
    bwPotFree(&bp);
    return 0;
}

/** Builds the backward pot of C.fdr in the configuration CONF and checks
 *  its solutions */
static void potBwMGStrips(enum bw_conf conf)
{
    if (C.fdr.goal_is_unreachable || C.fdr.has_cond_eff)
        return;

    struct bw_pot bp;
    if (bwPotInit(&bp, conf) != 0)
        return;
    pddlPotSetObjFDRAllSyntacticStates(&bp.pot, &C.fdr.var);
    solveAndCheckBw(&bp.pot);
    bwPotFree(&bp);
}

/*
 * The checks of pot_bw_all_states for backward potentials from MG-STRIPS
 * with disambiguation by the mutex groups (minP variables).
 */
TEST(pot_bw_mg_strips, pot_mg_strips_init)
{
    potBwMGStrips(BW_CONF_MG_STRIPS);
}

/*
 * The checks of pot_bw_all_states for backward potentials from MG-STRIPS
 * with disambiguation by the mutex groups and h^2 forward mutexes.
 */
TEST(pot_bw_mg_strips_mutex, pot_mg_strips_mutex_init)
{
    potBwMGStrips(BW_CONF_MG_STRIPS_H2);
}

/** Maximal number of steps of the uniform cost search in pot_bw_ucs */
#define BW_UCS_MAX_STEPS 2000

/*
 * Backward potentials (all three configurations of bw_conf) underestimate
 * the g-values of all states stored by a uniform cost search (blind A*)
 * from the initial state limited to BW_UCS_MAX_STEPS steps: the g-value
 * of a closed state is the cost of the cheapest path from the initial
 * state, and the g-value of an open state is the cost of some path.
 */
TEST(pot_bw_ucs, pot_bw_all_states)
{
    if (C.fdr.goal_is_unreachable || C.fdr.has_cond_eff)
        return;

    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);
    pddl_search_status_t st = pddlSearchInitStep(search, &C.err);
    for (int step = 0; step < BW_UCS_MAX_STEPS && st == PDDL_SEARCH_CONT;
            ++step){
        st = pddlSearchStep(search, &C.err);
    }
    assert(st != PDDL_SEARCH_ERR);

    // The stored states and their g-values
    int var_size = C.fdr.var.var_size;
    int num = pddlSearchNumStates(search);
    assert(num > 0);
    int *states = PDDL_ALLOC_ARR(int, (size_t)num * var_size);
    int *g = PDDL_ALLOC_ARR(int, num);
    int num_closed = 0;
    for (int id = 0; id < num; ++id){
        pddl_search_space_node_t node;
        int nret = pddlSearchGetNode(search, id, &node);
        assert(nret == 0);
        assert(pddlNumIsPlainInt(&node.g_value));
        g[id] = node.g_value.val.i;
        if (node.is_closed)
            ++num_closed;
        int ret = pddlSearchGetFDRState(search, id,
                                        states + (size_t)id * var_size,
                                        &C.err);
        assert(ret == 0);
    }
    assert(num_closed > 0);
    pddlSearchDel(search);

    for (int conf = 0; conf < BW_CONF_SIZE; ++conf){
        pddl_pot_solution_t sol;
        if (bwPotSolveConf(conf, &sol) != 0)
            continue;
        double tol = bwTol(&C.fdr, &sol);
        for (int id = 0; id < num; ++id){
            const int *state = states + (size_t)id * var_size;
            double h = pddlPotSolutionEvalFDRStateFlt(&sol, &C.fdr.var,
                                                      state);
            assert(h <= g[id] + tol);
        }
        pddlPotSolutionFree(&sol);
    }

    PDDL_FREE(states);
    PDDL_FREE(g);
}

/** Number of random walks in pot_bw_random_walk */
#define BW_RW_SAMPLES 500
/** Maximal length of the random walks in pot_bw_random_walk */
#define BW_RW_MAX_STEPS 100

/*
 * Backward potentials (all three configurations of bw_conf) underestimate
 * the cost of random walks from the initial state to the sampled states.
 */
TEST(pot_bw_random_walk, pot_bw_all_states)
{
    if (C.fdr.goal_is_unreachable || C.fdr.has_cond_eff)
        return;

    int var_size = C.fdr.var.var_size;
    int *states = PDDL_ALLOC_ARR(int, (size_t)BW_RW_SAMPLES * var_size);
    int cost[BW_RW_SAMPLES];
    pddl_random_walk_t rw;
    pddlRandomWalkInitSeed(&rw, &C.fdr, NULL, 1234);
    for (int i = 0; i < BW_RW_SAMPLES; ++i){
        pddlRandomWalkSampleState(&rw, C.fdr.init, BW_RW_MAX_STEPS,
                                  states + (size_t)i * var_size, cost + i);
        assert(cost[i] >= 0);
    }
    pddlRandomWalkFree(&rw);

    for (int conf = 0; conf < BW_CONF_SIZE; ++conf){
        pddl_pot_solution_t sol;
        if (bwPotSolveConf(conf, &sol) != 0)
            continue;
        double tol = bwTol(&C.fdr, &sol);
        for (int i = 0; i < BW_RW_SAMPLES; ++i){
            const int *state = states + (size_t)i * var_size;
            double h = pddlPotSolutionEvalFDRStateFlt(&sol, &C.fdr.var,
                                                      state);
            assert(h <= cost[i] + tol);
        }
        pddlPotSolutionFree(&sol);
    }
    PDDL_FREE(states);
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
 * A tiny task: x in {0, 1, 2}, y in {0, 1}, the initial state (0, 0), the
 * goal (2, 1), and the operators x01 (cost 1), x12 (cost 1), and y01
 * (cost 2).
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

/*
 * pddlPotSetMinOpConsistencyConstr() panics on a backward pot.
 */
TEST_PANIC_ONCE(pot_bw_min_op_consistency)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr);
    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.fdr = &fdr;
    cfg.backward = pddl_true;
    pddl_pot_t pot;
    int ret = pddlPotInit(&pot, &cfg);
    assert(ret == 0);
    pddlPotSetMinOpConsistencyConstr(&pot, 0);
}

/*
 * pddlPotSetMinOpConsistencyConstrAll() panics on a backward pot.
 */
TEST_PANIC_ONCE(pot_bw_min_op_consistency_all)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr);
    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.fdr = &fdr;
    cfg.backward = pddl_true;
    pddl_pot_t pot;
    int ret = pddlPotInit(&pot, &cfg);
    assert(ret == 0);
    pddlPotSetMinOpConsistencyConstrAll(&pot);
}

/*
 * Backward potentials of the tiny task: h(I) <= 0, backward consistency,
 * and exact operator-potentials (the task is normalized). The optimal
 * value of the potentials of the goal state (2, 1), maximized as the
 * objective, is the optimal cost 4. Skipped without an LP solver.
 */
TEST_ONCE(pot_bw_tiny)
{
    if (!pddlLPSolverAvailable(PDDL_LP_DEFAULT))
        return;

    pddl_fdr_t fdr;
    tinyTaskInit(&fdr);
    assert(fdrIsNormalized(&fdr));

    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.fdr = &fdr;
    cfg.backward = pddl_true;
    pddl_pot_t pot;
    int ret = pddlPotInit(&pot, &cfg);
    assert(ret == 0);
    int goal_state[2] = { 2, 1 };
    pddlPotSetObjFDRState(&pot, &fdr.var, goal_state);

    pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;
    sol_cfg.op_pot = pddl_true;
    pddl_pot_solution_t sol;
    pddlPotSolutionInit(&sol);
    ret = pddlPotSolve(&pot, &sol_cfg, &sol, &C.err);
    assert(ret == 0);
    assert(sol.found);
    assert(sol.is_backward);
    assert(fabs(sol.objval - 4.) <= BW_EPS);
    double hg = pddlPotSolutionEvalFDRStateFlt(&sol, &fdr.var, goal_state);
    assert(fabs(hg - 4.) <= BW_EPS);
    double hinit = pddlPotSolutionEvalFDRStateFlt(&sol, &fdr.var, fdr.init);
    assert(hinit <= BW_EPS);

    size_t state_size = sizeof(int) * fdr.var.var_size;
    int *state = alloca(state_size);
    memcpy(state, fdr.init, state_size);
    checkBwOpChangeState(&fdr, state, &sol, pddl_true, BW_EPS, 3);

    pddlPotSolutionFree(&sol);
    pddlPotFree(&pot);
    pddlFDRFree(&fdr);
}

/** Adds a solution with the given direction to SOLS */
static void addDummySol(pddl_pot_solutions_t *sols,
                        const pddl_fdr_t *fdr,
                        double pot_value,
                        pddl_bool_t is_backward)
{
    pddl_pot_solution_t sol;
    pddlPotSolutionInit(&sol);
    sol.found = pddl_true;
    sol.is_backward = is_backward;
    sol.pot_size = fdr->var.global_id_size;
    sol.pot = PDDL_ALLOC_ARR(double, sol.pot_size);
    for (int i = 0; i < sol.pot_size; ++i)
        sol.pot[i] = pot_value;
    pddlPotSolutionsAdd(sols, &sol);
    pddlPotSolutionFree(&sol);
}

/** Checks the direction counters of SOLS */
static void assertDirCounters(const pddl_pot_solutions_t *sols,
                              int forward_size,
                              int backward_size)
{
    assert(sols->forward_size == forward_size);
    assert(sols->backward_size == backward_size);
    assert(sols->forward_size + sols->backward_size == sols->sol_size);
    int fw = 0, bw = 0;
    for (int i = 0; i < sols->sol_size; ++i){
        if (sols->sol[i].is_backward){
            ++bw;
        }else{
            ++fw;
        }
    }
    assert(fw == forward_size);
    assert(bw == backward_size);
}

/*
 * pddlPotSolutionsAdd() and pddlPotSolutionsRemoveWithTooLowHValue()
 * keep the counters of forward and backward solutions up to date.
 */
TEST_ONCE(pot_solutions_direction_counters)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr);

    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);
    assertDirCounters(&sols, 0, 0);

    // Forward only
    addDummySol(&sols, &fdr, 1., pddl_false);
    addDummySol(&sols, &fdr, 2., pddl_false);
    assertDirCounters(&sols, 2, 0);
    pddlPotSolutionsFree(&sols);

    // Backward only
    pddlPotSolutionsInit(&sols);
    addDummySol(&sols, &fdr, 1., pddl_true);
    assertDirCounters(&sols, 0, 1);
    pddlPotSolutionsFree(&sols);

    // Both; each state has two facts, so the h-value is 2 * pot_value
    pddlPotSolutionsInit(&sols);
    addDummySol(&sols, &fdr, 1., pddl_false);
    addDummySol(&sols, &fdr, 3., pddl_true);
    addDummySol(&sols, &fdr, 1., pddl_true);
    addDummySol(&sols, &fdr, 3., pddl_false);
    addDummySol(&sols, &fdr, 4., pddl_true);
    assertDirCounters(&sols, 2, 3);

    // Removes the solutions with h-value 2
    pddlPotSolutionsRemoveWithTooLowHValue(&sols, &fdr.var, fdr.init, 3.);
    assertDirCounters(&sols, 1, 2);

    // Removes the solution with h-value 6
    pddlPotSolutionsRemoveWithTooLowHValue(&sols, &fdr.var, fdr.init, 7.);
    assertDirCounters(&sols, 0, 1);
    assert(sols.sol[0].pot[0] == 4.);

    // Removes everything
    pddlPotSolutionsRemoveWithTooLowHValue(&sols, &fdr.var, fdr.init, 100.);
    assertDirCounters(&sols, 0, 0);

    // Adding after removal
    addDummySol(&sols, &fdr, 1., pddl_true);
    assertDirCounters(&sols, 0, 1);
    pddlPotSolutionsFree(&sols);

    pddlFDRFree(&fdr);
}

static double roundFlt(double v)
{
    v = ceil(v - 0.1);
    if (v == -0.)
        v = 0.;
    return v;
}

static pddl_hpot_config_t hcfg = PDDL_HPOT_CONFIG_INIT;
static pddl_hpot_config_opt_t hopt = PDDL_HPOT_CONFIG_OPT_INIT;

static void _test_hpot1(const pddl_hpot_config_t *cfg)
{
    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);

    pddl_hpot_status_t st = pddlHPot(&sols, cfg, &C.err);
    switch (st){
    case PDDL_HPOT_ERR:
        pddlErrPrint(&C.err, 1, stderr);
        assert(0);
        break;
    case PDDL_HPOT_UNSOLVABLE:
        fprintf(stdout, "unsolvable\n");
        pddlPotSolutionsFree(&sols);
        return;
    case PDDL_HPOT_NOT_FOUND:
        assert(sols.sol_size == 0);
        break;
    case PDDL_HPOT_FOUND:
        assert(sols.sol_size > 0);
        break;
    }

    for (int i = 0; i < sols.sol_size; ++i){
        const pddl_pot_solution_t *sol = sols.sol + i;
        fprintf(stdout, "objval[%d]: %.0f\n", i, roundFlt(sol->objval));
        if (cfg->op_pot != PDDL_HPOT_OP_POT_NONE)
            assert(sol->op_pot_size > 0);
    }

    pddlPotSolutionsFree(&sols);
}

static pddl_mg_strips_t mg_strips;
static pddl_mutex_pairs_t mutex;
TEST_COND(hpot, fdr, LP)
{
    pddlMGStripsInitFDR(&mg_strips, &C.fdr);
    pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
    pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);
    pddlH2FwMutex(&mg_strips.strips, &mutex, &C.err);
    pddlStripsDisambiguatePres(&mg_strips.strips, &mutex, &mg_strips.mg,
                               NULL, NULL, &C.err);
    pddlStripsRemoveUselessDelEffs(&mg_strips.strips, &mutex, NULL, &C.err);

    pddlErrLogEnable(&C.err, stderr);
    //pddlLPSetDefault(PDDL_LP_GUROBI, NULL);
    hcfg.fdr = &C.fdr;
    hcfg.mg_strips = &mg_strips;
    hcfg.mutex = &mutex;
    hcfg.disambiguation = 1;
    hcfg.op_pot = PDDL_HPOT_OP_POT_NONE;
    hcfg.opt = &hopt;
    hcfg.opt_size = 1;
}

TEST_TEAR_DOWN(hpot)
{
    pddlMutexPairsFree(&mutex);
    pddlMGStripsFree(&mg_strips);
}

TEST(hpot_init, hpot)
{
    hopt.type = PDDL_HPOT_OPT_STATE_TYPE;
    hopt.state.type = PDDL_HPOT_STATE_CUSTOM;
    hopt.state.fdr_state = C.fdr.init;
    _test_hpot1(&hcfg);
}

TEST(hpot_all_states, hpot)
{
    hopt.type = PDDL_HPOT_OPT_ALL_SYNTACTIC_STATES_TYPE;
    _test_hpot1(&hcfg);
}

TEST(hpot_all_states_cinit, hpot)
{
    hopt.type = PDDL_HPOT_OPT_ALL_SYNTACTIC_STATES_TYPE;
    hopt.add_state_constr.state.type = PDDL_HPOT_STATE_CUSTOM;
    hopt.add_state_constr.state.fdr_state = C.fdr.init;
    _test_hpot1(&hcfg);
}

static void _test_hpot_goal_count(const pddl_hpot_config_t *cfg)
{
    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);

    pddl_hpot_status_t st = pddlHPot(&sols, cfg, &C.err);
    switch (st){
    case PDDL_HPOT_ERR:
        pddlErrPrint(&C.err, 1, stderr);
        assert(0);
        break;
    case PDDL_HPOT_UNSOLVABLE:
        // Disambiguation may detect the goal is unreachable.
        fprintf(stdout, "unsolvable\n");
        pddlPotSolutionsFree(&sols);
        return;
    case PDDL_HPOT_NOT_FOUND:
        // Goal-count always produces a function unless the task is
        // unsolvable.
        assert(0);
        break;
    case PDDL_HPOT_FOUND:
        break;
    }

    assert(sols.sol_size == 1);
    const pddl_pot_solution_t *sol = sols.sol;
    // Goal-count is an inadmissible potential heuristic computed without LP
    // and it always contains operator potentials.
    assert(sol->inadmissible);
    assert(sol->op_pot_size == C.fdr.op.op_size);
    assert(sol->pot_size == C.fdr.var.global_id_size);

    int hval = pddlPotSolutionEvalFDRState(sol, &C.fdr.var, C.fdr.init);
    assert(hval >= 0);
    fprintf(stdout, "h(init): %d\n", hval);

    pddlPotSolutionsFree(&sols);
}

TEST(hpot_goal_count, hpot)
{
    hopt.type = PDDL_HPOT_OPT_GOAL_COUNT_TYPE;
    _test_hpot_goal_count(&hcfg);
}

TEST(hpot_goal_count_no_disamb, hpot)
{
    hcfg.disambiguation = pddl_false;
    hopt.type = PDDL_HPOT_OPT_GOAL_COUNT_TYPE;
    _test_hpot_goal_count(&hcfg);
}

static void configCheckOk(const pddl_hpot_config_t *cfg)
{
    int ret = pddlHPotConfigCheck(cfg, &C.err);
    if (ret != 0)
        pddlErrPrint(&C.err, 1, stderr);
    assert(ret == 0);
}

static void configCheckFails(const pddl_hpot_config_t *cfg)
{
    int ret = pddlHPotConfigCheck(cfg, &C.err);
    assert(ret == -1);
    assert(pddlErrIsSet(&C.err));
    pddlErrClear(&C.err);
}

/*
 * A valid pot-I configuration passes pddlHPotConfigCheck().
 */
TEST(hpot_config_check_valid, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckOk(&cfg);
}

/*
 * Negative .opt_size is rejected.
 */
TEST(hpot_config_check_neg_opt_size, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    cfg.opt_size = -1;
    configCheckFails(&cfg);
}

/*
 * Non-zero .opt_size with .opt set to NULL is rejected.
 */
TEST(hpot_config_check_null_opt, hpot)
{
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = NULL;
    cfg.opt_size = 1;
    configCheckFails(&cfg);
}

/*
 * A zeroed optimization criterion (invalid type 0) is rejected.
 */
TEST(hpot_config_check_zero_opt_type, hpot)
{
    pddl_hpot_config_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);
}

/*
 * An invalid .op_pot value is rejected, all valid ones are accepted.
 */
TEST(hpot_config_check_op_pot_invalid, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    cfg.op_pot = (pddl_hpot_op_pot_t)3;
    configCheckFails(&cfg);

    cfg.op_pot = PDDL_HPOT_OP_POT_NONE;
    configCheckOk(&cfg);
    cfg.op_pot = PDDL_HPOT_OP_POT_INT;
    configCheckOk(&cfg);
    cfg.op_pot = PDDL_HPOT_OP_POT_REAL;
    configCheckOk(&cfg);
}

/*
 * A task with conditional effects is rejected.
 */
TEST(hpot_config_check_cond_eff, hpot)
{
    // Shallow copy: only the flag is read by the check and the copy is
    // never freed.
    pddl_fdr_t fdr = C.fdr;
    fdr.has_cond_eff = 1;

    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    cfg.fdr = &fdr;
    configCheckFails(&cfg);
}

/*
 * all-states-mutex requires .mg_strips even without disambiguation.
 */
TEST(hpot_config_check_all_states_mutex_mg_strips, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ALL_STATES_MUTEX_TYPE;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    cfg.disambiguation = pddl_false;
    assert(pddlHPotConfigNeedMGStrips(&cfg));
    configCheckOk(&cfg);

    cfg.mg_strips = NULL;
    configCheckFails(&cfg);
}

/*
 * ensemble-all-states-mutex requires .mg_strips even without
 * disambiguation.
 */
TEST(hpot_config_check_ensemble_mutex_mg_strips, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ENSEMBLE_ALL_STATES_MUTEX_TYPE;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    cfg.disambiguation = pddl_false;
    assert(pddlHPotConfigNeedMGStrips(&cfg));
    configCheckOk(&cfg);

    cfg.mg_strips = NULL;
    configCheckFails(&cfg);
}

/*
 * ensemble_all_states_mutex.cond_size other than 1 or 2 is rejected.
 */
TEST(hpot_config_check_ensemble_mutex_cond_size, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ENSEMBLE_ALL_STATES_MUTEX_TYPE;
    opt.ensemble_all_states_mutex.cond_size = 3;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);
}

/*
 * Negative ensemble_all_states_mutex.num_rand_samples is rejected.
 */
TEST(hpot_config_check_ensemble_mutex_num_rand_samples, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ENSEMBLE_ALL_STATES_MUTEX_TYPE;
    opt.ensemble_all_states_mutex.num_rand_samples = -1;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);
}

/*
 * add_state_constr.coef above 1 is rejected.
 */
TEST(hpot_config_check_coef_above_one, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ALL_SYNTACTIC_STATES_TYPE;
    opt.add_state_constr.state.type = PDDL_HPOT_STATE_INIT;
    opt.add_state_constr.coef = 1.5;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);
}

/*
 * Negative add_state_constr.coef is rejected.
 */
TEST(hpot_config_check_coef_negative, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_SAMPLED_STATES_TYPE;
    opt.add_state_constr.state.type = PDDL_HPOT_STATE_INIT;
    opt.add_state_constr.coef = -0.5;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);
}

/*
 * A custom state without .fdr_state is rejected.
 */
TEST(hpot_config_check_custom_state_null, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ALL_STATES_MUTEX_TYPE;
    opt.add_state_constr.state.type = PDDL_HPOT_STATE_CUSTOM;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);

    opt.add_state_constr.state.fdr_state = C.fdr.init;
    configCheckOk(&cfg);

    opt.type = PDDL_HPOT_OPT_STATE_TYPE;
    opt.add_state_constr.state.type = PDDL_HPOT_STATE_NONE;
    opt.add_state_constr.state.fdr_state = NULL;
    opt.state.type = PDDL_HPOT_STATE_CUSTOM;
    configCheckFails(&cfg);

    opt.state.fdr_state = C.fdr.init;
    configCheckOk(&cfg);
}

/*
 * .fdr_state set for a state that is not PDDL_HPOT_STATE_CUSTOM is
 * rejected.
 */
TEST(hpot_config_check_init_state_ptr, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ALL_STATES_MUTEX_TYPE;
    opt.add_state_constr.state.type = PDDL_HPOT_STATE_INIT;
    opt.add_state_constr.state.fdr_state = C.fdr.init;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);

    opt.add_state_constr.state.type = PDDL_HPOT_STATE_NONE;
    configCheckFails(&cfg);

    opt.type = PDDL_HPOT_OPT_STATE_TYPE;
    opt.add_state_constr.state.fdr_state = NULL;
    opt.state.type = PDDL_HPOT_STATE_INIT;
    opt.state.fdr_state = C.fdr.init;
    configCheckFails(&cfg);
}

/*
 * The state optimization criterion requires a selected state, and an
 * invalid state type is rejected.
 */
TEST(hpot_config_check_state_none, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_STATE_TYPE;
    opt.state.type = PDDL_HPOT_STATE_NONE;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);

    opt.state.type = (pddl_hpot_state_type_t)3;
    configCheckFails(&cfg);
}

/*
 * .add_state_constr.state is rejected for the types that do not use it,
 * while .coef is allowed for ensemble-sampled-states.
 */
TEST(hpot_config_check_add_state_constr_unsupported, hpot)
{
    static const pddl_hpot_opt_type_t types[] = {
        PDDL_HPOT_OPT_STATE_TYPE,
        PDDL_HPOT_OPT_ENSEMBLE_SAMPLED_STATES_TYPE,
        PDDL_HPOT_OPT_ENSEMBLE_DIVERSIFICATION_TYPE,
        PDDL_HPOT_OPT_ENSEMBLE_ALL_STATES_MUTEX_TYPE,
        PDDL_HPOT_OPT_GOAL_COUNT_TYPE,
    };
    for (int i = 0; i < (int)(sizeof(types) / sizeof(types[0])); ++i){
        pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
        opt.type = types[i];
        pddl_hpot_config_t cfg = hcfg;
        cfg.opt = &opt;
        configCheckOk(&cfg);

        opt.add_state_constr.state.type = PDDL_HPOT_STATE_INIT;
        configCheckFails(&cfg);
    }

    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ENSEMBLE_SAMPLED_STATES_TYPE;
    opt.ensemble_sampled_states.opt_all_states = pddl_true;
    opt.add_state_constr.coef = 0.5;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckOk(&cfg);
}

/*
 * ensemble_all_states_mutex.cond_size == 2 requires random samples.
 */
TEST(hpot_config_check_ensemble_mutex_cond2_no_samples, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ENSEMBLE_ALL_STATES_MUTEX_TYPE;
    opt.ensemble_all_states_mutex.cond_size = 2;
    opt.ensemble_all_states_mutex.num_rand_samples = 0;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);

    opt.ensemble_all_states_mutex.num_rand_samples = 10;
    configCheckOk(&cfg);
}

/*
 * num_samples must be positive for sampled-states.
 */
TEST(hpot_config_check_sampled_states_num_samples, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_SAMPLED_STATES_TYPE;
    opt.num_samples = 0;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);
}

/*
 * An invalid sampler type is rejected.
 */
TEST(hpot_config_check_sampler_type, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ENSEMBLE_DIVERSIFICATION_TYPE;
    opt.sampler.type = (pddl_hpot_sampler_type_t)0;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckFails(&cfg);

    opt.sampler.type = PDDL_HPOT_SAMPLER_SYNTACTIC_MUTEX;
    configCheckOk(&cfg);
    cfg.disambiguation = pddl_false;
    cfg.mutex = NULL;
    configCheckFails(&cfg);
}

static pddl_set_iset_t conjs;
static int conjs_best_h_value;
TEST(pot_conj, hpot)
{
    pddlSetISetInit(&conjs);

    if (C.fdr.goal_is_unreachable)
        return;

    pddl_pot_conj_find_config_t cfg = PDDL_POT_CONJ_FIND_CONFIG_INIT;
    cfg.time_limit = 100000.;
    cfg.random_seed = 1;
    cfg.max_conj_dim = 3;
    cfg.max_num_conjs = 500;
    if (strstr(TEST_TASK, "agricola") != NULL)
        cfg.max_num_conjs = 50;

    pddl_hpot_config_opt_t pot_opt = PDDL_HPOT_CONFIG_OPT_INIT;
    pot_opt.type = PDDL_HPOT_OPT_STATE_TYPE;
    pddl_hpot_config_t pot_cfg = PDDL_HPOT_CONFIG_INIT;
    pot_cfg.opt = &pot_opt;
    pot_cfg.opt_size = 1;

    int ret = pddlPotConjFind(&conjs, &conjs_best_h_value, NULL,
                              &hcfg.mg_strips->strips, hcfg.mutex,
                              &hcfg.mg_strips->mg, &cfg, &pot_cfg, &C.err);
    if (ret != 0)
        pddlErrPrint(&C.err, 1, stderr);
    assert(ret == 0);

    for (int f1 = 0; f1 < C.fdr.var.global_id_size; ++f1){
        if (pddlSetISetSize(&conjs) > 0)
            break;

        for (int f2 = f1 + 1; f2 < C.fdr.var.global_id_size; ++f2){
            if (!pddlMutexPairsIsMutex(&mutex, f1, f2)){
                PDDL_ISET(c);
                PDDL_ISET_ASSIGN(&c, f1, f2);
                pddlSetISetAdd(&conjs, &c);
                pddlISetFree(&c);
                break;
            }
        }
    }

    assert(pddlSetISetSize(&conjs) > 0);
    printf("conjs: %d\n", pddlSetISetSize(&conjs));
    for (int i = 0; i < pddlSetISetSize(&conjs); ++i){
        const pddl_iset_t *c = pddlSetISetGet(&conjs, i);
        printf("Conj %d:", i);
        PDDL_ISET_FOR_EACH(c, fact){
            printf(" (%s)", C.fdr.var.global_id_to_val[fact]->name);
        }
        printf("\n");
    }
}

TEST_TEAR_DOWN(pot_conj)
{
    pddlSetISetFree(&conjs);
}

TEST(pot_conj_init, pot_conj)
{
    if (pddlSetISetSize(&conjs) == 0)
        return;

    hopt.type = PDDL_HPOT_OPT_STATE_TYPE;

    pddl_pot_conj_t pot;
    int ret = pddlPotConjInit(&pot, &conjs, &hcfg, &C.err);
    if (ret != 0)
        pddlErrPrint(&C.err, 1, stderr);
    assert(ret == 0);

    int hvalue = pddlPotConjEvalMaxFDRState(&pot, &C.fdr.var, C.fdr.init);
    printf("h-value for init: %d\n", hvalue);
    fflush(stdout);
    assert(hvalue == conjs_best_h_value);
    pddlPotConjFree(&pot);
}

TEST(pot_conj_all, pot_conj)
{
    if (pddlSetISetSize(&conjs) == 0)
        return;

    hopt.type = PDDL_HPOT_OPT_ALL_SYNTACTIC_STATES_TYPE;
    hopt.add_state_constr.state.type = PDDL_HPOT_STATE_INIT;

    pddl_pot_conj_t pot;
    int ret = pddlPotConjInit(&pot, &conjs, &hcfg, &C.err);
    if (ret != 0)
        pddlErrPrint(&C.err, 1, stderr);
    assert(ret == 0);

    int hvalue = pddlPotConjEvalMaxFDRState(&pot, &C.fdr.var, C.fdr.init);
    printf("h-value for init: %d\n", hvalue);
    fflush(stdout);
    assert(hvalue == conjs_best_h_value);
    pddlPotConjFree(&pot);
}


#if 0
// It's hard to make the following tests work across different LP solvers...
TEST(hpot_mutex1, hpot)
{
    pddl_hpot_config_opt_all_states_mutex_t cfg_mutex1
            = PDDL_HPOT_CONFIG_OPT_ALL_STATES_MUTEX_INIT;
    cfg_mutex1.mutex_size = 1;
    PDDL_HPOT_CONFIG_ADD(&hcfg, &cfg_mutex1);
    _test_hpot1(&hcfg, task);
}

TEST(hpot_mutex1_cinit, hpot)
{
    pddl_hpot_config_opt_all_states_mutex_t cfg_mutex1_cinit
            = PDDL_HPOT_CONFIG_OPT_ALL_STATES_MUTEX_INIT;
    cfg_mutex1_cinit.mutex_size = 1;
    cfg_mutex1_cinit.add_fdr_state_constr = C.fdr.init;
    PDDL_HPOT_CONFIG_ADD(&hcfg, &cfg_mutex1_cinit);
    _test_hpot1(&hcfg, task);
}

TEST(hpot_mutex2, hpot)
{
    pddl_hpot_config_opt_all_states_mutex_t cfg_mutex2
            = PDDL_HPOT_CONFIG_OPT_ALL_STATES_MUTEX_INIT;
    cfg_mutex2.mutex_size = 2;
    PDDL_HPOT_CONFIG_ADD(&hcfg, &cfg_mutex2);
    _test_hpot1(&hcfg, task);
}

TEST(hpot_mutex2_cinit, hpot)
{
    pddl_hpot_config_opt_all_states_mutex_t cfg_mutex2_cinit
            = PDDL_HPOT_CONFIG_OPT_ALL_STATES_MUTEX_INIT;
    cfg_mutex2_cinit.mutex_size = 2;
    cfg_mutex2_cinit.add_fdr_state_constr = C.fdr.init;
    PDDL_HPOT_CONFIG_ADD(&hcfg, &cfg_mutex2_cinit);
    _test_hpot1(&hcfg, task);
}

TEST(hpot_sampled_states, hpot)
{
    pddl_hpot_config_opt_sampled_states_t cfg_sstates
            = PDDL_HPOT_CONFIG_OPT_SAMPLED_STATES_INIT;
    cfg_sstates.num_samples = 1000;
    PDDL_HPOT_CONFIG_ADD(&hcfg, &cfg_sstates);
    _test_hpot1(&hcfg, task);
}

TEST(hpot_all_sampled_states_cinit, hpot)
{
    pddl_hpot_config_opt_sampled_states_t cfg_sstates_cinit
            = PDDL_HPOT_CONFIG_OPT_SAMPLED_STATES_INIT;
    cfg_sstates_cinit.num_samples = 1000;
    cfg_sstates_cinit.add_fdr_state_constr = C.fdr.init;
    PDDL_HPOT_CONFIG_ADD(&hcfg, &cfg_sstates_cinit);
    _test_hpot1(&hcfg, task);
}

static void _test_hpot(int op_pot, pddl_task_t *task)
{
    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);

    pddl_hpot_config_t cfg = PDDL_HPOT_CONFIG_INIT;
    cfg.disambiguation = 1;
    cfg.weak_disambiguation = 0;
    cfg.op_pot = op_pot;

    pddl_hpot_config_opt_state_t cfg_init = PDDL_HPOT_CONFIG_OPT_STATE_INIT;
    cfg_init.fdr_state = C.fdr.init;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_init);

    pddl_hpot_config_opt_all_syntactic_states_t cfg_all
            = PDDL_HPOT_CONFIG_OPT_ALL_SYNTACTIC_STATES_INIT;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_all);

    pddl_hpot_config_opt_all_syntactic_states_t cfg_all_cinit
            = PDDL_HPOT_CONFIG_OPT_ALL_SYNTACTIC_STATES_INIT;
    cfg_all_cinit.add_fdr_state_constr = C.fdr.init;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_all_cinit);

    pddl_hpot_config_opt_all_states_mutex_t cfg_mutex1
            = PDDL_HPOT_CONFIG_OPT_ALL_STATES_MUTEX_INIT;
    cfg_mutex1.mutex_size = 1;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_mutex1);

    pddl_hpot_config_opt_all_states_mutex_t cfg_mutex1_cinit
            = PDDL_HPOT_CONFIG_OPT_ALL_STATES_MUTEX_INIT;
    cfg_mutex1_cinit.mutex_size = 1;
    cfg_mutex1_cinit.add_fdr_state_constr = C.fdr.init;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_mutex1_cinit);

    pddl_hpot_config_opt_all_states_mutex_t cfg_mutex2
            = PDDL_HPOT_CONFIG_OPT_ALL_STATES_MUTEX_INIT;
    cfg_mutex2.mutex_size = 2;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_mutex2);

    pddl_hpot_config_opt_all_states_mutex_t cfg_mutex2_cinit
            = PDDL_HPOT_CONFIG_OPT_ALL_STATES_MUTEX_INIT;
    cfg_mutex2_cinit.mutex_size = 2;
    cfg_mutex2_cinit.add_fdr_state_constr = C.fdr.init;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_mutex2_cinit);

    pddl_hpot_config_opt_sampled_states_t cfg_sstates
            = PDDL_HPOT_CONFIG_OPT_SAMPLED_STATES_INIT;
    cfg_sstates.num_samples = 1000;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_sstates);

    pddl_hpot_config_opt_sampled_states_t cfg_sstates_cinit
            = PDDL_HPOT_CONFIG_OPT_SAMPLED_STATES_INIT;
    cfg_sstates_cinit.num_samples = 1000;
    cfg_sstates_cinit.add_fdr_state_constr = C.fdr.init;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_sstates_cinit);

    int ret = pddlHPot(&sols, task, &cfg, &C.err);
    if (ret < 0){
        fprintf(stdout, "ret: %d\n", ret);
        pddlPotSolutionsFree(&sols);
        return;
    }
    assert(ret == 0);
    assert(sols.sol_size == 9);

    const pddl_pot_solution_t *sol = sols.sol + 0;
    fprintf(stdout, "init objval: %.0f\n", roundFlt(sol->objval));
    if (op_pot)
        assert(sol->op_pot_size > 0);
    sol = sols.sol + 1;
    fprintf(stdout, "all objval: %.0f\n", roundFlt(sol->objval));
    if (op_pot)
        assert(sol->op_pot_size > 0);
    sol = sols.sol + 2;
    fprintf(stdout, "all+cinit objval: %.0f\n", roundFlt(sol->objval));
    if (op_pot)
        assert(sol->op_pot_size > 0);
    sol = sols.sol + 3;
    fprintf(stdout, "mutex=1 objval: %.0f\n", roundFlt(sol->objval));
    if (op_pot)
        assert(sol->op_pot_size > 0);
    sol = sols.sol + 4;
    fprintf(stdout, "mutex=1+cinit objval: %.0f\n", roundFlt(sol->objval));
    if (op_pot)
        assert(sol->op_pot_size > 0);
    sol = sols.sol + 5;
    fprintf(stdout, "mutex=2 objval: %.0f\n", roundFlt(sol->objval));
    if (op_pot)
        assert(sol->op_pot_size > 0);
    sol = sols.sol + 6;
    fprintf(stdout, "mutex=2+cinit objval: %.0f\n", roundFlt(sol->objval));
    if (op_pot)
        assert(sol->op_pot_size > 0);
    sol = sols.sol + 7;
    fprintf(stdout, "samples=1000 objval: %.0f\n", roundFlt(sol->objval));
    if (op_pot)
        assert(sol->op_pot_size > 0);
    sol = sols.sol + 8;
    fprintf(stdout, "samples=1000+cinit objval: %.0f\n", roundFlt(sol->objval));
    if (op_pot)
        assert(sol->op_pot_size > 0);

    pddlPotSolutionsFree(&sols);
}

TEST(hpot_all, hpot)
{
    _test_hpot(0, task);
}

TEST(hpot_all_op_pot, hpot_all)
{
    _test_hpot(1, task);
}

TEST(hpot_ensemble_sampled_states, hpot_all)
{
    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);

    pddl_hpot_config_t cfg = PDDL_HPOT_CONFIG_INIT;
    cfg.disambiguation = 1;

    pddl_hpot_config_opt_ensemble_sampled_states_t cfg_opt
            = PDDL_HPOT_CONFIG_OPT_ENSEMBLE_SAMPLED_STATES_INIT;
    cfg_opt.num_samples = 10;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_opt);

    int ret = pddlHPot(&sols, task, &cfg, &C.err);
    if (ret < 0){
        fprintf(stdout, "ret: %d\n", ret);
        pddlPotSolutionsFree(&sols);
        return;
    }
    assert(ret == 0);

    for (int i = 0; i < sols.sol_size; ++i){
        const pddl_pot_solution_t *sol = sols.sol + i;
        fprintf(stdout, "objval[%d]: %.0f\n", i, roundFlt(sol->objval));
    }

    pddlPotSolutionsFree(&sols);
}

TEST(hpot_ensemble_diversification, hpot_all)
{
    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);

    pddl_hpot_config_t cfg = PDDL_HPOT_CONFIG_INIT;
    cfg.disambiguation = 1;

    pddl_hpot_config_opt_ensemble_diversification_t cfg_opt
            = PDDL_HPOT_CONFIG_OPT_ENSEMBLE_DIVERSIFICATION_INIT;
    cfg_opt.num_samples = 10;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_opt);

    int ret = pddlHPot(&sols, task, &cfg, &C.err);
    if (ret < 0){
        fprintf(stdout, "ret: %d\n", ret);
        pddlPotSolutionsFree(&sols);
        return;
    }
    assert(ret == 0);

    for (int i = 0; i < sols.sol_size; ++i){
        const pddl_pot_solution_t *sol = sols.sol + i;
        fprintf(stdout, "objval[%d]: %.0f\n", i, roundFlt(sol->objval));
    }

    pddlPotSolutionsFree(&sols);
}

TEST(hpot_ensemble_mutex_rand, hpot_all)
{
    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);

    pddl_hpot_config_t cfg = PDDL_HPOT_CONFIG_INIT;
    cfg.disambiguation = 1;

    pddl_hpot_config_opt_ensemble_all_states_mutex_t cfg_opt
            = PDDL_HPOT_CONFIG_OPT_ENSEMBLE_ALL_STATES_MUTEX_INIT;
    cfg_opt.cond_size = 1;
    cfg_opt.mutex_size = 1;
    cfg_opt.num_rand_samples = 10;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_opt);

    int ret = pddlHPot(&sols, task, &cfg, &C.err);
    if (ret < 0){
        fprintf(stdout, "ret: %d\n", ret);
        pddlPotSolutionsFree(&sols);
        return;
    }
    assert(ret == 0);

    for (int i = 0; i < sols.sol_size; ++i){
        const pddl_pot_solution_t *sol = sols.sol + i;
        fprintf(stdout, "objval[%d]: %.0f\n", i, roundFlt(sol->objval));
    }

    pddlPotSolutionsFree(&sols);
}

TEST(hpot_ensemble_mutex1, hpot_all)
{
    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);

    pddl_hpot_config_t cfg = PDDL_HPOT_CONFIG_INIT;
    cfg.disambiguation = 1;

    pddl_hpot_config_opt_ensemble_all_states_mutex_t cfg_opt
            = PDDL_HPOT_CONFIG_OPT_ENSEMBLE_ALL_STATES_MUTEX_INIT;
    cfg_opt.cond_size = 1;
    cfg_opt.mutex_size = 1;
    cfg_opt.num_rand_samples = 0;
    PDDL_HPOT_CONFIG_ADD(&cfg, &cfg_opt);

    int ret = pddlHPot(&sols, task, &cfg, &C.err);
    if (ret < 0){
        fprintf(stdout, "ret: %d\n", ret);
        pddlPotSolutionsFree(&sols);
        return;
    }
    assert(ret == 0);

    for (int i = 0; i < sols.sol_size; ++i){
        const pddl_pot_solution_t *sol = sols.sol + i;
        fprintf(stdout, "objval[%d]: %.0f\n", i, roundFlt(sol->objval));
    }

    pddlPotSolutionsFree(&sols);
}
#endif

/*
 * pddlRandomWalkSampleState() returns the cost of the walk: in the tiny
 * task, the state (x, y) is reached from (0, 0) only by x times an
 * operator on x (cost 1 each) and y times y01 (cost 2), so the walk has
 * x + y steps and the cost x + 2y. COST may be NULL.
 */
TEST_ONCE(random_walk_cost)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr);
    pddl_random_walk_t rw;
    pddlRandomWalkInitSeed(&rw, &fdr, NULL, 42);
    int state[2];
    int num_nonzero = 0;
    for (int i = 0; i < 200; ++i){
        int cost = -1;
        int steps = pddlRandomWalkSampleState(&rw, fdr.init, 10, state,
                                              &cost);
        assert(steps == state[0] + state[1]);
        assert(cost == state[0] + 2 * state[1]);
        if (cost > 0)
            ++num_nonzero;
    }
    assert(num_nonzero > 0);

    int steps = pddlRandomWalkSampleState(&rw, fdr.init, 10, state, NULL);
    assert(steps == state[0] + state[1]);

    pddlRandomWalkFree(&rw);
    pddlFDRFree(&fdr);
}
