#include "test.h"
#include "context.h"
#include <assert.h>

static void checkPlan(const pddl_fdr_t *fdr,
                      const pddl_plan_op_ids_t *plan,
                      pddl_bool_t check_optimality)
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
        printf("Plan cost: %d\n", plan_cost);
        if (C.optimal_cost >= 0)
            assert(C.optimal_cost == plan_cost);
    }
}

static void run(pddl_symbolic_search_config_t *symb_cfg,
                pddl_bool_t check_optimality)
{
    symb_cfg->fdr = &C.fdr;
    symb_cfg->constr_max_time = 30.;
    symb_cfg->goal_constr_max_time = 30.;
    symb_cfg->bw.bw.step_time_limit = 30.;

    pddlErrLogEnable(&C.err, stderr);
    pddl_symbolic_search_t *s = pddlSymbolicSearchNew(symb_cfg, &C.err);
    if (s == NULL){
        pddlErrPrint(&C.err, 0, stdout);
        return;
    }

    int ret = 0;
    pddl_symbolic_search_status_t st;
    st = pddlSymbolicSearchInitStep(s, &C.err);
    if (st == PDDL_SYMBOLIC_SEARCH_STATUS_UNSOLVABLE){
        PDDL_LOG(&C.err, "Task unsolvable.");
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
            checkPlan(&C.fdr, &plan, check_optimality);
            pddlPlanOpIDsFree(&plan);
            break;

        case PDDL_SYMBOLIC_SEARCH_STATUS_UNSOLVABLE:
            pddlSymbolicSearchProgressLog(s, &C.err);
            PDDL_LOG(&C.err, "Task unsolvable.");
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
            pddlErrPrint(&C.err, 0, stdout);
            break;
        }
    }
    pddlSymbolicSearchStatsLog(s, &C.err);
    pddlSymbolicSearchDel(s);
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
