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

/**
 * Checks the backward operator-potential heuristic of SOL along the plan
 * stored in C.plan_file_path. Nothing is checked if there is no plan or
 * SOL has no operator potentials.
 *
 * The heuristic starts with h^P of the last (goal) state of the plan and
 * goes backwards over the plan adding the operator potential of each
 * operator. For every state s_i of the plan with the h-value h_i:
 * - if ADMISSIBLE is true, h_i <= g_i (the cost of the plan prefix) and
 *   h_i <= h^P(s_i);
 * - if ADMISSIBLE is false (init-count), h_i is at most the number of
 *   variables of s_i not set to their initial values;
 * - in normalized tasks, h_i = h^P(s_i).
 * TOL is the tolerance of a single step; it is multiplied by the number
 * of summed values.
 */
static void checkBwOpPotPlan(const pddl_fdr_t *fdr,
                             const pddl_pot_solution_t *sol,
                             pddl_bool_t admissible,
                             double tol)
{
    if (C.plan_file_path[0] == '\x0' || sol->op_pot == NULL)
        return;

    pddl_plan_file_fdr_t plan;
    int ret = pddlPlanFileFDRInit(&plan, fdr, C.plan_file_path, &C.err);
    if (ret != 0){
        pddlErrClear(&C.err);
        return;
    }
    int n = plan.state_size;
    assert(n >= 1);
    assert(pddlIVecSize(&plan.op) == n - 1);
    assert(sol->op_pot_size == fdr->op.op_size);

    // g[i] is the cost of the plan prefix leading to plan.state[i]
    int *g = PDDL_ALLOC_ARR(int, n);
    g[0] = 0;
    for (int i = 0; i < n - 1; ++i)
        g[i + 1] = g[i] + fdr->op.op[pddlIVecGet(&plan.op, i)]->cost;

    pddl_bool_t normalized = fdrIsNormalized(fdr);
    double h = pddlPotSolutionEvalFDRStateFlt(sol, &fdr->var,
                                              plan.state[n - 1]);
    for (int i = n - 1; i >= 0; --i){
        // The operator plan.op[i] leads from plan.state[i] to
        // plan.state[i + 1]
        if (i < n - 1)
            h += sol->op_pot[pddlIVecGet(&plan.op, i)];
        double step_tol = tol * (n - i);
        const int *state = plan.state[i];
        double hp = pddlPotSolutionEvalFDRStateFlt(sol, &fdr->var, state);

        if (admissible){
            assert(h <= g[i] + step_tol);
            assert(h <= hp + step_tol);

        }else{
            int num_diff = 0;
            for (int var = 0; var < fdr->var.var_size; ++var){
                if (state[var] != fdr->init[var])
                    ++num_diff;
            }
            assert(h <= num_diff + step_tol);
        }

        if (normalized)
            assert(fabs(h - hp) <= step_tol);
    }

    PDDL_FREE(g);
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
    checkBwOpPotPlan(fdr, sol, pddl_true, tol);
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

/** Inits the tiny task (see tinyTaskInit()) with the goal x = 2 only, so
 *  that D_G(y) = {y = 0, y = 1} */
static void tinyTaskGoalXInit(pddl_fdr_t *fdr)
{
    tinyTaskInit(fdr);
    pddlFDRPartStateFree(&fdr->goal);
    pddlFDRPartStateInit(&fdr->goal);
    setPartState(&fdr->goal, (int[]){ 0, 2, END });
}

/** Solves POT without operator-potentials and returns the objective
 *  value */
static double potSolveObjval(const pddl_pot_t *pot)
{
    pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;
    pddl_pot_solution_t sol;
    pddlPotSolutionInit(&sol);
    int ret = pddlPotSolve(pot, &sol_cfg, &sol, &C.err);
    assert(ret == 0);
    assert(sol.found);
    assert(sol.is_backward);
    double objval = sol.objval;
    pddlPotSolutionFree(&sol);
    return objval;
}

/*
 * The goal-states objective on the tiny task with the goal x = 2: it is
 * P(x=2) + minP({y=0, y=1}), whose maximum is 2, the cost of the cheapest
 * goal state (2, 0). The minP variable of D_G(y) is added by the first
 * call of pddlPotSetObjGoalStates() and reused by the next ones, also
 * after the objective was changed in between. Skipped without an LP
 * solver.
 */
TEST_ONCE(pot_bw_goal_states_tiny)
{
    if (!pddlLPSolverAvailable(PDDL_LP_DEFAULT))
        return;

    pddl_fdr_t fdr;
    tinyTaskGoalXInit(&fdr);
    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.fdr = &fdr;
    cfg.backward = pddl_true;
    pddl_pot_t pot;
    int ret = pddlPotInit(&pot, &cfg);
    assert(ret == 0);

    // All preconditions are single facts, so there is no auxiliary
    // variable before the objective is set
    assert(pot.var_size == fdr.var.global_id_size);
    pddlPotSetObjGoalStates(&pot);
    assert(pot.var_size == fdr.var.global_id_size + 1);
    assert(fabs(potSolveObjval(&pot) - 2.) <= BW_EPS);

    // A solve with another objective in between
    pddlPotSetObjFDRAllSyntacticStates(&pot, &fdr.var);
    potSolveObjval(&pot);

    pddlPotSetObjGoalStates(&pot);
    assert(pot.var_size == fdr.var.global_id_size + 1);
    assert(fabs(potSolveObjval(&pot) - 2.) <= BW_EPS);

    pddlPotFree(&pot);
    pddlFDRFree(&fdr);
}

/*
 * pddlPotSetObjGoalStates() panics on a forward pot.
 */
TEST_PANIC_ONCE(pot_fw_set_obj_goal_states)
{
    pddl_fdr_t fdr;
    tinyTaskGoalXInit(&fdr);
    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.fdr = &fdr;
    pddl_pot_t pot;
    int ret = pddlPotInit(&pot, &cfg);
    assert(ret == 0);
    pddlPotSetObjGoalStates(&pot);
}

/** Stores into STATE the state reached from the initial state by the
 *  first applicable operator, or the initial state if there is none */
static void stateAfterOneOp(int *state)
{
    const pddl_fdr_t *fdr = &C.fdr;
    for (int opi = 0; opi < fdr->op.op_size; ++opi){
        const pddl_fdr_op_t *op = fdr->op.op[opi];
        if (pddlFDROpIsApplicable(op, fdr->init)){
            pddlFDROpApplyOnState(op, fdr->var.var_size, fdr->init, state);
            return;
        }
    }
    memcpy(state, fdr->init, sizeof(int) * fdr->var.var_size);
}

/** Checks that the objective value of the goal-states solution SOL is at
 *  most h^P of the last state of the plan in C.plan_file_path (if any),
 *  which is a reachable goal state */
static void checkBwGoalStatesPlan(const pddl_pot_solution_t *sol)
{
    if (C.plan_file_path[0] == '\x0')
        return;

    pddl_plan_file_fdr_t plan;
    int ret = pddlPlanFileFDRInit(&plan, &C.fdr, C.plan_file_path, &C.err);
    if (ret != 0){
        pddlErrClear(&C.err);
        return;
    }
    assert(plan.state_size > 0);
    double hg = pddlPotSolutionEvalFDRStateFlt(sol, &C.fdr.var,
                                               plan.state[plan.state_size - 1]);
    assert(sol->objval <= hg + bwTol(&C.fdr, sol));
    pddlPlanFileFDRFree(&plan);
}

/** Returns sum_V min_{f in D_G(V)} P(f) of FDR for the potentials of SOL,
 *  where D_G(V) is the goal fact if V is in the goal, and all values of V
 *  otherwise (no disambiguation) */
static double goalStatesSum(const pddl_fdr_t *fdr,
                            const pddl_pot_solution_t *sol)
{
    const pddl_fdr_vars_t *vars = &fdr->var;
    double sum = 0.;
    for (int var = 0; var < vars->var_size; ++var){
        int goal_val = pddlFDRPartStateGet(&fdr->goal, var);
        if (goal_val >= 0){
            sum += sol->pot[vars->var[var].val[goal_val].global_id];
        }else{
            double m = INFINITY;
            for (int val = 0; val < vars->var[var].val_size; ++val){
                int id = vars->var[var].val[val].global_id;
                m = fmin(m, sol->pot[id]);
            }
            sum += m;
        }
    }
    return sum;
}

/** Checks that the objective value of the goal-states solution SOL equals
 *  goalStatesSum() */
static void checkBwGoalStatesObjval(const pddl_pot_solution_t *sol)
{
    double sum = goalStatesSum(&C.fdr, sol);
    assert(fabs(sol->objval - sum) <= bwTol(&C.fdr, sol));
}

/** Solves POT without operator-potentials into SOL */
static void potSolveSol(const pddl_pot_t *pot, pddl_pot_solution_t *sol)
{
    pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;
    pddlPotSolutionInit(sol);
    int ret = pddlPotSolve(pot, &sol_cfg, sol, &C.err);
    assert(ret == 0);
    assert(sol->found);
}

/*
 * The goal-states lower bound constraint on the tiny task with the goal
 * x = 2, whose goal-states maximum is 2 (see pot_bw_goal_states_tiny),
 * with the all-syntactic-states objective:
 * - with RHS 2, the solution has the goal-states sum at least 2 and the
 *   objective value is not higher than without the constraint;
 * - with RHS 3, above the maximum, the LP is infeasible;
 * - after the reset, the objective value is the unconstrained one again.
 * Skipped without an LP solver.
 */
TEST_ONCE(pot_bw_goal_states_lb_tiny)
{
    if (!pddlLPSolverAvailable(PDDL_LP_DEFAULT))
        return;

    pddl_fdr_t fdr;
    tinyTaskGoalXInit(&fdr);
    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.fdr = &fdr;
    cfg.backward = pddl_true;
    pddl_pot_t pot;
    int ret = pddlPotInit(&pot, &cfg);
    assert(ret == 0);
    pddlPotSetObjFDRAllSyntacticStates(&pot, &fdr.var);

    pddl_pot_solution_t sol0;
    potSolveSol(&pot, &sol0);

    pddlPotSetGoalStatesLowerBoundConstr(&pot, 2.);
    pddl_pot_solution_t sol;
    potSolveSol(&pot, &sol);
    assert(goalStatesSum(&fdr, &sol) >= 2. - bwTol(&fdr, &sol));
    assert(sol.objval <= sol0.objval + bwTol(&fdr, &sol0));
    pddlPotSolutionFree(&sol);

    // The constraint replaces the previous one
    pddlPotSetGoalStatesLowerBoundConstr(&pot, 3.);
    pddl_pot_solve_config_t sol_cfg = PDDL_POT_SOLVE_CONFIG_INIT;
    pddlPotSolutionInit(&sol);
    ret = pddlPotSolve(&pot, &sol_cfg, &sol, &C.err);
    assert(ret != 0);
    assert(!sol.found);
    assert(!sol.error);
    pddlPotSolutionFree(&sol);

    pddlPotResetGoalStatesLowerBoundConstr(&pot);
    potSolveSol(&pot, &sol);
    assert(fabs(sol.objval - sol0.objval) <= bwTol(&fdr, &sol0));
    pddlPotSolutionFree(&sol);

    pddlPotSolutionFree(&sol0);
    pddlPotFree(&pot);
    pddlFDRFree(&fdr);
}

/*
 * The goal-states lower bound constraint works also in a forward pot
 * (without disambiguation): with the all-syntactic-states objective and
 * the constraint with RHS -0.125, which the zero potentials satisfy, the LP
 * is solved, the goal-states sum is at least -0.125, and the objective value
 * is not higher than without the constraint. After the reset, the objective
 * value is the unconstrained one again.
 *
 * RHS is not 0, because the LP solver can then wrongly report the LP as
 * infeasible due to rounding errors. The value is the same as the step used
 * for relaxing the constraint in pddlHPot().
 */
TEST(pot_goal_states_lb, pot)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_pot_config_t cfg = PDDL_POT_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    pddl_pot_t pot;
    if (pddlPotInit(&pot, &cfg) != 0)
        return;
    pddlPotSetObjFDRAllSyntacticStates(&pot, &C.fdr.var);

    pddl_pot_solution_t sol0;
    potSolveSol(&pot, &sol0);
    assert(!sol0.is_backward);

    const double rhs = -0.125;
    pddlPotSetGoalStatesLowerBoundConstr(&pot, rhs);
    pddl_pot_solution_t sol;
    potSolveSol(&pot, &sol);
    assert(goalStatesSum(&C.fdr, &sol) >= rhs - bwTol(&C.fdr, &sol));
    assert(sol.objval <= sol0.objval + bwTol(&C.fdr, &sol0));
    pddlPotSolutionFree(&sol);

    pddlPotResetGoalStatesLowerBoundConstr(&pot);
    potSolveSol(&pot, &sol);
    assert(fabs(sol.objval - sol0.objval) <= bwTol(&C.fdr, &sol0));
    pddlPotSolutionFree(&sol);

    pddlPotSolutionFree(&sol0);
    pddlPotFree(&pot);
}

/** Runs pddlHPot() with CFG, whose criteria are all backward, with
 *  integer, real, and no operator-potentials. Every returned solution
 *  must pass checkBw() and CHECK (if non-NULL). */
static void hpotBwRun(const pddl_hpot_config_t *_cfg,
                      void (*check)(const pddl_pot_solution_t *sol))
{
    static const pddl_hpot_op_pot_t op_pots[] = {
        PDDL_HPOT_OP_POT_INT,
        PDDL_HPOT_OP_POT_REAL,
        PDDL_HPOT_OP_POT_NONE,
    };
    for (int i = 0; i < 3; ++i){
        pddl_hpot_config_t cfg = *_cfg;
        cfg.op_pot = op_pots[i];

        pddl_pot_solutions_t sols;
        pddlPotSolutionsInit(&sols);
        pddl_hpot_status_t st = pddlHPot(&sols, &cfg, &C.err);
        switch (st){
        case PDDL_HPOT_ERR:
            pddlErrPrint(&C.err, 1, stderr);
            assert(0);
            break;
        case PDDL_HPOT_NOT_FOUND:
            // Zero potentials are always a solution of a backward LP
            assert(0);
            break;
        case PDDL_HPOT_UNSOLVABLE:
            assert(sols.unsolvable);
            assert(sols.sol_size == 0);
            pddlPotSolutionsFree(&sols);
            return;
        case PDDL_HPOT_FOUND:
            break;
        }

        assert(sols.sol_size == cfg.opt_size);
        assert(sols.backward_size == sols.sol_size);
        assert(sols.forward_size == 0);
        for (int si = 0; si < sols.sol_size; ++si){
            const pddl_pot_solution_t *sol = sols.sol + si;
            assert(sol->is_backward);
            pddl_bool_t has_op_pot = (cfg.op_pot != PDDL_HPOT_OP_POT_NONE);
            assert((sol->op_pot != NULL) == has_op_pot);
            checkBw(&C.fdr, sol);
            if (check != NULL)
                check(sol);
        }
        pddlPotSolutionsFree(&sols);
    }
}

static int bw_state[1024];

/** The objective value of a BW state solution is the h-value of
 *  bw_state */
static void checkBwStateObjval(const pddl_pot_solution_t *sol)
{
    double h = pddlPotSolutionEvalFDRStateFlt(sol, &C.fdr.var, bw_state);
    assert(fabs(sol->objval - h) <= bwTol(&C.fdr, sol));
}

/*
 * Backward potentials maximizing the h-value of the state reached by one
 * operator from the initial state: every solution is backward, passes the
 * checks of backward potentials, and its objective value is the h-value
 * of the state.
 */
TEST(hpot_bw_state, hpot)
{
    assert(C.fdr.var.var_size <= 1024);
    stateAfterOneOp(bw_state);
    hopt.type = PDDL_HPOT_OPT_BW_STATE_TYPE;
    hopt.state.type = PDDL_HPOT_STATE_CUSTOM;
    hopt.state.fdr_state = bw_state;
    hpotBwRun(&hcfg, checkBwStateObjval);
}

/*
 * Backward potentials maximizing the average h-value over all syntactic
 * states: every solution is backward and passes the checks of backward
 * potentials.
 */
TEST(hpot_bw_all_states, hpot)
{
    hopt.type = PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE;
    hpotBwRun(&hcfg, NULL);
}

/*
 * Same as hpot_bw_all_states, with the additional constraint on the
 * h-value of the state reached by one operator from the initial state.
 */
TEST(hpot_bw_all_states_cstate, hpot)
{
    assert(C.fdr.var.var_size <= 1024);
    stateAfterOneOp(bw_state);
    hopt.type = PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE;
    hopt.add_state_constr.state.type = PDDL_HPOT_STATE_CUSTOM;
    hopt.add_state_constr.state.fdr_state = bw_state;
    hopt.add_state_constr.coef = 0.5;
    hpotBwRun(&hcfg, NULL);
}

/*
 * Backward potentials maximizing the goal-states objective (with
 * disambiguation): every solution is backward, passes the checks of
 * backward potentials, and its objective value is a lower bound on the
 * h-value of the goal state reached by the reference plan.
 */
TEST(hpot_bw_goal_states, hpot)
{
    hopt.type = PDDL_HPOT_OPT_BW_GOAL_STATES_TYPE;
    hpotBwRun(&hcfg, checkBwGoalStatesPlan);
}

/** Checks of a goal-states solution without disambiguation */
static void checkBwGoalStatesNoDisamb(const pddl_pot_solution_t *sol)
{
    checkBwGoalStatesObjval(sol);
    checkBwGoalStatesPlan(sol);
}

/*
 * Same as hpot_bw_goal_states without disambiguation, where the objective
 * value is also checked against sum_V min_{f in D_G(V)} P(f) computed from
 * the returned potentials.
 */
TEST(hpot_bw_goal_states_no_disamb, hpot)
{
    hcfg.disambiguation = pddl_false;
    hopt.type = PDDL_HPOT_OPT_BW_GOAL_STATES_TYPE;
    hpotBwRun(&hcfg, checkBwGoalStatesNoDisamb);
}

/*
 * Backward potentials maximizing the average h-value over all syntactic
 * states while preserving the maximal goal-states lower bound: every
 * solution is backward and passes the checks of backward potentials.
 */
TEST(hpot_bw_all_states_cgoal, hpot)
{
    hopt.type = PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE;
    hopt.add_goal_constr = pddl_true;
    hpotBwRun(&hcfg, NULL);
}

/** Runs pddlHPot() with CFG consisting of one backward criterion and
 *  stores its solution in SOLS. Returns false (with SOLS freed) if the
 *  task was proved unsolvable. */
static pddl_bool_t hpotBwRun1(const pddl_hpot_config_t *cfg,
                              pddl_pot_solutions_t *sols)
{
    pddlPotSolutionsInit(sols);
    pddl_hpot_status_t st = pddlHPot(sols, cfg, &C.err);
    switch (st){
    case PDDL_HPOT_ERR:
        pddlErrPrint(&C.err, 1, stderr);
        assert(0);
        break;
    case PDDL_HPOT_NOT_FOUND:
        // Zero potentials are always a solution of a backward LP
        assert(0);
        break;
    case PDDL_HPOT_UNSOLVABLE:
        pddlPotSolutionsFree(sols);
        return pddl_false;
    case PDDL_HPOT_FOUND:
        break;
    }
    assert(sols->sol_size == 1);
    assert(sols->sol[0].is_backward);
    return pddl_true;
}

/*
 * Same as hpot_bw_all_states_cgoal without disambiguation, where the
 * goal-states sum of every solution is checked against the maximum x of
 * the goal-states objective computed with the same configuration: it is
 * at least x minus the largest relaxation of the constraint (8 * 0.125).
 */
TEST(hpot_bw_all_states_cgoal_no_disamb, hpot)
{
    static const pddl_hpot_op_pot_t op_pots[] = {
        PDDL_HPOT_OP_POT_INT,
        PDDL_HPOT_OP_POT_REAL,
        PDDL_HPOT_OP_POT_NONE,
    };
    for (int i = 0; i < 3; ++i){
        pddl_hpot_config_t cfg = hcfg;
        cfg.disambiguation = pddl_false;
        cfg.op_pot = op_pots[i];

        pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
        opt.type = PDDL_HPOT_OPT_BW_GOAL_STATES_TYPE;
        cfg.opt = &opt;
        pddl_pot_solutions_t sols;
        if (!hpotBwRun1(&cfg, &sols))
            return;
        double x = sols.sol[0].objval;
        pddlPotSolutionsFree(&sols);

        opt.type = PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE;
        opt.add_goal_constr = pddl_true;
        pddl_bool_t found = hpotBwRun1(&cfg, &sols);
        assert(found);
        const pddl_pot_solution_t *sol = sols.sol;
        checkBw(&C.fdr, sol);
        double g = goalStatesSum(&C.fdr, sol);
        assert(g >= x - 1. - bwTol(&C.fdr, sol));
        pddlPotSolutionsFree(&sols);
    }
}

/*
 * A configuration mixing a forward and two backward criteria returns the
 * solutions in the order of the criteria, with their directions and the
 * direction counters set accordingly.
 */
TEST(hpot_mixed_directions, hpot)
{
    pddl_hpot_config_opt_t opts[3] = {
        PDDL_HPOT_CONFIG_OPT_INIT,
        PDDL_HPOT_CONFIG_OPT_INIT,
        PDDL_HPOT_CONFIG_OPT_INIT,
    };
    opts[0].type = PDDL_HPOT_OPT_ALL_SYNTACTIC_STATES_TYPE;
    opts[1].type = PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE;
    opts[2].type = PDDL_HPOT_OPT_BW_GOAL_STATES_TYPE;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = opts;
    cfg.opt_size = 3;

    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);
    pddl_hpot_status_t st = pddlHPot(&sols, &cfg, &C.err);
    switch (st){
    case PDDL_HPOT_ERR:
    case PDDL_HPOT_NOT_FOUND:
        pddlErrPrint(&C.err, 1, stderr);
        assert(0);
        break;
    case PDDL_HPOT_UNSOLVABLE:
        assert(sols.unsolvable);
        pddlPotSolutionsFree(&sols);
        return;
    case PDDL_HPOT_FOUND:
        break;
    }

    // The forward LP can be infeasible, the backward LPs cannot
    assert(sols.sol_size == 2 || sols.sol_size == 3);
    int fw = sols.sol_size - 2;
    assert(sols.forward_size == fw);
    assert(sols.backward_size == 2);
    for (int i = 0; i < sols.sol_size; ++i)
        assert(sols.sol[i].is_backward == (i >= fw));
    pddlPotSolutionsFree(&sols);
}

/*
 * pddlHeurPot() rejects backward potentials (unless the task is proved
 * unsolvable, in which case it returns the dead-end heuristic).
 */
TEST(hpot_bw_heur_pot_err, hpot)
{
    hopt.type = PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE;
    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);
    pddl_hpot_status_t st = pddlHPot(&sols, &hcfg, &C.err);
    pddlPotSolutionsFree(&sols);
    assert(st == PDDL_HPOT_FOUND || st == PDDL_HPOT_UNSOLVABLE);
    if (st == PDDL_HPOT_UNSOLVABLE)
        return;

    assert(!pddlErrIsSet(&C.err));
    pddl_heur_t *h = pddlHeurPot(&hcfg, &C.err);
    assert(h == NULL);
    assert(pddlErrIsSet(&C.err));
    pddlErrClear(&C.err);
}

/*
 * .hmax0 is rejected for all backward criteria (including init-count).
 */
TEST(hpot_config_check_bw_hmax0, hpot)
{
    static const pddl_hpot_opt_type_t types[] = {
        PDDL_HPOT_OPT_BW_STATE_TYPE,
        PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE,
        PDDL_HPOT_OPT_BW_GOAL_STATES_TYPE,
        PDDL_HPOT_OPT_BW_INIT_COUNT_TYPE,
    };
    for (int i = 0; i < (int)(sizeof(types) / sizeof(types[0])); ++i){
        pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
        opt.type = types[i];
        opt.state.type = PDDL_HPOT_STATE_CUSTOM;
        opt.state.fdr_state = C.fdr.init;
        pddl_hpot_config_t cfg = hcfg;
        cfg.opt = &opt;
        configCheckOk(&cfg);

        opt.hmax0 = pddl_true;
        configCheckFails(&cfg);
    }
}

/*
 * The backward state criterion accepts only a custom state: the initial
 * state and no state are rejected.
 */
TEST(hpot_config_check_bw_state, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_BW_STATE_TYPE;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;

    opt.state.type = PDDL_HPOT_STATE_INIT;
    configCheckFails(&cfg);

    opt.state.type = PDDL_HPOT_STATE_NONE;
    configCheckFails(&cfg);

    opt.state.type = PDDL_HPOT_STATE_CUSTOM;
    opt.state.fdr_state = C.fdr.init;
    configCheckOk(&cfg);
}

/*
 * .add_state_constr of the backward criteria: the all-syntactic-states
 * criterion accepts no state or a custom state but not the initial
 * state; the state, goal-states and init-count criteria accept no state
 * only.
 */
TEST(hpot_config_check_bw_add_state_constr, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckOk(&cfg);

    opt.add_state_constr.state.type = PDDL_HPOT_STATE_CUSTOM;
    opt.add_state_constr.state.fdr_state = C.fdr.init;
    configCheckOk(&cfg);

    opt.add_state_constr.state.type = PDDL_HPOT_STATE_INIT;
    opt.add_state_constr.state.fdr_state = NULL;
    configCheckFails(&cfg);

    static const pddl_hpot_opt_type_t types[] = {
        PDDL_HPOT_OPT_BW_STATE_TYPE,
        PDDL_HPOT_OPT_BW_GOAL_STATES_TYPE,
        PDDL_HPOT_OPT_BW_INIT_COUNT_TYPE,
    };
    for (int i = 0; i < (int)(sizeof(types) / sizeof(types[0])); ++i){
        pddl_hpot_config_opt_t opt2 = PDDL_HPOT_CONFIG_OPT_INIT;
        opt2.type = types[i];
        opt2.state.type = PDDL_HPOT_STATE_CUSTOM;
        opt2.state.fdr_state = C.fdr.init;
        pddl_hpot_config_t cfg2 = hcfg;
        cfg2.opt = &opt2;
        configCheckOk(&cfg2);

        opt2.add_state_constr.state.type = PDDL_HPOT_STATE_CUSTOM;
        opt2.add_state_constr.state.fdr_state = C.fdr.init;
        configCheckFails(&cfg2);
    }
}

/*
 * .add_goal_constr is accepted only by the backward all-syntactic-states
 * criterion, and only without .add_state_constr.
 */
TEST(hpot_config_check_add_goal_constr, hpot)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE;
    opt.add_goal_constr = pddl_true;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = &opt;
    configCheckOk(&cfg);

    opt.add_state_constr.state.type = PDDL_HPOT_STATE_CUSTOM;
    opt.add_state_constr.state.fdr_state = C.fdr.init;
    configCheckFails(&cfg);

    static const pddl_hpot_opt_type_t types[] = {
        PDDL_HPOT_OPT_STATE_TYPE,
        PDDL_HPOT_OPT_ALL_SYNTACTIC_STATES_TYPE,
        PDDL_HPOT_OPT_BW_STATE_TYPE,
        PDDL_HPOT_OPT_BW_GOAL_STATES_TYPE,
        PDDL_HPOT_OPT_BW_INIT_COUNT_TYPE,
    };
    for (int i = 0; i < (int)(sizeof(types) / sizeof(types[0])); ++i){
        pddl_hpot_config_opt_t opt2 = PDDL_HPOT_CONFIG_OPT_INIT;
        opt2.type = types[i];
        opt2.state.type = PDDL_HPOT_STATE_CUSTOM;
        opt2.state.fdr_state = C.fdr.init;
        pddl_hpot_config_t cfg2 = hcfg;
        cfg2.opt = &opt2;
        configCheckOk(&cfg2);

        opt2.add_goal_constr = pddl_true;
        configCheckFails(&cfg2);
    }
}

/** Runs pddlHPot() with CFG consisting of a single init-count criterion
 *  and stores the solution in SOLS; checks the parts of the solution that
 *  do not depend on disambiguation: the direction, the potentials (0
 *  exactly on the facts of the initial state of FDR), and h(I) = 0. */
static void initCountRun(const pddl_hpot_config_t *cfg,
                         const pddl_fdr_t *fdr,
                         pddl_pot_solutions_t *sols)
{
    pddlPotSolutionsInit(sols);
    pddl_hpot_status_t st = pddlHPot(sols, cfg, &C.err);
    if (st != PDDL_HPOT_FOUND)
        pddlErrPrint(&C.err, 1, stderr);
    assert(st == PDDL_HPOT_FOUND);
    assert(sols->sol_size == 1);
    assert(sols->backward_size == 1);
    assert(sols->forward_size == 0);

    const pddl_pot_solution_t *sol = sols->sol;
    assert(sol->is_backward);
    assert(sol->inadmissible);
    assert(sol->pot_size == fdr->var.global_id_size);
    assert(sol->op_pot_size == fdr->op.op_size);
    for (int var = 0; var < fdr->var.var_size; ++var){
        for (int val = 0; val < fdr->var.var[var].val_size; ++val){
            int id = fdr->var.var[var].val[val].global_id;
            assert(sol->pot[id] == (val == fdr->init[var] ? 0. : 1.));
        }
    }
    assert(pddlPotSolutionEvalFDRState(sol, &fdr->var, fdr->init) == 0);
}

/** Returns the init-count operator potential of OP without
 *  disambiguation: for every effect variable V with the initial value i,
 *  [pre(V) is set and differs from i] - [eff(V) differs from i] */
static int initCountOpPotNoDisamb(const pddl_fdr_t *fdr,
                                  const pddl_fdr_op_t *op)
{
    int q = 0;
    for (int i = 0; i < op->eff.fact_size; ++i){
        int var = op->eff.fact[i].var;
        int init_val = fdr->init[var];
        int pre_val = pddlFDRPartStateGet(&op->pre, var);
        if (pre_val >= 0 && pre_val != init_val)
            q += 1;
        if (op->eff.fact[i].val != init_val)
            q -= 1;
    }
    return q;
}

/*
 * Init-count on the tiny task (initial state (0, 0)) extended with
 * operators covering all cases of the operator potential of an effect
 * variable: the precondition is the initial value (x01, y01: -1), a
 * different value while the effect is not the initial value (x12: 0) or
 * is (x10: +1), or it is not set while the effect is the initial value
 * (xany0: 0) or is not (yany1: -1); x01y01 sums two variables (-2). It
 * needs no LP solver.
 */
TEST_ONCE(hpot_bw_init_count_tiny)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr);
    addOp(&fdr, "x10", 1, (int[]){ 0, 1, END }, (int[]){ 0, 0, END });
    addOp(&fdr, "xany0", 1, (int[]){ END }, (int[]){ 0, 0, END });
    addOp(&fdr, "yany1", 1, (int[]){ END }, (int[]){ 1, 1, END });
    addOp(&fdr, "x01y01", 1, (int[]){ 0, 0, 1, 0, END },
          (int[]){ 0, 1, 1, 1, END });
    static const int exp_q[] = { -1, 0, -1, 1, 0, -1, -2 };
    assert(fdr.op.op_size == 7);

    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_BW_INIT_COUNT_TYPE;
    pddl_hpot_config_t cfg = PDDL_HPOT_CONFIG_INIT;
    cfg.fdr = &fdr;
    cfg.disambiguation = pddl_false;
    cfg.opt = &opt;
    cfg.opt_size = 1;

    pddl_pot_solutions_t sols;
    initCountRun(&cfg, &fdr, &sols);
    for (int oi = 0; oi < fdr.op.op_size; ++oi){
        assert(sols.sol->op_pot[oi] == exp_q[oi]);
        assert(initCountOpPotNoDisamb(&fdr, fdr.op.op[oi]) == exp_q[oi]);
    }
    pddlPotSolutionsFree(&sols);
    pddlFDRFree(&fdr);
}

/** Checks that the init-count op-potentials of SOL are a lower bound on
 *  the change of the h-value in the backward direction, Q(o) <= h(s) -
 *  h(o[s]), on all transitions reachable from STATE within DEPTH + 1
 *  steps, and that they are exact if NORMALIZED is true */
static void checkInitCountTrans(const pddl_fdr_t *fdr,
                                const int *state,
                                const pddl_pot_solution_t *sol,
                                pddl_bool_t normalized,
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
        double q = sol->op_pot[opi];
        assert(q <= hs - ht);
        if (normalized)
            assert(q == hs - ht);

        if (depth > 0)
            checkInitCountTrans(fdr, state2, sol, normalized, depth - 1);
    }
}

/*
 * Init-count with and without disambiguation: the potentials are 0
 * exactly on the facts of the initial state, the op-potentials are a
 * lower bound on the change of the h-value in the backward direction on
 * the transitions reachable from the initial state (exact in normalized
 * tasks), they equal the formula without disambiguation, and
 * disambiguation can only increase them (except for unreachable
 * operators, whose op-potential is 0).
 */
TEST(hpot_bw_init_count, hpot)
{
    hopt.type = PDDL_HPOT_OPT_BW_INIT_COUNT_TYPE;
    pddl_bool_t normalized = fdrIsNormalized(&C.fdr);
    size_t state_size = sizeof(int) * C.fdr.var.var_size;
    int *state = alloca(state_size);

    for (int disamb = 0; disamb < 2; ++disamb){
        pddl_hpot_config_t cfg = hcfg;
        cfg.disambiguation = disamb;
        pddl_pot_solutions_t sols;
        initCountRun(&cfg, &C.fdr, &sols);
        const pddl_pot_solution_t *sol = sols.sol;

        for (int oi = 0; oi < C.fdr.op.op_size; ++oi){
            int exp_q = initCountOpPotNoDisamb(&C.fdr, C.fdr.op.op[oi]);
            if (disamb){
                assert(sol->op_pot[oi] >= exp_q || sol->op_pot[oi] == 0);
            }else{
                assert(sol->op_pot[oi] == exp_q);
            }
        }

        memcpy(state, C.fdr.init, state_size);
        checkInitCountTrans(&C.fdr, state, sol, normalized, 2);
        checkBwOpPotPlan(&C.fdr, sol, pddl_false, BW_EPS);
        pddlPotSolutionsFree(&sols);
    }
}

/*
 * A configuration with goal-count and init-count returns one forward and
 * one backward solution, in this order.
 */
TEST(hpot_mixed_counting, hpot)
{
    pddl_hpot_config_opt_t opts[2] = {
        PDDL_HPOT_CONFIG_OPT_INIT,
        PDDL_HPOT_CONFIG_OPT_INIT,
    };
    opts[0].type = PDDL_HPOT_OPT_GOAL_COUNT_TYPE;
    opts[1].type = PDDL_HPOT_OPT_BW_INIT_COUNT_TYPE;
    pddl_hpot_config_t cfg = hcfg;
    cfg.opt = opts;
    cfg.opt_size = 2;

    pddl_pot_solutions_t sols;
    pddlPotSolutionsInit(&sols);
    pddl_hpot_status_t st = pddlHPot(&sols, &cfg, &C.err);
    switch (st){
    case PDDL_HPOT_ERR:
    case PDDL_HPOT_NOT_FOUND:
        pddlErrPrint(&C.err, 1, stderr);
        assert(0);
        break;
    case PDDL_HPOT_UNSOLVABLE:
        // Detected by the forward pot built for goal-count
        assert(sols.unsolvable);
        assert(sols.sol_size == 0);
        pddlPotSolutionsFree(&sols);
        return;
    case PDDL_HPOT_FOUND:
        break;
    }

    assert(sols.sol_size == 2);
    assert(sols.forward_size == 1);
    assert(sols.backward_size == 1);
    assert(!sols.sol[0].is_backward);
    assert(sols.sol[1].is_backward);
    pddlPotSolutionsFree(&sols);
}
