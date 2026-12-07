#include "test.h"
#include "context.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

TEST(search, fdr)
{
}

static void testOptimalSearch(const pddl_search_config_t *cfg)
{
    pddl_search_t *search;
    search = pddlSearchNew(cfg, &C.err);
    int ret = pddlSearchInitStep(search, &C.err);
    assert(ret != PDDL_SEARCH_ERR);
    while (ret == PDDL_SEARCH_CONT){
        ret = pddlSearchStep(search, &C.err);
    }
    pddlSearchLogFullStats(search, &C.err);
    if (ret == PDDL_SEARCH_FOUND){
        pddl_plan_t plan;
        pddlPlanInit(&plan);
        int eret = pddlSearchExtractPlan(search, &plan, &C.err);
        assert(eret == 0);
        printf("Cost: %d\n", plan.cost);
        fflush(stdout);

        int val = validateGroundPlan(&C.fdr, &plan);
        assert(val == 0);
        if (C.optimal_cost >= 0)
            assert(plan.cost == C.optimal_cost);
        pddlPlanFree(&plan);

    }else{
        assert(C.optimal_cost < 0);
        printf("Unsolvable\n");
    }
    pddlSearchDel(search);
}

static void testGreedySearch(const pddl_search_config_t *cfg)
{
    pddl_search_t *search;
    search = pddlSearchNew(cfg, &C.err);
    int ret = pddlSearchInitStep(search, &C.err);
    assert(ret != PDDL_SEARCH_ERR);
    while (ret == PDDL_SEARCH_CONT){
        ret = pddlSearchStep(search, &C.err);
    }
    pddlSearchLogFullStats(search, &C.err);
    if (ret == PDDL_SEARCH_FOUND){
        pddl_plan_t plan;
        pddlPlanInit(&plan);
        int eret = pddlSearchExtractPlan(search, &plan, &C.err);
        assert(eret == 0);
        //printf("Cost: %d\n", plan.cost);
        //fflush(stdout);

        int val = validateGroundPlan(&C.fdr, &plan);
        assert(val == 0);
        if (C.optimal_cost >= 0)
            assert(plan.cost >= C.optimal_cost);
        pddlPlanFree(&plan);

    }else{
        assert(C.optimal_cost < 0);
        printf("Unsolvable\n");
    }
    pddlSearchDel(search);
}

static void _searchCfg(pddl_heur_t *heur,
                       pddl_search_alg_t search,
                       int h_weight,
                       pddl_bool_t succ_gen_tree_order)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = search;
    cfg.heur = heur;
    cfg.h_weight = h_weight;
    cfg.succ_gen_tree_order = succ_gen_tree_order;
    if (search == PDDL_SEARCH_ASTAR){
        testOptimalSearch(&cfg);
    }else{
        testGreedySearch(&cfg);
    }
    pddlHeurDel(heur);
}

static void _search(pddl_heur_t *heur, pddl_search_alg_t search, int h_weight)
{
    _searchCfg(heur, search, h_weight, pddl_false);
}

TEST(search_blind, search)
{
    _search(pddlHeurBlind(), PDDL_SEARCH_ASTAR, 1);
}

TEST(search_astar_hmax, search)
{
    _search(pddlHeurHMax(&C.fdr, &C.err), PDDL_SEARCH_ASTAR, 1);
}

TEST(search_astar_lmc, search)
{
    _search(pddlHeurLMCut(&C.fdr, &C.err), PDDL_SEARCH_ASTAR, 1);
}

TEST(search_gbfs_ff, search)
{
    _search(pddlHeurHFF(&C.fdr, &C.err), PDDL_SEARCH_GBFS, 1);
}

TEST(search_lazy_ff, search)
{
    _search(pddlHeurHFF(&C.fdr, &C.err), PDDL_SEARCH_LAZY, 1);
}

TEST(search_gbfs_add, search)
{
    _search(pddlHeurHAdd(&C.fdr, &C.err), PDDL_SEARCH_GBFS, 1);
}

TEST(search_lazy_add, search)
{
    _search(pddlHeurHAdd(&C.fdr, &C.err), PDDL_SEARCH_LAZY, 1);
}

TEST(search_wastar_ff, search)
{
    _search(pddlHeurHFF(&C.fdr, &C.err), PDDL_SEARCH_WEIGHTED_ASTAR, 2);
}

/*
 * A* with LM-cut generating successors in the order of the successor
 * generator still finds an optimal plan.
 */
TEST(search_astar_lmc_succ_gen_tree_order, search)
{
    _searchCfg(pddlHeurLMCut(&C.fdr, &C.err), PDDL_SEARCH_ASTAR, 1,
               pddl_true);
}

/*
 * GBFS with hFF generating successors in the order of the successor
 * generator finds a valid plan.
 */
TEST(search_gbfs_ff_succ_gen_tree_order, search)
{
    _searchCfg(pddlHeurHFF(&C.fdr, &C.err), PDDL_SEARCH_GBFS, 1, pddl_true);
}

/* Runs the search configured by CFG to the end; it fills STAT with its
 * statistics and returns the cost of the found (and validated) plan, or -1
 * if the task is unsolvable. */
static int runSearch(const pddl_search_config_t *cfg, pddl_search_stat_t *stat)
{
    pddl_search_t *search = pddlSearchNew(cfg, &C.err);
    assert(search != NULL);
    int ret = pddlSearchInitStep(search, &C.err);
    assert(ret != PDDL_SEARCH_ERR);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    pddlSearchStat(search, stat);

    int cost = -1;
    if (ret == PDDL_SEARCH_FOUND){
        pddl_plan_t plan;
        pddlPlanInit(&plan);
        int eret = pddlSearchExtractPlan(search, &plan, &C.err);
        assert(eret == 0);
        int val = validateGroundPlan(&C.fdr, &plan);
        assert(val == 0);
        cost = plan.cost;
        pddlPlanFree(&plan);
    }else{
        assert(ret == PDDL_SEARCH_EXHAUSTED);
    }
    pddlSearchDel(search);
    return cost;
}

/*
 * Asserts that A* with LM-cut behaves the same with the state packer
 * LAYOUT (with the ILP time limit TIME_LIMIT) as with the default FFD
 * packer: the same plan cost and the same numbers of expanded, evaluated,
 * and generated states (state IDs do not depend on the packing).
 */
static void searchAStarLMCutPacker(pddl_fdr_state_packer_layout_t layout,
                                   float time_limit)
{
    pddl_heur_t *heur = pddlHeurLMCut(&C.fdr, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    cfg.heur = heur;
    assert(cfg.state_pool.packer_cfg.layout
                == PDDL_FDR_STATE_PACKER_LAYOUT_FFD);
    pddl_search_stat_t stat_ffd;
    int cost_ffd = runSearch(&cfg, &stat_ffd);

    cfg.state_pool.packer_cfg.layout = layout;
    cfg.state_pool.packer_cfg.ilp_time_limit = time_limit;
    pddl_search_stat_t stat;
    int cost = runSearch(&cfg, &stat);

    assert(cost_ffd == cost);
    if (C.optimal_cost >= 0)
        assert(cost == C.optimal_cost);
    assert(stat_ffd.expanded == stat.expanded);
    assert(stat_ffd.evaluated == stat.evaluated);
    assert(stat_ffd.generated == stat.generated);
    pddlHeurDel(heur);
}

/*
 * A* with LM-cut behaves the same with the ILP state packer as with the
 * default FFD packer (see searchAStarLMCutPacker()).
 */
TEST_COND(search_astar_lmc_packer_ilp, search, LP)
{
    searchAStarLMCutPacker(PDDL_FDR_STATE_PACKER_LAYOUT_ILP, 5.f);
}

/*
 * A* with LM-cut behaves the same with the effect affinity state packer
 * as with the default FFD packer (see searchAStarLMCutPacker()).
 */
TEST(search_astar_lmc_packer_eff_affinity, search)
{
    searchAStarLMCutPacker(PDDL_FDR_STATE_PACKER_LAYOUT_EFF_AFFINITY, 1.f);
}

/*
 * Asserts that A* with the heuristic HEUR behaves the same with the state
 * pool of the type TYPE (the tree used for all states, the check of
 * tree-or-ffd-array at CHECK_STATES states with the minimum ratio
 * MIN_RATIO, and the incremental insertion of states if INCREMENTAL_INSERT
 * is true) as with the default array of the state pool: the same plan cost
 * and the same numbers of expanded, evaluated, and generated states (state
 * IDs do not depend on the representation of the pool).
 */
static void searchAStarPool(pddl_heur_t *heur,
                            pddl_fdr_state_pool_type_t type,
                            int check_states,
                            float min_ratio,
                            pddl_bool_t incremental_insert)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    cfg.heur = heur;
    assert(cfg.state_pool.type == PDDL_FDR_STATE_POOL_ARRAY);
    pddl_search_stat_t stat_array;
    int cost_array = runSearch(&cfg, &stat_array);

    cfg.state_pool.type = type;
    cfg.state_pool.tree_min_state_size = 0;
    cfg.state_pool.fallback_to_ffd_array_check_states = check_states;
    cfg.state_pool.fallback_to_ffd_array_min_ratio = min_ratio;
    cfg.state_pool_incremental_insert = incremental_insert;
    pddl_search_stat_t stat;
    int cost = runSearch(&cfg, &stat);

    assert(cost_array == cost);
    if (C.optimal_cost >= 0)
        assert(cost == C.optimal_cost);
    assert(stat_array.expanded == stat.expanded);
    assert(stat_array.evaluated == stat.evaluated);
    assert(stat_array.generated == stat.generated);
    pddlHeurDel(heur);
}

/*
 * Blind A* behaves the same with the tree representation of the state pool
 * as with the array (see searchAStarPool()).
 */
TEST(search_blind_pool_tree, search)
{
    searchAStarPool(pddlHeurBlind(), PDDL_FDR_STATE_POOL_TREE, 1, 1.f,
                    pddl_false);
}

/*
 * A* with LM-cut behaves the same with the tree representation of the
 * state pool as with the array (see searchAStarPool()).
 */
TEST(search_astar_lmc_pool_tree, search)
{
    searchAStarPool(pddlHeurLMCut(&C.fdr, &C.err),
                    PDDL_FDR_STATE_POOL_TREE, 1, 1.f, pddl_false);
}

/*
 * Blind A* behaves the same with tree-or-ffd-array as with the array (see
 * searchAStarPool()): with the check at 10 states and a minimum ratio that
 * is never reached, so the pool switches from the tree to the array of
 * FFD-packed states during the search (if it stores at least 10 states),
 * and with the minimum ratio 0, so it keeps the tree.
 */
TEST(search_blind_pool_tree_or_ffd_array, search)
{
    searchAStarPool(pddlHeurBlind(), PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY,
                    10, 1e9f, pddl_false);
    searchAStarPool(pddlHeurBlind(), PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY,
                    10, 0.f, pddl_false);
}

/*
 * A* with LM-cut behaves the same with tree-or-ffd-array switching to the
 * array during the search as with the array (see
 * search_blind_pool_tree_or_ffd_array).
 */
TEST(search_astar_lmc_pool_tree_or_ffd_array, search)
{
    searchAStarPool(pddlHeurLMCut(&C.fdr, &C.err),
                    PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY, 10, 1e9f,
                    pddl_false);
}

/*
 * Blind A* behaves the same with the incremental insertion into the tree
 * representation of the state pool as with the array (see
 * searchAStarPool()).
 */
TEST(search_blind_pool_tree_incremental, search)
{
    searchAStarPool(pddlHeurBlind(), PDDL_FDR_STATE_POOL_TREE, 1, 1.f,
                    pddl_true);
}

/*
 * A* with LM-cut behaves the same with the incremental insertion into the
 * tree representation of the state pool as with the array (see
 * searchAStarPool()).
 */
TEST(search_astar_lmc_pool_tree_incremental, search)
{
    searchAStarPool(pddlHeurLMCut(&C.fdr, &C.err),
                    PDDL_FDR_STATE_POOL_TREE, 1, 1.f, pddl_true);
}

/*
 * Blind A* behaves the same with the incremental insertion into
 * tree-or-ffd-array as with the array (see
 * search_blind_pool_tree_or_ffd_array).
 */
TEST(search_blind_pool_tree_or_ffd_array_incremental, search)
{
    searchAStarPool(pddlHeurBlind(), PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY,
                    10, 1e9f, pddl_true);
    searchAStarPool(pddlHeurBlind(), PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY,
                    10, 0.f, pddl_true);
}

/*
 * Asserts that the greedy search ALG with the heuristic HEUR never re-opens
 * closed states by default, and that with
 * pddl_search_config_t.greedy_reopen_closed_states it finds a valid plan
 * (no cheaper than the optimal one) iff the default configuration does.
 */
static void searchGreedyReopen(pddl_heur_t *heur, pddl_search_alg_t alg)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = alg;
    cfg.heur = heur;
    assert(!cfg.greedy_reopen_closed_states);
    pddl_search_stat_t stat;
    int cost = runSearch(&cfg, &stat);
    assert(stat.reopen == 0);

    cfg.greedy_reopen_closed_states = pddl_true;
    pddl_search_stat_t stat_reopen;
    int cost_reopen = runSearch(&cfg, &stat_reopen);

    assert((cost < 0) == (cost_reopen < 0));
    if (cost_reopen < 0){
        assert(C.optimal_cost < 0);
    }else if (C.optimal_cost >= 0){
        assert(cost_reopen >= C.optimal_cost);
    }
    pddlHeurDel(heur);
}

/*
 * GBFS with FF re-opens closed states only if configured to do so (see
 * searchGreedyReopen()).
 */
TEST(search_gbfs_ff_reopen, search)
{
    searchGreedyReopen(pddlHeurHFF(&C.fdr, &C.err), PDDL_SEARCH_GBFS);
}

/*
 * Lazy GBFS with FF re-opens closed states only if configured to do so (see
 * searchGreedyReopen()).
 */
TEST(search_lazy_ff_reopen, search)
{
    searchGreedyReopen(pddlHeurHFF(&C.fdr, &C.err), PDDL_SEARCH_LAZY);
}

/* Runs the search configured by CFG to the end; it fills STAT with its
 * statistics and returns the final status. */
static pddl_search_status_t runSearchStatus(const pddl_search_config_t *cfg,
                                            pddl_search_stat_t *stat)
{
    pddl_search_t *search = pddlSearchNew(cfg, &C.err);
    assert(search != NULL);
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    pddlSearchStat(search, stat);
    pddlSearchDel(search);
    return ret;
}

/* Initializes FDR as a copy of C.fdr with the cost of every operator set to
 * COST. */
static void initFDRWithOpCost(pddl_fdr_t *fdr, int cost)
{
    pddlFDRInitCopy(fdr, &C.fdr);
    for (int i = 0; i < fdr->op.op_size; ++i)
        fdr->op.op[i]->cost = cost;
}

/*
 * Blind A* on the task with all operator costs set to INT_MAX / 2: the
 * g-values of states up to the depth 2 fit into int, deeper states have
 * saturated g-values. A* either finds a plan of length at most 2, or it
 * fails with PDDL_SEARCH_ERR (with the error set) on the first popped state
 * with a saturated f-value.
 */
TEST(search_astar_saturated_cost, search)
{
    const int cost = INT_MAX / 2;
    pddl_fdr_t fdr;
    initFDRWithOpCost(&fdr, cost);

    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    pddl_search_stat_t stat;
    pddlSearchStat(search, &stat);

    switch (ret){
    case PDDL_SEARCH_CONT:
        assert(0);
        break;
    case PDDL_SEARCH_EXHAUSTED:
        assert(C.optimal_cost < 0);
        assert(pddlNumIsFinite(&stat.last_f_value));
        break;
    case PDDL_SEARCH_FOUND:
        {
            pddl_plan_t plan;
            pddlPlanInit(&plan);
            int eret = pddlSearchExtractPlan(search, &plan, &C.err);
            assert(eret == 0);
            assert(plan.length <= 2);
            assert(plan.cost == plan.length * cost);
            int val = validateGroundPlan(&fdr, &plan);
            assert(val == 0);
            pddlPlanFree(&plan);
        }
        break;
    case PDDL_SEARCH_ERR:
        assert(pddlErrIsSet(&C.err));
        assert(pddlNumIsHuge(&stat.last_f_value));
        assert(stat.expanded > 0);
        break;
    }

    pddlSearchDel(search);
    pddlFDRFree(&fdr);
}

/*
 * Weighted A* with LM-cut and the weight INT_MAX: f = g + w * h saturates
 * for almost every state, so the search either fails with PDDL_SEARCH_ERR
 * (with the error set) and a saturated last f-value, or it ends regularly
 * (with a valid plan if found).
 */
TEST(search_wastar_saturated_weight, search)
{
    pddl_heur_t *heur = pddlHeurLMCut(&C.fdr, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = PDDL_SEARCH_WEIGHTED_ASTAR;
    cfg.heur = heur;
    cfg.h_weight = INT_MAX;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    pddl_search_stat_t stat;
    pddlSearchStat(search, &stat);

    switch (ret){
    case PDDL_SEARCH_CONT:
        assert(0);
        break;
    case PDDL_SEARCH_EXHAUSTED:
        assert(C.optimal_cost < 0);
        break;
    case PDDL_SEARCH_FOUND:
        {
            pddl_plan_t plan;
            pddlPlanInit(&plan);
            int eret = pddlSearchExtractPlan(search, &plan, &C.err);
            assert(eret == 0);
            int val = validateGroundPlan(&C.fdr, &plan);
            assert(val == 0);
            if (C.optimal_cost >= 0)
                assert(plan.cost >= C.optimal_cost);
            pddlPlanFree(&plan);
        }
        break;
    case PDDL_SEARCH_ERR:
        assert(pddlErrIsSet(&C.err));
        assert(pddlNumIsHuge(&stat.last_f_value));
        break;
    }

    pddlSearchDel(search);
    pddlHeurDel(heur);
}

/*
 * GBFS (guided by FF computed on the original task) on the task with all
 * operator costs set to INT_MAX / 2: the saturated g-values do not affect
 * the greedy search, which never fails and finds a plan iff it finds one
 * on the original task.
 */
TEST(search_gbfs_saturated_cost, search)
{
    pddl_heur_t *heur = pddlHeurHFF(&C.fdr, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = PDDL_SEARCH_GBFS;
    cfg.heur = heur;
    pddl_search_stat_t stat;
    int orig_cost = runSearch(&cfg, &stat);

    pddl_fdr_t fdr;
    initFDRWithOpCost(&fdr, INT_MAX / 2);
    cfg.fdr = &fdr;
    pddl_search_status_t ret = runSearchStatus(&cfg, &stat);

    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_EXHAUSTED:
        assert(orig_cost < 0);
        break;
    case PDDL_SEARCH_FOUND:
        assert(orig_cost >= 0);
        break;
    }

    pddlFDRFree(&fdr);
    pddlHeurDel(heur);
}

/* Runs the search configured by CFG to the end; it fills STAT with its
 * statistics, sets *COST to the cost of the found (and validated) plan, or
 * to -1 if no plan was found, and returns the final status. */
static pddl_search_status_t runSearchPlan(const pddl_search_config_t *cfg,
                                          pddl_search_stat_t *stat,
                                          int *cost)
{
    pddl_search_t *search = pddlSearchNew(cfg, &C.err);
    assert(search != NULL);
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    pddlSearchStat(search, stat);

    *cost = -1;
    if (ret == PDDL_SEARCH_FOUND){
        pddl_plan_t plan;
        pddlPlanInit(&plan);
        int eret = pddlSearchExtractPlan(search, &plan, &C.err);
        assert(eret == 0);
        int val = validateGroundPlan(cfg->fdr, &plan);
        assert(val == 0);
        *cost = plan.cost;
        pddlPlanFree(&plan);
    }
    pddlSearchDel(search);
    return ret;
}

/* Asserts that the search configured by CFG does not find a plan within its
 * upper bound on the plan cost. */
static void assertNoPlanWithinUpperBound(const pddl_search_config_t *cfg)
{
    pddl_search_stat_t stat;
    int cost;
    pddl_search_status_t ret = runSearchPlan(cfg, &stat, &cost);
    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_FOUND:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_EXHAUSTED:
        break;
    }
}

/*
 * A* with LM-cut and an upper bound on the plan cost (pruning by g-values
 * only): it finds an optimal plan if the bound is the optimal cost, and no
 * plan if the bound is the strict bound given as optimal - eps.
 */
TEST(search_astar_upper_bound, search)
{
    pddl_heur_t *heur = pddlHeurLMCut(&C.fdr, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    cfg.heur = heur;
    cfg.astar_stop_on_f_above_upper_bound = pddl_false;

    if (C.optimal_cost < 0){
        pddlNumSetInt(&cfg.plan_cost_upper_bound, 0);
        assertNoPlanWithinUpperBound(&cfg);
        pddlHeurDel(heur);
        return;
    }

    pddlNumSetInt(&cfg.plan_cost_upper_bound, C.optimal_cost);
    pddl_search_stat_t stat;
    int cost;
    pddl_search_status_t ret = runSearchPlan(&cfg, &stat, &cost);
    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_EXHAUSTED:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_FOUND:
        assert(cost == C.optimal_cost);
        break;
    }

    pddlNumSetIntDelta(&cfg.plan_cost_upper_bound, C.optimal_cost, -1);
    ret = runSearchPlan(&cfg, &stat, &cost);
    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_FOUND:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_EXHAUSTED:
        if (C.optimal_cost > 0)
            assert(stat.pruned_by_upper_bound > 0);
        break;
    }

    pddlHeurDel(heur);
}

/*
 * GBFS with FF and the optimal cost as the upper bound on the plan cost:
 * with re-opening of closed states, it always finds a plan within the
 * bound; without re-opening, any plan it finds is within the bound.
 */
TEST(search_gbfs_upper_bound, search)
{
    if (C.optimal_cost < 0)
        return;

    pddl_heur_t *heur = pddlHeurHFF(&C.fdr, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = PDDL_SEARCH_GBFS;
    cfg.heur = heur;
    cfg.greedy_reopen_closed_states = pddl_true;
    pddlNumSetInt(&cfg.plan_cost_upper_bound, C.optimal_cost);

    pddl_search_stat_t stat;
    int cost;
    pddl_search_status_t ret = runSearchPlan(&cfg, &stat, &cost);
    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_EXHAUSTED:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_FOUND:
        assert(cost == C.optimal_cost);
        break;
    }

    cfg.greedy_reopen_closed_states = pddl_false;
    ret = runSearchPlan(&cfg, &stat, &cost);
    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_EXHAUSTED:
        break;
    case PDDL_SEARCH_FOUND:
        assert(cost == C.optimal_cost);
        break;
    }

    pddlHeurDel(heur);
}

/*
 * A negative upper bound on the plan cost prunes the initial state, so the
 * search terminates already in pddlSearchInitStep().
 */
TEST(search_upper_bound_negative, search)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    pddlNumSetInt(&cfg.plan_cost_upper_bound, -1);

    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    assert(ret == PDDL_SEARCH_EXHAUSTED);
    pddl_search_stat_t stat;
    pddlSearchStat(search, &stat);
    assert(stat.expanded == 0);
    assert(stat.evaluated == 0);
    assert(stat.pruned_by_upper_bound == 1);
    pddlSearchDel(search);
}

/*
 * A* with LM-cut stopping on f-values above the upper bound on the plan
 * cost: with the optimal cost as the bound, it never stops before the goal,
 * so it finds an optimal plan expanding the same states as without the
 * stop; with the strict bound optimal - eps, it finds no plan.
 */
TEST(search_astar_upper_bound_f_stop, search)
{
    if (C.optimal_cost < 0)
        return;

    pddl_heur_t *heur = pddlHeurLMCut(&C.fdr, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    cfg.heur = heur;
    assert(cfg.astar_stop_on_f_above_upper_bound);
    pddlNumSetInt(&cfg.plan_cost_upper_bound, C.optimal_cost);

    pddl_search_stat_t stat_stop;
    int cost_stop;
    pddl_search_status_t ret = runSearchPlan(&cfg, &stat_stop, &cost_stop);
    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_EXHAUSTED:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_FOUND:
        assert(cost_stop == C.optimal_cost);
        break;
    }

    cfg.astar_stop_on_f_above_upper_bound = pddl_false;
    pddl_search_stat_t stat;
    int cost;
    ret = runSearchPlan(&cfg, &stat, &cost);
    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_EXHAUSTED:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_FOUND:
        assert(cost == C.optimal_cost);
        break;
    }
    assert(stat.expanded == stat_stop.expanded);

    cfg.astar_stop_on_f_above_upper_bound = pddl_true;
    pddlNumSetIntDelta(&cfg.plan_cost_upper_bound, C.optimal_cost, -1);
    ret = runSearchPlan(&cfg, &stat, &cost);
    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_FOUND:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_EXHAUSTED:
        // Either stopped on the f-value, or the open list was exhausted
        // because all successors were pruned by their g-values
        if (C.optimal_cost > 0){
            assert(pddlNumGT(&stat.last_f_value, &cfg.plan_cost_upper_bound)
                    || stat.pruned_by_upper_bound > 0);
        }
        break;
    }

    pddlHeurDel(heur);
}

/*
 * Weighted A* ignores pddl_search_config_t.astar_stop_on_f_above_upper_bound:
 * with the optimal cost as the bound, it finds an optimal plan even though
 * its f-values (g + w * h) may exceed the bound.
 */
TEST(search_wastar_upper_bound_no_f_stop, search)
{
    if (C.optimal_cost < 0)
        return;

    pddl_heur_t *heur = pddlHeurHFF(&C.fdr, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = PDDL_SEARCH_WEIGHTED_ASTAR;
    cfg.heur = heur;
    cfg.h_weight = 2;
    assert(cfg.astar_stop_on_f_above_upper_bound);
    pddlNumSetInt(&cfg.plan_cost_upper_bound, C.optimal_cost);

    pddl_search_stat_t stat;
    int cost;
    pddl_search_status_t ret = runSearchPlan(&cfg, &stat, &cost);
    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_EXHAUSTED:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_FOUND:
        assert(cost == C.optimal_cost);
        break;
    }

    pddlHeurDel(heur);
}

/* Runs the search configured by CFG in the anytime mode: after every found
 * plan, it validates the plan, asserts that it is strictly cheaper than the
 * previous one, lowers the upper bound on the plan cost to cost - eps, and
 * continues the search. It asserts that the search ends with
 * PDDL_SEARCH_EXHAUSTED, stores the number of found plans in *NUM_PLANS,
 * and returns the cost of the last plan (-1 if no plan was found). */
static int runAnytime(const pddl_search_config_t *cfg, int *num_plans)
{
    pddl_search_t *search = pddlSearchNew(cfg, &C.err);
    assert(search != NULL);
    *num_plans = 0;
    int last_cost = -1;
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    for (;;){
        while (ret == PDDL_SEARCH_CONT)
            ret = pddlSearchStep(search, &C.err);
        if (ret != PDDL_SEARCH_FOUND)
            break;

        pddl_plan_t plan;
        pddlPlanInit(&plan);
        int eret = pddlSearchExtractPlan(search, &plan, &C.err);
        assert(eret == 0);
        int val = validateGroundPlan(&C.fdr, &plan);
        assert(val == 0);
        assert(last_cost < 0 || plan.cost < last_cost);
        last_cost = plan.cost;
        ++*num_plans;
        pddlPlanFree(&plan);

        pddl_num_t bound;
        pddlNumSetIntDelta(&bound, last_cost, -1);
        pddlSearchSetPlanCostUpperBound(search, &bound);
        ret = pddlSearchStep(search, &C.err);
    }
    pddlSearchLogFullStats(search, &C.err);
    switch (ret){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_FOUND:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_EXHAUSTED:
        break;
    }
    pddlSearchDel(search);
    return last_cost;
}

/* Runs the anytime greedy search ALG with FF with or without re-opening
 * (REOPEN) and checks the cost of the last plan against the optimal cost:
 * with re-opening, the search is complete within the bound, so the last
 * plan must be optimal. Only tasks with a known optimal cost are used. */
static void searchAnytimeGreedy(pddl_search_alg_t alg, pddl_bool_t reopen)
{
    if (C.optimal_cost < 0)
        return;

    pddl_heur_t *heur = pddlHeurHFF(&C.fdr, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = alg;
    cfg.heur = heur;
    cfg.greedy_reopen_closed_states = reopen;

    int num_plans;
    int cost = runAnytime(&cfg, &num_plans);
    assert(num_plans >= 1);
    if (reopen){
        assert(cost == C.optimal_cost);
    }else{
        assert(cost >= C.optimal_cost);
    }
    pddlHeurDel(heur);
}

/*
 * Anytime GBFS with FF finds plans with strictly decreasing costs, never
 * cheaper than the optimal cost, and ends with PDDL_SEARCH_EXHAUSTED.
 * Only tasks with a known optimal cost are used (the same holds for all
 * search_anytime_* tests).
 */
TEST(search_anytime_gbfs_ff, search)
{
    searchAnytimeGreedy(PDDL_SEARCH_GBFS, pddl_false);
}

/*
 * Anytime lazy GBFS with FF: the same as search_anytime_gbfs_ff.
 */
TEST(search_anytime_lazy_ff, search)
{
    searchAnytimeGreedy(PDDL_SEARCH_LAZY, pddl_false);
}

/*
 * Anytime GBFS with FF and re-opening of closed states ends with an
 * optimal plan, i.e., no state within the bound is lost when the search
 * continues after a goal found in the middle of an expansion.
 */
TEST(search_anytime_gbfs_ff_reopen, search)
{
    searchAnytimeGreedy(PDDL_SEARCH_GBFS, pddl_true);
}

/*
 * Anytime lazy GBFS with FF and re-opening: the same as
 * search_anytime_gbfs_ff_reopen.
 */
TEST(search_anytime_lazy_ff_reopen, search)
{
    searchAnytimeGreedy(PDDL_SEARCH_LAZY, pddl_true);
}

/*
 * Anytime A* with LM-cut finds exactly one plan, which is optimal, and then
 * ends with PDDL_SEARCH_EXHAUSTED (the f-values exceed the lowered bound).
 */
TEST(search_anytime_astar_lmc, search)
{
    if (C.optimal_cost < 0)
        return;

    pddl_heur_t *heur = pddlHeurLMCut(&C.fdr, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    cfg.heur = heur;

    int num_plans;
    int cost = runAnytime(&cfg, &num_plans);
    assert(num_plans == 1);
    assert(cost == C.optimal_cost);
    pddlHeurDel(heur);
}

/*
 * pddlHeurIsAdmissible() reports the admissibility of the heuristics that
 * need neither an LP solver nor mutexes.
 */
TEST(heur_admissible, search)
{
    pddl_heur_t *h;

    h = pddlHeurBlind();
    assert(pddlHeurIsAdmissible(h));
    pddlHeurDel(h);

    h = pddlHeurDeadEnd();
    assert(!pddlHeurIsAdmissible(h));
    pddlHeurDel(h);

    h = pddlHeurLMCut(&C.fdr, &C.err);
    assert(pddlHeurIsAdmissible(h));
    pddlHeurDel(h);

    h = pddlHeurHMax(&C.fdr, &C.err);
    assert(pddlHeurIsAdmissible(h));
    pddlHeurDel(h);

    h = pddlHeurHAdd(&C.fdr, &C.err);
    assert(!pddlHeurIsAdmissible(h));
    pddlHeurDel(h);

    h = pddlHeurHFF(&C.fdr, &C.err);
    assert(!pddlHeurIsAdmissible(h));
    pddlHeurDel(h);

    h = pddlHeurGoalCount(&C.fdr, NULL, &C.err);
    assert(!pddlHeurIsAdmissible(h));
    pddlHeurDel(h);
}

/** Terminator of (var, val) lists passed to tinyAddOp() */
#define TINY_END -1

/** Sets the (var, val) pairs from the TINY_END-terminated list VV in PS */
static void tinySetPartState(pddl_fdr_part_state_t *ps, const int *vv)
{
    for (int i = 0; vv[i] != TINY_END; i += 2)
        pddlFDRPartStateSet(ps, vv[i], vv[i + 1]);
}

/** Adds an operator to FDR; PRE and EFF are TINY_END-terminated lists of
 *  (var, val) pairs. */
static void tinyAddOp(pddl_fdr_t *fdr,
                      const char *name,
                      int cost,
                      const int *pre,
                      const int *eff)
{
    pddl_fdr_op_t *op = pddlFDROpNewEmpty();
    op->name = PDDL_STRDUP(name);
    op->cost = cost;
    tinySetPartState(&op->pre, pre);
    tinySetPartState(&op->eff, eff);
    pddlFDROpsAddSteal(&fdr->op, op);
}

/*
 * Builds the tiny task of the dump tests: the variables x in {0, 1, 2} and
 * y in {0, 1}, the initial state (0, 0), the goal (2, 1), and the
 * operators x01 (cost 1), x12 (cost 1, requires x = 1), and y01 (cost 2).
 * The optimal plan costs 4. If WITH_Y12 is true, y has the third value 2,
 * and the operators y12 (cost 1, requires y = 1) and x2y02 (cost 1,
 * requires x = 2 and y = 0, sets y = 2) are added as the last ones, so
 * that the goal can be generated before a new successor of the same state
 * (from (1, 1) and from (2, 0)).
 */
static void tinyTaskInit(pddl_fdr_t *fdr, pddl_bool_t with_y12)
{
    memset(fdr, 0, sizeof(*fdr));
    pddlFDRVarsAdd(&fdr->var, 3);
    pddlFDRVarsAdd(&fdr->var, (with_y12 ? 3 : 2));
    fdr->init = PDDL_ZALLOC_ARR(int, 2);
    pddlFDROpsInit(&fdr->op);
    tinyAddOp(fdr, "x01", 1, (int[]){ 0, 0, TINY_END },
              (int[]){ 0, 1, TINY_END });
    tinyAddOp(fdr, "x12", 1, (int[]){ 0, 1, TINY_END },
              (int[]){ 0, 2, TINY_END });
    tinyAddOp(fdr, "y01", 2, (int[]){ 1, 0, TINY_END },
              (int[]){ 1, 1, TINY_END });
    if (with_y12){
        tinyAddOp(fdr, "y12", 1, (int[]){ 1, 1, TINY_END },
                  (int[]){ 1, 2, TINY_END });
        tinyAddOp(fdr, "x2y02", 1, (int[]){ 0, 2, 1, 0, TINY_END },
                  (int[]){ 1, 2, TINY_END });
    }
    pddlFDRPartStateInit(&fdr->goal);
    tinySetPartState(&fdr->goal, (int[]){ 0, 2, 1, 1, TINY_END });
}

/** Writes the state space of SEARCH into a string; the caller frees it */
static char *dumpStateSpace(pddl_search_t *search)
{
    FILE *fout = tmpfile();
    assert(fout != NULL);
    int ret = pddlSearchWriteStateSpace(search, fout, &C.err);
    assert(ret == 0);
    long size = ftell(fout);
    assert(size >= 0);
    rewind(fout);
    char *buf = malloc(size + 1);
    size_t rsize = fread(buf, 1, size, fout);
    assert(rsize == (size_t)size);
    buf[size] = '\0';
    fclose(fout);
    return buf;
}

/** Asserts that the state space of SEARCH is written as EXPECTED */
static void assertDump(pddl_search_t *search, const char *expected)
{
    char *dump = dumpStateSpace(search);
    if (strcmp(dump, expected) != 0){
        fprintf(stderr, "Unexpected dump:\n%s\nExpected:\n%s\n",
                dump, expected);
        fflush(stderr);
    }
    assert(strcmp(dump, expected) == 0);
    free(dump);
}

/** Runs blind A* on the tiny task (on the search backend if USE_BACKEND
 *  is true), dumping the state space before and after the init step, after
 *  two steps, and at the end, and checks the found plan */
static void searchDumpTiny(pddl_bool_t use_backend)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_false);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    cfg.use_backend = use_backend;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);

    assertDump(search, ";; states: 0\n");
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    assert(ret == PDDL_SEARCH_CONT);
    assertDump(search, ";; states: 1\n"
                       "0 -1 0 open 0 0\n");

    for (int i = 0; i < 2; ++i){
        ret = pddlSearchStep(search, &C.err);
        assert(ret == PDDL_SEARCH_CONT);
    }
    assertDump(search, ";; states: 5\n"
                       "0 -1 0 closed 0 0\n"
                       "1 0 1 closed 1 0\n"
                       "2 0 2 open 0 1\n"
                       "3 1 2 open 2 0\n"
                       "4 1 3 open 1 1\n");

    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_FOUND);
    assertDump(search, ";; states: 6\n"
                       "0 -1 0 closed 0 0\n"
                       "1 0 1 closed 1 0\n"
                       "2 0 2 closed 0 1\n"
                       "3 1 2 closed 2 0\n"
                       "4 1 3 closed 1 1\n"
                       "5 3 4 closed 2 1\n");

    pddl_plan_t plan;
    pddlPlanInit(&plan);
    int eret = pddlSearchExtractPlan(search, &plan, &C.err);
    assert(eret == 0);
    assert(plan.cost == 4);
    assert(plan.length == 3);
    pddlPlanFree(&plan);
    pddlSearchDel(search);
    pddlFDRFree(&fdr);
}

/*
 * pddlSearchWriteStateSpace() writes the expected state space of blind A*
 * on a tiny task before and after the init step, in the middle and at the
 * end of the search, and the search continues after each dump and finds an
 * optimal plan; the same for the existing implementation and for the one
 * on the search backend.
 */
TEST_ONCE(search_dump_tiny)
{
    searchDumpTiny(pddl_false);
    searchDumpTiny(pddl_true);
}

/** Runs the greedy search ALG with goal-count on the tiny task with the
 *  operator y12 (on the search backend if USE_BACKEND is true) until the
 *  goal (2, 1) is generated before another (new) successor of the same
 *  state; the state space is dumped right after it (DUMP1) and after the
 *  next step (DUMP2), which finishes the interrupted expansion with EVALS
 *  evaluations of the heuristic. The found plan consists of the operators
 *  PLAN_OPS (3) via the states PLAN_STATES (4). */
static void searchDumpTinyGreedy(pddl_search_alg_t alg,
                                 pddl_bool_t use_backend,
                                 const char *dump1,
                                 const char *dump2,
                                 size_t evals,
                                 const int *plan_ops,
                                 const int *plan_states)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_true);
    pddl_heur_t *heur = pddlHeurGoalCount(&fdr, NULL, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr = &fdr;
    cfg.alg = alg;
    cfg.heur = heur;
    cfg.use_backend = use_backend;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);

    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_FOUND);
    assertDump(search, dump1);

    pddl_plan_t plan;
    pddlPlanInit(&plan);
    int eret = pddlSearchExtractPlan(search, &plan, &C.err);
    assert(eret == 0);
    assert(plan.cost == 4);
    assert(plan.length == 3);
    for (int i = 0; i < 3; ++i)
        assert(pddlIVecGet(&plan.op, i) == plan_ops[i]);
    assert(plan.state_size == 4);
    for (int i = 0; i < 4; ++i)
        assert(plan.state[i] == (pddl_state_id_t)plan_states[i]);

    // The next step only finishes the interrupted expansion
    pddl_search_stat_t stat1, stat2;
    pddlSearchStat(search, &stat1);
    ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_CONT);
    pddlSearchStat(search, &stat2);
    assert(stat2.steps == stat1.steps + 1);
    assert(stat2.expanded == stat1.expanded);
    assert(stat2.evaluated == stat1.evaluated + evals);
    assertDump(search, dump2);

    // The plan of the found goal is still the same
    pddl_plan_t plan2;
    pddlPlanInit(&plan2);
    eret = pddlSearchExtractPlan(search, &plan2, &C.err);
    assert(eret == 0);
    assert(plan2.cost == plan.cost);
    assert(plan2.length == plan.length);
    pddlPlanFree(&plan);
    pddlPlanFree(&plan2);
    pddlSearchDel(search);
    pddlHeurDel(heur);
    pddlFDRFree(&fdr);
}

/*
 * pddlSearchWriteStateSpace() writes the expected state space of GBFS
 * right after a goal is found in the middle of an expansion and after the
 * next step, which finishes the expansion; the same for the existing
 * implementation and for the one on the search backend.
 */
TEST_ONCE(search_dump_tiny_gbfs)
{
    const char *dump1 = ";; states: 6\n"
                        "0 -1 0 closed 0 0\n"
                        "1 0 1 open 1 0\n"
                        "2 0 2 closed 0 1\n"
                        "3 2 3 closed 1 1\n"
                        "4 2 3 open 0 2\n"
                        "5 3 4 open 2 1\n";
    const char *dump2 = ";; states: 7\n"
                        "0 -1 0 closed 0 0\n"
                        "1 0 1 open 1 0\n"
                        "2 0 2 closed 0 1\n"
                        "3 2 3 closed 1 1\n"
                        "4 2 3 open 0 2\n"
                        "5 3 4 open 2 1\n"
                        "6 3 4 open 1 2\n";
    // y01, x01, x12 via the states 0, 2, 3, 5
    const int ops[3] = { 2, 0, 1 };
    const int states[4] = { 0, 2, 3, 5 };
    // The finishing step evaluates the remaining successor
    searchDumpTinyGreedy(PDDL_SEARCH_GBFS, pddl_false, dump1, dump2, 1,
                         ops, states);
    searchDumpTinyGreedy(PDDL_SEARCH_GBFS, pddl_true, dump1, dump2, 1,
                         ops, states);
}

/*
 * The same as search_dump_tiny_gbfs for lazy GBFS.
 */
TEST_ONCE(search_dump_tiny_lazy)
{
    const char *dump1 = ";; states: 8\n"
                        "0 -1 0 closed 0 0\n"
                        "1 0 1 closed 1 0\n"
                        "2 0 2 closed 0 1\n"
                        "3 1 2 closed 2 0\n"
                        "4 1 3 open 1 1\n"
                        "5 2 3 closed 0 2\n"
                        "6 5 4 open 1 2\n"
                        "7 3 4 open 2 1\n";
    const char *dump2 = ";; states: 9\n"
                        "0 -1 0 closed 0 0\n"
                        "1 0 1 closed 1 0\n"
                        "2 0 2 closed 0 1\n"
                        "3 1 2 closed 2 0\n"
                        "4 1 3 open 1 1\n"
                        "5 2 3 closed 0 2\n"
                        "6 5 4 open 1 2\n"
                        "7 3 4 open 2 1\n"
                        "8 3 3 open 2 2\n";
    // x01, x12, y01 via the states 0, 1, 3, 7
    const int ops[3] = { 0, 1, 2 };
    const int states[4] = { 0, 1, 3, 7 };
    // The finishing step uses the h-value of the expanded state, so it
    // evaluates nothing
    searchDumpTinyGreedy(PDDL_SEARCH_LAZY, pddl_false, dump1, dump2, 0,
                         ops, states);
    searchDumpTinyGreedy(PDDL_SEARCH_LAZY, pddl_true, dump1, dump2, 0,
                         ops, states);
}
