#include "test.h"
#include "context.h"
#include <assert.h>

static void checkPlan(const pddl_fdr_t *fdr,
                      const pddl_plan_op_ids_t *plan,
                      pddl_bool_t check_optimality,
                      pddl_bool_t print)
{
    int val = validatePlanOpIDs(fdr, plan);
    assert(val == 0);

    int plan_cost = 0;
    PDDL_IVEC_FOR_EACH(&plan->op, op_id){
        const pddl_fdr_op_t *op = fdr->op.op[op_id];
        plan_cost += op->cost;
    }
    pddl_num_t num_cost;
    pddlNumSetInt(&num_cost, plan_cost);
    assert(pddlNumExactEq(&plan->cost, &num_cost));

    if (check_optimality){
        if (print)
            printf("Plan cost: %d\n", plan_cost);
        if (C.optimal_cost >= 0)
            assert(C.optimal_cost == plan_cost);
    }
}

static void setTaskAndLimits(pddl_symbolic_search_config_t *symb_cfg)
{
    symb_cfg->fdr = &C.fdr;
    symb_cfg->constr_max_time = 30.;
    symb_cfg->goal_constr_max_time = 30.;
    symb_cfg->bw.bw.step_time_limit = 30.;
}

/**
 * Runs the search S until the first plan is found, checks the plan, and
 * deletes S. The result is written to stdout only if PRINT is true.
 */
static void runSearch(pddl_symbolic_search_t *s,
                      pddl_bool_t check_optimality,
                      pddl_bool_t print)
{
    int ret = 0;
    pddl_symbolic_search_status_t st;
    st = pddlSymbolicSearchInitStep(s, &C.err);
    if (st == PDDL_SYMBOLIC_SEARCH_STATUS_UNSOLVABLE){
        PDDL_LOG(&C.err, "Task unsolvable.");
        if (print)
            printf("Unsolvable.\n");
        assert(C.optimal_cost < 0);
    }
    while (st == PDDL_SYMBOLIC_SEARCH_STATUS_CONT){
        st = pddlSymbolicSearchStep(s, &C.err);
        switch (st){
        case PDDL_SYMBOLIC_SEARCH_STATUS_CONT:
            pddlSymbolicSearchProgressLog(s, &C.err);
            break;
        case PDDL_SYMBOLIC_SEARCH_STATUS_FOUND_PLAN:
            assert(!check_optimality);
        case PDDL_SYMBOLIC_SEARCH_STATUS_FOUND_OPTIMAL_PLAN:
            pddlSymbolicSearchProgressLog(s, &C.err);
            PDDL_LOG(&C.err, "Plan found.");

            pddl_plan_op_ids_t plan;
            pddlPlanOpIDsInit(&plan);
            ret = pddlSymbolicSearchExtractPlan(s, &plan, &C.err);
            assert(ret == 0);
            checkPlan(&C.fdr, &plan, check_optimality, print);
            pddlPlanOpIDsFree(&plan);
            break;

        case PDDL_SYMBOLIC_SEARCH_STATUS_UNSOLVABLE:
            pddlSymbolicSearchProgressLog(s, &C.err);
            PDDL_LOG(&C.err, "Task unsolvable.");
            if (print)
                printf("Unsolvable.\n");
            assert(C.optimal_cost < 0);
            break;

        case PDDL_SYMBOLIC_SEARCH_STATUS_EXPLORED:
            pddlSymbolicSearchProgressLog(s, &C.err);
            PDDL_LOG(&C.err, "State space fully explored.");
            // We terminate with the first plan, so this should never
            // happen.
            assert(0);
            break;

        case PDDL_SYMBOLIC_SEARCH_STATUS_ERR:
            // The unexpected output makes the test fail
            pddlErrPrint(&C.err, 0, stdout);
            break;
        }
    }
    pddlSymbolicSearchStatsLog(s, &C.err);
    pddlSymbolicSearchDel(s);
}

static void run(pddl_symbolic_search_config_t *symb_cfg,
                pddl_bool_t check_optimality)
{
    setTaskAndLimits(symb_cfg);
    pddlErrLogEnable(&C.err, stderr);
    pddl_symbolic_search_t *s = pddlSymbolicSearchNew(symb_cfg, &C.err);
    if (s == NULL){
        pddlErrPrint(&C.err, 0, stdout);
        return;
    }
    runSearch(s, check_optimality, pddl_true);
}

TEST_COND(symbolic_search, fdr_essential, CUDD)
{
}

TEST(symbolic_search_fw_blind, symbolic_search)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.fw.pot_heur = pddl_false;
    symb_cfg.bw.pot_heur = pddl_false;
    run(&symb_cfg, pddl_true);
}

TEST(symbolic_search_bw_blind, symbolic_search)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.fw.pot_heur = pddl_false;
    symb_cfg.bw.pot_heur = pddl_false;
    run(&symb_cfg, pddl_true);
}

TEST(symbolic_search_fwbw_blind, symbolic_search)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.fw.pot_heur = pddl_false;
    symb_cfg.bw.pot_heur = pddl_false;

    run(&symb_cfg, pddl_true);
}

/** Runs blind A* on FDR in the given directions, and checks that it finds the
 *  empty plan if SOLVABLE is true, or that it proves FDR unsolvable */
static void checkNoOps(const pddl_fdr_t *fdr,
                       pddl_bool_t fw,
                       pddl_bool_t bw,
                       pddl_bool_t solvable)
{
    pddl_symbolic_search_config_t cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    setTaskAndLimits(&cfg);
    cfg.fdr = fdr;
    cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    if (fw)
        cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    if (bw)
        cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    cfg.fw.pot_heur = pddl_false;
    cfg.bw.pot_heur = pddl_false;

    pddl_symbolic_search_t *s = pddlSymbolicSearchNew(&cfg, &C.err);
    assert(s != NULL);
    pddl_symbolic_search_status_t st;
    st = pddlSymbolicSearchInitStep(s, &C.err);
    while (st == PDDL_SYMBOLIC_SEARCH_STATUS_CONT)
        st = pddlSymbolicSearchStep(s, &C.err);

    if (solvable){
        assert(st == PDDL_SYMBOLIC_SEARCH_STATUS_FOUND_OPTIMAL_PLAN);
        pddl_plan_op_ids_t plan;
        pddlPlanOpIDsInit(&plan);
        int ret = pddlSymbolicSearchExtractPlan(s, &plan, &C.err);
        assert(ret == 0);
        assert(pddlIVecSize(&plan.op) == 0);
        pddlPlanOpIDsFree(&plan);
    }else{
        assert(st == PDDL_SYMBOLIC_SEARCH_STATUS_UNSOLVABLE);
    }
    pddlSymbolicSearchDel(s);
}

/*
 * Tasks without any operators are either solved by the empty plan, or they are
 * proved unsolvable.
 */
TEST(symbolic_search_no_ops, symbolic_search)
{
    pddl_fdr_t fdr;
    pddlFDRInitCopy(&fdr, &C.fdr);
    PDDL_ISET(ops);
    for (int op_id = 0; op_id < fdr.op.op_size; ++op_id)
        pddlISetAdd(&ops, op_id);
    pddlFDRReduce(&fdr, NULL, NULL, &ops);
    pddlISetFree(&ops);
    assert(fdr.op.op_size == 0);

    pddl_bool_t solvable
            = pddlFDRPartStateIsConsistentWithState(&fdr.goal, fdr.init);
    checkNoOps(&fdr, pddl_true, pddl_false, solvable);
    checkNoOps(&fdr, pddl_false, pddl_true, solvable);
    checkNoOps(&fdr, pddl_true, pddl_true, solvable);

    // Make the initial state a goal state
    for (int i = 0; i < fdr.goal.fact_size; ++i)
        fdr.init[fdr.goal.fact[i].var] = fdr.goal.fact[i].val;
    checkNoOps(&fdr, pddl_true, pddl_false, pddl_true);
    checkNoOps(&fdr, pddl_false, pddl_true, pddl_true);
    checkNoOps(&fdr, pddl_true, pddl_true, pddl_true);
    pddlFDRFree(&fdr);
}

/** Returns the pot-A+I optimization criteria */
static pddl_hpot_config_opt_t potOptAI(void)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_ALL_SYNTACTIC_STATES_TYPE;
    opt.add_state_constr.state.type = PDDL_HPOT_STATE_INIT;
    return opt;
}

/** Returns the pot-I optimization criteria */
static pddl_hpot_config_opt_t potOptI(void)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_STATE_TYPE;
    return opt;
}

/** Returns the goal-count optimization criteria */
static pddl_hpot_config_opt_t potOptGC(void)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_GOAL_COUNT_TYPE;
    return opt;
}

TEST_COND(symbolic_search_fw_astar_AI, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptAI() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.pot_heur = pddl_false;
    run(&symb_cfg, pddl_true);
}

TEST_COND(symbolic_search_bw_astar_I, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.fw.pot_heur = pddl_false;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 1;
    run(&symb_cfg, pddl_true);
}

TEST_COND(symbolic_search_fwbw_astar_AI_I, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptAI() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 1;
    run(&symb_cfg, pddl_true);
}

TEST_COND(symbolic_search_fwbw_astar_AI_I_no_goal_split, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptAI() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.bw.use_goal_splitting = pddl_false;
    run(&symb_cfg, pddl_true);
}


TEST_COND(symbolic_search_fwbw_astar_AI_blind, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptAI() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.pot_heur = pddl_false;
    run(&symb_cfg, pddl_true);
}

TEST_COND(symbolic_search_fwbw_astar_blind_I, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.fw.pot_heur = pddl_false;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 1;
    run(&symb_cfg, pddl_true);
}

TEST_COND(symbolic_search_fw_gbfs_AI_gc, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptAI(), potOptGC() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 2;
    symb_cfg.bw.pot_heur = pddl_false;
    run(&symb_cfg, pddl_false);
}

TEST_COND(symbolic_search_fw_gbfs_AI_gc_anyplan, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptAI(), potOptGC() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 2;
    symb_cfg.bw.pot_heur = pddl_false;
    symb_cfg.extract_cheapest_plan = pddl_false;
    run(&symb_cfg, pddl_false);
}

TEST_COND(symbolic_search_fw_gbfs_gc, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptGC() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.pot_heur = pddl_false;
    run(&symb_cfg, pddl_false);
}

TEST_COND(symbolic_search_fw_gbfs_gc_anyplan, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptGC() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.pot_heur = pddl_false;
    symb_cfg.extract_cheapest_plan = pddl_false;
    run(&symb_cfg, pddl_false);
}

TEST_COND(symbolic_search_bw_gbfs_I_gc, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.fw.pot_heur = pddl_false;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI(), potOptGC() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 2;
    run(&symb_cfg, pddl_false);
}

TEST_COND(symbolic_search_bw_gbfs_I_gc_anyplan, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.fw.pot_heur = pddl_false;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI(), potOptGC() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 2;
    symb_cfg.extract_cheapest_plan = pddl_false;
    run(&symb_cfg, pddl_false);
}

TEST_COND(symbolic_search_fwbw_gbfs_AI_gc_I_gc, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptAI(), potOptGC() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 2;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI(), potOptGC() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 2;
    symb_cfg.extract_cheapest_plan = pddl_true;
    run(&symb_cfg, pddl_false);
}

TEST_COND(symbolic_search_fwbw_gbfs_AI_gc_I_gc_anyplan, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptAI(), potOptGC() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 2;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI(), potOptGC() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 2;
    symb_cfg.extract_cheapest_plan = pddl_false;
    run(&symb_cfg, pddl_false);
}

TEST_COND(symbolic_search_fwbw_gbfs_gc_I_gc, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptGC() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI(), potOptGC() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 2;
    symb_cfg.extract_cheapest_plan = pddl_true;
    run(&symb_cfg, pddl_false);
}

TEST_COND(symbolic_search_fwbw_gbfs_gc_I_gc_anyplan, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptGC() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI(), potOptGC() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 2;
    symb_cfg.extract_cheapest_plan = pddl_false;
    run(&symb_cfg, pddl_false);
}

/** Returns the backward all-syntactic-states optimization criteria */
static pddl_hpot_config_opt_t potOptBwA(void)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE;
    return opt;
}

/** Returns the backward goal-states optimization criteria */
static pddl_hpot_config_opt_t potOptBwG(void)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_BW_GOAL_STATES_TYPE;
    return opt;
}

/** Returns the backward all-syntactic-states optimization criteria
 *  preserving the maximal goal-states lower bound */
static pddl_hpot_config_opt_t potOptBwAG(void)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_BW_ALL_SYNTACTIC_STATES_TYPE;
    opt.add_goal_constr = pddl_true;
    return opt;
}

/** Returns the backward init-counting optimization criteria */
static pddl_hpot_config_opt_t potOptBwIC(void)
{
    pddl_hpot_config_opt_t opt = PDDL_HPOT_CONFIG_OPT_INIT;
    opt.type = PDDL_HPOT_OPT_BW_INIT_COUNT_TYPE;
    return opt;
}

/**
 * Runs A* search with the backward heuristic BW_OPT in the backward
 * direction, and with the forward A+I heuristic in the forward direction
 * if FWBW is true. The optimal cost is asserted.
 */
static void runBwAstar(pddl_hpot_config_opt_t bw_opt,
                       pddl_bool_t fwbw,
                       pddl_bool_t goal_splitting)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg
            = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.fw.pot_heur = pddl_false;
    pddl_hpot_config_opt_t fw_opt[] = { potOptAI() };
    if (fwbw){
        symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
        symb_cfg.fw.pot_heur = pddl_true;
        symb_cfg.fw.pot_heur_config.opt = fw_opt;
        symb_cfg.fw.pot_heur_config.opt_size = 1;
    }
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opts[] = { bw_opt };
    symb_cfg.bw.pot_heur_config.opt = bw_opts;
    symb_cfg.bw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.bw.use_goal_splitting = goal_splitting;
    run(&symb_cfg, pddl_true);
}

/*
 * Backward A* with the backward goal-states potential heuristic finds an
 * optimal plan.
 */
TEST_COND(symbolic_search_bw_astar_bwG, symbolic_search, LP)
{
    runBwAstar(potOptBwG(), pddl_false, pddl_true);
}

/*
 * Backward A* with the backward all-syntactic-states potential heuristic
 * finds an optimal plan.
 */
TEST_COND(symbolic_search_bw_astar_bwA, symbolic_search, LP)
{
    runBwAstar(potOptBwA(), pddl_false, pddl_true);
}

/*
 * Bidirectional A* with forward A+I and backward goal-states potential
 * heuristics finds an optimal plan.
 */
TEST_COND(symbolic_search_fwbw_astar_AI_bwG, symbolic_search, LP)
{
    runBwAstar(potOptBwG(), pddl_true, pddl_true);
}

/*
 * Bidirectional A* with forward A+I and backward all-syntactic-states
 * potential heuristics finds an optimal plan.
 */
TEST_COND(symbolic_search_fwbw_astar_AI_bwA, symbolic_search, LP)
{
    runBwAstar(potOptBwA(), pddl_true, pddl_true);
}

/*
 * Backward A* with the backward all-syntactic-states potential heuristic
 * preserving the maximal goal-states lower bound finds an optimal plan.
 */
TEST_COND(symbolic_search_bw_astar_bwAG, symbolic_search, LP)
{
    runBwAstar(potOptBwAG(), pddl_false, pddl_true);
}

/*
 * Bidirectional A* with forward A+I and backward bw-A+G potential
 * heuristics finds an optimal plan.
 */
TEST_COND(symbolic_search_fwbw_astar_AI_bwAG, symbolic_search, LP)
{
    runBwAstar(potOptBwAG(), pddl_true, pddl_true);
}

/*
 * Backward A* with the backward goal-states potential heuristic and
 * without goal splitting (all goal states start with the lower bound h_G,
 * so the heuristic is inconsistent) finds an optimal plan.
 */
TEST_COND(symbolic_search_bw_astar_bwG_no_goal_split, symbolic_search, LP)
{
    runBwAstar(potOptBwG(), pddl_false, pddl_false);
}

/*
 * Bidirectional A* with forward A+I and backward goal-states potential
 * heuristics, without goal splitting, finds an optimal plan.
 */
TEST_COND(symbolic_search_fwbw_astar_AI_bwG_no_goal_split, symbolic_search, LP)
{
    runBwAstar(potOptBwG(), pddl_true, pddl_false);
}

/*
 * Backward GBFS with the backward goal-states and init-counting heuristics
 * finds a valid plan.
 */
TEST_COND(symbolic_search_bw_gbfs_bwG_bwic, symbolic_search, LP)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg
            = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_GBFS;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_GBFS;
    symb_cfg.fw.pot_heur = pddl_false;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptBwG(), potOptBwIC() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 2;
    run(&symb_cfg, pddl_false);
}

/**
 * Asserts that C.err is set with a message containing MSG, and clears it.
 */
static void assertErr(const char *msg)
{
    assert(pddlErrIsSet(&C.err));
    FILE *fout = tmpfile();
    assert(fout != NULL);
    pddlErrPrint(&C.err, 0, fout);
    long size = ftell(fout);
    assert(size > 0);
    char *buf = calloc(size + 1, 1);
    assert(buf != NULL);
    rewind(fout);
    size_t nread = fread(buf, 1, size, fout);
    assert(nread == (size_t)size);
    fclose(fout);
    assert(strstr(buf, msg) != NULL);
    free(buf);
    pddlErrClear(&C.err);
}

/**
 * Asserts that pddlSymbolicSearchNew() fails on SYMB_CFG with an error
 * message containing MSG. The only exception are tasks where potentials
 * prove the task unsolvable before the configuration is checked: then the
 * search must report the task unsolvable.
 */
static void assertSearchNewFails(pddl_symbolic_search_config_t *symb_cfg,
                                 const char *msg)
{
    symb_cfg->fdr = &C.fdr;
    assert(!pddlErrIsSet(&C.err));
    pddl_symbolic_search_t *s = pddlSymbolicSearchNew(symb_cfg, &C.err);
    if (s != NULL){
        assert(!pddlErrIsSet(&C.err));
        pddl_symbolic_search_status_t st;
        st = pddlSymbolicSearchInitStep(s, &C.err);
        assert(st == PDDL_SYMBOLIC_SEARCH_STATUS_UNSOLVABLE);
        pddlSymbolicSearchDel(s);
        return;
    }

    assertErr(msg);
}

/*
 * A backward potential heuristic in the forward direction is rejected by
 * pddlSymbolicSearchNew().
 */
TEST_COND(symbolic_search_fw_backward_err, symbolic_search, LP)
{
    pddl_symbolic_search_config_t symb_cfg
            = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.fw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t fw_opt[] = { potOptBwG() };
    symb_cfg.fw.pot_heur_config.opt = fw_opt;
    symb_cfg.fw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.pot_heur = pddl_false;
    assertSearchNewFails(&symb_cfg, "cannot be used in the forward direction");
}

/*
 * A configuration mixing forward and backward potential heuristics is
 * rejected by pddlSymbolicSearchNew().
 */
TEST_COND(symbolic_search_bw_mixed_err, symbolic_search, LP)
{
    pddl_symbolic_search_config_t symb_cfg
            = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.fw.pot_heur = pddl_false;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptI(), potOptBwG() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 2;
    assertSearchNewFails(&symb_cfg, "Mixing forward and backward");
}

/** Time limit that is always reached */
#define SPLIT_LIMIT_TINY 1E-6f
/** Time limit that is never reached */
#define SPLIT_LIMIT_HUGE 1E6f

/**
 * Runs A* search with the bw-G heuristic in the backward direction, and
 * with TIME_LIMIT and FALLBACK set for goal splitting. If FWBW is true, the
 * forward direction uses the A+I heuristic.
 *
 * It is asserted that the initialization logs LOG_MSG if goal splitting was
 * run at all (it is skipped if the heuristic is zero). If LOG_MSG is NULL,
 * then it is asserted that no fallback was used.
 *
 * If ERR_MSG is not NULL and goal splitting was run, it is asserted that the
 * initialization fails with an error containing ERR_MSG. Otherwise, the
 * optimal cost is asserted.
 */
static void runSplitLimit(
        float time_limit,
        pddl_symbolic_search_goal_splitting_fallback_t fallback,
        pddl_bool_t fwbw,
        const char *log_msg,
        const char *err_msg)
{
    if (C.fdr.goal_is_unreachable)
        return;

    pddl_symbolic_search_config_t symb_cfg
            = PDDL_SYMBOLIC_SEARCH_CONFIG_INIT_ASTAR;
    symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_NONE;
    pddl_hpot_config_opt_t fw_opt[] = { potOptAI() };
    if (fwbw){
        symb_cfg.fw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
        symb_cfg.fw.pot_heur = pddl_true;
        symb_cfg.fw.pot_heur_config.opt = fw_opt;
        symb_cfg.fw.pot_heur_config.opt_size = 1;
    }
    symb_cfg.bw.alg = PDDL_SYMBOLIC_SEARCH_ASTAR;
    symb_cfg.bw.pot_heur = pddl_true;
    pddl_hpot_config_opt_t bw_opt[] = { potOptBwG() };
    symb_cfg.bw.pot_heur_config.opt = bw_opt;
    symb_cfg.bw.pot_heur_config.opt_size = 1;
    symb_cfg.bw.bw.goal_splitting_time_limit = time_limit;
    symb_cfg.bw.bw.goal_splitting_fallback = fallback;
    setTaskAndLimits(&symb_cfg);
    // The backward search must not be disabled for any other reason
    symb_cfg.bw.bw.disable_if_constr_failed = pddl_false;

    FILE *flog = tmpfile();
    assert(flog != NULL);
    pddlErrLogEnable(&C.err, flog);
    pddl_symbolic_search_t *s = pddlSymbolicSearchNew(&symb_cfg, &C.err);
    pddlErrLogEnable(&C.err, stderr);

    long size = ftell(flog);
    assert(size > 0);
    char *buf = calloc(size + 1, 1);
    assert(buf != NULL);
    rewind(flog);
    size_t nread = fread(buf, 1, size, flog);
    assert(nread == (size_t)size);
    fclose(flog);
    fprintf(stderr, "%s", buf);
    pddl_bool_t split = (strstr(buf, "Split-goals-by-pot") != NULL);
    if (log_msg == NULL){
        assert(strstr(buf, "Goal splitting failed") == NULL);
    }else if (split){
        assert(strstr(buf, log_msg) != NULL);
    }
    free(buf);

    if (err_msg != NULL && split){
        assert(s == NULL);
        assertErr(err_msg);
        return;
    }
    assert(s != NULL);
    assert(!pddlErrIsSet(&C.err));
    runSearch(s, pddl_true, pddl_false);
}

/*
 * Goal splitting that does not reach its time limit does not use the
 * fallback, and an optimal plan is found.
 */
TEST_COND(symbolic_search_bw_split_limit_not_reached, symbolic_search, LP)
{
    runSplitLimit(SPLIT_LIMIT_HUGE,
                  PDDL_SYMBOLIC_SEARCH_GOAL_SPLITTING_FALLBACK_BLIND,
                  pddl_false, NULL, NULL);
}

/*
 * After goal splitting reaches its time limit, the backward search without
 * goal splitting finds an optimal plan.
 */
TEST_COND(symbolic_search_bw_split_limit_no_split, symbolic_search, LP)
{
    runSplitLimit(SPLIT_LIMIT_TINY,
                  PDDL_SYMBOLIC_SEARCH_GOAL_SPLITTING_FALLBACK_NO_SPLIT,
                  pddl_false, "Continuing without goal splitting", NULL);
}

/*
 * After goal splitting reaches its time limit, the blind backward search
 * finds an optimal plan.
 */
TEST_COND(symbolic_search_bw_split_limit_blind, symbolic_search, LP)
{
    runSplitLimit(SPLIT_LIMIT_TINY,
                  PDDL_SYMBOLIC_SEARCH_GOAL_SPLITTING_FALLBACK_BLIND,
                  pddl_false, "Switching to blind backward search", NULL);
}

/*
 * After goal splitting reaches its time limit in the bidirectional search,
 * the backward search is disabled, and the forward search finds an optimal
 * plan.
 */
TEST_COND(symbolic_search_fwbw_split_limit_none, symbolic_search, LP)
{
    runSplitLimit(SPLIT_LIMIT_TINY,
                  PDDL_SYMBOLIC_SEARCH_GOAL_SPLITTING_FALLBACK_NONE,
                  pddl_true, "Disabling backward search", NULL);
}

/*
 * The only enabled direction cannot be disabled: with the fallback none,
 * the backward-only search fails after goal splitting reaches its time limit.
 */
TEST_COND(symbolic_search_bw_split_limit_none, symbolic_search, LP)
{
    runSplitLimit(SPLIT_LIMIT_TINY,
                  PDDL_SYMBOLIC_SEARCH_GOAL_SPLITTING_FALLBACK_NONE,
                  pddl_false, NULL,
                  "Goal splitting reached its time limit");
}
